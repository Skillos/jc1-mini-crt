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
 *  Changed areas: every layer of the picture remembers where it was
 *  drawn on since the last frame (dirty) and where anything lies at all
 *  (content). grUpdateDisplay() only recomposes this rectangle and
 *  reports it via platPresentArea(). Outside, the result is the same
 *  as in the previous frame (same layers and order, blitting the same
 *  pixels again changes nothing), so it stays pixel identical.
 *  On the PC, JC_CHECK_AREA=1 checks every frame against the full
 *  composition.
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

static GrBox grPending;                       // recompose (freed layers, fade out)
static GrBox grArea;                          // for platPresentArea()
static int grCheckArea = 0;                   // JC_CHECK_AREA

#define GR_MAX_LIST (MAX_TTM_THREADS + 3)
static const GrLayer *grPrevList[GR_MAX_LIST];  // layers of the previous frame
static GrBox grPrevContent[GR_MAX_LIST];
static int grPrevCount = 0;

GrLayer *grBackgroundSfc = NULL;

int grDx = 0;
int grDy = 0;
int grWindowed = 0;
int grUpdateDelay = 0;


/* ---------------------------------------------------------------------
 *  Basic layer functions (replacement for SDL_Surface)
 * --------------------------------------------------------------------- */

static const GrBox grEmpty = { 0, 0, 0, 0 };
static const GrBox grFull  = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };


static void grBoxAdd(GrBox *b, int x0, int y0, int x1, int y1)
{
    if (x0 >= x1 || y0 >= y1)
        return;
    if (b->x0 >= b->x1) {
        b->x0 = x0; b->y0 = y0; b->x1 = x1; b->y1 = y1;
        return;
    }
    if (x0 < b->x0) b->x0 = x0;
    if (y0 < b->y0) b->y0 = y0;
    if (x1 > b->x1) b->x1 = x1;
    if (y1 > b->y1) b->y1 = y1;
}


static void grBoxUnion(GrBox *b, const GrBox *o)
{
    grBoxAdd(b, o->x0, o->y0, o->x1, o->y1);
}


// An area of a layer was written
static inline void grMark(GrLayer *l, int x0, int y0, int x1, int y1)
{
    if (l->track) {
        grBoxAdd(&l->dirty, x0, y0, x1, y1);
        grBoxAdd(&l->content, x0, y0, x1, y1);
    }
}


static GrLayer *grAllocLayer(int w, int h, int hasKey, uint8 fill)
{
    GrLayer *l = safe_malloc(sizeof(GrLayer));
    l->pixels = safe_malloc((size_t) w * h);
    l->w = w;
    l->h = h;
    l->hasKey = hasKey;
    l->clipX = 0; l->clipY = 0; l->clipW = w; l->clipH = h;
    l->track = 0;
    l->dirty = grEmpty;
    l->content = grEmpty;
    memset(l->pixels, fill, (size_t) w * h);
    return l;
}


// Layer of the picture: without transparency something lies everywhere
static GrLayer *grAllocTracked(int w, int h, int hasKey, uint8 fill)
{
    GrLayer *l = grAllocLayer(w, h, hasKey, fill);
    l->track = 1;
    if (!hasKey)
        grBoxAdd(&l->content, 0, 0, w, h);
    return l;
}


static void grDestroyLayer(GrLayer *l)
{
    if (l == NULL)
        return;
    if (l->track) {
        // what it showed must be recomposed
        grBoxUnion(&grPending, &l->content);
        grBoxUnion(&grPending, &l->dirty);
    }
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

    grMark(dst, dx, dy, dx + w, dy + h);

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

    grMark(dst, x, y, x2, y2);

    for (int row=y; row < y2; row++)
        if (x2 > x)
            memset(dst->pixels + row * dst->w + x, color, x2 - x);
}


static void grPresent()
{
    platPresent(grScreen->pixels, (const uint8 (*)[3]) grPalette);
    grPending = grFull;     // e.g. fade out: grScreen was written directly
}


