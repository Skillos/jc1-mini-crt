/*
 *  JC-1 Mini CRT: screensaver Game of Life
 *
 *  Conway's Game of Life on 128x96 cells in amber like on an
 *  old monitor. Dead cells glow for a moment. If the pattern becomes
 *  still or repeats, a new world starts.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <string.h>

#define CW 128
#define CH 96
#define CS 5
#define STEP_MS 110
#define NUM_COLORS 10       // 0 background, 1 to 8 afterglow, 9 alive

static uint8_t grid[CH][CW], next[CH][CW], glow[CH][CW];
static uint32_t lastStep, history[12];
static int gen, histPos, stale;


static void seed(void)
{
    for (int y=0; y < CH; y++)
        for (int x=0; x < CW; x++)
            grid[y][x] = gfxRandRange(0, 99) < 28;
    memset(history, 0, sizeof(history));
    gen = 0;
    stale = 0;
}


static void start(void)
{
    memset(glow, 0, sizeof(glow));
    seed();
    lastStep = 0;
}


static void stop(void)
{
}


static void glider(void)
{
    int x = gfxRandRange(2, CW - 5), y = gfxRandRange(2, CH - 5);
    static const uint8_t g[3][3] = { { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 1 } };
    for (int j=0; j < 3; j++)
        for (int i=0; i < 3; i++)
            grid[y + j][x + i] = g[j][i];
}


static void step(void)
{
    uint32_t hash = 2166136261u;
    int alive = 0;
    for (int y=0; y < CH; y++)
        for (int x=0; x < CW; x++) {
            int n = 0;
            for (int dy=-1; dy <= 1; dy++)
                for (int dx=-1; dx <= 1; dx++)
                    if (dx || dy)
                        n += grid[(y + dy + CH) % CH][(x + dx + CW) % CW];
            uint8_t v = (uint8_t) (n == 3 || (n == 2 && grid[y][x]));
            next[y][x] = v;
            if (v) {
                alive++;
                hash = (hash ^ (uint32_t) (y * CW + x)) * 16777619u;
            }
        }
    memcpy(grid, next, sizeof(grid));
    gen++;

    // detect repetition (periods up to 12)
    int seen = 0;
    for (int i=0; i < 12; i++)
        if (history[i] == hash)
            seen = 1;
    history[histPos] = hash;
    histPos = (histPos + 1) % 12;
    stale = seen ? stale + 1 : 0;

    if (stale > 40 || alive < 30 || gen > 2500)
        seed();
    else if (gfxRandRange(0, 60) == 0)
        glider();
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    while (t - lastStep >= STEP_MS) {
        lastStep += STEP_MS;
        if (t - lastStep > 1000)
            lastStep = t;
        step();
        for (int y=0; y < CH; y++)
            for (int x=0; x < CW; x++)
                glow[y][x] = grid[y][x] ? 9 : (glow[y][x] > 1 ? glow[y][x] - 1 : 0);
    }

    static const uint8_t bg[3] = { 12, 8, 2 }, dim[3] = { 40, 22, 4 }, amber[3] = { 255, 176, 40 };
    for (int c=0; c < 3; c++)
        pal[0][c] = bg[c];
    gfxGradient(pal, 1, 8, dim, amber);
    for (int c=0; c < 3; c++)
        pal[9][c] = (uint8_t) (amber[c] + (255 - amber[c]) / 3);
    if (night)
        for (int i=1; i < NUM_COLORS; i++)
            for (int c=0; c < 3; c++)
                pal[i][c] = (uint8_t) (pal[i][c] * 6 / 10);

    gfxFill(0);
    for (int y=0; y < CH; y++)
        for (int x=0; x < CW; x++)
            if (glow[y][x])
                gfxRect(x * CS, y * CS, CS - 1, CS - 1, glow[y][x]);
    return NUM_COLORS;
}


const Saver saverLife = { "life", "Game of Life", start, stop, draw };
