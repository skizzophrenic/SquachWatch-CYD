// SquachWatch-CYD — a film's soundtrack. See film_sound.h.
#include "film_sound.h"
#if SQW_FILM_SOUND
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/semphr.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include "frame_push.h"
#include "ima_adpcm.h"
#include "show_memory.h"

namespace FilmSound {
namespace {
constexpr uint32_t RATE = 16000;         // sound.cpp's
constexpr int BLK_MAX = 2048, READ = 4096;
constexpr uint32_t RING = 80 * 1024;     // about ten seconds
constexpr uint32_t KEEP = 8 * 1024;      // of it, already played: a pause goes back a little, without the card
constexpr uint32_t QUEUE_MS = 56;        // what sits in the speaker's own buffers after a write
constexpr uint32_t QUIET_MS = 300;       // a film that hasn't asked for this long has stopped

struct Bus { Bus() { FramePush::busWant(); FramePush::busLock(); } ~Bus() { FramePush::busUnlock(); } };
struct Lock { SemaphoreHandle_t m; Lock(SemaphoreHandle_t x) : m(x) { xSemaphoreTake(m, portMAX_DELAY); } ~Lock() { xSemaphoreGive(m); } };

SemaphoreHandle_t s_mx = nullptr;        // everything below; never held during a card read
TaskHandle_t s_task = nullptr;
char     s_path[100] = "";               // what to open next ("" : nothing)
uint32_t s_gen = 0;                      // goes up at every open() and close()
bool     s_ready = false;                // the file is open and looks right
uint8_t* s_ring = nullptr;
int16_t* s_pcm = nullptr;                // one block, unpacked
uint8_t* s_rd = nullptr;                 // the card's landing place: internal memory
int      s_pcmN = 0, s_pcmAt = 0;
uint32_t s_blk = 0, s_spb = 0, s_nBlk = 0, s_ringN = 0, s_data = 0;
uint32_t s_h0 = 0, s_h1 = 0;             // blocks [h0, h1) are in the ring
uint32_t s_at = 0;                       // the next block to unpack
uint32_t s_end = 0;                      // samples in the file
uint32_t s_skip = 0;                     // samples to drop from the next block (a seek lands inside one)
uint32_t s_pos = 0;                      // the sample after the last one given to the speaker

volatile uint32_t s_asked = 0;           // when sync() last ran
volatile bool s_run = false, s_go = false;
uint32_t s_wroteUs = 0;
bool     s_wrote = false;
uint32_t s_last = 0;                     // film time last given out
uint32_t s_moveAt = 0, s_goAt = 0;
bool     s_gaveUp = false;
uint32_t s_gaps = 0;

uint32_t le(const uint8_t* p, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i); return v; }

// The WAV's own description of itself. Anything but 16 kHz mono IMA is left alone.
bool readHead(int fd, uint32_t& blk, uint32_t& data, uint32_t& len) {
    uint8_t h[24]; uint32_t at = 12; blk = 0;
    if (::read(fd, h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return false;
    for (int k = 0; k < 24; k++) {
        if (::lseek(fd, (off_t)at, SEEK_SET) < 0 || ::read(fd, h, 8) != 8) return false;
        const uint32_t n = le(h + 4, 4);
        if (!memcmp(h, "fmt ", 4)) {
            uint8_t f[16];
            if (n < 16 || ::read(fd, f, 16) != 16) return false;
            if (le(f, 2) != 0x11 || le(f + 2, 2) != 1 || le(f + 4, 4) != RATE || le(f + 14, 2) != 4) return false;
            blk = le(f + 12, 2);
            if (blk < 64 || blk > (uint32_t)BLK_MAX) return false;
        } else if (!memcmp(h, "data", 4)) { data = at + 8; len = n; return blk != 0; }
        if (n > 0x7FFFFFF0u) return false;
        at += 8 + n + (n & 1);
    }
    return false;
}

// With the lock: go to a sample. In the ring already, or the reader starts over there.
void seekLocked(uint32_t sample) {
    if (sample > s_end) sample = s_end;
    const uint32_t b = sample / s_spb;
    if (b < s_h0 || b > s_h1) s_h0 = s_h1 = b;
    s_at = b; s_skip = sample - b * s_spb; s_pcmN = s_pcmAt = 0; s_pos = sample; s_wrote = false;
}

void task(void*) {
    int fd = -1; uint32_t gen = 0;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));
        char path[sizeof s_path]; bool turn;
        { Lock l(s_mx); turn = s_gen != gen; gen = s_gen; memcpy(path, s_path, sizeof path); }
        if (turn) {
            if (fd >= 0) { Bus b; ::close(fd); fd = -1; }
            if (path[0]) {
                uint32_t blk = 0, data = 0, len = 0; bool ok = false;
                { Bus b; fd = ::open(path, O_RDONLY); if (fd >= 0) ok = readHead(fd, blk, data, len); }
                if (fd >= 0 && !ok) { Bus b; ::close(fd); fd = -1; Serial.printf("[filmsound] %s is not a soundtrack this board plays: make it again with make_sound.py\n", path); }
                if (ok) {
                    Lock l(s_mx);
                    if (s_gen == gen) {
                        s_blk = blk; s_spb = (uint32_t)ImaAdpcm::samplesPerBlock((int)blk); s_data = data; s_nBlk = len / blk;
                        s_ringN = RING / blk; s_end = s_nBlk * s_spb; s_h0 = s_h1 = 0; seekLocked(0); s_ready = s_nBlk != 0;
                    }
                }
                if (ok) Serial.printf("[filmsound] %s: %lu s\n", path, (unsigned long)(len / blk * (uint32_t)ImaAdpcm::samplesPerBlock((int)blk) / RATE));
            }
        }
        // Fill up, a few blocks at a time, until it is far enough ahead.
        while (fd >= 0) {
            uint32_t from, n, blk, data;
            {   Lock l(s_mx);
                if (s_gen != gen || !s_ready) break;
                blk = s_blk; data = s_data; from = s_h1;
                const uint32_t top = s_at + s_ringN - KEEP / blk;      // no further than this
                n = READ / blk;
                if (from + n > s_nBlk) n = s_nBlk - from;
                if (!n || from + n > top) break;
            }
            bool ok;
            { Bus b; ok = ::lseek(fd, (off_t)(data + from * blk), SEEK_SET) >= 0 && ::read(fd, s_rd, n * blk) == (ssize_t)(n * blk); }
            if (!ok) { vTaskDelay(pdMS_TO_TICKS(50)); break; }
            {   Lock l(s_mx);
                if (s_gen != gen) break;
                if (s_h1 != from) continue;                            // it moved while the card was read
                // What is about to be written over leaves the ring first.
                if (from + n > s_h0 + s_ringN) s_h0 = from + n - s_ringN;
                for (uint32_t k = 0; k < n; k++) memcpy(s_ring + ((from + k) % s_ringN) * blk, s_rd + k * blk, blk);
                s_h1 = from + n;
            }
            vTaskDelay(1);
        }
    }
}

