// CSI human sensing on the M5Stack AtomS3 Lite (ESP32-S3) -- the sensing
// radio as a standalone board.
//
// Port of ../../tools/tab5-c6/sense/sense_c6.cpp (the sensing radio on
// the Tab5's OWN ESP32-C6, riding on the ESP-Hosted slave). Same job: watch
// the WiFi channel's shape (CSI), one motion model per busy transmitter,
// up to 4, fused into a 0-100 score, sense_proto.h lines ten times a second.
//
// What is different, and why:
//   - The ESP-Hosted link is a console. Lines go to BOTH transports, each
//     newline-terminated as on the Monster C5's UART: the USB-Serial-JTAG
//     (USB-C, the bench terminal and flashing) and the Grove UART
//     (TX GPIO1, RX GPIO2, 115200 -- the Cardputer Zero's Grove). Commands
//     come in on either.
//   - The station is ours, not the tablet's: `join <ssid> <pass>` saves the
//     network in NVS, connects, and pings the gateway 50 times a second
//     (esp_netif_ping); the router is held as the first target, the channel
//     is the network's. `forget` drops it, back to parked.
//   - The S3's CSI samples are two bytes per tone, imaginary then real
//     (IDF 5.x S3 WiFi driver docs), i.e. the model's SIGNED_8_IMAG_REAL,
//     with lengths 104/112/228 on 2.4 GHz (52/56/114 tones). The S3's
//     hardware limitation is the driver's first_word_invalid: the first four
//     bytes of a sample are garbage; the model takes the flag per sample.
//   - The S3 has an FPU and ~500 KB of SRAM: the maths is the same, in hard
//     floats, and VITALS' window lives on this board (no frames-only mode).
//   - 2.4 GHz only, as the C6 radio: park takes 1-14.
//
// The model is ESP32Marauder's CsiMotionModel (MIT License, Copyright (c)
// 2020 Just Call Me Koko, https://github.com/justcallmekoko/ESP32Marauder),
// see csi_motion_model.h.
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/uart.h>
#include <esp_event.h>
#include <nvs_flash.h>
#include "hal/usb_serial_jtag_ll.h"
#include <lwip/netif.h>
#include <lwip/sockets.h>
#include <lwip/ip_addr.h>
#include <lwip/ip4_addr.h>
#include <math.h>
#include <new>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sense_proto.h"
#include "csi_motion_model.h"
#include "csi_vitals.h"

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "dev"
#endif

static const char* TAG = "sense";

// ---- Tunables (the C5/C6's) --------------------------------------------------
static const uint8_t  kQueueSize   = 32;
static const uint16_t kMaxCsiBytes = 256;   // 114 tones x 2 (2.4 GHz max); S3: imag,real per tone
static const uint8_t  kMaxTargets  = 4;
static const uint8_t  kSourceSlots = 16;
static const uint32_t kRankMs      = 2000;
static const uint32_t kEvictMs     = 10000;
static const uint16_t kMinRatePerS = 2;
static const uint32_t kInfoMs      = 60000;
static const uint32_t kBenchMs     = 10000;
static const uint8_t  kLayouts     = 4;      // tone layouts counted per target
static const uint32_t kMinGapMs    = 20;    // at most one reading per target every 20 ms
static const uint32_t kPingMs      = 20;    // 50 pings a second, the CYD's rate

// The Grove UART: the Cardputer Zero's Grove pins (3V3, GND, TX, RX).
static const int      kGroveUart   = 2;
static const int      kGroveTx     = 1;     // S3 TX -> the CM0's Grove RX (white)
static const int      kGroveRx     = 2;     // S3 RX <- the CM0's Grove TX (yellow)

// ---- CSI sample queue (filled in the WiFi task, drained in our task) ---------
struct Sample {
  uint16_t length;
  int8_t   rssi;
  bool     first_word_invalid;
  uint8_t  mac[6];
  uint8_t  channel;
  uint32_t at;
  int8_t   iq[kMaxCsiBytes];
};
static Sample            s_queue[kQueueSize];
static volatile uint8_t  s_wr = 0, s_rd = 0;
static volatile uint32_t s_accepted = 0, s_dropped = 0, s_seen = 0;

struct Source { uint8_t mac[6]; volatile uint16_t frames; uint32_t lastAt; };
static Source s_sources[kSourceSlots];

// ---- Targets -----------------------------------------------------------------
struct Target {
  bool     used;
  uint8_t  mac[6];
  uint32_t accepted, dropped, lastAt;
  uint32_t queuedAt;   // the callback's last queued reading (kMinGapMs)
  // The tone layouts this transmitter's samples arrive in (by CSI length),
  // and the one the model is fed. On the S3, as on the C6, the same
  // transmitter can send more than one (20 vs 40 MHz).
  uint16_t layoutLen[kLayouts];
  uint32_t layoutN[kLayouts];
  uint16_t lockedLen;
  uint32_t otherLayout;
  CsiMotionModel model;
};
static Target s_targets[kMaxTargets];
// STATION: the router we joined, held in a target slot for good.
static bool    s_havePin = false;
static uint8_t s_pin[6];
static bool isPinned(const uint8_t* mac) { return s_havePin && memcmp(mac, s_pin, 6) == 0; }

// ---- State -------------------------------------------------------------------
static uint8_t  s_mode = SENSE_MODE_OFF;
static uint16_t s_chan = 6;
static uint32_t s_windowMs = 1000, s_calMs = 30000, s_holdMs = 15000;
static uint32_t s_lastMotionMs = 0;
static bool     s_presence = false;
static uint8_t  s_raw = 0;
static bool     s_csiOn = false, s_promisc = false;

// The saved network (NVS) and its state.
static char     s_ssid[64] = {}, s_pass[64] = {};
static bool     s_haveNet = false;    // saved, want to be joined
static bool     s_joined = false;     // connected + IP
static uint8_t  s_gwBssid[6];
static esp_netif_t* s_netif = nullptr;

// VITALS: follow the pinned router when joined, the busiest transmitter parked.
static bool      s_vitals = false;
static CsiVitals* s_vit = nullptr;
static int       s_vitTarget = -1;
static uint8_t   s_vitMac[6];
static uint32_t  s_vitFrames = 0;
static uint32_t  s_fitUsLast = 0, s_fitUsMax = 0;

// Fused output.
static uint8_t  s_score = 0, s_amp = 0, s_phase = 0, s_corr = 0, s_rel = 0, s_state = SENSE_STATE_CAL;
static uint16_t s_rate = 0, s_live = 0;
static int8_t   s_rssi = -127;
static uint8_t  s_motionVotes = 0, s_stillVotes = 0;
static uint32_t s_startedMs = 0, s_lastLineMs = 0, s_lastRankMs = 0, s_lastInfoMs = 0, s_lastFusionMs = 0, s_lastBenchMs = 0;
static uint64_t s_busyUs = 0;
static uint32_t s_wallUs0 = 0;

