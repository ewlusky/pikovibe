#!/bin/sh
# SPDX-License-Identifier: MIT
# PIKOVIBE, FM-1 edition: fm1/app built with fm1-base (github.com/charlesvestal/fm1-base, MPL-2.0) at a pinned
# commit, with the felucca-bsp commit that fm1-base itself pins.
#   fm1/build.sh bank        fm1/bank/bank.bin as C (fm1/app/pv_bank_data.c): every other step does it first
#   fm1/build.sh check       the control map's check (tools/check_map.py), the kit library's (tools/kitlib.py), the
#                            kit page's (tools/yours_check.mjs) and the engine's bench tests (test/test_engine.py):
#                            a C compiler, Node and Python 3 with numpy; no FM-1, no toolchain
#   fm1/build.sh prepare     fetch fm1-base and felucca-bsp into fm1/work/fm1-base (once)
#   fm1/build.sh host        prepare, then the app in fm1-base's host simulator: a C compiler and Python 3 with
#                            Pillow. It runs the scripts in fm1/app/tests, and those tools/pvu.py makes (YOURS from
#                            a computer): the log, the screenshots and the recordings are in fm1/out/host. Then forty
#                            random players (test/random_player.py), on the same simulator with the sanitizers in it
#   fm1/build.sh [package]   prepare, then the FM-1 package: fm1/out/pikovibe-fm1-<version>.fwsc. It needs
#                            JieLi's toolchain (Linux x86-64): fm1-base's tools/setup_toolchain.sh fetches it, pinned
#                            by hash; .github/workflows/fm1-build.yml does all of it on GitHub
# PIKOVIBE_FM1_VERSION sets the release's version (X.Y). A release needs fm1/docs/screen.png (the hubs' card);
# without it the build is a development build (identity FM-1_95100).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PIN=a62027dd80f663e1bec8e22662c8343872d76cb8
BSP_PIN=135fe4ba3ae1c7988a0c95e41eda4cf22d556844
VERSION="${PIKOVIBE_FM1_VERSION:-4.5}"
B="${FM1_BASE_DIR:-$HERE/work/fm1-base}"
MODE="${1:-package}"

fetch_pin() {    # DIR URL COMMIT: that commit alone, checked
    if [ ! -e "$1/.git" ]; then
        mkdir -p "$1"
        git -C "$1" init -q
        git -C "$1" fetch -q --depth 1 "$2" "$3"
        git -C "$1" checkout -q FETCH_HEAD
    fi
    [ "$(git -C "$1" rev-parse HEAD)" = "$3" ] || { echo "fm1/build.sh: $1 is not at $3" >&2; exit 1; }
}

prepare() {
    fetch_pin "$B" https://github.com/charlesvestal/fm1-base "$PIN"
    fetch_pin "$B/bsp" https://github.com/hugelton/felucca-bsp "$BSP_PIN"
    echo "fm1/build.sh: fm1-base $PIN with felucca-bsp $BSP_PIN in $B"
}

bank() {         # the bank as a C array, 4-byte aligned (the engine reads its 32-bit fields in place)
    "${PYTHON:-python3}" "$HERE/tools/bank_c.py" "$HERE/bank/bank.bin" "$HERE/app/pv_bank_data.c"
}

py() {           # fm1-base's own Python (its .venv, from tools/setup_toolchain.sh) when it is there
    if [ -x "$B/.venv/bin/python" ]; then echo "$B/.venv/bin/python"; else echo "${PYTHON:-python3}"; fi
}

case "$MODE" in
bank)
    bank ;;
check)
    sh "$HERE/app/dicebox-check.sh"     # dicebox (app/db_*.h): copies of ewlusky/fingerpaint dicebox/, never edited here
    "${PYTHON:-python3}" "$HERE/tools/check_map.py"
    "${PYTHON:-python3}" "$HERE/tools/kitlib.py" check "$HERE/kits"   # the kit library: each file is its index's
    node "$HERE/tools/yours_check.mjs"  # the kit page's core (tools/yours.html) against tools/pvu.py, and the library
    "${PYTHON:-python3}" "$HERE/test/test_engine.py" ;;
prepare)
    prepare ;;
