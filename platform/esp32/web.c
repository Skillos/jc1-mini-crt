/*
 *  JC-1 Mini CRT: web page for control in the home network
 *
 *  GET  /            the page (web_page.html, embedded in the firmware)
 *  GET  /api/status  current state as JSON
 *  POST /api/set     changes, form fields as in johnny.cfg:
 *                    program, brightness, volume, day_cycle, crt, timezone,
 *                    time (seconds since 1970, from the PC), test_tone=1,
 *                    story_reset=1 (story from day 1)
 *
 *  The web server runs in its own task. Changes are only queued
 *  and applied by the engine task in webApply(), at the same point as
 *  the settings page on the display. No password, home network only.
 *  Wi-Fi credentials are never sent out.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "web.h"
#include "wifi.h"
#include "rtc.h"
#include "audio.h"
#include "../../ui/screens.h"
#include "../../ui/sun.h"
#include "../../ui/zones.h"
#include "../../engine/config.h"
#include "../../engine/mytypes.h"
#include "../../engine/events.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "web";

extern const char pageStart[] asm("_binary_web_page_html_start");

enum { P_PROGRAM = 1, P_BRIGHT = 2, P_VOLUME = 4, P_CYCLE = 8, P_TIME = 16, P_TEST = 32, P_SIMP = 64, P_CRT = 128, P_ZONE = 256, P_STORY = 512 };

static SemaphoreHandle_t lock;
static Settings shown;          // state for the web page
static Settings pending;        // queued changes
static int pendingFlags = 0;
static int shownStory = 0;              // story day for the web page, 0 = not read yet
static uint32_t storyReadAt = 0;
static EvSpeed speedLast, speedShown;   // Johnny's speed: totals 30 s ago, values of the last 30 s
static uint32_t speedAt = 0;
static time_t pendingTime;



int webApply(Settings *s)
{
    if (!lock)
        return 0;

    xSemaphoreTake(lock, portMAX_DELAY);
    int flags = pendingFlags;
    pendingFlags = 0;
    if (flags & P_PROGRAM) settingsSetProgram(s, pending.program);
    if (flags & P_BRIGHT)  s->brightness = pending.brightness;
    if (flags & P_VOLUME)  s->volume = pending.volume;
    if (flags & P_CYCLE)   s->realDayCycle = pending.realDayCycle;
    if (flags & P_CRT)     s->crt = pending.crt;
    if (flags & P_ZONE)    snprintf(s->zone, sizeof(s->zone), "%s", pending.zone);
    time_t t = pendingTime;
    xSemaphoreGive(lock);

    if (flags & P_TEST) {
        flags &= ~P_TEST;                   // no setting, nothing to save
        audioSetVolume(s->volume);
        audioTestTone();
    }
    // read the story file only in the engine task (HOME is set there),
    // at most every 10 s: the day only changes at the start of a scene sequence
    uint32_t ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
    int storyReset = flags & P_STORY;
    if (storyReset) {
        flags &= ~P_STORY;                  // no setting, nothing to save
        cfgStoryReset();
        shownStory = 0;
    }
    // Johnny's speed every 30 s: difference to the last totals, also to the log
    if (ms - speedAt > 30000) {
        EvSpeed now, d;
        eventsSpeed(&now);
        d.frames = now.frames - speedLast.frames;
        d.late = now.late - speedLast.late;
        d.wantedMs = now.wantedMs - speedLast.wantedMs;
        d.actualMs = now.actualMs - speedLast.actualMs;
        d.workMs = now.workMs - speedLast.workMs;
        d.parts = now.parts - speedLast.parts;
        d.composeMs = now.composeMs - speedLast.composeMs;
        d.presentMs = now.presentMs - speedLast.presentMs;
        if (d.frames && d.actualMs && d.parts)
            ESP_LOGI(TAG, "Johnny speed %u %%, %u of %u frames late, work %u ms per frame "
                     "(layers %u, display %u)",
                     (unsigned) (100 * d.wantedMs / d.actualMs), (unsigned) d.late,
                     (unsigned) d.frames, (unsigned) (d.workMs / d.frames),
                     (unsigned) (d.composeMs / d.parts), (unsigned) (d.presentMs / d.parts));
        xSemaphoreTake(lock, portMAX_DELAY);
        speedShown = d;
        xSemaphoreGive(lock);
        speedLast = now;
        speedAt = ms;
    }
    if (!shownStory || ms - storyReadAt > 10000) {
        int d = cfgStoryDay();
        xSemaphoreTake(lock, portMAX_DELAY);
        shownStory = d;
        xSemaphoreGive(lock);
        storyReadAt = ms;
    }
    if (flags & P_TIME) {
        struct tm lt;
        localtime_r(&t, &lt);
        rtcSetLocal(&lt);
    }
    if (flags)
        settingsClamp(s);

    xSemaphoreTake(lock, portMAX_DELAY);
    shown = *s;
    xSemaphoreGive(lock);

    // new time zone or story like a new time: restart so day and
    // night are right and island and raft match the new story day
    if (storyReset)
        return 2;
    return !flags ? 0 : (flags & (P_TIME | P_ZONE)) ? 2 : 1;
}


static esp_err_t getPage(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, pageStart);
}


/* append text as a JSON string */
static void jsonStr(char *buf, size_t size, const char *text)
{
    size_t n = strlen(buf);
    if (n + 2 >= size)
        return;
    buf[n++] = '"';
    for (const char *p = text; *p && n + 8 < size; p++) {
        unsigned char c = (unsigned char) *p;
        if (c == '"' || c == '\\')
            n += snprintf(buf + n, size - n, "\\%c", c);
        else if (c < 0x20)
            n += snprintf(buf + n, size - n, "\\u%04x", c);
        else
            buf[n++] = (char) c;
    }
    buf[n++] = '"';
    buf[n] = '\0';
}


