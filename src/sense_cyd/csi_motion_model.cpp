// SquachWatch-CYD -- WiFi channel-state motion model. See csi_motion_model.h
// for what it does and where it comes from (ESP32Marauder v1.20.0, MIT).
//
// Built only for HUMAN SENSING (SENSE_CYD_APP): every env's build_src_filter is
// +<*>, which reaches into this folder.
#if defined(SENSE_CYD_APP)
#include "csi_motion_model.h"

#include <math.h>
#include <string.h>

namespace {
float clampf(float value, float low, float high) {
  return value < low ? low : (value > high ? high : value);
}

float median4(float a, float b, float c, float d) {
  const float minimum = fminf(fminf(a, b), fminf(c, d));
  const float maximum = fmaxf(fmaxf(a, b), fmaxf(c, d));
  return (a + b + c + d - minimum - maximum) * 0.5f;
}
}  // namespace

int16_t CsiMotionModel::decode12(const int8_t* bytes) {
  uint16_t word = static_cast<uint8_t>(bytes[0]) |
                  (static_cast<uint16_t>(static_cast<uint8_t>(bytes[1])) << 8);
  if (word & 0x0800)
    word |= 0xF000;
  return static_cast<int16_t>(word);
}

float CsiMotionModel::robustMedian(float* values, size_t count) {
  for (size_t i = 1; i < count; ++i) {
    const float value = values[i];
    size_t j = i;
    while (j && values[j - 1] > value) {
      values[j] = values[j - 1];
      --j;
    }
    values[j] = value;
  }
  if (!count) return 0.0f;
  return count & 1 ? values[count / 2] :
      (values[count / 2 - 1] + values[count / 2]) * 0.5f;
}

float CsiMotionModel::featureStd(float sum, float sum_sq, uint16_t count) {
  if (count < 2) return 0.0f;
  const float mean = sum / count;
  return sqrtf(clampf(sum_sq / count - mean * mean, 0.0f, 1000000.0f));
}

void CsiMotionModel::clearWindow(uint32_t now_ms) {
  memset(magnitude_sum_, 0, sizeof(magnitude_sum_));
  memset(magnitude_sq_sum_, 0, sizeof(magnitude_sq_sum_));
  memset(feature_sum_, 0, sizeof(feature_sum_));
  memset(feature_sq_sum_, 0, sizeof(feature_sq_sum_));
  window_samples_ = 0;
  pair_samples_ = 0;
  carrier_count_ = 0;
  window_started_ms_ = now_ms;
}

void CsiMotionModel::reset(uint32_t now_ms, uint32_t calibration_ms, uint32_t window_ms) {
  memset(previous_real_, 0, sizeof(previous_real_));
  memset(previous_imag_, 0, sizeof(previous_imag_));
  memset(previous_norm_, 0, sizeof(previous_norm_));
  memset(calibration_features_, 0, sizeof(calibration_features_));
  memset(feature_median_, 0, sizeof(feature_median_));
  memset(feature_scale_, 0, sizeof(feature_scale_));
  memset(history_, 0, sizeof(history_));
  previous_carrier_count_ = 0;
  history_head_ = 0;
  calibration_window_count_ = 0;
  started_ms_ = now_ms;
  calibration_ms_ = calibration_ms;
  window_ms_ = window_ms < 200 ? 200 : window_ms;
  last_tick_ms_ = now_ms;
  last_history_ms_ = now_ms;
  previous_accepted_ = 0;
  previous_dropped_ = 0;
  rssi_mean_ = -100.0f;
  rssi_deviation_ = 0.0f;
  smoothed_score_ = 0.0f;
  motion_threshold_z_ = 1.0f;
  live_ = 0.0f;
  live_median_ = 0.0f;
  live_scale_ = 1.0f;
  live_sum_ = 0.0f;
  live_count_ = 0;
  samples_per_second_ = 0;
  last_rssi_ = -127;
  motion_score_ = amplitude_score_ = phase_score_ = correlation_score_ = 0;
  reliability_ = motion_votes_ = still_votes_ = 0;
  calibrated_ = false;
#if defined(M5_STOPWATCH)
  usable_samples_ = previous_usable_ = last_feature_ms_ = 0;
  have_feature_ = false; variation_ = 0;
  power_reference_rssi_ = -127;
#endif
  state_ = State::CALIBRATING;
  clearWindow(now_ms);
}

