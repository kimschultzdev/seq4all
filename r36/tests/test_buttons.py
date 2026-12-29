"""The button grammar, the tab switches, PERFORM and SONG."""
from concurrent.futures import ThreadPoolExecutor

from lib import *

IGNORE = ("pulse", "alive", "lives", "live", "fn")


def same(a, b, ignore=IGNORE):
    return {k: v for k, v in a.items() if k not in ignore} == {k: v for k, v in b.items() if k not in ignore}


# ---- shoulders, transport -------------------------------------------------------------------------------------
s = Run(sum([["tap=R1", "state"] for _ in range(9)], []) + ["tap=L1", "state"]).states
check("R1 walks the nine tabs and wraps, L1 goes back", [x["tab"] for x in s] == NAMES[1:] + NAMES[:1] + [NAMES[8]], [x["tab"] for x in s])
s = Run(["tap=START", "state", "tap=START", "state", "down=START", "tap=X", "up=START", "state", "down=START", "tap=UP", "tap=UP", "tap=DOWN", "up=START", "state"]).states
check("START plays and stops", [x["play"] for x in s[:2]] == ["1", "0"], s)
check("START + X opens SETTINGS and does not start the song", s[2]["tab"] == "SETTINGS" and s[2]["play"] == "0", s[2])
check("START + up / down is the tempo", s[3]["bpm"] == "1250" and s[3]["play"] == "0", s[3]["bpm"])
r = Run(["down=START", "tap=R3", "up=START"])
check("START + R3 silences all 16 channels", len({m[2] for m in r.midi if m[3] == 123 and m[2] & 0xF0 == 0xB0}) == 16, r.midi[:4])
s = Run(["0:down=START", "0:tap=L3", "500:tap=L3", "1000:tap=L3", "1500:tap=L3", "1500:up=START", "1600:state"], secs=2).states
check("START + L3 taps the tempo", abs(int(s[0]["bpm"]) - 1200) < 25, s[0]["bpm"])
s = Run(["0:tab=2", "0:tap=START", "1500:down=START", "1500:tap=L2", "1500:up=START", "1520:state"], secs=2).states
check("START + L2 goes to the start and keeps playing", s[0]["play"] == "1" and int(s[0]["pulse"]) < 20, s[0]["pulse"])
import time
t = time.time()
Run(["100:down=SELECT", "100:down=START"], secs=8)
check("SELECT + START for a second quits", time.time() - t < 4, time.time() - t)
s = Run(sum([[f"{100 + 57 * i}:down=SELECT", "down=START", f"{130 + 57 * i}:up=START", "up=SELECT"] for i in range(30)], []) + ["state"]).states
check("SELECT + START for an instant never quits, nor starts the song", s and s[0]["quit"] == "0" and s[0]["play"] == "0", s)
s = Run(["100:down=SELECT", "down=START", "900:state"], secs=8).states
check("... nor for 0.8 of a second", s and s[0]["quit"] == "0", s)
for how, go in {"a pad held": ["down=A"], "a pad latched": ["tap=L3", "tap=A"], "a chord pad held": ["down=L2", "down=A"], "a HARMONY chord held": ["tab=4", "tap=DOWN", "tap=A", "down=A"]}.items():
    r = Run(["0:draw=1", *go, "400:quit=1"])
    check(f"quitting with {how} closes its notes", r.notes() and not r.hanging(), (r.notes(), r.hanging()))
t = time.time()
Run(["100:down=START", "100:tap=X", "100:up=START", "200:tap=L2", "300:state", "300:tap=DOWN", "300:tap=DOWN", "300:tap=DOWN", "300:tap=DOWN", "300:tap=DOWN", "300:tap=DOWN", "400:tap=A"], secs=8)
check("SETTINGS > ABOUT > QUIT quits", time.time() - t < 4, time.time() - t)

# ---- what a held layer lists is what works, and nothing else does -----------------------------------------------
WHERE = {
    "PERFORM": ["tab=0"], "SONG": ["tab=1", "tap=Y", "tap=Y", "tap=UP"], "SETTINGS": ["tab=8"],
    "STEPS": ["tab=2"], "STEPS inside": ["tab=2", "tap=DOWN", "tap=A"], "PARTICLES": ["tab=3"], "PARTICLES inside": ["tab=3", "tap=DOWN", "tap=A"],
    "HARMONY": ["tab=4"], "MELODY": ["tab=5"], "ALEATORIC": ["tab=6"], "BREAKBEAT": ["tab=7"], "HARMONY off": ["tab=4", "tap=A"], "SONG off": ["tab=1", "down=SELECT", "tap=A", "up=SELECT"],
}
SONG2 = conf(song=[(1, 4, 60, 85), (2, 4, 60, 85)])


