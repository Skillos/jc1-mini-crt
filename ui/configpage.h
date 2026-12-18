/*
 *  JC-1 Mini CRT: settings page
 *
 *  Platform independent: draws into a 640x480 image of 8-bit colour indices
 *  and gets touch, display and clock through UiHost. So the same page runs
 *  on the board and on the PC.
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef CONFIGPAGE_H
#define CONFIGPAGE_H

#include <stdint.h>
#include <time.h>
#include "settings.h"

typedef struct {
    int      (*touch)(int *x, int *y);  // 1 = pressed, point in the 640x480 image
    void     (*present)(const uint8_t *frame, const uint8_t palette[][3], int numColors);
    void     (*delay)(uint32_t ms);
    uint32_t (*ticks)(void);            // milliseconds
    void     (*setTime)(const struct tm *local);
    void     (*apply)(const Settings *s);  // brightness and volume at once
    int      (*isNight)(void);          // day (0) or night (1) by setting

    /* Wi-Fi for the time from the internet (no function on the PC) */
    int      (*wifiScan)(char names[][33], int max);   // blocks for a few seconds; count
    void     (*wifiConnect)(const char *name, const char *pass);  // empty name: off
    int      (*wifiStatus)(char *text, int len);  // state as text (text may be NULL);
                                                  // number of time syncs
    void     (*webAddress)(char *text, int len);  // address of the web page, empty without Wi-Fi

    /* Apply changes from the web page to s (may be NULL).
     * Result: 0 nothing, 1 settings changed, 2 clock set as well
     * or story restarted */
    int      (*remote)(Settings *s);

    void     (*testSound)(void);        // short test tone (may be NULL)

    /* Story day of the engine (1 to 11) and restart of the story at day 1,
     * effective from the next scene sequence (both may be NULL) */
    int      (*storyDay)(void);
    void     (*storyReset)(void);

} UiHost;

/* Shows the page until "Done" is pressed or there is no touch for two
 * minutes. Changes are in s afterwards (the caller saves them). A touch
 * still present when the page opens is ignored.
 * Result: 1 if the clock was set, synced over Wi-Fi or the
 * story was restarted (the board then restarts if Johnny is showing). */
int configPageRun(const UiHost *h, Settings *s);

/* Draws the page once without input into frame (for tests on the PC).
 * page: 0 main page, 1 set clock, 2 Wi-Fi, 3 Wi-Fi password
 * (pages 2 and 3 with example networks) */
void configPageRender(uint8_t *frame, const Settings *s, int page, time_t now);
extern const uint8_t configPagePalette[][3];
extern const int configPageNumColors;

#endif
