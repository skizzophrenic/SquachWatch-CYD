// DSQWatch emulator -- the Adafruit GFX font structs, from TFT_eSPI.
//
// Taken from SquachWatch-CYD by TalkingSasquach and contributors:
// https://github.com/skizzophrenic/SquachWatch-CYD
// Header modified for DSQWatch, December 2026. The third-party material below
// keeps its own licence.
#pragma once
#include <stdint.h>
typedef struct { // Data stored PER GLYPH
	uint32_t bitmapOffset;     // Pointer into GFXfont->bitmap
	uint8_t  width, height;    // Bitmap dimensions in pixels
	uint8_t  xAdvance;         // Distance to advance cursor (x axis)
	int8_t   xOffset, yOffset; // Dist from cursor pos to UL corner
} GFXglyph;

typedef struct { // Data stored for FONT AS A WHOLE:
	uint8_t  *bitmap;      // Glyph bitmaps, concatenated
	GFXglyph *glyph;       // Glyph array
	uint16_t  first, last; // ASCII extents
	uint8_t   yAdvance;    // Newline distance (y axis)
} GFXfont;
