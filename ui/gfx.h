/*
 *  JC-1 Mini CRT: simple drawing functions for the settings page and
 *  screensavers (640x480, 8-bit colour indices)
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef UI_GFX_H
#define UI_GFX_H

#include <stdint.h>

#define GFX_W 640
#define GFX_H 480

extern uint8_t *gfxFb;         // target of all drawing functions

void gfxFill(uint8_t c);
void gfxRect(int x, int y, int w, int h, uint8_t c);
void gfxPixel(int x, int y, uint8_t c);
void gfxLine(int x0, int y0, int x1, int y1, uint8_t c);
void gfxCircle(int cx, int cy, int r, uint8_t c);              // filled
void gfxEllipse(int cx, int cy, int rx, int ry, uint8_t c);    // filled
void gfxTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c);
void gfxThickLine(int x0, int y0, int x1, int y1, int r, uint8_t c);  // round ends

/* text with the 8x8 font, UTF-8 up to U+00FF */
int  gfxTextWidth(const char *text, int scale);
void gfxText(int x, int y, int scale, uint8_t c, const char *text);
void gfxTextCentered(int cx, int y, int scale, uint8_t c, const char *text);

/* double a 320x240 image to 640x480 */
void gfxUpscale2(const uint8_t *src);

/* random numbers (xorshift), independent of the engine's rand() */
uint32_t gfxRand(void);
int      gfxRandRange(int lo, int hi);      // lo to hi inclusive
void     gfxSeed(uint32_t seed);

/* sine as an integer: angle 0 to 1023 = 0 to 360 degrees, result -4096 to 4096 */
int gfxSin(int a);
int gfxCos(int a);

/* colour gradient in the palette: entries from to to, from colour a to colour b */
void gfxGradient(uint8_t pal[][3], int from, int to, const uint8_t a[3], const uint8_t b[3]);

#endif
