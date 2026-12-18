/*
 *  JC-1 Mini CRT: settings page
 *
 *  Main page: time and date of the device, brightness, volume,
 *  day cycle (original or by the sun), set clock, Done.
 *  Second page: set date and time with arrow buttons.
 *  Wi-Fi page: scan and choose networks, password with an on-screen
 *  keyboard. With Wi-Fi the device gets the time from the internet.
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "configpage.h"
#include "compat.h"
#include "gfx.h"
#include "screens.h"
#include "sun.h"
#include "zones.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define W GFX_W
#define H GFX_H

enum { C_BG, C_PANEL, C_BUTTON, C_PRESSED, C_TEXT, C_DIM, C_ACCENT, C_ON_ACCENT, C_MARK, C_COUNT };

const uint8_t configPagePalette[][3] = {
    {  18,  18,  24 },  // background
    {  34,  36,  46 },  // lines
    {  58,  62,  78 },  // button
    { 120, 126, 150 },  // button pressed
    { 236, 236, 236 },  // text
    { 150, 155, 172 },  // text dimmed
    { 232, 160,  48 },  // accent (amber)
    {  24,  20,  12 },  // text on accent
    { 255,  70,  70 },  // touch point
};
const int configPageNumColors = C_COUNT;

/* Buttons */
enum {
    B_NONE, B_BRIGHT_DOWN, B_BRIGHT_UP, B_VOL_DOWN, B_VOL_UP, B_CYCLE_ORIG, B_CYCLE_SUN,
    B_SET_TIME, B_DONE, B_PROG_PREV, B_PROG_NEXT,
    B_UP0, B_UP1, B_UP2, B_UP3, B_UP4, B_DOWN0, B_DOWN1, B_DOWN2, B_DOWN3, B_DOWN4,
    B_CANCEL, B_APPLY,
    B_WIFI, B_RESCAN, B_WIFI_OFF, B_BACK, B_NET0, B_NET_LAST = B_NET0 + 7,
    B_SHIFT, B_SYMBOLS, B_BKSP, B_KB_CANCEL, B_KB_CONNECT,
    B_SOUND_TEST, B_CRT, B_ZONE_PREV, B_ZONE_NEXT, B_STORY_RESET,
    B_PROG_OPTS, B_SIMP_FIXED, B_SIMP_ALL, B_SIMP_SELECT, B_SIMP_PREV, B_SIMP_NEXTMOD,
    B_SIMP_IN, B_SIMP_OUT, B_SIMP_DUR_DOWN, B_SIMP_DUR_UP, B_SIMP_ROT_ON, B_SIMP_ROT_OFF,
    B_SIMP_SKIP,
    B_CHAR = 128            // B_CHAR + character (ASCII 32 to 126)
};

typedef struct { int x, y, w, h, id, repeat; } Button;

#define MAX_BUTTONS 64
static Button buttons[MAX_BUTTONS];
static int numButtons;
static int pressedId = B_NONE;


/* ---------------------------------------------------------------------
 *  Drawing
 * --------------------------------------------------------------------- */

/* Triangle up (dir = -1) or down (dir = 1), centre cx/cy */
static void drawArrow(int cx, int cy, int size, int dir, uint8_t c)
{
    for (int i=0; i < size; i++) {
        int y = cy - size / 2 + i;
        int half = (dir < 0) ? i : size - 1 - i;
        gfxRect(cx - half, y, 2 * half + 1, 1, c);
    }
}


static void addButton(int x, int y, int w, int h, int id, int repeat)
{
    if (numButtons < MAX_BUTTONS)
        buttons[numButtons++] = (Button) { x, y, w, h, id, repeat };
}


/* Button with text; style 0 normal, 1 active (accent) */
static void drawButton(int x, int y, int w, int h, int id, int repeat, int style,
                       int scale, const char *text)
{
    uint8_t bg = style ? C_ACCENT : C_BUTTON;
    if (id == pressedId)
        bg = C_PRESSED;
    gfxRect(x, y, w, h, bg);
    if (text)
        gfxText(x + (w - gfxTextWidth(text, scale)) / 2, y + (h - 8 * scale) / 2, scale,
                 style && id != pressedId ? C_ON_ACCENT : C_TEXT, text);
    addButton(x, y, w, h, id, repeat);
}


