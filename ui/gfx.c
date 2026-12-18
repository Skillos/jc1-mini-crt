/*
 *  JC-1 Mini CRT: simple drawing functions
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "gfx.h"
#include "font8x8.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

uint8_t *gfxFb = NULL;


void gfxFill(uint8_t c)
{
    memset(gfxFb, c, GFX_W * GFX_H);
}


void gfxRect(int x, int y, int w, int h, uint8_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > GFX_W) w = GFX_W - x;
    if (y + h > GFX_H) h = GFX_H - y;
    if (w <= 0 || h <= 0)
        return;
    for (int j=0; j < h; j++)
        memset(gfxFb + (y + j) * GFX_W + x, c, w);
}


void gfxPixel(int x, int y, uint8_t c)
{
    if (x >= 0 && y >= 0 && x < GFX_W && y < GFX_H)
        gfxFb[y * GFX_W + x] = c;
}


void gfxLine(int x0, int y0, int x1, int y1, uint8_t c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (1) {
        gfxPixel(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}


void gfxEllipse(int cx, int cy, int rx, int ry, uint8_t c)
{
    if (rx <= 0 || ry <= 0) {
        if (rx >= 0 && ry >= 0)
            gfxPixel(cx, cy, c);
        return;
    }
    for (int dy=-ry; dy <= ry; dy++) {
        int w = (int) (rx * sqrtf(1.0f - (float) (dy * dy) / (float) (ry * ry)) + 0.5f);
        gfxRect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}


void gfxTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c)
{
    // sort by y
    if (y1 < y0) { int t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (y2 < y0) { int t = x0; x0 = x2; x2 = t; t = y0; y0 = y2; y2 = t; }
    if (y2 < y1) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y2 == y0)
        return;
    for (int y=y0; y <= y2; y++) {
        int xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
        int xb;
        if (y < y1)
            xb = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
        else if (y2 != y1)
            xb = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
        else
            xb = x1;
        if (xa > xb) { int t = xa; xa = xb; xb = t; }
        gfxRect(xa, y, xb - xa + 1, 1, c);
    }
}


void gfxThickLine(int x0, int y0, int x1, int y1, int r, uint8_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    int stride = r > 2 ? r / 2 : 1;
    for (int i=0; i <= steps; i += stride)
        gfxCircle(x0 + (steps ? dx * i / steps : 0), y0 + (steps ? dy * i / steps : 0), r, c);
    gfxCircle(x1, y1, r, c);
}


void gfxCircle(int cx, int cy, int r, uint8_t c)
{
    gfxEllipse(cx, cy, r, r, c);
}


static unsigned nextChar(const char **p)
{
    const unsigned char *s = (const unsigned char *) *p;
    if (s[0] >= 0xC2 && s[0] <= 0xC3 && (s[1] & 0xC0) == 0x80) {
        *p += 2;
        return ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
    }
    *p += 1;
    return s[0];
}


int gfxTextWidth(const char *text, int scale)
{
    int n = 0;
    while (*text) {
        nextChar(&text);
        n++;
    }
    return n * 8 * scale;
}


void gfxText(int x, int y, int scale, uint8_t c, const char *text)
{
    while (*text) {
        int idx = font8x8Index(nextChar(&text));
        if (idx >= 0)
            for (int row=0; row < 8; row++) {
                uint8_t bits = font8x8[idx][row];
                for (int col=0; col < 8; col++)
                    if (bits & (1 << col))
                        gfxRect(x + col * scale, y + row * scale, scale, scale, c);
            }
        x += 8 * scale;
    }
}


void gfxTextCentered(int cx, int y, int scale, uint8_t c, const char *text)
{
    gfxText(cx - gfxTextWidth(text, scale) / 2, y, scale, c, text);
}


void gfxUpscale2(const uint8_t *src)
{
    for (int y=0; y < GFX_H / 2; y++) {
        uint8_t *d = gfxFb + 2 * y * GFX_W;
        const uint8_t *s = src + y * (GFX_W / 2);
        for (int x=0; x < GFX_W / 2; x++) {
            d[2 * x] = d[2 * x + 1] = s[x];
        }
        memcpy(d + GFX_W, d, GFX_W);
    }
}


static uint32_t rngState = 0x12345678u;

void gfxSeed(uint32_t seed)
{
    rngState = seed ? seed : 0x12345678u;
}


uint32_t gfxRand(void)
{
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rngState = x;
}


int gfxRandRange(int lo, int hi)
{
    if (hi <= lo)
        return lo;
    return lo + (int) (gfxRand() % (uint32_t) (hi - lo + 1));
}


static int16_t sinTab[1024];
static int sinReady = 0;

int gfxSin(int a)
{
    if (!sinReady) {
        for (int i=0; i < 1024; i++)
            sinTab[i] = (int16_t) lroundf(4096.0f * sinf(i * 6.2831853f / 1024.0f));
        sinReady = 1;
    }
    return sinTab[a & 1023];
}


int gfxCos(int a)
{
    return gfxSin(a + 256);
}


void gfxGradient(uint8_t pal[][3], int from, int to, const uint8_t a[3], const uint8_t b[3])
{
    int n = to - from;
    for (int i=0; i <= n; i++)
        for (int c=0; c < 3; c++)
            pal[from + i][c] = (uint8_t) (a[c] + (n ? (b[c] - a[c]) * i / n : 0));
}