bool setUp() {
    if (s_task) return true;
    if (!s_mx) s_mx = xSemaphoreCreateMutex();
    if (!s_ring) s_ring = (uint8_t*)heap_caps_malloc(RING, MALLOC_CAP_SPIRAM);
    if (!s_pcm) s_pcm = (int16_t*)heap_caps_malloc((size_t)(BLK_MAX * 2) * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!s_rd) s_rd = (uint8_t*)heap_caps_malloc(READ, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_mx || !s_ring || !s_pcm || !s_rd) return false;
    return xTaskCreatePinnedToCore(task, "filmsound", 4096, nullptr, 1, &s_task, 0) == pdPASS;
}
void ask(const char* path) {
    { Lock l(s_mx); snprintf(s_path, sizeof s_path, "%s", path); s_gen++; s_ready = false; }
    s_go = false; s_gaveUp = false; s_last = 0;
    xTaskNotifyGive(s_task);
}
}  // namespace

void open(const char* base) {
    if (!Sound::present() || !setUp()) return;
    char p[sizeof s_path];
    if (snprintf(p, sizeof p, "%s.wav", base) >= (int)sizeof p) p[0] = 0;
    ask(p);
}
void close() { if (s_task) ask(""); }

bool wanted() { return s_go && millis() - s_asked < QUIET_MS; }

