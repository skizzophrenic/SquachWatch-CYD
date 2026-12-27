// SquachWatch-CYD -- HUMAN SENSING: is anybody there? See room_sense.h.
#if defined(SENSE_CYD_APP)
#include "room_sense.h"
#include <math.h>
#include <string.h>

namespace {
const uint32_t QUARTER_MS = 250, PAIR_MS = 8, CAL_MS = 10000;
const float LINE_M  = 0.45f;     // motion over its floor that counts: about six times the wobble of an empty room
const float LINE_S  = 0.035f;    // sway over its floor that counts as somebody...
const float LEAVE_S = 0.020f;    // ...until it drops under this
// Nobody turns up sitting down. Over half an hour of a real room (2026-12-27) the
// sway alone said somebody was here for 6 minutes of a quiet 14: it only counts
// this soon after somebody moved, or after it last did.
const uint32_t WALKED_MS = 60000, STAYED_MS = 15000;
const float WILD    = 60;        // a jump this many times the noise in one reading: garbage, not a person
const uint16_t PAIRS_READY = 12, SLOW_READY = 16;   // 16 half seconds: 8 s of nobody moving before EMPTY or HERE is said
}

void RoomSense::reset(uint32_t now) {
  memset(this, 0, sizeof *this);                // nothing in here but numbers
  quarterAt_ = startedAt_ = movedAt_ = hereAt_ = now;   // whoever opened the screen just moved
  rssi_ = -127;
  state_ = STARTING;
}

void RoomSense::recal(uint32_t now) { calAt_ = now ? now : 1; calM_ = calS_ = 0; calN_ = 0; slow_ = 0; slowN_ = 0; }

uint8_t RoomSense::percent(uint32_t now) const {
  if (calAt_) { const uint32_t p = (now - calAt_) * 100 / CAL_MS; return p > 99 ? 99 : (uint8_t)p; }
  if (state_ != STARTING) return 100;
  return pairs_ >= PAIRS_READY ? 99 : (uint8_t)(pairs_ * 100 / PAIRS_READY);
}

// One answer: 64 tones, imaginary then real, 0..31 then -32..-1. The 50 that
// carry data are used (+-2 to +-26); their order makes no odds here.
void RoomSense::add(const int8_t* iq, size_t len, int8_t rssi, uint32_t at) {
  float x[TONES], total = 0;
#if defined(CONFIG_IDF_TARGET_ESP32C5) || defined(ROOM_SENSE_C5)
  // The C5: 26 tones in 16-bit words with 12 bits used. The radio can spoil
  // the first one (first_word_invalid), so it is never looked at.
  if (!iq || len < (TONES + 1) * 4) return;
  for (int i = 0; i < TONES; i++) {
    const uint8_t* p = (const uint8_t*)iq + (i + 1) * 4;
    const int a = (int16_t)((p[0] | p[1] << 8) << 4) >> 4, b = (int16_t)((p[2] | p[3] << 8) << 4) >> 4;
    total += x[i] = sqrtf((float)(a * a + b * b));
  }
#else
  if (!iq || len < 128) return;
  int n = 0;
  for (int s = 2; s <= 62; s++) {
    if (s > 26 && s < 38) continue;
    const int im = iq[s * 2], re = iq[s * 2 + 1];
    total += x[n++] = sqrtf((float)(re * re + im * im));
  }
#endif
  if (total < TONES) return;                    // next to nothing arrived
  const float k = TONES / total;                // the radio's gain steps cancel
  float sq = 0, diff = 0;
  for (int i = 0; i < TONES; i++) { x[i] *= k; const float d = x[i] - last_[i]; diff += d * d; }
  // Now and then the radio hands over one reading that is plain garbage, and one
  // was enough to say MOVEMENT (three times in 19 minutes, 2026-12-27). Nobody
  // moves that fast: it is dropped, unless the next one says the same.
  if (haveLast_ && pairs_ >= PAIRS_READY && !wild_ && at - lastAt_ < 200 && diff > noise_ * WILD) { wild_ = true; return; }
  wild_ = false;
  Block& b = b_[bi_];
  for (int i = 0; i < TONES; i++) {
    const float v = x[i];
    b.sum[i] += v; acc_[i] += v; last_[i] = v; sq += v * v;
  }
  b.sq += sq; b.n++; accN_++;
  if (haveLast_ && at - lastAt_ <= PAIR_MS) {   // the pair: the same room twice
    if (pairs_ < 600) pairs_++;
    noise_ += (diff * 0.5f - noise_) / pairs_;
  }
  haveLast_ = true; lastAt_ = at; rssi_ = rssi;
}

bool RoomSense::tick(uint32_t now) {
  if (now - quarterAt_ < QUARTER_MS) return false;
  if (now - quarterAt_ > QUARTER_MS * 4) quarterAt_ = now; else quarterAt_ += QUARTER_MS;   // after a stall, on from here
  closeQuarter(now);
  return true;
}

