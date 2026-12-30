#pragma once
// NEAR_FN: a small helper that hundreds of places in the drawing code call.
//
// A short call on the ESP32 is 3 bytes and reaches half a megabyte either way. Past that it is 6,
// and a word to hold the address. SquachWatch is a megabyte and a half of its own code, so a helper
// that lands at one end of it costs double from the other: 23,000 of its 51,000 calls did (measured
// 2026-12-30). lto_post.py puts these, and the C library's own busiest few, in the middle, where
// nearly everything reaches them. Where they are is all this changes. On a build it does not do
// that for, NEAR_FN says nothing.
#if defined(SQW_NEAR_TEXT)
#define NEAR_FN __attribute__((section(".near.text")))
#else
#define NEAR_FN
#endif
