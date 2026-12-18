/*
 *  JC-1 Mini CRT: ST7701S display of the ESP32-S3-Touch-LCD-2.8B
 *
 *  The init sequence comes from the Waveshare example code for this
 *  board (via the project epatel/esp32_mac). The ST7701S is configured over
 *  9-bit SPI (1 bit command/data plus 8 bits), chip select and reset are on
 *  the port expander. After that the image data runs over the RGB interface.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "lcd.h"
#include "board.h"
#include "../../ui/crt.h"

#include <string.h>
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "lcd";

static spi_device_handle_t spi = NULL;
static esp_lcd_panel_handle_t panel = NULL;
static bool flip = false;

#define CHUNK_ROWS 16
static uint16_t *chunk = NULL;          // CHUNK_ROWS panel rows, internal RAM
static uint8_t *prevFrame = NULL;       // last frame, for changed areas
static uint16_t prevPal[256];
static bool fullRedraw = true;
static bool crt = false;
static bool palStale[256];      // recompute the colour table of this entry
static uint16_t (*crtPal)[256] = NULL;  // colour table per effect level, internal RAM


/* ---------------------------------------------------------------------
 *  ST7701S over SPI
 * --------------------------------------------------------------------- */

static void stSend(int isData, uint8_t value)
{
    spi_transaction_t t = {
        .cmd = isData,
        .addr = value,
        .length = 0,
    };
    esp_err_t err = spi_device_transmit(spi, &t);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "SPI send: %s", esp_err_to_name(err));
}

/* Table: command, number of data bytes, data, delay in ms afterwards */
typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[16];
    uint16_t delayMs;
} StCmd;

static const StCmd initSeq[] = {
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x13}, 0 },
    { 0xEF, 1, {0x08}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x10}, 0 },
    { 0xC0, 2, {0x4F,0x00}, 0 },
    { 0xC1, 2, {0x10,0x02}, 0 },
    { 0xC2, 2, {0x07,0x02}, 0 },
    { 0xCC, 1, {0x10}, 0 },
    { 0xB0, 16, {0x00,0x10,0x17,0x0D,0x11,0x06,0x05,0x08,0x07,0x1F,0x04,0x11,0x0E,0x29,0x30,0x1F}, 0 },
    { 0xB1, 16, {0x00,0x0D,0x14,0x0E,0x11,0x06,0x04,0x08,0x08,0x20,0x05,0x13,0x13,0x26,0x30,0x1F}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x11}, 0 },
    { 0xB0, 1, {0x65}, 0 },
    { 0xB1, 1, {0x71}, 0 },
    { 0xB2, 1, {0x82}, 0 },
    { 0xB3, 1, {0x80}, 0 },
    { 0xB5, 1, {0x42}, 0 },
    { 0xB7, 1, {0x85}, 0 },
    { 0xB8, 1, {0x20}, 0 },
    { 0xC0, 1, {0x09}, 0 },
    { 0xC1, 1, {0x78}, 0 },
    { 0xC2, 1, {0x78}, 0 },
    { 0xD0, 1, {0x88}, 0 },
    { 0xEE, 1, {0x42}, 0 },
    { 0xE0, 3, {0x00,0x00,0x02}, 0 },
    { 0xE1, 11, {0x04,0xA0,0x06,0xA0,0x05,0xA0,0x07,0xA0,0x00,0x44,0x44}, 0 },
    { 0xE2, 12, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, 0 },
    { 0xE3, 4, {0x00,0x00,0x22,0x22}, 0 },
    { 0xE4, 2, {0x44,0x44}, 0 },
    { 0xE5, 16, {0x0C,0x90,0xA0,0xA0,0x0E,0x92,0xA0,0xA0,0x08,0x8C,0xA0,0xA0,0x0A,0x8E,0xA0,0xA0}, 0 },
    { 0xE6, 4, {0x00,0x00,0x22,0x22}, 0 },
    { 0xE7, 2, {0x44,0x44}, 0 },
    { 0xE8, 16, {0x0D,0x91,0xA0,0xA0,0x0F,0x93,0xA0,0xA0,0x09,0x8D,0xA0,0xA0,0x0B,0x8F,0xA0,0xA0}, 0 },
    { 0xEB, 7, {0x00,0x00,0xE4,0xE4,0x44,0x00,0x40}, 0 },
    { 0xED, 16, {0xFF,0xF5,0x47,0x6F,0x0B,0xA1,0xAB,0xFF,0xFF,0xBA,0x1A,0xB0,0xF6,0x74,0x5F,0xFF}, 0 },
    { 0xEF, 6, {0x08,0x08,0x08,0x40,0x3F,0x64}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x00}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x13}, 0 },
    { 0xE6, 2, {0x16,0x7C}, 0 },
    { 0xE8, 2, {0x00,0x0E}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x00}, 0 },
    { 0x11, 1, {0x00}, 200 },                       // exit sleep
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x13}, 0 },
    { 0xE8, 2, {0x00,0x0C}, 150 },
    { 0xE8, 2, {0x00,0x00}, 0 },
    { 0xFF, 5, {0x77,0x01,0x00,0x00,0x00}, 0 },
    { 0x29, 1, {0x00}, 0 },                         // display on
    { 0x35, 1, {0x00}, 0 },
    { 0x11, 1, {0x00}, 200 },
    { 0x29, 1, {0x00}, 100 },
};


