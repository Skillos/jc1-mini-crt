/*
 *  This file is part of 'Johnny Reborn'
 *
 *  An open-source engine for the classic
 *  'Johnny Castaway' screensaver by Sierra.
 *
 *  Copyright (C) 2019 Jeremie GUILLAUME
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#include "../platform/platform.h"
/*
 *  JC-1 Mini CRT changes (2026): WAV files are read here directly (without
 *  SDL), output goes through platform/platform.h. The original sounds
 *  are 11025 Hz, 8 bit unsigned, mono.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mytypes.h"
#include "utils.h"
#include "sound.h"
#include "../platform/platform.h"


#define NUM_OF_SOUNDS  25
#define SAMPLE_RATE    11025


struct TSound {
    uint32  length;
    uint8   *data;
};


int soundDisabled = 0;


static struct TSound sounds[NUM_OF_SOUNDS];


static uint32 readLe32(const uint8 *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32) p[3] << 24);
}


static uint16 readLe16(const uint8 *p)
{
    return p[0] | (p[1] << 8);
}


// Minimal RIFF/WAVE reader: only PCM with 8 bit unsigned, mono
static int soundLoadWav(const char *filename, struct TSound *sound)
{
    FILE *f = fopen(jcDataPath(filename), "rb");
    uint8 hdr[12], chunk[8], fmt[16];
    int fmtOk = 0;

    sound->data = NULL;
    sound->length = 0;

    if (f == NULL)
        return 0;

    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        fclose(f);
        return 0;
    }

    while (fread(chunk, 1, 8, f) == 8) {

        uint32 size = readLe32(chunk + 4);

        if (!memcmp(chunk, "fmt ", 4) && size >= 16) {
            if (fread(fmt, 1, 16, f) != 16)
                break;
            fseek(f, size - 16 + (size & 1), SEEK_CUR);
            fmtOk = (readLe16(fmt) == 1 && readLe16(fmt + 2) == 1
                     && readLe32(fmt + 4) == SAMPLE_RATE && readLe16(fmt + 14) == 8);
            if (!fmtOk)
                debugMsg("%s: unsupported WAV format", filename);
        }
        else if (!memcmp(chunk, "data", 4) && fmtOk) {
            sound->data = safe_malloc(size);
            sound->length = fread(sound->data, 1, size, f);
            break;
        }
        else {
            fseek(f, size + (size & 1), SEEK_CUR);
        }
    }

    fclose(f);
    return sound->data != NULL;
}


void soundInit()
{
    if (soundDisabled)
        return;

    for (int i=0; i < NUM_OF_SOUNDS; i++) {

        char filename[20];

        sprintf(filename, "sound%d.wav", i);

        if (!soundLoadWav(filename, &sounds[i]))
            debugMsg("soundInit() warning: can't load %s", filename);
    }

    if (!platSoundInit(SAMPLE_RATE)) {
        debugMsg("platSoundInit() error");
        soundDisabled = 1;
        return;
    }
}


void soundEnd()
{
    if (soundDisabled)
        return;

    platSoundEnd();

    for (int i=0; i < NUM_OF_SOUNDS; i++)
        if (sounds[i].data != NULL)
            free(sounds[i].data);
}


void soundPlay(int nb)
{
    if (soundDisabled)
        return;

    if (nb < 0 || NUM_OF_SOUNDS <= nb) {
        debugMsg("soundPlay(): wrong sound sample index #%d", nb);
        return;
    }

    if (sounds[nb].length)
        platSoundPlay(sounds[nb].data, sounds[nb].length);
    else
        debugMsg("Non-existent sound sample #%d", nb);
}
