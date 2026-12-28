#!/usr/bin/env python3
"""seq4all on an Android device or VM: the release APK, a virtual gamepad, touch, and the test synth as its MIDI partner.
usage: test_android.py <adb serial> <folder for pictures>   (both APKs installed: package.sh android, tests/build.sh)
It clears seq4all's data on that device, and changes and restores the screen size."""
import json
import random
import re
import subprocess
import sys
import time
from pathlib import Path

SERIAL, OUT = sys.argv[1], Path(sys.argv[2])
PK, TS = "br.com.kimschultz.seq4all", "br.com.kimschultz.seq4all.testsynth"
HERE = Path(__file__).resolve().parents[3]
DATA = f"/sdcard/Android/data/{PK}/files"
OUT.mkdir(parents=True, exist_ok=True)
checks = bad = 0


def check(what, ok, info=""):
    global checks, bad
    checks += 1
    if not ok:
        bad += 1
        print(f"FAILED  {what}   {str(info)[:300]}", flush=True)


def sh(cmd, **k):
    return subprocess.run(["adb", "-s", SERIAL, "shell", cmd], capture_output=True, text=True, timeout=60, **k).stdout.strip()


def cmd(do, hexs=""):
    r = sh(f"am broadcast --include-stopped-packages -n {TS}/.Command --es do {do}" + (f" --es hex '{hexs}'" if hexs else ""))
    return r.splitlines()[-1] if r else ""


def pid():
    return sh(f"pidof {PK}")


def start(wait=2.5):
    sh(f"am start -W -n {PK}/.Seq4all")
    time.sleep(wait)


def home():
    sh("input keyevent HOME")
    time.sleep(1.2)


def log(who="synth", sent=True):
    """[(seconds, status, a, b)]: when it was sent, or when it came"""
    cmd("dump")
    out, st = [], 0
    for l in sh(f"cat /sdcard/Android/data/{TS}/files/log.txt").splitlines():
        w = l.split()
        if w[0] != who:
            continue
        b = [int(x, 16) for x in w[3:]]
        while b:
            n = 1 if b[0] >= 0xF8 else 2 if b[0] & 0xF0 in (0xC0, 0xD0) else 3
            m = (b[:n] + [0, 0])[:3]
            out.append((int(w[2 if sent and int(w[2]) else 1]) / 1e6, *m))
            b = b[n:]
    return out


def notes(l):
    return [m for m in l if m[1] & 0xF0 == 0x90 and m[3]]


def hanging(l):
    on = set()
    for _, s, a, b in l:
        if s & 0xF0 == 0x90 and b:
            on.add((s & 15, a))
        elif s & 0xF0 in (0x80, 0x90):
            on.discard((s & 15, a))
        elif s & 0xF0 == 0xB0 and a == 123:
            on = {k for k in on if k[0] != s & 15}
    return on


def conf():
    return dict(l.split("=", 1) for l in sh(f"cat {DATA}/port.conf").splitlines() if "=" in l)


def shot(name):
    p = OUT / f"{name}.png"
    p.write_bytes(subprocess.run(["adb", "-s", SERIAL, "exec-out", "screencap", "-p"], capture_output=True, timeout=60).stdout)
    return p.read_bytes()


def crashes():
    return [l for l in subprocess.run(["adb", "-s", SERIAL, "logcat", "-d", "-s", "AndroidRuntime:E", "DEBUG:F", "libc:F"], capture_output=True, text=True).stdout.splitlines()
            if PK in l and TS not in l or "Fatal signal" in l]


