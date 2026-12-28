#!/usr/bin/env python3
"""The mouse and fingers: they reach everything the pad does, on every page and in every shape of screen.
usage: tests/test_touch.py <test build>"""
import os
import random
import sys
from concurrent.futures import ThreadPoolExecutor

from lib import ALEATORIC, BREAKBEAT, BUTTONS, HARMONY, MELODY, NAMES, PARTICLES, PERFORM, SETTINGS, SONG, STEPS, Run, check, conf, finish

PB = {b: i for i, b in enumerate("A B X Y UP DOWN LEFT RIGHT L1 R1 L2 R2 L3 R3 START SELECT".split())}
SIZES = "720x720 640x480 480x320 960x640 1280x800 2400x1057 1080x1080 1600x1200 720x1280".split()
EDIT, PROJECT = 1, 2
BLOCKS = [(0, 2, 40, 55), (1, 4, 60, 85), (2, 4, 116, 110), (7, 2, 40, 60)]
SET = ["TABS", "MIDI OUT", "MIDI IN", "BUTTONS", "PARTS", "PLAY", "PROJECTS", "THEME", "ABOUT"]


def go(script, c=None, name="touch", **k):
    return Run(script, c, name=name, **k)


def hots(r):
    out = []
    for line in r.out.splitlines():
        if line.startswith("hots "):
            w = line.split()
            out.append((int(w[1][2:]), [(p[0], *map(int, p[1:])) for p in (x.split(":") for x in w[2:])]))
    return out


# ---- 1. every button that a layer or a page has for the pad does the same on the screen ----------------------------
FULL = conf(song=BLOCKS)
IGNORE = {"ptr", "layer", "pulse", "alive", "quit"}


def same(job):
    """state after the pad, and after a finger or the mouse on the panel"""
    t, layer, b, how = job
    key = "SELECT" if layer == EDIT else "START"
    n = f"par-{t}-{layer}-{b}-{how}"
    pad = go([f"0:tab={t}", f"60:down={key}", f"260:tap={b}", f"320:up={key}", "380:state"], FULL, n + "p").states
    ptr = go([f"0:tab={t}", f"finger={2 if how == 'touch' else 1}", f"60:{how}=LAYER:{layer}:0", f"260:{how}=BTN:{PB[b]}:0", "380:state"], FULL, n + "f").states
    if len(pad) != 1 or len(ptr) != 1:
        return job, "no state"
    return job, {k: (pad[0].get(k), ptr[0].get(k)) for k in pad[0] if k not in IGNORE and pad[0].get(k) != ptr[0].get(k)}


first = go([x for t in range(9) for x in (f"{100 + 60 * t}:tab={t}", "state")], FULL).states
jobs = []
for t, s in enumerate(first):
    for layer, k in ((EDIT, "help"), (PROJECT, "project")):
        for b in s[k].split():
            jobs.append((t, layer, b, "touch"))
            if t in (PERFORM, SONG, STEPS):
                jobs.append((t, layer, b, "mclick"))
with ThreadPoolExecutor(6) as ex:
    for (t, layer, b, how), diff in ex.map(same, jobs):
        check(f"{NAMES[t]}: {'EDIT' if layer == EDIT else 'PROJECT'} {b} by {how} does what the pad does", not diff, diff)

# ---- 2. every page, in every shape: nothing too small, nothing covered, nothing missing ----------------------------
PAGES = [("PERFORM", [f"tab={PERFORM}"]), ("SONG", [f"tab={SONG}"]), ("STEPS", [f"tab={STEPS}"]), ("STEPS inside", ["touch=STEP:0:3"]),
         ("PARTICLES", [f"tab={PARTICLES}"]), ("HARMONY", [f"tab={HARMONY}"]), ("HARMONY trick", ["touch=ENG:2:1"]), ("MELODY", [f"tab={MELODY}"]),
         ("ALEATORIC", [f"tab={ALEATORIC}"]), ("BREAKBEAT", [f"tab={BREAKBEAT}"]), ("BREAKBEAT inside", ["touch=SLICE:64:0"])]
