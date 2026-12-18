/*
 *  This file is part of 'Johnny Reborn'
 *
 *  An open-source engine for the classic
 *  'Johnny Castaway' screensaver by Sierra.
 *
 *  Copyright (C) 2019 Jeremie GUILLAUME
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

/*
 *  JC-1 Mini CRT changes (2026): drawing via SDL_Surface was replaced by
 *  layers of 8-bit colour indices so the engine fits into the 8 MB PSRAM
 *  of an ESP32-S3 (one 640x480 layer: 300 KB instead of 1.2 MB). Output
 *  goes through platform/platform.h. The drawing behaviour of the
 *  SDL version (clip rectangles, colour key, clipping when blitting)
 *  is reproduced exactly, the image stays pixel-identical to jc_reborn.
 *  Transparent layers are skipped 4 pixels at a time (on the
 *  ESP32 they are in PSRAM), grUpdateDisplay() measures composing and
 *  display for the speed measurement (eventsAddParts).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "mytypes.h"
#include "utils.h"
#include "graphics.h"
#include "resource.h"
#include "events.h"
#include "../platform/platform.h"


static uint8 grPalette[PLAT_NUM_COLORS][3];   // r, g, b
static uint8 grIsKey[256];                    // transparent colour indices

static GrLayer *grScreen = NULL;              // replaces the window surface
static GrLayer *grSavedZonesLayer = NULL;

GrLayer *grBackgroundSfc = NULL;

int grDx = 0;
int grDy = 0;
int grWindowed = 0;
int grUpdateDelay = 0;


/* ---------------------------------------------------------------------
 *  Basic layer functions (replacement for SDL_Surface)
 * --------------------------------------------------------------------- */

static GrLayer *grAllocLayer(int w, int h, int hasKey, uint8 fill)
{
    GrLayer *l = safe_malloc(sizeof(GrLayer));
    l->pixels = safe_malloc((size_t) w * h);
    l->w = w;
    l->h = h;
    l->hasKey = hasKey;
    l->clipX = 0; l->clipY = 0; l->clipW = w; l->clipH = h;
    memset(l->pixels, fill, (size_t) w * h);
    return l;
}


static void grDestroyLayer(GrLayer *l)
{
    if (l == NULL)
        return;
    free(l->pixels);
    free(l);
}


// Like SDL_SetClipRect(): intersected with the layer bounds, an empty
// result means "draw nothing"
static void grSetClip(GrLayer *l, int x, int y, int w, int h)
{
    int x2 = x + w, y2 = y + h;

    if (w <= 0 || h <= 0) {
        l->clipX = l->clipY = l->clipW = l->clipH = 0;
        return;
    }

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > l->w) x2 = l->w;
    if (y2 > l->h) y2 = l->h;

    l->clipX = x;
    l->clipY = y;
    l->clipW = (x2 > x ? x2 - x : 0);
    l->clipH = (y2 > y ? y2 - y : 0);
}


static void grResetClip(GrLayer *l)
{
    l->clipX = 0; l->clipY = 0; l->clipW = l->w; l->clipH = l->h;
}


// Like SDL_BlitSurface(): the source rectangle is clipped to the source
// bounds, the destination to the clip rectangle of the destination. For
// sources with transparency, transparent pixels are skipped.
static void grBlit(const GrLayer *src, int sx, int sy, int w, int h,
                   GrLayer *dst, int dx, int dy)
{
    if (sx < 0) { dx -= sx; w += sx; sx = 0; }
    if (sy < 0) { dy -= sy; h += sy; sy = 0; }
    if (sx + w > src->w) w = src->w - sx;
    if (sy + h > src->h) h = src->h - sy;

    if (dx < dst->clipX) { int d = dst->clipX - dx; sx += d; w -= d; dx = dst->clipX; }
    if (dy < dst->clipY) { int d = dst->clipY - dy; sy += d; h -= d; dy = dst->clipY; }
    if (dx + w > dst->clipX + dst->clipW) w = dst->clipX + dst->clipW - dx;
    if (dy + h > dst->clipY + dst->clipH) h = dst->clipY + dst->clipH - dy;

    if (w <= 0 || h <= 0)
        return;

    for (int row=0; row < h; row++) {
        const uint8 *s = src->pixels + (sy + row) * src->w + sx;
        uint8 *d       = dst->pixels + (dy + row) * dst->w + dx;

        if (src->hasKey) {
            // 4 pixels at a time: skip if all are PLAT_COLOR_KEY,
            // otherwise one by one as before (same result)
            const uint32 allKey = PLAT_COLOR_KEY * 0x01010101u;
            int i = 0;
            while (i < w && ((uintptr_t) (s + i) & 3))
                { if (!grIsKey[s[i]]) d[i] = s[i]; i++; }
            for (; i + 4 <= w; i += 4) {
                uint32 v;
                memcpy(&v, s + i, 4);       // aligned, becomes a single load
                if (v == allKey)
                    continue;
                for (int k=i; k < i + 4; k++)
                    if (!grIsKey[s[k]])
                        d[k] = s[k];
            }
            for (; i < w; i++)
                if (!grIsKey[s[i]])
                    d[i] = s[i];
        }
        else {
            memcpy(d, s, w);
        }
    }
}


