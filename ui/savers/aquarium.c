/*
 *  JC-1 Mini CRT: screensaver Aquarium
 *
 *  Fish swim back and forth, plants sway, bubbles rise from an air
 *  stone. At night the water is dark and the fish rest on the bottom.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../screens.h"
#include "../gfx.h"

/* Palette */
#define P_WATER   0     // 0 to 47: water from top to bottom
#define P_SAND    48    // 48 to 55
#define P_PLANT   56    // 56 to 63
#define P_FISH    64    // 3 colours per kind: body, belly, fin
#define P_EYE_W   88
#define P_EYE_B   89
#define P_BUBBLE  90
#define P_BUB_HI  91
#define P_SURF    92
#define P_STONE   93    // 93 to 96
#define NUM_COLORS 97

#define NUM_FISH    7
#define NUM_SPECIES 6
#define NUM_PLANTS  8
#define NUM_BUBBLES 40
#define NUM_PEBBLES 60

typedef struct { float x, y, vx, targetY; int dir, size, species, phase; } Fish;
typedef struct { float x, y, v; int r, alive; } Bubble;
typedef struct { int x, h, seg, phase, color; } Plant;
typedef struct { int x, y, rx, ry, c; } Pebble;

static Fish fish[NUM_FISH];
static Bubble bubbles[NUM_BUBBLES];
static Plant plants[NUM_PLANTS];
static Pebble pebbles[NUM_PEBBLES];
static uint32_t lastT, nextBubble;

static const uint8_t species[NUM_SPECIES][3][3] = {
    { {240, 130,  30}, {255, 220, 170}, {200,  80,  20} },   // orange
    { { 60, 120, 230}, {190, 220, 255}, {240, 210,  40} },   // blue with yellow fins
    { {230, 210,  50}, {255, 250, 190}, { 40,  40,  40} },   // yellow
    { {220,  60,  80}, {255, 190, 190}, {160,  30,  50} },   // red
    { {180, 190, 200}, {240, 245, 250}, { 90, 100, 120} },   // silver
    { { 80, 200, 140}, {200, 255, 220}, { 30, 120,  90} },   // green
};


static int groundY(int x)
{
    return 418 + (gfxSin(x * 2) * 10 >> 12) + (gfxSin(x * 5 + 300) * 4 >> 12);
}


static void newFish(Fish *f, int anywhere)
{
    f->size = gfxRandRange(16, 34);
    f->species = gfxRandRange(0, NUM_SPECIES - 1);
    f->dir = gfxRandRange(0, 1) ? 1 : -1;
    f->vx = (float) gfxRandRange(30, 70) / 1000.0f;     // pixels per ms
    f->y = f->targetY = (float) gfxRandRange(80, 360);
    f->x = anywhere ? (float) gfxRandRange(40, 600) : (f->dir > 0 ? -60.0f : 700.0f);
    f->phase = gfxRandRange(0, 1023);
}


static void start(void)
{
    for (int i=0; i < NUM_FISH; i++)
        newFish(&fish[i], 1);
    for (int i=0; i < NUM_BUBBLES; i++)
        bubbles[i].alive = 0;
    for (int i=0; i < NUM_PLANTS; i++) {
        plants[i].x = 30 + i * 80 + gfxRandRange(-20, 20);
        plants[i].h = gfxRandRange(120, 260);
        plants[i].seg = plants[i].h / 12;
        plants[i].phase = gfxRandRange(0, 1023);
        plants[i].color = gfxRandRange(0, 2);
    }
    for (int i=0; i < NUM_PEBBLES; i++) {
        pebbles[i].x = gfxRandRange(0, 639);
        pebbles[i].y = groundY(pebbles[i].x) + gfxRandRange(4, 50);
        pebbles[i].rx = gfxRandRange(3, 9);
        pebbles[i].ry = pebbles[i].rx * 2 / 3;
        pebbles[i].c = P_STONE + gfxRandRange(0, 3);
    }
    lastT = 0;
    nextBubble = 0;
}


static void stop(void)
{
}


static void setPalette(uint8_t pal[256][3], int night)
{
    static const uint8_t dayTop[3] = { 60, 150, 200 }, dayBot[3] = { 8, 40, 90 };
    static const uint8_t nightTop[3] = { 14, 34, 70 }, nightBot[3] = { 2, 6, 22 };
    gfxGradient(pal, P_WATER, P_WATER + 47, night ? nightTop : dayTop, night ? nightBot : dayBot);

    static const uint8_t sandA[3] = { 220, 196, 140 }, sandB[3] = { 150, 120, 80 };
    gfxGradient(pal, P_SAND, P_SAND + 7, sandA, sandB);
    static const uint8_t plantA[3] = { 120, 200, 90 }, plantB[3] = { 20, 90, 50 };
    gfxGradient(pal, P_PLANT, P_PLANT + 7, plantA, plantB);

    for (int s=0; s < NUM_SPECIES; s++)
        for (int k=0; k < 3; k++)
            for (int c=0; c < 3; c++)
                pal[P_FISH + s * 3 + k][c] = species[s][k][c];

    static const uint8_t rest[][3] = {
        { 250, 250, 250 }, { 10, 10, 20 }, { 150, 210, 240 }, { 240, 255, 255 },
        { 120, 200, 235 }, { 120, 110, 100 }, { 90, 85, 80 }, { 160, 150, 130 }, { 70, 75, 70 }
    };
    for (int i=0; i < 9; i++)
        for (int c=0; c < 3; c++)
            pal[P_EYE_W + i][c] = rest[i][c];

    if (night)      // darken everything except the water
        for (int i=P_SAND; i < NUM_COLORS; i++)
            for (int c=0; c < 3; c++)
                pal[i][c] = (uint8_t) (pal[i][c] * (c == 2 ? 45 : 30) / 100);
}


