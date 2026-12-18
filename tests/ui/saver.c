/*
 *  JC-1 Mini CRT: runs a screensaver on the PC (without window),
 *  saves single frames as PPM and measures the time per frame.
 *
 *  Build and run (from tests/ui):
 *    gcc -O2 -o saver saver.c ../../ui/[a-z]*.c ../../ui/savers/[a-z]*.c -lm
 *    ./saver <key> <output folder> [seconds] [night]
 *
 *  Licence: GNU GPL v3 or later.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../../ui/screens.h"
#include "../../ui/gfx.h"

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "Usage: saver <key> <folder> [seconds] [night]\n");
        return 1;
    }
    const Saver *sv = screensSaver(screensIndex(argv[1]));
    if (!sv) {
        fprintf(stderr, "unknown: %s\n", argv[1]);
        return 1;
    }
    int seconds = argc > 3 ? atoi(argv[3]) : 10;
    int night = argc > 4 ? atoi(argv[4]) : 0;

    static uint8_t pal[256][3];
    gfxFb = screensFrame();
    gfxSeed(42);
    sv->start();

    time_t now = 1797261180;
    struct tm lt;
    localtime_r(&now, &lt);

    clock_t total = 0;
    int frames = 0;
    for (uint32_t t=0; t <= (uint32_t) seconds * 1000; t += 33) {
        lt.tm_sec = (t / 1000) % 60;
        clock_t c0 = clock();
        int n = sv->draw(pal, t, &lt, night);
        total += clock() - c0;
        frames++;
        if (t % 5000 < 33 || t + 33 > (uint32_t) seconds * 1000) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s_%05u.ppm", argv[2], argv[1], t / 1000);
            FILE *f = fopen(path, "wb");
            fprintf(f, "P6\n640 480\n255\n");
            for (int i=0; i < 640 * 480; i++) {
                if (gfxFb[i] >= n) { fprintf(stderr, "colour %d >= %d\n", gfxFb[i], n); return 1; }
                fwrite(pal[gfxFb[i]], 1, 3, f);
            }
            fclose(f);
        }
    }
    sv->stop();
    printf("%s: %.2f ms per frame on the PC\n", argv[1], 1000.0 * total / CLOCKS_PER_SEC / frames);
    return 0;
}
