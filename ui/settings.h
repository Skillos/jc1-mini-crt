/*
 *  JC-1 Mini CRT: settings (brightness, volume, day cycle, Wi-Fi)
 *
 *  Stored as a text file with lines "key=value", on the board
 *  as /sd/johnny.cfg.
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>


typedef struct {
    int brightness;     // 10 to 100 percent
    int volume;         // 0 to 100 percent
    int realDayCycle;   // 0: day and night as in the original, 1: by the sun
    char program[16];   // program, key from screens.c (e.g. "johnny")
    int crt;            // CRT effect: 0 off, 1 on
    char wlanName[33];  // Wi-Fi for the time from the internet, empty = off
    char wlanPass[64];
    char zone[32];      // time zone from zones.c, e.g. "Europe/Berlin"

} Settings;

void settingsDefaults(Settings *s);
void settingsLoad(Settings *s, const char *path);   // missing file: defaults
int  settingsSave(const Settings *s, const char *path);
void settingsClamp(Settings *s);
void settingsSetProgram(Settings *s, const char *key);


#endif