static void spiSetup(void)
{
    spi_bus_config_t bus = {
        .mosi_io_num = BOARD_LCD_SPI_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = BOARD_LCD_SPI_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    spi_device_interface_config_t dev = {
        .command_bits = 1,              // 0 = command, 1 = data
        .address_bits = 8,              // the actual byte
        .mode = 0,
        .clock_speed_hz = 10 * 1000 * 1000,
        .spics_io_num = -1,             // CS via the port expander
        .queue_size = 1,
    };
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));
}


static void stInit(bool colmod16)
{
    // reset
    boardSetExio(EXIO_LCD_RESET, false);
    vTaskDelay(pdMS_TO_TICKS(10));
    boardSetExio(EXIO_LCD_RESET, true);
    vTaskDelay(pdMS_TO_TICKS(120));

    boardSetExio(EXIO_LCD_CS, false);
    vTaskDelay(pdMS_TO_TICKS(10));

    for (size_t i=0; i < sizeof(initSeq) / sizeof(initSeq[0]); i++) {
        stSend(0, initSeq[i].cmd);
        for (int j=0; j < initSeq[i].len; j++)
            stSend(1, initSeq[i].data[j]);
        if (initSeq[i].delayMs)
            vTaskDelay(pdMS_TO_TICKS(initSeq[i].delayMs));
    }

    if (colmod16) {
        stSend(0, 0x3A);                // pixel format: 16 bit RGB565
        stSend(1, 0x50);
    }

    boardSetExio(EXIO_LCD_CS, true);
}


void lcdFreeSpi(void)
{
    if (spi) {
        spi_bus_remove_device(spi);
        spi = NULL;
        spi_bus_free(SPI2_HOST);
    }
}


/* ---------------------------------------------------------------------
 *  RGB interface
 * --------------------------------------------------------------------- */

/* Variants tried when bringing up the board:
 *   1  like the Mac emulator: PLL 240 MHz, no bounce buffer, 12 MHz
 *   2  default clock, with bounce buffer (used)
 *   3  like 1, plus pixel format 16 bit by command
 *   4  like ESPHome: 16 MHz, shorter vertical porches, pixel format 16 bit
 */
