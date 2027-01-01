// Art packs onto the SD card over the cable -- see include/art_packs.h.
#include "serial_drain.h"
#include "serial_flush.h"
#include "art_packs.h"
#include "alley_bg.h"
#include "pack_shelf.h"
#include "outfit_pack.h"
#include "theater.h"
#include <esp_heap_caps.h>
#include <errno.h>
__attribute__((weak)) void uiSignalRelease();   // ui_signal.cpp: the show lets go of its buffers (none on stepping-stone builds)
void consoleLendFrame();      // main.cpp: the screen's frame memory, lent
bool consoleRestoreFrame();   // false: it could not come back (a restart brings it)

// Films onto the card over the cable (THEATER PUT) on every board with art
// packs, and on the S3 boards that play films but take no art pack (the
// 3.5in Freenove, the CrowPanel).
#if defined(ARDUINO_ARCH_ESP32) && (SQW_ART_PACK || defined(SQW_S3))
#define SQW_FILM_PUT 1
#else
#define SQW_FILM_PUT 0
#endif

#if SQW_FILM_PUT

#include <Arduino.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_push.h"
#include <esp_rom_crc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

namespace ArtPacks {
namespace {

const size_t   BLOCK    = 256;                  // the console's receive buffer is 256 bytes

// The chip's own CRC-32 (zlib's), in ROM: the bit-by-bit loop below cost a
// film copy a few hundred ms a megabyte.
uint32_t crc32(uint32_t c, const uint8_t* p, size_t n) {
    return esp_rom_crc32_le(c, p, (uint32_t)n);
}
[[maybe_unused]] uint32_t crc32Slow(uint32_t c, const uint8_t* p, size_t n) {
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

// The file off the cable, `size` bytes in 256-byte blocks, each handed to
// `sink` and answered "[pk]". Lock-step: the PC sends a block only after the
// last one was answered, so nothing waits in the 256-byte receive buffer
// while it is written. The main loop is held here for the few seconds it
// takes. nullptr when it all arrived, else why not.
// With ackEvery > 1 (a FAST film copy, the PC well ahead) the answers go
// out that many at a time, in one write: one "[pk]" a block cost the S3's
// USB port a millisecond or two each, which held a copy to ~128 KB/s.
const char* receive(uint32_t size, bool (*sink)(int, const uint8_t*, size_t), int fd,
                    uint32_t& crc, char* whyBuf, size_t whyCap, uint8_t ackEvery = 1) {
    static const char PK16[] = "[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n[pk]\n";
    if (ackEvery < 1) ackEvery = 1; if (ackEvery > 16) ackEvery = 16;
    uint8_t owed = 0;
    // A FAST copy answers with the running total of blocks, "[pa N]": a
    // line from another task that lands in the middle of a run of "[pk]"s
    // used to cost the PC an answer for good, and with too few left it
    // stopped sending while the board waited for the rest.
    auto ackOut = [&](uint32_t gotNow, uint8_t n) {
        if (ackEvery > 1) { char a[20]; const int k = snprintf(a, sizeof a, "[pa %u]\n", (unsigned)((gotNow + BLOCK - 1) / BLOCK)); Serial.write((const uint8_t*)a, (size_t)k); }
        else Serial.write((const uint8_t*)PK16, (size_t)n * 5);
    };
    uint8_t buf[BLOCK];
    uint32_t got = 0;
    crc = 0;
    while (got < size) {
        const size_t want_n = (size - got) < BLOCK ? (size_t)(size - got) : BLOCK;
        size_t have = 0;
        const uint32_t t0 = millis(); uint32_t t1 = t0;
        while (have < want_n && millis() - t0 < 4000) {
            const int a = Serial.available();
            if (a > 0) { have += Serial.read(buf + have, (size_t)a < want_n - have ? (size_t)a : want_n - have); t1 = millis(); }
            else if (millis() - t1 < 3) delayMicroseconds(30);   // more is on its way: a 1 ms sleep each time held a copy to ~128 KB/s
            else {
                // Quiet for 20 ms with answers owed: send them now. The PC
                // may be waiting on exactly those before it sends more.
                if (owed && millis() - t1 > 20) { ackOut(got, owed); owed = 0; }
                delay(1);
            }
        }
        if (have != want_n) {
            snprintf(whyBuf, whyCap, "the computer stopped sending (%u of %u bytes at %u)",
                     (unsigned)have, (unsigned)want_n, (unsigned)got);
            return whyBuf;
        }
        crc = crc32(crc, buf, want_n);
        if (!sink(fd, buf, want_n)) return "the board would not take it (full?)";
        got += want_n;
        if (++owed >= ackEvery || got >= size) { ackOut(got, owed); owed = 0; }
    }
    return nullptr;
}

bool cardSink(int fd, const uint8_t* p, size_t n) {
    FramePush::busLock();
    const ssize_t w = ::write(fd, p, n);
    FramePush::busUnlock();
    return w == (ssize_t)n;
}

}  // namespace

#if SQW_ART_PACK
namespace {
const char*    DIR_PATH = "/sd/packs";
const uint32_t MAX_SIZE = 4u * 1024u * 1024u;   // a pack is a few hundred KB; this is a sanity cap
bool goodName(const char* n) {
    const size_t len = strlen(n);
    if (len < 1 || len > 8) return false;
    for (size_t i = 0; i < len; i++)
        if (!(isupper((unsigned char)n[i]) || isdigit((unsigned char)n[i]) || n[i] == '_')) return false;
    return true;
}

// Every pack the board knows about lets go of its file, and looks again
// afterwards: ALLEY CAT, and his 3D outfits. (A pack read from the
// board's own flash is held in PSRAM and keeps drawing while it is written.)
void packsLetGo()   { AlleyBg::cardGone(); Wear::cardGone(); }
void packsLookAgain() { AlleyBg::cardMounted(); Wear::look(); }

void pathOf(char* out, size_t cap, const char* name, const char* ext) {
    snprintf(out, cap, "%s/%s.%s", DIR_PATH, name, ext);
}

// NAME.NEW in place of NAME.PAK. The caller holds the bus and the packs
// have let go of the card.
bool swapIn(const char* name) {
    char tmp[40], dst[40];
    pathOf(tmp, sizeof tmp, name, "NEW");
    pathOf(dst, sizeof dst, name, "PAK");
    ::unlink(dst);
    return ::rename(tmp, dst) == 0;
}

// A swap the WiFi update's task is waiting on (finish() -> tick()).
char          s_swapName[12] = "";
volatile int8_t s_swapState = 0;   // 0 none, 1 asked, 4 tick() at it, 2 done, 3 failed

// One side takes the asked hand-off: tick() to do it, finish() to call it off.
bool swapClaim(int8_t to) {
    int8_t want = 1;
    return __atomic_compare_exchange_n(&s_swapState, &want, to, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

#if SQW_PACK_SHELF
// newFile()'s answer on a board whose packs live in its flash.
const int SHELF_FD = 1000;
bool s_swapShelf = false;
bool shelfSink(int, const uint8_t* p, size_t n) { return PackShelf::write(p, n); }

bool putShelf(const char* name, uint32_t size, uint32_t want) {
    if (size > PackShelf::maxSize()) { Serial.println("[pack] put failed: too big for the board's pack space"); return false; }
    if (!PackShelf::begin(name))     { Serial.println("[pack] put failed: no room in the board's pack space"); return false; }
    Serial.println("[pack] put ready");
    char whyBuf[64];
    uint32_t crc = 0;
    const char* why = receive(size, shelfSink, 0, crc, whyBuf, sizeof whyBuf);
    if (!why && crc != want) why = "it arrived damaged (checksum)";
    if (why) {
        PackShelf::abort();
        Serial.printf("[pack] put failed: %s\n", why);
        return false;
    }
    packsLetGo();
    const bool ok = PackShelf::commit();
    packsLookAgain();
    if (!ok) { Serial.println("[pack] put failed: it did not read back right from flash"); return false; }
    Serial.printf("[pack] put done %s.PAK %u bytes\n", name, (unsigned)size);
    return true;
}
#endif

}  // namespace

// The one file slot of a board without PSRAM, back from a film that is holding
// it: with the slot taken no pack opens, and every one read as out of date.
struct Slot {
    const bool parked = Theater::reelPark();
    ~Slot() { if (parked) Theater::reelUnpark(); }
};

void list() {
#if SQW_PACK_SHELF
    if (PackShelf::ok()) { PackShelf::list(); if (SQW_WEAR) Serial.println("[pack] takes outfits"); Serial.println("[pack] ls end"); return; }
#endif
    Slot slot;
    FramePush::busLock();
    DIR* d = ::opendir(DIR_PATH);
    if (d) {
        while (dirent* e = ::readdir(d)) {
            const char* n = e->d_name;
            const size_t len = strlen(n);
            if (len < 5 || strcasecmp(n + len - 4, ".PAK") != 0) continue;
            char path[48];
            snprintf(path, sizeof path, "%s/%s", DIR_PATH, n);
            struct stat st{};
            uint8_t h[32] = {0};
            const int fd = ::open(path, O_RDONLY);
            if (fd >= 0) {
                ::fstat(fd, &st);
                if (::read(fd, h, sizeof h) != (ssize_t)sizeof h) memset(h, 0, sizeof h);
                ::close(fd);
            }
            // The CRC in the header covers the body; the page compares it
            // with the one in its own copy to say whether this one is current.
            const uint32_t crc = (uint32_t)h[28] | ((uint32_t)h[29] << 8) | ((uint32_t)h[30] << 16) | ((uint32_t)h[31] << 24);
            Serial.printf("[pack] has %s %u %08x\n", n, (unsigned)st.st_size, (unsigned)crc);
        }
        ::closedir(d);
    }
    FramePush::busUnlock();
    if (SQW_WEAR) Serial.println("[pack] takes outfits");   // the flasher offers those only to a board that says so
    Serial.println("[pack] ls end");
}

bool put(const char* name, uint32_t size, uint32_t want) {
    if (!goodName(name))               { Serial.println("[pack] put failed: bad name"); return false; }
    if (size < 128 || size > MAX_SIZE) { Serial.println("[pack] put failed: bad size"); return false; }
#if SQW_PACK_SHELF
    if (PackShelf::ok()) return putShelf(name, size, want);
#endif
    char tmp[40];
    pathOf(tmp, sizeof tmp, name, "NEW");

    // The packs stop reading the card while it is written: ALLEY CAT steps
    // out and the stock pet stands in until the new file is checked.
    packsLetGo();
    Slot slot;
    FramePush::busLock();
    ::mkdir(DIR_PATH, 0777);
    ::unlink(tmp);
    const int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    const int err = errno;
    FramePush::busUnlock();
    if (fd < 0) {
        Serial.printf("[pack] put failed: cannot write to the card (is one in? error %d)\n", err);
        packsLookAgain();
        return false;
    }
    Serial.println("[pack] put ready");

    char whyBuf[64];
    uint32_t crc = 0;
    const char* why = receive(size, cardSink, fd, crc, whyBuf, sizeof whyBuf);

    FramePush::busLock();
    ::close(fd);
    if (!why && crc != want) why = "it arrived damaged (checksum)";
    if (!why && !swapIn(name)) why = "could not rename it into place";
    if (why) ::unlink(tmp);
    FramePush::busUnlock();

    packsLookAgain();
    if (why) {
        Serial.printf("[pack] put failed: %s\n", why);
        // Anything already sent past this point lands in the console as
        // junk lines; they are answered with its usual help and dropped.
        return false;
    }
    Serial.printf("[pack] put done %s.PAK %u bytes\n", name, (unsigned)size);
    return true;
}

#endif  // SQW_ART_PACK

// ---- SQUACHWATCH THEATER's files, into /theater/ -------------------------

namespace {
bool goodFilmName(const char* n) {
    const size_t len = strlen(n);
    if (len < 5 || len > 44) return false;
    const char* ext = n + len - 4;
    if (strcmp(ext, ".sqr") != 0 && strcmp(ext, ".txt") != 0 && strcmp(ext, ".cap") != 0 && strcmp(ext, ".sqg") != 0 && strcmp(ext, ".sqa") != 0 && strcmp(ext, ".wav") != 0 && strcmp(ext, ".sqb") != 0) return false;   // .sqg, .sqa: games, .wav: a soundtrack
    for (size_t i = 0; i < len - 4; i++)
        if (!(islower((unsigned char)n[i]) || isdigit((unsigned char)n[i]) || n[i] == '_' || n[i] == '-')) return false;
    return true;
}
}  // namespace

// FAST: the console's 256-byte receive buffer is what holds a copy to about
// 80 KB/s (the PC can only send two blocks ahead). For a film, the show lets
// go of its buffers and the console comes back up with a big receive buffer
// for the copy, so the PC can keep the cable full; it goes back to 256 after.
// The size is told to the PC in "put ready <blocks ahead>".
// The frame lent to a FAST copy often cannot come back (the radios take
// some of its room while it is out), so the show draws unbuffered until
// THEATER END restarts the board.
bool s_frameGone = false;
// A film goes onto the card in big writes, not the cable's 256-byte blocks
// (each small write reads and rewrites a whole sector), and by a task of
// its own on the other core: the next 32 KB comes in off the cable while
// the last is written. Two buffers, PSRAM where there is some, else what
// the lent frame left; with none it writes block by block as before.
struct WBuf { uint8_t* p; size_t n; };
uint8_t* s_wb[2] = { nullptr, nullptr }; size_t s_wcap = 0, s_wn = 0; int s_wcur = 0, s_wfd = -1;
QueueHandle_t s_wFull = nullptr, s_wFree = nullptr; SemaphoreHandle_t s_wDone = nullptr;
volatile bool s_wErr = false;
// No PSRAM (the plain CYD): one buffer, written in line. The writer task's
// card writes there stalled the console's port until bytes were lost.
bool s_wSync = false;
void writerTask(void*) {
    for (WBuf b; xQueueReceive(s_wFull, &b, portMAX_DELAY) == pdTRUE && b.p; ) {
        FramePush::busLock();
        const ssize_t w = ::write(s_wfd, b.p, b.n);
        FramePush::busUnlock();
        if (w != (ssize_t)b.n) s_wErr = true;
        xQueueSend(s_wFree, &b.p, portMAX_DELAY);
    }
    xSemaphoreGive(s_wDone);
    vTaskDelete(nullptr);
}
// The full buffer off to the writer, and the next free one to fill.
bool wHand() {
    if (!s_wn) return !s_wErr;
    if (s_wSync) {
        FramePush::busLock();
        const ssize_t w = ::write(s_wfd, s_wb[0], s_wn);
        FramePush::busUnlock();
        if (w != (ssize_t)s_wn) s_wErr = true;
        s_wn = 0;
        return !s_wErr;
    }
    WBuf b = { s_wb[s_wcur], s_wn };
    xQueueSend(s_wFull, &b, portMAX_DELAY);
    uint8_t* next = nullptr; xQueueReceive(s_wFree, &next, portMAX_DELAY);
    s_wcur = next == s_wb[0] ? 0 : 1; s_wn = 0;
    return !s_wErr;
}
bool filmSink(int fd, const uint8_t* p, size_t n) {
    if (!s_wcap) return cardSink(fd, p, n);
    if (s_wn + n > s_wcap && !wHand()) return false;
    memcpy(s_wb[s_wcur] + s_wn, p, n); s_wn += n;
    return true;
}
void wPut();
bool wGet(int fd) {
    s_wn = 0; s_wcur = 0; s_wErr = false; s_wfd = fd; s_wcap = 0;
    s_wSync = !heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if (s_wSync) {
        for (size_t c : { (size_t)32768, (size_t)16384, (size_t)8192 })
            if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) > c + 8192 && (s_wb[0] = (uint8_t*)heap_caps_malloc(c, MALLOC_CAP_8BIT)) != nullptr) { s_wcap = c; return true; }
        return false;
    }
    for (size_t c : { (size_t)32768, (size_t)16384, (size_t)8192 }) {
        for (int k = 0; k < 2; k++) {
            s_wb[k] = (uint8_t*)heap_caps_malloc(c, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!s_wb[k] && heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) > c + 8192) s_wb[k] = (uint8_t*)heap_caps_malloc(c, MALLOC_CAP_8BIT);
        }
        if (s_wb[0] && s_wb[1]) { s_wcap = c; break; }
        free(s_wb[0]); free(s_wb[1]); s_wb[0] = s_wb[1] = nullptr;
    }
    if (!s_wcap) return false;
    s_wFull = xQueueCreate(1, sizeof(WBuf)); s_wFree = xQueueCreate(2, sizeof(uint8_t*)); s_wDone = xSemaphoreCreateBinary();
    if (!s_wFull || !s_wFree || !s_wDone ||
        xTaskCreatePinnedToCore(writerTask, "filmwr", 4096, nullptr, 2, nullptr, 0) != pdPASS) { wPut(); return false; }
    xQueueSend(s_wFree, &s_wb[1], 0);   // [0] is being filled; [1] waits its turn
    return true;
}
// The last of it written, the writer told to stop and waited for.
bool wFlush() {
    if (!s_wcap) return true;
    if (s_wSync) return wHand();
    bool ok = wHand();
    WBuf stop = { nullptr, 0 };
    xQueueSend(s_wFull, &stop, portMAX_DELAY);
    xSemaphoreTake(s_wDone, portMAX_DELAY);
    return ok && !s_wErr;
}
void wPut() {
    if (s_wFull) vQueueDelete(s_wFull); if (s_wFree) vQueueDelete(s_wFree); if (s_wDone) vSemaphoreDelete(s_wDone);
    s_wFull = s_wFree = nullptr; s_wDone = nullptr;
    free(s_wb[0]); free(s_wb[1]); s_wb[0] = s_wb[1] = nullptr; s_wcap = s_wn = 0;
}
size_t bigConsole() {
    if (uiSignalRelease) uiSignalRelease();
    consoleLendFrame();   // main.cpp: the screen's frame memory, as a WiFi update borrows it
    const size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    size_t ring = big > 3072 ? big - 1536 : 0;   // the rest for the driver and anything else
    if (ring > 32768) ring = 32768;
    ring &= ~(size_t)255;
    Serial.printf("[theater] fast: %u free in one piece, buffer %u\n", (unsigned)big, (unsigned)(ring >= 1024 ? ring : 0));
    if (ring < 1024) { if (!consoleRestoreFrame()) s_frameGone = true; return 0; }
    const uint32_t baud = Serial.baudRate();
    serialFlush(); Serial.end();
    if (!Serial.setRxBufferSize(ring)) ring = 0;
    Serial.begin(baud);
    if (Serial.baudRate() == 0) {   // it would not come up with that much: back as it was
        Serial.end(); Serial.setRxBufferSize(256); Serial.begin(baud); ring = 0;
    }
    return ring;
}
void smallConsole() {
    const uint32_t baud = Serial.baudRate();
    serialFlush(); Serial.end(); Serial.setRxBufferSize(256); Serial.begin(baud);
    if (!consoleRestoreFrame()) s_frameGone = true;
}

bool putTheater(const char* name, uint32_t size, uint32_t want, bool fast) {
    // "bumpers/NAME": into the theater folder's bumpers/ (NEWSROOM's card bumpers)
    const bool bump = !strncasecmp(name, "bumpers/", 8);
    if (bump) name += 8;
    if (!goodFilmName(name)) { Serial.println("[theater] put failed: bad name"); return false; }
    if (size < 1 || size > 1024u * 1024u * 1024u) { Serial.println("[theater] put failed: bad size"); return false; }
    char tmp[72], dst[72];
    const char* dir = bump ? "/sd/theater/bumpers" : "/sd/theater";
    snprintf(dst, sizeof dst, "%s/%s", dir, name);
    snprintf(tmp, sizeof tmp, "%s/%s.new", dir, name);
    Theater::close();   // the show lets go of a reel it may be playing
    FramePush::busLock();
    ::mkdir("/sd/theater", 0777);
    if (bump) ::mkdir(dir, 0777);
    ::unlink(tmp);
    const int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    FramePush::busUnlock();
    if (fd < 0) { Serial.println("[theater] put failed: cannot write to the card (is one in?)"); return false; }
    const size_t ring = fast ? bigConsole() : 0;
    wGet(fd);
    // blocks the PC may send ahead: the receive buffer's worth less one, or two (256 + the UART's 128)
    Serial.printf("[theater] put ready %u\n", ring ? (unsigned)(ring / 256 - 1) : 2u);
    char whyBuf[64];
    uint32_t crc = 0;
    const uint32_t t0 = millis();
#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT
    if (ring) { Serial.setRxFIFOFull(64); }   // empty the chip's 128-byte FIFO at half full, not 112
#endif
    const char* why = receive(size, filmSink, fd, crc, whyBuf, sizeof whyBuf, ring >= 8192 ? 16 : 1);
    if (!wFlush() && !why) why = "the board would not take it (full?)";
    const unsigned wcap = (unsigned)s_wcap;
    wPut();
    if (ring) smallConsole();
    FramePush::busLock();
    ::close(fd);
    if (!why && crc != want) why = "it arrived damaged (checksum)";
    if (!why) { ::unlink(dst); if (::rename(tmp, dst) != 0) why = "could not rename it into place"; }
    if (why) ::unlink(tmp);
    FramePush::busUnlock();
    if (why) { Serial.printf("[theater] put failed: %s\n", why); return false; }
    const uint32_t s = (millis() - t0) / 1000;
    Serial.printf("[theater] put done %s %u bytes in %u s (card writes of %u)\n", name, (unsigned)size, (unsigned)s, wcap ? wcap : 256u);
    return true;
}

bool rmTheater(const char* name) {
    const bool bump = !strncasecmp(name, "bumpers/", 8);
    if (bump) name += 8;
    if (!goodFilmName(name)) { Serial.println("[theater] rm failed: bad name"); return false; }
    char p[72]; snprintf(p, sizeof p, "%s/%s", bump ? "/sd/theater/bumpers" : "/sd/theater", name);
    Theater::close();
    FramePush::busLock();
    const bool ok = ::unlink(p) == 0;
    FramePush::busUnlock();
    Serial.printf(ok ? "[theater] rm done %s\n" : "[theater] rm failed: no %s\n", p);
    return ok;
}

void endTheater() {
    if (!s_frameGone) { Serial.println("[theater] end"); return; }
    Serial.println("[theater] end: restarting to get the screen's memory back");
    serialDrain(); delay(100);
    ESP.restart();
}

void listTheater() {
    FramePush::busLock();
    if (DIR* d = ::opendir("/sd/theater")) {
        for (struct dirent* e; (e = ::readdir(d)) != nullptr; ) {
            if (e->d_name[0] == '.') continue;
            char p[300]; snprintf(p, sizeof p, "/sd/theater/%s", e->d_name);
            struct stat st; const long sz = ::stat(p, &st) == 0 ? (long)st.st_size : -1;
            Serial.printf("[theater] has %s %ld\n", e->d_name, sz);
        }
        ::closedir(d);
    }
    FramePush::busUnlock();
    Serial.println("[theater] ls end");
}

#if SQW_ART_PACK
// ---- the WiFi update's side ----------------------------------------------

bool cardIn() {
#if SQW_PACK_SHELF
    if (PackShelf::ok()) return true;   // the board's own flash, card or no card
#endif
    FramePush::busLock();
    DIR* d = ::opendir("/sd");
    if (d) ::closedir(d);
    FramePush::busUnlock();
    return d != nullptr;
}

uint32_t onCard(const char* name) {
    if (!goodName(name)) return 0;
    uint8_t h[32] = {0};
#if SQW_PACK_SHELF
    if (PackShelf::ok()) {
        int slot;
        if (!PackShelf::find(name, slot) || !PackShelf::read(slot, 0, h, sizeof h) || memcmp(h, "SQPK", 4) != 0) return 0;
        return (uint32_t)h[28] | ((uint32_t)h[29] << 8) | ((uint32_t)h[30] << 16) | ((uint32_t)h[31] << 24);
    }
#endif
    char path[40];
    pathOf(path, sizeof path, name, "PAK");
    FramePush::busLock();
    const int fd = ::open(path, O_RDONLY);
    bool ok = false;
    if (fd >= 0) { ok = ::read(fd, h, sizeof h) == (ssize_t)sizeof h; ::close(fd); }
    FramePush::busUnlock();
    if (!ok || memcmp(h, "SQPK", 4) != 0) return 0;
    return (uint32_t)h[28] | ((uint32_t)h[29] << 8) | ((uint32_t)h[30] << 16) | ((uint32_t)h[31] << 24);
}

int newFile(const char* name) {
    if (!goodName(name)) return -1;
#if SQW_PACK_SHELF
    if (PackShelf::ok()) return PackShelf::begin(name) ? SHELF_FD : -1;
#endif
    char tmp[40];
    pathOf(tmp, sizeof tmp, name, "NEW");
    FramePush::busLock();
    ::mkdir(DIR_PATH, 0777);
    ::unlink(tmp);
    const int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    FramePush::busUnlock();
    return fd;
}

bool write(int fd, const uint8_t* p, size_t n) {
#if SQW_PACK_SHELF
    if (fd == SHELF_FD) return PackShelf::write(p, n);
#endif
    return cardSink(fd, p, n);
}

bool finish(int fd, const char* name, bool ok) {
#if SQW_PACK_SHELF
    s_swapShelf = fd == SHELF_FD;
    if (s_swapShelf && !ok) { PackShelf::abort(); return false; }
    if (!s_swapShelf)
#endif
    {
        FramePush::busLock();
        ::close(fd);
        FramePush::busUnlock();
    }
    if (ok) {
        strncpy(s_swapName, name, sizeof s_swapName - 1);
        s_swapName[sizeof s_swapName - 1] = 0;
        s_swapState = 1;
        const uint32_t t0 = millis();
        while (s_swapState == 1 && millis() - t0 < 10000) delay(20);
        // Not taken in 10 s: called off, so a late tick() cannot put in
        // place a pack this side has already reported as failed. Taken: it
        // is a label write or a rename, so wait for it to end.
        if (swapClaim(0)) {
            ok = false;
#if SQW_PACK_SHELF
            if (s_swapShelf) PackShelf::abort();   // or the shelf stays busy until a restart
#endif
        } else {
            while (s_swapState == 4 && millis() - t0 < 60000) delay(20);
            ok = s_swapState == 2;
        }
        s_swapState = 0;
    }
#if SQW_PACK_SHELF
    if (s_swapShelf) return ok;   // tick() labelled it, or dropped it
#endif
    if (!ok) {
        char tmp[40];
        pathOf(tmp, sizeof tmp, name, "NEW");
        FramePush::busLock();
        ::unlink(tmp);
        FramePush::busUnlock();
    }
    return ok;
}

void tick() {
    if (s_swapState != 1 || !swapClaim(4)) return;
    packsLetGo();
    bool ok;
#if SQW_PACK_SHELF
    if (s_swapShelf) {
        ok = PackShelf::commit();
    } else
#endif
    {
        FramePush::busLock();
        ok = swapIn(s_swapName);
        FramePush::busUnlock();
    }
    packsLookAgain();
    Serial.printf("[pack] %s.PAK %s\n", s_swapName, ok ? "in place" : "could not be put in place");
    s_swapState = ok ? 2 : 3;
}

#else  // an S3 board that takes films but no art packs
void list() {
    Serial.println("[pack] this board has no art packs");
    Serial.println("[pack] ls end");
}
bool put(const char*, uint32_t, uint32_t) {
    Serial.println("[pack] put failed: this board has no art packs");
    return false;
}
bool     cardIn()                                 { return false; }
uint32_t onCard(const char*)                      { return 0; }
int      newFile(const char*)                     { return -1; }
bool     write(int, const uint8_t*, size_t)       { return false; }
bool     finish(int, const char*, bool)           { return false; }
void     tick()                                   {}
#endif  // SQW_ART_PACK

}  // namespace ArtPacks

#else  // a board without art packs or films, and the emulator

#include <Arduino.h>
namespace ArtPacks {
void list() {
    Serial.println("[pack] this board has no art packs");
    Serial.println("[pack] ls end");
}
bool put(const char*, uint32_t, uint32_t) {
    Serial.println("[pack] put failed: this board has no art packs");
    return false;
}
bool putTheater(const char*, uint32_t, uint32_t, bool) { Serial.println("[theater] put failed: not on this board"); return false; }
bool rmTheater(const char*) { Serial.println("[theater] rm failed: not on this board"); return false; }
void listTheater() { Serial.println("[theater] ls end"); }
void endTheater() { Serial.println("[theater] end"); }
bool     cardIn()                                 { return false; }
uint32_t onCard(const char*)                      { return 0; }
int      newFile(const char*)                     { return -1; }
bool     write(int, const uint8_t*, size_t)       { return false; }
bool     finish(int, const char*, bool)           { return false; }
void     tick()                                   {}
}

#endif