void RoomSense::closeQuarter(uint32_t now) {
  // The last second against its own average.
  uint16_t n = 0;
  float sq = 0, mean = 0;
  for (const Block& b : b_) { n += b.n; sq += b.sq; }
  rate_ = n;
  if (n > 1) for (int i = 0; i < TONES; i++) { float s = 0; for (const Block& b : b_) s += b.sum[i]; mean += s * s; }
  if (quarters_ < 255) quarters_++;
  const bool ready = pairs_ >= PAIRS_READY && quarters_ >= BLOCKS, enough = n >= 6;
  if (ready && enough) motion_ = (sq - mean / n) / (n - 1) / noise_ - 1.0f;
  bi_ = (uint8_t)((bi_ + 1) % BLOCKS);
  memset(&b_[bi_], 0, sizeof(Block));
  evenQuarter_ = !evenQuarter_;
  if (!ready) { state_ = STARTING; score_ = 0; if (evenQuarter_) closeHalf(); return; }
  if (!enough) { state_ = LOW_DATA; score_ = 0; over_ = 0; slowN_ = 0; hn_ = 0; if (evenQuarter_) closeHalf(); return; }

  const float over = motion_ - floorM_;
  over_ = over > LINE_M ? (over_ < 9 ? over_ + 1 : 9) : 0;
  const bool moving = over_ >= 2 || (over_ && state_ == MOVING) || over > LINE_M * 4;   // twice running, or once and plain
  if (evenQuarter_) closeHalf();

  if (calAt_) {
    calM_ += motion_; if (motion_ > calS_) calS_ = motion_; calN_++;
    if (now - calAt_ >= CAL_MS) {               // the average, and half way to the most it did
      const float m = calM_ / calN_;
      floorM_ = m + (calS_ - m) * 0.5f; if (floorM_ < 0) floorM_ = 0;
      floorS_ = slowN_ ? slow_ : 0; if (floorS_ < 0) floorS_ = 0;
      calAt_ = 0; over_ = 0;
    }
  } else {
    // Down to a quiet room in seconds, up to a noisy one over an hour.
    const float dm = motion_ - floorM_;
    floorM_ += dm < 0 ? dm * 0.02f : (dm < 0.0002f ? dm : 0.0002f);
    if (floorM_ < 0) floorM_ = 0;
  }

  // Under the line in proportion, over it by doublings: 50 times the line is 100.
  const float r = over / LINE_M;
  const float s = r <= 0 ? 0 : r <= 1 ? r * MOTION_LINE : MOTION_LINE + log2f(r) * (72.0f / 5.64f);
  score_ = (uint8_t)(s > 100 ? 100 : s + 0.5f);

  if (moving) { state_ = MOVING; movedAt_ = now; slowN_ = 0; slow_ = 0; hereFor_ = 0; return; }
  // Too soon to tell a sitter from an empty room. Whoever was moving a moment
  // ago is still taken to be here; anything else stays as it was.
  if (slowN_ < SLOW_READY) { if (state_ == MOVING) state_ = HERE; else if (state_ != HERE) state_ = EMPTY; return; }
  still_ = slow_ - floorS_;
  if (still_ > (state_ == HERE ? LEAVE_S : LINE_S) && (now - movedAt_ < WALKED_MS || now - hereAt_ < STAYED_MS)) {
    if (hereFor_ < 8) hereFor_++;
    if (hereFor_ >= 8) { state_ = HERE; hereAt_ = now; }
  } else { hereFor_ = 0; state_ = EMPTY; }
}

// Half a second's average, against the ones half a second and two seconds back.
void RoomSense::closeHalf() {
  if (accN_ < 4) { hn_ = 0; }
  else {
    float* h = half_[hi_];
    const float k = 1.0f / accN_;
    for (int i = 0; i < TONES; i++) h[i] = acc_[i] * k;
    if (hn_ >= HALVES - 1 && noise_ > 0) {
      const float* a = half_[(hi_ + HALVES - 1) % HALVES];
      const float* z = half_[(hi_ + 1) % HALVES];
      float near = 0, far = 0;
      for (int i = 0; i < TONES; i++) { const float p = h[i] - a[i], q = h[i] - z[i]; near += p * p; far += q * q; }
      const float v = (far - near) * 0.5f / noise_;
      if (slowN_ < 1000) slowN_++;
      slow_ += (v - slow_) / (slowN_ < 30 ? slowN_ : 30);   // about the last 15 s
      if (!calAt_) { const float d = slow_ - floorS_; floorS_ += d < 0 ? d * 0.01f : (d < 5e-6f ? d : 5e-6f); if (floorS_ < 0) floorS_ = 0; }
    }
    if (hn_ < HALVES) hn_++;
    hi_ = (uint8_t)((hi_ + 1) % HALVES);
  }
  memset(acc_, 0, sizeof acc_); accN_ = 0;
}

uint8_t RoomSense::trust() const {
  if (state_ == STARTING) return 0;
  const int r = rate_ >= 40 ? 60 : rate_ * 3 / 2, s = rssi_ > -70 ? 40 : rssi_ > -80 ? 25 : 10;
  return (uint8_t)(r + s);
}
#endif  // SENSE_CYD_APP
