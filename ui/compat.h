/*
 *  JC-1 Mini CRT: small adjustments for Windows (MinGW)
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef UI_COMPAT_H
#define UI_COMPAT_H

#include <time.h>

#ifdef _WIN32
#define localtime_r(t, r)  localtime_s((r), (t))
#define gmtime_r(t, r)     gmtime_s((r), (t))
#endif

#endif