static const char *weekdays[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
};
static const char *months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};


#define ROW_H 56
#define ROW_Y(i) (104 + (i) * 62)

static void drawRow(int i, const char *label)
{
    int y = ROW_Y(i);
    gfxRect(20, y, W - 40, ROW_H, C_PANEL);
    gfxText(36, y + 16, 3, C_TEXT, label);
}


/* Row with [-] value [+] on the right */
static void drawStepper(int i, const char *label, int value, int idDown, int idUp)
{
    char buf[16];
    int y = ROW_Y(i);
    drawRow(i, label);
    drawButton(372, y + 5, 72, 46, idDown, 1, 0, 3, "-");
    snprintf(buf, sizeof(buf), "%d %%", value);
    gfxTextCentered(500, y + 20, 2, C_TEXT, buf);
    drawButton(556, y + 5, 64, 46, idUp, 1, 0, 3, "+");
}


/* storyDay 0: no story display. storyArmed: "Restart" was pressed once,
 * the second press resets. */
static void renderMain(const Settings *s, time_t now, int storyDay, int storyArmed)
{
    char buf[48];
    struct tm lt;
    localtime_r(&now, &lt);

    gfxRect(0, 0, W, H, C_BG);

    // Time and date of the device
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
    gfxText(32, 20, 5, C_TEXT, buf);
    snprintf(buf, sizeof(buf), "%s, %d %s %04d", weekdays[lt.tm_wday % 7],
             lt.tm_mday, months[lt.tm_mon % 12], lt.tm_year + 1900);
    gfxText(34, 70, 2, C_DIM, buf);
    if (storyDay > 0) {
        // story day top right, restarting the story asks first
        snprintf(buf, sizeof(buf), "Story day %d/11", storyDay);
        gfxText(W - 20 - gfxTextWidth(buf, 2), 20, 2, C_DIM, buf);
        drawButton(470, 44, 150, 46, B_STORY_RESET, 0, storyArmed, 2,
                   storyArmed ? "Sure?" : "Restart");
    }
    else
        gfxText(W - 32 - gfxTextWidth("Settings", 2), 20, 2, C_DIM, "Settings");

    // Program
    int y = ROW_Y(0);
    drawRow(0, "Program");
    drawButton(252, y + 5, 56, 46, B_PROG_PREV, 0, 0, 3, "<");
    gfxTextCentered(436, y + 20, 2, C_ACCENT, screensName(screensIndex(s->program)));
    drawButton(564, y + 5, 56, 46, B_PROG_NEXT, 0, 0, 3, ">");

    drawStepper(1, "Brightness", s->brightness, B_BRIGHT_DOWN, B_BRIGHT_UP);
    drawButton(284, ROW_Y(1) + 5, 80, 46, B_CRT, 0, s->crt, 2, "CRT");
    drawStepper(2, "Volume", s->volume, B_VOL_DOWN, B_VOL_UP);
    drawButton(284, ROW_Y(2) + 5, 80, 46, B_SOUND_TEST, 0, 0, 2, "Test");

    // Day cycle
    y = ROW_Y(3);
    drawRow(3, "Day/Night");
    drawButton(292, y + 5, 156, 46, B_CYCLE_ORIG, 0, !s->realDayCycle, 2, "Original");
    drawButton(456, y + 5, 164, 46, B_CYCLE_SUN, 0, s->realDayCycle, 2, "Real time");

    // Set clock or get it over Wi-Fi
    y = ROW_Y(4);
    drawRow(4, "Clock");
    drawButton(372, y + 5, 120, 46, B_SET_TIME, 0, 0, 2, "Set");
    drawButton(500, y + 5, 120, 46, B_WIFI, 0, s->wlanName[0] != '\0', 2, "Wi-Fi");

    // Footer: sun times and Done
    int rise, set;
    sunTimesUtc(now, sunLatitude, sunLongitude, &rise, &set);
    time_t day0 = now - (now % 86400);
    time_t tr = day0 + rise * 60, ts = day0 + set * 60;
    struct tm r, st;
    localtime_r(&tr, &r);
    localtime_r(&ts, &st);
    snprintf(buf, sizeof(buf), "Sun %02d:%02d to %02d:%02d", r.tm_hour, r.tm_min,
             st.tm_hour, st.tm_min);
    gfxText(36, 426, 2, s->realDayCycle ? C_TEXT : C_DIM, buf);
    gfxText(36, 450, 2, C_DIM, s->realDayCycle ? "Day and night follow the sun" : "As in the original");

    drawButton(440, 418, 180, 52, B_DONE, 0, 1, 3, "Done");
}


