// SquachWatch-CYD — finding the movie pack on a card (theater_find.h).
#include "test_util.h"
#include "theater_find.h"
#include <cstdlib>
#include <string>
#include <sys/stat.h>

static std::string g_root;
static void dir(const char* p)  { mkdir((g_root + "/" + p).c_str(), 0777); }
static void file(const char* p) { if (FILE* f = fopen((g_root + "/" + p).c_str(), "w")) { fputs("x", f); fclose(f); } }
static void fresh() {
    char t[] = "/tmp/sqwfindXXXXXX";
    g_root = mkdtemp(t);
}
static std::string at() {
    char b[96];
    const bool ok = TheaterFind::find(g_root.c_str(), b, sizeof b);
    std::string s = std::string(b).substr(g_root.size());
    return ok ? s : "none:" + s;
}

int main() {
    suite("Where it belongs");
    fresh(); dir("theater"); file("theater/pines.sqr"); dir("a"); file("a/x.sqr");
    ck("/theater wins", at() == "/theater");
    suite("One folder down");
    fresh(); dir("squachwatch_theater_hd_pack"); dir("squachwatch_theater_hd_pack/theater"); file("squachwatch_theater_hd_pack/theater/pines.sqr");
    ck("in the zip's own folder", at() == "/squachwatch_theater_hd_pack/theater");
    fresh(); dir("theater"); dir("theater/theater"); file("theater/theater/hotel.sqa");
    ck("theater in theater, a game only", at() == "/theater/theater");
    fresh(); dir("theater"); dir("movies"); file("movies/a.SQR");
    ck("another name, capitals", at() == "/movies");
    suite("Nothing there");
    fresh();
    ck("an empty card", at() == "none:/theater");
    fresh(); dir("theater"); file("theater/readme.txt"); file("log.csv"); dir("packs"); file("packs/ALLEYCAT.PAK"); file("theater/._pines.sqr");
    ck("other things, and a Mac's shadow file", at() == "none:/theater");
    fresh(); dir(std::string(90, 'a').c_str()); file((std::string(90, 'a') + "/x.sqr").c_str());
    ck("a name too long to use is passed over", at() == "none:/theater");
    char b[96];
    ck("no card", !TheaterFind::find("/nowhere/at/all", b, sizeof b) && !strcmp(b, "/nowhere/at/all/theater"));
    return report();
}