static uint32_t now_ms() { return (uint32_t)(esp_timer_get_time() / 1000); }

// ---- Lines out: both transports, newline-terminated --------------------------
// USB TX in "basic" mode (no driver!): the ROM CDC-ACM console owns the
// USB-Serial-JTAG peripheral, and installing the usb_serial_jtag driver on
// top of it wedges the link (no more output at all). Write the TX FIFO
// directly, exactly like the console VFS does; drop the line if no host
// drains it within 50 ms.
static void usbOut(const char* s, size_t n) {
  const int64_t t0 = esp_timer_get_time();
  size_t i = 0;
  for (; i < n; i++) {
    if (usb_serial_jtag_ll_txfifo_writable()) {
      usb_serial_jtag_ll_write_txfifo((const uint8_t*)s + i, 1);
      continue;
    }
    if (esp_timer_get_time() - t0 > 50 * 1000) return;  // no host: drop
  }
}
static void outLine(const char* s) {
  size_t n = strlen(s);
  while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) n--;
  if (!n) return;
  const char nl = '\n';
  uart_write_bytes(kGroveUart, (const uint8_t*)s, n);
  uart_write_bytes(kGroveUart, (const uint8_t*)&nl, 1);
  usbOut(s, n);
  usbOut(&nl, 1);
}
static void outf(const char* fmt, ...) {
  char b[SENSE_LINE_MAX + 64];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  outLine(b);
}
static void note(const char* fmt, ...) {
  char b[200];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  outf("# %s", b);
  ESP_LOGI(TAG, "%s", b);
}

// ---- The CSI callback: decide fast, copy, go ---------------------------------
static void IRAM_ATTR csiCb(void* ctx, wifi_csi_info_t* info) {
  (void)ctx;
  if (!info || !info->buf || info->len < 16) return;
  s_seen++;
  const uint32_t now = now_ms();
  int freeSlot = -1, oldest = 0;
  bool counted = false;
  for (int i = 0; i < kSourceSlots; i++) {
    if (s_sources[i].lastAt && memcmp(s_sources[i].mac, info->mac, 6) == 0) {
      if (s_sources[i].frames < 0xFFFF) s_sources[i].frames++;
      s_sources[i].lastAt = now; counted = true; break;
    }
    if (!s_sources[i].lastAt) { if (freeSlot < 0) freeSlot = i; }
    else if (s_sources[i].lastAt < s_sources[oldest].lastAt) oldest = i;
  }
  if (!counted) {
    const int slot = freeSlot >= 0 ? freeSlot : oldest;
    memcpy(s_sources[slot].mac, info->mac, 6);
    s_sources[slot].frames = 1; s_sources[slot].lastAt = now;
  }
  int want = -1;
  for (int i = 0; i < kMaxTargets; i++)
    if (s_targets[i].used && memcmp(s_targets[i].mac, info->mac, 6) == 0) { want = i; break; }
  if (want < 0) return;
  // The router we ping is exempt: its replies are the stream we asked for,
  // ~50 a second, and with its beacons in between the cap threw a third of
  // them away (31/s modelled of 50 pings, bench 2026-11-17, C6).
  if (!isPinned(s_targets[want].mac) && now - s_targets[want].queuedAt < kMinGapMs) return;   // counted above, not modelled
  s_targets[want].queuedAt = now;
  const uint8_t next = (uint8_t)((s_wr + 1) % kQueueSize);
  if (next == s_rd) { s_dropped++; return; }
  Sample& s = s_queue[s_wr];
  s.length = info->len > kMaxCsiBytes ? kMaxCsiBytes : info->len;
  s.rssi = info->rx_ctrl.rssi;
  s.first_word_invalid = info->first_word_invalid;
  s.channel = info->rx_ctrl.channel;
  s.at = now;
  memcpy(s.mac, info->mac, 6);
  memcpy(s.iq, info->buf, s.length);
  s_wr = next;
  s_accepted++;
}

// ---- Radio -------------------------------------------------------------------
static bool csiStart() {
  // The S3's WiFi is b/g/n (no HE): its csi config picks which training
  // fields to turn into tone samples. esp_wifi_set_csi_config refuses a set
  // it cannot do; widest first, narrower until one takes.
  struct Try { const char* name; int lltf, htltf, stbc, merge; } tries[] = {
    { "lltf+htltf+stbc+merge", 1, 1, 1, 1 },
    { "lltf+htltf",            1, 1, 0, 0 },
    { "htltf",                 0, 1, 0, 0 },
    { "lltf",                  1, 0, 0, 0 },
  };
  esp_err_t e;
  if ((e = esp_wifi_set_csi_rx_cb(csiCb, nullptr)) != ESP_OK) { note("csi cb: %s", esp_err_to_name(e)); return false; }
  const char* took = nullptr;
  for (const Try& t : tries) {
    wifi_csi_config_t config = {};
    config.lltf_en = t.lltf;
    config.htltf_en = t.htltf;
    config.stbc_htltf2_en = t.stbc;
    config.ltf_merge_en = t.merge;
    config.channel_filter_en = true;   // smooth the neighbours (the engine pairs them anyway)
    config.manu_scale = false;         // auto-scale; the engine normalises
    config.shift = 0;
    e = esp_wifi_set_csi_config(&config);
    if (e == ESP_OK) { took = t.name; break; }
    note("csi config %s: %s", t.name, esp_err_to_name(e));
  }
  if (!took) { note("csi config: nothing the S3 accepts"); return false; }
  if ((e = esp_wifi_set_csi(true)) != ESP_OK) { note("csi on: %s", esp_err_to_name(e)); return false; }
  s_csiOn = true;
  note("csi on: %s", took);
  return true;
}

static void csiStop() {
  if (!s_csiOn) return;
  esp_wifi_set_csi(false);
  esp_wifi_set_csi_rx_cb(nullptr, nullptr);
  s_csiOn = false;
}

static void promiscOff() { s_promisc = false; esp_wifi_set_promiscuous(false); }

static void clearTargets() {
  for (int i = 0; i < kMaxTargets; i++) s_targets[i].used = false;
  memset(s_sources, 0, sizeof s_sources);
  s_wr = s_rd = 0; s_accepted = s_dropped = s_seen = 0;
  s_score = s_amp = s_phase = s_corr = s_rel = 0; s_rate = s_live = 0; s_rssi = -127;
  s_motionVotes = s_stillVotes = 0; s_state = SENSE_STATE_CAL;
  s_startedMs = now_ms(); s_lastFusionMs = s_startedMs;
}

