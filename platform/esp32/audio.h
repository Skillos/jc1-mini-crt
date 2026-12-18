/*
 *  JC-1 Mini CRT: audio over I2S (MAX98357A). Licence: GNU GPL v3 or later.
 */

#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include <stdbool.h>

bool audioInit(uint32_t sampleRate);
void audioPlay(const uint8_t *data, uint32_t length);   // 8 bit unsigned, mono
void audioSetVolume(int percent);                        // 0 to 100
void audioTestTone(void);                                // short tone for testing
const char *audioProblem(void);                          // NULL when audio is ready
#define AUDIO_RATE 11025                                 // like SAMPLE_RATE in engine/sound.c

#endif