host)
    prepare
    bank
    (cd "$HERE" && CC="$HERE/test/cc-san.sh" "$(py)" "$B/tools/build.py" app --host 2>/dev/null)
    mv "$HERE/app/build/host/pikovibe_host" "$HERE/app/build/pikovibe_san"
    (cd "$HERE" && "$(py)" "$B/tools/build.py" app --host)
    OUT="$HERE/out/host"
    rm -rf "$OUT"
    mkdir -p "$OUT/gen"
    # (scripts made here: YOURS from a computer, every frame as the kit page sends it, from the bank; and the scenes
    # put back, from app/pv_map.h)
    "$(py)" "$HERE/tools/pvu.py" hostscript "$HERE/bank/bank.bin" > "$OUT/gen/16_yours_pc.txt"
    "$(py)" "$HERE/tools/pvu.py" scenescript "$HERE/bank/bank.bin" > "$OUT/gen/17_scenes_pc.txt"
    for t in "$HERE"/app/tests/*.txt "$OUT"/gen/*.txt; do
        n=$(basename "$t" .txt)
        mkdir -p "$OUT/$n"
        echo "== $n" | tee -a "$OUT/host.log"
        "$HERE/app/build/host/pikovibe_host" "$t" "$OUT/$n" 2>&1 | tee -a "$OUT/host.log" || true
    done
    # (the take that script read back from kit 10, READ by READ: its answers as they went out become the .pvu the kit
    # page would save, and that is checked as the FM-1 checks a kit)
    "$(py)" "$HERE/tools/pvu.py" unlog "$OUT/16_yours_pc/tape.syx" "$OUT/16_yours_pc/tape.pvu" 2>&1 | tee -a "$OUT/host.log" || true
    "$(py)" "$HERE/tools/wavstat.py" "$OUT"/*/*.wav | tee -a "$OUT/host.log"
    n=$(grep -c '^host: ' "$OUT/host.log" || true)
    want=$(ls "$HERE"/app/tests/*.txt "$OUT"/gen/*.txt | wc -l)
    if grep -q '^FAIL' "$OUT/host.log" || [ "$n" != "$want" ]; then
        echo "fm1/build.sh: the host simulator's checks failed ($n of $want scripts ran to their end):" >&2
        grep '^FAIL' "$OUT/host.log" >&2 || true
        exit 1
    fi
    # (scripts in their first build: run and shown, with the sanitizers too, their checks not counted yet. The kit
    # library, each kit sent as the kit page sends it; and YOURS from a computer with what a kit that has come whole
    # does from 4.5: it is the kit in hand, at its own tempo)
    mkdir -p "$OUT/try"
    "$(py)" "$HERE/tools/kitlib.py" hostscript "$HERE/kits" "$HERE/bank/bank.bin" > "$OUT/try/18_library.txt"
    "$(py)" "$HERE/tools/pvu.py" hostscript "$HERE/bank/bank.bin" --go > "$OUT/try/16_yours_pc_go.txt"
    for t in "$OUT"/try/*.txt; do
        n=$(basename "$t" .txt)
        mkdir -p "$OUT/try/$n" "$OUT/try/${n}_san"
        echo "== on trial: $n"
        "$HERE/app/build/host/pikovibe_host" "$t" "$OUT/try/$n" 2>&1 | grep -v '^sysex\|^F0' | sed 's/^FAIL/(trial) FAIL/' || true
        echo "== on trial, with the sanitizers: $n"
        "$HERE/app/build/pikovibe_san" "$t" "$OUT/try/${n}_san" 2>&1 | grep -v '^  ok\|^sysex\|^F0' | sed 's/^FAIL/(trial) FAIL/' || true
    done
    echo "== random players (test/random_player.py)"
    rc=0
    "$(py)" "$HERE/test/random_player.py" "$HERE/app/build/pikovibe_san" "$OUT/random" 0 40 30 > "$OUT/random.log" 2>&1 || rc=$?
    cat "$OUT/random.log"
    [ "$rc" = 0 ] || { echo "fm1/build.sh: a random player found something (its script is in $OUT/random)" >&2; exit 1; }
    echo "fm1/build.sh: $want scripts and 40 random players, every check passed" ;;
package)
    prepare
    bank
    rm -f "$HERE"/app/build/*.fwsc
    mkdir -p "$HERE/out"
    if [ -f "$HERE/docs/screen.png" ]; then
        (cd "$HERE" && "$(py)" "$B/tools/build.py" app --release "$VERSION")
        cp "$HERE/app/build/pikovibe-$VERSION.fwsc" "$HERE/out/pikovibe-fm1-$VERSION.fwsc"
    else
        (cd "$HERE" && "$(py)" "$B/tools/build.py" app)
        cp "$HERE/app/build/pikovibe.fwsc" "$HERE/out/pikovibe-fm1-dev.fwsc"
    fi
    ls -l "$HERE"/out/*.fwsc
    sha256sum "$HERE"/out/*.fwsc 2>/dev/null || shasum -a 256 "$HERE"/out/*.fwsc ;;
*)
    echo "usage: fm1/build.sh [bank|check|prepare|host|package]" >&2; exit 2 ;;
esac
