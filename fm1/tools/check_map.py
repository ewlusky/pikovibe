#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PIKOVIBE for the FM-1: the one-job-per-control check, and the manual's tables.

Everything a control does is written once, in app/pv_map.h. This script reads that file and fails when
  - a setting is listed twice, two settings share a knob of a page, two knobs of a page share a name, or two of the
    settings on the five front pages and the top row share a name anywhere;
  - a front page has an empty knob, a list has the wrong number of names, a default is out of range;
  - the engine and the firmware never read a setting;
  - a button or a knob of the FM-1 is missing from the tables or listed twice, a button has no job, or one action is
    on two buttons;
  - the firmware (app/app.c) handles an action in two places or in none, or reads the knobs or the buttons anywhere
    but through the tables;
  - a pad has no page of its own, or says it answers pressure on a key that has none;
  - the manual's tables (README.md, between the map:begin and map:end marks) are not the ones this file gives.
That each setting changes the sound, and no two in the same way, is measured by test/test_engine.py ("controls").

    check_map.py           check; exit 1 and say why when something is wrong
    check_map.py --write   write the manual's tables into README.md first
After a clean check it checks itself: it breaks each rule in a copy of the files and makes sure that it would say so."""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FM1 = os.path.dirname(HERE)
APP = os.path.join(FM1, "app")
README = os.path.join(FM1, "README.md")

BUTTONS = ["B_FX", "B_SEL", "B_ENV", "B_LFO", "B_EDIT", "B_GLO", "B_HOME", "B_SAVE", "B_ARP", "B_SEQ", "B_PLAY",
           "B_REC", "B_OCTDN", "B_OCTUP"]                      # fm1-base include/plat.h
KNOBS = ["EN_SELECT", "EN_ALGO", "EN_PRESET", "EN_K1", "EN_K2", "EN_K3", "EN_K4"]
FRONT = ["PG_TOP", "PG_PLAY", "PG_GHOST", "PG_FEEL", "PG_SLICE", "PG_TAPE"]

errors = []


def bad(msg):
    errors.append(msg)


def macro(text, name):
    """the X(...) rows of #define name(X): each a list of its arguments, strings unquoted"""
    body = re.search(r"#define %s\(X\)((?:[^\n]*\\\n)*[^\n]*\n)" % name, text).group(1)
    rows, i = [], 0
    while True:
        i = body.find("X(", i)
        if i < 0:
            break
        i += 2
        args, cur, depth, q = [], "", 0, False
        while True:
            ch = body[i]
            if q:
                if ch == "\\":
                    cur += body[i + 1]
                    i += 2
                    continue
                if ch == '"':
                    q = False
                else:
                    cur += ch
            elif ch == '"':
                q = True
            elif ch == "(":
                depth += 1
                cur += ch
            elif ch == ")":
                if depth == 0:
                    args.append(cur.strip())
                    i += 1
                    break
                depth -= 1
                cur += ch
            elif ch == "," and depth == 0:
                args.append(cur.strip())
                cur = ""
            else:
                cur += ch
            i += 1
        rows.append(args)
    return rows


def value_text(p, v):
    kind = p["kind"]
    if kind in ("PK_BI", "PK_ST"):
        return "%+d" % v if v else "0"
    if kind == "PK_LIST":
        return p["list"].split("|")[v]
    if kind == "PK_NOTE":
        return ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"][v % 12] + str(v // 12 - 1)
    return str(v)


def range_text(p):
    if p["kind"] == "PK_LIST":
        return ", ".join(p["list"].split("|"))
    if p["kind"] == "PK_NAME":
        return "the breaks"
    return "%s to %s" % (value_text(p, p["lo"]), value_text(p, p["hi"]))


