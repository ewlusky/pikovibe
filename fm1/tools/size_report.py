#!/usr/bin/env python3
"""PIKOVIBE for the FM-1 - what the image is made of, from the build's own files: the listing fm1-base's tools/build.py
writes (fm1/app/build/pikovibe.dis) and its sizes.json. The largest pieces of the code by name, what each section
holds, and how much of the app's slot is left: a feature's cost in flash is in the log of the build that adds it.
It reads and prints, and nothing more: whatever it finds, or does not find, it ends well and the build goes on.

  python3 fm1/tools/size_report.py [BUILD_DIR [HOW_MANY]]
SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky)."""
import json
import os
import re
import sys

FN = re.compile(r"^([A-Za-z_$][\w.$]*):\s*$")                 # (fm1-base's tools/stack_depth.py reads the listing so)
INS = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)")
SECT = re.compile(r"^Disassembly of section ([^:]+):")


def pieces(text):
    """[(bytes, name, section)]: each label of the listing with what lies between it and the next one"""
    out, sect, name, start, end = [], "?", None, 0, 0

    def close(upto):
        if name is not None and upto > start:
            out.append((upto - start, name, sect))

    for line in text.splitlines():
        m = INS.match(line)
        if m:
            at = int(m.group(1), 16)
            if name is not None and start < 0:
                start = at
            end = at + len(m.group(2)) // 3
            continue
        m = FN.match(line)
        if m and not m.group(1).startswith((".L", "$")):
            close(end)
            name, start = m.group(1), -1
            continue
        m = SECT.match(line)
        if m:
            close(end)
            name, sect = None, m.group(1)
    close(end)
    return out


def report(build, many):
    name = next((f for f in sorted(os.listdir(build)) if f.endswith(".dis") and f != "loader.dis"), None)
    if not name:
        print(f"size_report: no listing in {build}")
        return
    with open(os.path.join(build, name), errors="replace") as f:
        got = pieces(f.read())
    by = {}
    for n, _, s in got:
        by[s] = by.get(s, 0) + n
    print(f"size_report: {name}: {len(got)} named pieces of code, {sum(by.values()):,} B in all ("
          + ", ".join(f"{s} {n:,} B" for s, n in sorted(by.items(), key=lambda v: -v[1])) + ")")
    print(f"size_report: the {min(many, len(got))} largest:")
    for n, fn, s in sorted(got, reverse=True)[:many]:
        print(f"  {n:8,} B  {fn}  ({s})")
    try:
        with open(os.path.join(build, "sizes.json")) as f:
            z = json.load(f)
        print(f"size_report: the image {z['flash']:,} B of the app's {z['app_slot']:,} B: {z['app_slot'] - z['flash']:,} B free; "
              f"the code in RAM {z.get('ramtext', 0):,} B, .data and .bss {z.get('ram', 0):,} B, the pool {z.get('pool', 0):,} B")
    except (OSError, ValueError, KeyError, TypeError) as e:
        print(f"size_report: no sizes.json to read ({type(e).__name__})")


if __name__ == "__main__":
    try:
        here = os.path.dirname(os.path.abspath(__file__))
        report(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "app", "build"),
               int(sys.argv[2]) if len(sys.argv) > 2 else 30)
    except Exception as e:                                   # (a report: it never stops a build)
        print(f"size_report: nothing to report ({type(e).__name__}: {e})")
    sys.exit(0)
