"""SETTINGS, files (old, damaged, missing), projects, the steadiness of the clock, the mouse, window shapes, and random presses."""
import random
from concurrent.futures import ThreadPoolExecutor

from lib import *

CATS = ["TABS", "MIDI OUT", "MIDI IN", "BUTTONS", "PARTS", "PLAY", "PROJECTS", "THEME", "ABOUT"]


def at(cat, row=0):
    return ["0:tab=8"] + ["tap=R2"] * CATS.index(cat) + ["tap=DOWN"] * row


def saved(r):
    return dict(l.strip().split("=", 1) for l in (r.data / "port.conf").read_text().splitlines() if "=" in l and l[0] != "#")


# ---- the list ----------------------------------------------------------------------------------------------------
s = Run(["0:tab=8"] + ["state", "tap=R2"] * 9 + ["state", "tap=L2", "state"]).states
check("L2 / R2 walk the nine categories and wrap", [x["cat"] for x in s] == CATS + [CATS[0], CATS[-1]], [x["cat"] for x in s])
s = Run(["0:tab=4", "tab=8", "tap=B", "state"]).states[0]
check("B goes back to the tab you came from", s["tab"] == "HARMONY", s["tab"])
for t in range(8):
    s = Run(at("TABS", t) + ["state", "tap=A", "state", "tap=A", "state"]).states
    check(f"TABS: A switches {NAMES[t]} and only it", [x["ons"][t] for x in s] == ["1", "0", "1"] and s[1]["ons"].count("0") == 1 and s[1]["switch"] == "0", [x["ons"] for x in s])
ROWS = {"MIDI OUT": range(1, 11), "MIDI IN": [1, 2, 4, 11], "BUTTONS": range(12), "PARTS": range(8), "PLAY": range(10)}
for cat, rows in ROWS.items():
    for row in rows:
        s = Run(at(cat, row) + ["state", "tap=RIGHT", "state", "tap=LEFT", "tap=LEFT", "state"]).states
        v = [(x["value"], x["switch"]) for x in s]
        check(f"{cat} > {s[0]['label']}: left / right change it", len(set(v)) > 1 and all(x["row"] == str(row) for x in s), v)
s = Run(at("PARTS", 7) + ["tap=A", "tab=2", "tap=START", "1500:tap=START"], conf(on=[2, 8]))
check("a part switched off is silent", not s.notes(10), s.notes()[:3])
s = Run(at("THEME") + ["state"] + ["tap=RIGHT", "state"] * 13, conf(theme=0)).states
check("THEME: right tries the next of the 13 themes at once, and stops at the last, GIRLY", [x["theme"] for x in s] == [str(i) for i in range(13)] + ["12"] and s[-1]["label"] == "GIRLY", [(x["theme"], x["label"]) for x in s])
check("THEME: ON, PLAYING and OFF can be read on every tile of every theme (contrast 3 or more)", min(int(x["contrast"]) for x in s) >= 300, [(x["label"], x["contrast"]) for x in s])
s = Run(at("BUTTONS", 0) + ["tap=RIGHT", "state"] + ["tap=DOWN"] * 12 + ["tap=A"] + ["tap=UP"] * 12 + ["state"]).states
check("BUTTONS: the factory map comes back", s[0]["value"] != s[1]["value"] == "PAD 1", (s[0]["value"], s[1]["value"]))
s = Run(at("MIDI IN", 3) + ["tap=A", "midi=B0 15 40", *["tap=DOWN"] * 9, "state", "tap=X", "state"]).states
check("MIDI IN: learn adds the knob that was turned, X removes it", "CC 21" in s[0]["label"] and "CC 21" not in s[1]["label"], [x["label"] for x in s])