def layer_check(job):
    layer, where, b, listed = job
    go = WHERE[where]
    x = Run(["0:" + go[0]] + go[1:] + [f"60:down={layer}", "state", f"tap={b}", "state", f"up={layer}"], SONG2, name=f"layer-{layer}-{where}-{b}".replace(" ", "-")).states
    return layer, where, b, listed, not same(x[0], x[1]), x


jobs = []
for layer, key in (("SELECT", "help"), ("START", "project")):
    for where, go in WHERE.items():
        listed = Run(["0:" + go[0]] + go[1:] + ["state"], SONG2).states[0][key].split()
        jobs += [(layer, where, b, listed) for b in BUTTONS]
with ThreadPoolExecutor(8) as pool:
    for layer, where, b, listed, does, x in pool.map(layer_check, jobs):
        check(f"{layer} + {b} on {where}: {'listed' if b in listed else 'not listed'}, {'works' if does else 'does nothing'}", does == (b in listed),
              (listed, x[0].get("toast"), x[1].get("toast")))

# ---- the switches ------------------------------------------------------------------------------------------------
CH = {STEPS: None, PARTICLES: 4, HARMONY: 3, MELODY: 1, ALEATORIC: 5, BREAKBEAT: 10}
for t in ENGINES:
    r = Run([f"0:tab={t}", "0:tap=START", "3000:state", "3000:tap=A", "3000:state", "3200:state"], conf(on=[t, 8]), secs=6)
    a, b, c = r.states
    n = r.notes(CH[t])
    others = [m for m in r.notes() if CH[t] and m[2] & 15 != CH[t] - 1 and not (t == HARMONY and m[2] & 15 == 1)]
    check(f"{NAMES[t]} alone plays, on its channel only", len(n) > 2 and not others, (len(n), others[:3]))
    check(f"{NAMES[t]}: A on the head switches it off, at once and with every note closed", (a["on"], a["live"], b["on"], b["live"]) == ("1", "1", "0", "0")
          and not [m for m in r.notes() if m[0] > n[0][0] + 3400] and not r.hanging(), (a["live"], b["live"], r.hanging()))
r = Run([f"0:tap=START", "3000:tap=START"], conf(on=[8]), secs=4)
check("with every tab off, START is silent", not r.notes(), r.notes()[:3])
r = Run(["0:tap=START", "2500:tap=START"], conf(on=[2, 3, 4, 5, 6, 7, 8]), secs=3)
check("with SONG off, every tab that is on plays", {m[2] & 15 for m in r.notes()} >= {0, 1, 2, 3, 4, 9}, {m[2] & 15 for m in r.notes()})
s = Run(["0:tab=4", "0:tap=START", "2500:tap=A", "2500:state", "2520:tap=A", "2520:state", "4500:state"], conf(on=[4, 8]), secs=5).states
check("switched on while playing, a tab waits for the bar line", [x["live"] for x in s] == ["0", "0", "1"], s)
s = Run(["0:tab=2", "down=SELECT", "tap=UP", "tap=UP", "up=SELECT", "state", "tab=4", "down=SELECT", "tap=LEFT", "up=SELECT", "state", "tap=RIGHT", "state"]).states
check("octave and channel belong to the tab", s[0]["oct"] == "2" and s[1]["oct"] == "0" and s[1]["ch"] == "2" and s[2]["ch"] == "3", s)
up = Run(["0:tab=3", "down=SELECT", "tap=UP", "tap=UP", "up=SELECT", "tap=START"], conf(on=[3, 8]), secs=6).notes(4)
at0 = Run(["0:tab=3", "tap=START"], conf(on=[3, 8]), secs=6).notes(4)
mean = lambda n: sum(m[3] for m in n) / max(1, len(n))
check("the octave moves PARTICLES by two octaves", 17 < mean(up) - mean(at0) < 31, (mean(up), mean(at0)))

