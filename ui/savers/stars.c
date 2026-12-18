/*
 *  JC-1 Mini CRT: screensaver Starfield
 *
 *  Stars come from the depth towards the viewer, near stars are
 *  bigger, brighter and draw a short trail. The flight direction turns
 *  slowly.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#define NUM_STARS 420
#define DEPTH     4096
#define NUM_COLORS 17

typedef struct { int x, y, z, px, py, tint; } Star;
static Star stars[NUM_STARS];
static uint32_t lastT;


static void spawn(Star *s, int anywhere)
{
    s->x = gfxRandRange(-2000, 2000);
    s->y = gfxRandRange(-1500, 1500);
    s->z = anywhere ? gfxRandRange(64, DEPTH) : DEPTH;
    s->px = s->py = -1;
    s->tint = gfxRandRange(0, 3);
}


static void start(void)
{
    for (int i=0; i < NUM_STARS; i++)
        spawn(&stars[i], 1);
    lastT = 0;
}


static void stop(void)
{
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    uint32_t dt = t - lastT;
    if (dt > 200)
        dt = 200;
    lastT = t;

    // Palette: 0 space, 1 to 16 brightness (slightly bluish)
    pal[0][0] = 0; pal[0][1] = 0; pal[0][2] = 6;
    static const uint8_t dim[3] = { 20, 24, 50 }, bright[3] = { 240, 245, 255 };
    gfxGradient(pal, 1, 16, dim, bright);
    if (night)
        for (int i=1; i < 17; i++)
            for (int c=0; c < 3; c++)
                pal[i][c] = (uint8_t) (pal[i][c] * 7 / 10);

    gfxFill(0);

    int speed = 3 + (gfxSin((int) (t / 40)) + 4096) / 2048;      // 3 to 7
    int cx = 320 + (gfxSin((int) (t / 70)) * 60 >> 12);
    int cy = 240 + (gfxCos((int) (t / 90)) * 40 >> 12);

    for (int i=0; i < NUM_STARS; i++) {
        Star *s = &stars[i];
        s->z -= speed * (int) dt / 2;
        if (s->z < 32) {
            spawn(s, 0);
            continue;
        }
        int sx = cx + s->x * 256 / s->z;
        int sy = cy + s->y * 256 / s->z;
        if (sx < -20 || sx > 660 || sy < -20 || sy > 500) {
            spawn(s, 0);
            continue;
        }
        int b = 16 - s->z * 15 / DEPTH;         // 1 to 16
        if (b < 1) b = 1;
        int size = s->z < 600 ? 2 : s->z < 1500 ? 1 : 0;
        if (s->px >= 0 && s->z < 1800)
            gfxLine(s->px, s->py, sx, sy, (uint8_t) (b > 4 ? b - 4 : 1));
        if (size == 0)
            gfxPixel(sx, sy, (uint8_t) b);
        else
            gfxRect(sx - size / 2, sy - size / 2, size + 1, size + 1, (uint8_t) b);
        s->px = sx;
        s->py = sy;
    }
    return NUM_COLORS;
}


const Saver saverStars = { "stars", "Starfield", start, stop, draw };
