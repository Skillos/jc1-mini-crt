/*
 *  JC-1 Mini CRT: Wi-Fi and time from the internet (SNTP)
 *
 *  The board has no battery for the clock. Without power the RTC forgets
 *  the time, so the device gets the time from pool.ntp.org after
 *  startup and syncs it every hour after that. Every new time is
 *  also written to the RTC. Credentials are only in johnny.cfg
 *  on the SD card, not in flash.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "wifi.h"
#include "rtc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"

static const char *TAG = "wlan";

enum { ST_OFF, ST_CONNECTING, ST_CONNECTED, ST_FAILED };

static bool started = false, sntpStarted = false;
static volatile int state = ST_OFF, reason = 0, retries = 0, scanning = 0, syncs = 0;
static time_t lastSync = 0;
static char ssid[33], pass[64];
static EventGroupHandle_t events;
static esp_netif_t *netif;
static esp_timer_handle_t retryTimer;

#define EV_TIME BIT0


static void retryLater(int ms)
{
    esp_timer_stop(retryTimer);
    esp_timer_start_once(retryTimer, (uint64_t) ms * 1000);
}


static void retryNow(void *arg)
{
    (void) arg;
    if (ssid[0] && !scanning) {
        state = ST_CONNECTING;
        esp_wifi_connect();
    }
}


static void applyConfig(void)
{
    wifi_config_t wc;
    memset(&wc, 0, sizeof(wc));
    memcpy(wc.sta.ssid, ssid, strlen(ssid));
    memcpy(wc.sta.password, pass, strlen(pass));
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;         // with repeaters the strongest
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    esp_wifi_set_config(WIFI_IF_STA, &wc);
}


static void timeSynced(struct timeval *tv)
{
    rtcStoreSystemTime();
    lastSync = tv->tv_sec;
    syncs++;
    xEventGroupSetBits(events, EV_TIME);
    ESP_LOGI(TAG, "Time from the internet applied");
}


static void onEvent(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void) arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START)
        retryNow(NULL);
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        reason = ((wifi_event_sta_disconnected_t *) data)->reason;
        if (!ssid[0] || scanning)
            return;
        // disconnected on purpose (new network chosen): no error
        state = (reason == WIFI_REASON_ASSOC_LEAVE) ? ST_CONNECTING : ST_FAILED;
        ESP_LOGW(TAG, "no connection (reason %d)", reason);
        retries++;
        retryLater(retries < 5 ? 2000 : 30000);
    }
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        state = ST_CONNECTED;
        retries = 0;
        ESP_LOGI(TAG, "connected to %s, web page http://" IPSTR, ssid,
                 IP2STR(&((ip_event_got_ip_t *) data)->ip_info.ip));
        if (!sntpStarted) {
            esp_netif_sntp_start();
            sntpStarted = true;
        }
        else
            esp_sntp_restart();
    }
}


bool wifiInit(const char *name, const char *password)
{
    snprintf(ssid, sizeof(ssid), "%s", name);
    snprintf(pass, sizeof(pass), "%s", password);
    events = xEventGroupCreate();

    esp_err_t err = nvs_flash_init();      // needed by the Wi-Fi driver
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err != ESP_OK || esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi cannot be set up");
        return false;
    }
    netif = esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi cannot be set up");
        return false;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, NULL);

    const esp_timer_create_args_t targs = { .callback = retryNow, .name = "wlan" };
    esp_timer_create(&targs, &retryTimer);

    esp_sntp_config_t sc = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    sc.start = false;
    sc.sync_cb = timeSynced;
    esp_netif_sntp_init(&sc);

    esp_wifi_set_mode(WIFI_MODE_STA);
    applyConfig();
    state = ssid[0] ? ST_CONNECTING : ST_OFF;
    started = esp_wifi_start() == ESP_OK;
    // No power saving: otherwise the radio sleeps between beacons and
    // the web page answers slowly or not at all (no battery, power does not matter)
    if (started)
        esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGI(TAG, "%s", ssid[0] ? "connecting ..." : "no network set");
    return started;
}


bool wifiWaitForTime(int ms)
{
    if (!started || !ssid[0])
        return false;
    ESP_LOGI(TAG, "waiting for the time from the internet");
    return xEventGroupWaitBits(events, EV_TIME, pdFALSE, pdTRUE, pdMS_TO_TICKS(ms)) & EV_TIME;
}


static int byRssi(const void *a, const void *b)
{
    return ((const wifi_ap_record_t *) b)->rssi - ((const wifi_ap_record_t *) a)->rssi;
}


int wifiScan(char names[][33], int max)
{
    if (!started)
        return 0;

    // A running connection attempt blocks the scan
    scanning = 1;
    esp_timer_stop(retryTimer);
    if (state != ST_CONNECTED)
        esp_wifi_disconnect();

    wifi_scan_config_t sc;
    memset(&sc, 0, sizeof(sc));
    esp_err_t err = esp_wifi_scan_start(&sc, true);

    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    wifi_ap_record_t *rec = calloc(n ? n : 1, sizeof(*rec));
    int count = 0;
    if (rec) {
        esp_wifi_scan_get_ap_records(&n, rec);     // also frees the driver's list
        qsort(rec, n, sizeof(*rec), byRssi);
        for (int i=0; i < n && count < max; i++) {
            const char *name = (const char *) rec[i].ssid;
            int dup = !name[0];                     // skip hidden networks
            for (int k=0; k < count && !dup; k++)
                dup = strcmp(names[k], name) == 0;
            if (!dup)
                snprintf(names[count++], 33, "%s", name);
        }
        free(rec);
    }
    if (err != ESP_OK)
        ESP_LOGW(TAG, "Scan failed (%s)", esp_err_to_name(err));

    scanning = 0;
    if (state != ST_CONNECTED && ssid[0])
        retryLater(100);
    return count;
}


void wifiConnect(const char *name, const char *password)
{
    if (!started)
        return;
    snprintf(ssid, sizeof(ssid), "%s", name);
    snprintf(pass, sizeof(pass), "%s", password);
    esp_timer_stop(retryTimer);
    retries = 0;
    esp_wifi_disconnect();
    applyConfig();
    state = ssid[0] ? ST_CONNECTING : ST_OFF;
    if (ssid[0])
        retryLater(300);
}


void wifiAddress(char *text, int len)
{
    esp_netif_ip_info_t ip;
    text[0] = '\0';
    if (state == ST_CONNECTED && netif && esp_netif_get_ip_info(netif, &ip) == ESP_OK)
        snprintf(text, (size_t) len, "http://" IPSTR, IP2STR(&ip.ip));
}


int wifiStatus(char *text, int len)
{
    if (!text)
        return syncs;

    if (!started)
        snprintf(text, (size_t) len, "Wi-Fi not available");
    else if (state == ST_OFF)
        snprintf(text, (size_t) len, "Wi-Fi off");
    else if (state == ST_CONNECTING)
        snprintf(text, (size_t) len, "Connecting to %s ...", ssid);
    else if (state == ST_CONNECTED && syncs) {
        struct tm lt;
        time_t t = lastSync;
        localtime_r(&t, &lt);
        snprintf(text, (size_t) len, "Connected, clock set at %02d:%02d", lt.tm_hour, lt.tm_min);
    }
    else if (state == ST_CONNECTED)
        snprintf(text, (size_t) len, "Connected, getting time ...");
    else if (reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || reason == WIFI_REASON_HANDSHAKE_TIMEOUT
             || reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_MIC_FAILURE)
        snprintf(text, (size_t) len, "Wrong password?");
    else if (reason == WIFI_REASON_NO_AP_FOUND)
        snprintf(text, (size_t) len, "Network not found");
    else
        snprintf(text, (size_t) len, "No connection (reason %d)", reason);
    return syncs;
}
