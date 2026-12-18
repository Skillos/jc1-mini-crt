/*
 *  JC-1 Mini CRT: SDL2 platform for the PC
 *
 *  Normal mode: window or full screen, keyboard, sound.
 *
 *  Test mode (environment variables):
 *    JC_HEADLESS=1        no window, no sound, virtual clock (runs as
 *                         fast as possible, timing stays correct)
 *    JC_MAX_FRAMES=n      quit after n frames shown
 *    JC_HASH=file         one line "frame number checksum" per frame
 *    JC_DUMP_DIR=folder   save frames as PPM files ...
 *    JC_DUMP_EVERY=n      ... every n-th frame (default 1)
 *    JC_STATS=1           print memory and speed statistics on exit
 *    JC_PANEL=1           image rotated as on the 480x640 panel of the
 *                         ESP32 board (preview only)
 *    JC_SCALE=n           window magnification
 *
 *  Licence: GNU GPL v3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#define SDL_MAIN_HANDLED        // own main(), also on Windows
#include <SDL2/SDL.h>

#include "../platform.h"
#include "../../engine/mytypes.h"
#include "../../engine/utils.h"
#include "../../ui/configpage.h"
#include "../../ui/screens.h"
#include "../../ui/settings.h"
#include "../../ui/sun.h"
#include "../../ui/zones.h"
#include "../../ui/crt.h"
#include "../../engine/config.h"
#include "../../engine/events.h"

static SDL_Window   *window   = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture  *texture  = NULL;
static uint32_t     *rgbBuf   = NULL;

static int headless = 0;
static int panel    = 0;
static int scale    = 1;

static uint32_t virtualTime = 0;
static uint32_t frameCount  = 0;
static uint32_t maxFrames   = 0;
static FILE     *hashFile   = NULL;
static const char *dumpDir  = NULL;
static uint32_t dumpEvery   = 1;
static int      stats       = 0;

static size_t   heapBase = 0;
static size_t   heapPeak = 0;

static Settings settings;
static int mouseDown = 0, mouseX = 0, mouseY = 0, clickPending = 0;
static uint32_t mouseDownAt = 0;

static void handleMouse(const SDL_Event *e);
static int pollScreens(void);

static SDL_AudioDeviceID audioDev = 0;
static const uint8_t *sndPtr = NULL;
static uint32_t sndRemaining = 0;


// Used heap, only measurable on Linux (glibc), otherwise 0
static size_t heapInUse(void)
{
#ifdef __GLIBC__
    struct mallinfo2 mi = mallinfo2();
    return mi.uordblks + mi.hblkhd;
#else
    return 0;
#endif
}


static void printStats(void)
{
    if (!stats)
        return;
    fprintf(stderr, "frames: %u\n", frameCount);
    if (headless)
        fprintf(stderr, "virtual time: %u min\n", virtualTime / 60000);
    fprintf(stderr, "heap at start (resources loaded): %zu KB\n", heapBase / 1024);
    fprintf(stderr, "heap peak while playing:          %zu KB\n", heapPeak / 1024);
    EvSpeed sp;
    eventsSpeed(&sp);
    if (sp.frames && sp.actualMs && sp.parts)
        fprintf(stderr, "speed: %.1f %% (%u frames, %u late, work %.1f ms per frame, "
                "layers %.1f, display %.1f)\n",
                100.0 * sp.wantedMs / sp.actualMs, sp.frames, sp.late,
                (double) sp.workMs / sp.frames, (double) sp.composeMs / sp.parts,
                (double) sp.presentMs / sp.parts);
}


static void quitNow(void)
{
    printStats();
    if (hashFile)
        fclose(hashFile);
    exit(0);
}


static uint32_t envU32(const char *name, uint32_t def)
{
    const char *v = getenv(name);
    return v ? (uint32_t) strtoul(v, NULL, 10) : def;
}


void platInit(int windowed)
{
    headless  = envU32("JC_HEADLESS", 0) != 0;
    panel     = envU32("JC_PANEL", 0) != 0;
    scale     = envU32("JC_SCALE", 1);
    maxFrames = envU32("JC_MAX_FRAMES", 0);
    dumpDir   = getenv("JC_DUMP_DIR");
    dumpEvery = envU32("JC_DUMP_EVERY", 1);
    stats     = envU32("JC_STATS", 0) != 0;

    if (scale < 1) scale = 1;
    if (dumpEvery < 1) dumpEvery = 1;

    if (getenv("JC_HASH")) {
        hashFile = fopen(getenv("JC_HASH"), "w");
        if (!hashFile) {
            fprintf(stderr, "can't open %s\n", getenv("JC_HASH"));
            exit(1);
        }
    }

    heapBase = heapInUse();
    settingsLoad(&settings, jcDataPath("johnny.cfg"));
    zonesApply(settings.zone);

    rgbBuf = malloc(PLAT_SCREEN_W * PLAT_SCREEN_H * 4);

    if (headless)
        return;

    SDL_SetMainReady();
    SDL_Init(SDL_INIT_VIDEO);

    int w = (panel ? PLAT_SCREEN_H : PLAT_SCREEN_W) * scale;
    int h = (panel ? PLAT_SCREEN_W : PLAT_SCREEN_H) * scale;

    window = SDL_CreateWindow("JC-1 Mini CRT", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                              w, h, windowed ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        exit(1);
    }

    renderer = SDL_CreateRenderer(window, -1, 0);
    SDL_RenderSetLogicalSize(renderer, panel ? PLAT_SCREEN_H : PLAT_SCREEN_W,
                                       panel ? PLAT_SCREEN_W : PLAT_SCREEN_H);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                PLAT_SCREEN_W, PLAT_SCREEN_H);

    if (!windowed)
        SDL_ShowCursor(SDL_DISABLE);
}


void platEnd(void)
{
    printStats();
    if (hashFile) {
        fclose(hashFile);
        hashFile = NULL;
    }
    if (!headless)
        SDL_Quit();
}


uint32_t platTicks(void)
{
    return headless ? virtualTime : SDL_GetTicks();
}


void platDelay(uint32_t ms)
{
    if (headless)
        virtualTime += ms;
    else
        SDL_Delay(ms);
}


int platIsVirtualTime(void)
{
    return headless;
}


int platPollEvents(void)
{
    if (headless)
        return PLAT_EV_NONE;

    SDL_Event event;

    while (SDL_PollEvent(&event)) {

        handleMouse(&event);

        switch (event.type) {

            case SDL_QUIT:
                return PLAT_EV_QUIT;

            case SDL_WINDOWEVENT:
                return PLAT_EV_REFRESH;

            case SDL_KEYDOWN:
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE: return PLAT_EV_QUIT;
                    case SDLK_SPACE:  return PLAT_EV_PAUSE;
                    case SDLK_m:      return PLAT_EV_MAXSPEED;
                    case SDLK_RETURN:
                        return (event.key.keysym.mod & KMOD_LALT) ? PLAT_EV_FULLSCREEN
                                                                   : PLAT_EV_ONEFRAME;
                    default:          return PLAT_EV_ANYKEY;
                }
        }
    }

    if (!panel && pollScreens())
        return PLAT_EV_REFRESH;

    return PLAT_EV_NONE;
}


static void showFrame(const uint8_t *frame, const uint8_t palette[][3], int numColors);


/* ---------------------------------------------------------------------
 *  Settings page on the PC: long click (1.5 s) with the left mouse button
 * --------------------------------------------------------------------- */