static void stopAll() {
  csiStop();
  promiscOff();
  clearTargets();
  s_havePin = false;
  s_mode = SENSE_MODE_OFF;
  s_presence = false;
}

static bool startPark(uint16_t chan) {
  if (chan < 1 || chan > 14) { note("park: channel 1-14 on this radio (2.4 GHz only)"); return false; }
  stopAll();
  esp_err_t e = esp_wifi_set_channel((uint8_t)chan, WIFI_SECOND_CHAN_NONE);
  if (e != ESP_OK) { note("channel %u refused: %s", chan, esp_err_to_name(e)); return false; }
  s_chan = chan;
  wifi_promiscuous_filter_t f = { .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA };
  esp_wifi_set_promiscuous_filter(&f);
  if ((e = esp_wifi_set_promiscuous(true)) != ESP_OK) { note("promiscuous: %s", esp_err_to_name(e)); return false; }
  s_promisc = true;
  if (!csiStart()) return false;
  s_mode = SENSE_MODE_PARK;
  note("park: channel %u (2.4 GHz), modelling the %u busiest transmitters", chan, kMaxTargets);
  return true;
}

// We are joined and have an IP: the router's ping replies are the steady
// stream sensing wants; promiscuous adds the other transmitters, as parked.
static void startStation() {
  csiStop();
  clearTargets();
  memcpy(s_pin, s_gwBssid, 6); s_havePin = true;
  wifi_promiscuous_filter_t f = { .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA };
  esp_err_t e = esp_wifi_set_promiscuous_filter(&f);
  if (e != ESP_OK) note("station: promisc filter %s", esp_err_to_name(e));
  if ((e = esp_wifi_set_promiscuous(true)) != ESP_OK) { note("station: promiscuous %s (the router alone, then)", esp_err_to_name(e)); return; }
  s_promisc = true;
  if (!csiStart()) return;
  Target& t = s_targets[0];
  t.used = true; memcpy(t.mac, s_gwBssid, 6); t.accepted = t.dropped = 0; t.lastAt = now_ms();
  memset(t.layoutLen, 0, sizeof t.layoutLen); memset(t.layoutN, 0, sizeof t.layoutN);
  t.lockedLen = 0; t.otherLayout = 0;
  t.model.reset(now_ms(), s_calMs, s_windowMs);
  s_mode = SENSE_MODE_STA;
  note("station: the router %02X:%02X:%02X:%02X:%02X:%02X on channel %u, and the 3 busiest others",
       s_gwBssid[0], s_gwBssid[1], s_gwBssid[2], s_gwBssid[3], s_gwBssid[4], s_gwBssid[5], s_chan);
}

// ---- The pings: the router's answers are what the radio measures ------------
// Sent from the sense loop on a raw socket, one every kPingMs, the replies
// drained as they come. No task: upstream's CYD notes the task's 3 KB stack
// had to come out of the heap, and it overflowed after 29 minutes.
static int      s_icmp = -1;
static uint32_t s_pingGw = 0, s_pingAt = 0, s_pingSent = 0, s_pingRx = 0;
static uint16_t s_pingSeq = 0;
static const uint16_t PING_ID = 0x5351;   // "SQ"

static uint16_t icmpCksum(const uint8_t* p, size_t n) {
  uint32_t s = 0;
  for (size_t i = 0; i + 1 < n; i += 2) s += (p[i] << 8) | p[i + 1];
  if (n & 1) s += p[n - 1] << 8;
  while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
  return (uint16_t)~s;
}

static void stopPing() {
  if (s_icmp >= 0) { lwip_close(s_icmp); s_icmp = -1; }
  s_pingGw = 0;
}
static void startPing(uint32_t gw) {
  if (!gw) { note("ping: no gateway address"); return; }
  stopPing();
  s_pingGw = gw;
  s_icmp = lwip_socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
  if (s_icmp < 0) { s_pingGw = 0; note("ping socket failed"); return; }
  int nb = 1; lwip_ioctl(s_icmp, FIONBIO, &nb);
  s_pingAt = now_ms();
  note("pinging the router every %lu ms", (unsigned long)kPingMs);
}
static void pingTick(uint32_t now) {
  if (s_icmp < 0 || !s_pingGw) return;
  // Drain the replies: they matter to the CSI callback, not to us, but the
  // socket buffer is small and a full one drops sends.
  uint8_t rb[128];
  while (lwip_recvfrom(s_icmp, rb, sizeof rb, 0, nullptr, nullptr) > 0) s_pingRx++;
  if ((int32_t)(now - s_pingAt) < (int32_t)kPingMs) return;
  s_pingAt = now;   // (a stall just loses pings, never a burst)
  uint8_t p[28];
  memset(p, 0, sizeof p);
  p[0] = 8; p[1] = 0; p[2] = p[3] = 0;   // echo request
  p[4] = PING_ID >> 8;   p[5] = PING_ID & 0xFF;
  p[6] = s_pingSeq >> 8; p[7] = s_pingSeq & 0xFF; s_pingSeq++;
  memcpy(p + 8, &now, sizeof now);       // timestamp-ish payload
  const uint16_t ck = icmpCksum(p, sizeof p);
  p[2] = ck >> 8; p[3] = ck & 0xFF;      // big-endian, after all other fields
  struct sockaddr_in dst4;
  memset(&dst4, 0, sizeof dst4);
  dst4.sin_family = AF_INET;
  dst4.sin_addr.s_addr = s_pingGw;   // ip.gw.addr is already network order
  if (lwip_sendto(s_icmp, p, sizeof p, 0, (const struct sockaddr*)&dst4, sizeof dst4) >= 0) s_pingSent++;
}

// ---- Targets: pick the busiest transmitters ----------------------------------
static int findTarget(const uint8_t* mac) {
  for (int i = 0; i < kMaxTargets; i++)
    if (s_targets[i].used && memcmp(s_targets[i].mac, mac, 6) == 0) return i;
  return -1;
}

