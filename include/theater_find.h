// Where the movie pack is. It belongs in /theater at the top of the card, but
// Windows unzips it into a folder of its own, so it often lands one folder
// down (/squachwatch_theater_hd_pack/theater, /theater/theater) or under
// another name, and the board said there was no pack at all (issue #243).
#pragma once
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace TheaterFind {

inline bool isFilm(const char* n) {
    const size_t L = strlen(n);
    return L > 4 && n[0] != '.' && (!strcasecmp(n + L - 4, ".sqr") || !strcasecmp(n + L - 4, ".sqa"));
}
inline bool hasFilm(const char* dir) {
    DIR* d = opendir(dir);
    if (!d) return false;
    bool yes = false;
    for (struct dirent* e; !yes && (e = readdir(d)) != nullptr; ) yes = isFilm(e->d_name);
    closedir(d);
    return yes;
}

// The folder with the films in it: root/theater, or root/X/theater, or root/X.
// False when there is none, and `out` is root/theater all the same.
inline bool find(const char* root, char* out, size_t n) {
    snprintf(out, n, "%s/theater", root);
    if (hasFilm(out)) return true;
    DIR* d = opendir(root);
    if (!d) return false;
    bool yes = false;
    for (struct dirent* e; !yes && (e = readdir(d)) != nullptr; ) {
        if (e->d_name[0] == '.' || strchr(e->d_name, '.') || strlen(root) + strlen(e->d_name) + 10 > n) continue;   // a file, or too long to use
        snprintf(out, n, "%s/%s/theater", root, e->d_name);
        yes = hasFilm(out);
        if (yes) break;
        snprintf(out, n, "%s/%s", root, e->d_name);
        yes = hasFilm(out);
    }
    closedir(d);
    if (!yes) snprintf(out, n, "%s/theater", root);
    return yes;
}

}  // namespace TheaterFind
