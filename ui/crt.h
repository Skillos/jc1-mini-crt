/*
 *  JC-1 Mini CRT: CRT effect (darker edges, round corners)
 *
 *  Platform independent. Every pixel gets one of CRT_LEVELS
 *  brightness levels. The display computes its own colour table per level
 *  (crtColor), so the effect costs almost no time.
 *
 *  No scanlines and no dot pattern: Johnny's images are mixed from
 *  1-pixel checkerboard patterns, CRT emulators advise against scanlines at
 *  1:1 resolution (libretro crt-easymode, crt-lottes).
 *  Instead 16 fine levels (2 % each) on 4x4 blocks.
 *
 *  Licence: GNU GPL v3 or later.
 */

#ifndef UI_CRT_H
#define UI_CRT_H

#include <stdint.h>

#define CRT_LEVELS 16       // levels from the inner image to the edge
// Corner radius in pixels, matching the case (case/README.md):
// window radius fenster_r 3 mm minus fenster_luft 0.5 mm = 2.5 mm,
// at 58 mm / 640 pixels about 28. So the corners keep the same
// 0.5 mm distance to the frame as the straight edges.
#define CRT_RADIUS 28

/* Call once (creates small tables). 0 if out of memory. */
int crtInit(void);

/* darken colour r, g, b to level (result in out) */
void crtColor(int level, const uint8_t in[3], uint8_t out[3]);

extern uint8_t *crtMap;     // 160 x 120, 4 x 4 pixels each, level 0 to 15
extern uint8_t *crtCornerTab;   // CRT_RADIUS x CRT_RADIUS: 0 outside, 1 edge, 2 inside

/* level for pixel x (0 to 639), y (0 to 479) */
static inline int crtLevel(int x, int y)
{
    return crtMap[(y >> 2) * 160 + (x >> 2)];
}

/* Round corners: 0 black, 1 edge (dark), 2 normal */
static inline int crtCorner(int x, int y)
{
    int cx = x < CRT_RADIUS ? x : x >= 640 - CRT_RADIUS ? 639 - x : -1;
    int cy = y < CRT_RADIUS ? y : y >= 480 - CRT_RADIUS ? 479 - y : -1;
    if (cx < 0 || cy < 0)
        return 2;
    return crtCornerTab[cy * CRT_RADIUS + cx];
}

/* 1 if image row y contains corners */
static inline int crtCornerRow(int y)
{
    return y < CRT_RADIUS || y >= 480 - CRT_RADIUS;
}

#endif