/* Fields of the clock page: day, month, year, hour, minute */
static const char *fieldNames[5] = { "Day", "Month", "Year", "Hour", "Min" };
static const int fieldX[5] = { 20, 124, 228, 396, 524 };
static const int fieldW[5] = { 96, 96, 136, 96, 96 };


static void renderTime(const struct tm *t, const char *zone)
{
    char buf[8];
    int values[5] = { t->tm_mday, t->tm_mon + 1, t->tm_year + 1900, t->tm_hour, t->tm_min };

    gfxRect(0, 0, W, H, C_BG);
    gfxText(32, 24, 3, C_TEXT, "Set clock");

    for (int i=0; i < 5; i++) {
        int x = fieldX[i], w = fieldW[i], cx = x + w / 2;
        gfxTextCentered(cx, 80, 2, C_DIM, fieldNames[i]);

        drawButton(x, 104, w, 64, B_UP0 + i, 1, 0, 1, NULL);
        drawArrow(cx, 136, 22, -1, C_TEXT);

        gfxRect(x, 176, w, 64, C_PANEL);
        snprintf(buf, sizeof(buf), i == 2 ? "%04d" : "%02d", values[i]);
        gfxTextCentered(cx, 192, 4, C_TEXT, buf);

        drawButton(x, 248, w, 64, B_DOWN0 + i, 1, 0, 1, NULL);
        drawArrow(cx, 280, 22, 1, C_TEXT);
    }
    gfxText(494, 192, 4, C_DIM, ":");     // between hour and minute

    // Time zone
    gfxRect(20, 324, W - 40, 56, C_PANEL);
    drawButton(26, 329, 64, 46, B_ZONE_PREV, 1, 0, 3, "<");
    gfxTextCentered(W / 2, 344, 2, C_ACCENT, zone);
    drawButton(W - 90, 329, 64, 46, B_ZONE_NEXT, 1, 0, 3, ">");

    drawButton(24, 392, 280, 64, B_CANCEL, 0, 0, 3, "Cancel");
    drawButton(336, 392, 280, 64, B_APPLY, 0, 1, 3, "Apply");
}


/* ---------------------------------------------------------------------
 *  Wi-Fi
 * --------------------------------------------------------------------- */

#define MAX_NETS 5
#define NAME_LEN 33
#define PASS_LEN 64

static void renderWifi(const Settings *s, char nets[][NAME_LEN], int numNets, int scanning,
                       const char *status, const char *address)
{
    gfxRect(0, 0, W, H, C_BG);
    gfxText(32, 24, 3, C_TEXT, "Wi-Fi");
    if (!address[0])
        address = "for the clock";
    gfxText(W - 32 - gfxTextWidth(address, 2), 28, 2, C_DIM, address);

    gfxRect(20, 66, W - 40, 44, C_PANEL);
    gfxText(36, 80, 2, C_TEXT, status);

    if (scanning)
        gfxTextCentered(W / 2, 240, 2, C_DIM, "Searching ...");
    else if (numNets == 0)
        gfxTextCentered(W / 2, 240, 2, C_DIM, "No network found");
    for (int i=0; i < numNets && !scanning; i++) {
        int active = strcmp(nets[i], s->wlanName) == 0;
        drawButton(20, 124 + i * 54, W - 40, 48, B_NET0 + i, 0, active, 2, nets[i]);
    }

    drawButton(20, 410, 190, 56, B_RESCAN, 0, 0, 2, "Search");
    drawButton(225, 410, 190, 56, B_WIFI_OFF, 0, 0, 2, "Wi-Fi off");
    drawButton(430, 410, 190, 56, B_BACK, 0, 1, 3, "Back");
}