static void rankSources(uint32_t now) {
  for (int i = 0; i < kMaxTargets; i++)
    if (s_targets[i].used && !isPinned(s_targets[i].mac) && now - s_targets[i].lastAt > kEvictMs) {
      note("target %02X:%02X:%02X:%02X:%02X:%02X went quiet, dropped", s_targets[i].mac[0], s_targets[i].mac[1],
           s_targets[i].mac[2], s_targets[i].mac[3], s_targets[i].mac[4], s_targets[i].mac[5]);
      s_targets[i].used = false;
    }
  struct Cand { uint8_t mac[6]; uint16_t frames; } cand[kSourceSlots];
  int n = 0;
  for (int i = 0; i < kSourceSlots; i++) {
    const uint16_t f = s_sources[i].frames;
    s_sources[i].frames = 0;
    if (!s_sources[i].lastAt || f == 0) continue;
    if (now - s_sources[i].lastAt > kEvictMs) { s_sources[i].lastAt = 0; continue; }
    memcpy(cand[n].mac, s_sources[i].mac, 6); cand[n].frames = f; n++;
  }
  for (int i = 1; i < n; i++) { Cand c = cand[i]; int j = i; while (j && cand[j - 1].frames < c.frames) { cand[j] = cand[j - 1]; j--; } cand[j] = c; }
  const uint16_t minFrames = (uint16_t)(kMinRatePerS * kRankMs / 1000);
  for (int i = 0; i < n; i++) {
    if (cand[i].frames < minFrames) break;
    if (findTarget(cand[i].mac) >= 0) continue;
    int slot = -1;
    for (int k = 0; k < kMaxTargets; k++) if (!s_targets[k].used) { slot = k; break; }
    if (slot < 0) break;
    Target& t = s_targets[slot];
    t.used = true; memcpy(t.mac, cand[i].mac, 6); t.accepted = t.dropped = 0; t.lastAt = now;
    memset(t.layoutLen, 0, sizeof t.layoutLen); memset(t.layoutN, 0, sizeof t.layoutN);
    t.lockedLen = 0; t.otherLayout = 0;
    t.model.reset(now, s_calMs, s_windowMs);
    note("target %02X:%02X:%02X:%02X:%02X:%02X: %u frames in %lu ms, calibrating %lu s", t.mac[0], t.mac[1],
         t.mac[2], t.mac[3], t.mac[4], t.mac[5], cand[i].frames, (unsigned long)kRankMs, (unsigned long)(s_calMs / 1000));
  }
  // The layout lock: same as the C6's (counts decay a quarter per period; a
  // layout wins 3-to-1 before the lock moves and recalibrates).
  for (int i = 0; i < kMaxTargets; i++) {
    Target& t = s_targets[i];
    if (!t.used) continue;
    int best = -1, locked = -1;
    for (int k = 0; k < kLayouts; k++) {
      if (!t.layoutLen[k]) continue;
      if (t.layoutLen[k] == t.lockedLen) locked = k;
      if (best < 0 || t.layoutN[k] > t.layoutN[best]) best = k;
    }
    const uint32_t lockedN = locked >= 0 ? t.layoutN[locked] : 0;
    if (best >= 0 && t.layoutLen[best] != t.lockedLen && t.layoutN[best] >= 8 && t.layoutN[best] >= 3 * lockedN) {
      if (t.lockedLen) note("target %02X%02X: tone layout %u -> %u bytes (%lu vs %lu), calibrating again", t.mac[4], t.mac[5],
                            t.lockedLen, t.layoutLen[best], (unsigned long)t.layoutN[best], (unsigned long)lockedN);
      t.lockedLen = t.layoutLen[best];
      t.model.reset(now, s_calMs, s_windowMs);
      t.accepted = t.dropped = 0;
    }
    for (int k = 0; k < kLayouts; k++) t.layoutN[k] -= t.layoutN[k] / 4;
  }
}

// Which layout bucket a sample's length falls in (adds one if room).
static int layoutBucket(Target& t, uint16_t len) {
  for (int k = 0; k < kLayouts; k++) {
    if (t.layoutLen[k] == len) return k;
    if (!t.layoutLen[k]) { t.layoutLen[k] = len; return k; }
  }
  return -1;
}

// ---- Fusion: ESP32Marauder's, over the calibrated, trusted targets ----------
static void fuse(uint32_t now) {
  struct Cand { uint8_t score, amp, phase, corr, rel; int8_t rssi; float live; };
  Cand best[3] = {};
  uint32_t relSum = 0, rateSum = 0;
  uint8_t active = 0, calibrating = 0, calPct = 0;
  float liveMax = 0.0f;
  for (int i = 0; i < kMaxTargets; i++) {
    if (!s_targets[i].used) continue;
    CsiMotionModel& m = s_targets[i].model;
    m.tick(now, s_targets[i].accepted, s_targets[i].dropped);
    rateSum += m.samplesPerSecond();
    if (!m.calibrated()) { calibrating++; if (m.calibrationPercent(now) > calPct) calPct = m.calibrationPercent(now); continue; }
    if (m.reliability() < 25) continue;
    active++;
    relSum += m.reliability();
    if (m.live() > liveMax) liveMax = m.live();
    Cand c = { m.motionScore(), m.amplitudeScore(), m.phaseScore(), m.correlationScore(), m.reliability(), m.rssi(), m.live() };
    for (int s = 0; s < 3; s++) {
      if (c.score > best[s].score || (c.score == best[s].score && best[s].rel == 0)) {
        for (int mv = 2; mv > s; mv--) best[mv] = best[mv - 1];
        best[s] = c; break;
      }
    }
  }
  s_rate = (uint16_t)(rateSum > 65535 ? 65535 : rateSum);
  s_rel = active ? (uint8_t)(relSum / active) : 0;
  uint32_t w = 0, ms = 0, as = 0, ps = 0, cs = 0;
  for (int i = 0; i < 3 && best[i].rel; i++) {
    w += best[i].rel; ms += best[i].score * best[i].rel; as += best[i].amp * best[i].rel;
    ps += best[i].phase * best[i].rel; cs += best[i].corr * best[i].rel;
  }
  s_score = w ? (uint8_t)(ms / w) : 0;
  s_amp = w ? (uint8_t)(as / w) : 0;
  s_phase = w ? (uint8_t)(ps / w) : 0;
  s_corr = w ? (uint8_t)(cs / w) : 0;
  s_rssi = best[0].rel ? best[0].rssi : -127;
  if (s_rssi == -127) {
    for (int i = 0; i < kMaxTargets; i++)
      if (s_targets[i].used && s_targets[i].model.rssi() > s_rssi) s_rssi = s_targets[i].model.rssi();
  }
  float lv = liveMax * 100.0f; if (lv > 1000.0f) lv = 1000.0f;
  s_live = (uint16_t)lv;
  if (!active && calibrating) {
    s_state = SENSE_STATE_CAL; s_rel = calPct / 4;
  } else if (!active) {
    s_state = SENSE_STATE_LOWDATA;
  } else if (s_score >= CsiMotionModel::kMotionThreshold) {
    s_motionVotes = s_motionVotes < 5 ? s_motionVotes + 1 : 5; s_stillVotes = 0;
    s_state = s_motionVotes >= 2 ? SENSE_STATE_MOTION : SENSE_STATE_POSSIBLE;
  } else if (s_score >= CsiMotionModel::kPossibleMotionThreshold) {
    s_motionVotes = s_stillVotes = 0; s_state = SENSE_STATE_POSSIBLE;
  } else {
    s_motionVotes = 0; s_stillVotes = s_stillVotes < 3 ? s_stillVotes + 1 : 3;
    if (s_stillVotes >= 2) s_state = SENSE_STATE_STILL;
  }
}

