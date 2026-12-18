/*
 *  JC-1 Mini CRT: sunrise and sunset
 *
 *  Formulas from "General Solar Position Calculations" by NOAA
 *  (equation of time and declination as a Fourier series, horizon with
 *  refraction at 90.833 degrees). Accuracy about one minute.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "sun.h"
#include "compat.h"

#include <math.h>

double sunLatitude = 51.48, sunLongitude = 0.0;     // UTC: Greenwich

#define DEG (M_PI / 180.0)


void sunTimesUtc(time_t t, double lat, double lon, int *riseMin, int *setMin)
{
    struct tm utc;
    gmtime_r(&t, &utc);

    double g = 2.0 * M_PI / 365.0 * utc.tm_yday;     // noon of the day
    double eqtime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g)
                              - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
    double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g)
                  - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g)
                  - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);

    double c = cos(90.833 * DEG) / (cos(lat * DEG) * cos(decl)) - tan(lat * DEG) * tan(decl);
    if (c > 1.0)  c = 1.0;      // polar night
    if (c < -1.0) c = -1.0;     // midnight sun
    double ha = acos(c) / DEG;

    *riseMin = (int) lround(720.0 - 4.0 * (lon + ha) - eqtime);
    *setMin  = (int) lround(720.0 - 4.0 * (lon - ha) - eqtime);
}


int sunIsNight(time_t t, double lat, double lon)
{
    int rise, set;
    sunTimesUtc(t, lat, lon, &rise, &set);

    struct tm utc;
    gmtime_r(&t, &utc);
    int now = utc.tm_hour * 60 + utc.tm_min;

    return now < rise || now >= set;
}


int nightBySetting(int realDayCycle, time_t t)
{
    if (realDayCycle)
        return sunIsNight(t, sunLatitude, sunLongitude);
    struct tm lt;
    localtime_r(&t, &lt);
    int h = lt.tm_hour % 8;
    return h == 0 || h == 7;
}
