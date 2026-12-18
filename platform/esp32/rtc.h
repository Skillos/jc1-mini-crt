/*
 *  JC-1 Mini CRT: real-time clock PCF85063. Licence: GNU GPL v3 or later.
 */

#ifndef RTC_H
#define RTC_H

#include <stdbool.h>
#include <time.h>

/* Reads the clock and sets the system time, rule is the POSIX rule of the
 * time zone. If the SD card has a file time.txt ("YYYY-MM-DD HH:MM",
 * local time), the clock is set from it and the file is renamed to
 * time_ok.txt. Returns true if a valid time is available. */
bool rtcInit(const char *rule);

/* Change the time zone (POSIX rule, e.g. from zonesApply) */
void rtcSetZone(const char *rule);

/* Sets system time and RTC to the given local time */
void rtcSetLocal(const struct tm *local);

/* Writes the current system time to the RTC (after time from the internet) */
void rtcStoreSystemTime(void);

#endif