static uint8_t calPercent(uint32_t now) {
  uint8_t pct = 100; bool any = false;
  for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used) {
    any = true;
    const uint8_t p = s_targets[i].model.calibrationPercent(now);
    if (p < pct) pct = p;
  }
  return any ? pct : 0;
}

static uint8_t targetCount() { uint8_t n = 0; for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used) n++; return n; }

// ---- Lines out ---------------------------------------------------------------
static void sendStatus(uint32_t now) {
  outf("$S,%lu,%u,%u,%u,%u,%u,%d,%u,%u,%u,%u,%u,%u,%u,%u,%lu,%u",
       (unsigned long)now, s_score, s_state, s_rate, s_chan, 2, (int)s_rssi, s_rel, calPercent(now),
       targetCount(), s_mode, s_amp, s_phase, s_corr, s_live, (unsigned long)s_dropped, s_presence ? 1 : 0);
}

static void sendTargets(uint32_t now) {
  for (int i = 0; i < kMaxTargets; i++) {
    if (!s_targets[i].used) continue;
    const CsiMotionModel& m = s_targets[i].model;
    outf("$T,%d,%02X%02X,%d,%u,%u,%u,%u", i, s_targets[i].mac[4], s_targets[i].mac[5], (int)m.rssi(),
         (unsigned)m.samplesPerSecond(), m.calibrated() ? m.motionScore() : 0, m.calibrationPercent(now), m.reliability());
  }
}

static void sendInfo() {
  uint8_t mac[6]; esp_read_mac(mac, ESP_MAC_WIFI_STA);
  outf("$I,s3-%s,%02X:%02X:%02X:%02X:%02X:%02X,%u,%u,%s,%lu", FIRMWARE_VERSION, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
       s_mode, s_chan, s_haveNet ? s_ssid : "-", (unsigned long)esp_get_free_heap_size());
}

// The health line: what this costs the S3. Every kBenchMs while sensing.
static void sendBench(uint32_t now) {
  const uint32_t wallUs = (uint32_t)esp_timer_get_time() - s_wallUs0;
  const unsigned busyPct = wallUs ? (unsigned)(s_busyUs * 100 / wallUs) : 0;
  s_busyUs = 0; s_wallUs0 = (uint32_t)esp_timer_get_time();
  char lay[96] = ""; int ln = 0;
  for (int i = 0; i < kMaxTargets && ln < (int)sizeof lay - 24; i++) {
    const Target& t = s_targets[i];
    if (!t.used) continue;
    ln += snprintf(lay + ln, sizeof lay - ln, " %02X%02X:", t.mac[4], t.mac[5]);
    for (int k = 0; k < kLayouts && t.layoutLen[k] && ln < (int)sizeof lay - 12; k++)
      ln += snprintf(lay + ln, sizeof lay - ln, "%s%u%s", k ? "/" : "", (unsigned)t.layoutLen[k], t.layoutLen[k] == t.lockedLen ? "*" : "");
  }
  note("s3 heap %lu (min %lu) task %u%% stack %u seen %lu queued %lu dropped %lu ping %lu/%lu fit %lu/%lu ms layouts%s",
       (unsigned long)esp_get_free_heap_size(), (unsigned long)esp_get_minimum_free_heap_size(), busyPct,
       (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned long)s_seen, (unsigned long)s_accepted,
       (unsigned long)s_dropped, (unsigned long)s_pingSent, (unsigned long)s_pingRx,
       (unsigned long)(s_fitUsLast / 1000), (unsigned long)(s_fitUsMax / 1000), lay);
  (void)now;
}

static void sendRates() {
  note("seen %lu, queued %lu, dropped %lu, ping %lu/%lu, heap %lu, mode %u ch %u csi %u promisc %u", (unsigned long)s_seen,
       (unsigned long)s_accepted, (unsigned long)s_dropped, (unsigned long)s_pingSent, (unsigned long)s_pingRx,
       (unsigned long)esp_get_free_heap_size(), s_mode, s_chan, s_csiOn ? 1 : 0, s_promisc ? 1 : 0);
  for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used) {
    const CsiMotionModel& m = s_targets[i].model;
    note("target %d %02X:%02X:%02X:%02X:%02X:%02X %u/s rssi %d tones %u (len %u, other layouts %lu) cal %u%% rel %u score %u (a%u p%u c%u) live %d",
         i, s_targets[i].mac[0], s_targets[i].mac[1], s_targets[i].mac[2], s_targets[i].mac[3], s_targets[i].mac[4],
         s_targets[i].mac[5], m.samplesPerSecond(), m.rssi(), (unsigned)m.carriers(), (unsigned)s_targets[i].lockedLen,
         (unsigned long)s_targets[i].otherLayout, m.calibrationPercent(now_ms()),
         m.reliability(), m.motionScore(), m.amplitudeScore(), m.phaseScore(), m.correlationScore(), (int)(m.live() * 100));
  }
}

// ---- Network -----------------------------------------------------------------
static void saveNet() {
  nvs_handle_t h;
  if (nvs_open("sense", NVS_READWRITE, &h) != ESP_OK) { note("saved net not stored: nvs open failed"); return; }
  esp_err_t e = nvs_set_str(h, "ssid", s_ssid);
  if (e == ESP_OK) e = nvs_set_str(h, "pass", s_pass);
  if (e == ESP_OK) e = nvs_commit(h);
  nvs_close(h);
  if (e != ESP_OK) note("saved net not stored: %s", esp_err_to_name(e));
}
static void loadNet() {
  nvs_handle_t h;
  if (nvs_open("sense", NVS_READONLY, &h) != ESP_OK) return;
  size_t n = sizeof s_ssid;
  if (nvs_get_str(h, "ssid", s_ssid, &n) != ESP_OK) { nvs_close(h); return; }
  n = sizeof s_pass;
  nvs_get_str(h, "pass", s_pass, &n);
  nvs_close(h);
  s_haveNet = true;
  note("saved network: %s", s_ssid);
}
static void forgetNet() {
  nvs_handle_t h;
  if (nvs_open("sense", NVS_READWRITE, &h) == ESP_OK) { nvs_erase_key(h, "ssid"); nvs_erase_key(h, "pass"); nvs_commit(h); nvs_close(h); }
  s_ssid[0] = s_pass[0] = 0;
  s_haveNet = false;
}