NEED = {"PERFORM": [("PERF", i, 0) for i in range(8)] + [("MOD", a, 0) for a in (9, 10, 11)] + [("KNOB", i, 0) for i in range(4)],
        "SONG": [("BTN", PB["A"], 0), ("BTN", PB["Y"], 0)] + [("KNOB", i, 0) for i in range(4)] + [("DRIVE", 0, t) for t in range(STEPS, SETTINGS)],
        "STEPS": [("TRACK", i, 0) for i in range(8)] + [("STEP", 7, 15)],
        "STEPS inside": [("BTN", PB["L2"], 0), ("BTN", PB["R2"], 0)],
        "PARTICLES": [("PLACE", None, None), ("BOX", 0, -1), ("BOX", 2, 1)],
        "HARMONY": [("CHORD", 0, 0), ("BOX", 0, 1)], "HARMONY trick": [("BTN", PB["B"], 0)], "BREAKBEAT": [("SLICE", 64, 0)]}
ENGINE = [("KNOB", i, 0) for i in range(4)] + [("ENG", 2, i) for i in range(8)]
COPY = ("BTN", PB["Y"], 0)
for size in SIZES:
    s, t = ["0:finger=2"], 60
    for _, cmds in PAGES:
        s += [f"{t}:{cmds[0]}", *cmds[1:], f"{t + 60}:hots"]
        t += 120
    for i in range(9):
        s += ([f"{t}:tab={SETTINGS}"] if not i else []) + [f"{t + 40}:touch=SETTAB:{i}:0", f"{t + 90}:hots"]
        t += 130
    s += [f"{t}:tab={PARTICLES}", f"{t + 40}:touch=LAYER:2:0", f"{t + 100}:hots", f"{t + 120}:touch=LAYER:2:0", f"{t + 160}:touch=LAYER:1:0", f"{t + 220}:hots"]
    r = go(s, FULL, f"size-{size}", S4A_RES=size)
    w, h = map(int, size.split("x"))
    lists = hots(r)
    names = [p[0] for p in PAGES] + [f"SETTINGS {c}" for c in SET] + ["PROJECT panel", "EDIT panel"]
    if not check(f"{size}: every page tells what is on it", len(lists) == len(names), (len(lists), r.err[-300:])):
        continue
    for name, (u, l) in zip(names, lists):
        out = [x for x in l if x[3] < 0 or x[4] < 0 or x[3] + x[5] > w + 1 or x[4] + x[6] > h + 1]
        check(f"{size} {name}: everything is on the screen", not out, out)
        small = [x for x in l if x[0] not in ("STEP", "SONG") and (x[5] < u * 1.4 or x[6] < u * 1.4)]
        check(f"{size} {name}: nothing is too small for a finger", not small, (u, small))
        need = NEED.get(name, []) + (ENGINE if name in NAMES[STEPS:SETTINGS] else []) + ([COPY] if name in NAMES[PARTICLES:SETTINGS] else [])
        need += [("PLAY", 0, 0), ("TEMPO", 0, 0), ("BPM", 1, 0), ("BPM", -1, 0), ("MIDI", 0, 0), ("LAYER", 2, 0)] + [("TAB", i, 0) for i in range(9)]
        if name.startswith("SETTINGS"):
            need += [("SETTAB", i, 0) for i in range(9)]
        else:
            need += [("LAYER", 1, 0)]
        if name == "PROJECT panel":
            need += [("BTN", PB[b], 0) for b in "X Y UP DOWN LEFT RIGHT L2 R2 L3 R3".split()]
        if name == "EDIT panel":
            need += [("BTN", PB[b], 0) for b in "A B Y UP DOWN LEFT RIGHT".split()] + [("STICK", 0, 0)]
        miss = [n for n in need if not any(x[0] == n[0] and (n[1] is None or (x[1], x[2]) == n[1:]) for x in l)]
        check(f"{size} {name}: nothing is missing", not miss, miss)