static bool lcdInitVariant(int v)
{
    if (!spi)
        spiSetup();
    if (panel) {
        esp_lcd_panel_del(panel);
        panel = NULL;
    }

    stInit(v >= 3);
    ESP_LOGI(TAG, "Variant %d: ST7701S configured", v);

    esp_lcd_rgb_panel_config_t cfg = {
        .clk_src = (v == 2) ? LCD_CLK_SRC_DEFAULT : LCD_CLK_SRC_PLL240M,
        .timings = {
            .pclk_hz = (v == 4 ? 16 : 12) * 1000 * 1000,
            .h_res = LCD_PANEL_W,
            .v_res = LCD_PANEL_H,
            .hsync_pulse_width = 10,
            .hsync_back_porch = 70,
            .hsync_front_porch = 60,
            .vsync_pulse_width = 10,
            .vsync_back_porch = (v == 4) ? 20 : 40,
            .vsync_front_porch = (v == 4) ? 20 : 40,
        },
        .data_width = 16,
        .bits_per_pixel = 16,
        .num_fbs = 1,
        .bounce_buffer_size_px = (v == 2) ? 10 * LCD_PANEL_W : 0,
        .psram_trans_align = 64,
        .hsync_gpio_num = 38,
        .vsync_gpio_num = 39,
        .de_gpio_num = 40,
        .pclk_gpio_num = 41,
        .disp_gpio_num = -1,
        .data_gpio_nums = { 5, 45, 48, 47, 21, 14, 13, 12, 11, 10, 9, 46, 3, 8, 18, 17 },
        .flags.fb_in_psram = true,
    };
    esp_err_t err = esp_lcd_new_rgb_panel(&cfg, &panel);
    if (err == ESP_OK)
        err = esp_lcd_panel_reset(panel);
    if (err == ESP_OK)
        err = esp_lcd_panel_init(panel);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "RGB interface: %s", esp_err_to_name(err));
        return false;
    }
    fullRedraw = true;

    if (!chunk)
        chunk = heap_caps_malloc(CHUNK_ROWS * LCD_PANEL_W * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!prevFrame)
        prevFrame = heap_caps_malloc(640 * 480, MALLOC_CAP_SPIRAM);
    if (!chunk || !prevFrame) {
        ESP_LOGE(TAG, "no memory for frame buffer");
        return false;
    }

    ESP_LOGI(TAG, "Display ready (480x640, rotated 640x480)");
    return true;
}


/* On the board the first setup after power-on showed no image,
 * every further one did (test 2026-12-14: variant 1 black, 2 to 4 fine).
 * That is why it is set up twice. */
bool lcdInit(void)
{
    lcdInitVariant(1);
    vTaskDelay(pdMS_TO_TICKS(1000));
    return lcdInitVariant(2);
}


void lcdSetFlip(bool f)
{
    flip = f;
    fullRedraw = true;
}


bool lcdGetFlip(void)
{
    return flip;
}


void lcdSetCrt(bool on)
{
    if (on && !crtPal) {
        crtPal = heap_caps_malloc(CRT_LEVELS * 256 * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!crtPal || !crtInit()) {
            ESP_LOGE(TAG, "no memory for the CRT effect");
            on = false;
        }
    }
    if (on != crt) {
        crt = on;
        fullRedraw = true;
        // Not via a marker value in prevPal: 0xFFFF is white, then its
        // entry in crtPal stayed empty (black clouds with the CRT effect)
        for (int i=0; i < 256; i++)
            palStale[i] = true;
    }
}


static inline uint16_t rgb565(int r, int g, int b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}


void lcdFill(uint16_t color)
{
    for (int i=0; i < CHUNK_ROWS * LCD_PANEL_W; i++)
        chunk[i] = color;
    for (int y=0; y < LCD_PANEL_H; y += CHUNK_ROWS)
        esp_lcd_panel_draw_bitmap(panel, 0, y, LCD_PANEL_W, y + CHUNK_ROWS, chunk);
    fullRedraw = true;
}


/* Panel row py shows image column x, panel column px shows image row y:
 *   normal:  x = py,        y = 479 - px
 *   flip:    x = 639 - py,  y = px
 *
 * Only the rectangle x0..x1-1, y0..y1-1 can have changed since the last
 * frame of the engine. Changed rows are searched there and only the
 * affected rectangle is rotated and sent. If something else was shown
 * in between (settings page, screensavers), the whole picture counts.
 */
static bool engineChain = false;