class Pad:
    """an Xbox 360 pad made of Android's own uinput tool"""
    KEY = {"B": 304, "A": 305, "Y": 307, "X": 308, "L1": 310, "R1": 311, "SELECT": 314, "START": 315, "L3": 317, "R3": 318}      # by position
    HAT = {"LEFT": (16, -1), "RIGHT": (16, 1), "UP": (17, -1), "DOWN": (17, 1)}

    def __init__(self):
        self.p = subprocess.Popen(["adb", "-s", SERIAL, "shell", "uinput", "-"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        ax = [(c, -32768, 32767) for c in (0, 1, 3, 4)] + [(2, 0, 255), (5, 0, 255), (16, -1, 1), (17, -1, 1)]
        self.send({"command": "register", "name": "Test Pad", "vid": 0x045E, "pid": 0x028E, "bus": "usb",
                   "configuration": [{"type": 100, "data": [1, 3]}, {"type": 101, "data": sorted(self.KEY.values()) + [316]}, {"type": 103, "data": [a[0] for a in ax]}],
                   "abs_info": [{"code": c, "info": {"value": 0, "minimum": lo, "maximum": hi, "fuzz": 0, "flat": 0, "resolution": 0}} for c, lo, hi in ax]})
        time.sleep(2.5)

    def send(self, d):
        self.p.stdin.write(json.dumps({"id": 1, **d}) + "\n")
        self.p.stdin.flush()

    def ev(self, t, c, v):
        self.send({"command": "inject", "events": [t, c, v, 0, 0, 0]})

    def set(self, b, on):
        if b in self.KEY:
            self.ev(1, self.KEY[b], int(on))
        elif b in self.HAT:
            self.ev(3, self.HAT[b][0], self.HAT[b][1] if on else 0)
        else:
            self.ev(3, 2 if b == "L2" else 5, 255 if on else 0)

    def tap(self, *bs, hold=0.08, gap=0.15):
        for b in bs:
            self.set(b, 1)
            time.sleep(hold)
            self.set(b, 0)
            time.sleep(gap)

    def close(self):
        self.p.stdin.close()
        self.p.wait(10)


subprocess.run(["adb", "-s", SERIAL, "logcat", "-c"])
sh(f"am force-stop {PK}; pm clear {PK}; am force-stop {TS}")
cmd("clear")
start(4)
check("it starts", pid(), crashes())
w, h = map(int, re.findall(r"(\d+)x(\d+)", sh("wm size"))[-1])
w, h = max(w, h), min(w, h)

# ---- touch
cmd("clear")
sh(f"input swipe {w * 3 // 10} {h * 58 // 100} {w * 3 // 10} {h * 58 // 100} 300")
time.sleep(0.4)
l = log()
n = notes(l)
check("a finger on the first pad plays A4 for as long as it is there", [m[2] for m in n] == [69] and not hanging(l) and 0.2 < [m for m in l if m[2] == 69 and m not in n][0][0] - n[0][0] < 0.6, l)
cmd("clear")
sh(f"input tap {int(w * 0.836)} {int(h * 0.034)}")
time.sleep(10)
sh(f"input tap {int(w * 0.836)} {int(h * 0.034)}")
time.sleep(1)
l = log()
t = [m[0] * 1000 for m in l if m[1] == 0xF8]
g = sorted(b - a for a, b in zip(t[2:], t[3:]))
off = sum(x < 17 or x > 24 for x in g)
print(f"  clock: {len(g)} gaps, {g[0]:.1f}..{g[-1]:.1f} ms (ideal 20.2), outside 17..24: {off}, notes {len(notes(l))}" if g else "  no clock", flush=True)
t = [m[0] * 1000 for m in log(sent=False) if m[1] == 0xF8]
g2 = sorted(b - a for a, b in zip(t[2:], t[3:]))
print(f"  the same ticks as they reach the other app: {g2[0]:.1f}..{g2[-1]:.1f} ms, outside: {sum(x < 17 or x > 24 for x in g2)}" if g2 else "", flush=True)
check("a tap on the square plays, another stops", len(g) > 300 and [m[1] for m in l if m[1] in (0xFA, 0xFC)] == [0xFA, 0xFC], [m for m in l if m[1] > 0xF8])
check("the clock keeps time", g and abs(sum(g) / len(g) - 20.16) < 0.15 and off <= len(g) // 20, (sum(g) / max(1, len(g)), off))
check("it plays notes, and closes them", len(notes(l)) > 30 and not hanging(l), hanging(l))

# ---- a MIDI keyboard
cmd("clear")
cmd("keys", "90 24 40")
time.sleep(0.3)
cmd("keys", "80 24 00")
time.sleep(0.3)
l = log()
check("a key of the MIDI keyboard plays a pad", len(notes(l)) == 1 and notes(l)[0][3] == 64 and not hanging(l), l)

# ---- the gamepad
pad = Pad()
cmd("clear")
pad.tap("A", hold=0.3)
l = log()
check("the right-hand button is A: the first pad", [m[2] for m in notes(l)] == [69] and not hanging(l), l)
cmd("clear")
pad.tap("L2", "R2")
pad.set("L2", 1)
time.sleep(0.2)
pad.tap("B", hold=0.3)
pad.set("L2", 0)
time.sleep(0.3)
l = log()
check("L2 is a trigger: with it a pad plays a chord", len(notes(l)) >= 3 and not hanging(l), l)
pad.tap("R1", "R1")
home()
check("R1 R1: on STEPS, and saved when the app is left", conf().get("tab") == "2", conf().get("tab"))
start(1.5)
shot("2-steps")
pad.set("SELECT", 1)
time.sleep(0.5)
shot("3-hold-select")
pad.tap("A")
pad.set("SELECT", 0)
time.sleep(0.2)
home()
check("SELECT + A switches the tab off", conf().get("tab_on.2") == "0", conf())
start(1.5)
pad.set("SELECT", 1); time.sleep(0.1); pad.tap("A"); pad.set("SELECT", 0); time.sleep(0.2)
pad.set("START", 1); time.sleep(0.2); pad.tap("X"); pad.set("START", 0); time.sleep(0.4)
shot("4-settings")
sh("input keyevent BACK")
time.sleep(0.5)
check("Back does not close the app", pid() and "Seq4all" in sh("dumpsys activity activities | grep -m1 topResumedActivity"))
home()
check("START + X opens SETTINGS, and Back leaves it", conf().get("tab") == "2" and conf().get("tab_on.2") == "1", conf().get("tab"))

# ---- away in the middle of a song
start(1.5)
cmd("clear")
pad.tap("START")
time.sleep(4)
home()
time.sleep(4)
l = log()
end = l[-1][0]
check("leaving the app stops the song and closes every note", len(notes(l)) > 10 and not hanging(l) and 0xFC in [m[1] for m in l], hanging(l))
first = l[0][0]
check("and nothing comes after that", end - first < 6.5, end - first)
start(1.5)
cmd("clear")
time.sleep(1.5)
check("coming back it is quiet", not notes(log()), notes(log()))
pad.tap("START")
time.sleep(3)
pad.tap("START")
time.sleep(0.5)
l = log()
t = [m[0] * 1000 for m in l if m[1] == 0xF8]
check("and START plays again, in time", len(notes(l)) > 5 and not hanging(l) and len(t) > 100 and abs((t[-1] - t[0]) / (len(t) - 1) - 20.16) < 0.3, (len(notes(l)), len(t)))

# ---- quit, and a second start
p0 = pid()
pad.set("SELECT", 1); pad.set("START", 1); time.sleep(1.4); pad.set("START", 0); pad.set("SELECT", 0)
time.sleep(2.5)
check("SELECT + START for a second quits, and the process is gone", not pid(), pid())
start(3)
check("it starts again as a new process", pid() and pid() != p0)
cmd("clear")
pad.tap("START")
time.sleep(3)
pad.tap("START")
time.sleep(0.4)
l = log()
check("and plays", len(notes(l)) > 5 and not hanging(l), len(l))
home()
check("on the tab where it was", conf().get("tab") == "2", conf().get("tab"))

# ---- devices that come and go
start(1.5)
subprocess.run(["adb", "-s", SERIAL, "uninstall", TS], capture_output=True)
time.sleep(2.5)
shot("5-synth-gone")
check("a synth that goes away does no harm", pid() and not crashes(), crashes())
subprocess.run(["adb", "-s", SERIAL, "install", "-r", str(HERE / "build/testsynth.apk")], capture_output=True)
time.sleep(1)
cmd("clear")                                            # an app that was just installed sleeps until something calls it
time.sleep(3)
cmd("clear")
pad.tap("START")
time.sleep(2)
pad.tap("START")
time.sleep(0.5)
l = log()
check("back again, it is found and played", len(notes(l)) > 3 and not hanging(l), len(l))

# ---- seq4all as a port for other apps
home()
sh(f"am force-stop {PK}")
c = conf()
sh(f"grep -v '^midi_out_sel' {DATA}/port.conf > {DATA}/x; echo midi_out_sel=1 >> {DATA}/x; cat {DATA}/x > {DATA}/port.conf; rm {DATA}/x")
start(3)
shot("6-other-apps")
r = cmd("listen")
time.sleep(1.5)
cmd("clear")
pad.tap("START")
time.sleep(3)
pad.tap("START")
time.sleep(0.5)
l, s = log("listener"), log("synth")
check("OTHER APPS: an app that opens seq4all hears it", len(notes(l)) > 5 and not hanging(l) and not notes(s), (len(l), len(s), r))
home()
sh(f"sed -i '/^midi_out_sel/d' {DATA}/port.conf")
sh(f"am force-stop {PK}")

# ---- Android makes the window anew
start(2)
p0 = pid()
pad.tap("START")
time.sleep(1.5)
cmd("clear")
sh("cmd overlay enable com.android.internal.display.cutout.emulation.double")       # no app can say it handles this one
time.sleep(4)
check("a new window in the same process: it goes on", pid() == p0 and "Seq4all" in sh("dumpsys activity activities | grep -m1 topResumedActivity"), (p0, pid()))
check("and what played was closed", not hanging(log()), hanging(log()))
cmd("clear")
pad.tap("START")
time.sleep(3)
pad.tap("START")
time.sleep(0.5)
l = log()
t = [m[0] * 1000 for m in l if m[1] == 0xF8]
check("START plays once, not twice as fast", len(notes(l)) > 5 and not hanging(l) and len(t) > 60 and abs((t[-1] - t[0]) / (len(t) - 1) - 20.16) < 0.3, (len(notes(l)), len(t)))
home()
check("the tab is still the same", conf().get("tab") == "2", conf().get("tab"))
sh("cmd overlay disable com.android.internal.display.cutout.emulation.double; settings put system font_scale 1.3")
start(2.5)
check("a larger system font does no harm", pid() == p0 and not crashes(), (p0, pid()))
sh("settings delete system font_scale")
home()

# ---- screens
for name, size, dens, cut in (("phone", "2400x1080", 420, True), ("small", "960x640", 160, False), ("square", "1080x1080", 320, False), ("4-3", "1600x1200", 280, False)):
    sh(f"wm size {size}; wm density {dens}")
    if cut:
        sh("cmd overlay enable com.android.internal.display.cutout.emulation.tall")
    time.sleep(1.5)
    start(3)
    pad.tap("START")
    time.sleep(3)
    a = sh(f"cat /proc/{pid()}/stat").rsplit(")", 1)[1].split()
    time.sleep(4)
    b = sh(f"cat /proc/{pid()}/stat").rsplit(")", 1)[1].split()
    shot(f"7-{name}")
    print(f"  {name} {size}: {(int(b[11]) + int(b[12]) - int(a[11]) - int(a[12])) / 4:.0f}% of one core while playing", flush=True)
    check(f"{name}: it runs", pid() and not crashes(), crashes())
    pad.tap("START")
    home()
    if cut:
        sh("cmd overlay disable com.android.internal.display.cutout.emulation.tall")
sh("wm size reset; wm density reset")
time.sleep(1.5)

# ---- a child with a gamepad
start(2.5)
random.seed(7)
cmd("clear")
names = list(Pad.KEY) + list(Pad.HAT) + ["L2", "R2"]
held = set()
quits = 0
for i in range(900):
    b = random.choice(names)
    if b in held:
        pad.set(b, 0)
        held.discard(b)
    elif len(held) < 4 and not (b in ("START", "SELECT") and held & {"START", "SELECT"}):
        pad.set(b, 1)
        held.add(b)
    time.sleep(random.choice((0.01, 0.03, 0.06, 0.15)))
    if i % 150 == 149 and not pid():
        quits += 1
        start(2)
for b in held:
    pad.set(b, 0)
time.sleep(0.5)
shot("8-after-random")
home()
time.sleep(1)
l = log()
check(f"900 random presses ({len(notes(l))} notes, quit {quits} times): no crash, no note left on", not crashes() and not hanging(l) and len(notes(l)) > 20, (crashes(), hanging(l)))
pad.close()
time.sleep(1)
check("a gamepad that is unplugged does no harm", not crashes(), crashes())
sh(f"am force-stop {PK}; rm {DATA}/port.conf")
start(2)
shot("9-no-gamepad")
one, two = Pad(), Pad()
cmd("clear")
one.tap("A", hold=0.3)
two.tap("A", hold=0.3)
two.close()
time.sleep(1.5)
one.tap("A", hold=0.3)
l = log()
check("two gamepads both play, and the first goes on when the second is unplugged", len(notes(l)) == 3 and len({m[2] for m in notes(l)}) == 1 and not hanging(l), l)
one.close()
home()
sh(f"am force-stop {PK}")
print(f"seq4all on Android {sh('getprop ro.build.version.release')}: {checks} checks, {bad} failed")
sys.exit(bad != 0)
