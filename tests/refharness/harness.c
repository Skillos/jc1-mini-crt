/*
 * Test harness for the UNMODIFIED jc_reborn (SDL version).
 * Gives it the same virtual clock, the same seed, the same
 * test date and the same frame checksums as the PC version of JC-1 Mini CRT,
 * so both can be compared frame by frame.
 * Only for tests/compare.sh, never shipped.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <SDL2/SDL.h>

static uint32_t vt = 0, frames = 0, maxFrames = 0;
static FILE *hashFile = NULL;
static int inited = 0;

static void hInit(void)
{
    if (inited) return;
    inited = 1;
    if (getenv("JC_MAX_FRAMES")) maxFrames = strtoul(getenv("JC_MAX_FRAMES"), NULL, 10);
    if (getenv("JC_HASH")) hashFile = fopen(getenv("JC_HASH"), "w");
}

uint32_t harnessTicks(void) { return vt; }
void harnessDelay(uint32_t ms) { vt += ms; }

unsigned int harnessSeed(void)
{
    const char *e = getenv("JC_SEED");
    return e ? (unsigned int) strtoul(e, NULL, 10) : (unsigned int) time(NULL);
}

struct tm *harnessLocalTm(void)
{
    static struct tm fake;
    const char *env = getenv("JC_FAKE_TIME");
    if (env && strlen(env) == 6) {
        int v = atoi(env);
        memset(&fake, 0, sizeof(fake));
        fake.tm_year = 2001 - 1900;
        fake.tm_mon = v / 10000 - 1;
        fake.tm_mday = (v / 100) % 100;
        fake.tm_hour = v % 100;
        mktime(&fake);
        return &fake;
    }
    time_t t = time(NULL);
    return localtime(&t);
}

int harnessUpdate(SDL_Window *w)
{
    hInit();
    SDL_Surface *s = SDL_GetWindowSurface(w);
    frames++;
    if (hashFile) {
        uint64_t h = 1469598103934665603ULL;
        SDL_LockSurface(s);
        for (int y = 0; y < 480; y++)
            for (int x = 0; x < 640; x++) {
                Uint32 px = *(Uint32 *) ((Uint8 *) s->pixels + y * s->pitch + x * 4);
                Uint8 c[3];
                SDL_GetRGB(px, s->format, &c[0], &c[1], &c[2]);
                for (int i = 0; i < 3; i++) { h ^= c[i]; h *= 1099511628211ULL; }
            }
        SDL_UnlockSurface(s);
        fprintf(hashFile, "%u %016llx\n", frames, (unsigned long long) h);
    }
    if (getenv("JC_DUMP_DIR")) {
        char name[512];
        snprintf(name, sizeof(name), "%s/frame%06u.ppm", getenv("JC_DUMP_DIR"), frames);
        FILE *f = fopen(name, "wb");
        if (f) {
            fprintf(f, "P6\n640 480\n255\n");
            for (int y = 0; y < 480; y++)
                for (int x = 0; x < 640; x++) {
                    Uint32 px = *(Uint32 *) ((Uint8 *) s->pixels + y * s->pitch + x * 4);
                    Uint8 c[3];
                    SDL_GetRGB(px, s->format, &c[0], &c[1], &c[2]);
                    fwrite(c, 1, 3, f);
                }
            fclose(f);
        }
    }
    if (maxFrames && frames >= maxFrames) {
        if (hashFile) fclose(hashFile);
        exit(0);
    }
    return 0;
}