/* Keyboard: lower case, upper case, symbols */
static const char *keyRows[3][4] = {
    { "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm" },
    { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" },
    { "!\"#$%&/()=", "?@+-*_.,:;", "<>[]{}'^~", "|\\`" },
};

#define KEY_W 58
#define KEY_H 56
#define KEY_PITCH 62
#define KEY_Y(r) (118 + (r) * KEY_PITCH)

static void renderKeyboard(const char *name, const char *text, int layer)
{
    char buf[48];
    gfxRect(0, 0, W, H, C_BG);
    snprintf(buf, sizeof(buf), "Password for %s", name);
    gfxText(20, 16, 2, C_DIM, buf);

    // Input field, only the end of a long password
    gfxRect(10, 42, W - 20, 62, C_PANEL);
    int maxChars = (W - 60) / 24, len = (int) strlen(text);
    snprintf(buf, sizeof(buf), "%s_", len > maxChars ? text + len - maxChars : text);
    gfxText(26, 61, 3, C_TEXT, buf);

    for (int r=0; r < 4; r++) {
        const char *row = keyRows[layer][r];
        int x = (r == 2) ? 10 + KEY_PITCH / 2 : (r == 3) ? 104 : 10;
        for (int i=0; row[i]; i++, x += KEY_PITCH) {
            char label[2] = { row[i], 0 };
            drawButton(x, KEY_Y(r), KEY_W, KEY_H, B_CHAR + (unsigned char) row[i], 0, 0, 3, label);
        }
    }
    if (layer < 2)
        drawButton(10, KEY_Y(3), 88, KEY_H, B_SHIFT, 0, layer == 1, 2, "Shift");
    drawButton(542, KEY_Y(3), 88, KEY_H, B_BKSP, 1, 0, 3, "<-");

    drawButton(10, 376, 150, 64, B_KB_CANCEL, 0, 0, 2, "Cancel");
    drawButton(166, 376, 96, 64, B_SYMBOLS, 0, 0, 2, layer == 2 ? "abc" : "#+=");
    drawButton(268, 376, 200, 64, B_CHAR + ' ', 0, 0, 2, "Space");
    drawButton(474, 376, 156, 64, B_KB_CONNECT, 0, 1, 2, "Connect");
}




void configPageRender(uint8_t *frame, const Settings *s, int page, time_t now)
{
    static char demo[3][NAME_LEN] = { "Home", "Home 5G", "Neighbour" };
    gfxFb = frame;
    numButtons = 0;
    if (page == 0)
        renderMain(s, now, 3, 0);
    else if (page == 1) {
        struct tm t;
        localtime_r(&now, &t);
        renderTime(&t, s->zone);
    }
    else if (page == 2)
        renderWifi(s, demo, 3, 0, "Connected, clock set at 16:12", "http://192.168.1.50");
    else
        renderKeyboard(demo[0], "secret", 0);
}


/* ---------------------------------------------------------------------
 *  Input handling
 * --------------------------------------------------------------------- */

static int hitTest(int x, int y)
{
    for (int i=0; i < numButtons; i++) {
        Button *b = &buttons[i];
        if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h)
            return b->id;
    }
    return B_NONE;
}


static int isRepeat(int id)
{
    for (int i=0; i < numButtons; i++)
        if (buttons[i].id == id)
            return buttons[i].repeat;
    return 0;
}


static int daysInMonth(int month0, int year)
{
    static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month0 == 1 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
        return 29;
    return d[month0];
}


static void stepField(struct tm *t, int field, int delta)
{
    switch (field) {
        case 0: t->tm_mday += delta; break;
        case 1: t->tm_mon  += delta; break;
        case 2: t->tm_year += delta; break;
        case 3: t->tm_hour += delta; break;
        case 4: t->tm_min  += delta; break;
    }
    // wrap around without carrying into other fields
    if (t->tm_mon < 0)   t->tm_mon = 11;
    if (t->tm_mon > 11)  t->tm_mon = 0;
    if (t->tm_year < 124) t->tm_year = 199;
    if (t->tm_year > 199) t->tm_year = 124;
    if (t->tm_hour < 0)  t->tm_hour = 23;
    if (t->tm_hour > 23) t->tm_hour = 0;
    if (t->tm_min < 0)   t->tm_min = 59;
    if (t->tm_min > 59)  t->tm_min = 0;
    int dim = daysInMonth(t->tm_mon, t->tm_year + 1900);
    if (field == 0) {
        if (t->tm_mday < 1)   t->tm_mday = dim;
        if (t->tm_mday > dim) t->tm_mday = 1;
    }
    else if (t->tm_mday > dim)
        t->tm_mday = dim;
}


