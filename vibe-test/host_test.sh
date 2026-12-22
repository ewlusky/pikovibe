#!/bin/sh
# PIKOVIBE for the VIBE FM: the native checks (vibe-test/host_test.c says what they ask), with the address and
# undefined sanitizers under them. Needs a C compiler and pikovibe/pv_bank_data.c (fm1/tools/bank_c.py makes it).
#
#   sh vibe-test/host_test.sh <vibe-fm-sdk>
# SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
set -e
SDK="$(cd "${1:?usage: sh vibe-test/host_test.sh <vibe-fm-sdk>}" && pwd)"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/pikovibe-host-test"
${CC:-cc} -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
    -I"$SDK/sdk/include" -I"$SDK/sdk/src" -I"$HERE/pikovibe" -o "$OUT" "$HERE/vibe-test/host_test.c" \
    "$HERE/pikovibe/engine.c" "$HERE/pikovibe/kits.c" "$HERE/pikovibe/pv_bank_data.c" \
    "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c" -lm
for c in "rate 48000 128" "rate 44100 127" "rate 96000 128" "rate 96000 127" "rate 96000 1" "rate 88200 33" \
         "rate 192000 255" "clock 127.5" "clock 128" "clock 87.3" "clock 127.5 96000 255" "files" "quiet" \
         "undo" "clkin 100" "clkin 127.5" "clkin 60" "clktap" "gate" "link" "stop" "daw" "bankkits" "xypad" "push" "first screen" \
         "first stage"; do
    ASAN_OPTIONS=detect_leaks=0 "$OUT" $c
done
echo "host_test: all passed"
