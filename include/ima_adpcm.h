// IMA ADPCM, as a WAV file keeps it (format 0x11), one channel: each block is
// its first sample, a step index, then a nibble a sample, low half first.
#pragma once
#include <stdint.h>

namespace ImaAdpcm {
inline int samplesPerBlock(int blockBytes) { return 1 + (blockBytes - 4) * 2; }
// One block into out (samplesPerBlock of them). Returns how many.
inline int decode(const uint8_t* b, int blockBytes, int16_t* out) {
    static const int16_t STEP[89] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
        4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
        22385, 24623, 27086, 29794, 32767 };
    static const int8_t TURN[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    if (blockBytes < 5) return 0;
    int v = (int16_t)(b[0] | (b[1] << 8)), i = b[2] > 88 ? 88 : b[2], n = 0;
    out[n++] = (int16_t)v;
    for (int k = 4; k < blockBytes; k++) for (int h = 0; h < 2; h++) {
        const int c = h ? b[k] >> 4 : b[k] & 15;
        const int d = ((2 * (c & 7) + 1) * STEP[i]) >> 3;      // rounded as ffmpeg does, which made the file
        v += c & 8 ? -d : d;
        if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
        i += TURN[c & 7];
        if (i < 0) i = 0; else if (i > 88) i = 88;
        out[n++] = (int16_t)v;
    }
    return n;
}
}  // namespace ImaAdpcm
