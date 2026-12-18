/*
 *  JC-1 Mini CRT: screensaver Rain on the window
 *
 *  View through a window onto a blurred city: soft houses
 *  in two rows with bright windows and street lamps.
 *  Drops sit on the glass, bigger ones run down, collect small ones
 *  and leave a trail. Grey and bright by day, dark with
 *  warm lights at night.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <stdlib.h>
#include <string.h>

/* Palette: background as a table haze (house to sky) times light */
#define HAZE      16    // levels from the near house to the sky
#define LIGHT     12    // levels from the background to full light
#define P_DROP    (HAZE * LIGHT)        // 4 colours: drops (edge, body, bright, highlight)
#define P_FRAME   (P_DROP + 4)          // 4 colours: window frame
#define NUM_COLORS (P_FRAME + 4)

/* City at half resolution, then blurred and enlarged */
#define SW (GFX_W / 2)
#define SH (GFX_H / 2)

#define NUM_STATIC  700
#define NUM_RUNNERS 14

typedef struct { int16_t x, y; uint8_t r, alive; } Drop;
typedef struct { float x, y, v; int r, alive; uint32_t pause; } Runner;

static uint8_t *bg = NULL;
static Drop drops[NUM_STATIC];
static Runner runners[NUM_RUNNERS];
static uint32_t lastT;


static void addStatic(int x, int y, int r)
{
    for (int tries=0; tries < 4; tries++) {
        Drop *d = &drops[gfxRandRange(0, NUM_STATIC - 1)];
        if (!d->alive || tries == 3) {
            *d = (Drop) { (int16_t) x, (int16_t) y, (uint8_t) r, 1 };
            return;
        }
    }
}


/* Box blur, horizontal and vertical (r points per side) */
static void blur(float *f, float *tmp, int r)
{
    for (int y=0; y < SH; y++) {
        float *row = f + y * SW, sum = 0;
        for (int x=-r; x <= r; x++)
            sum += row[x < 0 ? 0 : x];
        for (int x=0; x < SW; x++) {
            tmp[y * SW + x] = sum / (2 * r + 1);
            int a = x - r, b = x + r + 1;
            sum += row[b >= SW ? SW - 1 : b] - row[a < 0 ? 0 : a];
        }
    }
    for (int x=0; x < SW; x++) {
        float sum = 0;
        for (int y=-r; y <= r; y++)
            sum += tmp[(y < 0 ? 0 : y) * SW + x];
        for (int y=0; y < SH; y++) {
            f[y * SW + x] = sum / (2 * r + 1);
            int a = y - r, b = y + r + 1;
            sum += tmp[(b >= SH ? SH - 1 : b) * SW + x] - tmp[(a < 0 ? 0 : a) * SW + x];
        }
    }
}


/* Row of houses: haze value haze (0 = near and dark, 1 = sky), windows
 * with brightness glow and share lit (percent) */
static void houses(float *hz, float *li, float haze, int minH, int maxH, float glow, int lit)
{
    for (int x=gfxRandRange(-20, 0); x < SW; ) {
        int w = gfxRandRange(14, 38), h = gfxRandRange(minH, maxH);
        if (gfxRandRange(0, 5) == 0)
            h += gfxRandRange(20, 45);          // single tall buildings
        int top = SH - h;
        for (int y=top; y < SH; y++)
            for (int xx=x; xx < x + w; xx++)
                if (xx >= 0 && xx < SW)
                    hz[y * SW + xx] = haze;
        // window grid
        for (int y=top + 3; y < SH - 4; y += 5)
            for (int xx=x + 2; xx < x + w - 2; xx += 4)
                if (gfxRandRange(0, 99) < lit)
                    for (int dy=0; dy < 2; dy++)
                        for (int dx=0; dx < 2; dx++)
                            if (xx + dx >= 0 && xx + dx < SW)
                                li[(y + dy) * SW + xx + dx] = glow;
        x += w + gfxRandRange(0, 4);
    }
}