static void grPresentArea()
{
    platPresentArea(grScreen->pixels, (const uint8 (*)[3]) grPalette,
                    grArea.x0, grArea.y0, grArea.x1, grArea.y1);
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
    if (x < sfc->w && y < sfc->h && x < 640 && y < 480) {
        sfc->pixels[y * sfc->w + x] = color;
        grMark(sfc, x, y, x + 1, y + 1);
    }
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
    grCheckArea = getenv("JC_CHECK_AREA") != NULL;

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


// JC-1 Mini CRT: layers of the picture in drawing order
static int grCollect(const GrLayer **list, struct TTtmThread *ttmThreads,
                     struct TTtmThread *ttmHolidayThread)
{
    int n = 0;

    if (grBackgroundSfc != NULL)
        list[n++] = grBackgroundSfc;
    if (grSavedZonesLayer != NULL)
        list[n++] = grSavedZonesLayer;
    for (int i=0; i < MAX_TTM_THREADS; i++)
        if (ttmThreads[i].isRunning)
            list[n++] = ttmThreads[i].ttmLayer;
    if (ttmHolidayThread != NULL)
        if (ttmHolidayThread->isRunning)
            list[n++] = ttmHolidayThread->ttmLayer;
    return n;
}


static int grInList(const GrLayer *l, const GrLayer **list, int n)
{
    for (int i=0; i < n; i++)
        if (list[i] == l)
            return 1;
    return 0;
}


// Put all layers within rectangle b onto dst (like the original, only clipped)
static void grCompose(GrLayer *dst, const GrLayer **list, int n, const GrBox *b)
{
    int w = b->x1 - b->x0, h = b->y1 - b->y0;

    for (int i=0; i < n; i++)
        grBlit(list[i], b->x0, b->y0, w, h, dst, b->x0, b->y0);
}


void grUpdateDisplay(struct TTtmThread *ttmBackgroundThread,
                     struct TTtmThread *ttmThreads,
                     struct TTtmThread *ttmHolidayThread)
{
    uint32 t0 = platTicks();       // JC-1 Mini CRT: speed measurement
    const GrLayer *list[GR_MAX_LIST];
    int n = grCollect(list, ttmThreads, ttmHolidayThread);

    // What has changed since the previous frame?
    GrBox area = grPending;
    grPending = grEmpty;
    for (int i=0; i < n; i++) {
        GrLayer *l = (GrLayer *) list[i];
        grBoxUnion(&area, &l->dirty);
        if (!grInList(l, grPrevList, grPrevCount))
            grBoxUnion(&area, &l->content);     // newly shown
    }
    for (int i=0; i < grPrevCount; i++)
        if (!grInList(grPrevList[i], list, n))
            grBoxUnion(&area, &grPrevContent[i]);   // no longer shown
    for (int i=0; i < n; i++)
        ((GrLayer *) list[i])->dirty = grEmpty;

    if (area.x0 < 0) area.x0 = 0;
    if (area.y0 < 0) area.y0 = 0;
    if (area.x1 > SCREEN_WIDTH)  area.x1 = SCREEN_WIDTH;
    if (area.y1 > SCREEN_HEIGHT) area.y1 = SCREEN_HEIGHT;
    if (area.x0 >= area.x1 || area.y0 >= area.y1)
        area = grEmpty;

    GrLayer *full = NULL;
    if (grCheckArea) {
        full = grAllocLayer(SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0);
        memcpy(full->pixels, grScreen->pixels, SCREEN_WIDTH * SCREEN_HEIGHT);
        grCompose(full, list, n, &grFull);
    }

    // Blit the background, the saved zones and each thread's layer,
    // here only within the changed area
    if (area.x1 > area.x0)
        grCompose(grScreen, list, n, &area);

    if (full) {
        if (memcmp(full->pixels, grScreen->pixels, SCREEN_WIDTH * SCREEN_HEIGHT))
            fatalError("JC_CHECK_AREA: area compose differs from full compose");
        grDestroyLayer(full);
    }

    for (int i=0; i < n; i++)
        grPrevContent[i] = list[i]->content;
    memcpy(grPrevList, list, sizeof(list[0]) * n);
    grPrevCount = n;
    grArea = area;

    uint32 t1 = platTicks();

    // Wait for the tick ...
    eventsWaitTick(grUpdateDelay);

    // ... and refresh the display
    uint32 t2 = platTicks();
    grPresentArea();
    eventsAddParts(t1 - t0, platTicks() - t2);
}


GrLayer *grNewLayer()
{
    return grAllocTracked(640, 480, 1, PLAT_COLOR_KEY);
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
    memset(sfc->pixels, PLAT_COLOR_KEY, (size_t) sfc->w * sfc->h);

    // Afterwards nothing lies on a transparent layer
    if (sfc->track) {
        if (sfc->hasKey) {
            grBoxUnion(&sfc->dirty, &sfc->content);
            sfc->content = grEmpty;
        }
        else
            grBoxAdd(&sfc->dirty, 0, 0, sfc->w, sfc->h);
    }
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

    grBackgroundSfc = grAllocTracked(width, height, 0, 0);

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

    grBackgroundSfc = grAllocTracked(640, 480, 0, PLAT_COLOR_BLACK);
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
