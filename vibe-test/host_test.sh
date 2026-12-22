#!/bin/sh
# PIKOVIBE for the VIBE FM: the native checks (vibe-test/host_test.c says what they ask, vibe-test/random_test.c plays
# at random), with the address and undefined sanitizers under them. Needs a C compiler and pikovibe/pv_bank_data.c
# (fm1/tools/bank_c.py makes it).
#
#   sh vibe-test/host_test.sh <vibe-fm-sdk>
# SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
set -e
SDK="$(cd "${1:?usage: sh vibe-test/host_test.sh <vibe-fm-sdk>}" && pwd)"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/pikovibe-host-test"
build() {                                # build OUT FILES: them, the engine, the kits and the SDK's own C
    o="$1"; shift
    ${CC:-cc} -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
        -I"$SDK/sdk/include" -I"$SDK/sdk/src" -I"$HERE/pikovibe" -o "$o" "$@" \
        "$HERE/pikovibe/engine.c" "$HERE/pikovibe/kits.c" "$HERE/pikovibe/pv_bank_data.c" \
        "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c" -lm
}
build "$OUT" "$HERE/vibe-test/host_test.c" & one=$!
build "$OUT-random" "$HERE/vibe-test/random_test.c" "$HERE/pikovibe/main.c" & two=$!
wait $one; wait $two
# the cases side by side, as many as there are processors (NP=1: one after the other); their lines in order at the end
D="$(mktemp -d)"
trap 'rm -rf "$D"' EXIT
export OUT D
n=0
for c in "rate 48000 128" "rate 44100 127" "rate 96000 128" "rate 96000 127" "rate 96000 1" "rate 88200 33" \
         "rate 192000 255" "clock 127.5" "clock 128" "clock 87.3" "clock 127.5 96000 255" "files" "quiet" \
         "undo" "clkin 100" "clkin 127.5" "clkin 60" "clktap" "gate" "link" "stop" "hung" "taps" "tape 1" "tape 2" "tape 4" "input 48000 128" "input 44100 1" "input 96000 127" "daw" "bankkits" "xypad" "push" "first screen" \
         "first stage" "scenes" "arrows" "empty" "ab" "project" "mouse free" "mouse held" \
         "random 100 6 20" "random 106 6 20" "random 112 6 20" "random 118 6 20"; do
    n=$((n + 1))
    echo "$n $c"
done | xargs -P "${NP:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)}" -L 1 sh -c '
    n=$(printf %02d "$0")
    P="$OUT"; if [ "$1" = random ]; then P="$OUT-random"; shift; fi
    { ASAN_OPTIONS=detect_leaks=0 "$P" "$@" && : > "$D/$n.ok" || echo "FAILED: ${P##*/} $*"; } > "$D/$n.txt" 2>&1'
cat "$D"/*.txt
[ "$(ls "$D"/*.txt | wc -l)" = 46 ] && [ "$(ls "$D"/*.ok | wc -l)" = 46 ] || { echo "host_test: FAILED"; exit 1; }
echo "host_test: all 46 passed"
