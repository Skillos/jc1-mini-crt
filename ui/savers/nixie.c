/*
 *  JC-1 Mini CRT: screensaver Nixie Clock
 *
 *  Four nixie tubes show hours and minutes, two glow dots blink between
 *  them every second. In every tube you see the unlit digits as dark wires
 *  behind and the grid in front.
 *  The digits are described as polylines (grid 10 x 16).
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <stdio.h>

enum {
    P_BG = 0,               // 0 to 7 background
    P_GLASS = 8, P_GLASS_HI, P_MESH, P_GHOST,
    P_GLOW1, P_GLOW2, P_GLOW3, P_CORE,
    P_SOCKET, P_SOCKET_HI, P_PIN, P_TEXT,
    NUM_COLORS
};

#define TUBE_W 112
#define TUBE_H 236
#define TUBE_Y 70
#define SX 7                // grid -> pixels
#define SY 10

/* digits as polylines, end with -1. Ellipses (0 and 8) are computed. */
static const int8_t glyphs[10][28] = {
    { -1 },
    { 3, 2, 5, 0, 5, 16, -1 },
    { 1, 4, 2, 1, 5, 0, 8, 1, 9, 4, 8, 7, 1, 16, 9, 16, -1 },
    { 1, 1, 5, 0, 9, 2, 9, 5, 5, 8, 9, 10, 9, 14, 5, 16, 1, 15, -1 },
    { 7, 16, 7, 0, 1, 11, 10, 11, -1 },
    { 9, 0, 2, 0, 1, 7, 5, 6, 9, 8, 9, 13, 5, 16, 1, 14, -1 },
    { 8, 1, 5, 0, 2, 2, 1, 8, 1, 13, 4, 16, 7, 16, 9, 13, 9, 10, 6, 8, 3, 8, 1, 10, -1 },
    { 1, 0, 9, 0, 4, 16, -1 },
    { -1 },
    { 2, 15, 5, 16, 8, 14, 9, 8, 9, 3, 6, 0, 3, 0, 1, 3, 1, 6, 4, 8, 7, 8, 9, 6, -1 },
};


static void start(void) {}
static void stop(void) {}


static void ellipseGlyph(int ox, int oy, int cx10, int cy10, int rx10, int ry10, int r, uint8_t c)
{
    int px = 0, py = 0;
    for (int k=0; k <= 32; k++) {
        int a = k * 32;
        int x = ox + (cx10 * SX + (gfxCos(a) * rx10 * SX >> 12)) / 10;
        int y = oy + (cy10 * SY + (gfxSin(a) * ry10 * SY >> 12)) / 10;
        if (k)
            gfxThickLine(px, py, x, y, r, c);
        px = x;
        py = y;
    }
}


/* digit d with stroke radius r, origin ox/oy */
static void glyph(int d, int ox, int oy, int r, uint8_t c)
{
    if (d == 0) {
        ellipseGlyph(ox, oy, 50, 80, 45, 80, r, c);
        return;
    }
    if (d == 8) {
        ellipseGlyph(ox, oy, 50, 37, 34, 37, r, c);
        ellipseGlyph(ox, oy, 50, 119, 43, 41, r, c);
        return;
    }
    const int8_t *g = glyphs[d];
    for (int i=2; g[i] >= 0; i += 2)
        gfxThickLine(ox + g[i - 2] * SX, oy + g[i - 1] * SY, ox + g[i] * SX, oy + g[i + 1] * SY, r, c);
}


