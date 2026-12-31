// SquachWatch-CYD -- HUMAN SENSING: the engine. See include/sense_cyd.h.
//
// While the HUMAN SENSING screen is up, main.cpp pauses the detector the way a
// WiFi update does (DetectionEngine::startUpdateRadio), calls senseCydStart()
// with a saved network, senseCydTick() every pass, and senseCydStop() on the
// way out. In between, this:
//   - joins the network and pings the router 50 times a second, so the
//     router's replies are a steady stream of frames from one place;
//   - takes the channel state (CSI, the legacy long training field: 64 tones
//     of int8 I/Q) of every frame from the router;
//   - runs the motion model (csi_motion_model.*, ESP32Marauder's) on it, and
//     the SPECTRUM.EXE signal below;
//   - hands the screen a status ten times a second and the router's own
//     numbers once a second (SenseStore, include/sense_store.h).
// Notes go to the console as "[sense] ..."; nothing is saved.
//
// Console (SENSE <cmd>): cal | win <ms> | caltime <ms> | hold <ms> | pingms <ms> | rates | stat | help
// The Tab5 has its own engine (sense_tab5.cpp): its radio is the C6, over ESP-Hosted.
#if defined(SENSE_CYD_APP) && !defined(TAB5)
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <new>
#include "sense_cyd.h"
#include "sense_store.h"
#include "settings.h"
#include "room_sense.h"
#include "sense_arena.h"   // the 2.8": model and spectrum in the frame buffer's spare half
#include "detection.h"   // g_sniffMuted
#if SENSE_RICH
#include "csi_vitals.h"
#include "sense_vitals.h"
#endif
#include "lwip/raw.h"
#include "lwip/tcpip.h"
#include "lwip/ip_addr.h"
#include "lwip/sockets.h"
#include "lwip/inet_chksum.h"
#include "lwip/prot/icmp.h"
#include "lwip/prot/ip4.h"

static const uint8_t  kQueueSize   = 32;
#if CONFIG_IDF_TARGET_ESP32C5
// The C5 forces the L-LTF shape on every frame (csiStart) and hands over 64
// tones as 16-bit little-endian words with 12 bits used: twice the bytes.
static const uint16_t kMaxCsiBytes = 256;
#else
static const uint16_t kMaxCsiBytes = 128;   // L-LTF only: 64 tones x int8 imag, real
#endif

struct Sample { uint16_t length; int8_t rssi; bool fwi; uint8_t who; uint8_t shape; uint16_t frameLen; uint32_t at; int8_t iq[kMaxCsiBytes]; };   // who: 0 the router, 1-3 SCOPE's other paths

// ---- A reading's kind: which frame it was measured on -----------------------
// The radio measures the channel on whatever frame arrives, and the same
// channel reads a little differently through an 11g frame, an 11n one, a wide
// one or an STBC one. Mixed into one series, the switches look like movement.
// And on the boards that listen to the whole channel (SENSE_RICH) the router's
// frames to the OTHER devices in the house arrive too, each sent its own way
// (its own rate, its own steering): on the T-Deck an empty room drifted up
// into POSSIBLE as the router talked to someone else (2026-12-01, 62 router
// readings a second against our 50 pings). So the router's readings are held
// to one kind of frame: one shape and one length -- the answers to our pings,
// which outnumber everything else. Other paths are held to a shape only (a
// phone's own frames come in every length). Locks on the first second's
// favourite; moves only when another kind outnumbers it three to one, which
// starts the calibration again. 11b frames have no training field to measure
// and are taken only if nothing else comes. (The C6 does the same by reading
// length; on the classic ESP32 every reading is 128 bytes whatever the frame.)
enum : uint8_t { SHAPE_11B, SHAPE_11G, SHAPE_HT20, SHAPE_HT20_STBC, SHAPE_HT40, SHAPE_HT40_STBC, SHAPE_11AC, SHAPE_11AX, SHAPES };
static const char* const SHAPE_NAME[SHAPES] = { "11b", "11g", "HT20", "HT20-STBC", "HT40", "HT40-STBC", "11ac", "11ax" };
static inline uint8_t IRAM_ATTR csiShape(const wifi_pkt_rx_ctrl_t& r) {
#if CONFIG_IDF_TARGET_ESP32C5
  // The C5 names the frame's format outright (11g covers 5 GHz's 11a), and
  // has no STBC flag: the readings are all forced to the L-LTF anyway.
  switch (r.cur_bb_format) {
    case RX_BB_FORMAT_11B: return SHAPE_11B;
    case RX_BB_FORMAT_11G: return SHAPE_11G;
    case RX_BB_FORMAT_HT:  return r.second ? SHAPE_HT40 : SHAPE_HT20;
    case RX_BB_FORMAT_VHT: return SHAPE_11AC;
    default:               return SHAPE_11AX;
  }
#else
  if (r.sig_mode == 0) return r.rate < 8 ? SHAPE_11B : SHAPE_11G;   // rates 0-7 are the 11b ones
  return (uint8_t)(SHAPE_HT20 + (r.cwb ? 2 : 0) + (r.stbc ? 1 : 0));
#endif
}
// A kind: the shape in the top four bits, the frame's length (0 = any) below.
static inline uint16_t kindOf(uint8_t shape, uint16_t len) { return (uint16_t)((shape << 12) | (len & 0x0FFF)); }
static const uint16_t KIND_NONE = 0xFFFF;
static void kindName(uint16_t k, char* out, size_t n) {
  if (k == KIND_NONE) { snprintf(out, n, "none yet"); return; }
  const uint8_t sh = k >> 12; const uint16_t len = k & 0x0FFF;
  if (len) snprintf(out, n, "%s %u B", sh < SHAPES ? SHAPE_NAME[sh] : "?", (unsigned)len);
  else     snprintf(out, n, "%s", sh < SHAPES ? SHAPE_NAME[sh] : "?");
}
struct KindLock {
  static const uint8_t kSlots = 8;
  uint16_t key[kSlots], n[kSlots];
  uint16_t locked;
  void reset() { memset(n, 0, sizeof n); for (uint8_t i = 0; i < kSlots; i++) key[i] = KIND_NONE; locked = KIND_NONE; }
  void note(uint16_t k) {
    uint8_t low = 0;
    for (uint8_t i = 0; i < kSlots; i++) {
      if (n[i] && key[i] == k) { if (n[i] < 60000) n[i]++; return; }
      if (n[i] < n[low]) low = i;
    }
    if (n[low] <= 1) { key[low] = k; n[low] = 1; }   // a new kind takes the emptiest slot
  }
  bool accept(uint16_t k) const { return k == locked; }
  uint16_t countOf(uint16_t k) const { for (uint8_t i = 0; i < kSlots; i++) if (n[i] && key[i] == k) return n[i]; return 0; }
  // Once a second (or every ranking). True when a lock it already had moved.
  bool review() {
    int best = -1;
    for (uint8_t i = 0; i < kSlots; i++)
      if (n[i] && (key[i] >> 12) != SHAPE_11B && (best < 0 || n[i] > n[best])) best = i;
    if (best < 0) for (uint8_t i = 0; i < kSlots; i++) if (n[i] && (best < 0 || n[i] > n[best])) best = i;
    bool moved = false;
    if (best >= 0 && key[best] != locked && n[best] >= 8) {
      const uint16_t have = locked == KIND_NONE ? 0 : countOf(locked);
      if (locked == KIND_NONE || n[best] >= 3 * have) { moved = locked != KIND_NONE; locked = key[best]; }
    }
    for (uint8_t i = 0; i < kSlots; i++) n[i] -= n[i] / 4;
    return moved;
  }
};
static KindLock s_shape;
// The channel width, per band on the C5: with both bands on, the one-band
// calls are refused (WIFI_BAND_MODE_AUTO), and the width stayed as it was.
#if CONFIG_IDF_TARGET_ESP32C5
typedef wifi_bandwidths_t Bw;
static const Bw kBw20 = { WIFI_BW_HT20, WIFI_BW_HT20 };
static esp_err_t bwGet(Bw& b)       { return esp_wifi_get_bandwidths(WIFI_IF_STA, &b); }
static esp_err_t bwSet(const Bw& b) { Bw c = b; return esp_wifi_set_bandwidths(WIFI_IF_STA, &c); }
#else
typedef wifi_bandwidth_t Bw;
static const Bw kBw20 = WIFI_BW_HT20;
static esp_err_t bwGet(Bw& b)       { return esp_wifi_get_bandwidth(WIFI_IF_STA, &b); }
static esp_err_t bwSet(const Bw& b) { return esp_wifi_set_bandwidth(WIFI_IF_STA, b); }
#endif
static Bw s_bwBefore;   // the STA's own, put back at the end
static bool s_bwSaved = false;
static volatile uint32_t s_shapeOther = 0;   // the router's readings set aside for their shape
// The queue and the motion model (~6.6 KB) come from the heap while the
// screen is up and go back when it closes (senseCydStart / senseCydStop).
// As fixed RAM they cost every board that much heap all the time, sensing or
// not, and from v1.42.0 on CYDs short of it heard nothing (2026-11-14).
static Sample* volatile  s_queue = nullptr;
static volatile uint8_t  s_wr = 0, s_rd = 0;
static volatile uint32_t s_seen = 0, s_accepted = 0, s_dropped = 0;
static uint8_t  s_apMac[6];
static volatile bool s_haveAp = false;

