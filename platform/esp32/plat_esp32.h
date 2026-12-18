/*
 *  JC-1 Mini CRT: additions of the ESP32 platform. Licence: GNU GPL v3 or later.
 */

#ifndef PLAT_ESP32_H
#define PLAT_ESP32_H

#include <stdbool.h>

/* Load settings from the SD card, apply them, set up touch and Wi-Fi.
 * Call after boardMountSd() and rtcInit(). Without a valid time from the RTC
 * (timeValid false) it waits up to 15 s for the time from the internet,
 * so Johnny starts with the right date. */
/* Loads johnny.cfg from the SD card, result: POSIX rule of the time zone */
const char *platEspLoadSettings(void);

void platEspSetup(bool timeValid);

/* true after a restart from the settings page: then start without
 * waiting and test image. Valid only once. */
bool platEspQuickBoot(void);


#endif