static void drawFish(const Fish *f, uint32_t t, int night)
{
    int x = (int) f->x, y = (int) f->y, s = f->size, d = f->dir;
    int base = P_FISH + f->species * 3;
    int wag = gfxSin((int) (t / (night ? 6 : 2)) + f->phase) * (s / 4) >> 12;

    // tail
    gfxTriangle(x - d * s * 8 / 10, y, x - d * s * 16 / 10, y - s / 2 + wag, x - d * s * 16 / 10,
                y + s / 2 + wag, base + 2);
    // dorsal fin
    gfxTriangle(x - d * s / 3, y - s * 4 / 10, x + d * s / 4, y - s * 4 / 10,
                x - d * s / 5, y - s * 8 / 10, base + 2);
    // body and belly
    gfxEllipse(x, y, s, s * 45 / 100, base);
    gfxEllipse(x + d * s / 8, y + s / 6, s * 7 / 10, s / 5, base + 1);
    // eye
    gfxCircle(x + d * s * 6 / 10, y - s / 10, s / 7 + 1, P_EYE_W);
    gfxCircle(x + d * s * 63 / 100, y - s / 10, s / 14 + 1, P_EYE_B);
}


static int draw(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night)
{
    (void) lt;
    uint32_t dt = t - lastT;
    if (dt > 200)
        dt = 200;
    lastT = t;

    setPalette(pal, night);

    // Water
    for (int y=0; y < GFX_H; y++)
        gfxRect(0, y, GFX_W, 1, P_WATER + y * 48 / GFX_H);
    // water surface
    for (int x=0; x < GFX_W; x += 2) {
        int wy = 14 + (gfxSin(x * 3 + (int) (t / 8)) * 4 >> 12);
        gfxRect(x, wy, 2, 2, P_SURF);
    }

    // Plants behind the fish
    for (int i=0; i < NUM_PLANTS; i++) {
        Plant *p = &plants[i];
        int px = p->x, py = groundY(px) + 6;
        for (int k=0; k < p->seg; k++) {
            int sway = gfxSin((int) (t / 5) + p->phase + k * 40) * (k * 2) >> 12;
            int nx = p->x + sway, ny = py - 12;
            gfxThickLine(px, py, nx, ny, 3, P_PLANT + 4 + p->color);
            if (k > 1 && (k & 1))
                gfxEllipse(nx + ((k & 2) ? 10 : -10), ny, 10, 4, P_PLANT + 1 + p->color);
            px = nx;
            py = ny;
        }
    }

    // Sand and stones
    for (int x=0; x < GFX_W; x++) {
        int gy = groundY(x);
        for (int y=gy; y < GFX_H; y += 8)
            gfxRect(x, y, 1, 8, P_SAND + ((y - gy) / 8 > 7 ? 7 : (y - gy) / 8));
    }
    for (int i=0; i < NUM_PEBBLES; i++)
        gfxEllipse(pebbles[i].x, pebbles[i].y, pebbles[i].rx, pebbles[i].ry, pebbles[i].c);

    // Air stone and bubbles
    gfxRect(556, groundY(560) - 6, 16, 12, P_STONE + 1);
    if (t >= nextBubble && !night) {
        for (int i=0; i < NUM_BUBBLES; i++)
            if (!bubbles[i].alive) {
                bubbles[i] = (Bubble) { 564.0f + gfxRandRange(-3, 3), (float) groundY(560) - 8,
                                        (float) gfxRandRange(50, 90) / 1000.0f, gfxRandRange(2, 4), 1 };
                break;
            }
        nextBubble = t + gfxRandRange(120, 400);
    }
    for (int i=0; i < NUM_BUBBLES; i++) {
        Bubble *b = &bubbles[i];
        if (!b->alive)
            continue;
        b->y -= b->v * dt;
        if (b->y < 20) {
            b->alive = 0;
            continue;
        }
        int bx = (int) b->x + (gfxSin((int) b->y * 6 + i * 97) * 4 >> 12);
        int r = b->r + (int) ((420 - b->y) / 120);
        gfxCircle(bx, (int) b->y, r, P_BUBBLE);
        gfxPixel(bx - r / 2, (int) b->y - r / 2, P_BUB_HI);
    }

    // Fish
    for (int i=0; i < NUM_FISH; i++) {
        Fish *f = &fish[i];
        float speed = night ? 0.25f : 1.0f;
        f->x += f->dir * f->vx * speed * dt;
        if (night)
            f->targetY = 330.0f + (i % 3) * 20;
        else if (gfxRandRange(0, 400) == 0)
            f->targetY = (float) gfxRandRange(80, 360);
        f->y += (f->targetY - f->y) * 0.0008f * dt;
        if ((f->dir > 0 && f->x > 720) || (f->dir < 0 && f->x < -80))
            newFish(f, 0);
        drawFish(f, t, night);
    }

    return NUM_COLORS;
}


const Saver saverAquarium = { "aquarium", "Aquarium", start, stop, draw };