static void start(void)
{
    if (!bg)
        bg = malloc(GFX_W * GFX_H);
    if (!bg)
        return;

    // City: haze and light as areas, blurred
    float *hz = malloc(SW * SH * sizeof(float) * 3);
    if (!hz) {
        free(bg);
        bg = NULL;
        return;
    }
    float *li = hz + SW * SH, *tmp = li + SW * SH;
    for (int y=0; y < SH; y++)
        for (int x=0; x < SW; x++) {
            hz[y * SW + x] = 1.0f - 0.12f * y / SH;     // sky, a little darker at the bottom
            li[y * SW + x] = 0.0f;
        }
    houses(hz, li, 0.62f, 70, 120, 0.8f, 25);       // back row in the haze
    houses(hz, li, 0.08f, 30, 85, 1.4f, 30);        // front row
    // street lamps at the bottom
    for (int x=gfxRandRange(4, 20); x < SW; x += gfxRandRange(26, 44))
        for (int dy=-2; dy <= 1; dy++)
            for (int dx=-1; dx <= 1; dx++)
                if (x + dx < SW)
                    li[(SH - 18 + dy) * SW + x + dx] = 6.0f;
    blur(hz, tmp, 2);
    blur(hz, tmp, 2);
    blur(li, tmp, 1);
    blur(li, tmp, 1);

    // enlarge and map into the colour table, with a 2x2 pattern against banding
    static const float dith[4] = { 0.0f, 0.5f, 0.75f, 0.25f };
    for (int y=0; y < GFX_H; y++)
        for (int x=0; x < GFX_W; x++) {
            float fx = (x - 0.5f) / 2, fy = (y - 0.5f) / 2;
            int x0 = fx < 0 ? 0 : (int) fx, y0 = fy < 0 ? 0 : (int) fy;
            int x1 = x0 + 1 < SW ? x0 + 1 : x0, y1 = y0 + 1 < SH ? y0 + 1 : y0;
            float ax = fx - x0, ay = fy - y0;
            if (ax < 0) ax = 0;
            if (ay < 0) ay = 0;
            float d = dith[(x & 1) | (y & 1) << 1];
            float h = (hz[y0 * SW + x0] * (1 - ax) + hz[y0 * SW + x1] * ax) * (1 - ay)
                    + (hz[y1 * SW + x0] * (1 - ax) + hz[y1 * SW + x1] * ax) * ay;
            float l = (li[y0 * SW + x0] * (1 - ax) + li[y0 * SW + x1] * ax) * (1 - ay)
                    + (li[y1 * SW + x0] * (1 - ax) + li[y1 * SW + x1] * ax) * ay;
            int hi = (int) (h * (HAZE - 1) + d), lv = (int) (l * (LIGHT - 1) + d);
            hi = hi < 0 ? 0 : hi > HAZE - 1 ? HAZE - 1 : hi;
            lv = lv < 0 ? 0 : lv > LIGHT - 1 ? LIGHT - 1 : lv;
            bg[y * GFX_W + x] = (uint8_t) (hi * LIGHT + lv);
        }
    free(hz);

    memset(drops, 0, sizeof(drops));
    for (int i=0; i < NUM_STATIC * 2 / 3; i++)
        addStatic(gfxRandRange(0, 639), gfxRandRange(0, 479), gfxRandRange(1, 3));
    memset(runners, 0, sizeof(runners));
    lastT = 0;
}


static void stop(void)
{
    free(bg);
    bg = NULL;
}


static void setPalette(uint8_t pal[256][3], int night)
{
    // house (near) to sky, plus warm light of the windows and lamps
    static const uint8_t houseDay[3] = { 70, 76, 86 }, skyDay[3] = { 168, 176, 186 };
    static const uint8_t houseNight[3] = { 6, 8, 14 }, skyNight[3] = { 46, 52, 80 };
    static const uint8_t warm[3] = { 255, 196, 110 };
    const uint8_t *a = night ? houseNight : houseDay, *b = night ? skyNight : skyDay;
    float strength = night ? 1.0f : 0.35f;      // by day the lights are pale
    for (int h=0; h < HAZE; h++)
        for (int l=0; l < LIGHT; l++)
            for (int c=0; c < 3; c++) {
                float base = a[c] + (b[c] - a[c]) * (float) h / (HAZE - 1);
                float t = strength * l / (LIGHT - 1);
                pal[h * LIGHT + l][c] = (uint8_t) (base + (warm[c] - base) * t);
            }
    static const uint8_t dropNight[4][3] = { { 30, 36, 56 }, { 70, 80, 110 }, { 140, 150, 180 }, { 235, 240, 255 } };
    static const uint8_t dropDay[4][3] = { { 80, 88, 100 }, { 175, 185, 196 }, { 210, 218, 226 }, { 250, 252, 255 } };
    static const uint8_t frame[4][3] = { { 46, 40, 36 }, { 64, 56, 50 }, { 30, 26, 24 }, { 84, 74, 66 } };
    for (int i=0; i < 4; i++)
        for (int c=0; c < 3; c++) {
            pal[P_DROP + i][c] = night ? dropNight[i][c] : dropDay[i][c];
            pal[P_FRAME + i][c] = (uint8_t) (night ? frame[i][c] / 2 : frame[i][c]);
        }
}


