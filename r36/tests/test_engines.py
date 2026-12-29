"""The six engine pages: moving around, every knob, trick and setting, the step grid, and that what is shown is what plays."""
from lib import *


def pairs(s):
    return dict(x.split(":", 1) for x in s.split(";") if x)


IN = ["tap=DOWN", "tap=A"]                      # from the head into the picture
st = lambda t, *steps, **k: Run([f"0:tab={t}", *steps], **k).states

# ---- moving around: head on top, then KNOBS | PICTURE | TRICKS ---------------------------------------------------
s = st(HARMONY, "state", "tap=DOWN", "state", "tap=LEFT", "state", "tap=DOWN", "state", "tap=RIGHT", "tap=RIGHT", *["tap=DOWN"] * 9, "state", "tap=B", "state")
pos = [(x["row"], x["col"]) for x in s]
check("head > picture > KNOBS, TRICKS is a column of eight", pos == [("0", "0"), ("3", "0"), ("1", "0"), ("1", "1"), ("2", "7"), ("2", "7")], pos)
s = st(HARMONY, *IN, "state", "tap=B", "state", "tap=A", "tap=R1", "tap=L1", "state")
check("A enters the picture, B leaves it, and so does changing tab", [x["in"] for x in s] == ["1", "0", "0"], s)

# ---- knobs, tricks, settings: every one of them, on every engine ---------------------------------------------------
SETS = {PARTICLES: ["PHYSICS", "PARTICLE", "RANGE"], HARMONY: ["VOICING", "CHORD LENGTH", "BASS PATTERN"], MELODY: ["STYLE", "PHRASE LENGTH"],
        ALEATORIC: ["ALGORITHM", "STEP RATE"], BREAKBEAT: ["LOOP LENGTH"]}
SIZE = {(PARTICLES, 0): 6, (PARTICLES, 1): 6, (PARTICLES, 2): 4, (HARMONY, 0): 7, (HARMONY, 1): 3, (HARMONY, 2): 7, (MELODY, 0): 9, (MELODY, 1): 3,
        (ALEATORIC, 0): 6, (ALEATORIC, 1): 6, (BREAKBEAT, 0): 3}
for t in ENGINES:
    n = NAMES[t]
    for k in range(4):
        go = ["tap=DOWN", "tap=LEFT"] + ["tap=DOWN"] * k
        s = st(t, *go, "state", "down=A", "tap=RIGHT", "tap=RIGHT", "up=A", "state", "tap=L2", "tap=L2", "tap=L2", "state")
        v = [list(pairs(x["knobs"]).items()) for x in s]
        check(f"{n} knob {k + 1}: hold A + right and L2 turn it", v[0][k][1] != v[1][k][1] or v[1][k][1] != v[2][k][1], v)
        check(f"{n} knob {k + 1}: the other three stay", all([p for i, p in enumerate(x) if i != k] == [p for i, p in enumerate(v[0]) if i != k] for x in v), v)
        axis = Run([f"0:tab={t}", "state", f"stick={k}:0.9", f"300:stick={k}:0", "320:state", f"stick={k}:-0.9", f"900:stick={k}:0", "920:state"]).states
        a = [list(pairs(x["knobs"]).values()) for x in axis]
        check(f"{n} knob {k + 1}: stick direction {k + 1} turns it", len({x[k] for x in a}) > 1 and all(x[j] == a[0][j] for x in a for j in range(4) if j != k), a)
    s = st(t, "tap=DOWN", "tap=RIGHT", "state", *sum([["tap=A", "state", "tap=A", "state", "tap=DOWN"] for _ in range(8)], []))
    for k in range(8):
        a, b, c = s[2 * k]["tricks"], s[2 * k + 1]["tricks"], s[2 * k + 2]["tricks"]
        shot = b == a and "ONE SHOT" in s[2 * k + 1]["toast"]
        check(f"{n} trick {k + 1}: A switches it and only it, or it is a one shot", shot or (c == a and b[k] == "1" and b[:k] + b[k + 1:] == a[:k] + a[k + 1:]), (a, b, c, s[2 * k + 1]["toast"]))
    for i, box in enumerate(SETS.get(t, [])):
        s = st(t, *IN, *["tap=RIGHT"] * i, "state", *["tap=UP", "state"] * 12, *["tap=DOWN", "state"] * 22)
        v = [pairs(x["sets"]) for x in s]
        check(f"{n} {box}: {SIZE[t, i]} values, all reachable, each with a plain name", len({x[box] for x in v}) == SIZE[t, i] and all(c.isascii() and c.isprintable() for x in v for c in x[box]), {x[box] for x in v})
        check(f"{n} {box}: nothing else moves", all({k: w for k, w in x.items() if k != box} == {k: w for k, w in v[0].items() if k != box} for x in v))
    text = "".join(x["knobs"] + x["sets"] for x in st(t, *["tap=DOWN", "tap=LEFT"], *["tap=R2", "state"] * 36))
    check(f"{n}: no private symbol codes on the page", text.isascii() and text.isprintable(), repr(text[:80]))
    r = Run([f"0:tab={t}", "tap=DOWN", "tap=RIGHT"] + sum([["tap=A", "tap=DOWN"] for _ in range(8)], []) + ["tap=START"], conf(on=[t, 8]), secs=5)
    check(f"{n}: with all tricks on it still plays, and stops clean", len(r.notes()) > 1 and not r.hanging(), (len(r.notes()), r.hanging()))

