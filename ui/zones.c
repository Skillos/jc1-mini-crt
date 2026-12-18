/*
 *  JC-1 Mini CRT: time zones to choose from (see zones.h)
 *
 *  One big city per zone as the place for sunrise and sunset.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "zones.h"
#include "sun.h"

#include <string.h>

typedef struct { const char *name, *tz; float lat, lon; } Zone;

static const Zone zones[] = {
    { "UTC",                 "UTC0",                              51.48f,   0.00f },
    { "Europe/London",       "GMT0BST,M3.5.0/1,M10.5.0",          51.51f,  -0.13f },
    { "Europe/Dublin",       "IST-1GMT0,M10.5.0,M3.5.0/1",        53.35f,  -6.26f },
    { "Europe/Lisbon",       "WET0WEST,M3.5.0/1,M10.5.0",         38.72f,  -9.14f },
    { "Europe/Berlin",       "CET-1CEST,M3.5.0,M10.5.0/3",        51.20f,  10.40f },
    { "Europe/Amsterdam",    "CET-1CEST,M3.5.0,M10.5.0/3",        52.37f,   4.90f },
    { "Europe/Paris",        "CET-1CEST,M3.5.0,M10.5.0/3",        48.86f,   2.35f },
    { "Europe/Madrid",       "CET-1CEST,M3.5.0,M10.5.0/3",        40.42f,  -3.70f },
    { "Europe/Rome",         "CET-1CEST,M3.5.0,M10.5.0/3",        41.90f,  12.50f },
    { "Europe/Vienna",       "CET-1CEST,M3.5.0,M10.5.0/3",        48.21f,  16.37f },
    { "Europe/Zurich",       "CET-1CEST,M3.5.0,M10.5.0/3",        47.38f,   8.54f },
    { "Europe/Stockholm",    "CET-1CEST,M3.5.0,M10.5.0/3",        59.33f,  18.07f },
    { "Europe/Warsaw",       "CET-1CEST,M3.5.0,M10.5.0/3",        52.23f,  21.01f },
    { "Europe/Helsinki",     "EET-2EEST,M3.5.0/3,M10.5.0/4",      60.17f,  24.94f },
    { "Europe/Athens",       "EET-2EEST,M3.5.0/3,M10.5.0/4",      37.98f,  23.73f },
    { "Europe/Istanbul",     "<+03>-3",                           41.01f,  28.98f },
    { "Europe/Moscow",       "MSK-3",                             55.76f,  37.62f },
    { "Africa/Johannesburg", "SAST-2",                           -26.20f,  28.05f },
    { "Asia/Dubai",          "<+04>-4",                           25.20f,  55.27f },
    { "Asia/Kolkata",        "IST-5:30",                          28.61f,  77.21f },
    { "Asia/Bangkok",        "<+07>-7",                           13.76f, 100.50f },
    { "Asia/Singapore",      "<+08>-8",                            1.35f, 103.82f },
    { "Asia/Shanghai",       "CST-8",                             31.23f, 121.47f },
    { "Asia/Tokyo",          "JST-9",                             35.68f, 139.69f },
    { "Asia/Seoul",          "KST-9",                             37.57f, 126.98f },
    { "Australia/Perth",     "AWST-8",                           -31.95f, 115.86f },
    { "Australia/Brisbane",  "AEST-10",                          -27.47f, 153.03f },
    { "Australia/Adelaide",  "ACST-9:30ACDT,M10.1.0,M4.1.0/3",   -34.93f, 138.60f },
    { "Australia/Sydney",    "AEST-10AEDT,M10.1.0,M4.1.0/3",     -33.87f, 151.21f },
    { "Pacific/Auckland",    "NZST-12NZDT,M9.5.0,M4.1.0/3",      -36.85f, 174.76f },
    { "Pacific/Honolulu",    "HST10",                             21.31f,-157.86f },
    { "America/Anchorage",   "AKST9AKDT,M3.2.0,M11.1.0",          61.22f,-149.90f },
    { "America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0",            34.05f,-118.24f },
    { "America/Vancouver",   "PST8PDT,M3.2.0,M11.1.0",            49.28f,-123.12f },
    { "America/Denver",      "MST7MDT,M3.2.0,M11.1.0",            39.74f,-104.99f },
    { "America/Phoenix",     "MST7",                              33.45f,-112.07f },
    { "America/Chicago",     "CST6CDT,M3.2.0,M11.1.0",            41.88f, -87.63f },
    { "America/Mexico_City", "CST6",                              19.43f, -99.13f },
    { "America/New_York",    "EST5EDT,M3.2.0,M11.1.0",            40.71f, -74.01f },
    { "America/Toronto",     "EST5EDT,M3.2.0,M11.1.0",            43.65f, -79.38f },
    { "America/Halifax",     "AST4ADT,M3.2.0,M11.1.0",            44.65f, -63.58f },
    { "America/Sao_Paulo",   "<-03>3",                           -23.55f, -46.63f },
    { "America/Buenos_Aires","<-03>3",                           -34.60f, -58.38f },
};

#define NUM_ZONES ((int) (sizeof(zones) / sizeof(zones[0])))


int zonesCount(void)
{
    return NUM_ZONES;
}


const char *zonesName(int i)
{
    return zones[i >= 0 && i < NUM_ZONES ? i : 0].name;
}


int zonesIndex(const char *name)
{
    for (int i=0; i < NUM_ZONES; i++)
        if (strcmp(zones[i].name, name) == 0)
            return i;
    return 0;
}


const char *zonesApply(const char *name)
{
    const Zone *z = &zones[zonesIndex(name)];
    sunLatitude = z->lat;
    sunLongitude = z->lon;
    return z->tz;
}