def check(text, app, engine, doc):
    """every rule against these texts: the list of what is wrong, the manual's tables, a line for when nothing is"""
    del errors[:]
    pages = [dict(id=r[0], name=r[1], button=r[2]) for r in macro(text, "PV_PAGES")]
    params = [dict(id=r[0], page=r[1], slot=int(r[2]), name=r[3], kind=r[4], lo=int(r[5]), hi=int(r[6]), dflt=int(r[7]),
                   list=r[8], help=r[9]) for r in macro(text, "PV_PARAMS")]
    actions = [r[0] for r in macro(text, "PV_ACTIONS")]
    buttons = [dict(btn=r[0], name=r[1], tap=r[2], held=r[3], hold=r[4], text=r[5]) for r in macro(text, "PV_BUTTONS")]
    knobs = [dict(enc=r[0], name=r[1], job=r[2], arg=r[3], text=r[4]) for r in macro(text, "PV_KNOBS")]
    pads = [dict(id=r[0], page=r[1], name=r[2], tag=r[3], what=r[4], press=r[5]) for r in macro(text, "PV_PADS")]
    panel = macro(text, "PV_PANEL")
    npress = int(re.search(r"#define PV_PRESS_PADS (\d+)", text).group(1))
    page_ids = [p["id"] for p in pages]

    # ---- the settings
    app_reads = re.sub(r"PK_FACTORY\[\] = \{.*?\n\};", "", app, flags=re.S)   # (a factory scene's value is not a reader)
    seen, at, names = set(), {}, {}
    for p in params:
        if p["id"] in seen:
            bad("%s is listed twice" % p["id"])
        seen.add(p["id"])
        if p["page"] not in page_ids:
            bad("%s is on %s, which is not a page" % (p["id"], p["page"]))
        top = 2 if p["page"] == "PG_TOP" else 3
        if not 0 <= p["slot"] <= top:
            bad("%s: knob %d of %s does not exist" % (p["id"], p["slot"] + 1, p["page"]))
        key = (p["page"], p["slot"])
        if key in at:
            bad("%s and %s are both on knob %d of %s" % (at[key], p["id"], p["slot"] + 1, p["page"]))
        at[key] = p["id"]
        key = (p["page"], p["name"])
        if key in names:
            bad("%s and %s are both called %s on %s" % (names[key], p["id"], p["name"], p["page"]))
        names[key] = p["id"]
        if not p["lo"] <= p["dflt"] <= p["hi"]:
            bad("%s: its default %d is outside %d..%d" % (p["id"], p["dflt"], p["lo"], p["hi"]))
        if p["kind"] == "PK_LIST" and len(p["list"].split("|")) != p["hi"] - p["lo"] + 1:
            bad("%s: %d names for %d values" % (p["id"], len(p["list"].split("|")), p["hi"] - p["lo"] + 1))
        if not p["help"]:
            bad("%s: the manual has nothing to say about it" % p["id"])
        if not re.search(r"\b%s\b" % p["id"], engine) and not re.search(r"\b%s\b" % p["id"], app_reads):
            bad("%s is read by nobody (pv_engine.c, app.c)" % p["id"])
    front = {}
    for p in params:
        if p["page"] in FRONT:
            if p["name"] in front:
                bad("%s and %s are both called %s on the front pages" % (front[p["name"]], p["id"], p["name"]))
            front[p["name"]] = p["id"]
    for pg in FRONT[1:]:
        for slot in range(4):
            if (pg, slot) not in at:
                bad("%s: knob %d does nothing" % (pg, slot + 1))
    pad_names = {p["name"] for p in pads}
    for name in front:
        if name in pad_names:
            bad("the setting %s and the pad %s share a name" % (front[name], name))

    # ---- the buttons
    cells = {}
    listed = [b["btn"] for b in buttons]
    for b in BUTTONS:
        if listed.count(b) != 1:
            bad("%s is in PV_BUTTONS %d times" % (b, listed.count(b)))
    for b in buttons:
        if b["btn"] not in BUTTONS:
            bad("%s is not a button of the FM-1" % b["btn"])
        jobs = [b[k] for k in ("tap", "held", "hold") if b[k] != "A_NONE"]
        if not jobs:
            bad("%s has no job" % b["btn"])
        for a in jobs:
            if a not in actions:
                bad("%s: %s is not in PV_ACTIONS" % (b["btn"], a))
            if a in cells:
                bad("%s is on %s and on %s" % (a, cells[a], b["btn"]))
            cells[a] = b["btn"]
        if not b["text"]:
            bad("%s: the manual has nothing to say about it" % b["btn"])
    for a in actions:
        if a == "A_NONE":
            continue
        if a not in cells:
            bad("%s is on no button" % a)
        n = len(re.findall(r"\bcase %s:" % a, app))
        if n != 1:
            bad("app.c handles %s in %d places (pk_act is the one place)" % (a, n))
    for a in set(re.findall(r"\bcase (A_\w+):", app)):
        if a not in actions:
            bad("app.c handles %s, which is not in PV_ACTIONS" % a)
    # the buttons are read in pk_input, which dispatches every press by the table, and once more in pk_held_now, by
    # which the timer interrupt asks whether one held job's button is down (the table says which button)
    def body(name):
        m = re.search(r"^[\w \*]*\b%s\([^)]*\)\n\{\n.*?^\}" % name, app, re.S | re.M)
        return m.group(0) if m else ""
    reads = len(re.findall(r"\bplat_buttons\(", app))
    if reads != 2 or len(re.findall(r"\bplat_buttons\(", body("pk_input"))) != 1 or \
            len(re.findall(r"\bplat_buttons\(", body("pk_held_now"))) != 1:
        bad("app.c reads the buttons in more than one place (pk_input dispatches them by the table; pk_held_now asks "
            "whether one held job's button is down)")
    for a in re.findall(r"\bpk_held_now\((\w+)\)", app):
        if a != "act" and a not in [x["held"] for x in buttons if x["held"] != "A_NONE"]:
            bad("pk_held_now asks for %s, which is no button's held job" % a)
    if len(re.findall(r"\bplat_enc\(", app)) != 1:
        bad("app.c reads the knobs in more than one place")
    for pg in pages:                                           # a front page's button is the one the table gives it
        if pg["id"] in FRONT[1:]:
            a = "A_" + pg["id"]
            b = [x for x in buttons if x["tap"] == a]
            if len(b) != 1 or b[0]["name"] != pg["button"]:
                bad("%s: PV_PAGES says its button is %s, PV_BUTTONS says otherwise" % (pg["id"], pg["button"]))

    # ---- the knobs
    listed = [k["enc"] for k in knobs]
    for k in KNOBS:
        if listed.count(k) != 1:
            bad("%s is in PV_KNOBS %d times" % (k, listed.count(k)))
    jobs = set()
    for k in knobs:
        if k["enc"] not in KNOBS:
            bad("%s is not a knob of the FM-1" % k["enc"])
        job = (k["job"], k["arg"] if k["job"] != "KJ_SCENE" else "")
        if job in jobs:
            bad("two knobs do the same thing: %s %s" % job)
        jobs.add(job)
        if k["job"] == "KJ_PARAM":
            p = [x for x in params if x["id"] == k["arg"]]
            if not p or p[0]["page"] != "PG_TOP":
                bad("%s: %s is not a setting of the top row" % (k["enc"], k["arg"]))
    for slot in range(4):
        if ("KJ_SLOT", str(slot)) not in jobs:
            bad("no knob turns setting %d of the page shown" % (slot + 1))
    if ("KJ_SCENE", "") not in jobs:
        bad("no knob picks the scene")
    for p in params:
        if p["page"] == "PG_TOP":
            by_knob = ("KJ_PARAM", p["id"]) in jobs
            by_btn = p["id"] == "P_PITCH" and "A_PITCH_DN" in cells and "A_PITCH_UP" in cells
            if by_knob == by_btn:
                bad("%s: on a knob and on buttons, or on neither" % p["id"])

    # ---- the pads
    if len(pads) != 11:
        bad("%d pads for 11 black keys" % len(pads))
    for what in ("page", "tag", "name"):
        vals = [p[what] for p in pads]
        for v in set(vals):
            if vals.count(v) != 1:
                bad("two pads share the %s %s" % (what, v))
    for i, p in enumerate(pads):
        if len(p["tag"]) != 3:
            bad("%s: its tag is not three letters" % p["id"])
        if p["page"] in FRONT or p["page"] not in page_ids:
            bad("%s has no page of its own" % p["id"])
        if (i < npress) != bool(p["press"]):
            bad("%s: pressure on a key that has none, or none on a key that has it" % p["id"])
    for pg in page_ids:
        if pg not in FRONT and pg not in [p["page"] for p in pads]:
            bad("%s is no pad's page" % pg)

    # ---- the manual's tables
    by_page = {}
    for p in params:
        by_page.setdefault(p["page"], []).append(p)
    out = ["<!-- map:begin (made by tools/check_map.py from app/pv_map.h: change that file, then run check_map.py --write) -->", ""]
    out += ["### Buttons", "", "| Button | What it does |", "|---|---|"]
    out += ["| %s | %s |" % (b["name"], b["text"]) for b in buttons]
    out += ["", "### Knobs and keys", "", "| Control | What it does |", "|---|---|"]
    out += ["| %s | %s |" % (k["name"], k["text"]) for k in knobs]
    out += ["| %s | %s |" % (r[0], r[1]) for r in panel]
    out += ["", "### Pages (K1 to K4)", ""]
    for pg in pages:
        if pg["id"] in FRONT[1:]:
            out += ["**%s** (%s)" % (pg["name"], pg["button"]), "", "| Knob | Setting | Range | Starts at | What it does |",
                    "|---|---|---|---|---|"]
            for p in sorted(by_page.get(pg["id"], []), key=lambda x: x["slot"]):
                out.append("| K%d | %s | %s | %s | %s |" % (p["slot"] + 1, p["name"], range_text(p),
                                                          value_text(p, p["dflt"]), p["help"]))
            out.append("")
    out += ["### The top row", "", "| Setting | Control | Range | Starts at | What it does |", "|---|---|---|---|---|"]
    for p in by_page.get("PG_TOP", []):
        ctl = [k["name"] for k in knobs if k["job"] == "KJ_PARAM" and k["arg"] == p["id"]] or ["OCT- and OCT+"]
        out.append("| %s | %s | %s | %s | %s |" % (p["name"], ctl[0], range_text(p), "the first" if p["kind"] == "PK_NAME"
                                                 else value_text(p, p["dflt"]), p["help"]))
    out += ["", "### Pads (the black keys, left to right)", "",
            "| Pad | What it does | Pressing harder | Its knobs while held |", "|---|---|---|---|"]
    for p in pads:
        ks = sorted(by_page.get(p["page"], []), key=lambda x: x["slot"])
        out.append("| %s | %s | %s | %s |" % (p["name"], p["what"], p["press"] or "(no pressure on this key)",
                                             "; ".join("K%d %s: %s" % (k["slot"] + 1, k["name"], k["help"]) for k in ks) or "none"))
    out += ["", "<!-- map:end -->"]
    tables = "\n".join(out)
    if doc is None:
        bad("README.md is missing")
    else:
        m = re.search(r"<!-- map:begin.*?<!-- map:end -->", doc, re.S)
        if not m:
            bad("README.md has no map:begin / map:end marks")
        elif m.group(0) != tables:
            bad("README.md's tables are not pv_map.h's: run tools/check_map.py --write")
    return list(errors), tables, ("%d settings on %d pages, %d buttons with %d actions, %d knobs, %d pads: one job each, "
                                  "nothing idle, the manual in step" % (len(params), len(pages), len(buttons), len(cells),
                                                                        len(knobs), len(pads)))


