/*
 *  JC-1 Mini CRT: screensaver Pipes
 *
 *  Pipes grow on a grid, turn at random and get a ball joint at every
 *  bend. Two layers: first thin, dark pipes further back, then thick,
 *  bright ones in front. When enough has grown, the image fades out and
 *  starts again.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <stdlib.h>
#include <string.h>

/* Palette: 8 pipe colours with 16 brightness levels each from 16, 0 is background */
#define P_BG      0
#define P_PIPE    16
#define NUM_COLORS (16 + 8 * 16)

#define CELL   24
#define GW     26
#define GH     20
#define OFF_X  8
#define NUM_PIPES 3
#define STEP_MS   200

typedef struct { int x, y, dir, color, steps, alive; } Pipe;

static uint8_t *canvas = NULL;
static uint8_t used[2][GW * GH];
static Pipe pipes[NUM_PIPES];
static int layer;           // 0 back, 1 front
static int grown;
static uint32_t lastStep, fadeStart;

static const uint8_t pipeColors[8][3] = {
    { 220, 60, 50 }, { 60, 160, 230 }, { 240, 190, 40 }, { 80, 200, 110 },
    { 220, 120, 220 }, { 240, 140, 60 }, { 200, 210, 220 }, { 70, 210, 200 },
};

static const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };


static int cx(int gx) { return OFF_X + gx * CELL + CELL / 2; }
static int cy(int gy) { return gy * CELL + CELL / 2; }


static void clearCanvas(void)
{
    memset(canvas, P_BG, GFX_W * GFX_H);
    memset(used, 0, sizeof(used));
    layer = 0;
    grown = 0;
    for (int i=0; i < NUM_PIPES; i++)
        pipes[i].alive = 0;
}


static void start(void)
{
    if (!canvas)
        canvas = malloc(GFX_W * GFX_H);
    if (canvas)
        clearCanvas();
    lastStep = 0;
    fadeStart = 0;
}


static void stop(void)
{
    free(canvas);
    canvas = NULL;
}


static int radius(void)
{
    return layer ? 8 : 5;
}


/* brightness level 0..15 by distance from the pipe centre (highlight top left) */
static int shade(int d, int r)
{
    int v = 15 - (abs(d + r / 3) * 15) / (r + 1);
    if (layer == 0)
        v = v * 6 / 10;
    return v < 0 ? 0 : v;
}


static void segment(int gx0, int gy0, int gx1, int gy1, int color)
{
    gfxFb = canvas;
    int r = radius();
    uint8_t base = (uint8_t) (P_PIPE + color * 16);
    if (gy0 == gy1) {
        int x0 = cx(gx0 < gx1 ? gx0 : gx1), x1 = cx(gx0 < gx1 ? gx1 : gx0);
        for (int d=-r; d <= r; d++)
            gfxRect(x0, cy(gy0) + d, x1 - x0 + 1, 1, (uint8_t) (base + shade(d, r)));
    }
    else {
        int y0 = cy(gy0 < gy1 ? gy0 : gy1), y1 = cy(gy0 < gy1 ? gy1 : gy0);
        for (int d=-r; d <= r; d++)
            gfxRect(cx(gx0) + d, y0, 1, y1 - y0 + 1, (uint8_t) (base + shade(d, r)));
    }
}


static void joint(int gx, int gy, int color)
{
    gfxFb = canvas;
    int r = radius() + 3;
    uint8_t base = (uint8_t) (P_PIPE + color * 16);
    for (int k=r; k > 0; k--) {
        int v = 15 - k * 15 / (r + 1);
        if (layer == 0)
            v = v * 6 / 10;
        gfxCircle(cx(gx) - (r - k) / 3, cy(gy) - (r - k) / 3, k, (uint8_t) (base + v));
    }
}


static int freeCell(int x, int y)
{
    return x >= 0 && y >= 0 && x < GW && y < GH && !used[layer][y * GW + x];
}


static void newPipe(Pipe *p)
{
    for (int tries=0; tries < 50; tries++) {
        int x = gfxRandRange(0, GW - 1), y = gfxRandRange(0, GH - 1);
        if (freeCell(x, y)) {
            *p = (Pipe) { x, y, gfxRandRange(0, 3), gfxRandRange(0, 7), 0, 1 };
            used[layer][y * GW + x] = 1;
            joint(x, y, p->color);
            return;
        }
    }
    p->alive = 0;
}


static void stepPipe(Pipe *p)
{
    int dir = p->dir;
    if (p->steps > 1 && gfxRandRange(0, 3) == 0)
        dir = (dir + (gfxRandRange(0, 1) ? 1 : 3)) & 3;
    // blocked: try other directions
    for (int k=0; k < 4 && !freeCell(p->x + DX[dir], p->y + DY[dir]); k++)
        dir = (dir + 1) & 3;
    if (!freeCell(p->x + DX[dir], p->y + DY[dir])) {
        joint(p->x, p->y, p->color);
        newPipe(p);
        return;
    }
    if (dir != p->dir && p->steps > 0)
        joint(p->x, p->y, p->color);
    int nx = p->x + DX[dir], ny = p->y + DY[dir];
    segment(p->x, p->y, nx, ny, p->color);
    if (dir != p->dir && p->steps > 0)
        joint(p->x, p->y, p->color);    // joint over the new piece
    used[layer][ny * GW + nx] = 1;
    p->x = nx;
    p->y = ny;
    p->dir = dir;
    p->steps++;
    grown++;
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    if (!canvas) {
        gfxFill(0);
        return 1;
    }

    // Grow: one step per pipe every STEP_MS
    while (!fadeStart && t - lastStep >= STEP_MS) {
        lastStep += STEP_MS;
        if (t - lastStep > 1000)
            lastStep = t;
        for (int i=0; i < NUM_PIPES; i++) {
            if (!pipes[i].alive)
                newPipe(&pipes[i]);
            else
                stepPipe(&pipes[i]);
        }
        if (grown > GW * GH * (layer ? 50 : 35) / 100) {
            if (layer == 0) {
                layer = 1;
                grown = 0;
                for (int i=0; i < NUM_PIPES; i++)
                    pipes[i].alive = 0;
            }
            else
                fadeStart = t;
        }
    }

    // Fade out and start again
    int bright = 100;
    if (fadeStart) {
        uint32_t f = t - fadeStart;
        if (f > 4000) {
            clearCanvas();
            fadeStart = 0;
            lastStep = t;
        }
        else if (f > 2000)
            bright = 100 - (int) (f - 2000) / 20;
    }
    if (night)
        bright = bright * 6 / 10;

    static const uint8_t bg[3] = { 8, 8, 14 };
    for (int c=0; c < 3; c++)
        pal[P_BG][c] = bg[c];
    for (int i=0; i < 8; i++) {
        uint8_t dark[3], mid[3], light[3];
        for (int c=0; c < 3; c++) {
            dark[c] = (uint8_t) (pipeColors[i][c] * bright / 700);
            mid[c] = (uint8_t) (pipeColors[i][c] * bright / 100);
            light[c] = (uint8_t) ((pipeColors[i][c] + (255 - pipeColors[i][c]) * 2 / 3) * bright / 100);
        }
        gfxGradient(pal, P_PIPE + i * 16, P_PIPE + i * 16 + 11, dark, mid);
        gfxGradient(pal, P_PIPE + i * 16 + 11, P_PIPE + i * 16 + 15, mid, light);
    }

    memcpy(screensFrame(), canvas, GFX_W * GFX_H);
    gfxFb = screensFrame();
    return NUM_COLORS;
}


const Saver saverPipes = { "pipes", "Pipes", start, stop, draw };
