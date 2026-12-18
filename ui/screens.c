/*
 *  JC-1 Mini CRT: programs (Johnny and own screensavers)
 *
 *  "Rotate" shows Johnny and a random screensaver in turn,
 *  30 minutes each. On the switch a short "NO SIGNAL" with noise
 *  sometimes appears, like on an old TV.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "screens.h"
#include "compat.h"
#include "gfx.h"

#include <stdlib.h>
#include <string.h>

#define FIRST_SAVER  2

extern const Saver saverAquarium, saverFire, saverLava, saverRain, saverPipes,
                   saverStars, saverLife, saverPlasma, saverTunnel, saverNixie;

static const Saver *savers[] = {
    &saverAquarium, &saverFire, &saverLava, &saverRain, &saverPipes,
    &saverStars, &saverLife, &saverPlasma, &saverTunnel, &saverNixie
};
#define NUM_SAVERS ((int) (sizeof(savers) / sizeof(savers[0])))

#define PROG_JOHNNY  0
#define PROG_ROTATE  1
#define SLOT_MS      (30u * 60u * 1000u)
#define LONG_PRESS   1500u
#define FRAME_MS     33u


int screensCount(void)
{
    return FIRST_SAVER + NUM_SAVERS;
}


const char *screensKey(int i)
{
    if (i == PROG_JOHNNY) return "johnny";
    if (i == PROG_ROTATE) return "rotate";
    if (i >= FIRST_SAVER && i < screensCount()) return savers[i - FIRST_SAVER]->key;
    return "johnny";
}


const char *screensName(int i)
{
    if (i == PROG_JOHNNY) return "Johnny";
    if (i == PROG_ROTATE) return "Rotate";
    if (i >= FIRST_SAVER && i < screensCount()) return savers[i - FIRST_SAVER]->name;
    return "Johnny";
}


int screensIndex(const char *key)
{
    for (int i=0; i < screensCount(); i++)
        if (strcmp(key, screensKey(i)) == 0)
            return i;
    return PROG_JOHNNY;
}


const Saver *screensSaver(int i)
{
    return (i >= FIRST_SAVER && i < screensCount()) ? savers[i - FIRST_SAVER] : NULL;
}


uint8_t *screensFrame(void)
{
    static uint8_t *f = NULL;
    if (!f)
        f = malloc(GFX_W * GFX_H);
    return f;
}


uint8_t *screensHalf(void)
{
    static uint8_t *f = NULL;
    if (!f)
        f = malloc((GFX_W / 2) * (GFX_H / 2));
    return f;
}


/* ---------------------------------------------------------------------
 *  Rotate
 * --------------------------------------------------------------------- */

static int rotProgram = -1;         // current program in the rotation
static int rotLastSaver = -1;
static uint32_t rotStart = 0;
static int rotJustChanged = 0;
static int rotFirst = PROG_JOHNNY;  // what the rotation starts with




/* program to show now */
static int currentProgram(const UiHost *h, const Settings *s)
{
    int p = screensIndex(s->program);
    if (p != PROG_ROTATE) {
        rotProgram = -1;
        return p;
    }

    uint32_t now = h->ticks();
    if (rotProgram < 0) {
        rotProgram = rotFirst;
        rotStart = now;
    }
    else if (now - rotStart > SLOT_MS) {
        if (rotProgram == PROG_JOHNNY) {
            int pool = NUM_SAVERS;
            int n;
            do
                n = gfxRandRange(0, pool - 1);
            while (n == rotLastSaver && pool > 1);
            rotLastSaver = n;
            rotProgram = FIRST_SAVER + n;
        }
        else
            rotProgram = PROG_JOHNNY;
        rotStart = now;
        rotJustChanged = 1;
    }
    return rotProgram;
}


int screensJohnnyActive(const Settings *s)
{
    int p = screensIndex(s->program);
    if (p == PROG_ROTATE)
        return rotProgram <= PROG_JOHNNY;
    return p == PROG_JOHNNY;
}


/* ---------------------------------------------------------------------
 *  Long press
 * --------------------------------------------------------------------- */