static void handleMouse(const SDL_Event *e)
{
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT) {
        mouseDown = 1;
        clickPending = 1;       // a short click counts at least one cycle
        mouseDownAt = SDL_GetTicks();
        mouseX = e->button.x;
        mouseY = e->button.y;
    }
    else if (e->type == SDL_MOUSEBUTTONUP && e->button.button == SDL_BUTTON_LEFT)
        mouseDown = 0;
    else if (e->type == SDL_MOUSEMOTION) {
        mouseX = e->motion.x;
        mouseY = e->motion.y;
    }
}


static int uiTouch(int *x, int *y)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT)
            quitNow();
        handleMouse(&e);
    }
    *x = mouseX;
    *y = mouseY;
    int down = mouseDown || clickPending;
    clickPending = 0;
    return down;
}

static void uiPresent(const uint8_t *frame, const uint8_t palette[][3], int n)
{
    showFrame(frame, palette, n);
}

static void uiDelay(uint32_t ms)      { SDL_Delay(ms); }
static uint32_t uiTicks(void)          { return SDL_GetTicks(); }

static void uiSetTime(const struct tm *local)
{
    (void) local;
    fprintf(stderr, "Setting the clock only works on the board\n");
}

static void uiApply(const Settings *s)
{
    // Brightness and volume do not exist on the PC, showFrame reads CRT.
    // The time follows the time zone of the PC, only the place for the sun changes.
    zonesApply(s->zone);
}