# ---- 3. what the pad does with the D-pad and the sticks ------------------------------------------------------------
for how, f in (("touch", 2), ("mclick", 1)):
    B = f"0:finger={f}"
    s = go([B, f"60:{how}=BPM:1:0", f"140:{how}=BPM:1:0", "200:state", f"260:{how}=BPM:-1:0", "320:state", f"400:{how}=TEMPO:0:0", f"900:{how}=TEMPO:0:0",
            f"1400:{how}=TEMPO:0:0", f"1900:{how}=TEMPO:0:0", "1960:state"], name=how).states
    check(f"{how}: + and - change the tempo by one", [x["bpm"] for x in s[:2]] == ["1260", "1250"], [x["bpm"] for x in s])
    check(f"{how}: tapping the BPM taps the tempo", abs(int(s[2]["bpm"]) - 1200) < 30, s[2]["bpm"])
    s = go([B, f"60:{how}=MIDI:0:0", "120:state", f"180:{how}=SETVAL:0:1", "240:state", f"300:{how}=SETVAL:0:1", "360:state", f"420:{how}=SETVAL:0:-1", "480:state"], name=how).states
    check(f"{how}: the port's name on top opens MIDI OUT", (s[0]["tab"], s[0]["cat"], s[0]["label"]) == ("SETTINGS", "MIDI OUT", "DEVICE"), s[0])
    check(f"{how}: the arrows choose the MIDI device", len({x["value"] for x in s}) >= 2 and s[1]["value"] != s[0]["value"], [x["value"] for x in s])
    s = go([B, f"60:{how}=PLAY:0:0", "300:state", f"360:{how}=PLAY:0:0", "420:state", f"480:{how}=TAB:3:0", "540:state", f"600:{how}=SWITCH:3:0", "660:state",
            f"720:{how}=SWITCH:3:0", "780:state"], name=how).states
    check(f"{how}: play, stop, a tile, a switch, and on again from the empty page", [x["play"] for x in s[:2]] == ["1", "0"] and s[2]["tab"] == "PARTICLES"
          and s[3]["on"] == "0" and s[4]["on"] == "1", [(x["play"], x["tab"], x["on"]) for x in s])

for size, u in (("720x720", 20), ("2400x1057", 30)):
    s = go(["0:finger=2", "60:drag=TEMPO:0:0/-120/0", "120:state", "180:drag=KNOB:1:0/0/-60", "240:state", "300:drag=KNOB:1:0/60/0", "360:state", "420:drag=KNOB:1:0/-60/60", "480:state"],
           name="drag", S4A_RES=size).states
    check(f"{size}: the tempo is dragged to the left, away from the edge", int(s[0]["bpm"]) < 1240, s[0]["bpm"])
    check(f"{size}: a dial goes up with a drag up or to the right, and down again", int(s[1]["octave"]) > 4 and int(s[2]["octave"]) >= int(s[1]["octave"]) and int(s[3]["octave"]) < int(s[2]["octave"]),
          [x["octave"] for x in s])
s = go(["0:finger=2", "60:hold=BPM:1:0", "1200:state", "lift=1", "1260:state", "1600:state"]).states
check("a held arrow goes on until it is let go", 1300 < int(s[0]["bpm"]) < 1400 and s[1]["bpm"] == s[2]["bpm"], [x["bpm"] for x in s])

# ---- PERFORM: a chord with three fingers, the two holds, latch, the sticks
r = go(["0:finger=2", "60:hold=PERF:0:0@1", "hold=PERF:2:0@2", "hold=PERF:4:0@3", "120:state", "lift=2", "180:state", "lift=1", "lift=3", "240:state"])
h = [x["held"] for x in r.states]
check("three fingers hold three pads, and each lets go of its own", h == ["10101000", "10001000", "00000000"] and len(r.notes()) == 3 and not r.hanging(), h)
r = go(["0:finger=2", "60:touch=MOD:9:0", "120:state", "touch=PERF:0:0", "180:touch=MOD:10:0", "240:state", "touch=PERF:0:0", "300:touch=MOD:10:0", "360:state",
        "420:hold=MOD:9:0@1", "hold=PERF:0:0@2", "900:lift=2", "lift=1", "960:state"])
