// SquachWatch-CYD -- the alert cards' lettering, in panel pixels.
//
// The 5x7 font cut at a comma or between words when it will not fit, and the
// big Bangers face at any height. The alert card and the police card both
// letter with it.
#pragma once
#include <TFT_eSPI.h>

namespace CardText {
// The small font at size z. Returns where it ends.
int  small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW = 10000);
int  smallW(const char* s, int z);
// The big face: `cap` is how tall a capital comes out, less where the words
// would not fit `maxW`; the small font instead where it comes out too little to
// read. `at` 0 left, 1 centred, 2 right. Returns its height.
int  big(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at = 0, int outline = 0, uint16_t oc = 0);
int  bigW(const char* s, int cap, int maxW);
int  bigH(const char* s, int cap, int maxW);
}  // namespace CardText
