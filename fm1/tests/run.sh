#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# PIKOVIBE FM-1 edition on this computer: Dinghy's host harness (tests/host.c) runs the firmware unchanged, a script
# presses the keys, and report.py says what was heard and seen. Called by fm1/build.sh host.
#   fm1/tests/run.sh DINGHY_DIR
# Twice: a plain build (sound, screens, expectations) and one with the address and undefined-behaviour sanitizers
# (the same scripts and three random ones: nothing may read or write out of bounds, overflow or divide by zero).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
D="$1"
[ -f "$D/firmware/src/dinghy.c" ] || { echo "usage: fm1/tests/run.sh DINGHY_DIR (after fm1/build.sh prepare)" >&2; exit 2; }
cd "$D"
OUT=build/host
mkdir -p "$OUT"
rm -f "$OUT"/*.ppm "$OUT"/*.wav "$OUT"/*.log
CF="-Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"${PIKOVIBE_FM1_VERSION:-0.9}\" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen"
CC="${CC:-cc}"
echo "== compile: plain"
$CC -O2 $CF -o "$OUT/pikovibe" firmware/src/dinghy.c
echo "== compile: with sanitizers"
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $CF -o "$OUT/pikovibe-san" firmware/src/dinghy.c
fail=0
for s in "$HERE"/scripts/*.txt; do
    n=$(basename "$s" .txt)
    echo "== $n"
    timeout 300 "$OUT/pikovibe" "$OUT/$n" "$s" > "$OUT/$n.log" 2>&1 || { echo "RUN FAILED: $n"; fail=1; }
    grep -v "screen ->" "$OUT/$n.log" || true
    python3 "$HERE/report.py" "$OUT/$n" "$s" || fail=1
done
echo "== instructions per sample (Linux perf counter, if this machine allows it)"
DINGHY_PERF=1 "$OUT/pikovibe" "$OUT/perf" "$HERE/scripts/03-tape.txt" 2>&1 | grep "^perf" || echo "(no perf counter here)"
export ASAN_OPTIONS=detect_leaks=0
for s in "$HERE"/scripts/*.txt; do
    n=$(basename "$s" .txt)
    echo "== sanitizers: $n"
    timeout 600 "$OUT/pikovibe-san" "$OUT/san-$n" "$s" > "$OUT/san-$n.log" 2>&1 || { echo "SANITIZER RUN FAILED: $n"; tail -n 40 "$OUT/san-$n.log"; fail=1; }
done
for seed in 1 2 3 4; do
    echo "== sanitizers: random panel and MIDI, seed $seed"
    python3 "$HERE/gen_stress.py" "$seed" 45 > "$OUT/stress-$seed.txt"
    timeout 900 "$OUT/pikovibe-san" "$OUT/stress-$seed" "$OUT/stress-$seed.txt" > "$OUT/stress-$seed.log" 2>&1 \
        || { echo "SANITIZER RUN FAILED: seed $seed"; tail -n 40 "$OUT/stress-$seed.log"; fail=1; }
    python3 "$HERE/report.py" "$OUT/stress-$seed" "$OUT/stress-$seed.txt" --brief || fail=1
done
[ "$fail" = 0 ] && echo "PIKOVIBE FM-1: ALL HOST TESTS PASSED" || echo "PIKOVIBE FM-1: SOME HOST TESTS FAILED"
exit "$fail"
