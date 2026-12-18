/*
 *  JC-1 Mini CRT: hardware of the Waveshare ESP32-S3-Touch-LCD-2.8B
 *
 *  Pinout: see README.md. Licence: GNU GPL v3 or later.
 */

#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c_master.h"

/* I2C bus (port expander, RTC, touch) */
#define BOARD_I2C_SDA       15
#define BOARD_I2C_SCL       7

/* Port expander TCA9554, outputs EXIO1 to EXIO8 */
#define EXIO_LCD_RESET      1
#define EXIO_TOUCH_RESET    2
#define EXIO_LCD_CS         3
#define EXIO_SD_DAT3        4
#define EXIO_BUZZER         8

/* Display */
#define BOARD_LCD_BACKLIGHT 6
#define BOARD_LCD_SPI_MOSI  1
#define BOARD_LCD_SPI_CLK   2

/* microSD (SDMMC, 1 bit), shares GPIO1 and GPIO2 with the display SPI */
#define BOARD_SD_CMD        1
#define BOARD_SD_CLK        2
#define BOARD_SD_D0         42

/* Audio: MAX98357A */
#define BOARD_I2S_BCLK      16
#define BOARD_I2S_WS        43
#define BOARD_I2S_DOUT      44

extern i2c_master_bus_handle_t boardI2c;

void boardInit(void);                    // I2C, port expander, buzzer off
void boardSetExio(int pin, bool high);
void boardBacklight(int percent);        // 0 to 100
bool boardMountSd(void);                 // call after lcdInit()

#endif
