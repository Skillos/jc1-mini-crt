#!/bin/bash
# Builds the reference jc_reborn with a built-in test harness.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../../reference"
OUT="$HERE/build"
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$SRC"/*.c "$SRC"/*.h "$HERE/harness.c" "$OUT"/
rm "$OUT/extract_walk_data.c"
cd "$OUT"
python3 - <<'PY'
import re
def sub(f, a, b, count=None):
    s = open(f).read()
    if a not in s: raise SystemExit(f"pattern not found in {f}: {a}")
    s = s.replace(a, b) if count is None else s.replace(a, b, count)
    open(f, 'w').write(s)
proto = '#include <SDL2/SDL.h>\nuint32_t harnessTicks(void); void harnessDelay(uint32_t); unsigned int harnessSeed(void); struct tm *harnessLocalTm(void); int harnessUpdate(SDL_Window*);\n'
for f in ['graphics.c', 'events.c']:
    sub(f, '#include <SDL2/SDL.h>\n', proto, 1)
sub('graphics.c', 'SDL_UpdateWindowSurface(sdl_window)', 'harnessUpdate(sdl_window)')
# Redrawing after window events is not a new frame: do not count it
# (the SDL dummy driver reports several such events at startup)
sub('graphics.c', 'void grRefreshDisplay()\n{\n    harnessUpdate(sdl_window);', 'void grRefreshDisplay()\n{\n    SDL_UpdateWindowSurface(sdl_window);')
sub('graphics.c', 'srand(time(NULL))', 'srand(harnessSeed())')
sub('events.c', 'SDL_GetTicks()', 'harnessTicks()')
sub('events.c', 'SDL_Delay(5)', 'harnessDelay(5)')
s = open('utils.c').read()
s = s.replace('#include "mytypes.h"', '#include "mytypes.h"\nstruct tm *harnessLocalTm(void);', 1)
s = re.sub(r'gettimeofday\(&tv, NULL\);\s*localTime = localtime\(&tv.tv_sec\);', 'localTime = harnessLocalTm(); (void) tv;', s)
open('utils.c', 'w').write(s)
PY
gcc -O2 -std=gnu99 -w -o jc_reborn_ref *.c -lSDL2
echo "built $OUT/jc_reborn_ref"
