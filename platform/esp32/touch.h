/*
 *  JC-1 Mini CRT: touch controller GT911 (I2C 0x14). Licence: GNU GPL v3 or later.
 */

#ifndef TOUCH_H
#define TOUCH_H

#include <stdbool.h>

bool touchInit(void);
/* 1 if pressed. Point in image coordinates 640x480 (like the display). */
int  touchRead(int *x, int *y);

#endif