static char     s_ssid[33], s_pass[65];
static uint8_t  s_mode = SENSE_MODE_OFF;
static uint16_t s_chan = 0;
// Promiscuous mode stays off: the detector's promiscuous
// callback is still installed and would be fed.
static uint32_t s_holdMs = 15000, s_pingMs = 20;
static bool     s_csiOn = false, s_running = false;
static uint32_t s_joinStartedMs = 0, s_lastLineMs = 0, s_lastFusionMs = 0, s_lastMotionMs = 0;
static uint32_t s_staSince = 0, s_lastReadingAt = 0;
static bool     s_presence = false;
static volatile uint32_t s_pingOk = 0, s_pingTimeout = 0;
static volatile uint16_t s_discReason = 0;
// Sign-in attempts, for the bench (SENSE joins): ours (startJoin) and every
// disconnect the WiFi driver reports, which is one per failed attempt, the
// library's own instant retries included.
static uint32_t s_tryCount = 0;
static volatile uint32_t s_discCount = 0;
// Refused, the board waits before it knocks again, longer each time: 20 s,
// 40, 80, 160, then every 5 minutes. Knocking straight away (the WiFi
// library's own auto-reconnect, 19 attempts a minute on the bench with a
// wrong password) gets a board blocked by many routers for a few minutes,
// which a tester saw as code 2 then 202 until the board sat unplugged.
static uint8_t  s_failStreak = 0;
static uint32_t s_retryAt = 0;
static bool     s_waiting = false;

static RoomSense* s_model = nullptr;
// Made in place (SenseArena: the frame buffer's spare half on the 2.8", the
// heap everywhere else), so it is taken down by hand rather than deleted.
static void dropModel() {
  if (!s_model) return;
  SenseArena::release(s_model);
  s_model = nullptr;
}
static uint8_t  s_score = 0, s_rel = 0, s_state = SENSE_STATE_CAL;
static uint16_t s_rate = 0, s_live = 0;
static int8_t   s_rssi = -127;

static void note(const char* fmt, ...) {
  char b[220];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  Serial.printf("[sense] %s\n", b);
}

// Privacy Mode: the network's name and the router's MAC and IP stay off the console.
static bool priv() { return Settings::privacyMode(); }

// ---- SPECTRUM.EXE -------------------------------------------------------------
// How fast the channel's shape changes, 0-2.5 Hz, for the screen's spectrum and
// waterfall: the strongest rhythm shared across the tones, found online with
// Oja's rule (one 50-tone direction, nudged every frame), so it needs a few KB,
// allocated only while HUMAN SENSING is up:
//   per CSI sample: the 50 data tones' amplitudes, normalised by their total
//   every 100 ms:   the frame's mean, minus a ~5 s baseline -> d; c = d . v,
//                   v += eta * c * (d - c * v), then v renormalised; c goes in a ring
//   every 100 ms:   a 128-point FFT of the last 12.8 s (Hann, mean removed),
//                   bins 0-31 = 0-2.42 Hz, in dB over the room's recent level -> one row
// A row every frame (100 ms), drawn 1 px tall: the waterfall slides a pixel
// at a time instead of jumping two every 300 ms. 108 rows fill the same 108 px.
static const int kSpTones = 50, kSpN = 128, kSpBins = 32, kSpRows = 108;
struct SpecState {
  float acc[kSpTones]; int accN;
  float last[kSpTones]; bool haveLast;
  float base[kSpTones]; int baseN;
  float v[kSpTones]; float pw;
  float ring[kSpN]; uint32_t ringTotal;
  float re[kSpN], im[kSpN];
  float ref; int refN;
  uint8_t rows[kSpRows][kSpBins]; int rowHead, rowCount;
  int peak; uint32_t frameAt; int sinceRow;
};
static SpecState* s_sp = nullptr;

static void specReset() {
  if (!s_sp) return;
  SpecState& p = *s_sp;
  memset(&p, 0, sizeof p);
  for (int i = 0; i < kSpTones; i++) p.v[i] = (i & 1 ? -1.0f : 1.0f) / sqrtf((float)kSpTones);
  p.peak = -1; p.frameAt = millis();
}
static void specBegin() {
  if (!s_sp) s_sp = (SpecState*)SenseArena::alloc(sizeof(SpecState));
  if (s_sp) specReset();
  note("spectrum: %s, %u bytes", s_sp ? "on" : "NO MEMORY", (unsigned)sizeof(SpecState));
}
static void specEnd() { SenseArena::release(s_sp); s_sp = nullptr; }

static void specAdd(const int8_t* iq, uint16_t len) {
#if CONFIG_IDF_TARGET_ESP32C5
  // The C5's readings: 16-bit words, 12 bits used, real then imaginary (26
  // tones in its 106 bytes); the tones it does not send stay at 0.
  if (!s_sp || len < 16) return;
  float mag[kSpTones] = {}, total = 0; int n = 0;
  for (int k = 0; (k * 2 + 1) * 2 + 1 < len && n < kSpTones; k++) {
    int16_t w[2];
    for (int j = 0; j < 2; j++) {
      uint16_t v = (uint8_t)iq[(k * 2 + j) * 2] | ((uint16_t)(uint8_t)iq[(k * 2 + j) * 2 + 1] << 8);
      if (v & 0x0800) v |= 0xF000;
      w[j] = (int16_t)v;
    }
    mag[n] = sqrtf((float)w[0] * w[0] + (float)w[1] * w[1]); total += mag[n]; n++;
  }
  if (total < 1.0f) return;
  const float sc = (float)n / total;
  for (int i = 0; i < n; i++) s_sp->acc[i] += mag[i] * sc;
  s_sp->accN++;
#else
  if (!s_sp || len < 128) return;
  float mag[kSpTones], total = 0; int n = 0;
  for (int k = 0; k < 64; k++) {
    if (!((k >= 2 && k <= 26) || (k >= 38 && k <= 62))) continue;   // the data tones, +-2..26
    const float im = iq[k * 2], re = iq[k * 2 + 1];
    mag[n] = sqrtf(re * re + im * im); total += mag[n]; n++;
  }
  if (total < 1.0f) return;
  const float sc = (float)n / total;
  for (int i = 0; i < n; i++) s_sp->acc[i] += mag[i] * sc;
  s_sp->accN++;
#endif
}