bool bumperMay() { return ShowMem::sound() && Sound::showMay(); }

uint32_t sync(uint32_t ms, bool picked) {
    if (!s_task || !s_ready || s_gaveUp) return ms;
    if (picked ? !ShowMem::sound() : !bumperMay()) { s_go = false; return ms; }
    const uint32_t now = millis();
    const bool fresh = !s_go || now - s_asked >= QUIET_MS;      // starting, or back from a pause
    s_asked = now;
    if (fresh || !s_run) {
        if (fresh) {
            { Lock l(s_mx); seekLocked((uint32_t)((uint64_t)ms * RATE / 1000)); if (s_pos >= s_end) return ms; }
            xTaskNotifyGive(s_task);
            s_go = true; s_goAt = s_moveAt = now; s_last = ms;
            Sound::filmWake();
        } else if (now - s_goAt > 2000) { s_gaveUp = true; s_go = false; Serial.println("[filmsound] the speaker did not start: silent"); return ms; }
        return s_last;                                          // the picture waits for the first note
    }
    // Asked for somewhere else entirely (a game took another path): go there.
    const int32_t ahead = (int32_t)(ms - s_last);
    if (ahead > 600 || ahead < -100) {
        { Lock l(s_mx); seekLocked((uint32_t)((uint64_t)ms * RATE / 1000)); }
        xTaskNotifyGive(s_task);
        s_last = ms; s_moveAt = now;
        return ms;
    }
    uint32_t heard; bool over;
    {   Lock l(s_mx);
        heard = (uint32_t)((uint64_t)s_pos * 1000 / RATE);
        uint32_t queued = QUEUE_MS;
        if (s_wrote) { const uint32_t since = (micros() - s_wroteUs) / 1000; queued = since < QUEUE_MS ? QUEUE_MS - since : 0; }
        heard = heard > queued ? heard - queued : 0;
        over = s_pos >= s_end;
    }
    if (over) { s_last = ms; return ms; }                       // the film may outlast its sound
    if (heard > s_last) { s_last = heard; s_moveAt = now; }
    else if (now - s_moveAt > 3000) { s_gaveUp = true; s_go = false; Serial.println("[filmsound] the card stopped answering: silent from here"); return ms; }
    return s_last;
}

int pull(int16_t* out, int n) {
    int got = 0; bool hungry;
    {   Lock l(s_mx);
        if (!s_ready) return 0;
        while (got < n) {
            if (s_pcmAt >= s_pcmN) {
                if (s_at >= s_h1 || s_at < s_h0) break;
                s_pcmN = ImaAdpcm::decode(s_ring + (s_at % s_ringN) * s_blk, (int)s_blk, s_pcm);
                s_pcmAt = (int)s_skip; s_skip = 0; s_at++;
                continue;
            }
            int k = s_pcmN - s_pcmAt; if (k > n - got) k = n - got;
            memcpy(out + got, s_pcm + s_pcmAt, (size_t)k * sizeof(int16_t));
            s_pcmAt += k; got += k; s_pos += (uint32_t)k;
        }
        if (got < n && s_pos < s_end) s_gaps++;
        hungry = s_h1 < s_nBlk && s_h1 - s_at < s_ringN / 2;
    }
    if (hungry) xTaskNotifyGive(s_task);
    return got;
}
void wrote(int n) { if (n > 0) { Lock l(s_mx); s_wroteUs = micros(); s_wrote = true; } }
void started() { s_run = true; s_gaps = 0; }
void stopped() { s_run = false; Serial.printf("[filmsound] quiet at %lu ms, %lu gaps, stack never used: reader %u, speaker %u\n", (unsigned long)s_last, (unsigned long)s_gaps, (unsigned)uxTaskGetStackHighWaterMark(s_task), (unsigned)uxTaskGetStackHighWaterMark(nullptr)); }
}  // namespace FilmSound
#endif