s = r.states
check("CHORD and BASS: a tap keeps one of them, a second tap ends it", [(x["chord"], x["bass"]) for x in s[:3]] == [("1", "0"), ("0", "1"), ("0", "0")], [(x["chord"], x["bass"]) for x in s])
check("held under one finger, CHORD ends with it", (s[3]["chord"], s[3]["bass"]) == ("0", "0") and len(r.notes()) >= 7 and not r.hanging(), (s[3]["chord"], len(r.notes())))
r = go(["0:finger=2", "60:touch=MOD:11:0", "120:touch=PERF:1:0", "180:state", "240:touch=PERF:1:0", "300:state", "360:touch=PERF:1:0", "420:touch=LAYER:2:0", f"480:touch=BTN:{PB['R3']}:0", "540:state"])
s = r.states
check("LATCH keeps a pad after the finger is gone, and all notes off ends it", s[0]["held"][1] != "0" and s[1]["held"][1] == "0" and set(s[2]["held"]) == {"0"} and not r.hanging(), [x["held"] for x in s])
r = go(["0:finger=2", "60:touch=MOD:9:0", "120:drag=STICK:0:1/40/-20", "180:drag=STICK:1:1/30/-20", "240:state"])
cc = {m[3] for m in r.midi if m[2] & 0xF0 == 0xB0}
check("with CHORD on, the two sticks on the screen send controllers", {1, 74} <= cc and len(cc) >= 3, cc)

# ---- STEPS
r = go(["0:finger=2", f"0:tab={STEPS}", "60:touch=STEP:1:1", "120:state", "180:drag=STEP:1:1/0/-40", "240:state", "300:drag=STEP:1:1/40/0", "360:state", "420:touch=STEP:1:1", "480:state"])
s = r.states
check("a step: a tap sets it", s[0]["step_on"] == "1" and (s[0]["trk"], s[0]["step"]) == ("1", "1"), s[0])
check("dragged up its note goes up, dragged sideways its velocity, and it stays set", int(s[1]["note"]) > int(s[0]["note"]) and s[1]["vel"] == s[0]["vel"] and int(s[2]["vel"]) != int(s[1]["vel"])
      and s[2]["note"] == s[1]["note"] and s[2]["step_on"] == "1", [(x["note"], x["vel"], x["step_on"]) for x in s])
check("a second tap clears it", s[3]["step_on"] == "0", s[3]["step_on"])
s = go(["0:finger=2", f"0:tab={STEPS}", "60:touch=TRACK:4:0", "120:state", "180:touch=TRACK:4:0", "240:state", f"300:touch=BTN:{PB['X']}:0", "360:state", f"420:touch=BTN:{PB['B']}:0", "480:state"]).states
check("a track's name: chosen, then muted; MUTE lets it play; DONE goes out", [(x["trk"], x["mute"], x["in"]) for x in s[:3]] == [("4", "0", "1"), ("4", "1", "1"), ("4", "0", "1")] and s[3]["in"] == "0",
      [(x["trk"], x["mute"], x["in"]) for x in s])
s = go(["0:finger=2", f"0:tab={STEPS}", "60:drag=KNOB:0:0/0/-300", "120:state", "180:touch=TRACK:0:0", f"240:touch=BTN:{PB['R2']}:0", "300:state", "360:touch=STEP:0:17", "420:state",
        f"480:touch=BTN:{PB['L2']}:0", "540:state"]).states
check("a longer track, its second page, a step there, and back", int(s[0]["len"]) > 16 and int(s[1]["step"]) >= 16 and s[2]["step"] == "17" and int(s[3]["step"]) < 16, [(x["len"], x["step"]) for x in s])