static void drawDrop(int x, int y, int r)
{
    if (r <= 1) {
        gfxPixel(x, y, P_DROP + 2);
        return;
    }
    gfxEllipse(x, y + 1, r, r + 1, P_DROP);
    gfxEllipse(x, y, r - 1, r, P_DROP + 1);
    gfxPixel(x - r / 2, y - r / 2, P_DROP + 3);
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    if (!bg) {
        gfxFill(0);
        return 1;
    }
    uint32_t dt = t - lastT;
    if (dt > 200)
        dt = 200;
    lastT = t;

    setPalette(pal, night);
    memcpy(gfxFb, bg, GFX_W * GFX_H);

    // new small drops land
    for (int i=0; i < 3; i++)
        if (gfxRandRange(0, 3) == 0)
            addStatic(gfxRandRange(0, 639), gfxRandRange(0, 479), gfxRandRange(1, 3));

    // new runners
    if (gfxRandRange(0, 40) == 0)
        for (int i=0; i < NUM_RUNNERS; i++)
            if (!runners[i].alive) {
                runners[i] = (Runner) { (float) gfxRandRange(10, 630), (float) gfxRandRange(0, 200),
                                        0.0f, gfxRandRange(4, 6), 1, 0 };
                break;
            }

    // move runners: jerky, with short pauses, collecting drops
    for (int i=0; i < NUM_RUNNERS; i++) {
        Runner *r = &runners[i];
        if (!r->alive)
            continue;
        if (t < r->pause)
            r->v = 0.0f;
        else {
            if (r->v == 0.0f)
                r->v = (float) gfxRandRange(8, 22) / 100.0f;
            if (gfxRandRange(0, 120) == 0)
                r->pause = t + gfxRandRange(200, 1200);
        }
        float oldY = r->y;
        r->y += r->v * dt;
        r->x += (float) (gfxSin((int) r->y * 5 + i * 77) >> 10) * 0.02f;
        // trail
        if ((int) r->y / 9 != (int) oldY / 9 && gfxRandRange(0, 2) == 0)
            addStatic((int) r->x + gfxRandRange(-1, 1), (int) oldY, gfxRandRange(1, 2));
        // collect
        for (int k=0; k < NUM_STATIC; k++) {
            Drop *d = &drops[k];
            if (d->alive && abs(d->x - (int) r->x) <= r->r && d->y > oldY && d->y <= r->y + r->r) {
                d->alive = 0;
                if (r->r < 8 && gfxRandRange(0, 6) == 0)
                    r->r++;
            }
        }
        if (r->y > GFX_H + 10)
            r->alive = 0;
    }

    for (int i=0; i < NUM_STATIC; i++)
        if (drops[i].alive)
            drawDrop(drops[i].x, drops[i].y, drops[i].r);
    for (int i=0; i < NUM_RUNNERS; i++)
        if (runners[i].alive) {
            Runner *r = &runners[i];
            gfxEllipse((int) r->x, (int) r->y - r->r / 2, r->r - 2 > 1 ? r->r - 2 : 1, r->r, P_DROP + 1);
            drawDrop((int) r->x, (int) r->y, r->r);
        }

    // Window frame with cross
    gfxRect(0, 0, GFX_W, 14, P_FRAME);
    gfxRect(0, GFX_H - 18, GFX_W, 18, P_FRAME);
    gfxRect(0, 0, 14, GFX_H, P_FRAME);
    gfxRect(GFX_W - 14, 0, 14, GFX_H, P_FRAME);
    gfxRect(GFX_W / 2 - 8, 0, 16, GFX_H, P_FRAME + 1);
    gfxRect(GFX_W / 2 - 8, 0, 3, GFX_H, P_FRAME + 3);
    gfxRect(0, 180, GFX_W, 14, P_FRAME + 1);
    gfxRect(0, 180, GFX_W, 3, P_FRAME + 3);
    gfxRect(0, GFX_H - 18, GFX_W, 3, P_FRAME + 3);

    return NUM_COLORS;
}


const Saver saverRain = { "rain", "Rain", start, stop, draw };