static void tube(int cx, int digit)
{
    int x0 = cx - TUBE_W / 2, y0 = TUBE_Y;
    // glass bulb with round dome
    gfxEllipse(cx, y0 + 40, TUBE_W / 2, 40, P_GLASS);
    gfxRect(x0, y0 + 40, TUBE_W, TUBE_H - 40, P_GLASS);
    gfxEllipse(cx, y0 + 42, TUBE_W / 2 - 4, 38, P_BG + 1);
    gfxRect(x0 + 4, y0 + 42, TUBE_W - 8, TUBE_H - 46, P_BG + 1);
    gfxRect(x0 + 10, y0 + 30, 4, TUBE_H - 60, P_GLASS_HI);     // highlight

    int ox = cx - 5 * SX, oy = y0 + 40;
    // dark digits behind
    for (int d=0; d < 10; d++)
        if (d != digit)
            glyph(d, ox, oy, 1, P_GHOST);
    // lit digit with glow
    glyph(digit, ox, oy, 8, P_GLOW1);
    glyph(digit, ox, oy, 5, P_GLOW2);
    glyph(digit, ox, oy, 3, P_GLOW3);
    glyph(digit, ox, oy, 1, P_CORE);
    // grid in front, only over dark areas
    for (int y=y0 + 34; y < y0 + TUBE_H - 8; y++)
        for (int x=x0 + 8; x < x0 + TUBE_W - 8; x++)
            if ((x % 9 == 0 && y % 3 == 0) || (y % 12 == 0 && x % 3 == 0)) {
                uint8_t *p = gfxFb + y * GFX_W + x;
                if (*p == P_BG + 1)
                    *p = P_MESH;
            }

    // base with pins
    gfxRect(x0 - 6, y0 + TUBE_H, TUBE_W + 12, 30, P_SOCKET);
    gfxRect(x0 - 6, y0 + TUBE_H, TUBE_W + 12, 4, P_SOCKET_HI);
    for (int i=0; i < 6; i++)
        gfxRect(x0 + 10 + i * 18, y0 + TUBE_H + 30, 4, 14, P_PIN);
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) t;
    static const uint8_t bgA[3] = { 4, 3, 3 }, bgB[3] = { 34, 24, 18 };
    gfxGradient(pal, P_BG, P_BG + 7, bgA, bgB);
    static const uint8_t fixed[][3] = {
        { 70, 64, 60 }, { 120, 112, 104 }, { 44, 38, 34 }, { 46, 32, 24 },
        { 110, 30, 0 }, { 210, 80, 10 }, { 255, 150, 50 }, { 255, 230, 180 },
        { 24, 20, 18 }, { 54, 46, 40 }, { 150, 140, 120 }, { 200, 120, 50 },
    };
    for (int i=0; i < NUM_COLORS - P_GLASS; i++)
        for (int c=0; c < 3; c++)
            pal[P_GLASS + i][c] = fixed[i][c];
    if (night)
        for (int i=0; i < NUM_COLORS; i++)
            for (int c=0; c < 3; c++)
                pal[i][c] = (uint8_t) (pal[i][c] * 6 / 10);

    // Background: dark, a little brighter at the bottom (table)
    for (int y=0; y < GFX_H; y++)
        gfxRect(0, y, GFX_W, 1, P_BG + (y < 330 ? y / 110 : 4 + (y - 330) / 50));

    int h = lt->tm_hour, m = lt->tm_min;
    static const int centers[4] = { 92, 212, 428, 548 };
    tube(centers[0], h / 10);
    tube(centers[1], h % 10);
    tube(centers[2], m / 10);
    tube(centers[3], m % 10);

    // glow dots every second
    uint8_t dot = (lt->tm_sec & 1) ? P_GLOW1 : P_GLOW3;
    for (int k=0; k < 2; k++) {
        int y = TUBE_Y + 90 + k * 70;
        gfxCircle(320, y, 9, P_GLOW1);
        gfxCircle(320, y, 6, dot);
        if (!(lt->tm_sec & 1))
            gfxCircle(320, y, 3, P_CORE);
    }

    static const char *days[] = { "Sunday", "Monday", "Tuesday", "Wednesday",
                                  "Thursday", "Friday", "Saturday" };
    static const char *months[] = { "January", "February", "March", "April", "May", "June",
                                    "July", "August", "September", "October", "November",
                                    "December" };
    char buf[40];
    snprintf(buf, sizeof(buf), "%s, %d %s %d", days[lt->tm_wday % 7], lt->tm_mday,
             months[lt->tm_mon % 12], lt->tm_year + 1900);
    gfxTextCentered(320, 440, 2, P_TEXT, buf);
    return NUM_COLORS;
}


const Saver saverNixie = { "nixie", "Nixie Clock", start, stop, draw };