# ---- the pictures stand in the middle of their panel, in every shape of screen -------------------------------------
for size in "720x720 640x480 480x320 1280x800 2400x1057 720x1280".split():
    for finger in (0, 2):
        s = [f"0:finger={finger}", "20:tap=START"] + ([f"30:finger={finger}"] if finger else [])
        for t in range(STEPS, SETTINGS):
            s += [f"{2100 + 40 * t}:tab={t}", "ink"]
        s += [f"2600:tab={ALEATORIC}", "tap=START", f"finger={finger}", "2700:ink"] + ["tap=DOWN", "tap=LEFT", "tap=DOWN", "tap=DOWN", "tap=DOWN"] + sum([["tap=L2", "ink"] for _ in range(7)], [])       # LENGTH 15 to 9: a last row that is not full
        out = [l.split() for l in Run(s, conf(on=[2, 3, 4, 5, 6, 7, 8]), S4A_RES=size).out.splitlines() if l.startswith("ink ")]
        check(f"{size}: every picture was measured", len(out) == 14, len(out))
        for i, (_, u, rows, whole) in enumerate(out):
            u, (l, r) = int(u[2:]), map(int, whole[4:].split(":"))
            n = NAMES[STEPS + i] if i < 6 else f"ALEATORIC with {22 - i} steps"
            check(f"{size}{' by touch' if finger else ''}: {n} is in the middle", abs(l - r) <= max(3, u // 3) or (n == "MELODY" and 0 <= r - l <= 10), (l, r))      # the first note's dot hangs over the bar line
            if i >= 6:                                      # stopped: no die is lit. The lowest two units are the slider
                worst = max((abs(a - b) for a, b, y in (map(int, p.split(":")) for p in rows[5:].split(",") if p) if y > 2 * u), default=999)
                check(f"{size}{' by touch' if finger else ''}: {n}: each row of dice is in the middle", worst <= 3, worst)

# ---- the pictures play -------------------------------------------------------------------------------------------
r = Run(["0:tab=4", *IN, "tap=R2", "100:down=A", "400:up=A"])
check("HARMONY: A holds the chosen chord and lets it go", len(r.notes(3)) >= 3 and not r.hanging(), (r.notes(), r.hanging()))
s = st(PARTICLES, *IN, "100:down=SELECT", "tap=B", "up=SELECT", "state", "tap=A", "tap=R2", "tap=A", "tap=R2", "tap=A", "state")
check("PARTICLES: SELECT + B empties the box, A drops one where the arrow is", int(s[1]["alive"]) >= int(s[0]["alive"]) + 3 and s[1]["at"] == "2", (s[0]["alive"], s[1]["alive"], s[1]["at"]))
r = Run(["0:tab=4", *IN, "100:down=A", "200:tab=0", "state", "300:up=A"])
check("HARMONY: a chord that is played by hand has its function: i is the tonic", r.states[0]["fn"] == "T", r.states[0]["fn"])
s = st(PARTICLES, "100:down=SELECT", "tap=B", "up=SELECT", "400:state", "tap=DOWN", "tap=A", "500:tap=A", "700:state")
check("PARTICLES: the box stays empty until one is dropped", (s[0]["alive"], s[1]["alive"]) == ("0", "1"), [x["alive"] for x in s])
check("BREAKBEAT: A plays the slice", Run(["0:tab=7", *IN, "tap=A"]).notes(10))
m = Run(["0:tab=5", *IN, "tap=START", "1500:tap=A", "3000:tap=START"], conf(on=[5, 8]))
check("MELODY: A writes a new motif while it plays", m.notes(1) and not m.hanging())

# ---- the step grid -------------------------------------------------------------------------------------------------
s = st(STEPS, *IN, "state", "tap=DOWN", "tap=DOWN", "tap=RIGHT", "state", *["tap=RIGHT"] * 30, *["tap=DOWN"] * 12, "state")
check("the cursor walks the tracks and stops at the edges", [(x["trk"], x["step"]) for x in s] == [("0", "0"), ("2", "1"), ("7", "15")] or s[2]["trk"] == "7", [(x["trk"], x["step"]) for x in s])
s = st(STEPS, *IN, "state", "tap=A", "state", "tap=A", "state")
check("A switches a step", s[0]["step_on"] == s[2]["step_on"] != s[1]["step_on"], s)
s = st(STEPS, *IN, "state", "tap=RIGHT", "tap=RIGHT", "tap=DOWN", "tap=B", "tap=A", "state")
check("moving and leaving edits nothing", s[0]["hash"] == s[1]["hash"])
note = [*IN, *["tap=DOWN"] * 4, *["tap=RIGHT"] * 2]
s = st(STEPS, *note, "state", "down=A", "tap=UP", "up=A", "state", "down=A", "tap=RIGHT", "up=A", "state")
if s[0]["step_on"] == "0":
    s = st(STEPS, *note, "tap=A", "state", "down=A", "tap=UP", "up=A", "state", "down=A", "tap=RIGHT", "up=A", "state")
check("hold A + up is the note, hold A + right the velocity, and the step stays on", s[1]["note"] != s[0]["note"] and s[2]["vel"] != s[1]["vel"] and s[2]["step_on"] == "1", s)
s = st(STEPS, *IN, "tap=X", "state", "tap=X", "state", "down=SELECT", "tap=X", "up=SELECT", "state")
check("X mutes the track, SELECT + X solos it", [(x["mute"], x["solo"]) for x in s] == [("1", "0"), ("0", "0"), ("0", "1")], s)
s = Run(["0:tab=2", "stick=0:1", "3000:stick=0:0", *IN, "tap=R2", "state", "tap=R2", "state", "tap=L2", "state"]).states
check("a longer track has pages: L2 / R2 move 16 steps", [x["step"] for x in s] == ["16", "32", "16"], [(x["step"], x["len"]) for x in s])
s = st(STEPS, "state", "down=SELECT", "tap=Y", "up=SELECT", "state", "down=SELECT", "tap=Y", "up=SELECT", "state")
check("SELECT + Y turns the knob page", len({x["knobs"] for x in s}) == 3, [x["knobs"] for x in s])


def kicks(*steps):
    r = Run(["0:tab=2", *IN, *steps, "tap=START", "2400:tap=START"], conf(on=[2, 8]))
    return sorted({round(m[1] % 384 / 24) % 16 for m in r.notes(10) if m[3] == 36})


full, cut = kicks(), kicks("tap=A")
check("a step switched off is not heard, the others are", full[0] == 0 and cut == full[1:], (full, cut))
check("a muted track is not heard", kicks("tap=X") == [])
r = Run(["0:tab=2", *IN, *["tap=DOWN"] * 4, "tap=A", "300:tap=A", "600:state"])
check("stopped, a step that is switched on is heard once", len(r.notes()) in (1, 2) and not r.hanging(), (r.notes(), r.hanging()))
r = Run(["0:tab=6", "tap=START", "5000:tap=Y", "5020:state", "tab=2", "state"], conf(on=[2, 6, 8]))
check("Y copies what an engine played into STEPS", "SAVED TO STEPS" in r.states[0]["toast"], r.states[0]["toast"])

raise SystemExit(finish("engine pages"))