uint8_t CsiMotionModel::calibrationPercent(uint32_t now_ms) const {
  if (calibrated_ || calibration_ms_ == 0) return 100;
  const uint32_t elapsed = now_ms - started_ms_;
  return elapsed >= calibration_ms_ ? 100 :
      static_cast<uint8_t>((elapsed * 100U) / calibration_ms_);
}

void CsiMotionModel::addSample(const int8_t* bytes, size_t length, int8_t rssi,
                               uint32_t now_ms, bool first_word_invalid,
                               SampleEncoding encoding) {
  if (!bytes || length < 16) return;
  const bool legacy = encoding == SampleEncoding::SIGNED_8_IMAG_REAL;
  float real[kMaxCarriers], imag[kMaxCarriers], magnitude[kMaxCarriers], xk[kMaxCarriers];
  // The classic ESP32's full 64-tone reading: the data tones only, in
  // frequency order (SquachWatch, 2026-12-01). Marauder's loop took all 64 in
  // buffer order, so about 12 of them were guard and null tones (pure noise
  // in every feature), the phase line was fitted across the jump from +31 to
  // -32 in the middle of the buffer, and a first_word_invalid reading shifted
  // every tone by two against the one before it.
  size_t carriers = legacy ? legacyTones(bytes, length, real, imag, xk) : 0;
  if (!carriers) {
    size_t scalar_count = legacy ? length : length / 2;
    scalar_count &= ~static_cast<size_t>(1);
    // first_word_invalid covers four bytes: two legacy int8 complex tones or
    // one 12-bit-format complex tone made from two 16-bit scalar words.
    size_t first_scalar = first_word_invalid ? (legacy ? 4 : 2) : 0;
    if (scalar_count <= first_scalar + 3) return;
    carriers = (scalar_count - first_scalar) / 2;
    if (carriers > kMaxCarriers) carriers = kMaxCarriers;
    for (size_t i = 0; i < carriers; ++i) {
      const size_t scalar = first_scalar + i * 2;
      if (legacy) {
        imag[i] = static_cast<float>(bytes[scalar]);
        real[i] = static_cast<float>(bytes[scalar + 1]);
      } else {
        real[i] = static_cast<float>(decode12(bytes + scalar * 2));
        imag[i] = static_cast<float>(decode12(bytes + (scalar + 1) * 2));
      }
      xk[i] = static_cast<float>(i);
    }
  }
  float total = 0.0f;
  for (size_t i = 0; i < carriers; ++i) {
    magnitude[i] = sqrtf(real[i] * real[i] + imag[i] * imag[i]);
    total += magnitude[i];
  }
  if (total < 1.0f) return;
#if defined(M5_STOPWATCH)
  ++usable_samples_;
#endif

  carrier_count_ = carriers;
  last_rssi_ = rssi;
  const float rssi_delta = static_cast<float>(rssi) - rssi_mean_;
  rssi_mean_ += rssi_delta * 0.03f;
  rssi_deviation_ += (fabsf(rssi_delta) - rssi_deviation_) * 0.03f;
  float scale = static_cast<float>(carriers) / total;
#if defined(M5_STOPWATCH)
  // Remove receiver gain, but retain channel-wide fading. Unit-mean CSI
  // alone erases uniform attenuation even when the received power changes.
  // RSSI is in power dB: convert its difference to an amplitude ratio.
  // Calibration sees the same representation, including ordinary RSSI noise.
  if (power_reference_rssi_ == -127) power_reference_rssi_ = rssi;
  const float db = clampf((float)rssi-power_reference_rssi_, -40.0f, 40.0f);
  scale *= powf(10.0f, db/20.0f);
#endif
  float norm[kMaxCarriers];
  for (size_t i = 0; i < carriers; ++i) {
    norm[i] = magnitude[i] * scale;
    magnitude_sum_[i] += norm[i];
    magnitude_sq_sum_[i] += norm[i] * norm[i];
  }
  ++window_samples_;

  if (previous_carrier_count_ == carriers) {
    float dot = 0.0f, energy = 0.0f, previous_energy = 0.0f;
    float temporal = 0.0f;
    float phase_delta[kMaxCarriers];
    for (size_t i = 0; i < carriers; ++i) {
      dot += norm[i] * previous_norm_[i];
      energy += norm[i] * norm[i];
      previous_energy += previous_norm_[i] * previous_norm_[i];
      temporal += fabsf(norm[i] - previous_norm_[i]);
      phase_delta[i] = atan2f(imag[i] * previous_real_[i] - real[i] * previous_imag_[i],
                              real[i] * previous_real_[i] + imag[i] * previous_imag_[i]);
    }
    const float phase_rms = phaseResidualRms(phase_delta, xk, carriers);
    const float decorrelation = energy > 0.0f && previous_energy > 0.0f ?
        1.0f - clampf(dot / sqrtf(energy * previous_energy), -1.0f, 1.0f) : 0.0f;
    const float features[3] = {
      decorrelation,
      phase_rms,
      temporal / carriers,
    };
    for (size_t i = 0; i < 3; ++i) {
      feature_sum_[i] += features[i];
      feature_sq_sum_[i] += features[i] * features[i];
    }
    ++pair_samples_;
    // The live value: this sample's decorrelation against the calibration's
    // typical decorrelation. Before calibration it only accumulates.
    if (!calibrated_) {
      live_sum_ += decorrelation;
      ++live_count_;
    } else {
      const float z = clampf((decorrelation - live_median_) / live_scale_, 0.0f, 10.0f);
      live_ += (z - live_) * 0.25f;
    }
  }
  memcpy(previous_real_, real, carriers * sizeof(float));
  memcpy(previous_imag_, imag, carriers * sizeof(float));
  memcpy(previous_norm_, norm, carriers * sizeof(float));
  previous_carrier_count_ = carriers;

  while (now_ms - window_started_ms_ >= window_ms_)
    finishWindow(window_started_ms_ + window_ms_);
}