# ---- PERFORM -----------------------------------------------------------------------------------------------------
r = Run([x for b in "A B X Y UP LEFT RIGHT DOWN".split() for x in (f"tap={b}",)])
check("the eight pads play the scale, on and off", [m[3] for m in r.notes(1)] == [69, 71, 72, 74, 76, 77, 79, 81] and not r.hanging(), [m[3] for m in r.notes()])
r = Run(["down=L2", "tap=A", "up=L2", "down=R2", "tap=A", "up=R2"])
check("L2 makes a chord on the harmony channel, R2 a bass note", len(r.notes(3)) == 4 and len(r.notes(2)) == 1 and not r.hanging(), r.notes())
r = Run(["tap=L3", "tap=A", "state", "tap=A", "state", "tap=B", "tab=1", "state"])
check("latch holds a pad until it is pressed again, and leaving the tab lets go", [x["held"] for x in r.states[:2]] == ["10000000", "00000000"] and not r.hanging(), (r.states, r.hanging()))
s = Run(["0:stick=0:1", "300:stick=0:0", "300:stick=3:1", "600:stick=3:0", "700:state"]).states[0]
check("the sticks turn KEY and VELOCITY", s["key"] != "9" and int(s["vel"]) > 100, (s["key"], s["vel"]))
r = Run(["0:down=L2", "0:stick=0:1", "200:stick=0:0", "300:up=L2", "300:state"])
check("with CHORD held the sticks send their CC and turn nothing", [m for m in r.midi if m[2] == 0xB2 and m[3] == 1] and r.states[0]["key"] == "9", r.midi[:5])
r = Run(["midi=90 24 50", "state", "midi=90 24 00", "state", "tap=A"])
check("a mapped key plays pad 1 with its own velocity; note-on with velocity 0 lets go", [m[3:] for m in r.notes()][:1] == [(69, 80)] and r.states[1]["held"] == "00000000" and not r.hanging(), (r.notes(), r.states))
check("a key's velocity does not change the pads'", r.notes()[-1][4] == 100, r.notes())
r = Run(["tab=2", "midi=90 24 50", "state", "midi=80 24 00"])
check("the pads belong to PERFORM: on another tab a mapped key is silent", not r.notes(), r.notes())

# ---- SONG --------------------------------------------------------------------------------------------------------
TWO = [(0, 1, 1 << ALEATORIC, 100), (4, 1, 1 << STEPS, 100)]
r = Run(["0:tap=START"], conf(song=TWO), secs=9)
bars = {b: sorted({m[2] & 15 for m in r.notes() if b * 384 <= m[1] < (b + 1) * 384 - 3 and m[1] % 384 > 3}) for b in range(4)}
check("each block plays its own engines, from its first beat to its last", bars[0] == bars[2] == [4] and 9 in bars[1] and 4 not in bars[1] and bars[1] == bars[3], bars)
kicks = [m[1] % 384 for m in r.notes(10) if m[3] == 36 and m[1] // 384 == 1]
check("the block's first beat is not missing", kicks and kicks[0] < 6, kicks)
r = Run(["0:tap=START", "1500:tab=6", "1600:state", "1700:tab=3", "1800:tab=4", "1900:tab=2", "2000:state"], conf(song=[(4, 16, 1 << STEPS, 100)]), secs=4)
check("looking at a tab starts nothing the block does not play", [x["lives"] for x in r.states] == ["011000000"] * 2 and not r.notes(5) and not r.notes(4), [x["lives"] for x in r.states])
r = Run(["0:tap=START"], conf(song=[(4, 1, 252, 100)], loop=0), secs=5)
check("without LOOP the song ends on its bar line, every note closed", max(m[1] for m in r.notes()) < 384 and not r.hanging() and any(m[2] == 0xFC for m in r.midi), (max(m[1] for m in r.notes()), r.hanging()))
B3 = [(0, 2, 40, 55), (1, 4, 60, 85), (4, 8, 124, 150)]
s = Run(["tab=1", "state", "tap=DOWN", "tap=R2", "state", "tap=X", "state", "tap=Y", "state", "down=SELECT", "tap=DOWN", "up=SELECT", "state", "down=SELECT", "tap=B", "up=SELECT", "state",
         "tap=RIGHT", "tap=A", "state", "tap=B", "state"], conf(song=B3)).states
types = [[int(b.split(":")[0]) for b in x["blocks"].split(";") if b] for x in s]
check("L2 / R2 change the bars", s[1]["blocks"].split(";")[1].split(":")[1] == "5", s[1]["blocks"])
check("X changes the section, Y adds, SELECT moves and deletes", types[2] == [0, 2, 4] and types[3] == [0, 2, 2, 4] and types[4] == [0, 2, 4, 2] and types[5] == [0, 2, 4], types)
b2 = lambda x: int(x["blocks"].split(";")[2].split(":")[2])
check("right then A switches one engine of the block, B goes back to the section", b2(s[6]) == (b2(s[5]) ^ (1 << STEPS)) | 1 and s[6]["col"] == "1" and s[7]["col"] == "0", (s[5]["blocks"], s[6]["blocks"]))
s = Run(["0:tab=1", "tap=DOWN", "tap=A", "500:state", "tap=UP", "down=SELECT", "tap=DOWN", "up=SELECT", "state", "tap=Y", "state", "down=START", "tap=RIGHT", "up=START", "state", "down=START", "tap=R2", "up=START", "state"],
        conf(song=B3)).states
check("A plays from the block; moving and adding blocks leaves the playing one playing", [x["cur"] for x in s[:3]] == ["1", "0", "0"] and s[0]["play"] == "1", [(x["cur"], x["blocks"]) for x in s])
check("START + right is the next block, START + R2 the loop", s[3]["cur"] == "1" and s[4]["loop"] == "0", [(x["cur"], x["loop"]) for x in s])

raise SystemExit(finish("buttons, switches, PERFORM, SONG"))
