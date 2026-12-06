// Art packs onto the SD card over the cable -- see include/art_packs.h.
#include "art_packs.h"
#include "alley_bg.h"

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
// afterwards. ALLEY CAT is the only one so far.
void packsLetGo()   { AlleyBg::cardGone(); }
void packsLookAgain() { AlleyBg::cardMounted(); }

}  // namespace

void list() {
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
    char tmp[40], dst[40];
    snprintf(tmp, sizeof tmp, "%s/%s.NEW", DIR_PATH, name);
    snprintf(dst, sizeof dst, "%s/%s.PAK", DIR_PATH, name);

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

    // Lock-step: the PC sends a block only after the last one was answered,
    // so nothing waits in the 256-byte receive buffer while the card writes.
    // The main loop is held here for the few seconds it takes.
    uint8_t buf[BLOCK];
    uint32_t got = 0, crc = 0;
    const char* why = nullptr;
    char whyBuf[64];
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
            snprintf(whyBuf, sizeof whyBuf, "the computer stopped sending (%u of %u bytes at %u)",
                     (unsigned)have, (unsigned)want_n, (unsigned)got);
            why = whyBuf;
            break;
        }
        crc = crc32(crc, buf, want_n);
        FramePush::busLock();
        const ssize_t w = ::write(fd, buf, want_n);
        FramePush::busUnlock();
        if (w != (ssize_t)want_n) { why = "the card would not take it (full?)"; break; }
        got += want_n;
        Serial.print("[pk]\n");
    }


    FramePush::busLock();
    ::close(fd);
    if (!why && crc != want) why = "it arrived damaged (checksum)";
    if (!why) {
        ::unlink(dst);
        if (::rename(tmp, dst) != 0) why = "could not rename it into place";
    }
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
}

#endif
