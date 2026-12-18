/*
 *  JC-1 Mini CRT: time zones to choose from (POSIX rule and place for the sun)
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef UI_ZONES_H
#define UI_ZONES_H

int         zonesCount(void);
const char *zonesName(int i);           // e.g. "Europe/Berlin"
int         zonesIndex(const char *name);   // unknown: index of "UTC"

/* Set the place of the zone for the sun (sunLatitude, sunLongitude);
 * result: POSIX rule for TZ, e.g. "CET-1CEST,M3.5.0,M10.5.0/3" */
const char *zonesApply(const char *name);

#endif
