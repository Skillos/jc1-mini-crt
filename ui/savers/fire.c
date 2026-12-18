/*
 *  JC-1 Mini CRT: screensaver Fireplace
 *
 *  A brick fireplace with logs and flames. The flames are a simple
 *  fire simulation: hot at the bottom, every cell cools down going up
 *  and drifts a little sideways. Sparks rise, the room flickers along.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

#include <stdlib.h>
#include <string.h>

/* Palette */
#define P_FIRE    0     // 0 to 63: black through red and orange to light yellow
#define P_WALL    64    // 64 to 67: wall (flickers along)
#define P_BRICK   68    // 68 to 71: bricks of the fireplace
#define P_MORTAR  72
#define P_MANTEL  73    // 73 to 75: mantel
#define P_LOG     76    // 76 to 79: wood
#define P_EMBER   80    // 80 to 83: embers
#define P_FLOOR   84    // 84 to 86
#define NUM_COLORS 87

/* Fire cells: 2x2 pixels each inside the opening */
#define OPEN_X  176
#define OPEN_Y  176
#define OPEN_W  288
#define OPEN_H  240
#define FW (OPEN_W / 2)
#define FH (OPEN_H / 2 + 2)

#define NUM_SPARKS 40

typedef struct { float x, y, vx, vy; int life; } Spark;

static uint8_t *cells = NULL;
static Spark sparks[NUM_SPARKS];
static uint32_t lastT, lastStep;
static int flicker = 0;


static void start(void)
{
    if (!cells)
        cells = malloc(FW * FH);
    if (cells)
        memset(cells, 0, FW * FH);
    memset(sparks, 0, sizeof(sparks));
    lastT = lastStep = 0;
}


static void stop(void)
{
    free(cells);
    cells = NULL;
}


/* One step of the fire simulation */
static void stepFire(void)
{
    // bottom rows: hot where the logs are, with randomness
    static int hot[FW];
    for (int x=0; x < FW; x++) {
        // ember spots move slowly: every column has a slow value
        hot[x] += gfxRandRange(-9, 9);
        if (hot[x] < 0)  hot[x] = 0;
        if (hot[x] > 44) hot[x] = 44;
        int dist = abs(x - FW / 2);
        int heat = dist < FW * 42 / 100 ? 63 - dist / 6 - hot[x] / 2 : 0;
        int v = heat ? heat - gfxRandRange(0, 4) - (hot[x] > 30 ? 20 : 0) : 0;
        cells[(FH - 1) * FW + x] = (uint8_t) (v < 0 ? 0 : v);
        cells[(FH - 2) * FW + x] = (uint8_t) (v < 0 ? 0 : v);
    }
    // spread upwards and cool down
    for (int y=0; y < FH - 2; y++)
        for (int x=0; x < FW; x++) {
            int xl = x > 0 ? x - 1 : x, xr = x < FW - 1 ? x + 1 : x;
            int sum = cells[(y + 1) * FW + xl] + cells[(y + 1) * FW + x]
                      + cells[(y + 1) * FW + xr] + cells[(y + 2) * FW + x];
            int v = sum / 4 - ((gfxRand() & 3) < 2 ? 1 : 0);
            int dst = x + gfxRandRange(-1, 1);
            if (dst < 0) dst = 0;
            if (dst >= FW) dst = FW - 1;
            cells[y * FW + dst] = (uint8_t) (v < 0 ? 0 : v);
        }
}


static void setPalette(uint8_t pal[256][3], int night)
{
    static const uint8_t k[5][3] = {
        { 0, 0, 0 }, { 120, 10, 0 }, { 230, 70, 0 }, { 255, 170, 20 }, { 255, 250, 200 }
    };
    static const int stop[5] = { 0, 10, 24, 40, 63 };     // yellow sooner than linear
    for (int i=0; i < 4; i++)
        gfxGradient(pal, P_FIRE + stop[i], P_FIRE + stop[i + 1], k[i], k[i + 1]);

    int glow = 70 + flicker;        // 70 to 100 percent
    if (night)
        glow = glow * 6 / 10;
    static const uint8_t fixed[][3] = {
        { 52, 36, 32 }, { 44, 30, 26 }, { 36, 24, 22 }, { 28, 20, 18 },     // wall
        { 140, 62, 44 }, { 120, 52, 38 }, { 104, 44, 34 }, { 156, 74, 52 }, // brick
        { 70, 60, 54 },                                                       // joint
        { 96, 66, 44 }, { 78, 52, 34 }, { 60, 40, 26 },                       // mantel
        { 74, 46, 26 }, { 58, 34, 18 }, { 44, 26, 14 }, { 30, 18, 10 },       // wood
        { 255, 120, 30 }, { 220, 70, 10 }, { 160, 40, 5 }, { 90, 20, 5 },     // embers
        { 60, 44, 36 }, { 48, 34, 28 }, { 38, 28, 22 },                       // floor
    };
    for (int i=0; i < NUM_COLORS - P_WALL; i++)
        for (int c=0; c < 3; c++) {
            int v = fixed[i][c] * glow / 100;
            if (i >= P_EMBER - P_WALL && i < P_FLOOR - P_WALL)
                v = fixed[i][c] * (60 + flicker) / 100;     // embers glow by themselves
            pal[P_WALL + i][c] = (uint8_t) (v > 255 ? 255 : v);
        }
}


