#!/bin/bash
# Pixel-exact comparison: engine of JC-1 Mini CRT against unmodified jc_reborn.
#
#   tests/compare.sh <data folder> [frames] [seed] [date MMDDHH] [more arguments]
#
# Environment variable JC_STORY_DAY (1 to 11, default 1): story day both
# programs start with. jc_reborn stores it in $HOME/.jc_reborn, so
# every run gets its own, equally prepared home directory. That way
# parallel runs do not disturb each other either.
#
# <data folder> contains RESOURCE.MAP and RESOURCE.001 (from your own
# copy of the screensaver). Both programs run without window with a
# virtual clock, the same seed and the same date. Every frame is
# compared by checksum. Exit code 0 if all frames are equal.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
DATA="$(cd "$1" && pwd)"
FRAMES="${2:-3000}"
SEED="${3:-42}"
FAKE="${4:-061514}"
shift 4 2>/dev/null || shift $#
ARGS="$*"

REF="$HERE/refharness/build/jc_reborn_ref"
NEW="$HERE/../pc/jc1-mini-crt"
[ -x "$REF" ] || "$HERE/refharness/build.sh" >/dev/null
[ -x "$NEW" ] || make -C "$HERE/../pc" >/dev/null

OUT="$(mktemp -d)"
cd "$DATA"

# Own story state per program: same day, date = test date, so it
# does not count on at startup
DAY="${JC_STORY_DAY:-1}"
YDAY=$(python3 -c "import datetime,sys; m,d=int(sys.argv[1][:2]),int(sys.argv[1][2:4]); print((datetime.date(2001,m,d)-datetime.date(2001,1,1)).days)" "$FAKE")
for h in home-ref home-new; do
    mkdir -p "$OUT/$h"
    printf 'currentDay=%s\ndate=%s\n' "$DAY" "$YDAY" > "$OUT/$h/.jc_reborn"
done

export JC_SEED="$SEED" JC_FAKE_TIME="$FAKE" JC_MAX_FRAMES="$FRAMES"

HOME="$OUT/home-ref" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy JC_HASH="$OUT/ref.txt" \
    timeout 600 "$REF" window nosound $ARGS > /dev/null 2>&1 || true
HOME="$OUT/home-new" JC_HEADLESS=1 JC_STATS=1 JC_HASH="$OUT/new.txt" \
    timeout 600 "$NEW" window nosound $ARGS > /dev/null 2> "$OUT/stats.txt" || true

NREF=$(wc -l < "$OUT/ref.txt"); NNEW=$(wc -l < "$OUT/new.txt")
FIRST=$(diff <(cat "$OUT/ref.txt") <(cat "$OUT/new.txt") | grep -m1 '^[<>]' || true)

echo "seed=$SEED time=$FAKE day=$DAY args='$ARGS': reference $NREF frames, engine $NNEW frames"
cat "$OUT/stats.txt" | grep -E "heap|virtual" || true
if [ -z "$FIRST" ] && [ "$NREF" -eq "$NNEW" ] && [ "$NREF" -gt 0 ]; then
    echo "IDENTICAL"
    rm -rf "$OUT"
    exit 0
else
    echo "DIFFERENT, first difference: $FIRST  (hash files in $OUT)"
    exit 1
fi
