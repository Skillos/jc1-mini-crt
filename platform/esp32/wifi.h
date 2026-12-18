/*
 *  JC-1 Mini CRT: Wi-Fi and time from the internet. Licence: GNU GPL v3 or later.
 */

#ifndef WIFI_H
#define WIFI_H

#include <stdbool.h>

/* Switch on Wi-Fi and connect to the network (empty name: only switch on,
 * so the settings page can scan). Every time from the internet
 * is also written to the RTC. */
bool wifiInit(const char *name, const char *password);

/* Waits at most ms milliseconds for the first time from the internet */
bool wifiWaitForTime(int ms);

/* For the settings page (see UiHost in ui/configpage.h) */
int  wifiScan(char names[][33], int max);
void wifiConnect(const char *name, const char *password);
int  wifiStatus(char *text, int len);
void wifiAddress(char *text, int len);      // "http://...", empty without connection

#endif