# The check checked: each of these breaks one rule in a copy of the texts, and the check must say so.
#   (what is broken, which text, the text as it is, the text as broken, what the check must say)
BREAKS = [
    ("a setting listed twice", "map", 'X(P_GATE,       PG_PLAY,    3, "GATE",',
     'X(P_GATE,       PG_PLAY,    3, "GATE",    PK_PCT,    5, 100, 100, "", "x") \\\n    X(P_GATE,       PG_PLAY,    3, "GATE",',
     "P_GATE is listed twice"),
    ("two settings on one knob", "map", 'X(P_GATE,       PG_PLAY,    3,', 'X(P_GATE,       PG_PLAY,    2,',
     "are both on knob 3 of PG_PLAY"),
    ("two knobs of a page with one name", "map", '3, "GATE",    PK_PCT,    5, 100, 100', '3, "DRIVE",   PK_PCT,    5, 100, 100',
     "are both called DRIVE on PG_PLAY"),
    ("one name on two front pages", "map", '"SWING",   PK_PCT', '"GHOST",   PK_PCT', "are both called GHOST on the front pages"),
    ("a front page's knob idle", "map", 'X(P_TFADE,      PG_TAPE,    3,', 'X(P_TFADE,      PG_ROLL,    3,',
     "PG_TAPE: knob 4 does nothing"),
    ("a setting nobody reads", "engine", "P_WIDTH", "P_NOTHING", "P_WIDTH is read by nobody"),
    ("a default out of range", "map", 'PK_PCT,    5, 100, 100, "", "how much of each slice sounds"',
     'PK_PCT,    5, 100, 101, "", "how much of each slice sounds"', "its default 101 is outside"),
    ("a list a name short", "map", '"OFF|LIGHT|NORMAL|FIRM"', '"OFF|LIGHT|NORMAL"', "3 names for 4 values"),
    ("a button left out", "map", '    X(B_SEL,   "SEL",   A_TAP,      A_NONE,  A_NONE,  "Tap tempo") \\\n', '',
     "B_SEL is in PV_BUTTONS 0 times"),
    ("a button with no job", "map", 'X(B_SEL,   "SEL",   A_TAP, ', 'X(B_SEL,   "SEL",   A_NONE,', "B_SEL has no job"),
    ("one job on two buttons", "map", 'X(B_SEL,   "SEL",   A_TAP, ', 'X(B_SEL,   "SEL",   A_PLAY,', "A_PLAY is on B_PLAY and on B_SEL"),
    ("a job on no button", "map", 'X(B_SEL,   "SEL",   A_TAP, ', 'X(B_SEL,   "SEL",   A_PLAY,', "A_TAP is on no button"),
    ("a job done in two places", "app", "    case A_TAP:\n", "    case A_TAP:\n    case A_TAP:\n", "app.c handles A_TAP in 2 places"),
    ("a job the firmware never does", "app", "    case A_TAP:\n", "    case A_NONE:\n", "app.c handles A_TAP in 0 places"),
    ("the buttons read behind the table's back", "app", "void app_input_only(void) {",
     "static uint32_t pk_extra(void) { return plat_buttons(); }\nvoid app_input_only(void) {", "reads the buttons in more than one place"),
    ("a held job asked for that no button has", "app", "pk_held_now(A_LATCH)", "pk_held_now(A_PLAY)",
     "pk_held_now asks for A_PLAY, which is no button's held job"),
    ("a knob read behind the table's back", "app", "void app_input_only(void) {",
     "static int32_t pk_extra(void) { return plat_enc(EN_K1); }\nvoid app_input_only(void) {", "reads the knobs in more than one place"),
    ("a page's button that is another's", "map", 'X(PG_GHOST,   "GHOST",   "LFO")', 'X(PG_GHOST,   "GHOST",   "ENV")',
     "PG_GHOST: PV_PAGES says its button is ENV"),
    ("a knob left out", "map", '    X(EN_K4,     "K4",        KJ_SLOT,  3,       "the fourth")', '', "EN_K4 is in PV_KNOBS 0 times"),
    ("two knobs with one job", "map", 'X(EN_K2,     "K2",        KJ_SLOT,  1,', 'X(EN_K2,     "K2",        KJ_SLOT,  0,',
     "two knobs do the same thing"),
    ("a setting on a knob and on buttons", "map", 'X(EN_ALGO,   "ALGORITHM", KJ_PARAM, P_BREAK,', 'X(EN_ALGO,   "ALGORITHM", KJ_PARAM, P_PITCH,',
     "P_PITCH: on a knob and on buttons"),
    ("a top-row setting on nothing", "map", 'X(EN_ALGO,   "ALGORITHM", KJ_PARAM, P_BREAK,', 'X(EN_ALGO,   "ALGORITHM", KJ_PARAM, P_PITCH,',
     "P_BREAK: on a knob and on buttons, or on neither"),
    ("a setting and a pad with one name", "map", '"DJ FILTER", PK_BI,', '"FILTER",    PK_BI,', "and the pad FILTER share a name"),
    ("two pads with one tag", "map", '"DIVE",    "DIV"', '"DIVE",    "ROL"', "two pads share the tag ROL"),
    ("pressure promised on a key without it", "map", '"plays backwards, in time",                           "")',
     '"plays backwards, in time",                           "faster")', "PAD_REVERSE: pressure on a key that has none"),
    ("the manual out of step", "doc", "| PLAY | Start and stop.", "| PLAY | Stop and start.", "README.md's tables are not pv_map.h's"),
]