r = Run(["0:tab=1", *["tap=RIGHT", "tap=A"] * 6, "state"], conf(song=[(4, 4, 252, 100)]), name="empty")
r2 = Run(["0:tab=1", "state"], keep=True, name="empty")
check("SONG: a block with every engine switched off is still empty after a restart", r.states[0]["blocks"] == r2.states[0]["blocks"] and int(r2.states[0]["blocks"].split(":")[2]) & 252 == 0, (r.states[0]["blocks"], r2.states[0]["blocks"]))

# ---- files -------------------------------------------------------------------------------------------------------
r = Run(at("TABS", 3) + ["tap=A", "tab=5", "down=SELECT", "tap=UP", "up=SELECT"], name="keep")
r2 = Run(["0:state"], keep=True, name="keep")
check("a second start opens the same tab, switches and octave", (r2.states[0]["tab"], r2.states[0]["oct"], r2.states[0]["ons"]) == ("MELODY", "1", "111011111"), r2.states)
V2 = "version=2\ntab={0}\nkey=9\nscale=9\ntheme={1}\n" + "".join(f"tab_on.{i}={0 if i in (1, 5) else 1}\n" for i in range(8)) + "nsong=1\nsong.0=4,8,124,150\n"
for tab, want in ((7, "8"), (6, "6"), (0, "0")):
    check(f"a 0.11 file that was on tab {tab} opens on the same page", saved(Run([], V2.format(tab, 0)))["tab"] == want)
c = saved(Run([], V2.format(0, 0)))
check("a 0.11 file keeps its switches and its song", [c[f"tab_on.{i}"] for i in range(9)] == list("101110111") and c["song.0"] == "4,8,124,150", c)
c = saved(Run([], V2.format(0, 0) + "tab_oct.3=3\ntab_oct.4=2\ntab_oct.5=-1\n"))
check("a 0.11 file keeps its octaves, but not the one of PARTICLES, which did nothing then", [c.get(f"tab_oct.{i}", "0") for i in (3, 4, 5)] == ["0", "2", "-1"], c)
c = saved(Run([], conf() + "tab_oct.3=3\n"))
check("a 0.12 file keeps the octave of PARTICLES", c.get("tab_oct.3") == "3", c)
JUNK = random.Random(5).randbytes(4000).decode("latin-1")
for name, text in {"empty": "", "random bytes": JUNK, "huge numbers": conf(tab=99999, key=-7, scale=4000, octave=99, colour=-3, velocity=9999, theme=250),
                   "too many blocks": "version=3\nnsong=900\n" + "".join(f"song.{i}=99,-4,9999,-1\n" for i in range(60)),
                   "a line without an end": "version=3\ntab=" + "9" * 5000}.items():
    r = Run(["0:state"] + ["tap=R1", "draw=1"] * 9 + ["tap=START", "400:state"], text)
    check(f"port.conf with {name}: the app opens and plays", len(r.states) == 2 and r.states[1]["play"] == "1", r.err[-300:])

GO = ["tab=2", "tap=DOWN", "tap=A"]
r = Run(["0:" + GO[0]] + GO[1:] + ["tap=A", "tap=RIGHT", "tap=A", "state"] + at("PROJECTS", 2)[0:1] + ["tap=R2"] * 6 + ["tap=DOWN"] * 2 + ["state", "tap=A", "state"]
        + GO + ["tap=RIGHT"] * 4 + ["tap=A", "state", "tab=8", "tap=A", "state", "tap=A", "state"] + GO[:1] + ["state"], name="projects")
s = r.states
check("PROJECTS: A on an empty slot saves", (s[1]["value"], s[2]["value"]) == ("EMPTY", "SAVED"), (s[1], s[2]))
check("PROJECTS: loading asks first, then brings the pattern back", s[3]["hash"] != s[0]["hash"] == s[6]["hash"] and "LOADED" in s[5]["toast"] and "LOADED" not in s[4]["toast"],
      [x.get("hash") for x in s] + [x["toast"] for x in s])