static int uiIsNight(void)
{
    return nightBySetting(settings.realDayCycle, time(NULL));
}


/* Wi-Fi only exists on the board */
static int uiWifiScan(char names[][33], int max)
{
    (void) names;
    (void) max;
    return 0;
}

static void uiWifiConnect(const char *name, const char *pass)
{
    (void) name;
    (void) pass;
}

static int uiWifiStatus(char *text, int len)
{
    if (text)
        snprintf(text, (size_t) len, "Wi-Fi only on the board");
    return 0;
}


static void configClosed(int timeChanged)
{
    (void) timeChanged;
    settingsSave(&settings, jcDataPath("johnny.cfg"));
    mouseDown = clickPending = 0;
}




/* Screensavers and settings page (long click) */
static int pollScreens(void)
{
    static UiHost host = { uiTouch, uiPresent, uiDelay, uiTicks, uiSetTime, uiApply, uiIsNight,
                           uiWifiScan, uiWifiConnect, uiWifiStatus, NULL, NULL, NULL,
                           cfgStoryDay, cfgStoryReset,
                         };
    return screensPoll(&host, &settings, configClosed);
}


int platNightOverride(void)
{
    if (headless || !settings.realDayCycle)
        return -1;      // tests always run with the original rule
    return sunIsNight(time(NULL), sunLatitude, sunLongitude);
}


// FNV-1a over the RGB values of the image
static uint64_t hashFrame(const uint8_t *frame, const uint8_t palette[][3])
{
    uint64_t h = 1469598103934665603ULL;

    for (int i=0; i < PLAT_SCREEN_W * PLAT_SCREEN_H; i++)
        for (int c=0; c < 3; c++) {
            h ^= palette[frame[i]][c];
            h *= 1099511628211ULL;
        }

    return h;
}


static void dumpFrame(const uint8_t *frame, const uint8_t palette[][3])
{
    char name[512];
    snprintf(name, sizeof(name), "%s/frame%06u.ppm", dumpDir, frameCount);

    FILE *f = fopen(name, "wb");
    if (!f)
        return;

    fprintf(f, "P6\n%d %d\n255\n", PLAT_SCREEN_W, PLAT_SCREEN_H);
    for (int i=0; i < PLAT_SCREEN_W * PLAT_SCREEN_H; i++)
        fwrite(palette[frame[i]], 1, 3, f);
    fclose(f);
}


void platPresent(const uint8_t *frame, const uint8_t palette[][3])
{
    size_t heap = heapInUse();
    if (heap > heapPeak)
        heapPeak = heap;

    frameCount++;

    if (hashFile)
        fprintf(hashFile, "%u %016llx\n", frameCount,
                (unsigned long long) hashFrame(frame, palette));

    if (dumpDir && (frameCount % dumpEvery) == 0)
        dumpFrame(frame, palette);

    if (!headless)
        showFrame(frame, palette, PLAT_NUM_COLORS);

    if (maxFrames && frameCount >= maxFrames)
        quitNow();
}