/* recompute the weekday without changing the fields */
static void fixWeekday(struct tm *t)
{
    struct tm c = *t;
    c.tm_isdst = -1;
    mktime(&c);
    t->tm_wday = c.tm_wday;
}


int configPageRun(const UiHost *h, Settings *s)
{
    uint8_t *frame = screensFrame();
    int timeChanged = 0;
    if (!frame)
        return 0;

    int page = 0;
    struct tm edit;
    static char nets[MAX_NETS][NAME_LEN];
    static char kbName[NAME_LEN], kbText[PASS_LEN];
    static char zoneAtStart[sizeof(s->zone)];
    int numNets = 0, needScan = 0, layer = 0;
    int syncsAtStart = h->wifiStatus(NULL, 0);
    int wasDown = 1;                // first wait until the touch that opened the page is released
    uint32_t downSince = 0, lastRepeat = 0, lastTouch = h->ticks();
    int markX = -1, markY = -1;
    int storyDay = h->storyDay ? h->storyDay() : 0;
    int storyArmed = 0;

    while (1) {
        uint32_t now = h->ticks();
        int x, y;
        int down = h->touch(&x, &y);
        int action = B_NONE;

        if (down) {
            lastTouch = now;
            markX = x;
            markY = y;
        }
        else
            markX = -1;

        if (down && !wasDown) {
            pressedId = hitTest(x, y);
            downSince = lastRepeat = now;
            action = pressedId;
        }
        else if (down && pressedId != B_NONE) {
            if (hitTest(x, y) != pressedId)
                pressedId = B_NONE;         // slid off the button
            else if (isRepeat(pressedId) && now - downSince > 500 && now - lastRepeat > 110) {
                lastRepeat = now;
                action = pressedId;
            }
        }
        else if (!down)
            pressedId = B_NONE;
        wasDown = down;

        // Run the action
        if (action != B_NONE && action != B_STORY_RESET)
            storyArmed = 0;
        switch (action) {
            case B_BRIGHT_DOWN: s->brightness -= 10; break;
            case B_BRIGHT_UP:   s->brightness += 10; break;
            // up to 10 % in steps of 1, above that to full 5 %
            case B_VOL_DOWN:    s->volume = (s->volume <= 10) ? s->volume - 1 : (s->volume - 1) / 5 * 5; break;
            case B_VOL_UP:      s->volume = (s->volume < 10) ? s->volume + 1 : (s->volume / 5 + 1) * 5; break;
            case B_CYCLE_ORIG:  s->realDayCycle = 0; break;
            case B_CYCLE_SUN:   s->realDayCycle = 1; break;
            case B_PROG_PREV:
            case B_PROG_NEXT: {
                int n = screensCount();
                int i = (screensIndex(s->program) + (action == B_PROG_NEXT ? 1 : n - 1)) % n;
                settingsSetProgram(s, screensKey(i));
                break;
            }
            case B_SET_TIME: {
                snprintf(zoneAtStart, sizeof(zoneAtStart), "%s", s->zone);
                time_t t = time(NULL);
                localtime_r(&t, &edit);
                edit.tm_sec = 0;
                page = 1;
                pressedId = B_NONE;
                break;
            }
            case B_ZONE_PREV:
            case B_ZONE_NEXT: {
                // apply at once so the fields show the local time of the zone
                int n = zonesCount();
                int i = (zonesIndex(s->zone) + (action == B_ZONE_NEXT ? 1 : n - 1)) % n;
                snprintf(s->zone, sizeof(s->zone), "%s", zonesName(i));
                h->apply(s);
                time_t t = time(NULL);
                localtime_r(&t, &edit);
                edit.tm_sec = 0;
                break;
            }
            case B_CANCEL:
                if (strcmp(s->zone, zoneAtStart) != 0) {
                    snprintf(s->zone, sizeof(s->zone), "%s", zoneAtStart);
                    h->apply(s);
                }
                page = 0;
                pressedId = B_NONE;
                break;
            case B_APPLY:
                edit.tm_sec = 0;
                edit.tm_isdst = -1;
                h->setTime(&edit);
                timeChanged = 1;
                page = 0;
                pressedId = B_NONE;
                break;
            case B_CRT:
                s->crt = !s->crt;
                h->apply(s);
                break;
            case B_SOUND_TEST:
                if (h->testSound)
                    h->testSound();
                break;
            case B_STORY_RESET:
                if (!storyArmed)
                    storyArmed = 1;
                else {
                    if (h->storyReset)
                        h->storyReset();
                    storyDay = h->storyDay ? h->storyDay() : 0;
                    storyArmed = 0;
                    timeChanged = 1;        // like a new time: restart, raft back to day 1
                }
                break;
            case B_DONE:
                return timeChanged || h->wifiStatus(NULL, 0) != syncsAtStart;
            case B_WIFI:
                page = 2;
                numNets = 0;
                needScan = 1;
                pressedId = B_NONE;
                break;
            case B_RESCAN:
                needScan = 1;
                break;
            case B_WIFI_OFF:
                s->wlanName[0] = s->wlanPass[0] = '\0';
                h->wifiConnect("", "");
                break;
            case B_BACK:
                page = 0;
                pressedId = B_NONE;
                break;
            case B_SHIFT:
                layer = !layer;
                break;
            case B_SYMBOLS:
                layer = (layer == 2) ? 0 : 2;
                break;
            case B_BKSP:
                if (kbText[0])
                    kbText[strlen(kbText) - 1] = '\0';
                break;
            case B_KB_CANCEL:
                page = 2;
                pressedId = B_NONE;
                break;
            case B_KB_CONNECT:
                snprintf(s->wlanName, sizeof(s->wlanName), "%s", kbName);
                snprintf(s->wlanPass, sizeof(s->wlanPass), "%s", kbText);
                h->wifiConnect(s->wlanName, s->wlanPass);
                page = 2;
                pressedId = B_NONE;
                break;
            default:
                if (action >= B_NET0 && action <= B_NET_LAST && action - B_NET0 < numNets) {
                    snprintf(kbName, sizeof(kbName), "%s", nets[action - B_NET0]);
                    // known network: prefill the saved password
                    snprintf(kbText, sizeof(kbText), "%s",
                             strcmp(kbName, s->wlanName) == 0 ? s->wlanPass : "");
                    layer = 0;
                    page = 3;
                    pressedId = B_NONE;
                }
                else if (action >= B_CHAR + ' ' && action <= B_CHAR + '~') {
                    size_t len = strlen(kbText);
                    if (len < sizeof(kbText) - 1) {
                        kbText[len] = (char) (action - B_CHAR);
                        kbText[len + 1] = '\0';
                    }
                    if (layer == 1)
                        layer = 0;          // upper case for one character only
                }
                if (action >= B_UP0 && action <= B_UP4)
                    stepField(&edit, action - B_UP0, 1);
                else if (action >= B_DOWN0 && action <= B_DOWN4)
                    stepField(&edit, action - B_DOWN0, -1);
                break;
        }
        if (action >= B_BRIGHT_DOWN && action <= B_VOL_UP) {
            settingsClamp(s);
            h->apply(s);
            // make the new volume audible at once
            if ((action == B_VOL_DOWN || action == B_VOL_UP) && h->testSound)
                h->testSound();
        }

        // Drawing
        gfxFb = frame;
        numButtons = 0;
        if (page == 0)
            renderMain(s, time(NULL), storyDay, storyArmed);
        else if (page == 1) {
            fixWeekday(&edit);
            renderTime(&edit, s->zone);
        }
        else if (page == 2) {
            char status[48], address[32] = "";
            h->wifiStatus(status, sizeof(status));
            if (h->webAddress)
                h->webAddress(address, sizeof(address));
            renderWifi(s, nets, numNets, needScan, status, address);
        }
        else
            renderKeyboard(kbName, kbText, layer);
        if (markX >= 0)
            gfxRect(markX - 3, markY - 3, 7, 7, C_MARK);
        h->present(frame, configPagePalette, C_COUNT);

        // scan only after drawing so the scanning message is visible
        if (needScan) {
            numNets = h->wifiScan(nets, MAX_NETS);
            needScan = 0;
            lastTouch = h->ticks();
        }

        if (h->ticks() - lastTouch > 120000)
            return timeChanged || h->wifiStatus(NULL, 0) != syncsAtStart;
        h->delay(30);
    }
}
