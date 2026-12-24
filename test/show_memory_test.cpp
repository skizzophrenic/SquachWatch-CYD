// SquachWatch-CYD -- what SIGNAL MODE remembers between episodes.
//
// What this guards: episodes count up and remember the last one; the week's
// tally rolls over on Monday; the top five stay sorted and hold each device
// once; a commercial counts once, and all of them unlock the secret one; the
// remote's choices survive a restart.
#include "test_util.h"
#include "show_memory.h"
#include <cstring>

int main() {
    ShowMem::begin();
    const uint32_t MON = 20000 - ((20000 + 3) % 7);   // a Monday

    suite("Episodes");
    ck("the first episode is 1", ShowMem::episode() == 1 && !ShowMem::hasPrevious());
    const uint8_t c[3] = { 1, 2, 3 }, nw[3] = { 1, 1, 1 };
    ShowMem::endEpisode(c, 4, "TILE", nw, MON);
    uint8_t pc[3]; uint8_t pt; const char* ptl; ShowMem::previous(pc, pt, ptl);
    ck("then 2, and it remembers the last one", ShowMem::episode() == 2 && ShowMem::hasPrevious() && pc[2] == 3 && pt == 4 && !strcmp(ptl, "TILE"));

    suite("The week");
    ShowMem::endEpisode(c, 4, "TILE", nw, MON + 6);     // Sunday, same week
    uint16_t a[3], b[3]; ShowMem::weekCounts(a, b);
    ck("two episodes' new devices add up", a[0] == 2 && b[0] == 0);
    ShowMem::endEpisode(c, 4, "TILE", nw, MON + 7);     // the next Monday
    ShowMem::weekCounts(a, b);
    ck("Monday: last week keeps the tally, this week starts over", b[0] == 2 && a[0] == 1);

    suite("The top five");
    ShowMem::offerTop(1, "GERALD", 50); ShowMem::offerTop(2, "LOBBY CAM", 80); ShowMem::offerTop(1, "GERALD", 90);
    ck("sorted, and one device once", ShowMem::topCount() == 2 && !strcmp(ShowMem::topAt(0).title, "GERALD") && ShowMem::topAt(0).score == 90);
    for (int i = 0; i < 6; i++) { char t[8]; snprintf(t, sizeof t, "D%d", i); ShowMem::offerTop(3, t, (uint16_t)(10 + i)); }
    ck("never more than five, the smallest drop out", ShowMem::topCount() == 5 && ShowMem::topAt(4).score >= 13);

    suite("Commercials");
    ck("the first airing is new, the second is not", ShowMem::markAd(3) && !ShowMem::markAd(3) && ShowMem::adsSeen() == 1);
    for (uint8_t i = 0; i < ShowMem::ADS_N; i++) ShowMem::markAd(i);
    ck("all of them unlock the secret one", ShowMem::adsSeen() == ShowMem::ADS_N && ShowMem::secretUnlocked());

    suite("The remote survives a restart");
    ShowMem::setPick(ShowMem::S_ADS, ShowMem::P_FAV); ShowMem::setSound(false);
    ShowMem::endEpisode(c, 4, "TILE", nw, MON + 8);       // saves the ads too
    ck("kept", ShowMem::pick(ShowMem::S_ADS) == ShowMem::P_FAV && !ShowMem::sound());
    ShowMem::reset();
    ck("reset starts over", ShowMem::episode() == 1 && ShowMem::adsSeen() == 0 && ShowMem::sound());

    suite("The remote lesson stops after five");
    for (int i = 0; i < 7; i++) ShowMem::markRemoteLesson();
    ck("counted", ShowMem::remoteLessons() == 7 && ShowMem::remoteLessons() >= ShowMem::REMOTE_LESSONS);
    ShowMem::reset();
    ck("reset shows it again", ShowMem::remoteLessons() == 0);
    return report();
}
