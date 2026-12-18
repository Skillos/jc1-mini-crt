/*
 *  JC-1 Mini CRT: platform ESP32-S3-Touch-LCD-2.8B (implementation of platform.h)
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "../platform.h"
#include "plat_esp32.h"
#include "board.h"
#include "lcd.h"
#include "audio.h"
#include "rtc.h"
#include "touch.h"
#include "wifi.h"
#include "web.h"
#include "../../ui/configpage.h"
#include "../../ui/screens.h"
#include "../../ui/settings.h"
#include "../../ui/sun.h"
#include "../../ui/zones.h"
#include "../../engine/config.h"

#include <string.h>
#include <time.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#define SETTINGS_PATH "/sd/johnny.cfg"

static const char *TAG = "plat";
static Settings settings;
static int touchOk = 0;
static uint32_t lastPoll = 0;
static int shownNight = -1;     // day (0) or night (1) of the running scene sequence

/* Survives a software restart: then start without waiting and test image */
#define QUICK_BOOT_MAGIC 0x4A43524Fu
static RTC_NOINIT_ATTR uint32_t quickBoot;



bool platEspQuickBoot(void)
{
    bool sw = esp_reset_reason() == ESP_RST_SW;
    bool quick = (quickBoot == QUICK_BOOT_MAGIC) && sw;
    quickBoot = 0;
    return quick;
}


static void quickRestart(void)
{
    lcdFill(0);
    quickBoot = QUICK_BOOT_MAGIC;
    esp_restart();
}


/* Day or night by the selected rule (original: hour modulo 8
 * equals 0 or 7, as in engine/story.c) */
static int nightNow(void)
{
    return nightBySetting(settings.realDayCycle, time(NULL));
}


static void applySettings(const Settings *s)
{
    rtcSetZone(zonesApply(s->zone));
    boardBacklight(s->brightness);
    audioSetVolume(s->volume);
    lcdSetCrt(s->crt);
}


const char *platEspLoadSettings(void)
{
    settingsLoad(&settings, SETTINGS_PATH);
    return zonesApply(settings.zone);
}


void platEspSetup(bool timeValid)
{
    applySettings(&settings);
    touchOk = touchInit();
    wifiInit(settings.wlanName, settings.wlanPass);
    webStart(&settings);
    if (!timeValid && settings.wlanName[0])
        ESP_LOGI(TAG, "Time from the internet: %s", wifiWaitForTime(15000) ? "yes" : "not received");
    ESP_LOGI(TAG, "Settings: brightness %d %%, volume %d %%, day cycle %s, program %s",
             settings.brightness, settings.volume, settings.realDayCycle ? "real" : "original",
             settings.program);
}


/* Connection to the settings page */
static int uiTouch(int *x, int *y)  { return touchOk ? touchRead(x, y) : 0; }
static void uiPresent(const uint8_t *f, const uint8_t p[][3], int n) { lcdPresent(f, p, n); }
static void uiDelay(uint32_t ms)    { vTaskDelay(pdMS_TO_TICKS(ms)); }
static uint32_t uiTicks(void)       { return (uint32_t) (esp_timer_get_time() / 1000); }
static void uiSetTime(const struct tm *local) { rtcSetLocal(local); }
static void uiApply(const Settings *s) { applySettings(s); }


static int uiIsNight(void)          { return nightNow(); }


static void configClosed(int changed)
{
    if (!settingsSave(&settings, SETTINGS_PATH))
        ESP_LOGE(TAG, "Settings not saved");
    ESP_LOGI(TAG, "Settings page closed, program %s", settings.program);

    // The engine checks day and night only at the start of a scene sequence. If
    // something changed and Johnny is showing, restart quickly so it
    // shows at once.
    if (screensJohnnyActive(&settings)
        && (changed || (shownNight >= 0 && nightNow() != shownNight))) {
        ESP_LOGI(TAG, "Clock or day/night changed, restarting");
        quickRestart();
    }
}


int platNightOverride(void)
{
    shownNight = nightNow();
    return settings.realDayCycle ? shownNight : -1;
}


void platInit(int windowed)
{
    (void) windowed;    // hardware is already set up in app_main()
}


void platEnd(void)
{
}


uint32_t platTicks(void)
{
    return (uint32_t) (esp_timer_get_time() / 1000);
}


void platDelay(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms) ? pdMS_TO_TICKS(ms) : 1);
}



static const UiHost host = { uiTouch, uiPresent, uiDelay, uiTicks, uiSetTime, uiApply, uiIsNight,
                             wifiScan, wifiConnect, wifiStatus, wifiAddress, webApply,
                             audioTestTone, cfgStoryDay, cfgStoryReset,
                           };




/* Screensavers and settings page (long press) */
int platPollEvents(void)
{
    uint32_t now = platTicks();
    if (now - lastPoll < 40)
        return PLAT_EV_NONE;
    lastPoll = now;
    return screensPoll(&host, &settings, configClosed) ? PLAT_EV_REFRESH : PLAT_EV_NONE;
}


void platPresent(const uint8_t *frame, const uint8_t palette[][3])
{
    lcdPresentArea(frame, palette, PLAT_NUM_COLORS, 0, 0, 640, 480);
}


void platPresentArea(const uint8_t *frame, const uint8_t palette[][3],
                     int x0, int y0, int x1, int y1)
{
    lcdPresentArea(frame, palette, PLAT_NUM_COLORS, x0, y0, x1, y1);
}


void platToggleFullScreen(void)
{
}


int platSoundInit(uint32_t sampleRate)
{
    return audioInit(sampleRate);
}


void platSoundPlay(const uint8_t *data, uint32_t length)
{
    audioPlay(data, length);
}


void platSoundEnd(void)
{
}


int platIsVirtualTime(void)
{
    return 0;
}
