/*
 *  JC-1 Mini CRT: ST7701S display (480x640, RGB 16 bit), image rotated as 640x480
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef LCD_H
#define LCD_H

#include <stdint.h>
#include <stdbool.h>

#define LCD_PANEL_W  480
#define LCD_PANEL_H  640

bool lcdInit(void);              // after boardInit(), false on error
void lcdFreeSpi(void);           // releases GPIO1/2 for the SD card
void lcdFill(uint16_t rgb565);   // whole screen in one colour

/* Sets the rotation: false = top edge of the image at the ribbon cable end
 * like the Mac emulator (90 degrees clockwise), true = rotated by
 * 180 degrees. */
void lcdSetFlip(bool flip);
bool lcdGetFlip(void);

/* Shows a 640x480 image of 8-bit colour indices. Only changed areas
 * are transferred. */
/* CRT effect (darker edges, round corners) on or off */
void lcdSetCrt(bool on);

void lcdPresent(const uint8_t *frame, const uint8_t palette[][3], int numColors);

/* Like lcdPresent, for the engine: only within rectangle x0..x1-1, y0..y1-1
 * can the picture have changed since its last frame. */
void lcdPresentArea(const uint8_t *frame, const uint8_t palette[][3], int numColors,
                    int x0, int y0, int x1, int y1);

#endif