size_t CsiMotionModel::legacyTones(const int8_t* bytes, size_t length, float* real, float* imag,
                                   float* subcarrier) {
  if (!bytes || length < 128) return 0;
  size_t n = 0;
  for (int k = -26; k <= 26; ++k) {
    if (k >= -1 && k <= 1) continue;
    const int slot = k < 0 ? 64 + k : k;   // 0..31 then -32..-1
    imag[n] = static_cast<float>(bytes[slot * 2]);
    real[n] = static_cast<float>(bytes[slot * 2 + 1]);
    subcarrier[n] = static_cast<float>(k);
    ++n;
  }
  return n;
}

float CsiMotionModel::phaseResidualRms(float* delta, const float* x, size_t n) {
  if (n < 3) return 0.0f;
  const float kPi = 3.14159265f, kTwoPi = 6.28318531f;
  for (size_t i = 1; i < n; ++i) {
    // Against the neighbour, or across a gap in the tones (the hole round
    // subcarrier 0 is four wide) against the line the last two were on.
    float expect = delta[i - 1];
    const float gap = x[i] - x[i - 1];
    if (gap > 1.5f && i >= 2 && x[i - 1] != x[i - 2])
      expect += (delta[i - 1] - delta[i - 2]) / (x[i - 1] - x[i - 2]) * gap;
    while (delta[i] - expect > kPi) delta[i] -= kTwoPi;
    while (delta[i] - expect < -kPi) delta[i] += kTwoPi;
  }
  float sx = 0.0f, sy = 0.0f, sxx = 0.0f, sxy = 0.0f;
  for (size_t i = 0; i < n; ++i) { sx += x[i]; sy += delta[i]; sxx += x[i] * x[i]; sxy += x[i] * delta[i]; }
  const float denom = n * sxx - sx * sx;
  const float slope = fabsf(denom) > 1e-6f ? (n * sxy - sx * sy) / denom : 0.0f;
  const float intercept = (sy - slope * sx) / n;
  float energy = 0.0f;
  for (size_t i = 0; i < n; ++i) {
    const float r = delta[i] - (slope * x[i] + intercept);
    energy += r * r;
  }
  return sqrtf(energy / n);
}

