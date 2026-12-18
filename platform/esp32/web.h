/*
 *  JC-1 Mini CRT: web page for control in the home network. Licence: GNU GPL v3 or later.
 */

#ifndef WEB_H
#define WEB_H

#include "../../ui/settings.h"

/* Starts the web server on port 80. s: settings at startup */
void webStart(const Settings *s);

/* Call from the engine task (UiHost.remote): applies changes from the
 * web page to s. Result: 0 nothing, 1 changed, 2 restart needed (clock, time zone, story) */
int  webApply(Settings *s);

#endif