static void onWifiEvent(void* arg, const char* event_name, int32_t id, void* data) {
  (void)arg; (void)event_name;
  if (id == WIFI_EVENT_STA_CONNECTED) {
    const wifi_event_sta_connected_t* e = (wifi_event_sta_connected_t*)data;
    memcpy(s_gwBssid, &e->bssid, 6);
    s_chan = e->channel;
    s_joined = false;
    note("connected to %02X:%02X:%02X:%02X:%02X:%02X on channel %u, waiting for an address",
         s_gwBssid[0], s_gwBssid[1], s_gwBssid[2], s_gwBssid[3], s_gwBssid[4], s_gwBssid[5], s_chan);
  } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
    const wifi_event_sta_disconnected_t* e = (wifi_event_sta_disconnected_t*)data;
    s_joined = false;
    stopPing();
    if (s_haveNet) {
      // A saved net means "keep trying to stay on it": re-associate. The
      // fresh scan inside esp_wifi_connect() also picks up a channel the AP
      // may have moved to. (s_haveNet is false when parked/off/after forget,
      // so those never re-join.)
      note("network lost (reason %d), reconnecting", (int)e->reason);
      esp_wifi_connect();
    } else {
      note("disconnected (reason %d)", (int)e->reason);
    }
  } else if (id == IP_EVENT_STA_GOT_IP) {
    esp_netif_ip_info_t ip = {};
    esp_netif_get_ip_info(s_netif, &ip);
    if (!ip.gw.addr) { note("no gateway address; ping and station stay off"); return; }
    s_joined = true;
    startPing(ip.gw.addr);
    startStation();
  }
}

// Tell the driver which network to join -- ssid, password, and the security
// ceiling -- THEN start the association. esp_wifi_connect() on its own has no
// config to use (the driver keeps only what set_config last gave it), so every
// fresh join must go through here; the config survives a drop, so the
// disconnect handler's plain esp_wifi_connect() re-uses it.
static void stationConnect() {
  wifi_config_t cfg = {};
  size_t sl = strlen(s_ssid); if (sl >= sizeof cfg.sta.ssid) sl = sizeof cfg.sta.ssid - 1;
  memcpy(cfg.sta.ssid, s_ssid, sl); cfg.sta.ssid[sl] = 0;
  size_t pl = strlen(s_pass); if (pl >= sizeof cfg.sta.password) pl = sizeof cfg.sta.password - 1;
  memcpy(cfg.sta.password, s_pass, pl); cfg.sta.password[pl] = 0;
  cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;   // the driver uses the AP's own mode, up to here
  cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;       // the AP may have moved channels
  cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;   // strongest of any same-name APs
  if (esp_wifi_set_config(WIFI_IF_STA, &cfg) != ESP_OK) { note("join: set_config failed"); return; }
  esp_wifi_connect();
}

// ---- Commands ----------------------------------------------------------------
static void recalibrate() {
  const uint32_t now = now_ms();
  for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used) {
    s_targets[i].accepted = s_targets[i].dropped = 0;
    s_targets[i].model.reset(now, s_calMs, s_windowMs);
  }
  s_wr = s_rd = 0;
  s_motionVotes = s_stillVotes = 0; s_state = SENSE_STATE_CAL; s_score = 0; s_presence = false;
  note("recalibrating: keep the room still for %lu s", (unsigned long)(s_calMs / 1000));
}

static void help() {
  note("commands (S3): park <chan>|auto | join <ssid> <pass> | forget | off | cal | win <ms> | caltime <ms> | hold <ms> | vitals on|off | info | rates | scan | logwifi on|off | raw 0|1 | help");
}

// The loudest 2.4 GHz access point's channel, by a blocking scan. Sensing
// stops for the few seconds it takes. Names are never printed.
static void scan(bool pick) {
  if (s_mode == SENSE_MODE_STA) { note("scan: not while joined (the connection would drop)"); return; }
  csiStop();
  promiscOff();
  note("scanning 2.4 GHz...");
  wifi_scan_config_t cfg = {};
  cfg.show_hidden = true;
  cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  cfg.scan_time.active.min = 60;
  cfg.scan_time.active.max = 120;
  esp_err_t e = esp_wifi_scan_start(&cfg, true);
  if (e != ESP_OK) { note("scan: %s", esp_err_to_name(e)); if (pick) startPark(s_chan); return; }
  uint16_t n = 0;
  esp_wifi_scan_get_ap_num(&n);
  if (n > 32) n = 32;
  wifi_ap_record_t* recs = (wifi_ap_record_t*)calloc(n ? n : 1, sizeof(wifi_ap_record_t));
  int bestCh = 0, bestRssi = -127;
  uint16_t got = n;
  if (recs && n && esp_wifi_scan_get_ap_records(&got, recs) == ESP_OK) {
    for (uint16_t i = 0; i < got; i++) {
      if (recs[i].primary < 1 || recs[i].primary > 14) continue;
      if (!pick) note("ap  ch %2u  %4d dBm  %02X:%02X:%02X:%02X:%02X:%02X", recs[i].primary, recs[i].rssi,
                      recs[i].bssid[0], recs[i].bssid[1], recs[i].bssid[2], recs[i].bssid[3], recs[i].bssid[4], recs[i].bssid[5]);
      if (recs[i].rssi > bestRssi) { bestRssi = recs[i].rssi; bestCh = recs[i].primary; }
    }
  } else {
    esp_wifi_clear_ap_list();
  }
  free(recs);
  if (bestCh) note("loudest 2.4 GHz: channel %d at %d dBm", bestCh, bestRssi);
  else note("no access point heard");
  if (pick) {
    if (bestCh) { note("auto: parking on channel %d, the loudest network heard", bestCh); startPark((uint16_t)bestCh); }
    else { note("auto: nothing heard; channel %u for now", s_chan); startPark(s_chan); }
  } else if (s_mode == SENSE_MODE_PARK) {
    startPark(s_chan);
  }
}

static void vitalsOn() {
  if (!s_vit) s_vit = new (std::nothrow) CsiVitals();
  if (!s_vit || !s_vit->begin()) {
    note("vitals: no memory for the chest signal (heap %lu)", (unsigned long)esp_get_free_heap_size());
    delete s_vit; s_vit = nullptr;
    s_vitals = false;
    return;
  }
  s_vitals = true; s_vit->reset(); s_vitTarget = -1; s_vitFrames = 0;
  s_fitUsLast = s_fitUsMax = 0;
  note("vitals on: %s, a %d s window (heap %lu left)", s_havePin ? "chest signal from the router" : "following the busiest transmitter",
       s_vit->window() / 20, (unsigned long)esp_get_free_heap_size());
}

