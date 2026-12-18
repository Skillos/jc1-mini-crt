/*
 *  JC-1 Mini CRT: draws the settings page as PPM images (test on the PC)
 *
 *  Build and run (from tests/ui):
 *    gcc -o render render.c ../../ui/[a-z]*.c ../../ui/savers/[a-z]*.c -lm
 *    ./render <output folder>
 *  Licence: GNU GPL v3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../../ui/configpage.h"
#include "../../ui/sun.h"
#include "../../ui/zones.h"

static void writePpm(const char *path, const uint8_t *f)
{
    FILE *o = fopen(path, "wb");
    fprintf(o, "P6\n640 480\n255\n");
    for (int i=0; i < 640 * 480; i++)
        fwrite(configPagePalette[f[i]], 1, 3, o);
    fclose(o);
}

int main(int argc, char **argv)
{
    char path[512];
    static uint8_t frame[640 * 480];
    Settings s;
    settingsDefaults(&s);
    snprintf(s.zone, sizeof(s.zone), "America/Los_Angeles");
    zonesApply(s.zone);

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    time_t now = 1797261180;            // 2026-12-14 16:13 local time

    configPageRender(frame, &s, 0, now);
    snprintf(path, sizeof(path), "%s/main.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);

    s.realDayCycle = 1;
    s.brightness = 80;
    configPageRender(frame, &s, 0, now);
    snprintf(path, sizeof(path), "%s/main_sun.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);

    configPageRender(frame, &s, 1, now);
    snprintf(path, sizeof(path), "%s/clock.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);

    s.wlanName[0] = '\0';
    snprintf(s.wlanName, sizeof(s.wlanName), "Home");
    configPageRender(frame, &s, 0, now);
    snprintf(path, sizeof(path), "%s/main_wifi.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);

    configPageRender(frame, &s, 2, now);
    snprintf(path, sizeof(path), "%s/wifi.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);


    configPageRender(frame, &s, 3, now);
    snprintf(path, sizeof(path), "%s/wifi_password.ppm", argc > 1 ? argv[1] : ".");
    writePpm(path, frame);

    // Sun times for a few days as a check
    time_t days[] = { 1797261180, 1781431980, 1773820800 };
    for (int i=0; i < 3; i++) {
        int r, st;
        sunTimesUtc(days[i], sunLatitude, sunLongitude, &r, &st);
        struct tm lt;
        localtime_r(&days[i], &lt);
        printf("%02d.%02d.: sunrise %02d:%02d UTC, sunset %02d:%02d UTC, night now: %d\n",
               lt.tm_mday, lt.tm_mon + 1, r / 60, r % 60, st / 60, st % 60,
               sunIsNight(days[i], sunLatitude, sunLongitude));
    }
    return 0;
}