static void grBlitAll(const GrLayer *src, GrLayer *dst, int dx, int dy)
{
    grBlit(src, 0, 0, src->w, src->h, dst, dx, dy);
}


// Like SDL_FillRect(): clipped to the clip rectangle of the destination
static void grFill(GrLayer *dst, int x, int y, int w, int h, uint8 color)
{
    int x2 = x + w, y2 = y + h;

    if (x < dst->clipX) x = dst->clipX;
    if (y < dst->clipY) y = dst->clipY;
    if (x2 > dst->clipX + dst->clipW) x2 = dst->clipX + dst->clipW;
    if (y2 > dst->clipY + dst->clipH) y2 = dst->clipY + dst->clipH;

    for (int row=y; row < y2; row++)
        if (x2 > x)
            memset(dst->pixels + row * dst->w + x, color, x2 - x);
}


static void grPresent()
{
    platPresent(grScreen->pixels, (const uint8 (*)[3]) grPalette);
}


/* ---------------------------------------------------------------------
 *  Engine interface (as in the SDL version)
 * --------------------------------------------------------------------- */

static void grReleaseScreen()
{
    grDestroyLayer(grBackgroundSfc);
    grBackgroundSfc = NULL;
}


static void grReleaseSavedLayer()
{
    grDestroyLayer(grSavedZonesLayer);
    grSavedZonesLayer = NULL;
}


static void grPutPixel(GrLayer *sfc, uint16 x, uint16 y, uint8 color)
{
    // Without clip rectangle, like the direct pixel access of the SDL version
    if (x < sfc->w && y < sfc->h && x < 640 && y < 480)
        sfc->pixels[y * sfc->w + x] = color;
}


static void grDrawHorizontalLine(GrLayer *sfc, sint16 x1, sint16 x2, sint16 y, uint8 color)
{
    if (y < 0 || y > 479)
        return;

    x1 = x1 < 0   ? 0   : x1;
    x2 = x2 > 639 ? 639 : x2;

    for (int x=x1; x<=x2; x++)
        grPutPixel(sfc, x, y, color);
}


void grLoadPalette(struct TPalResource *palResource)
{
    if (palResource == NULL)
        fatalError("NULL palette\n");

    memset(grIsKey, 0, sizeof(grIsKey));

    for (int i=0; i < 16; i++) {
        grPalette[i][0] = palResource->colors[i].r << 2;
        grPalette[i][1] = palResource->colors[i].g << 2;
        grPalette[i][2] = palResource->colors[i].b << 2;

        // The SDL version used RGB 0xa8,0x00,0xa8 as the colour key,
        // so every palette entry with this value is transparent
        if (grPalette[i][0] == 0xa8 && grPalette[i][1] == 0 && grPalette[i][2] == 0xa8)
            grIsKey[i] = 1;
    }

    grPalette[PLAT_COLOR_KEY][0] = 0xa8;
    grPalette[PLAT_COLOR_KEY][1] = 0x00;
    grPalette[PLAT_COLOR_KEY][2] = 0xa8;
    grIsKey[PLAT_COLOR_KEY] = 1;

    grPalette[PLAT_COLOR_BLACK][0] = 0;
    grPalette[PLAT_COLOR_BLACK][1] = 0;
    grPalette[PLAT_COLOR_BLACK][2] = 0;
}


void graphicsInit()
{
    platInit(grWindowed);

    grScreen = grAllocLayer(SCREEN_WIDTH, SCREEN_HEIGHT, 0, PLAT_COLOR_BLACK);

    grLoadPalette(palResources[0]);  // TODO ?

    srand(getRandomSeed());

    eventsInit();

    grPresent();
}


void graphicsEnd()
{
    platEnd();
}


void grRefreshDisplay()
{
    grPresent();
}


void grToggleFullScreen()
{
    grWindowed = !grWindowed;
    platToggleFullScreen();
    grPresent();
}


