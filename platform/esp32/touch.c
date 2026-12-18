/*
 *  JC-1 Mini CRT: touch controller GT911
 *
 *  At address 0x14 on the I2C bus, reset on EXIO2 of the port expander
 *  (stays high from the start). The interrupt line is not connected on the
 *  board, so it is polled. Registers are 16 bits wide.
 *
 *  The coordinates come in panel orientation (480x640) and are rotated like
 *  the image in lcd.c: image x = panel y, image y = 479 - panel x.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "touch.h"
#include "board.h"
#include "lcd.h"

#include "esp_log.h"

static const char *TAG = "touch";
static i2c_master_dev_handle_t dev = NULL;
static int lastDown = 0, lastX = 0, lastY = 0;

#define REG_CONFIG  0x8048      // x max (2 bytes), y max (2 bytes)
#define REG_STATUS  0x814E
#define REG_POINT1  0x8150


static bool readReg(uint16_t reg, uint8_t *buf, size_t len)
{
    uint8_t r[2] = { reg >> 8, reg & 0xFF };
    return i2c_master_transmit_receive(dev, r, 2, buf, len, 50) == ESP_OK;
}


static void writeReg8(uint16_t reg, uint8_t value)
{
    uint8_t b[3] = { reg >> 8, reg & 0xFF, value };
    i2c_master_transmit(dev, b, 3, 50);
}


bool touchInit(void)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x14,
        .scl_speed_hz = 400000,
    };
    if (i2c_master_bus_add_device(boardI2c, &cfg, &dev) != ESP_OK)
        return false;

    uint8_t c[4];
    if (!readReg(REG_CONFIG, c, 4)) {
        ESP_LOGE(TAG, "GT911 does not respond");
        return false;
    }
    ESP_LOGI(TAG, "GT911 ready, resolution %dx%d", c[0] | (c[1] << 8), c[2] | (c[3] << 8));
    return true;
}


int touchRead(int *x, int *y)
{
    uint8_t status;
    if (dev && readReg(REG_STATUS, &status, 1) && (status & 0x80)) {
        int points = status & 0x0F;
        uint8_t p[4];
        if (points > 0 && readReg(REG_POINT1, p, 4)) {
            int px = p[0] | (p[1] << 8);
            int py = p[2] | (p[3] << 8);
            if (!lastDown)
                ESP_LOGI(TAG, "Touch at panel %d/%d", px, py);
            lastX = py;
            lastY = (LCD_PANEL_W - 1) - px;
            if (lcdGetFlip()) {
                lastX = (LCD_PANEL_H - 1) - py;
                lastY = px;
            }
            lastDown = 1;
        }
        else
            lastDown = 0;
        writeReg8(REG_STATUS, 0);       // data read
    }
    // without new data the last state applies

    *x = lastX;
    *y = lastY;
    return lastDown;
}
