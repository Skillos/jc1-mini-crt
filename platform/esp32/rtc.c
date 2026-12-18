/*
 *  JC-1 Mini CRT: real-time clock PCF85063 (I2C 0x51)
 *
 *  The clock runs in UTC, the time zone from the settings is set via TZ
 *  (rtcSetZone). So day and hour are right for holidays and night.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "rtc.h"
#include "board.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include "esp_log.h"

static const char *TAG = "rtc";
static i2c_master_dev_handle_t dev = NULL;
static char zoneRule[48] = "UTC0";     // POSIX rule of the time zone

#define REG_SECONDS 0x04


static int bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t bin2bcd(int v)  { return ((v / 10) << 4) | (v % 10); }


static bool rtcRead(struct tm *t)
{
    uint8_t reg = REG_SECONDS, r[7];

    if (i2c_master_transmit_receive(dev, &reg, 1, r, 7, 100) != ESP_OK) {
        ESP_LOGE(TAG, "PCF85063 not reachable");
        return false;
    }

    if (r[0] & 0x80) {
        ESP_LOGW(TAG, "Clock lost power, time invalid");
        return false;
    }

    memset(t, 0, sizeof(*t));
    t->tm_sec  = bcd2bin(r[0] & 0x7F);
    t->tm_min  = bcd2bin(r[1] & 0x7F);
    t->tm_hour = bcd2bin(r[2] & 0x3F);
    t->tm_mday = bcd2bin(r[3] & 0x3F);
    t->tm_mon  = bcd2bin(r[5] & 0x1F) - 1;
    t->tm_year = bcd2bin(r[6]) + 100;
    return true;
}


static void rtcWrite(const struct tm *t)
{
    uint8_t buf[8] = {
        REG_SECONDS,
        bin2bcd(t->tm_sec),             // also clears the OS bit
        bin2bcd(t->tm_min),
        bin2bcd(t->tm_hour),
        bin2bcd(t->tm_mday),
        (uint8_t) t->tm_wday,
        bin2bcd(t->tm_mon + 1),
        bin2bcd(t->tm_year - 100),
    };
    if (i2c_master_transmit(dev, buf, sizeof(buf), 100) != ESP_OK)
        ESP_LOGE(TAG, "Setting the clock failed");
}


/* Reads time.txt (formerly zeit.txt). Windows often hides extensions,
 * so time.txt.txt is accepted too. A UTF-8 BOM or leading spaces do not
 * matter. */
static bool setFromFile(void)
{
    static const char *names[] = { "/sd/time.txt", "/sd/time.txt.txt",
                                   "/sd/zeit.txt", "/sd/zeit.txt.txt" };
    const char *name = NULL;
    FILE *f = NULL;
    for (int i=0; i < 4 && !f; i++) {
        f = fopen(names[i], "r");
        name = names[i];
    }
    if (!f) {
        ESP_LOGI(TAG, "no time.txt on the SD card");
        return false;
    }

    char line[64] = "";
    fgets(line, sizeof(line), f);
    fclose(f);

    char *p = line;
    while (*p && (*p < '0' || *p > '9'))
        p++;

    struct tm local = {0};
    if (sscanf(p, "%d-%d-%d %d:%d", &local.tm_year, &local.tm_mon, &local.tm_mday,
               &local.tm_hour, &local.tm_min) != 5 || local.tm_year < 2020) {
        ESP_LOGE(TAG, "%s: expected \"YYYY-MM-DD HH:MM\", read \"%s\"", name, line);
        return false;
    }

    local.tm_year -= 1900;
    local.tm_mon -= 1;
    rtcSetLocal(&local);

    remove("/sd/time_ok.txt");
    rename(name, "/sd/time_ok.txt");
    ESP_LOGI(TAG, "Clock set from %s: %04d-%02d-%02d %02d:%02d", name,
             local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min);
    return true;
}


void rtcSetLocal(const struct tm *local)
{
    struct tm t = *local;
    t.tm_isdst = -1;
    time_t now = mktime(&t);                // local time -> UTC
    struct timeval tv = { .tv_sec = now };
    settimeofday(&tv, NULL);

    struct tm utc;
    gmtime_r(&now, &utc);
    if (dev)
        rtcWrite(&utc);
    ESP_LOGI(TAG, "Clock set: %04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1,
             t.tm_mday, t.tm_hour, t.tm_min);
}


void rtcStoreSystemTime(void)
{
    time_t now = time(NULL);
    struct tm utc;
    gmtime_r(&now, &utc);
    if (dev)
        rtcWrite(&utc);
}


/* Without a valid time the clock would be at 1 Jan 1970, which is New Year
 * for the engine. Noon on a day without a holiday is more neutral. The RTC
 * stays unset. */
static void setNeutralTime(void)
{
    struct tm local = { .tm_year = 2026 - 1900, .tm_mon = 5, .tm_mday = 15,
                        .tm_hour = 12, .tm_isdst = -1 };
    struct timeval tv = { .tv_sec = mktime(&local) };
    settimeofday(&tv, NULL);
    ESP_LOGW(TAG, "No valid time, using 15 June 12:00");
}


void rtcSetZone(const char *rule)
{
    snprintf(zoneRule, sizeof(zoneRule), "%s", rule);
    setenv("TZ", zoneRule, 1);
    tzset();
}


bool rtcInit(const char *rule)
{
    rtcSetZone(rule);

    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x51,
        .scl_speed_hz = 400000,
    };
    if (i2c_master_bus_add_device(boardI2c, &cfg, &dev) != ESP_OK) {
        setNeutralTime();
        return false;
    }

    if (setFromFile())
        return true;

    struct tm utc;
    if (!rtcRead(&utc) || utc.tm_year < 120) {
        setNeutralTime();
        return false;
    }

    // newlib has no timegm: convert with TZ=UTC
    setenv("TZ", "UTC0", 1);
    tzset();
    time_t now = mktime(&utc);
    setenv("TZ", zoneRule, 1);
    tzset();

    struct timeval tv = { .tv_sec = now };
    settimeofday(&tv, NULL);

    struct tm local;
    localtime_r(&now, &local);
    ESP_LOGI(TAG, "Time: %04d-%02d-%02d %02d:%02d", local.tm_year + 1900, local.tm_mon + 1,
             local.tm_mday, local.tm_hour, local.tm_min);
    return true;
}