void grUpdateDisplay(struct TTtmThread *ttmBackgroundThread,
                     struct TTtmThread *ttmThreads,
                     struct TTtmThread *ttmHolidayThread)
{
    uint32 t0 = platTicks();       // JC-1 Mini CRT: speed measurement

    // Blit the background
    if (grBackgroundSfc != NULL)
        grBlitAll(grBackgroundSfc, grScreen, 0, 0);

    // If not NULL, blit the optional layer of saved zones
    if (grSavedZonesLayer != NULL)
        grBlitAll(grSavedZonesLayer, grScreen, 0, 0);

    // Blit successively each thread's layer
    for (int i=0; i < MAX_TTM_THREADS; i++)
        if (ttmThreads[i].isRunning)
            grBlitAll(ttmThreads[i].ttmLayer, grScreen, 0, 0);

    // Finally, blit the holiday layer
    if (ttmHolidayThread != NULL)
        if (ttmHolidayThread->isRunning)
            grBlitAll(ttmHolidayThread->ttmLayer, grScreen, 0, 0);

    uint32 t1 = platTicks();

    // Wait for the tick ...
    eventsWaitTick(grUpdateDelay);

    // ... and refresh the display
    uint32 t2 = platTicks();
    grPresent();
    eventsAddParts(t1 - t0, platTicks() - t2);
}


GrLayer *grNewLayer()
{
    return grAllocLayer(640, 480, 1, PLAT_COLOR_KEY);
}


void grFreeLayer(GrLayer *sfc)
{
    grDestroyLayer(sfc);
}


void grSetClipZone(GrLayer *sfc, sint16 x1, sint16 y1, sint16 x2, sint16 y2)
{
    x1 += grDx; y1 += grDy;
    x2 += grDx; y2 += grDy;

    grSetClip(sfc, x1, y1, x2-x1, y2-y1);
}


void grCopyZoneToBg(GrLayer *sfc, uint16 x, uint16 y, uint16 width, uint16 height)
{
    x += grDx; y += grDy;
    int rx = (short) x, ry = (short) y;

    if (grSavedZonesLayer == NULL)
        grSavedZonesLayer = grNewLayer();

    grBlit(sfc, rx, ry, width + 2, height, grSavedZonesLayer, rx, ry);

    // Note : without the +2 in width+2 above, there would be a graphical
    // glitch (2 unfilled pixels) on the hull of the cargo, caused by an
    // error in coordinates in GJIVS6.TTM
    // Obviously, the original soft rounds the SAVE_IMAGE boundaries on
    // one way or another.
}


void grSaveImage1(GrLayer *sfc, uint16 arg0, uint16 arg1, uint16 arg2, uint16 arg3) // TODO : rename ?
{
}


void grSaveZone(GrLayer *sfc, uint16 x, uint16 y, uint16 width, uint16 height)
{
    // Minimalistic implementation: we don't really save the zone,
    // and let grRestoreZone() simply erase the 'saved zones' layer
}


void grRestoreZone(GrLayer *sfc, uint16 x, uint16 y, uint16 width, uint16 height)
{
    // In Johnny's TTMs, we never have RESTORE_ZONE called
    // while several zones are saved. So we simply free the
    // whole saved zones layer
    grReleaseSavedLayer();
}


void grDrawPixel(GrLayer *sfc, sint16 x, sint16 y, uint8 color)
{
    x += grDx; y += grDy;
    grPutPixel(sfc, x, y, color);
}


void grDrawLine(GrLayer *sfc, sint16 x1, sint16 y1, sint16 x2, sint16 y2, uint8 color)
{
    x1 += grDx; y1 += grDy;
    x2 += grDx; y2 += grDy;

    // Bresenham's line drawing algorithm
    // Note : the code below intends to be pixel-perfect

    uint16 dx, dy, cumul, x, y;
    int xinc, yinc;

    x = x1;
    y = y1;
    dx = abs(x2 - x1);
    dy = abs(y2 - y1);

    xinc = (x2>x1 ? 1 : -1);
    yinc = (y2>y1 ? 1 : -1);

    if (dy < dx) {
        cumul = (dx + 1) >> 1;

        for (int i=0; i < dx; i++) {

            grPutPixel(sfc, x, y, color);

            x += xinc;
            cumul += dy;

            if (cumul > dx) {
                cumul -= dx;
                y += yinc;
            }
        }
    }
    else {
        cumul = (dy + 1) >> 1;

        for (int i=0; i < dy; i++) {

            grPutPixel(sfc, x, y, color);

            y += yinc;
            cumul += dx;

            if (cumul > dy) {
                cumul -= dy;
                x += xinc;
            }
        }
    }
}