# ---- the engines
for t in (PARTICLES, HARMONY, MELODY, ALEATORIC, BREAKBEAT):
    r = go(["0:finger=2", f"0:tab={t}", "60:state", "120:touch=BOX:0:1", "180:state", "240:touch=BOX:0:-1", "300:state", "360:drag=KNOB:1:0/0/-16", "420:state", "440:drag=KNOB:1:0/0/40", "480:state",
            "540:touch=ENG:2:3", "600:state", "660:drag=KNOB:0:0/0/-40", "720:drag=KNOB:0:0/0/20", "780:state", f"840:touch=BTN:{PB['B']}:0", "900:state", "960:drag=KNOB:1:0/0/-40", "1020:state",
            "1080:touch=ENG:2:3", "1140:state"], name=f"eng{t}")
    s = r.states
    n = NAMES[t]
    check(f"{n}: the two halves of a setting are more and less", s[2]["sets"] == s[0]["sets"] != s[1]["sets"] or s[1]["sets"] == s[0]["sets"] != s[2]["sets"], [x["sets"] for x in s[:3]])        # or it was at its end
    check(f"{n}: a dial turns", s[3]["knobs"] != s[2]["knobs"] or s[4]["knobs"] != s[2]["knobs"], [x["knobs"] for x in s[2:5]])
    s = s[:3] + s[4:]
    check(f"{n}: a trick is switched with a tap", s[4]["tricks"] != s[3]["tricks"] or s[4]["row"] == "2", [x["tricks"] for x in s[3:5]])
    check(f"{n}: BACK TO THE KNOBS gives the dials back", s[6]["row"] == "1" and s[7]["knobs"] != s[6]["knobs"], [(x["row"], x["knobs"]) for x in s[5:8]])
r = go(["0:finger=2", f"0:tab={HARMONY}", "100:hold=CHORD:1:0", "500:state", "lift=1", "700:state"])
on = [m for m in r.midi if m[2] & 0xF0 == 0x90 and m[4]]
off = [m for m in r.midi if m[2] & 0xF0 in (0x80, 0x90) and not (m[2] & 0xF0 == 0x90 and m[4])]
check("a chord sounds as long as the finger is on it", len(on) >= 3 and off and min(m[0] for m in off) - on[0][0] > 300 and not r.hanging(), (len(on), len(off)))
r = go(["0:finger=2", f"0:tab={PARTICLES}", "100:state", "160:touch=PLACE", "220:state", "280:touch=LAYER:1:0", "480:hold=STICK:0:0", "900:lift=1", f"960:touch=BTN:{PB['B']}:0", "1020:state"])
s = r.states
check("a tap in the box drops a particle, and the box can be emptied", int(s[1]["alive"]) == int(s[0]["alive"]) + 1 and s[2]["alive"] == "0", [x["alive"] for x in s])
r = go(["0:finger=2", f"0:tab={BREAKBEAT}", "60:touch=SLICE:64:0", "300:state"])
check("a slice of the break plays under the finger", r.states[0]["in"] == "1" and r.notes(10) and not r.hanging(), (r.states[0]["in"], len(r.notes())))

# ---- SONG
s = go(["0:finger=2", f"0:tab={SONG}", "60:touch=SONG:2:1", "120:state", f"180:touch=BTN:{PB['Y']}:0", "240:state", "300:drag=KNOB:0:0/0/-40", "360:state", "420:touch=DRIVE:1:7", "480:state",
        "540:touch=LAYER:1:0", f"600:touch=BTN:{PB['UP']}:0", "660:state", f"720:touch=BTN:{PB['B']}:0", "780:state", "840:touch=LAYER:1:0", "900:touch=KNOB:3:0", "960:state",
        "1020:touch=SONG:0:1", f"1080:touch=BTN:{PB['A']}:0", "1140:state"], FULL).states
