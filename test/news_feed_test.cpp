// NEWSROOM's headline file (news_feed.h). It arrives over plain HTTP from
// whatever network the board is on, so a hotel's sign-in page, a cut-off
// reply and a line the font cannot draw are the cases worth writing down.
#include "news_feed.h"
#include "test_util.h"
#include <cstring>

using namespace NewsFeed;

static bool parseStr(const char* s, uint32_t now = 0) { return parse(s, strlen(s), now); }

int main() {
    suite("A good file");
    const char* good =
        "SWN1 1797543201\n"
        "SEC|PATCH NOW: DRUPAL CORE|CISA\n"
        "PRIV|BRAZIL PASSES CRUCIAL LAW STEPPING UP DIGITAL COMPETITION|EFF\n"
        "TECH|GOOGLE SEARCH NOW FORCING LOGIN AFTER 30 RESULTS|HN\n"
        "TOOL|OWASP JUICE SHOP V20.5.0 IS OUT|OWASP\n";
    ck("reads", parseStr(good, 1797543300));
    ck("four headlines", count() == 4);
    ck("first is CISA's", at(0) && at(0)->kind == Kind::SEC && strcmp(at(0)->text, "PATCH NOW: DRUPAL CORE") == 0 && strcmp(at(0)->src, "CISA") == 0);
    ck("kinds", at(1)->kind == Kind::PRIV && at(2)->kind == Kind::TECH && at(3)->kind == Kind::TOOL);
    ck("the site's time kept", builtAt() == 1797543201u);
    ck("HN spelled out", strcmp(sourceLong(*at(2)), "HACKER NEWS") == 0);
    ck("past the end", at(4) == nullptr);
    setNow(0);   // the files below carry made-up times: no clock, so none is stale

    suite("Line endings and cut-offs");
    ck("CR LF", parseStr("SWN1 5\r\nSEC|A CRLF HEADLINE|CISA\r\n"));
    ck("one, CR gone", count() == 1 && strcmp(at(0)->src, "CISA") == 0);
    ck("no newline at the end", parseStr("SWN1 5\nTECH|LAST LINE UNENDED|HN") && count() == 1);

    suite("Refusals keep what was there");
    parseStr(good);
    ck("a sign-in page", !parseStr("<html><body>Please log in</body></html>"));
    ck("still four", count() == 4);
    ck("header only", !parseStr("SWN1 5\n"));
    ck("wrong format", !parseStr("SWN2 5\nSEC|PATCH NOW: X|CISA\n"));
    ck("still four after", count() == 4);

    suite("Bad lines are skipped, not the file");
    ck("mixed", parseStr("SWN1 5\nWAR|NOT A KIND|EFF\nSEC|TWO PIPES|ONE|CISA\nSEC|BAD \x01 CHAR|CISA\nSEC|lowercase src ok|cisa\nTECH|THIS ONE IS FINE|HN\n"));
    ck("one kept", count() == 1 && strcmp(at(0)->text, "THIS ONE IS FINE") == 0);

    suite("Long text is cut to fit");
    char longf[200]; char t[90]; memset(t, 'A', 80); t[80] = 0;
    snprintf(longf, sizeof longf, "SWN1 5\nTECH|%s|HN\n", t);
    ck("reads", parseStr(longf));
    ck("cut to TEXT_MAX", strlen(at(0)->text) == TEXT_MAX);

    suite("No more than MAX");
    char many[2048]; size_t o = snprintf(many, sizeof many, "SWN1 5\n");
    for (int i = 0; i < 20; i++) o += snprintf(many + o, sizeof many - o, "TECH|HEADLINE NUMBER %d|HN\n", i);
    ck("reads", parseStr(many));
    ck("twelve", count() == MAX);

    suite("Stale after a day and a half");
    parseStr(good, 1797543300);
    setNow(1797543201u + 35 * 3600);
    ck("35 h: shown", count() == 4);
    setNow(1797543201u + 37 * 3600);
    ck("37 h: gone", count() == 0 && at(0) == nullptr);
    setNow(0);
    ck("no clock: shown", count() == 4);
    clear();
    ck("cleared", count() == 0);

    return report();
}