void grDrawRect(GrLayer *sfc, sint16 x, sint16 y, uint16 width, uint16 height, uint8 color)
{
    x += grDx; y += grDy;
    grFill(sfc, x, y, width, height, color);
}


void grDrawCircle(GrLayer *sfc, sint16 x1, sint16 y1, uint16 width, uint16 height, uint8 fgColor, uint8 bgColor)
{
    x1 += grDx; y1 += grDy;

    // We can only draw regular circles
    if (width != height) {
        fprintf(stderr, "Warning : grDrawCircle() : unable to draw ellipse\n");
        return;
    }

    // In original data, every width is even
    if (width % 2) {
        fprintf(stderr, "Warning : grDrawCircle() : unable to process odd diameters\n");
        return;
    }

    // Bresenham's circle drawing algorithm
    // Note : the code below intends to be pixel-perfect

    uint16 r = (width >> 1) - 1;
    uint16 xc = x1 + r;
    uint16 yc = y1 + r;
    sint16 x = 0;
    sint16 y = r;
    int d = 1 - r;

    while (1) {

        grDrawHorizontalLine(sfc, xc-x, xc+x+1, yc+y+1, bgColor);
        grDrawHorizontalLine(sfc, xc-x, xc+x+1, yc-y  , bgColor);

        grDrawHorizontalLine(sfc, xc-y, xc+y+1, yc+x+1, bgColor);
        grDrawHorizontalLine(sfc, xc-y, xc+y+1, yc-x  , bgColor);

        if (y-x <= 1)
            break;

        if (d < 0)
            d += (x << 1) + 3;
        else {
            d += ((x - y) << 1) + 5;
            y--;
        }

        x++;
    }

    if (fgColor != bgColor) {

        x = 0;
        y = r;
        d = 1 - r;

        while (1) {

            grPutPixel(sfc, xc-x  , yc+y+1, fgColor);
            grPutPixel(sfc, xc+x+1, yc+y+1, fgColor);

            grPutPixel(sfc, xc-x  , yc-y  , fgColor);
            grPutPixel(sfc, xc+x+1, yc-y  , fgColor);

            grPutPixel(sfc, xc-y  , yc+x+1, fgColor);
            grPutPixel(sfc, xc+y+1, yc+x+1, fgColor);

            grPutPixel(sfc, xc-y  , yc-x  , fgColor);
            grPutPixel(sfc, xc+y+1, yc-x  , fgColor);

            if (y-x <= 1)
                break;

            if (d < 0)
                d += (x << 1) + 3;
            else {
                d += ((x - y) << 1) + 5;
                y--;
            }

            x++;
        }
    }
}


void grDrawSprite(GrLayer *sfc, struct TTtmSlot *ttmSlot, sint16 x, sint16 y, uint16 spriteNo, uint16 imageNo)
{
    if (spriteNo >= ttmSlot->numSprites[imageNo]) {
        fprintf(stderr, "Warning : grDrawSprite(): less than %d sprites loaded in slot %d\n", imageNo, spriteNo);
        return;
    }

    x += grDx; y += grDy;

    grBlitAll(ttmSlot->sprites[imageNo][spriteNo], sfc, x, y);
}


void grDrawSpriteFlip(GrLayer *sfc, struct TTtmSlot *ttmSlot, sint16 x, sint16 y, uint16 spriteNo, uint16 imageNo)
{
    if (spriteNo >= ttmSlot->numSprites[imageNo]) {
        fprintf(stderr, "Warning : grDrawSpriteFlip(): less than %d sprites loaded in slot %d\n", imageNo, spriteNo);
        return;
    }

    x += grDx; y += grDy;

    GrLayer *srcSfc = ttmSlot->sprites[imageNo][spriteNo];
    x += srcSfc->w - 1;

    for (int i=0; i < srcSfc->w; i++)
        grBlit(srcSfc, i, 0, 1, srcSfc->h, sfc, x - i, y);
}


void grClearScreen(GrLayer *sfc)
{
    // Clears the whole layer, ignores the clip rectangle (which is kept)
    int cx = sfc->clipX, cy = sfc->clipY, cw = sfc->clipW, ch = sfc->clipH;

    grResetClip(sfc);
    grFill(sfc, 0, 0, sfc->w, sfc->h, PLAT_COLOR_KEY);

    sfc->clipX = cx; sfc->clipY = cy; sfc->clipW = cw; sfc->clipH = ch;
}


