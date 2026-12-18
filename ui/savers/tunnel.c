/*
 *  JC-1 Mini CRT: screensaver Tunnel
 *
 *  Flight through a patterned tunnel. Angle and depth are precomputed
 *  once for every pixel (on a double area so the view can
 *  wander). Per frame only the shifted texture is looked up.
 *  Computed at 320x240 and doubled.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <math.h>
#include <stdlib.h>

#define HW (GFX_W / 2)
#define HH (GFX_H / 2)
#define TW (HW * 2)         // tables twice as large as the visible part
#define TH (HH * 2)

static uint8_t *angle = NULL, *depth = NULL, *shadeTab = NULL, *texture = NULL;


static void stop(void)
{
    free(angle);
    free(depth);
    free(shadeTab);
    free(texture);
    angle = depth = shadeTab = texture = NULL;
}


static void start(void)
{
    angle = malloc(TW * TH);
    depth = malloc(TW * TH);
    shadeTab = malloc(TW * TH);
    texture = malloc(256 * 256);
    if (!angle || !depth || !shadeTab || !texture) {
        stop();
        return;
    }
    for (int y=0; y < TH; y++)
        for (int x=0; x < TW; x++) {
            float dx = x - TW / 2.0f, dy = y - TH / 2.0f;
            float d = sqrtf(dx * dx + dy * dy) + 0.5f;
            int i = y * TW + x;
            angle[i] = (uint8_t) ((int) (atan2f(dy, dx) * 128.0f / 3.14159265f) & 255);
            depth[i] = (uint8_t) ((int) (32.0f * 160.0f / d) & 255);
            int s = (int) (d / 14.0f);
            shadeTab[i] = (uint8_t) (s > 7 ? 7 : s);
        }
    // Texture: tiles with joints, slightly noisy, values 0 to 31
    for (int v=0; v < 256; v++)
        for (int u=0; u < 256; u++) {
            int fuge = (v % 32 < 2) || ((u + ((v / 32) & 1) * 16) % 32 < 2);
            int val = fuge ? 2 : 14 + ((u * 7 + v * 13) % 9) + ((u / 32 + v / 32) & 1) * 8;
            texture[v * 256 + u] = (uint8_t) (val > 31 ? 31 : val);
        }
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    if (!angle) {
        gfxFill(0);
        return 1;
    }

    // Palette: texture value (32) times brightness (8). The hue drifts slowly.
    int hue = (int) (t / 60);
    for (int tv=0; tv < 32; tv++) {
        int r = 90 + (gfxSin(hue + tv * 6) >> 6);
        int g = 70 + (gfxSin(hue + 341) >> 7) + tv * 2;
        int b = 120 + (gfxSin(hue + 682 + tv * 4) >> 6);
        for (int s=0; s < 8; s++) {
            int f = (s + 1) * (night ? 55 : 100) / 8;
            int k = tv * 8 + s;
            int rr = r * tv / 31 * f / 100 * 2, gg = g * tv / 31 * f / 100 * 2, bb = b * tv / 31 * f / 100 * 2;
            pal[k][0] = (uint8_t) (rr > 255 ? 255 : rr);
            pal[k][1] = (uint8_t) (gg > 255 ? 255 : gg);
            pal[k][2] = (uint8_t) (bb > 255 ? 255 : bb);
        }
    }

    int du = (int) (t / 40);            // rotation
    int dv = (int) (t / 6);             // forward flight
    int ox = HW / 2 + (gfxSin((int) (t / 30)) * (HW / 5) >> 12);
    int oy = HH / 2 + (gfxSin((int) (t / 47)) * (HH / 5) >> 12);

    uint8_t *half = screensHalf();
    for (int y=0; y < HH; y++) {
        int i = (y + oy) * TW + ox;
        uint8_t *dst = half + y * HW;
        for (int x=0; x < HW; x++, i++) {
            int u = (angle[i] + du) & 255;
            int v = (depth[i] + dv) & 255;
            dst[x] = (uint8_t) (texture[v * 256 + u] * 8 + shadeTab[i]);
        }
    }
    gfxUpscale2(half);
    return 256;
}


const Saver saverTunnel = { "tunnel", "Tunnel", start, stop, draw };