def selftest(texts):
    wrong = 0
    for what, which, old, new, want in BREAKS:
        t = dict(texts)
        if old not in t[which]:
            print("check_map: selftest: cannot break the %s (%r is not there any more)" % (which, old))
            wrong += 1
            continue
        t[which] = t[which].replace(old, new)
        try:
            errs = check(t["map"], t["app"], t["engine"], t["doc"])[0]
        except Exception as e:                                 # (a table too broken to read is caught, too)
            errs = ["%s: %s" % (type(e).__name__, e)]
        if not any(want in e for e in errs):
            print("check_map: selftest: %s was not caught (wanted %r, got %r)" % (what, want, errs))
            wrong += 1
    if not wrong:
        print("check_map: selftest: %d ways to break the rules, each one caught" % len(BREAKS))
    return wrong


def main():
    texts = dict(map=open(os.path.join(APP, "pv_map.h")).read(), app=open(os.path.join(APP, "app.c")).read(),
                 engine=open(os.path.join(APP, "pv_engine.c")).read(),
                 doc=open(README).read() if os.path.exists(README) else None)
    errs, tables, line = check(texts["map"], texts["app"], texts["engine"], texts["doc"])
    if "--write" in sys.argv and texts["doc"] is not None:
        m = re.search(r"<!-- map:begin.*?<!-- map:end -->", texts["doc"], re.S)
        if m:
            texts["doc"] = texts["doc"][:m.start()] + tables + texts["doc"][m.end():]
            open(README, "w").write(texts["doc"])
            errs = check(texts["map"], texts["app"], texts["engine"], texts["doc"])[0]
    if errs:
        for e in errs:
            print("check_map: " + e)
        return 1
    print("check_map: " + line)
    return 1 if selftest(texts) else 0


if __name__ == "__main__":
    sys.exit(main())