void CsiMotionModel::finishCalibration() {
  if (!calibration_window_count_) {
    return;
  }
  float work[kMaxCalibrationWindows];
  for (size_t feature = 0; feature < kFeatureCount; ++feature) {
    for (size_t i = 0; i < calibration_window_count_; ++i)
      work[i] = calibration_features_[i][feature];
    feature_median_[feature] = robustMedian(work, calibration_window_count_);
    for (size_t i = 0; i < calibration_window_count_; ++i)
      work[i] = fabsf(calibration_features_[i][feature] - feature_median_[feature]);
    const float mad = robustMedian(work, calibration_window_count_) * 1.4826f;
    const float floor = feature_median_[feature] * 0.05f;
    // Real captures always contain thermal/quantization noise. A small
    // absolute floor also prevents perfectly constant synthetic calibration
    // data from amplifying float roundoff into a false motion event.
    feature_scale_[feature] = clampf(mad > floor ? mad : floor, 1e-4f, 1000000.0f);
  }
  for (size_t i = 0; i < calibration_window_count_; ++i) {
    float z[kFeatureCount];
    for (size_t f = 0; f < kFeatureCount; ++f)
      z[f] = clampf((calibration_features_[i][f] - feature_median_[f]) /
                    feature_scale_[f], 0.0f, 10.0f);
    work[i] = median4(z[0], z[1], z[2], z[3]);
  }
  robustMedian(work, calibration_window_count_);
  size_t percentile = (calibration_window_count_ * 85 + 99) / 100;
  if (percentile) --percentile;
  motion_threshold_z_ = clampf(work[percentile], 0.75f, 4.0f);
  // The live value's own baseline: the mean per-sample decorrelation while
  // calibrating, and a scale a quarter of it (a mean is all we kept; this is
  // for a graph, not a decision).
  if (live_count_) {
    live_median_ = live_sum_ / live_count_;
    live_scale_ = clampf(live_median_ * 0.25f, 1e-4f, 1000000.0f);
  }
  live_ = 0.0f;
  calibrated_ = true;
  state_ = State::INSUFFICIENT_SAMPLES;
}

void CsiMotionModel::finishWindow(uint32_t now_ms) {
  if (window_samples_ >= 2 && pair_samples_ >= 2 && carrier_count_) {
    float amp_variance = 0.0f;
    for (size_t i = 0; i < carrier_count_; ++i) {
      const float mean = magnitude_sum_[i] / window_samples_;
      amp_variance += sqrtf(clampf(magnitude_sq_sum_[i] / window_samples_ -
                                  mean * mean, 0.0f, 1000000.0f));
    }
    const float features[kFeatureCount] = {
      amp_variance / carrier_count_,
      featureStd(feature_sum_[0], feature_sq_sum_[0], pair_samples_),
      featureStd(feature_sum_[1], feature_sq_sum_[1], pair_samples_),
      featureStd(feature_sum_[2], feature_sq_sum_[2], pair_samples_),
    };
#if defined(M5_STOPWATCH)
    variation_ = features[0]; last_feature_ms_ = now_ms; have_feature_ = true;
#endif
    if (!calibrated_ && calibration_window_count_ < kMaxCalibrationWindows) {
      memcpy(calibration_features_[calibration_window_count_], features,
             sizeof(features));
      ++calibration_window_count_;
    }
    if (!calibrated_ && now_ms - started_ms_ >= calibration_ms_)
      finishCalibration();
    if (calibrated_) {
      float z[kFeatureCount];
      for (size_t i = 0; i < kFeatureCount; ++i)
        z[i] = clampf((features[i] - feature_median_[i]) /
                      feature_scale_[i], 0.0f, 10.0f);
      const float fused = median4(z[0], z[1], z[2], z[3]);
      const float mapped = clampf((fused / motion_threshold_z_) * kMotionThreshold,
                                  0.0f, 100.0f);
      amplitude_score_ = static_cast<uint8_t>(clampf(z[0] * 20.0f, 0.0f, 100.0f) + 0.5f);
      correlation_score_ = static_cast<uint8_t>(clampf(z[1] * 20.0f, 0.0f, 100.0f) + 0.5f);
      phase_score_ = static_cast<uint8_t>(clampf(z[2] * 20.0f, 0.0f, 100.0f) + 0.5f);
      smoothed_score_ += (mapped - smoothed_score_) * 0.55f;
      motion_score_ = static_cast<uint8_t>(smoothed_score_ + 0.5f);
    }
  }
  clearWindow(now_ms);
}

