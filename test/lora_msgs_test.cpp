// The decoded-message ring -- src/lora_msgs.cpp -- on a desktop.
//
// One shared ring filtered by channel on the way out, which is a design with an
// off-by-one in every direction: newest-first indexing over a ring that wraps,
// a per-channel filter that has to skip rows without losing count, and fixed
// fields that a long line must not walk off the end of. None of those fail
// loudly on a device -- they show the wrong message under the wrong channel.
#include "lora_msgs.h"
#include "test_util.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>

using namespace Lora;

static Packet pk;

// port 5 is MeshCore::TYPE_GRP_TXT, which is what a group message is; the value
// is the network's, not this ring's.
static void say(Proto p, uint8_t chan, const char* who, const char* what, int16_t rssi, uint32_t ms,
                bool direct = true, uint8_t port = 5) {
    memset(&pk, 0, sizeof pk);
    pk.rssi = rssi;
    pk.snr4 = 24;          // +6.00 dB
    pk.epoch = 1750000000u;
    Msgs::note(p, chan, port, who, 0, what, pk, ms, direct, direct ? 0 : 2);
}

int main() {
    void* mem = malloc(Msgs::bytesNeeded());
    printf("ring: %u bytes (%u kB) for %u messages\n", (unsigned)Msgs::bytesNeeded(),
           (unsigned)(Msgs::bytesNeeded() / 1024), (unsigned)Msgs::CAP);

    suite("Nothing is kept before a store is handed over");
    {
        ck("not ready", !Msgs::ready());
        say(Proto::MESHCORE, 0, "someone", "hello", -80, 1000);
        ck("the message is dropped, not crashed", Msgs::count() == 0);
        ck("a block one byte short is refused", !Msgs::begin(mem, Msgs::bytesNeeded() - 1));
        ck("an exact one is taken", Msgs::begin(mem, Msgs::bytesNeeded()));
    }

    suite("Newest first, with the signal the copy was heard at");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 0, "DL1ABC", "first", -95, 1000);
        say(Proto::MESHCORE, 0, "DL2DEF", "second", -70, 2000);
        ck("two held", Msgs::count() == 2);
        Msgs::Msg m;
        ck("index 0 is the newest", Msgs::at(0, m) && strcmp(m.text, "second") == 0);
        ck("index 1 is the older", Msgs::at(1, m) && strcmp(m.text, "first") == 0);
        ck("past the end is false and zeroed", !Msgs::at(2, m) && m.text[0] == '\0');
        Msgs::at(0, m);
        ck("the signal travels with it", m.rssi == -70 && m.snr4 == 24);
        ck("and the wall clock when it was trusted", m.epoch == 1750000000u);
        ck("the sender is what it claimed", strcmp(m.sender, "DL2DEF") == 0);
        ck("heard first-hand", m.direct && m.hops == 0);
        ck("and it carries the network's own type byte", m.port == 5);
    }

    suite("A relayed copy says so, because its signal is the relay's");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 0, "far away", "over the hill", -60, 1000, false);
        Msgs::Msg m;
        Msgs::at(0, m);
        // -60 dBm looks like a neighbour and is not one: it is how loud the last
        // repeater was. The same distinction the node table makes.
        ck("marked as not direct", !m.direct && m.hops == 2);
        ck("but the reading is kept", m.rssi == -60);
    }

    suite("One channel at a time, over a ring every channel shares");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 0, "a", "public one", -80, 1000);
        say(Proto::MESHCORE, 3, "b", "ping one", -80, 2000);
        say(Proto::MESHCORE, 0, "c", "public two", -80, 3000);
        say(Proto::MESHTASTIC, 0, "d", "a different network's channel 0", -80, 4000);
        say(Proto::MESHCORE, 3, "e", "ping two", -80, 5000);
        ck("five held in total", Msgs::count() == 5);
        ck("two on MeshCore channel 0", Msgs::countFor(Proto::MESHCORE, 0) == 2);
        ck("two on MeshCore channel 3", Msgs::countFor(Proto::MESHCORE, 3) == 2);
        // The proto is part of the identity: Meshtastic channel 0 and MeshCore
        // channel 0 are different channels on different networks, and a filter
        // on the index alone would mix them.
        ck("one on Meshtastic channel 0, not three", Msgs::countFor(Proto::MESHTASTIC, 0) == 1);
        ck("none on a channel nothing arrived on", Msgs::countFor(Proto::MESHCORE, 9) == 0);
        Msgs::Msg m;
        ck("newest first within the channel",
           Msgs::atFor(Proto::MESHCORE, 3, 0, m) && strcmp(m.text, "ping two") == 0);
        ck("and the one before it",
           Msgs::atFor(Proto::MESHCORE, 3, 1, m) && strcmp(m.text, "ping one") == 0);
        ck("past that channel's end is false", !Msgs::atFor(Proto::MESHCORE, 3, 2, m));
        // A page in one pass over the ring, the shape a view wants.
        Msgs::Msg page[4];
        ck("a page of that channel is two rows", Msgs::pageFor(Proto::MESHCORE, 0, page, 4) == 2);
        ck("newest first", strcmp(page[0].text, "public two") == 0 && strcmp(page[1].text, "public one") == 0);
        ck("and it pages", Msgs::pageFor(Proto::MESHCORE, 0, page, 4, 1) == 1 &&
                           strcmp(page[0].text, "public one") == 0);
    }

    suite("An alert and a chat line on one channel stay tellable apart");
    {
        Msgs::clear();
        // Meshtastic PORT_TEXT is 1 and PORT_ALERT is 11. Both decode into the
        // same `text`, and without the port a view would show a critical alert
        // as an ordinary chat line -- so the port rides along rather than the
        // alert being dropped to keep the ring pure.
        say(Proto::MESHTASTIC, 2, "!3b1c9a2e", "on my way", -80, 1000, true, 1);
        say(Proto::MESHTASTIC, 2, "!3b1c9a2e", "SMOKE DETECTED", -80, 2000, true, 11);
        ck("both on the same channel", Msgs::countFor(Proto::MESHTASTIC, 2) == 2);
        Msgs::Msg m;
        ck("the alert is the newest and says which port it came on",
           Msgs::atFor(Proto::MESHTASTIC, 2, 0, m) && m.port == 11 && strcmp(m.text, "SMOKE DETECTED") == 0);
        ck("and the chat line keeps its own", Msgs::atFor(Proto::MESHTASTIC, 2, 1, m) && m.port == 1);
    }

    suite("A busy channel does push a quiet one out, and the count says so");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 3, "quiet", "the one somebody wanted to read", -80, 1);
        for (uint16_t i = 0; i < Msgs::CAP; i++) {
            char t[32]; snprintf(t, sizeof t, "chatter %u", (unsigned)i);
            say(Proto::MESHCORE, 0, "busy", t, -80, (uint32_t)(1000 + i));
        }
        ck("the ring is full and not overfull", Msgs::count() == Msgs::CAP);
        ck("everything that arrived is counted", Msgs::total() == (uint32_t)Msgs::CAP + 1);
        ck("one was pushed out", Msgs::dropped() == 1);
        // The honest consequence, written down in include/lora_msgs.h: the quiet
        // channel's message is gone, and dropped() is how a view says so instead
        // of showing an empty channel with no explanation.
        ck("and it was the quiet channel's", Msgs::countFor(Proto::MESHCORE, 3) == 0);
        Msgs::Msg m;
        ck("the newest is the last of the chatter",
           Msgs::at(0, m) && strcmp(m.text, "chatter 255") == 0);
        ck("the oldest held is the second of it",
           Msgs::at((uint16_t)(Msgs::CAP - 1), m) && strcmp(m.text, "chatter 0") == 0);
    }

    suite("Long fields are cut, never run past");
    {
        Msgs::clear();
        char sender[120], text[400];
        memset(sender, 'S', sizeof sender - 1); sender[sizeof sender - 1] = '\0';
        memset(text, 'T', sizeof text - 1);     text[sizeof text - 1] = '\0';
        say(Proto::MESHCORE, 0, sender, text, -80, 1000);
        Msgs::Msg m;
        Msgs::at(0, m);
        ck("the sender fills its field and is terminated", strlen(m.sender) == sizeof m.sender - 1);
        ck("the text likewise", strlen(m.text) == sizeof m.text - 1);
        // 201 bytes, because MeshCore's GroupText carries 160 and Meshtastic's
        // text 200: nothing real arrives truncated by this ring.
        ck("the text field holds Meshtastic's full 200 characters", sizeof m.text >= 201);
    }

    suite("A frame that opened but said nothing is not a row");
    {
        Msgs::clear();
        // A GRP_DATA never reaches note() at all (lora_nodes.cpp only calls it
        // for a parsed GRP_TXT), and an empty line would fill the ring with
        // blanks and push words out of it.
        say(Proto::MESHCORE, 0, "someone", "", -80, 1000);
        ck("an empty line is not kept", Msgs::count() == 0);
        Msgs::note(Proto::MESHCORE, 0, 5, "someone", 0, nullptr, pk, 1000, true, 0);
        ck("nor is a null one", Msgs::count() == 0);
        ck("and nothing is counted as dropped", Msgs::dropped() == 0 && Msgs::total() == 0);
    }

    suite("Clearing forgets the counters too");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 0, "a", "one", -80, 1000);
        Msgs::clear();
        // "256 held, 40 dropped" after a clear would be a report about messages
        // nobody can read any more.
        ck("held, total and dropped all reset", Msgs::count() == 0 && Msgs::total() == 0 && Msgs::dropped() == 0);
    }

    suite("A relay's copy is the same message, not a new one");
    {
        Msgs::begin(mem, Msgs::bytesNeeded());
        memset(&pk, 0, sizeof pk);
        const uint32_t k = Msgs::meshtasticKey(0x5A5A1234u, 0xDEADBEEFu);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "YOU", 0, "hi all", pk, 1000, true, 0, k);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "!5a5a1234", 0x5A5A1234u, "hi all", pk, 3000, false, 1, k);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "!5a5a1234", 0x5A5A1234u, "hi all", pk, 4000, false, 2, k);
        ck("our send and two relays' echoes are one row", Msgs::count() == 1);
        Msgs::Msg m; Msgs::at(0, m);
        ck("...and it is the one we sent", strcmp(m.sender, "YOU") == 0);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "!0badf00d", 0x0BADF00Du, "hi all", pk, 5000, true, 0,
                   Msgs::meshtasticKey(0x0BADF00Du, 0xDEADBEEFu));
        ck("the same words from someone else are a new message", Msgs::count() == 2);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "YOU", 0, "hi all", pk, 6000, true, 0, Msgs::meshtasticKey(0x5A5A1234u, 1));
        ck("the same words sent again (a new id) are a new message", Msgs::count() == 3);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "x", 0, "no id", pk, 7000, true, 0, 0);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "x", 0, "no id", pk, 7001, true, 0, 0);
        ck("key 0 never merges", Msgs::count() == 5);
        Msgs::note(Proto::MESHTASTIC, 0, 1, "late", 0x5A5A1234u, "hi all", pk, 1000 + Msgs::SEEN_MS + 1, false, 3, k);
        ck("a copy after ten minutes counts again", Msgs::count() == 6);

        const uint32_t a = Msgs::meshCoreKey("Bigfoot", "anyone out?", 1790000000u);
        ck("MeshCore: same name, text and stamp, same key", a == Msgs::meshCoreKey("Bigfoot", "anyone out?", 1790000000u));
        ck("MeshCore: another second is another message", a != Msgs::meshCoreKey("Bigfoot", "anyone out?", 1790000001u));
        ck("MeshCore: the name and text do not run together",
           Msgs::meshCoreKey("ab", "c", 1) != Msgs::meshCoreKey("a", "bc", 1));
    }

    suite("A line break in a message stays on its own row");
    {
        Msgs::clear();
        say(Proto::MESHCORE, 0, "YETI", "first line\r\nsecond\tline", -80, 9000);
        Msgs::Msg m;
        ck("the break is a space, the CR is gone", Msgs::at(0, m) && strcmp(m.text, "first line second line") == 0);
        say(Proto::MESHCORE, 0, "BIG\nFOOT", "hi", -80, 9100);
        ck("a sender name cannot break a row either", Msgs::at(0, m) && strcmp(m.sender, "BIG FOOT") == 0);
    }

    suite("Saved and loaded: the chats survive a restart");
    {
        Msgs::clear();
        ck("a clear leaves nothing restored", Msgs::restored() == 0);
        const uint32_t r0 = Msgs::rev();
        say(Proto::MESHCORE, 2, "YETI", "oldest", -90, 1000);
        ck("a message moves the revision", Msgs::rev() != r0);
        say(Proto::MESHTASTIC, 0, "!0badf00d", "middle", -80, 2000);
        Msgs::noteDm(0x1234u, true, 77, 1 /* SENDING */, "YOU", "still going", pk, 3000, true, 0, 0);
        const uint32_t r1 = Msgs::rev();
        ck("a DM mark that stays put leaves the revision", Msgs::setDmState(77, 1) && Msgs::rev() == r1);
        ck("one that moves moves it", Msgs::setDmState(77, 4 /* WAIT_KEY */) && Msgs::rev() != r1);
        Msgs::noteDm(0x1234u, false, 0, 0, "BIGFOOT", "newest", pk, 4000, true, 0, 0);

        uint8_t* buf = (uint8_t*)malloc(Msgs::saveBytesMax());
        const size_t n = Msgs::save(buf, Msgs::saveBytesMax());
        ck("four messages save", n == 8 + 4 * sizeof(Msgs::Msg));
        ck("a short buffer saves nothing", Msgs::save(buf, n - 1) == 0);

        Msgs::clear();
        ck("a copy from a different build is refused", ([&] {
            uint8_t* bad = (uint8_t*)malloc(n);
            memcpy(bad, buf, n);
            bad[4] ^= 1;                                  // msgSize
            const bool ok = Msgs::load(bad, n);
            free(bad);
            return !ok;
        })());
        ck("a truncated copy is refused", !Msgs::load(buf, n - 1));
        ck("the real one loads", Msgs::load(buf, n));
        ck("four held, four restored", Msgs::count() == 4 && Msgs::restored() == 4);
        Msgs::Msg m;
        ck("newest first, still", Msgs::at(0, m) && strcmp(m.text, "newest") == 0 && m.peer == 0x1234u);
        ck("restored rows wait for the clock", m.saved == Msgs::SAVED_UNDATED && m.ms == 0);
        ck("oldest last", Msgs::at(3, m) && strcmp(m.text, "oldest") == 0 && m.chan == 2 && m.proto == Proto::MESHCORE);
        ck("a send still waiting is failed", Msgs::at(1, m) && m.mine && m.dmState == 3);
        ck("channel filters see them", Msgs::countFor(Proto::MESHTASTIC, 0) == 1);
        ck("the conversation is there", Msgs::countForPeer(0x1234u) == 2);

        // The clock arrives: 1,750,000,000 + 90 s, at millis 500,000.
        ck("all four dated", Msgs::dateRestored(1750000090u, 500000u) == 4);
        ck("dated rows are the right age", Msgs::at(0, m) && 500000u - m.ms == 90000u && m.saved == Msgs::SAVED_DATED);
        ck("dating twice changes nothing", Msgs::dateRestored(1750000090u, 600000u) == 0);

        say(Proto::MESHCORE, 0, "LATE", "after boot", -70, 700000);
        ck("a new arrival is not restored", Msgs::at(0, m) && m.saved == 0 && Msgs::restored() == 4);
        ck("the ring carries on after a load", Msgs::count() == 5);

        // A full ring round-trips and keeps going.
        Msgs::clear();
        for (int i = 0; i < Msgs::CAP + 10; i++) {
            char t[16]; snprintf(t, sizeof t, "m%d", i);
            say(Proto::MESHCORE, 0, "X", t, -80, 10000 + i);
        }
        const size_t full = Msgs::save(buf, Msgs::saveBytesMax());
        ck("a full ring fits saveBytesMax", full == Msgs::saveBytesMax());
        Msgs::clear();
        ck("and loads", Msgs::load(buf, full) && Msgs::count() == Msgs::CAP);
        ck("newest is the last said", Msgs::at(0, m) && strcmp(m.text, "m265") == 0);
        ck("oldest is the first kept", Msgs::at(Msgs::CAP - 1, m) && strcmp(m.text, "m10") == 0);
        say(Proto::MESHCORE, 0, "X", "one more", -80, 20000);
        ck("one more pushes the oldest out", Msgs::at(Msgs::CAP - 1, m) && strcmp(m.text, "m11") == 0 && Msgs::dropped() == 1);
        free(buf);
    }

    free(mem);
    return report();
}