static void command(char* line) {
  while (*line == ' ') line++;
  if (*line == '[' || !*line) return;
  char* sp = strchr(line, ' ');
  char* arg = nullptr;
  if (sp) { *sp = 0; arg = sp + 1; while (*arg == ' ') arg++; }
  if (!strcmp(line, "join")) {
    // join <ssid> <pass> -- save it, connect, station mode on the IP.
    // Split at the LAST space: the SSID may contain spaces ("Office Wifi 2G");
    // the password is the final token (passwords with spaces are the rare case).
    char* sp2 = arg ? strrchr(arg, ' ') : nullptr;
    if (!arg || !sp2) { note("join <ssid> <pass>"); return; }
    *sp2 = 0;
    if (strlen(arg) >= sizeof s_ssid || strlen(sp2 + 1) >= sizeof s_pass) { note("ssid/pass too long (63)"); return; }
    stopAll();
    stopPing();
    if (s_joined) esp_wifi_disconnect();
    strcpy(s_ssid, arg); strcpy(s_pass, sp2 + 1);
    s_haveNet = true; saveNet();
    s_mode = SENSE_MODE_JOINING;
    note("joining %s ...", s_ssid);
    stationConnect();
    return;
  }
  if (!strcmp(line, "forget")) {
    stopAll();
    forgetNet();
    stopPing();
    esp_wifi_disconnect();
    note("saved network dropped");
    startPark(s_chan);
    return;
  }
  if (!strcmp(line, "park")) {
    if (arg && !strcmp(arg, "auto")) { scan(true); return; }
    const int ch = arg ? atoi(arg) : s_chan;
    if (ch < 1) { note("park: which channel?"); return; }
    stopPing();
    if (s_joined) esp_wifi_disconnect();   // parked is not joined
    s_joined = false;
    startPark((uint16_t)ch);
    return;
  }
  if (!strcmp(line, "off")) {
    stopAll();
    stopPing();
    note("sensing off");
  } else if (!strcmp(line, "vitals")) {
    if (arg && !strncmp(arg, "on", 2)) vitalsOn();
    else {
      if (s_vitals) note("vitals off");
      s_vitals = false;
      // The window and covariance (~120 KB) go back.
      delete s_vit; s_vit = nullptr; s_vitTarget = -1;
    }
  } else if (!strcmp(line, "cal")) {
    recalibrate();
  } else if (!strcmp(line, "win")) {
    const long v = arg ? atol(arg) : 0;
    if (v < 200 || v > 5000) { note("win 200..5000 ms (now %lu)", (unsigned long)s_windowMs); return; }
    s_windowMs = (uint32_t)v; recalibrate();
  } else if (!strcmp(line, "hold")) {
    const long v = arg ? atol(arg) : -1;
    if (v < 0 || v > 120000) { note("hold 0..120000 ms (now %lu)", (unsigned long)s_holdMs); return; }
    s_holdMs = (uint32_t)v; note("presence hold %lu ms", (unsigned long)s_holdMs);
  } else if (!strcmp(line, "caltime")) {
    const long v = arg ? atol(arg) : 0;
    if (v < 5000 || v > 120000) { note("caltime 5000..120000 ms (now %lu)", (unsigned long)s_calMs); return; }
    s_calMs = (uint32_t)v; recalibrate();
  } else if (!strcmp(line, "info")) {
    sendInfo();
  } else if (!strcmp(line, "rates")) {
    sendRates();
  } else if (!strcmp(line, "scan")) {
    scan(false);
  } else if (!strcmp(line, "logwifi")) {
    // WiFi driver's association state machine, for debugging joins.
    const bool on = arg && !strncmp(arg, "on", 2);
    esp_log_level_set("wifi", on ? ESP_LOG_DEBUG : ESP_LOG_INFO);
    esp_log_level_set("esp_wifi", on ? ESP_LOG_DEBUG : ESP_LOG_INFO);
    note("wifi log: %s", on ? "debug" : "info");
  } else if (!strcmp(line, "raw")) {
    s_raw = arg ? (uint8_t)atoi(arg) : 0;
    note("raw %u", s_raw);
  } else if (!strcmp(line, "help") || !strcmp(line, "?")) {
    help();
  } else {
    note("unknown: %s", line); help();
  }
}

// ---- Console in: both transports ---------------------------------------------
static void consoleTask(void*) {
  char line[SENSE_CMD_MAX + 2];
  int n = 0;
  for (;;) {
    uint8_t c;
    size_t r = uart_read_bytes(kGroveUart, &c, 1, 0);
    if (!r) r = usb_serial_jtag_ll_read_rxfifo(&c, 1);
    if (!r) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
    if (c == '\r') continue;
    if (c == '\n' || n >= (int)sizeof line - 1) {
      line[n] = 0; n = 0;
      if (line[0]) command(line);
    } else {
      line[n++] = (char)c;
    }
  }
}