blocks = [x["blocks"].split(";")[:-1] for x in s]
check("SONG: a block is chosen with a tap", s[0]["sel"] == "2" and s[0]["play"] == "0", (s[0]["sel"], s[0]["play"]))
check("ADD puts one in", len(blocks[1]) == 5, blocks[1])
check("the dial changes its bars", blocks[2] != blocks[1] and len(blocks[2]) == 5, (blocks[1], blocks[2]))
check("a letter switches one engine of a block", (int(blocks[3][1].split(":")[2]) ^ int(blocks[2][1].split(":")[2])) & ~1 == 1 << BREAKBEAT and s[3]["sel"] == "1", (blocks[2][1], blocks[3][1]))
check("the panel moves the block and deletes it", blocks[4][0] == blocks[3][1] and len(blocks[5]) == 4, (blocks[3], blocks[4], blocks[5]))
check("LOOP is a switch", s[6]["loop"] != s[5]["loop"], (s[5]["loop"], s[6]["loop"]))
check("PLAY FROM HERE plays", s[7]["play"] == "1" and s[7]["cur"] == "0", (s[7]["play"], s[7]["cur"]))
r = go(["0:finger=2", f"0:tab={SONG}", "60:hots", "120:drag=SONG:3:1/0/-200", "180:hots", "state"], conf(song=[(i % 8, 2, 40, 60) for i in range(16)]))
a, b = ({x[1] for x in l if x[0] == "SONG" and x[2] == 1} for _, l in hots(r))
check("a long song is scrolled with a drag, and nothing is chosen by it", max(b) > max(a) and r.states[0]["sel"] == "0" and r.states[0]["play"] == "0", (sorted(a), sorted(b), r.states[0]["sel"]))


# ---- SETTINGS: every row of every category can be changed as the pad does
def rows(c):
    """(row, label, value, switch) of a category, by the pad"""
    s = [f"0:tab={SETTINGS}"] + ["tap=R2"] * c + ["state"]
    for _ in range(18):
        s += ["tap=DOWN", "state"]
    seen = []
    for x in go(s, FULL, f"rows{c}").states:
        if not seen or x["row"] != seen[-1][0]:
            seen.append((x["row"], x["label"], x["value"], x["switch"]))
    return seen


def row_job(job):
    c, i, act, how = job
    f = 2 if how == "touch" else 1
    r = go([f"0:tab={SETTINGS}", f"finger={f}", f"40:{how}=SETTAB:{c}:0"] + ["90:wheel=300:400:-1"] * int(i) + [f"finger={f}", "100:state", f"140:{how}={act}", "200:state"], FULL,
           f"row{c}-{i}-{how}-{act.replace(':', '_')}")
    return job, r.states, r.err


jobs = []
for c, cat in enumerate(SET):
    R = rows(c)
    for i, label, value, sw in R:
        how = "touch" if int(i) % 2 else "mclick"
        if cat == "TABS":
            jobs.append((c, i, f"SETSW:{i}:0", how))
            if value != "CH 0" and int(i) != SETTINGS and label not in ("SONG", "STEPS"):
                jobs.append((c, i, f"SETVAL:{i}:1", how))
        elif cat == "PARTS":
            jobs += [(c, i, f"SETSW:{i}:0", how), (c, i, f"SETVAL:{i}:1", how)]
        elif cat == "PROJECTS":
            jobs.append((c, i, f"SETDO:{i}:1", how))
        elif cat == "THEME":
            if int(i):
                jobs.append((c, i, f"SETDO:{i}:0", how))
        elif cat == "BUTTONS":
            jobs.append((c, i, f"SETVAL:{i}:1" if int(i) < 12 else f"SETDO:{i}:0", how))
        elif cat in ("MIDI OUT", "MIDI IN", "PLAY") and not (cat == "MIDI IN" and int(i) > 4):
            jobs.append((c, i, None, how))
        elif cat == "ABOUT" and label == "QUIT":
            jobs.append((c, i, f"SETDO:{i}:0", how))
