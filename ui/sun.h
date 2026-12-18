/*
 *  JC-1 Mini CRT: sunrise and sunset (NOAA approximation)
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef SUN_H
#define SUN_H

#include <time.h>

/* Location for the day cycle, set from the time zone (zones.c) */
extern double sunLatitude, sunLongitude;

/* Sunrise and sunset on the UTC day of t, in minutes after 0:00 UTC */
void sunTimesUtc(time_t t, double lat, double lon, int *riseMin, int *setMin);

/* 1 if the sun is below the horizon at time t */
int  sunIsNight(time_t t, double lat, double lon);

/* Night by setting: realDayCycle 1 by the sun at the place of the
 * time zone, 0 by the rule of the original (hour modulo 8 equals 0
 * or 7, as in engine/story.c) */
int  nightBySetting(int realDayCycle, time_t t);

#endif
