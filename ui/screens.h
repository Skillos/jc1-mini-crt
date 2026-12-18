/*
 *  JC-1 Mini CRT: programs (Johnny and own screensavers)
 *
 *  A screensaver redraws every frame completely into gfxFb and fills
 *  its palette. It runs while the engine waits in platPollEvents().
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef SCREENS_H
#define SCREENS_H

#include <stdint.h>
#include <time.h>
#include "configpage.h"
#include "settings.h"

typedef struct {
    const char *key;        // in johnny.cfg
    const char *name;       // on the settings page
    void (*start)(void);
    void (*stop)(void);
    /* Draws one frame. t: milliseconds since start, lt: local time,
     * night: 1 at night. Fills pal and returns the number of colours. */
    int  (*draw)(uint8_t pal[256][3], uint32_t t, const struct tm *lt, int night);
} Saver;

/* Programs: 0 Johnny, 1 Rotate, from 2 the screensavers */
int         screensCount(void);
const char *screensKey(int i);
const char *screensName(int i);
int         screensIndex(const char *key);     // unknown: 0 (Johnny)

/* Shared frame buffers: 640x480 and 320x240 */
uint8_t    *screensFrame(void);
uint8_t    *screensHalf(void);

/* Call regularly from platPollEvents(). Detects the long press for the
 * settings page and shows the screensavers. Returns as soon as
 * Johnny is on again. Result 1: show the engine image again.
 * configClosed is called after every closing of the page. */
int  screensPoll(const UiHost *h, Settings *s, void (*configClosed)(int timeChanged));


/* 1 if Johnny is shown now by the current setting */
int  screensJohnnyActive(const Settings *s);

/* Access a single screensaver (for tests) */
const Saver *screensSaver(int i);

#endif