// ---- The task ----------------------------------------------------------------
static void senseOnce() {
  const uint32_t now = now_ms();
  const uint32_t t0 = (uint32_t)esp_timer_get_time();
  pingTick(now);

  // Drain the queue into the models: at most one queue's worth a pass. Left
  // open-ended, ~300 readings a second (two SquachWatch boards pinging the
  // same router) kept this loop busy for 20-30 s at a time and no status
  // line went out (bench 2026-11-17, C6); the callback drops the excess.
  uint8_t budget = kQueueSize;
  while (s_rd != s_wr && budget--) {
    Sample& s = s_queue[s_rd];
    const int t = findTarget(s.mac);
    if (t >= 0) {
      Target& tg = s_targets[t];
      tg.lastAt = s.at;
      const int b = layoutBucket(tg, s.length);
      if (b >= 0) tg.layoutN[b]++;
      if (!tg.lockedLen) tg.lockedLen = s.length;
      if (s.length == tg.lockedLen) {
        tg.accepted++;
        if (s_vitals && t == s_vitTarget && s_vit) s_vit->addSample(s.iq, s.length, s.first_word_invalid, true);
        tg.model.addSample(s.iq, s.length, s.rssi, s.at, s.first_word_invalid, CsiMotionModel::SampleEncoding::SIGNED_8_IMAG_REAL);
      } else {
        tg.otherLayout++;
      }
      // raw 2: whole samples, hex, from VITALS' transmitter (one in ten),
      // to see the bytes' format (bench).
      static uint8_t rawEvery = 0;
      if (s_raw == 2 && t == s_vitTarget && ++rawEvery >= 10) {
        rawEvery = 0;
        for (int part = 0; part * 64 < s.length; part++) {
          char h[SENSE_LINE_MAX];
          int nn = snprintf(h, sizeof h, "# hex %u %u fwi%u ", s.length, part, s.first_word_invalid);
          for (int i = part * 64; i < s.length && i < part * 64 + 64; i++) nn += snprintf(h + nn, sizeof h - nn, "%02x", (uint8_t)s.iq[i]);
          outLine(h);
        }
      }
      if (s_raw == 1) {
        char b2[160];
        int nn = snprintf(b2, sizeof b2, "# csi %02X:%02X:%02X:%02X:%02X:%02X ch%u rssi %d len %u fwi %u", s.mac[0], s.mac[1], s.mac[2], s.mac[3],
                         s.mac[4], s.mac[5], s.channel, s.rssi, s.length, s.first_word_invalid);
        for (int i = 0; i < 8 && nn < (int)sizeof b2 - 8; i++) nn += snprintf(b2 + nn, sizeof b2 - nn, " %d", (int)s.iq[i]);
        outLine(b2);
      }
    }
    s_rd = (uint8_t)((s_rd + 1) % kQueueSize);
  }

  if (s_mode == SENSE_MODE_PARK || s_mode == SENSE_MODE_STA) {
    if (now - s_lastRankMs >= kRankMs) { s_lastRankMs = now; rankSources(now); }
    if (now - s_lastFusionMs >= 1000) {
      s_lastFusionMs = now; fuse(now); sendTargets(now);
      if (s_vitals) {
        static uint8_t wins = 0;
        int best = -1; uint16_t bestRate = 0;
        const bool curOk = s_vitTarget >= 0 && s_targets[s_vitTarget].used && memcmp(s_vitMac, s_targets[s_vitTarget].mac, 6) == 0;
        for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used && s_targets[i].model.samplesPerSecond() > bestRate) { bestRate = s_targets[i].model.samplesPerSecond(); best = i; }
        if (curOk && best != s_vitTarget) {
          const uint16_t cur = s_targets[s_vitTarget].model.samplesPerSecond();
          wins = bestRate * 2 > cur * 3 ? (uint8_t)(wins + 1) : 0;
          if (wins < 5) best = s_vitTarget;
        } else wins = 0;
        // Joined: the router, always (its stream is the pinged, steady one).
        if (s_havePin) for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used && isPinned(s_targets[i].mac)) { best = i; }
        if (best >= 0 && (best != s_vitTarget || memcmp(s_vitMac, s_targets[best].mac, 6) != 0)) {
          wins = 0;
          s_vitTarget = best; memcpy(s_vitMac, s_targets[best].mac, 6); if (s_vit) s_vit->reset();
          note("vitals: chest signal from %02X:%02X:%02X:%02X:%02X:%02X", s_vitMac[0], s_vitMac[1], s_vitMac[2], s_vitMac[3], s_vitMac[4], s_vitMac[5]);
        }
      }
      if (s_state == SENSE_STATE_MOTION) { s_presence = true; s_lastMotionMs = now; }
      else if (s_presence && (now - s_lastMotionMs > s_holdMs || s_state == SENSE_STATE_CAL || s_state == SENSE_STATE_LOWDATA)) s_presence = false;
    }
    if (now - s_lastLineMs >= 1000 / SENSE_LINE_HZ) {
      s_lastLineMs = now;
      float lv = 0.0f;
      for (int i = 0; i < kMaxTargets; i++) if (s_targets[i].used && s_targets[i].model.calibrated() && s_targets[i].model.live() > lv) lv = s_targets[i].model.live();
      lv *= 100.0f; if (lv > 1000.0f) lv = 1000.0f; s_live = (uint16_t)lv;
      sendStatus(now);
    }
    if (s_vitals && s_vit) {
      float c1, c2; uint8_t n, q;
      const uint32_t f0 = (uint32_t)esp_timer_get_time();
      const bool closed = s_vit->tick(now, c1, c2, n, q);
      const uint32_t fus = (uint32_t)esp_timer_get_time() - f0;
      if (fus > 5000) { s_fitUsLast = fus; if (fus > s_fitUsMax) s_fitUsMax = fus; }   // only a refit takes this long
      if (closed) {
        s_vitFrames++;
        outf("$V,%lu,%ld,%ld,%u,%u", (unsigned long)now, lroundf(c1 * 10000.0f), lroundf(c2 * 10000.0f), (unsigned)n, (unsigned)q);
      }
    }
    if (now - s_lastInfoMs >= kInfoMs) { s_lastInfoMs = now; sendInfo(); }
    if (now - s_lastBenchMs >= kBenchMs) { s_lastBenchMs = now; sendBench(now); }
  }
  s_busyUs += (uint32_t)esp_timer_get_time() - t0;
}

static void senseTask(void*) {
  s_wallUs0 = (uint32_t)esp_timer_get_time();
  for (;;) {
    senseOnce();
    // Idle: wait for work. Sensing: a short nap (1 kHz tick), as the C5's loop does.
    vTaskDelay((s_mode == SENSE_MODE_PARK || s_mode == SENSE_MODE_STA) ? pdMS_TO_TICKS(s_vitals ? 1 : 2) : pdMS_TO_TICKS(50));
  }
}

extern "C" void app_main() {
  // Grove UART: TX GPIO1, RX GPIO2, 115200 8N1 (the Cardputer Zero's Grove).
  uart_driver_install(kGroveUart, 256, 0, 0, nullptr, 0);
  uart_config_t uc = {};
  uc.baud_rate = SENSE_BAUD;
  uc.data_bits = UART_DATA_8_BITS;
  uc.parity = UART_PARITY_DISABLE;
  uc.stop_bits = UART_STOP_BITS_1;
  uc.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  uc.rx_flow_ctrl_thresh = 0;
  uart_param_config(kGroveUart, &uc);
  uart_set_pin(kGroveUart, kGroveTx, kGroveRx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); nvs_flash_init(); }

  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  s_netif = esp_netif_create_default_wifi_sta();

  wifi_init_config_t icfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&icfg));
  esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onWifiEvent, nullptr, nullptr);
  esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onWifiEvent, nullptr, nullptr);
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_start());

  xTaskCreate(senseTask, "sense", 8192, nullptr, 4, nullptr);
  xTaskCreate(consoleTask, "cons", 4096, nullptr, 3, nullptr);

  uint8_t mac[6]; esp_read_mac(mac, ESP_MAC_WIFI_STA);
  note("sense-s3 up (fw %s) mac %02X:%02X:%02X:%02X:%02X:%02X -- console on USB and Grove (GPIO1/2) at %d",
       FIRMWARE_VERSION, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], SENSE_BAUD);
  sendInfo();

  loadNet();
  if (s_haveNet) {
    s_mode = SENSE_MODE_JOINING;
    note("joining %s ...", s_ssid);
    stationConnect();
  } else {
    note("no network saved: `join <ssid> <pass>` (saved net is used on every boot), or `park <chan>` to listen without one");
  }
}