#define CAT(...) snprintf(buf + strlen(buf), SIZE - strlen(buf), __VA_ARGS__)
#define SIZE 4096

static esp_err_t getStatus(httpd_req_t *req)
{
    char *buf = heap_caps_malloc(SIZE, MALLOC_CAP_SPIRAM);
    if (!buf)
        return httpd_resp_send_500(req);

    xSemaphoreTake(lock, portMAX_DELAY);
    Settings s = shown;
    int story = shownStory;
    EvSpeed sp = speedShown;
    xSemaphoreGive(lock);

    char wifi[48];
    wifiStatus(wifi, sizeof(wifi));
    time_t now = time(NULL);

    buf[0] = '\0';
    CAT("{\"program\":");
    jsonStr(buf, SIZE, s.program);
    CAT(",\"programs\":[");
    for (int i=0; i < screensCount(); i++) {
        CAT(i ? ",{\"key\":" : "{\"key\":");
        jsonStr(buf, SIZE, screensKey(i));
        CAT(",\"name\":");
        jsonStr(buf, SIZE, screensName(i));
        CAT("}");
    }
    CAT("],\"brightness\":%d,\"volume\":%d,\"day_cycle\":\"%s\"",
        s.brightness, s.volume, s.realDayCycle ? "real" : "original");
    CAT(",\"crt\":\"%s\",\"timezone\":", s.crt ? "on" : "off");
    jsonStr(buf, SIZE, s.zone);
    CAT(",\"timezones\":[");
    for (int i=0; i < zonesCount(); i++) {
        if (i)
            CAT(",");
        jsonStr(buf, SIZE, zonesName(i));
    }
    CAT("]");
    const char *audio = audioProblem();
    CAT(",\"audio\":");
    jsonStr(buf, SIZE, audio ? audio : "ready");
    CAT(",\"memory\":%u,\"psram\":%u,\"psramblock\":%u",
        (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        (unsigned) heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
        (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    CAT(",\"story_day\":%d", story);
    // speed in per mille, -1 without Johnny in the last 30 s
    CAT(",\"speed\":%d,\"frames\":%u,\"late\":%u,\"work\":%u,\"compose\":%u,\"display\":%u",
        sp.frames && sp.actualMs ? (int) (1000ull * sp.wantedMs / sp.actualMs) : -1,
        (unsigned) sp.frames, (unsigned) sp.late,
        sp.frames ? (unsigned) (sp.workMs / sp.frames) : 0,
        sp.parts ? (unsigned) (sp.composeMs / sp.parts) : 0,
        sp.parts ? (unsigned) (sp.presentMs / sp.parts) : 0);
    CAT(",\"night\":%d,\"time\":%lld,\"wifi\":",
        nightBySetting(s.realDayCycle, now), (long long) now);
    jsonStr(buf, SIZE, wifi);
    CAT("}");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, buf);
    free(buf);
    return err;
}




static esp_err_t postSet(httpd_req_t *req)
{
    char body[512], val[200];
    int len = req->content_len < (int) sizeof(body) - 1 ? req->content_len : (int) sizeof(body) - 1;
    int got = 0;
    while (got < len) {
        int r = httpd_req_recv(req, body + got, len - got);
        if (r <= 0)
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "incomplete");
        got += r;
    }
    body[got] = '\0';

    xSemaphoreTake(lock, portMAX_DELAY);
    if (httpd_query_key_value(body, "program", val, sizeof(val)) == ESP_OK) {
        settingsSetProgram(&pending, screensKey(screensIndex(val)));
        pendingFlags |= P_PROGRAM;
    }
    if (httpd_query_key_value(body, "brightness", val, sizeof(val)) == ESP_OK) {
        pending.brightness = atoi(val);
        pendingFlags |= P_BRIGHT;
    }
    if (httpd_query_key_value(body, "volume", val, sizeof(val)) == ESP_OK) {
        pending.volume = atoi(val);
        pendingFlags |= P_VOLUME;
    }
    if (httpd_query_key_value(body, "day_cycle", val, sizeof(val)) == ESP_OK) {
        pending.realDayCycle = strcmp(val, "real") == 0;
        pendingFlags |= P_CYCLE;
    }
    if (httpd_query_key_value(body, "crt", val, sizeof(val)) == ESP_OK) {
        pending.crt = strcmp(val, "on") == 0;
        pendingFlags |= P_CRT;
    }
    if (httpd_query_key_value(body, "timezone", val, sizeof(val)) == ESP_OK) {
        // turn %2F back into "/"
        char *o = val;
        for (char *t = val; *t; t++) {
            if (t[0] == '%' && t[1] == '2' && (t[2] == 'F' || t[2] == 'f')) {
                *o++ = '/';
                t += 2;
            }
            else
                *o++ = *t;
        }
        *o = '\0';
        const char *z = zonesName(zonesIndex(val));     // known zones only
        if (strcmp(z, val) == 0) {
            snprintf(pending.zone, sizeof(pending.zone), "%s", z);
            pendingFlags |= P_ZONE;
        }
    }
    if (httpd_query_key_value(body, "test_tone", val, sizeof(val)) == ESP_OK)
        pendingFlags |= P_TEST;
    if (httpd_query_key_value(body, "story_reset", val, sizeof(val)) == ESP_OK)
        pendingFlags |= P_STORY;
    if (httpd_query_key_value(body, "time", val, sizeof(val)) == ESP_OK) {
        long long t = atoll(val);
        if (t > 1700000000LL) {             // after 2023, otherwise obviously wrong
            pendingTime = (time_t) t;
            pendingFlags |= P_TIME;
        }
    }
    xSemaphoreGive(lock);

    return httpd_resp_sendstr(req, "ok");
}


void webStart(const Settings *s)
{
    lock = xSemaphoreCreateMutex();
    shown = *s;
    pending = *s;

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 6144;
    cfg.lru_purge_enable = true;
    httpd_handle_t server;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Web server does not start");
        return;
    }

    const httpd_uri_t uris[] = {
        { .uri = "/",           .method = HTTP_GET,  .handler = getPage },
        { .uri = "/api/status", .method = HTTP_GET,  .handler = getStatus },
        { .uri = "/api/set",    .method = HTTP_POST, .handler = postSet },
    };
    for (int i=0; i < (int) (sizeof(uris) / sizeof(uris[0])); i++)
        httpd_register_uri_handler(server, &uris[i]);
    ESP_LOGI(TAG, "Web server running");
}
