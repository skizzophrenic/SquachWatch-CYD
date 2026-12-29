// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// The save on the SD card (save_file.cpp): what may go in it, and that a file
// comes back as it went in or not at all.
#include "save_file.h"
#include "test_util.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace SaveFile;
#define CHECK(x) ck(#x, (x))

namespace {
struct Row { uint8_t type; std::string ns, key; std::vector<uint8_t> data; };
Entry entryOf(const Row& r) { Entry e = { r.type, r.ns.c_str(), r.key.c_str(), r.data.data(), (uint16_t)r.data.size() }; return e; }

std::vector<uint8_t> writeFile(const std::vector<Row>& rows) {
    std::vector<uint8_t> body;
    Head h; memset(&h, 0, sizeof h);
    for (const Row& r : rows) {
        const Entry e = entryOf(r);
        uint8_t pre[PRE_MAX];
        const uint16_t n = pack(e, pre);
        if (!n) continue;
        body.insert(body.end(), pre, pre + n);
        body.insert(body.end(), r.data.begin(), r.data.end());
        h.mark += mark(e); h.entries++;
    }
    h.bytes = (uint32_t)body.size(); h.crc = crc32(0, body.data(), body.size());
    strcpy(h.env, "cyd-next"); strcpy(h.version, "v2"); strcpy(h.day, "DEC 26");
    seal(h);
    std::vector<uint8_t> f((uint8_t*)&h, (uint8_t*)&h + sizeof h);
    f.insert(f.end(), body.begin(), body.end());
    return f;
}
bool readFile(const std::vector<uint8_t>& f, std::vector<Row>& out) {
    Head h;
    if (f.size() < sizeof h) return false;
    memcpy(&h, f.data(), sizeof h);
    if (!good(h) || f.size() != sizeof h + h.bytes || crc32(0, f.data() + sizeof h, h.bytes) != h.crc) return false;
    size_t at = sizeof h;
    for (uint16_t i = 0; i < h.entries; i++) {
        Lead l; char ns[16], key[16];
        if (at + LEAD > f.size() || !lead(&f[at], l)) return false;
        at += LEAD;
        if (at + l.nsLen + l.keyLen + l.len > f.size()) return false;
        names(l, &f[at], ns, key); at += l.nsLen + l.keyLen;
        Row r = { l.type, ns, key, std::vector<uint8_t>(f.begin() + at, f.begin() + at + l.len) };
        out.push_back(r); at += l.len;
    }
    return at == f.size();
}
}

int main() {
    // Secrets, and what belongs to somebody else in the same store.
    const char* const never[][2] = {
        { "otawifi", "pass0" }, { "meshtalk", "phrase" }, { "meshtalk", "key" }, { "security", "hash" }, { "security", "salt" },
        { "security", "dhash" }, { "wigle", "key" }, { "wardrive", "on" }, { "loradm", "priv" }, { "loranames", "n0" }, { "regulars", "r" },
        { "settings", "loraChans" }, { "nvs.net80211", "sta.pswd" }, { "phy", "cal_data" }, { "launcher", "init" },
        { "clock", "last" }, { "sqwart", "shelf" }, { "ota", "v_app0" }, { "", "x" }, { "bruce", "pass" }, { "Settings", "pal" },
    };
    for (const auto& n : never) CHECK(rule(n[0], n[1]) == Keep::NO);
    CHECK(rule(nullptr, "x") == Keep::NO);
    CHECK(rule("settings", "pal") == Keep::YES);
    CHECK(rule("settings", "tz") == Keep::YES);
    CHECK(rule("squachy", "over9000") == Keep::YES);
    CHECK(rule("squachwatch", "total") == Keep::YES);
    CHECK(rule("ignore", "list") == Keep::YES);
    // The panel and the glass are this board's own.
    CHECK(rule("settings", "inv") == Keep::SAME_BOARD);
    CHECK(rule("settings", "rgbswap") == Keep::SAME_BOARD);
    CHECK(rule("touchfit", "fit") == Keep::SAME_BOARD);

    std::vector<Row> rows;
    rows.push_back({ 1, "squachy", "over9000", { 1 } });
    rows.push_back({ 4, "squachwatch", "total", { 1, 2, 3, 4 } });
    rows.push_back({ 0x21, "squachy", "cname", { 'B', 'O', 'B', 0 } });
    rows.push_back({ 0x42, "ignore", "list", std::vector<uint8_t>(4000, 0xA5) });
    rows.push_back({ 0x42, "dex", "empty", {} });
    rows.push_back({ 1, "fifteen_letters", "fifteen_letters", { 9 } });
    const std::vector<uint8_t> file = writeFile(rows);
    std::vector<Row> back;
    CHECK(readFile(file, back));
    CHECK(back.size() == rows.size());
    for (size_t i = 0; i < rows.size() && i < back.size(); i++)
        CHECK(back[i].type == rows[i].type && back[i].ns == rows[i].ns && back[i].key == rows[i].key && back[i].data == rows[i].data);

    // The mark does not care about the order, and does about every value.
    uint32_t a = 0, b = 0;
    for (size_t i = 0; i < rows.size(); i++) { a += mark(entryOf(rows[i])); b += mark(entryOf(rows[rows.size() - 1 - i])); }
    CHECK(a == b);
    rows[0].data[0] = 0;
    uint32_t c = 0;
    for (const Row& r : rows) c += mark(entryOf(r));
    CHECK(c != a);

    // Any one byte wrong, or the end missing, and there is no save.
    unsigned took = 0;
    for (size_t i = 0; i < file.size(); i += (i < 200 ? 1 : 37)) {
        std::vector<uint8_t> bad = file; bad[i] ^= 0x10;
        std::vector<Row> x; if (readFile(bad, x)) took++;
    }
    CHECK(took == 0);
    std::vector<uint8_t> cut(file.begin(), file.end() - 1);
    std::vector<Row> x; CHECK(!readFile(cut, x));
    // Switched off half way: the header was never sealed.
    std::vector<uint8_t> half = file; memset(half.data(), 0, sizeof(Head));
    CHECK(!readFile(half, x));

    // Not writable: too long a name, too long a value.
    uint8_t pre[PRE_MAX];
    Entry e = { 1, "sixteen_letters_", "k", nullptr, 0 };  CHECK(pack(e, pre) == 0);
    Entry g = { 1, "ns", "", nullptr, 0 };                 CHECK(pack(g, pre) == 0);
    Entry t = { 1, "ns", "k", nullptr, 4001 };             CHECK(pack(t, pre) == 0);
    const uint8_t silly[LEAD] = { 1, 200, 3, 0, 0 };
    Lead l; CHECK(!lead(silly, l));

    CHECK(hashChip(0x112233445566ull) != hashChip(0x112233445567ull));
    return report();
}
