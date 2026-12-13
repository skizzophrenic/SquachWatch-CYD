#pragma once
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/round_layout.h"
#else
namespace RoundLayout {
constexpr int SIZE=466, HEADER=72, FOOTER=122;
inline int inset(int, int, int=SIZE, int=12) { return 0; }
template<class Key> inline void keys(Key*,int,int) {}
}
#endif
