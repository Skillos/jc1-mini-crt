/*
 *  JC-1 Mini CRT: firmware for the ESP32-S3-Touch-LCD-2.8B
 *
 *  Sequence: set up board and display, test image, mount the SD card,
 *  read the clock, Wi-Fi (time from the internet), then start the engine (jc_reborn) in its own task.
 *
 *  Errors shown on the display:
 *    backlight blinking  display cannot be set up
 *    red     SD card not readable
 *    orange  RESOURCE.MAP or RESOURCE.001 missing on the card
 *    purple  engine cannot be started (memory)
 *
 *  Licence: GNU GPL v3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"

#include "board.h"
#include "lcd.h"
#include "rtc.h"
#include "audio.h"
#include "plat_esp32.h"
#include "mytypes.h"
#include "utils.h"

static const char *TAG = "johnny";

int jc_main(int argc, char **argv);     // main() from engine/jc_reborn.c

#define RGB565(r, g, b) ((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))


/* Test image in 640x480 format: white border, top left red, top right
 * green, bottom left blue. Shows at once whether the rotation is right. */
static void showTestImage(void)
{
    static const uint8_t pal[5][3] = {
        {0, 0, 0}, {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}
    };
    uint8_t *f = heap_caps_malloc(640 * 480, MALLOC_CAP_SPIRAM);
    if (!f)
        return;

    for (int y=0; y < 480; y++)
        for (int x=0; x < 640; x++) {
            uint8_t c = 0;
            if (x < 6 || y < 6 || x >= 634 || y >= 474)  c = 4;
            else if (x < 140 && y < 140)                 c = 1;
            else if (x >= 500 && y < 140)                c = 2;
            else if (x < 140 && y >= 340)                c = 3;
            f[y * 640 + x] = c;
        }

    lcdPresent(f, pal, 5);
    free(f);
}


static bool fileExists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}


static void haltWithColor(uint16_t color, const char *msg)
{
    ESP_LOGE(TAG, "%s", msg);
    lcdFill(color);
    while (1)
        vTaskDelay(pdMS_TO_TICKS(1000));
}




static void engineTask(void *arg)
{
    char *argv[] = { "johnny", NULL };
    jc_main(1, argv);
    ESP_LOGW(TAG, "Engine stopped");
    while (1)       // a task with its stack in PSRAM must not delete itself
        vTaskDelay(pdMS_TO_TICKS(1000));
}


void app_main(void)
{
    // Restart from the settings page: without waiting and test image
    bool quick = platEspQuickBoot();

    // Wait a moment so a terminal on the USB port sees the start
    if (!quick)
        vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "JC-1 Mini CRT starting%s", quick ? " (quick)" : "");
    ESP_LOGI(TAG, "PSRAM free: %u KB",
             (unsigned) (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));

    boardInit();
    if (!quick) {
        boardBacklight(100);    // on at once: if the display lights up, the firmware is running
        ESP_LOGI(TAG, "Backlight on");
    }

    if (!lcdInit()) {
        // Display cannot be set up: backlight blinks slowly
        ESP_LOGE(TAG, "Display error, backlight blinking");
        while (1) {
            boardBacklight(0);
            vTaskDelay(pdMS_TO_TICKS(700));
            boardBacklight(100);
            vTaskDelay(pdMS_TO_TICKS(700));
        }
    }
    if (quick) {
        lcdFill(0);
        boardBacklight(100);
    }
    else {
        showTestImage();
        ESP_LOGI(TAG, "Test image shown");
        vTaskDelay(pdMS_TO_TICKS(2000));
    }

    lcdFreeSpi();       // GPIO1/2 belong to the SD card from now on

    if (!boardMountSd())
        haltWithColor(RGB565(200, 0, 0), "SD card missing or not FAT32");

    if (!fileExists("/sd/RESOURCE.MAP") || !fileExists("/sd/RESOURCE.001"))
        haltWithColor(RGB565(255, 140, 0), "RESOURCE.MAP or RESOURCE.001 missing on the SD card");

    // Set up audio before Wi-Fi: both need internal memory, and
    // an audio failure would otherwise go unnoticed
    audioInit(AUDIO_RATE);

    // Settings first: the time zone also applies to time.txt
    bool timeValid = rtcInit(platEspLoadSettings());
    if (!timeValid)
        ESP_LOGW(TAG, "No valid time from the RTC. Set it via Wi-Fi, the settings page or time.txt.");

    platEspSetup(timeValid);    // Settings, touch, Wi-Fi (waits if there is no valid time)

    // Engine: data and story state (.jc_reborn) are on the SD card
    jcDataDir = "/sd";
    setenv("HOME", "/sd", 1);

    ESP_LOGI(TAG, "Free memory: internal %u KB, PSRAM %u KB",
             (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned) (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));

    // Engine stack in PSRAM: internal memory is needed for audio, display
    // and Wi-Fi. The engine never writes to flash, which is the
    // condition for a stack in PSRAM.
    TaskFunction_t task = engineTask;
    if (xTaskCreatePinnedToCoreWithCaps(task, "engine",
                                        64 * 1024, NULL, 4, NULL, 1,
                                        MALLOC_CAP_SPIRAM) != pdPASS)
        haltWithColor(RGB565(200, 0, 200), "engine task not started");
    ESP_LOGI(TAG, "Internal free after start: %u KB",
             (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
}
