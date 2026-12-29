// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// NVS iteration, either side of the IDF 4 -> IDF 5 signature change.
//
// IDF 5 turned both calls inside out: nvs_entry_find now returns esp_err_t and
// hands the iterator back through an out-parameter, and nvs_entry_next takes
// the iterator BY POINTER, advances it in place, and -- this is the part worth
// knowing -- releases it and sets it to NULL itself once the walk is done.
// These two put the IDF 4 shape back, so the SD card save's walk
// (sd_save.cpp) reads the same on every board.
#pragma once
#include <esp_idf_version.h>
#include <nvs.h>
#include <nvs_flash.h>

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
static inline nvs_iterator_t sqwNvsEntryFind(const char* part, const char* ns, nvs_type_t type) {
    nvs_iterator_t it = nullptr;
    // Anything other than ESP_OK (including ESP_ERR_NVS_NOT_FOUND for an empty
    // store) leaves no iterator to release.
    if (nvs_entry_find(part, ns, type, &it) != ESP_OK) return nullptr;
    return it;
}
static inline nvs_iterator_t sqwNvsEntryNext(nvs_iterator_t it) {
    if (!it) return nullptr;
    esp_err_t e = nvs_entry_next(&it);
    if (e == ESP_OK) return it;
    // On ESP_ERR_NVS_NOT_FOUND the iterator is already freed and NULLed. On any
    // other error that is not promised, so release whatever is still held
    // rather than leak it -- this runs on the wipe path, which must not be the
    // thing that exhausts the heap.
    if (it) nvs_release_iterator(it);
    return nullptr;
}
#else
// Macros, not inline functions, deliberately. An inline wrapper is free in
// principle and was not quite free in practice: it moved [env:cyd]'s
// .flash.text by a few bytes, and a board port has no business changing the
// code generated for boards it cannot test. These expand to the original call
// exactly, so the IDF 4 builds compile the same instructions they always did.
#define sqwNvsEntryFind(part, ns, type) nvs_entry_find((part), (ns), (type))
#define sqwNvsEntryNext(it)             nvs_entry_next((it))
#endif
