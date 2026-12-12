// Art packs onto the SD card over the cable -- see include/art_packs.h.
#include "art_packs.h"
#include "alley_bg.h"
#include "pack_shelf.h"

#if SQW_ART_PACK && defined(ARDUINO_ARCH_ESP32)

#include <Arduino.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_push.h"

namespace ArtPacks {
namespace {

const char*    DIR_PATH = "/sd/packs";
const uint32_t MAX_SIZE = 4u * 1024u * 1024u;   // a pack is a few hundred KB; this is a sanity cap
const size_t   BLOCK    = 256;                  // the console's receive buffer is 256 bytes

uint32_t crc32(uint32_t c, const uint8_t* p, size_t n) {
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

bool goodName(const char* n) {
    const size_t len = strlen(n);
    if (len < 1 || len > 8) return false;
    for (size_t i = 0; i < len; i++)
        if (!(isupper((unsigned char)n[i]) || isdigit((unsigned char)n[i]) || n[i] == '_')) return false;
    return true;
}

// Every pack the board knows about lets go of its file, and looks again
// afterwards. ALLEY CAT is the only one so far. (A pack read from the
// board's own flash is held in PSRAM and keeps drawing while it is written.)
void packsLetGo()   { AlleyBg::cardGone(); }
void packsLookAgain() { AlleyBg::cardMounted(); }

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

// The file off the cable, `size` bytes in 256-byte blocks, each handed to
// `sink` and answered "[pk]". Lock-step: the PC sends a block only after the
// last one was answered, so nothing waits in the 256-byte receive buffer
// while it is written. The main loop is held here for the few seconds it
// takes. nullptr when it all arrived, else why not.
const char* receive(uint32_t size, bool (*sink)(int, const uint8_t*, size_t), int fd,
                    uint32_t& crc, char* whyBuf, size_t whyCap) {
    uint8_t buf[BLOCK];
    uint32_t got = 0;
    crc = 0;
    while (got < size) {
        const size_t want_n = (size - got) < BLOCK ? (size_t)(size - got) : BLOCK;
        size_t have = 0;
        const uint32_t t0 = millis();
        while (have < want_n && millis() - t0 < 4000) {
            const int a = Serial.available();
            if (a > 0) have += Serial.read(buf + have, (size_t)a < want_n - have ? (size_t)a : want_n - have);
            else delay(1);
        }
        if (have != want_n) {
            snprintf(whyBuf, whyCap, "the computer stopped sending (%u of %u bytes at %u)",
                     (unsigned)have, (unsigned)want_n, (unsigned)got);
            return whyBuf;
        }
        crc = crc32(crc, buf, want_n);
        if (!sink(fd, buf, want_n)) return "the board would not take it (full?)";
        got += want_n;
        Serial.print("[pk]\n");
    }
    return nullptr;
}

bool cardSink(int fd, const uint8_t* p, size_t n) {
    FramePush::busLock();
    const ssize_t w = ::write(fd, p, n);
    FramePush::busUnlock();
    return w == (ssize_t)n;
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

void list() {
#if SQW_PACK_SHELF
    if (PackShelf::ok()) { PackShelf::list(); Serial.println("[pack] ls end"); return; }
#endif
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
    FramePush::busLock();
    ::mkdir(DIR_PATH, 0777);
    ::unlink(tmp);
    const int fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    FramePush::busUnlock();
    if (fd < 0) {
        Serial.println("[pack] put failed: cannot write to the card (is one in?)");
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

}  // namespace ArtPacks

#else  // a board without art packs, and the emulator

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
bool     cardIn()                                 { return false; }
uint32_t onCard(const char*)                      { return 0; }
int      newFile(const char*)                     { return -1; }
bool     write(int, const uint8_t*, size_t)       { return false; }
bool     finish(int, const char*, bool)           { return false; }
void     tick()                                   {}
}

#endif