static int pressing = 0;
static uint32_t pressStart = 0;

static int longPress(const UiHost *h)
{
    int x, y;
    uint32_t now = h->ticks();
    if (!h->touch(&x, &y)) {
        pressing = 0;
        return 0;
    }
    if (!pressing) {
        pressing = 1;
        pressStart = now;
        return 0;
    }
    if (now - pressStart > LONG_PRESS) {
        pressing = 0;
        return 1;
    }
    return 0;
}


/* apply changes from the web page, as when the page is closed */
static void pollRemote(const UiHost *h, Settings *s, void (*configClosed)(int))
{
    int r = h->remote ? h->remote(s) : 0;
    if (r) {
        settingsClamp(s);
        h->apply(s);
        configClosed(r == 2);
    }
}


static void openConfig(const UiHost *h, Settings *s, void (*configClosed)(int))
{
    int timeChanged = configPageRun(h, s);
    configClosed(timeChanged);
}


/* ---------------------------------------------------------------------
 *  "NO SIGNAL" on the switch
 * --------------------------------------------------------------------- */

static void noSignal(const UiHost *h, uint32_t ms)
{
    static uint8_t pal[20][3];
    for (int i=0; i < 16; i++)
        pal[i][0] = pal[i][1] = pal[i][2] = (uint8_t) (i * 16);
    pal[16][0] = 20;  pal[16][1] = 20;  pal[16][2] = 28;    // box
    pal[17][0] = 235; pal[17][1] = 235; pal[17][2] = 235;   // text

    uint8_t *half = screensHalf();
    uint32_t start = h->ticks();
    while (h->ticks() - start < ms) {
        for (int i=0; i < (GFX_W / 2) * (GFX_H / 2); i++)
            half[i] = (uint8_t) (gfxRand() & 15);
        gfxFb = screensFrame();
        gfxUpscale2(half);
        gfxRect(170, 200, 300, 80, 16);
        gfxTextCentered(320, 224, 4, 17, "NO SIGNAL");
        h->present(gfxFb, (const uint8_t (*)[3]) pal, 18);
        h->delay(FRAME_MS);
    }
}


/* ---------------------------------------------------------------------
 *  run screensavers
 * --------------------------------------------------------------------- */

static void runSaver(const UiHost *h, Settings *s, int prog, void (*configClosed)(int))
{
    static uint8_t pal[256][3];
    const Saver *sv = savers[prog - FIRST_SAVER];

    gfxSeed(h->ticks() * 2654435761u + 1);
    sv->start();
    uint32_t start = h->ticks();

    while (1) {
        uint32_t frameStart = h->ticks();
        time_t now = time(NULL);
        struct tm lt;
        localtime_r(&now, &lt);

        gfxFb = screensFrame();
        int n = sv->draw(pal, frameStart - start, &lt, h->isNight());
        h->present(gfxFb, (const uint8_t (*)[3]) pal, n);

        pollRemote(h, s, configClosed);
        if (longPress(h)) {
            openConfig(h, s, configClosed);
            if (currentProgram(h, s) != prog)
                break;
        }
        else if (currentProgram(h, s) != prog)
            break;

        uint32_t used = h->ticks() - frameStart;
        h->delay(used < FRAME_MS ? FRAME_MS - used : 1);
    }

    sv->stop();
}




int screensPoll(const UiHost *h, Settings *s, void (*configClosed)(int timeChanged))
{
    int refresh = 0;

    while (1) {
        pollRemote(h, s, configClosed);
        int prog = currentProgram(h, s);

        if (rotJustChanged) {
            rotJustChanged = 0;
            if (gfxRandRange(0, 2) == 0) {
                noSignal(h, 2500);
                refresh = 1;
            }
        }

        if (prog == PROG_JOHNNY) {
            if (longPress(h)) {
                openConfig(h, s, configClosed);
                refresh = 1;
                continue;       // the program may have changed
            }
            return refresh;
        }

        runSaver(h, s, prog, configClosed);
        refresh = 1;
    }
}