void platPresentArea(const uint8_t *frame, const uint8_t palette[][3],
                     int x0, int y0, int x1, int y1)
{
    (void) x0; (void) y0; (void) x1; (void) y1;
    platPresent(frame, palette);
}


static void showFrame(const uint8_t *frame, const uint8_t palette[][3], int numColors)
{
    {
        uint32_t pal[256];
        for (int i=0; i < numColors; i++)
            pal[i] = 0xff000000u | (palette[i][0] << 16) | (palette[i][1] << 8) | palette[i][2];

        if (settings.crt && crtInit()) {
            // CRT effect as on the board (ui/crt.c)
            for (int y=0; y < PLAT_SCREEN_H; y++)
                for (int x=0; x < PLAT_SCREEN_W; x++) {
                    int i = y * PLAT_SCREEN_W + x, k = crtCorner(x, y);
                    uint8_t c[3] = { 0, 0, 0 };
                    if (k)
                        crtColor(k == 2 ? crtLevel(x, y) : CRT_LEVELS - 1, palette[frame[i]], c);
                    rgbBuf[i] = 0xff000000u | (c[0] << 16) | (c[1] << 8) | c[2];
                }
        }
        else
            for (int i=0; i < PLAT_SCREEN_W * PLAT_SCREEN_H; i++)
                rgbBuf[i] = pal[frame[i]];

        SDL_UpdateTexture(texture, NULL, rgbBuf, PLAT_SCREEN_W * 4);
        SDL_RenderClear(renderer);

        if (panel) {
            // 640x480 image rotated by 90 degrees, as on the 480x640 panel
            SDL_Rect dst = { (PLAT_SCREEN_H - PLAT_SCREEN_W) / 2, (PLAT_SCREEN_W - PLAT_SCREEN_H) / 2,
                             PLAT_SCREEN_W, PLAT_SCREEN_H };
            SDL_RenderCopyEx(renderer, texture, NULL, &dst, 90.0, NULL, SDL_FLIP_NONE);
        }
        else {
            SDL_RenderCopy(renderer, texture, NULL, NULL);
        }

        SDL_RenderPresent(renderer);
    }
}


void platToggleFullScreen(void)
{
    if (headless)
        return;

    Uint32 flags = SDL_GetWindowFlags(window);
    int full = (flags & SDL_WINDOW_FULLSCREEN) != 0;

    SDL_SetWindowFullscreen(window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowCursor(full ? SDL_ENABLE : SDL_DISABLE);
}


static void audioCallback(void *userdata, Uint8 *stream, int len)
{
    (void) userdata;

    uint32_t n = (sndRemaining < (uint32_t) len) ? sndRemaining : (uint32_t) len;

    if (n)
        memcpy(stream, sndPtr, n);
    memset(stream + n, 128, len - n);   // 128 = silence for 8 bit unsigned

    sndPtr += n;
    sndRemaining -= n;
}


int platSoundInit(uint32_t sampleRate)
{
    if (headless)
        return 1;   // assume silence, nothing is played

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
        return 0;

    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq     = sampleRate;
    want.format   = AUDIO_U8;
    want.channels = 1;
    want.samples  = 1024;
    want.callback = audioCallback;

    audioDev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!audioDev)
        return 0;

    SDL_PauseAudioDevice(audioDev, 0);
    return 1;
}


void platSoundPlay(const uint8_t *data, uint32_t length)
{
    if (!audioDev)
        return;

    SDL_LockAudioDevice(audioDev);
    sndPtr = data;
    sndRemaining = length;
    SDL_UnlockAudioDevice(audioDev);
}


void platSoundEnd(void)
{
    if (audioDev)
        SDL_CloseAudioDevice(audioDev);
    audioDev = 0;
}