static void drawRoom(void)
{
    // wall with a slight gradient
    for (int y=0; y < GFX_H; y++)
        gfxRect(0, y, GFX_W, 1, P_WALL + (y < 120 ? 3 : y < 240 ? 2 : 1));
    // floor
    gfxRect(0, 440, GFX_W, 40, P_FLOOR + 1);
    for (int x=0; x < GFX_W; x += 80)
        gfxRect(x, 440, 2, 40, P_FLOOR + 2);

    // fireplace of bricks
    int kx = 112, ky = 120, kw = 416, kh = 320;
    gfxRect(kx, ky, kw, kh, P_MORTAR);
    for (int row=0; row * 20 < kh; row++)
        for (int col=-1; col * 52 < kw; col++) {
            int bx = kx + col * 52 + ((row & 1) ? 26 : 0);
            int x0 = bx < kx ? kx : bx, x1 = bx + 48 > kx + kw ? kx + kw : bx + 48;
            if (x1 > x0)
                gfxRect(x0, ky + row * 20 + 2, x1 - x0, 16, P_BRICK + ((row * 7 + col * 3) & 3));
        }
    // mantel
    gfxRect(kx - 24, ky - 24, kw + 48, 26, P_MANTEL);
    gfxRect(kx - 24, ky - 24, kw + 48, 4, P_MANTEL + 0);
    gfxRect(kx - 16, ky + 2, kw + 32, 6, P_MANTEL + 2);
    // opening
    gfxRect(OPEN_X - 8, OPEN_Y - 8, OPEN_W + 16, 8, P_BRICK + 3);
    gfxRect(OPEN_X, OPEN_Y, OPEN_W, OPEN_H + 24, P_FIRE);
    // hearth plate
    gfxRect(kx - 8, 432, kw + 16, 10, P_MANTEL + 1);
}


static void drawLogs(uint32_t t)
{
    int by = OPEN_Y + OPEN_H + 4;
    gfxEllipse(320 - 46, by - 12, 96, 20, P_LOG + 2);
    gfxEllipse(320 - 46, by - 16, 92, 12, P_LOG + 1);
    gfxEllipse(320 + 44, by - 18, 90, 19, P_LOG + 1);
    gfxEllipse(320 + 44, by - 22, 86, 11, P_LOG);
    gfxEllipse(320 + 132, by - 18, 12, 19, P_MANTEL);         // cut faces
    gfxEllipse(320 + 132, by - 18, 7, 12, P_MANTEL + 1);
    gfxEllipse(320 - 140, by - 12, 12, 20, P_MANTEL);
    gfxEllipse(320 - 140, by - 12, 7, 13, P_MANTEL + 1);
    // embers on the logs
    for (int i=0; i < 14; i++) {
        int x = 320 - 110 + i * 16 + (gfxSin(i * 211) * 6 >> 12);
        int y = by - 22 + (i & 3) * 3;
        int pulse = (gfxSin((int) (t / 3) + i * 150) + 4096) * 3 / 8192;
        gfxEllipse(x, y, 5, 2, P_EMBER + 3 - pulse);
    }
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    if (!cells) {
        gfxFill(0);
        return 1;
    }
    uint32_t dt = t - lastT;
    if (dt > 200)
        dt = 200;
    lastT = t;

    while (t - lastStep >= 40) {
        stepFire();
        lastStep += 40;
        if (t - lastStep > 400)
            lastStep = t;
    }

    // room brightness follows the embers at the bottom of the fire
    int sum = 0;
    for (int x=0; x < FW; x++)
        sum += cells[(FH - 12) * FW + x];
    flicker = sum * 30 / (FW * 63) + gfxRandRange(0, 4);
    if (flicker > 30)
        flicker = 30;

    setPalette(pal, night);
    drawRoom();

    // Flames
    for (int y=0; y < FH - 2; y++) {
        uint8_t *row = gfxFb + (OPEN_Y + y * 2) * GFX_W + OPEN_X;
        for (int x=0; x < FW; x++) {
            uint8_t v = cells[y * FW + x];
            row[2 * x] = row[2 * x + 1] = v;
        }
        memcpy(row + GFX_W, row, OPEN_W);
    }
    drawLogs(t);

    // Sparks
    if (gfxRandRange(0, 5) == 0)
        for (int i=0; i < NUM_SPARKS; i++)
            if (sparks[i].life <= 0) {
                sparks[i] = (Spark) { 320.0f + gfxRandRange(-90, 90), (float) (OPEN_Y + OPEN_H - 30),
                                      (float) gfxRandRange(-20, 20) / 1000.0f,
                                      -(float) gfxRandRange(60, 140) / 1000.0f, gfxRandRange(600, 1600) };
                break;
            }
    for (int i=0; i < NUM_SPARKS; i++) {
        Spark *s = &sparks[i];
        if (s->life <= 0)
            continue;
        s->life -= dt;
        s->x += s->vx * dt + (float) (gfxSin((int) s->y * 8 + i * 50) >> 11) * 0.05f;
        s->y += s->vy * dt;
        if (s->y < OPEN_Y + 4 || s->x < OPEN_X || s->x > OPEN_X + OPEN_W - 2)
            s->life = 0;
        else
            gfxRect((int) s->x, (int) s->y, 2, 2, s->life > 500 ? P_FIRE + 60 : P_FIRE + 40);
    }

    return NUM_COLORS;
}


const Saver saverFire = { "fireplace", "Fireplace", start, stop, draw };