void lcdPresentArea(const uint8_t *frame, const uint8_t palette[][3], int numColors,
                    int x0, int y0, int x1, int y1)
{
    uint16_t pal[256];
    int minX = 640, maxX = -1, minY = 480, maxY = -1;

    for (int i=0; i < numColors; i++) {
        pal[i] = rgb565(palette[i][0], palette[i][1], palette[i][2]);
        if (pal[i] != prevPal[i] || palStale[i]) {
            prevPal[i] = pal[i];
            palStale[i] = false;
            fullRedraw = true;
            if (crt)
                for (int l=0; l < CRT_LEVELS; l++) {
                    uint8_t c[3];
                    crtColor(l, palette[i], c);
                    crtPal[l][i] = rgb565(c[0], c[1], c[2]);
                }
        }
    }

    // Which image areas have changed? Copy changed rows into
    // prevFrame right away (one pass, PSRAM is the bottleneck)
    if (fullRedraw || !engineChain) {
        minX = 0; maxX = 639;
        minY = 0; maxY = 479;
        memcpy(prevFrame, frame, 640 * 480);
    }
    else {
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > 640) x1 = 640;
        if (y1 > 480) y1 = 480;
        for (int y=y0; y < y1 && x0 < x1; y++) {
            const uint8_t *a = frame + y * 640;
            uint8_t *b = prevFrame + y * 640;
            if (memcmp(a + x0, b + x0, x1 - x0) == 0)
                continue;
            int l = x0, r = x1 - 1;
            while (a[l] == b[l]) l++;
            while (a[r] == b[r]) r--;
            if (l < minX) minX = l;
            if (r > maxX) maxX = r;
            if (y < minY) minY = y;
            maxY = y;
            memcpy(b + l, a + l, (size_t) (r - l + 1));
        }
    }
    engineChain = true;

    if (maxX < 0)
        return;     // nothing changed
    fullRedraw = false;

    // Image columns minX..maxX correspond to panel rows, image rows
    // minY..maxY to panel columns pxA..pxB
    int pyStart = flip ? 639 - maxX : minX;
    int pyEnd   = flip ? 639 - minX : maxX;
    pyStart -= pyStart % CHUNK_ROWS;
    int pxA = flip ? minY : 479 - maxY;
    int pxB = flip ? maxY : 479 - minY;
    int pw = pxB - pxA + 1;     // width of a strip in chunk

    for (int py0 = pyStart; py0 <= pyEnd; py0 += CHUNK_ROWS) {
        int rows = CHUNK_ROWS;
        if (py0 + rows > LCD_PANEL_H)
            rows = LCD_PANEL_H - py0;

        // CRT effect: one level covers 4 pixels (crtMap on 4x4 blocks),
        // so only one table lookup per group. CHUNK_ROWS is a multiple of 4.
        for (int px=pxA; px <= pxB && crt; px++) {
            int y = flip ? px : 479 - px;
            const uint8_t *src = frame + y * 640;
            const uint8_t *mrow = crtMap + (y >> 2) * 160;
            uint16_t *dst = chunk + (px - pxA);
            if (!flip) {
                for (int r=0; r < rows; r += 4) {
                    int x = py0 + r;
                    const uint16_t *lut = crtPal[mrow[x >> 2]];
                    dst[(r + 0) * pw] = lut[src[x + 0]];
                    dst[(r + 1) * pw] = lut[src[x + 1]];
                    dst[(r + 2) * pw] = lut[src[x + 2]];
                    dst[(r + 3) * pw] = lut[src[x + 3]];
                }
            }
            else {
                for (int r=0; r < rows; r += 4) {
                    int x = 639 - py0 - r;
                    const uint16_t *lut = crtPal[mrow[x >> 2]];
                    dst[(r + 0) * pw] = lut[src[x - 0]];
                    dst[(r + 1) * pw] = lut[src[x - 1]];
                    dst[(r + 2) * pw] = lut[src[x - 2]];
                    dst[(r + 3) * pw] = lut[src[x - 3]];
                }
            }
            // round corners only in the top and bottom image rows
            if (crtCornerRow(y))
                for (int r=0; r < rows; r++) {
                    int x = flip ? 639 - (py0 + r) : py0 + r;
                    int k = crtCorner(x, y);
                    if (k < 2)
                        dst[r * pw] = k ? crtPal[CRT_LEVELS - 1][src[x]] : 0;
                }
        }
        for (int px=pxA; px <= pxB && !crt; px++) {
            uint16_t *dst = chunk + (px - pxA);
            if (!flip) {
                const uint8_t *src = frame + (479 - px) * 640 + py0;
                for (int r=0; r < rows; r++)
                    dst[r * pw] = pal[src[r]];
            }
            else {
                const uint8_t *src = frame + px * 640 + (639 - py0);
                for (int r=0; r < rows; r++)
                    dst[r * pw] = pal[*(src - r)];
            }
        }

        esp_lcd_panel_draw_bitmap(panel, pxA, py0, pxB + 1, py0 + rows, chunk);
    }
}


// For the settings page and screensavers: always check the whole picture
void lcdPresent(const uint8_t *frame, const uint8_t palette[][3], int numColors)
{
    engineChain = false;
    lcdPresentArea(frame, palette, numColors, 0, 0, 640, 480);
    engineChain = false;
}