void CsiMotionModel::tick(uint32_t now_ms, uint32_t accepted, uint32_t dropped) {
  while (now_ms - window_started_ms_ >= window_ms_)
    finishWindow(window_started_ms_ + window_ms_);
  if (!calibrated_ && calibration_window_count_ &&
      now_ms - started_ms_ >= calibration_ms_)
    finishCalibration();

  const uint32_t elapsed = now_ms - last_tick_ms_;
  if (elapsed >= 1000) {
    const uint32_t new_samples =
#if defined(M5_STOPWATCH)
        usable_samples_ - previous_usable_;
    previous_usable_ = usable_samples_;
#else
        accepted - previous_accepted_;
#endif
    const uint32_t new_drops = dropped - previous_dropped_;
    samples_per_second_ = static_cast<uint16_t>(new_samples > 65535 ? 65535 :
        (new_samples * 1000U) / elapsed);
    previous_accepted_ = accepted;
    previous_dropped_ = dropped;
    last_tick_ms_ = now_ms;
    int quality = samples_per_second_ >= 20 ? 45 : samples_per_second_ >= 10 ? 35 :
                  samples_per_second_ >= 5 ? 24 : samples_per_second_ >= 2 ? 12 : 0;
    quality += rssi_mean_ > -75 ? 20 : rssi_mean_ > -85 ? 12 : 4;
    quality += rssi_deviation_ < 3.0f ? 20 : rssi_deviation_ < 7.0f ? 12 : 3;
    const uint32_t received = new_samples + new_drops;
    if (received) {
      quality += static_cast<int>((new_samples * 15U) / received);
      quality -= static_cast<int>((new_drops * 60U) / received);
    }
    if (samples_per_second_ < 2 && quality > 20) quality = 20;
#if defined(M5_STOPWATCH)
    // Packet arrival alone is not evidence of usable motion measurements.
    // Reject stale windows as well as all-zero/short CSI payloads.
    if ((!have_feature_ || now_ms-last_feature_ms_>2000) && quality>20) quality=20;
#endif
    reliability_ = calibrated_ ? static_cast<uint8_t>(clampf(quality, 0, 100)) :
                                 calibrationPercent(now_ms) / 4;
    if (!calibrated_) state_ = State::CALIBRATING;
    else if (samples_per_second_ < 2 || reliability_ < 25)
      state_ = State::INSUFFICIENT_SAMPLES;
    else if (motion_score_ >= kMotionThreshold) {
      motion_votes_ = motion_votes_ < 5 ? motion_votes_ + 1 : 5;
      still_votes_ = 0;
      state_ = motion_votes_ >= 2 ? State::MOTION : State::POSSIBLE_MOTION;
    } else {
      motion_votes_ = 0;
      still_votes_ = still_votes_ < 3 ? still_votes_ + 1 : 3;
      if (still_votes_ >= 2) state_ = State::STILL;
      else if (motion_score_ >= kPossibleMotionThreshold)
        state_ = State::POSSIBLE_MOTION;
    }
  }
  if (now_ms - last_history_ms_ >= 1000) {
    last_history_ms_ = now_ms;
    history_[history_head_] = reliability_ < 15 ? 255 : motion_score_;
    history_head_ = (history_head_ + 1) % kHistorySize;
  }
}
#endif  // SENSE_CYD_APP