// Unpacks resource data with 4 bits per pixel (high nibble first)
static void grUnpack4bpp(uint8 *out, const uint8 *in, int numPixels)
{
    for (int i=0; i < numPixels/2; i++) {
        *out++ = (in[i] & 0xf0) >> 4;
        *out++ = (in[i] & 0x0f);
    }
}


void grLoadScreen(char *strArg)
{
    if (grBackgroundSfc != NULL)
        grReleaseScreen();

    if (grSavedZonesLayer != NULL)
        grReleaseSavedLayer();

    struct TScrResource *scrResource = findScrResource(strArg);

    if ((scrResource->width % 2) == 1) {
        fprintf(stderr, "Warning: grLoadScreen(): can't manage odd widths\n");
    }

    if (scrResource->width > 640 || scrResource->height > 480) {
        fatalError("grLoadScreen(): can't manage more than 640x480 resolutions");
    }

    uint16 width  = scrResource->width;
    uint16 height = scrResource->height;

    grBackgroundSfc = grAllocLayer(width, height, 0, 0);

    uint8 *data = resourceLoadScrData(scrResource);
    grUnpack4bpp(grBackgroundSfc->pixels, data, width * height);
    free(data);
}


void grInitEmptyBackground()
{
    if (grBackgroundSfc != NULL)
        grReleaseScreen();

    if (grSavedZonesLayer != NULL)
        grReleaseSavedLayer();

    grBackgroundSfc = grAllocLayer(640, 480, 0, PLAT_COLOR_BLACK);
}


void grReleaseBmp(struct TTtmSlot *ttmSlot, uint16 bmpSlotNo)
{
    for (int i=0; i < ttmSlot->numSprites[bmpSlotNo]; i++)
        grDestroyLayer(ttmSlot->sprites[bmpSlotNo][i]);

    ttmSlot->numSprites[bmpSlotNo] = 0;
}


void grLoadBmp(struct TTtmSlot *ttmSlot, uint16 slotNo, char *strArg)
{
    if (ttmSlot->numSprites[slotNo])
        grReleaseBmp(ttmSlot, slotNo);

    struct TBmpResource *bmpResource = findBmpResource(strArg);
    uint8 *data  = resourceLoadBmpData(bmpResource);
    uint8 *inPtr = data;

    ttmSlot->numSprites[slotNo] = bmpResource->numImages;

    for (int image=0; image < bmpResource->numImages; image++) {

        if ((bmpResource->widths[image] % 2) == 1)
            fatalError("grLoadBmp(): can't manage odd widths");

        uint16 width  = bmpResource->widths[image];
        uint16 height = bmpResource->heights[image];

        GrLayer *sprite = grAllocLayer(width, height, 1, PLAT_COLOR_KEY);
        grUnpack4bpp(sprite->pixels, inPtr, width * height);
        inPtr += width * height / 2;

        ttmSlot->sprites[slotNo][image] = sprite;
    }

    free(data);
}


void grFadeOut()
{
    static int fadeOutType = 0;
    GrLayer *sfc = grScreen;
    GrLayer *tmpSfc = grNewLayer();


    grDx = grDy = 0;

    switch (fadeOutType) {

        // Circle from center
        case 0:
            for (int radius=20; radius <= 400; radius += 20) {
                grDrawCircle(tmpSfc, 320 - radius, 240 - radius,
                    radius << 1, radius << 1, 5, 5);
                grBlitAll(tmpSfc, sfc, 0, 0);
                eventsWaitTick(1);
                grPresent();
            }
            break;

        // Rectangle from center
        case 1:
            for (int i=1; i <= 20; i++) {
                grDrawRect(sfc, 320 - i*16, 240 - i*12, i*32, i*24, 5);
                eventsWaitTick(1);
                grPresent();
            }
            break;

        // Right to left
        case 2:
            for (int i=600; i >= 0; i -= 40) {
                grDrawRect(sfc, i, 0, 40, 480, 5);
                eventsWaitTick(1);
                grPresent();
            }
            break;

        // Left to right
        case 3:
            for (int i=0; i < 640; i += 40) {
                grDrawRect(sfc, i, 0, 40, 480, 5);
                eventsWaitTick(1);
                grPresent();
            }
            break;

        // Middle to left and right
        case 4:
            for (int i=0; i < 320; i += 20) {
                grDrawRect(sfc, 320+i, 0, 20, 480, 5);
                grDrawRect(sfc, 300-i, 0, 20, 480, 5);
                eventsWaitTick(1);
                grPresent();
            }
            break;
    }

    grFreeLayer(tmpSfc);

    fadeOutType = (fadeOutType + 1) % 5;
}