static void fft128(float* re, float* im) {
  const int n = kSpN;
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    const float ang = -6.2831853f / len;
    for (int k = 0; k < len / 2; k++) {
      const float wr = cosf(ang * k), wi = sinf(ang * k);
      for (int i = 0; i < n; i += len) {
        const int a = i + k, b = a + len / 2;
        const float vr = re[b] * wr - im[b] * wi, vi = re[b] * wi + im[b] * wr;
        re[b] = re[a] - vr; im[b] = im[a] - vi; re[a] += vr; im[a] += vi;
      }
    }
  }
}

static void specTick(uint32_t now) {
  if (!s_sp) return;
  SpecState& p = *s_sp;
  if ((int32_t)(now - p.frameAt) < 100) return;
  p.frameAt = now - ((now - p.frameAt) % 100);
  float x[kSpTones];
  if (p.accN) { for (int i = 0; i < kSpTones; i++) x[i] = p.acc[i] / p.accN; memcpy(p.last, x, sizeof x); p.haveLast = true; }
  else if (p.haveLast) memcpy(x, p.last, sizeof x);
  else return;
  memset(p.acc, 0, sizeof p.acc); p.accN = 0;
  // baseline: a plain mean for the first 5 s, then a ~5 s EMA
  p.baseN = p.baseN < 50 ? p.baseN + 1 : 50;
  const float a = 1.0f / p.baseN;
  float d[kSpTones], c = 0, dd = 0;
  for (int i = 0; i < kSpTones; i++) { p.base[i] += (x[i] - p.base[i]) * a; d[i] = x[i] - p.base[i]; c += d[i] * p.v[i]; dd += d[i] * d[i]; }
  // Oja's rule, its step scaled by the signal's own power so it neither stalls
  // nor runs away: ~1 % of the way per frame, so the direction settles in ~10 s.
  p.pw += (dd - p.pw) * 0.02f;
  const float eta = p.pw > 1e-9f ? 0.01f / p.pw : 0.0f;
  float nrm = 0;
  for (int i = 0; i < kSpTones; i++) { p.v[i] += eta * c * (d[i] - c * p.v[i]); nrm += p.v[i] * p.v[i]; }
  nrm = sqrtf(nrm);
  if (nrm > 1e-6f) for (int i = 0; i < kSpTones; i++) p.v[i] /= nrm;
  p.ring[p.ringTotal % kSpN] = c; p.ringTotal++;
  if (++p.sinceRow < 1 || p.ringTotal < (uint32_t)kSpN) return;
  p.sinceRow = 0;
  float mean = 0;
  for (int i = 0; i < kSpN; i++) mean += p.ring[(p.ringTotal + i) % kSpN];
  mean /= kSpN;
  for (int i = 0; i < kSpN; i++) {
    p.re[i] = (p.ring[(p.ringTotal + i) % kSpN] - mean) * (0.5f - 0.5f * cosf(6.2831853f * i / (kSpN - 1)));
    p.im[i] = 0;
  }
  fft128(p.re, p.im);
  // Each bin in dB against a slow (~30 s) average of the rows' median bin, so a
  // still room settles dark and a rhythm, or movement, stands out of it. (Held
  // against the calibration instead, the reference came out far too low -- the
  // direction is still settling then -- and the waterfall sat saturated.)
  // Bins 0-1 (below 0.16 Hz) are the channel's slow drift, not the room, and
  // are left out of the reference and the picture.
  uint8_t* row = p.rows[p.rowHead];
  float db[kSpBins], srt[kSpBins];
  for (int b = 0; b < kSpBins; b++) db[b] = 10.0f * log10f(p.re[b] * p.re[b] + p.im[b] * p.im[b] + 1e-12f);
  int ns = 0;
  for (int b = 2; b < kSpBins; b++) {   // the median of bins 2-31, by insertion
    int j = ns++; const float v = db[b];
    while (j > 0 && srt[j - 1] > v) { srt[j] = srt[j - 1]; j--; }
    srt[j] = v;
  }
  const float med = srt[ns / 2];
  p.ref = p.refN ? p.ref + (med - p.ref) * (p.refN < 90 ? 1.0f / (p.refN + 1) : 0.0033f) : med;
  p.refN++;
  int best = -1; float bestOver = 8.0f;   // a peak must stand 8 dB over the room's median
  for (int b = 0; b < kSpBins; b++) {
    const float over = db[b] - p.ref;
    const float v = (over - 4.0f) * (255.0f / 24.0f);
    row[b] = b < 2 ? 0 : (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
    if (b >= 2 && over > bestOver) { bestOver = over; best = b; }
  }
  p.peak = best;
  p.rowHead = (p.rowHead + 1) % kSpRows;
  if (p.rowCount < kSpRows) p.rowCount++;
}

int senseCydSpecRows() { return s_sp ? s_sp->rowCount : 0; }
int senseCydSpecRowsMax() { return kSpRows; }
const uint8_t* senseCydSpecRow(int r) {
  if (!s_sp || r < 0 || r >= s_sp->rowCount) return nullptr;
  return s_sp->rows[(s_sp->rowHead - 1 - r + kSpRows * 2) % kSpRows];
}
int senseCydSpecPeak() { return s_sp ? s_sp->peak : -1; }
float senseCydSpecBinHz() { return 10.0f / kSpN; }

// ---- SCOPE's other paths (SENSE_RICH) ------------------------------------------
// While joined, these boards also listen to the whole channel (promiscuous, the
// detector muted, include/detection.h) and model the three busiest other
// transmitters they hear, the way the Tab5's sensing radio does: a TV, a phone,
// a laptop each make another path through the room for SCOPE to draw. The
// state of the room (SENSING's word, the score) stays the router's alone, as
// it shipped.
#if SENSE_RICH
static const uint8_t  kExtra = 3, kSrcSlots = 16;
static const uint32_t kRankMs = 2000, kEvictMs = 10000;
static const uint16_t kMinRate = 2;   // readings a second before a transmitter is worth a model
struct Src { uint8_t mac[6]; volatile uint16_t frames; uint32_t lastAt; };
static Src* s_src = nullptr;                    // the heap, with the rest
struct Extra { bool used; uint8_t mac[6]; uint32_t accepted, lastAt; RoomSense* m; KindLock shape; };
static Extra s_x[kExtra];
static volatile bool s_xUsed[kExtra];           // the callback's copy: which slots to queue
static uint8_t s_xMac[kExtra][6];
static uint32_t s_lastRankMs = 0;
static bool s_promisc = false;
// VITALS: the chest signal on the router's readings, only while asked.
static CsiVitals* s_vit = nullptr;
#endif

// ---- CSI: the router's frames are queued (and SCOPE's paths', SENSE_RICH) ------
static void IRAM_ATTR csiCb(void* ctx, wifi_csi_info_t* info) {
  (void)ctx;
  Sample* const q = s_queue;
  if (!q || !info || !info->buf || info->len < 16) return;
  s_seen++;
  uint8_t who = 0;
  if (!s_haveAp || memcmp(info->mac, s_apMac, 6) != 0) {
#if SENSE_RICH
    // Another transmitter: counted for the ranking, queued if it has a model.
    Src* const src = s_src;
    if (!src) return;
    const uint32_t now = millis();
    int freeSlot = -1, oldest = 0; bool counted = false;
    for (int i = 0; i < kSrcSlots; i++) {
      if (src[i].lastAt && memcmp(src[i].mac, info->mac, 6) == 0) {
        if (src[i].frames < 0xFFFF) src[i].frames++;
        src[i].lastAt = now; counted = true; break;
      }
      if (!src[i].lastAt) { if (freeSlot < 0) freeSlot = i; }
      else if (src[i].lastAt < src[oldest].lastAt) oldest = i;
    }
    if (!counted) {
      const int k = freeSlot >= 0 ? freeSlot : oldest;
      memcpy(src[k].mac, info->mac, 6); src[k].frames = 1; src[k].lastAt = now;
    }
    for (uint8_t k = 0; k < kExtra; k++) if (s_xUsed[k] && memcmp(s_xMac[k], info->mac, 6) == 0) { who = (uint8_t)(k + 1); break; }
    if (!who) return;
#else
    return;
#endif
  }
  const uint8_t next = (uint8_t)((s_wr + 1) % kQueueSize);
  if (next == s_rd) { s_dropped++; return; }
  Sample& s = q[s_wr];
  s.who = who;
  s.length = info->len > kMaxCsiBytes ? kMaxCsiBytes : info->len;
  s.rssi = info->rx_ctrl.rssi;
  s.fwi = info->first_word_invalid;
  s.shape = csiShape(info->rx_ctrl);
  s.frameLen = (uint16_t)info->rx_ctrl.sig_len;
  s.at = millis();
  memcpy(s.iq, info->buf, s.length);
  s_wr = next;
  s_accepted++;
}

static bool csiStart() {
  wifi_csi_config_t c = {};
#if CONFIG_IDF_TARGET_ESP32C5
  // ESP32Marauder's C5 recipe (as on the Monster C5): force the L-LTF shape
  // for every modulation, so the router's frames always carry the same 64
  // tones whatever rate they were sent at. 12-bit I/Q, no ACK dumps.
  c.enable = 1;
  c.acquire_csi_legacy = 1;
  c.acquire_csi_force_lltf = 1;
  c.acquire_csi_ht20 = 1;
  c.acquire_csi_ht40 = 1;
  c.acquire_csi_vht = 1;
  c.acquire_csi_su = 1;
  c.acquire_csi_mu = 1;
  c.acquire_csi_dcm = 1;
  c.acquire_csi_beamformed = 1;
  c.acquire_csi_he_stbc_mode = ESP_CSI_ACQUIRE_STBC_HELTF1;
  c.val_scale_cfg = 0;
  c.dump_ack_en = 0;
#else
  c.lltf_en = true;            // the legacy long training field only: 64 tones, every frame alike
  c.htltf_en = false;
  c.stbc_htltf2_en = false;
  c.ltf_merge_en = false;
  c.channel_filter_en = false; // keep neighbouring tones independent
  c.manu_scale = false;
  c.shift = 0;
#endif
  esp_err_t e;
  if ((e = esp_wifi_set_csi_rx_cb(csiCb, nullptr)) != ESP_OK) { note("csi cb: %s", esp_err_to_name(e)); return false; }
  if ((e = esp_wifi_set_csi_config(&c)) != ESP_OK) { note("csi config: %s", esp_err_to_name(e)); return false; }
  if ((e = esp_wifi_set_csi(true)) != ESP_OK) { note("csi on: %s", esp_err_to_name(e)); return false; }
  s_csiOn = true;
  return true;
}

static void csiStop() {
  if (!s_csiOn) return;
  esp_wifi_set_csi(false);
  esp_wifi_set_csi_rx_cb(nullptr, nullptr);
  s_csiOn = false;
}

#if SENSE_RICH
static void extraClear() {
  for (uint8_t k = 0; k < kExtra; k++) { s_xUsed[k] = false; s_x[k].used = false; }
  if (s_src) memset(s_src, 0, sizeof(Src) * kSrcSlots);
}
// The whole channel, for SCOPE: promiscuous with the detector muted.
static void promiscOn() {
  if (s_promisc || !s_src) return;
  g_sniffMuted = true;
  wifi_promiscuous_filter_t f = {};
  f.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
  esp_wifi_set_promiscuous_filter(&f);
  const esp_err_t e = esp_wifi_set_promiscuous(true);
  s_promisc = e == ESP_OK;
  note("listening to the channel for SCOPE: %s", esp_err_to_name(e));
}
static void promiscOff() {
  if (s_promisc) esp_wifi_set_promiscuous(false);
  s_promisc = false;
  g_sniffMuted = false;
}
// Every 2 s: drop the quiet ones, give free slots to the busiest unmodelled.
static void rankExtra(uint32_t now) {
  if (!s_src) return;
  for (uint8_t k = 0; k < kExtra; k++)
    if (s_x[k].used && now - s_x[k].lastAt > kEvictMs) { s_xUsed[k] = false; s_x[k].used = false; }
  struct Cand { uint8_t mac[6]; uint16_t frames; } cand[kSrcSlots];
  int n = 0;
  for (int i = 0; i < kSrcSlots; i++) {
    const uint16_t f = s_src[i].frames; s_src[i].frames = 0;
    if (!s_src[i].lastAt || !f) continue;
    if (now - s_src[i].lastAt > kEvictMs) { s_src[i].lastAt = 0; continue; }
    memcpy(cand[n].mac, s_src[i].mac, 6); cand[n].frames = f; n++;
  }
  for (int i = 1; i < n; i++) { Cand c = cand[i]; int j = i; while (j && cand[j - 1].frames < c.frames) { cand[j] = cand[j - 1]; j--; } cand[j] = c; }
  const uint16_t minFrames = (uint16_t)(kMinRate * kRankMs / 1000);
  for (int i = 0; i < n; i++) {
    if (cand[i].frames < minFrames) break;
    bool have = false;
    for (uint8_t k = 0; k < kExtra; k++) if (s_x[k].used && !memcmp(s_x[k].mac, cand[i].mac, 6)) have = true;
    if (have) continue;
    int slot = -1;
    for (uint8_t k = 0; k < kExtra; k++) if (!s_x[k].used && s_x[k].m) { slot = k; break; }
    if (slot < 0) break;
    Extra& x = s_x[slot];
    x.used = true; memcpy(x.mac, cand[i].mac, 6); x.accepted = 0; x.lastAt = now; x.shape.reset();
    x.m->reset(now);
    memcpy(s_xMac[slot], x.mac, 6); s_xUsed[slot] = true;
    if (priv()) note("path %d: a transmitter, %u readings in 2 s", slot + 1, (unsigned)cand[i].frames);
    else note("path %d: %02X:%02X:%02X:%02X:%02X:%02X, %u readings in 2 s", slot + 1, x.mac[0], x.mac[1], x.mac[2], x.mac[3], x.mac[4], x.mac[5], (unsigned)cand[i].frames);
  }
}
static void extraFuse(uint32_t now) {
  for (uint8_t k = 0; k < kExtra; k++) {
    Extra& x = s_x[k];
    if (!x.used || !x.m) continue;
    SenseStore::path((uint8_t)(k + 1), (uint16_t)((x.mac[4] << 8) | x.mac[5]), x.m->rssi(), x.m->rate(),
                     x.m->score(), x.m->percent(now), x.m->trust(), millis());
  }
}
#endif

// ---- The pings: the router's answers are what the radio measures ------------
// Sent from the loop on a raw socket, one every s_pingMs, the replies drained
// as they come. No task: esp_ping ran one, whose 3 KB stack had to come out of
// the heap in one piece. Made again on every join it broke the heap up until
// it could not start (the soak board, 27 rejoins); kept for the visit at 2 KB
// it overflowed after 29 minutes (a PANIC with the heap checker in "ping"; it
// peaks just over 2 KB when the link has trouble); kept at 3 KB the heap was
// broken up by the WiFi reconnects instead, and it still could not start
// (2026-11-09). A socket costs a few hundred bytes and needs no big block.
static raw_pcb* s_pcb = nullptr;       // lwIP's: only touched on its own task
static uint32_t s_pingGw = 0, s_pingAt = 0, s_pingSent = 0;
static uint16_t s_pingSeq = 0;
static const uint16_t PING_ID = 0x5351;   // "SQ"

static void stopPing() {
  s_pingGw = 0;
  tcpip_try_callback([](void*) { if (s_pcb) raw_remove(s_pcb); s_pcb = nullptr; }, nullptr);
}

static void startPing() {
  const IPAddress gw = WiFi.gatewayIP();
  s_pingGw = (uint32_t)gw;
  s_pingAt = millis();
  if (!s_pingGw) note("no router address yet: pinging once it comes in");
  else if (priv()) note("pinging the router every %lu ms", (unsigned long)s_pingMs);
  else note("pinging the router %s every %lu ms", gw.toString().c_str(), (unsigned long)s_pingMs);
}

// An answer came back: counted, its buffer straight back to the pool.
static uint8_t pingReply(void*, raw_pcb*, pbuf* p, const ip_addr_t*) {
  const uint8_t* b = (const uint8_t*)p->payload;
  const int ihl = (b[0] & 0x0f) * 4;
  if (p->len < ihl + (int)sizeof(icmp_echo_hdr)) return 0;
  const icmp_echo_hdr* h = (const icmp_echo_hdr*)(b + ihl);
  if (h->type != ICMP_ER || h->id != lwip_htons(PING_ID)) return 0;
  s_pingOk++;
  pbuf_free(p);
  return 1;
}
// Two at a time: the two answers, a millisecond apart, are how RoomSense knows
// the radio's noise from the room.
static void pingPair(void*) {
  if (!s_pcb) { s_pcb = raw_new(IP_PROTO_ICMP); if (!s_pcb) return; raw_recv(s_pcb, pingReply, nullptr); }
  ip_addr_t to = IPADDR4_INIT(s_pingGw);
  for (int k = 0; k < 2 && s_pingGw; k++) {
    pbuf* p = pbuf_alloc(PBUF_IP, sizeof(icmp_echo_hdr) + 1, PBUF_RAM);
    if (!p) return;
    icmp_echo_hdr* h = (icmp_echo_hdr*)p->payload;
    memset(h, 0, p->len);
    h->type = ICMP_ECHO; h->id = lwip_htons(PING_ID); h->seqno = lwip_htons(++s_pingSeq);
    h->chksum = inet_chksum(h, p->len);
    if (raw_sendto(s_pcb, p, &to) == ERR_OK) s_pingSent++;
    pbuf_free(p);
  }
}
// The loop only keeps the beat, a pair every 40 ms. Sending from here through a
// socket held the loop up 2 ms a ping, a tenth of its time (2026-12-27). Never
// a burst to make up for a stall: more than 100 ms behind starts afresh.
static void pingTick(uint32_t now) {
  // Joined before the router's address came in (seen on the C5: the first
  // join after a boot heard nothing for 8 s, 0 sent, 0 lost): ask again.
  if (!s_pingGw) {
    s_pingGw = (uint32_t)WiFi.gatewayIP();
    if (!s_pingGw) return;
    note("router address in: pinging now");
    s_pingAt = now;
  }
  if ((int32_t)(now - s_pingAt) < 0) return;
  s_pingAt = (int32_t)(now - s_pingAt) > 100 ? now : s_pingAt + s_pingMs * 2;
  tcpip_try_callback(pingPair, nullptr);
  // Lost ones, for the console: everything sent more than one answer behind.
  s_pingTimeout = s_pingSent > s_pingOk + 50 ? s_pingSent - s_pingOk - 50 : 0;
}

static void resetModels() {
  const uint32_t now = millis();
  if (!s_model) return;
  s_model->reset(now);
  s_wr = s_rd = 0; s_accepted = s_dropped = 0;
  s_score = s_rel = 0; s_rate = s_live = 0;
  s_state = SENSE_STATE_CAL; s_presence = false;
  s_lastFusionMs = now;
  specReset();
#if SENSE_RICH
  for (uint8_t k = 0; k < kExtra; k++) if (s_x[k].used && s_x[k].m) { s_x[k].m->reset(now); s_x[k].accepted = 0; }
  if (s_vit) s_vit->reset();
#endif
}

#if CONFIG_IDF_TARGET_ESP32C5
static const uint32_t kScanMaxMs = 10000;   // both bands: about 40 channels at 120 ms
#else
static const uint32_t kScanMaxMs = 6000;
#endif
static bool     s_scanning = false;
static uint32_t s_scanAt = 0;
static bool     s_scanRetried = false;
static uint8_t  s_pickBssid[6];
static bool     s_havePick = false;   // kept for the boot: the same access point next visit
static void beginJoin(const uint8_t* bssid, int channel);

static void startJoin() {
  if (!s_ssid[0]) return;
  csiStop(); s_haveAp = false;   // the ping socket stays: see startPing
#if SENSE_RICH
  promiscOff(); extraClear();
#endif
  esp_wifi_set_promiscuous(false);
  WiFi.disconnect(false, false);   // as the WiFi update does: the radio stays up for the detector
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  // Belt and braces for a join without a picked access point (see
  // pickAccessPoint): the library's default fast scan stops at the first
  // match (senseCydStop puts it back).
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  // 20 MHz only: told we cannot do 40, the router answers in 20 MHz frames,
  // every reading the same 64 tones (a 40 MHz one is longer than the queue's
  // 128 bytes, and its tones are laid out differently).
  if (!s_bwSaved) s_bwSaved = bwGet(s_bwBefore) == ESP_OK;
  bwSet(kBw20);
  // Without Bluetooth (a board short of memory boots sensing without it,
  // issue #175) the radio need not doze between beacons, and the readings
  // arrive on time rather than in bunches at each wake.
  if (!DetectionEngine::bleUp()) esp_wifi_set_ps(WIFI_PS_NONE);
  // NOT WIFI_PS_NONE: with Bluetooth enabled (NimBLE, its scan merely paused)
  // ESP-IDF aborts in pm_set_sleep_type ("should enable WiFi modem sleep when
  // both WiFi and Bluetooth are enabled"). The default modem sleep stays.
  s_discReason = 0;
  s_tryCount++;
  s_waiting = false;
  // Third try in a row: the radio itself restarted first. On the soak board a
  // join that kept answering "network not found" for minutes joined in a
  // second once the radio was started afresh (2026-11-09).
  if (s_failStreak >= 2) {
    note("restarting the radio before this try");
    esp_wifi_stop();
    delay(30);
    esp_wifi_start();
  }
  // One attempt per startJoin: the library's instant retries are what get a
  // board blocked. (It still retries once on a first connect, by itself.)
  WiFi.setAutoReconnect(false);
#if CONFIG_IDF_TARGET_ESP32C5
  esp_wifi_set_band_mode(WIFI_BAND_MODE_AUTO);   // a saved 5 GHz network is scanned for and joined too
#endif
  // First a look at every access point with this name (a scan of its own,
  // in the background: the loop keeps drawing), then the join, to the one
  // picked by its address. See pickAccessPoint. Passive: it listens for
  // beacons (about every 102 ms) rather than sending probe requests on every
  // channel -- see tools/check_emissions.sh. 13 channels at 120 ms each.
  if (s_scanning) esp_wifi_scan_stop();
  WiFi.scanDelete();
  s_scanRetried = false;
  s_scanning = WiFi.scanNetworks(true, false, true, 120) == WIFI_SCAN_RUNNING;
  s_scanAt = millis();
  s_mode = SENSE_MODE_JOINING; s_joinStartedMs = millis();
  if (!s_scanning) beginJoin(nullptr, 0);
  else note("looking for the nearest access point...");
}

// The access point to join, out of the scan: the strongest with this name,
// by its own address and channel. Joining by name alone let the radio take
// whichever answered first, and in a house with a mesh the T-Deck landed on
// a different one of three almost every time (-59, -69, -77 dBm, all channel
// 11; 2026-12-01) -- and on the far one an empty room read as MOTION. The
// one picked last time is kept unless another beats it by 6 dB, so two
// that are near level do not swap at every join.
static void pickAccessPoint() {
  const int n = WiFi.scanComplete();
  int best = -1, prev = -1, matches = 0;
  for (int i = 0; i < n; i++) {
    if (strcmp(WiFi.SSID(i).c_str(), s_ssid) != 0) continue;
    matches++;
    if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
    if (s_havePick && memcmp(WiFi.BSSID(i), s_pickBssid, 6) == 0) prev = i;
  }
  int take = best;
  if (prev >= 0 && best >= 0 && WiFi.RSSI(prev) + 6 >= WiFi.RSSI(best)) take = prev;
  if (take < 0) {
    note("no access point with that name in the scan (%d heard); joining by name", n < 0 ? 0 : n);
    WiFi.scanDelete();
    beginJoin(nullptr, 0);
    return;
  }
  memcpy(s_pickBssid, WiFi.BSSID(take), 6); s_havePick = true;
  const int ch = WiFi.channel(take), rssi = WiFi.RSSI(take);
  if (priv()) note("%d access point%s with this name; the strongest at %d dBm, channel %d", matches, matches == 1 ? "" : "s", rssi, ch);
  else note("%d access point%s with this name; taking %02X:%02X:%02X:%02X:%02X:%02X at %d dBm, channel %d%s", matches,
            matches == 1 ? "" : "s", s_pickBssid[0], s_pickBssid[1], s_pickBssid[2], s_pickBssid[3], s_pickBssid[4],
            s_pickBssid[5], rssi, ch, take == prev && take != best ? " (kept: within 6 dB of the best)" : "");
  uint8_t b[6]; memcpy(b, s_pickBssid, 6);
  WiFi.scanDelete();
  beginJoin(b, ch);
}

static void beginJoin(const uint8_t* bssid, int channel) {
  s_scanning = false;
#if CONFIG_IDF_TARGET_ESP32C5
  // The access point and its channel are known: straight there. Told to look
  // at every channel, the driver spent 10 s on both bands first, and most
  // joins were then refused (reason 2). This way the Marauder V8 joined 5 of
  // 5, on 2.4 and 5 GHz, in 1 to 2 s (2026-12-27).
  if (bssid) WiFi.setScanMethod(WIFI_FAST_SCAN);
#endif
  if (bssid) WiFi.begin(s_ssid, s_pass, channel, bssid);
  else       WiFi.begin(s_ssid, s_pass);
  s_joinStartedMs = millis();
  if (priv()) note("joining a saved network...");
  else note("joining \"%s\"...", s_ssid);
}

// When a refusal is final, and how soon the second try comes. Straight after
// a restart the C5's first join is often refused and the next one taken
// (Marauder V8, 2026-12-27), and going straight to the access point it has
// its answer in 2 s. After that everyone waits: 20 s, doubling.
#if CONFIG_IDF_TARGET_ESP32C5
static const uint32_t kRefusedMs = 5000, kFirstWaitMs = 2000;
#else
static const uint32_t kRefusedMs = 12000, kFirstWaitMs = 20000;
#endif

// Refused or timed out: stop, and come back after the next wait.
static void joinFailed(uint32_t now, const char* why) {
  const uint32_t wait = !s_failStreak ? kFirstWaitMs : s_failStreak >= 4 ? 300000UL : 20000UL << s_failStreak;
  if (s_failStreak < 255) s_failStreak++;
  s_havePick = false;   // the next try picks afresh: that one may be the trouble
  WiFi.disconnect(false, false);
  s_waiting = true; s_retryAt = now + wait;
  note("join %s (status %d, reason %u, try %u); next try in %lu s", why, (int)WiFi.status(),
       (unsigned)s_discReason, (unsigned)s_failStreak, (unsigned long)(wait / 1000));
}

static void onJoined() {
  const uint8_t* b = WiFi.BSSID();
  if (!b) return;
  s_waiting = false;   // the streak goes back to 0 only once readings flow (tickBody)
  s_staSince = s_lastReadingAt = millis();
  memcpy(s_apMac, b, 6);
  s_chan = (uint16_t)WiFi.channel();
  s_shape.reset(); s_shapeOther = 0;
  resetModels();
  s_haveAp = true;
  const bool csi = csiStart();
  // Joined either way: a CSI that will not start is reported once and the
  // screen shows LOW SIGNAL, rather than this running again every pass (each
  // failed esp_wifi_set_csi held the loop up for seconds).
  s_mode = SENSE_MODE_STA;
  startPing();
#if SENSE_RICH
  extraClear();
  promiscOn();
#endif
  if (priv()) note("joined: channel %u rssi %d csi %s heap %lu largest %lu", s_chan, WiFi.RSSI(), csi ? "on" : "FAILED",
                   (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  else note("joined: BSSID %02X:%02X:%02X:%02X:%02X:%02X channel %u rssi %d csi %s heap %lu",
            b[0], b[1], b[2], b[3], b[4], b[5], s_chan, WiFi.RSSI(), csi ? "on" : "FAILED", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

// ---- One transmitter, the router: the motion model's score into a state ------
static void fuse(uint32_t now) {
  const RoomSense& m = *s_model;
  s_rate = m.rate(); s_rssi = m.rssi(); s_score = m.score(); s_rel = m.trust();
  s_live = m.motion() <= 0 ? 0 : m.motion() > 10 ? 1000 : (uint16_t)(m.motion() * 100);
  const RoomSense::State st = m.state();
  s_state = m.learning() || st == RoomSense::STARTING ? SENSE_STATE_CAL : st == RoomSense::LOW_DATA ? SENSE_STATE_LOWDATA
          : st == RoomSense::MOVING ? SENSE_STATE_MOTION : SENSE_STATE_STILL;
  if (s_state == SENSE_STATE_MOTION) s_lastMotionMs = now;
  // Here: moving, breathing, or moved a moment ago.
  s_presence = s_state >= SENSE_STATE_STILL && (st >= RoomSense::HERE || (s_lastMotionMs && now - s_lastMotionMs < s_holdMs));
}

static void sendStatus(uint32_t now) {
  SenseReport r = {};
  r.upMs = now; r.score = s_score; r.state = s_state; r.rel = s_rel;
  r.cal = s_mode == SENSE_MODE_STA ? s_model->percent(now) : 0;
  r.mode = s_mode; r.rate = s_rate; r.chan = s_chan; r.live = s_live; r.rssi = s_rssi;
  r.drop = s_dropped; r.presence = s_presence;
  SenseStore::status(r, millis());
}

static void sendRouter(uint32_t now) {
  if (s_mode != SENSE_MODE_STA) return;
  SenseStore::router((uint16_t)((s_apMac[4] << 8) | s_apMac[5]), s_model->rssi(), s_model->rate(), s_model->score(), s_model->percent(now),
                     s_model->trust(), millis());
}

// Every 10 s on the console: the numbers a bench run needs, in one line.
static void sendStat(uint32_t now) {
  static uint32_t lastSeen = 0, lastAcc = 0, lastOk = 0, lastAt = 0, lastOther = 0;
  const uint32_t dt = now - lastAt ? now - lastAt : 1;
  const uint32_t seen = s_seen, acc = s_accepted, ok = s_pingOk, other = s_shapeOther;
  if (seen < lastSeen) lastSeen = 0;   // the counts start again when the models reset
  if (acc < lastAcc) lastAcc = 0;
  if (ok < lastOk) lastOk = 0;
  if (other < lastOther) lastOther = 0;
  char kindStr[24]; kindName(s_shape.locked, kindStr, sizeof kindStr);
  note("stat up %lu  csi_all %lu/s  csi_router %lu/s (%s, %lu/s other frames set aside)  ping_ok %lu/s  timeouts %lu  drop %lu  heap %lu min %lu big %lu",
       (unsigned long)(now / 1000),
       (unsigned long)((seen - lastSeen) * 1000UL / dt), (unsigned long)((acc - lastAcc) * 1000UL / dt),
       kindStr, (unsigned long)((other - lastOther) * 1000UL / dt),
       (unsigned long)((ok - lastOk) * 1000UL / dt), (unsigned long)s_pingTimeout, (unsigned long)s_dropped,
       (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap(),
       (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  lastSeen = seen; lastAcc = acc; lastOk = ok; lastOther = other; lastAt = now;
}

static void help() {
  note("SENSE <cmd>: cal | hold <ms> | pingms <ms> | rates | stat | shapes | rejoin | joins | wrongpass | help");
}

static void command(char* line) {
  while (*line == ' ') line++;
  if (!*line) return;
  char* sp = strchr(line, ' ');
  char* arg = nullptr;
  if (sp) { *sp = 0; arg = sp + 1; while (*arg == ' ') arg++; }
  if (!strcasecmp(line, "cal")) {
    if (s_model) s_model->recal(millis());
    note("learning the empty room: 10 s");
  } else if (!strcasecmp(line, "hold")) {
    const long v = arg ? atol(arg) : -1;
    if (v < 0 || v > 120000) { note("hold 0..120000 ms (now %lu)", (unsigned long)s_holdMs); return; }
    s_holdMs = (uint32_t)v; note("presence hold %lu ms", (unsigned long)s_holdMs);
  } else if (!strcasecmp(line, "pingms")) {
    const long v = arg ? atol(arg) : 0;
    if (v < 5 || v > 1000) { note("pingms 5..1000 (now %lu)", (unsigned long)s_pingMs); return; }
    s_pingMs = (uint32_t)v; if (s_mode == SENSE_MODE_STA) startPing();
  } else if (!strcasecmp(line, "rates")) {
    if (!s_model) { note("HUMAN SENSING is not open"); return; }
    note("router %u/s rssi %d state %u score %u trust %u motion %.2f (floor %.2f) still %.3f (floor %.3f)", s_model->rate(), s_model->rssi(), (unsigned)s_model->state(),
         s_model->score(), s_model->trust(), s_model->motion(), s_model->motionFloor(), s_model->still(), s_model->stillFloor());
#if defined(SQW_WIFI_GUARD)
    { extern volatile uint32_t g_wifiMislabeled; note("mislabeled packets skipped: %lu", (unsigned long)g_wifiMislabeled); }
#endif
    sendStat(millis());
  } else if (!strcasecmp(line, "stat")) {
    sendStat(millis());
  } else if (!strcasecmp(line, "shapes")) {
    // The router's frames by kind over the last few seconds (the counts fade
    // by a quarter a second), and the one the readings are held to.
    char line2[160]; int o = 0; char nm[24];
    for (uint8_t k = 0; k < KindLock::kSlots; k++) {
      if (!s_shape.n[k]) continue;
      kindName(s_shape.key[k], nm, sizeof nm);
      o += snprintf(line2 + o, sizeof line2 - o, "%s %u  ", nm, (unsigned)s_shape.n[k]);
      if (o >= (int)sizeof line2 - 1) break;
    }
    kindName(s_shape.locked, nm, sizeof nm);
    note("router frames: %s-> using %s", o ? line2 : "none  ", nm);
  } else if (!strcasecmp(line, "rejoin")) {
    // Bench: leave and join again (scan, pick, join), to see where it lands.
    note("bench: joining again"); startJoin();
  } else if (!strcasecmp(line, "joins")) {
    note("joins %lu  radio drops %lu  last reason %u", (unsigned long)s_tryCount, (unsigned long)s_discCount, (unsigned)s_discReason);
  } else if (!strcasecmp(line, "wrongpass")) {
    // Bench only: join with a password that cannot be right, to watch how
    // often a refused board knocks. The real one is forgotten until the
    // screen is opened again.
    strncpy(s_pass, "squachwatch-wrong-password", sizeof s_pass - 1);
    note("bench: joining with a wrong password");
    startJoin();
  } else if (!strcasecmp(line, "help") || !strcmp(line, "?")) {
    help();
  } else {
    note("unknown: %s", line); help();
  }
}

// One pass of the engine: the join, the readings into the models, the screen's numbers.
static void tickBody(uint32_t now) {
  if (!s_model || !s_queue) return;   // no memory at the start: nothing to run
  if (s_mode == SENSE_MODE_JOINING) {
    const uint32_t jt = millis() - s_joinStartedMs;
    const wl_status_t st = WiFi.status();
    if (s_scanning) {
      // The scan, then the join. 13 channels at 120 ms is under 2 s; one
      // that has not finished in kScanMaxMs joins by name instead.
      // A scan that failed or heard nothing at all (2 of 21 on the T-Deck,
      // straight after leaving the last link) gets one more go before the
      // join falls back to the name.
      const int sc = WiFi.scanComplete();
      if (sc != WIFI_SCAN_RUNNING && sc <= 0 && !s_scanRetried) {
        s_scanRetried = true;
        WiFi.scanDelete();
        if (WiFi.scanNetworks(true, false, true, 120) == WIFI_SCAN_RUNNING) { s_scanAt = millis(); note("the scan heard nothing; once more"); }
        else pickAccessPoint();
      }
      else if (sc != WIFI_SCAN_RUNNING) pickAccessPoint();
      else if (millis() - s_scanAt > kScanMaxMs) { note("the scan did not finish; joining by name"); WiFi.scanDelete(); beginJoin(nullptr, 0); }
    }
    else if (s_waiting) { if ((int32_t)(now - s_retryAt) >= 0) startJoin(); }
    else if (st == WL_CONNECTED) onJoined();
    // The router said no, or the network is not there: done after the
    // library's one retry has had its few seconds.
    // (Reason 8 is our own WiFi.disconnect() in startJoin, arriving late: not a refusal.)
    else if (s_discReason && s_discReason != 8 && jt > kRefusedMs && (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL || st == WL_DISCONNECTED || st == WL_IDLE_STATUS))
      joinFailed(now, "refused");
    else if (jt > 20000) joinFailed(now, "timed out");
  } else if (s_mode == SENSE_MODE_STA && WiFi.status() != WL_CONNECTED) {
    // The first loss rejoins at once; a board that keeps losing it backs off.
    if (!s_failStreak) { note("link lost (reason %u), rejoining", (unsigned)s_discReason); startJoin(); }
    else { s_mode = SENSE_MODE_JOINING; joinFailed(now, "lost"); }
  } else if (s_mode == SENSE_MODE_STA && s_csiOn && (int32_t)(now - s_lastReadingAt) > 8000) {
    // Joined but deaf: no reading from the router for 8 s (a router that
    // restarted looks the same). Join again, after the back-off's wait.
    note("joined but no readings for 8 s (%lu ping timeouts)", (unsigned long)s_pingTimeout);
    s_mode = SENSE_MODE_JOINING;
    joinFailed(now, "deaf");
  } else if (s_mode == SENSE_MODE_STA && s_failStreak && now - s_staSince > 30000 && (int32_t)(now - s_lastReadingAt) < 2000) {
    s_failStreak = 0;   // 30 s of readings: the next trouble starts the waits afresh
  }
  if (s_mode == SENSE_MODE_STA) pingTick(now);

  while (s_rd != s_wr) {
    Sample& s = s_queue[s_rd];
#if SENSE_RICH
    if (s.who) {
      Extra& x = s_x[s.who - 1];
      if (x.used && x.m) {
        const uint16_t k = kindOf(s.shape, 0);
        x.shape.note(k); x.lastAt = s.at;
        if (x.shape.accept(k)) { x.m->add(s.iq, s.length, s.rssi, s.at); x.accepted++; }
      }
      s_rd = (uint8_t)((s_rd + 1) % kQueueSize);
      continue;
    }
#endif
    s_lastReadingAt = now;   // heard, whatever its shape: not deaf
    const uint16_t kind = kindOf(s.shape, s.frameLen);
    s_shape.note(kind);
    if (!s_shape.accept(kind)) { s_shapeOther++; s_rd = (uint8_t)((s_rd + 1) % kQueueSize); continue; }
#if SENSE_RICH
#if CONFIG_IDF_TARGET_ESP32C5
    if (s_vit) s_vit->addSample(s.iq, s.length, s.fwi);
#else
    if (s_vit) s_vit->addSample8(s.iq, s.length);
#endif
#endif
    s_model->add(s.iq, s.length, s.rssi, s.at);
    specAdd(s.iq, s.length);
    s_rd = (uint8_t)((s_rd + 1) % kQueueSize);
  }
#if SENSE_RICH
  if (s_vit && s_mode == SENSE_MODE_STA) {
    float c1, c2; uint8_t n, q;
    if (s_vit->tick(now, c1, c2, n, q)) Vitals::feed(c1, q);
  }
  if (s_mode == SENSE_MODE_STA && now - s_lastRankMs >= kRankMs) { s_lastRankMs = now; rankExtra(now); }
#endif
  if (s_mode == SENSE_MODE_STA) specTick(now);

  if (s_model->tick(now)) fuse(now);
#if SENSE_RICH
  for (Extra& x : s_x) if (x.used && x.m) x.m->tick(now);
#endif
  if (now - s_lastFusionMs >= 1000) {
    s_lastFusionMs = now;
    const uint16_t was = s_shape.locked;
    char a[24], b[24];
    if (s_shape.review()) {
      kindName(was, a, sizeof a); kindName(s_shape.locked, b, sizeof b);
      note("the router's readings: %s -> %s frames, calibrating again", a, b);
      resetModels();
    } else if (was == KIND_NONE && s_shape.locked != KIND_NONE) {
      kindName(s_shape.locked, b, sizeof b);
      note("the router's readings: %s frames", b);
    }
#if SENSE_RICH
    for (uint8_t k = 0; k < kExtra; k++)
      if (s_x[k].used && s_x[k].m && s_x[k].shape.review()) { s_x[k].m->reset(now); s_x[k].accepted = 0; }
#endif
    sendRouter(now);
#if SENSE_RICH
    extraFuse(now);
#endif
    static uint8_t statTick = 0;
    if (++statTick >= 10) { statTick = 0; sendStat(now); }
  }
  if (now - s_lastLineMs >= 1000 / SENSE_LINE_HZ) {
    s_lastLineMs = now;
    sendStatus(now);
  }
}

static void onWifiEvent(WiFiEvent_t e, WiFiEventInfo_t info) {
  if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) { s_discReason = info.wifi_sta_disconnected.reason; s_discCount++; }
}

// ---- The app's side (include/sense_cyd.h) -----------------------------------
// The screen's RECAL and the console's SENSE <cmd> land here.
void senseCydCommand(const char* cmd) {
  char b[160];
  strncpy(b, cmd, sizeof b - 1); b[sizeof b - 1] = 0;
  command(b);
}

// The detector has already let go of the radio (startUpdateRadio). ssid
// empty: nothing to join, and the screen says ADD WIFI.
static bool s_noMemory = false;   // the buffers could not be had: see senseCydNoMemory()
void senseCydStart(const char* ssid, const char* pass) {
  if (s_running) return;
  static wifi_event_id_t evId = 0;
  if (!evId) evId = WiFi.onEvent(onWifiEvent);
  strncpy(s_ssid, ssid ? ssid : "", sizeof s_ssid - 1); s_ssid[sizeof s_ssid - 1] = 0;
  strncpy(s_pass, pass ? pass : "", sizeof s_pass - 1); s_pass[sizeof s_pass - 1] = 0;
  s_running = true;
  s_noMemory = false;
  if (!s_queue) s_queue = (Sample*)SenseArena::alloc(sizeof(Sample) * kQueueSize);
  if (!s_model) s_model = (RoomSense*)SenseArena::alloc(sizeof(RoomSense));
  if (!s_queue || !s_model) {
    note("HUMAN SENSING: NO MEMORY (queue %s, model %s, largest block %lu)", s_queue ? "ok" : "no",
         s_model ? "ok" : "no", (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    SenseArena::release(s_queue); s_queue = nullptr;
    dropModel();
    s_noMemory = true;   // the status line says NO MEMORY rather than WAIT forever
    return;   // running, so the loop does not ask again; tickBody does nothing
  }
  specBegin();
#if SENSE_RICH
  if (!s_src) s_src = (Src*)calloc(kSrcSlots, sizeof(Src));
  for (uint8_t k = 0; k < kExtra; k++) if (!s_x[k].m) s_x[k].m = new (std::nothrow) RoomSense();
  extraClear();
  note("SCOPE paths: %s", s_src && s_x[kExtra - 1].m ? "on" : "NO MEMORY");
#endif
  s_lastLineMs = s_lastFusionMs = millis();
  s_mode = SENSE_MODE_OFF;
  resetModels();
  note("HUMAN SENSING on: heap %lu, largest block %lu", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
       (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  if (s_ssid[0]) startJoin();
  else note("no saved WiFi network: add one in SETTINGS > WIFI NETWORKS");
}

// Leave the radio the way the WiFi update leaves it: no association, no CSI,
// no ping. The caller hands it back to the detector (stopUpdateRadio).
void senseCydStop() {
  if (!s_running) return;
  if (s_scanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); s_scanning = false; }
  stopPing(); csiStop(); s_haveAp = false;
#if SENSE_RICH
  promiscOff();
  senseCydVitals(false);
#endif
  WiFi.disconnect(false, false);
  WiFi.setAutoReconnect(true);   // the library's default, for whatever uses WiFi next
  WiFi.setScanMethod(WIFI_FAST_SCAN);   // ...and the rest of startJoin's, too
  if (s_bwSaved) { bwSet(s_bwBefore); s_bwSaved = false; }
  esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  stopPing(); s_pingGw = 0;
  s_failStreak = 0; s_waiting = false;
  memset(s_pass, 0, sizeof s_pass);
  s_mode = SENSE_MODE_OFF; s_running = false;
  specEnd();
  // csiStop() took the callback away first, so nothing writes the queue now.
  Sample* q = s_queue; s_queue = nullptr; SenseArena::release(q);
  dropModel();
#if SENSE_RICH
  extraClear();
  for (uint8_t k = 0; k < kExtra; k++) { delete s_x[k].m; s_x[k].m = nullptr; }
  free(s_src); s_src = nullptr;
#endif
  note("HUMAN SENSING off: heap %lu, %lu readings dropped", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned long)s_dropped);
}

volatile uint8_t g_senseConsole = 0;
void senseCydTick() { if (s_running) tickBody(millis()); }
bool senseCydRunning() { return s_running; }
const char* senseCydNetwork() { return s_ssid; }
bool senseCydNoMemory() { return s_noMemory; }
uint16_t senseCydReason() { return s_discReason; }
uint16_t senseCydRetryIn() {
  if (!s_running || s_mode != SENSE_MODE_JOINING || !s_waiting) return 0;
  const int32_t left = (int32_t)(s_retryAt - millis());
  return left > 0 ? (uint16_t)((left + 999) / 1000) : 0;
}
uint8_t senseCydMode() { return s_mode; }
// Only the Tab5 has a choice of radio. The emulator can pretend, for a look at
// the Tab5's screens (SQUACHSIM_MONSTER=1).
const char* senseCydRadio() {
#ifndef ARDUINO
    if (getenv("SQUACHSIM_MONSTER")) return atoi(getenv("SQUACHSIM_MONSTER")) ? "MONSTER C5" : "TAB5 C6";
#endif
    return "";
}
const char* senseCydRadioInfo() {
#ifndef ARDUINO
    if (getenv("SQUACHSIM_MONSTER") && atoi(getenv("SQUACHSIM_MONSTER"))) return "1.4.2,58:E6:C5:00:12:34,1,6,park,0";
#endif
    return "";
}

#if SENSE_RICH
// VITALS asks every frame it is up: on allocates the chest signal (~116 KB of
// PSRAM) and the screen's buffers, off gives them back.
void senseCydVitals(bool on) {
  if (on && !s_vit && s_running) {
    s_vit = new (std::nothrow) CsiVitals();
    if (!s_vit || !s_vit->begin() || !Vitals::begin(millis())) {
      note("VITALS: no memory for the chest signal (PSRAM free %lu)", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
      delete s_vit; s_vit = nullptr; Vitals::end();
      return;
    }
    note("VITALS on: chest signal from the router");
  } else if (!on && s_vit) {
    delete s_vit; s_vit = nullptr;
    Vitals::end();
    note("VITALS off");
  }
}
#endif
#endif  // SENSE_CYD_APP