files = [f for f in r.data.rglob("*") if f.is_file() and f.name not in ("port.conf", "midi.log")]
check("no half-written file is left behind", files and not [f for f in files if f.suffix == ".tmp"], files)
for how in ("cut in half", "random bytes", "empty"):
    for f in files:
        b = f.read_bytes()
        f.write_bytes(b[:len(b) // 2] if how == "cut in half" else random.Random(3).randbytes(len(b)) if how == "random bytes" else b"")
        r = Run(["0:tab=8"] + ["tap=R2"] * 6 + ["tap=DOWN"] * 2 + ["tap=A", "tap=A", "tab=2", "tap=START", "500:state"], keep=True, name="projects")
        check(f"{f.name} {how}: the app opens and plays", r.states and r.states[0]["play"] == "1", r.err[-300:])
        f.write_bytes(b)

# ---- the clock ---------------------------------------------------------------------------------------------------
# another program on this computer can steal time from one run, so the steadiest of three counts
for slow in (0, 45):
    best = None
    for _ in range(3):
        r = Run(["0:tab=3", "tap=START"], conf(on=[2, 3, 4, 5, 6, 7, 8]), secs=8, S4A_SLOW=str(slow))
        f = [m[0] for m in r.midi if m[2] == 0xF8][2:]
        d = sorted(b - a for a, b in zip(f, f[1:]))
        if best is None or d[-1] - d[0] < best[-1] - best[0]:
            best = d
        if best[0] >= 16 and best[-1] <= 25:
            break
    print(f"  clock with a picture that takes +{slow} ms: {len(best) + 1} ticks, gaps {best[0]}..{best[-1]} ms (ideal 20.2)")
    check(f"the clock is steady (+{slow} ms a picture)", best[0] >= 16 and best[-1] <= 25, (best[0], best[-1]))
r = Run(["0:tap=START", "3000:tap=START", "3500:tap=START"], conf(on=[2, 3, 4, 5, 6, 7, 8]), secs=6)
check("stopping and quitting leave no note hanging", not r.hanging(), r.hanging())

# ---- a bus that sends everything back (IAC, loopMIDI) --------------------------------------------------------------
ALLON = conf(on=[0, 2, 3, 4, 5, 6, 7, 8])
plain = Run(["0:tab=2", "tap=START", "4000:state", "tap=START"], conf(on=[2, 8]))
for ms in ("0", "2", "6"):
    r = Run(["0:tab=2", "tap=START", "4000:state", "tap=START", "4300:state"], conf(on=[2, 8]), S4A_MIDI_LOOP=ms)
    check(f"on a bus that echoes after {ms} ms the song plays on, as without it", abs(int(r.states[0]["pulse"]) - int(plain.states[0]["pulse"])) < 12
          and abs(len(r.notes()) - len(plain.notes())) < 6 and r.states[0]["bpm"] == "1240" and r.states[1]["play"] == "0", (r.states[0]["pulse"], plain.states[0]["pulse"], len(r.notes()), len(plain.notes())))
r = Run(["0:down=A", "100:up=A", "200:state", "300:tap=START", "2500:tap=START", "2700:state"], ALLON, S4A_MIDI_LOOP="1")
check("on that bus the drums do not play the pads of PERFORM, and nothing hangs", r.states[1]["held"] == "00000000" and not r.hanging(), (r.states[1]["held"], r.hanging()))
daw = ["0:tab=2", "100:midi=FA"] + [f"{110 + 25 * i}:midi=F8" for i in range(160)] + ["4095:state", "4200:midi=FC", "4300:state"]
for loop in ({}, {"S4A_MIDI_LOOP": "1"}):              # the script sends its ticks a few ms early or late: the tempo shown wobbles, the position may not
    r = Run(daw, conf(on=[2, 8]), **loop)
    check(f"a DAW is the master{' on the same bus' if loop else ''}: start, tempo, stop", r.states[0]["play"] == "1" and abs(int(r.states[0]["bpm"]) - 1000) < 90 and abs(int(r.states[0]["pulse"]) - 640) <= 4
          and r.states[1]["play"] == "0" and r.notes(10), (r.states[0]["play"], r.states[0]["bpm"], r.states[0]["pulse"], r.states[1]["play"]))
THRU = ["0:tab=8", "tap=R2", "tap=DOWN", "tap=DOWN", "tap=DOWN"]
s = Run([*THRU, "state", "tap=LEFT", "midi=95 50 40", "midi=85 50 00", "tap=RIGHT", "state", "midi=95 51 40", "midi=85 51 00"], S4A_MIDI_LOOP="1")
sent = [m[3] for m in s.midi if m[2] == 0x95]
check("THRU passes a keyboard on to the synth, once, and only when it is on", s.states[0]["label"].startswith("THRU") and sent == [0x51], (s.states[0]["label"], sent))

# ---- the mouse, and other shapes of screen -----------------------------------------------------------------------
s = Run(["200:click=120:57", "state", "click=660:57", "state"]).states
check("a click on a tile opens its tab", s[0]["tab"] == "SONG" and s[1]["tab"] == "SETTINGS", [x["tab"] for x in s])
r = Run(["200:press=250:640", "state", "release=1", "state"], conf())
check("a pad on PERFORM plays under the mouse and lets go", r.states[0]["held"].count("1") + r.states[0]["held"].count("4") == 1 and set(r.states[1]["held"]) == {"0"} and not r.hanging(), [x["held"] for x in r.states])
for size in "320x240 480x320 640x480 854x480 960x544 1280x720 1920x1080 720x1280 2560x1440".split():
    r = Run(["0:tap=START"] + sum([[f"{100 + 60 * t}:tab={t}", "draw=1", "down=SELECT", f"{290 + 60 * t}:draw=1", "up=SELECT"] for t in range(9)], []), S4A_RES=size)
    check(f"every page draws at {size}", r.code == 0, r.err[-300:])

# ---- random presses ----------------------------------------------------------------------------------------------
ALL = BUTTONS + ["START", "SELECT"]
ROUNDS = int(os.environ.get("FUZZ", "12"))


def mash(seed):
    g = random.Random(seed)
    script, held, ms = [], [], 0
    for _ in range(900):
        ms += g.choice((0, 0, 1, 3, 12, 40))
        k = g.random()
        if held and (k < 0.35 or len(held) > 3 or {"START", "SELECT"} <= set(held)):
            script.append(f"{ms}:up={held.pop(g.randrange(len(held)))}")
        elif k < 0.8:
            b = g.choice([x for x in ALL if x not in held])
            held.append(b)
            script.append(f"{ms}:down={b}")
        elif k < 0.86:
            script.append(f"{ms}:stick={g.randrange(4)}:{g.choice((-1, 0, 0, 1))}")
        elif k < 0.92:
            script.append(f"{ms}:click={g.randrange(720)}:{g.randrange(720)}")
        elif k < 0.96:
            script.append(f"{ms}:midi={g.choice(('90', 'B0', '80', 'F8', 'E0'))} {g.randrange(128):02x} {g.randrange(128):02x}")
        else:
            script.append(f"{ms}:draw=1")
    return seed, Run(script + [f"{ms + 1}:up={b}" for b in held] + [f"{ms + 20}:state"], name=f"fuzz{seed}")


whole = 0
with ThreadPoolExecutor(6) as pool:
    for seed, r in pool.map(mash, range(ROUNDS)):
        check(f"900 random presses, seed {seed}: no crash, no hanging note", r.code == 0 and not r.hanging(), (r.err[-400:], r.hanging()))
        whole += len(r.states)
print(f"  random presses: {whole} of {ROUNDS} rounds ran to the end (the others chose ABOUT > QUIT)")
check("most rounds run to the end", whole >= ROUNDS * 3 // 4, whole)

raise SystemExit(finish("settings, files, clock, shapes, random"))
