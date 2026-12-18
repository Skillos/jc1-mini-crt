/*
 *  JC-1 Mini CRT: CRT effect (see crt.h)
 *
 *  Licence: GNU GPL v3 or later.
 */

#include "crt.h"

#include <stdlib.h>

#define EDGE        5       // 2 % darker per edge level, corners about 71 %

uint8_t *crtMap = NULL;
uint8_t *crtCornerTab = NULL;


int crtInit(void)
{
    if (crtMap)
        return 1;
    crtMap = malloc(160 * 120 + CRT_RADIUS * CRT_RADIUS);
    if (!crtMap)
        return 0;
    crtCornerTab = crtMap + 160 * 120;

    for (int by=0; by < 120; by++)
        for (int bx=0; bx < 160; bx++) {
            // distance from the centre, 1.0 = middle of the edge, 2.0 = corner
            float dx = (bx * 4 + 2 - 320) / 320.0f, dy = (by * 4 + 2 - 240) / 240.0f;
            float d = dx * dx + dy * dy;
            int v = (int) ((d - 0.4f) / 1.6f * 16.0f);
            crtMap[by * 160 + bx] = (uint8_t) (v < 0 ? 0 : v > 15 ? 15 : v);
        }

    // quarter circle: distance from the circle centre (R, R) against the radius
    for (int y=0; y < CRT_RADIUS; y++)
        for (int x=0; x < CRT_RADIUS; x++) {
            float dx = CRT_RADIUS - x - 0.5f, dy = CRT_RADIUS - y - 0.5f;
            float d2 = dx * dx + dy * dy, r = CRT_RADIUS;
            crtCornerTab[y * CRT_RADIUS + x] = d2 > r * r ? 0 : d2 > (r - 1.2f) * (r - 1.2f) ? 1 : 2;
        }
    return 1;
}


void crtColor(int level, const uint8_t in[3], uint8_t out[3])
{
    int f = 256 - level * EDGE;
    for (int c=0; c < 3; c++)
        out[c] = (uint8_t) (in[c] * f >> 8);
}