kinds = {}
for c in (1, 2, 5):         # is a row a value, a switch or something to do? The page says so
    s = [f"0:tab={SETTINGS}", "finger=2", f"40:touch=SETTAB:{c}:0", "80:hots"]
    out = hots(go(s, FULL, f"kinds{c}")) + hots(go([f"0:tab={SETTINGS}", "finger=2", f"40:touch=SETTAB:{c}:0"] + ["wheel=300:400:-1"] * 16 + ["finger=2", "100:hots"], FULL, f"kindsb{c}"))
    for _, l in out:
        for x in l:
            if x[0] in ("SETVAL", "SETSW", "SETDO"):
                kinds[c, str(x[1])] = {"SETVAL": f"SETVAL:{x[1]}:1", "SETSW": f"SETSW:{x[1]}:0", "SETDO": f"SETDO:{x[1]}:0"}[x[0]]
jobs = [(c, i, a or kinds.get((c, i)), how) for c, i, a, how in jobs]
check("every row of MIDI OUT, MIDI IN and PLAY has something to press", all(j[2] for j in jobs), [j for j in jobs if not j[2]])
with ThreadPoolExecutor(6) as ex:
    for (c, i, a, how), st, err in ex.map(row_job, [j for j in jobs if j[2]]):
        cat = SET[c]
        if cat == "ABOUT":
            check("SETTINGS ABOUT: QUIT quits", len(st) == 1 and "quitting" in err, (len(st), err[-200:]))
            continue
        if not check(f"SETTINGS {cat} row {i}: {a} by {how} can be pressed", len(st) == 2 and "cannot do" not in err, err[-200:]):
            continue
        b, e = st
        what = f"SETTINGS {cat} {b['label']}: {a} by {how}"
        if a.startswith("SETVAL"):
            ends = {"100%", "127"}
            check(what, b["value"] != e["value"] or b["value"] in ends or (cat, i) == ("MIDI IN", "0"), (b["value"], e["value"]))
        elif a.startswith("SETSW"):
            check(what, b["switch"] != e["switch"], (b["switch"], e["switch"]))
        elif cat == "PROJECTS":
            check(what, e["value"] == "SAVED", (b["value"], e["value"], e["toast"]))
        elif cat == "THEME":
            check(what, e["theme"] == i and e["value"] == "IN USE", (e["theme"], e["value"]))
        else:
            check(what, e["toast"] != ";", e["toast"])
r = go([f"0:tab={SETTINGS}", "finger=2", "40:touch=SETTAB:6:0", "100:touch=SETDO:2:1", "160:touch=SETDO:2:1", "220:state", "280:touch=SETDO:2:1", "340:state", "400:touch=SETDO:2:0", "460:state",
        "520:touch=SETDO:2:0", "580:state"])
t = [x["toast"] for x in r.states]
check("a project: SAVE over one asks first, LOAD asks first", t[0].startswith("SAVE OVER") and "press it again" in t[0] and t[1].startswith("PROJECT SAVED") and t[2].startswith("LOAD?") and t[3].startswith("PROJECT LOADED"), t)
r = go([f"0:tab={SETTINGS}", "finger=2", "40:touch=SETTAB:2:0", "100:touch=SETDO:3:0", "160:midi=B0 15 7F", "220:hots", "state"], FULL)
check("LEARN by touch takes the next knob", any(x[0] == "SETDO" and x[2] == 1 for x in hots(r)[0][1]), r.states[0]["toast"])
r = go([f"0:tab={SETTINGS}", "finger=2", "40:touch=SETTAB:7:0", "100:hots", "160:drag=SETROW:5/0/-200", "220:hots", "state"])
a, b = ({x[1] for x in l if x[0] == "SETROW"} for _, l in hots(r))
check("a long list is scrolled with a drag, and no theme is chosen by it", max(b) > max(a) and r.states[0]["theme"] == "0", (sorted(a), sorted(b), r.states[0]["theme"]))

