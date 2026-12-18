/*
 *  JC-1 Mini CRT: platform layer
 *
 *  The engine (engine/) is plain C without SDL or ESP-IDF. Everything
 *  that concerns hardware goes through the functions declared here. There
 *  is one implementation per target:
 *
 *    platform/sdl/plat_sdl.c   PC (Linux, SDL2), with a test mode without window
 *    platform/esp32/...        ESP32-S3-Touch-LCD-2.8B
 *
 *  Licence: GNU GPL v3 or later, like the engine.
 */

#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>

#define PLAT_SCREEN_W   640
#define PLAT_SCREEN_H   480

/* Colour indices in the 8-bit frame buffer.
 * 0 to 15 are the 16 colours of the game palette. */
#define PLAT_NUM_COLORS 18
#define PLAT_COLOR_KEY  16   /* transparent, never shown */
#define PLAT_COLOR_BLACK 17  /* pure black for empty backgrounds */

/* Events from platPollEvents() */
#define PLAT_EV_NONE        0
#define PLAT_EV_QUIT        1   /* Fenster zu, Esc usw. */
#define PLAT_EV_ANYKEY      2   /* any key: the original quits */
#define PLAT_EV_PAUSE       3
#define PLAT_EV_MAXSPEED    4
#define PLAT_EV_ONEFRAME    5
#define PLAT_EV_FULLSCREEN  6
#define PLAT_EV_REFRESH     7

void     platInit(int windowed);
void     platEnd(void);

/* Milliseconds since start. A virtual clock in test mode. */
uint32_t platTicks(void);
void     platDelay(uint32_t ms);

/* Returns a pending event or PLAT_EV_NONE */
int      platPollEvents(void);

/* Shows a 640x480 image of 8-bit colour indices.
 * palette: PLAT_NUM_COLORS entries with r, g, b (0 to 255). */
void     platPresent(const uint8_t *frame, const uint8_t palette[][3]);

/* Like platPresent, but the picture can only have changed within the rectangle
 * x0..x1-1, y0..y1-1 since the last call (the palette may). Empty
 * rectangle: picture unchanged. A platform may ignore the hint. */
void     platPresentArea(const uint8_t *frame, const uint8_t palette[][3],
                         int x0, int y0, int x1, int y1);

void     platToggleFullScreen(void);

/* Sound: one channel, a new sound replaces the one playing
 * (as in the original engine). Samples: 8 bit unsigned, mono. */
int      platSoundInit(uint32_t sampleRate);
void     platSoundPlay(const uint8_t *data, uint32_t length);
void     platSoundEnd(void);

/* Set day or night: -1 original rule of the engine, 0 day, 1 night.
 * Asked at every new scene. */
int      platNightOverride(void);

/* Test: non-zero when running without window and with a virtual clock */
int      platIsVirtualTime(void);

#endif
