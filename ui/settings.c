/*
 *  JC-1 Mini CRT: load and save settings
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>



void settingsDefaults(Settings *s)
{
    s->brightness   = 100;
    s->volume       = 60;
    s->realDayCycle = 0;
    s->crt          = 0;
    settingsSetProgram(s, "johnny");
    s->wlanName[0] = s->wlanPass[0] = '\0';
    snprintf(s->zone, sizeof(s->zone), "UTC");
}


/* older German program keys from earlier johnny.cfg files */
static const char *oldPrograms[][2] = {
    { "wechsel", "rotate" }, { "kamin", "fireplace" }, { "leben", "life" },
    { "rohre", "pipes" }, { "regen", "rain" }, { "sterne", "stars" },
};

void settingsSetProgram(Settings *s, const char *key)
{
    for (unsigned i=0; i < sizeof(oldPrograms) / sizeof(oldPrograms[0]); i++)
        if (strcmp(key, oldPrograms[i][0]) == 0)
            key = oldPrograms[i][1];
    snprintf(s->program, sizeof(s->program), "%s", key);
}


void settingsClamp(Settings *s)
{
    if (s->brightness < 10)  s->brightness = 10;
    if (s->brightness > 100) s->brightness = 100;
    if (s->volume < 0)       s->volume = 0;
    if (s->volume > 100)     s->volume = 100;
    s->realDayCycle = s->realDayCycle ? 1 : 0;
    s->crt          = s->crt ? 1 : 0;
}


void settingsLoad(Settings *s, const char *path)
{
    settingsDefaults(s);

    FILE *f = fopen(path, "r");
    if (!f)
        return;

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *val = eq + 1;
        val[strcspn(val, "\r\n")] = '\0';     // spaces belong to the value

        // English keys, next to them the older German ones
        if (strcmp(line, "brightness") == 0 || strcmp(line, "helligkeit") == 0)
            s->brightness = atoi(val);
        else if (strcmp(line, "volume") == 0 || strcmp(line, "lautstaerke") == 0)
            s->volume = atoi(val);
        else if (strcmp(line, "day_cycle") == 0 || strcmp(line, "tageszyklus") == 0)
            s->realDayCycle = strncmp(val, "real", 4) == 0 || strncmp(val, "echt", 4) == 0;
        else if (strcmp(line, "crt") == 0)
            s->crt = strcmp(val, "on") == 0 || strcmp(val, "an") == 0;
        else if (strcmp(line, "program") == 0 || strcmp(line, "programm") == 0) {
            val[strcspn(val, " ")] = '\0';
            settingsSetProgram(s, val);
        }
        else if (strcmp(line, "wifi_name") == 0 || strcmp(line, "wlan_name") == 0)
            snprintf(s->wlanName, sizeof(s->wlanName), "%s", val);
        else if (strcmp(line, "wifi_password") == 0 || strcmp(line, "wlan_passwort") == 0)
            snprintf(s->wlanPass, sizeof(s->wlanPass), "%s", val);
        else if (strcmp(line, "timezone") == 0) {
            val[strcspn(val, " ")] = '\0';
            snprintf(s->zone, sizeof(s->zone), "%s", val);
        }
    }
    fclose(f);
    settingsClamp(s);
}


int settingsSave(const Settings *s, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return 0;

    fprintf(f, "brightness=%d\n", s->brightness);
    fprintf(f, "volume=%d\n", s->volume);
    fprintf(f, "day_cycle=%s\n", s->realDayCycle ? "real" : "original");
    fprintf(f, "program=%s\n", s->program);
    fprintf(f, "crt=%s\n", s->crt ? "on" : "off");
    fprintf(f, "timezone=%s\n", s->zone);
    fprintf(f, "wifi_name=%s\n", s->wlanName);
    fprintf(f, "wifi_password=%s\n", s->wlanPass);
    fclose(f);
    return 1;
}