# ---- 4. the pad, the mouse and fingers in turns; leaving the window
s = go(["0:finger=2", "60:touch=LAYER:1:0", "120:state", "180:tap=B", "240:state", "300:mclick=TAB:2:0", "360:state", "420:tap=R1", "480:state"]).states
check("the pad's B closes a panel that a finger opened, and does nothing else", (s[0]["layer"], s[1]["layer"], s[1]["held"], s[1]["ptr"]) == ("1", "0", "00000000", "0"), [(x["layer"], x["ptr"]) for x in s])
check("then the mouse, then the pad again", s[2]["tab"] == "STEPS" and s[2]["ptr"] == "1" and s[3]["tab"] == "PARTICLES" and s[3]["ptr"] == "0", [(x["tab"], x["ptr"]) for x in s])
s = go(["0:finger=2", f"0:tab={STEPS}", "60:touch=LAYER:2:0", "120:touch=STEP:0:1", "180:state", "240:touch=STEP:0:1", "300:state"]).states
check("a touch beside an open panel closes it and sets no step", s[0]["layer"] == "0" and s[0]["in"] == "0" and s[1]["in"] == "1", [(x["layer"], x["in"]) for x in s])
r = go(["0:finger=2", "60:hold=PERF:0:0@1", "hold=PERF:3:0@2", "120:away", "180:state", "240:lift=1", "lift=2", "300:state"])
check("the window goes away under two fingers: nothing goes on sounding", set(r.states[0]["held"]) == {"0"} and not r.hanging(), r.states[0]["held"])

s = go([f"0:tab={SETTINGS}", "finger=2", "40:touch=SETTAB:5:0"] + ["wheel=300:400:-1"] * 9 + ["finger=2", "100:hold=SETVAL:9:1@1", "110:touch=SETTAB:4:0@2", "120:state", "900:state", "lift=1", "960:state"]).states
check("an arrow is held while another finger opens another page: it does nothing there", all((x["cat"], x["row"]) == ("PARTS", "0") for x in s) and len({x["value"] for x in s}) == 1, [(x["cat"], x["row"], x["value"]) for x in s])

# ---- 5. many fingers of a child
ROUNDS = int(os.environ.get("FUZZ", "12"))


def mash(seed):
    g = random.Random(seed)
    size = g.choice(SIZES)
    w, h = map(int, size.split("x"))
    s, ms, down, pad = ["0:finger=2"], 0, set(), []
    for _ in range(500):
        ms += g.choice((2, 8, 20, 40))
        x, y, f, k = g.randrange(w), g.randrange(h), g.randrange(1, 13), g.random()
        if k < 0.45:
            s.append(f"{ms}:fdown={f}:{x}:{y}")
            down.add(f)
        elif k < 0.7:
            s.append(f"{ms}:fmove={f}:{x}:{y}")
        elif k < 0.9:
            s.append(f"{ms}:lift={f}")
            down.discard(f)
        elif k < 0.94:
            s.append(f"{ms}:click={x}:{y}")
        elif k < 0.97:
            s.append(f"{ms}:tap={g.choice(BUTTONS)}")
        elif k < 0.98:
            s.append(f"{ms}:away")
        else:
            s.append(f"{ms}:wheel={x}:{y}:{g.choice((-2, -1, 1, 3))}")
    s += [f"{ms + 50}:lift={f}" for f in range(1, 13)]
    return seed, size, go(s, FULL, f"mash{seed}", S4A_RES=size)


with ThreadPoolExecutor(4) as ex:
    n = 0
    for seed, size, r in ex.map(mash, range(ROUNDS)):
        check(f"random fingers {seed} at {size}: no crash, no note left on", r.code == 0 and not r.hanging(), (r.code, r.hanging(), r.err[-300:]))
        n += len(r.notes())
print(f"  random fingers: {ROUNDS} rounds, {n} notes")
sys.exit(finish("mouse and touch"))
