/*
 *  JC-1 Mini CRT: screensaver Plasma
 *
 *  Classic demoscene effect: the sum of several sine waves gives one
 *  value per pixel, the palette cycles slowly. Computed at 320x240
 *  and doubled.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <math.h>
#include <stdlib.h>

#define HW (GFX_W / 2)
#define HH (GFX_H / 2)

static uint8_t *radial = NULL;      // distance to the centre, for ring waves


static void start(void)
{
    if (!radial)
        radial = malloc(HW * HH);
    if (!radial)
        return;
    for (int y=0; y < HH; y++)
        for (int x=0; x < HW; x++) {
            float dx = x - HW * 0.6f, dy = y - HH * 0.4f;
            radial[y * HW + x] = (uint8_t) ((int) (sqrtf(dx * dx + dy * dy) * 3.0f) & 255);
        }
}


static void stop(void)
{
    free(radial);
    radial = NULL;
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    if (!radial) {
        gfxFill(0);
        return 1;
    }

    // Palette: three shifted sine waves, cycles with time
    int shift = (int) (t / 40);
    int scale = night ? 55 : 100;
    for (int i=0; i < 256; i++) {
        int a = i * 4 + shift;
        int r = 120 + (gfxSin(a) * 90 >> 12);
        int g = 100 + (gfxSin(a + 341 + shift / 3) * 80 >> 12);
        int b = 140 + (gfxSin(a + 682) * 100 >> 12);
        pal[i][0] = (uint8_t) ((r > 255 ? 255 : r) * scale / 100);
        pal[i][1] = (uint8_t) ((g > 255 ? 255 : g) * scale / 100 * 8 / 10);
        pal[i][2] = (uint8_t) ((b > 255 ? 255 : b) * scale / 100);
    }

    uint8_t *half = screensHalf();
    int t1 = (int) (t / 12), t2 = (int) (t / 17), t3 = (int) (t / 9);
    int colTab[HW];
    for (int x=0; x < HW; x++)
        colTab[x] = gfxSin(x * 5 + t1) + gfxSin(x * 3 - t3);
    for (int y=0; y < HH; y++) {
        int rowv = gfxSin(y * 6 + t2) + gfxSin(y * 2 + t1 / 2);
        uint8_t *dst = half + y * HW;
        const uint8_t *rad = radial + y * HW;
        for (int x=0; x < HW; x++) {
            int v = colTab[x] + rowv + gfxSin(rad[x] * 4 - t3 * 2) + gfxSin((x + y) * 3 + t2);
            dst[x] = (uint8_t) ((v >> 7) & 255);
        }
    }
    gfxUpscale2(half);
    return 256;
}


const Saver saverPlasma = { "plasma", "Plasma", start, stop, draw };
