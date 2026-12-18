/*
 *  JC-1 Mini CRT: screensaver Lava Lamp
 *
 *  Wax blobs rise slowly in a glass lamp and sink again.
 *  The blobs are metaballs: every blob creates a field, where the sum is above
 *  a threshold there is wax. Computed on 2x2 pixel blocks.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <string.h>

/* Palette */
#define P_ROOM    0     // 0 to 15: room, brighter in the middle (glow of the lamp)
#define P_LIQUID  16    // 16 to 31: liquid dark at the top, bright at the bottom
#define P_WAX     32    // 32 to 63: wax, dark edge, bright inside
#define P_METAL   64    // 64 to 79: metal, shaded across
#define P_LIGHT   80    // light spot of the bulb
#define NUM_COLORS 81

#define CX      320
#define GLASS_T 60      // top edge of the glass
#define GLASS_B 370     // bottom edge of the glass
#define NUM_BLOBS 7

typedef struct { int baseX, r, phase, period, amp; } Blob;
static Blob blobs[NUM_BLOBS];


/* half width of the glass at height y: narrow at the top, wide at the bottom */
static int glassHalf(int y)
{
    return 46 + (y - GLASS_T) * 46 / (GLASS_B - GLASS_T);
}


static void start(void)
{
    for (int i=0; i < NUM_BLOBS; i++) {
        blobs[i].baseX = gfxRandRange(-30, 30);
        blobs[i].r = gfxRandRange(11, 20);
        blobs[i].phase = gfxRandRange(0, 1023);
        blobs[i].period = gfxRandRange(40, 90);     // seconds for up and down
        blobs[i].amp = gfxRandRange(14, 28);
    }
    blobs[0].r = 30;        // one big blob mostly stays at the bottom
    blobs[0].amp = 6;
}


static void stop(void)
{
}


static void setPalette(uint8_t pal[256][3], int night)
{
    static const uint8_t roomA[3] = { 10, 6, 18 }, roomB[3] = { 58, 26, 40 };
    static const uint8_t liqA[3] = { 70, 20, 80 }, liqB[3] = { 170, 60, 110 };
    static const uint8_t waxA[3] = { 150, 30, 20 }, waxB[3] = { 255, 120, 40 }, waxC[3] = { 255, 220, 120 };
    static const uint8_t metA[3] = { 40, 40, 48 }, metB[3] = { 200, 200, 210 };
    gfxGradient(pal, P_ROOM, P_ROOM + 15, roomA, roomB);
    gfxGradient(pal, P_LIQUID, P_LIQUID + 15, liqA, liqB);
    gfxGradient(pal, P_WAX, P_WAX + 19, waxA, waxB);
    gfxGradient(pal, P_WAX + 20, P_WAX + 31, waxB, waxC);
    gfxGradient(pal, P_METAL, P_METAL + 7, metA, metB);
    gfxGradient(pal, P_METAL + 8, P_METAL + 15, metB, metA);
    pal[P_LIGHT][0] = 255; pal[P_LIGHT][1] = 240; pal[P_LIGHT][2] = 200;
    if (night)
        for (int i=0; i < 16; i++)
            for (int c=0; c < 3; c++)
                pal[P_ROOM + i][c] = (uint8_t) (pal[P_ROOM + i][c] * 6 / 10);
}


/* Metal part (cap or base): trapezoid from y0 to y1, shaded across */
static void metal(int y0, int y1, int halfTop, int halfBottom)
{
    for (int y=y0; y < y1; y++) {
        int h = halfTop + (halfBottom - halfTop) * (y - y0) / (y1 - y0);
        for (int x=-h; x < h; x++)
            gfxFb[y * GFX_W + CX + x] = (uint8_t) (P_METAL + (x + h) * 16 / (2 * h));
    }
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    setPalette(pal, night);

    // Room with a glow around the lamp
    for (int y=0; y < GFX_H; y++) {
        uint8_t *row = gfxFb + y * GFX_W;
        int dy = y - 220;
        for (int x=0; x < GFX_W; x += 4) {
            int dx = x - CX;
            int d = (dx * dx + dy * dy * 2) / 2600;
            int c = 15 - (d > 15 ? 15 : d);
            memset(row + x, P_ROOM + c, 4);
        }
    }

    // Blobs: position in lamp coordinates (y down)
    int bx[NUM_BLOBS], by[NUM_BLOBS], br2[NUM_BLOBS];
    for (int i=0; i < NUM_BLOBS; i++) {
        Blob *b = &blobs[i];
        int a = (int) ((t / 10) * 1024 / (b->period * 100)) + b->phase;
        // up and down: stay long at the bottom, short at the top
        int s = gfxSin(a);
        int ypos = (GLASS_B - 40) - (((s + 4096) * (GLASS_B - GLASS_T - 80)) >> 13);
        if (i == 0)
            ypos = GLASS_B - 20 + (s * 6 >> 12);
        bx[i] = CX + b->baseX + (gfxSin(a * 2 + i * 100) * b->amp >> 12);
        by[i] = ypos;
        br2[i] = b->r * b->r;
    }

    // Glass with liquid and wax
    for (int y=GLASS_T; y < GLASS_B; y += 2) {
        int h = glassHalf(y);
        uint8_t liquid = (uint8_t) (P_LIQUID + (y - GLASS_T) * 16 / (GLASS_B - GLASS_T));
        for (int x=CX - h; x < CX + h; x += 2) {
            int f = 0;      // field times 256
            for (int i=0; i < NUM_BLOBS; i++) {
                int dx = x - bx[i], dy = y - by[i];
                int d2 = dx * dx + dy * dy + 1;
                f += br2[i] * 256 / d2;
            }
            uint8_t c;
            if (f >= 256) {
                int k = (f - 256) / 70;
                c = (uint8_t) (P_WAX + 6 + (k > 25 ? 25 : k));
            }
            else if (f > 220)
                c = P_WAX + 2;      // dark edge
            else
                c = liquid;
            // highlight on the left edge of the glass
            if (x - (CX - h) < 6 && c == liquid)
                c = (uint8_t) (liquid + 3 > P_LIQUID + 15 ? P_LIQUID + 15 : liquid + 3);
            uint8_t *p = gfxFb + y * GFX_W + x;
            p[0] = p[1] = p[GFX_W] = p[GFX_W + 1] = c;
        }
    }

    // Cap and base
    metal(GLASS_T - 36, GLASS_T, 28, glassHalf(GLASS_T) + 2);
    metal(GLASS_B, GLASS_B + 30, glassHalf(GLASS_B) + 4, 62);
    metal(GLASS_B + 30, GLASS_B + 92, 62, 104);
    gfxEllipse(CX, GLASS_B - 4, 18, 4, P_LIGHT);      // the bulb shines through

    return NUM_COLORS;
}


const Saver saverLava = { "lava", "Lava Lamp", start, stop, draw };
