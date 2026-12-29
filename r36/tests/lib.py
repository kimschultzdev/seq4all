"""Drives the test build (make build/seq4all.test) with real button presses and reads back its state and its MIDI."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

BIN = Path(sys.argv[1] if len(sys.argv) > 1 else "build/seq4all.test").resolve()
OUT = Path("build/testdata-ui").resolve()
PERFORM, SONG, STEPS, PARTICLES, HARMONY, MELODY, ALEATORIC, BREAKBEAT, SETTINGS = range(9)
NAMES = ["PERFORM", "SONG", "STEPS", "PARTICLES", "HARMONY", "MELODY", "ALEATORIC", "BREAKBEAT", "SETTINGS"]
ENGINES = range(STEPS, SETTINGS)
BUTTONS = "A B X Y UP DOWN LEFT RIGHT L1 R1 L2 R2 L3 R3".split()
failed, count = [], 0


def conf(on=range(9), song=None, loop=1, **kv):
    d = dict(version=3, tab=0, key=9, scale=9, octave=4, colour=1, velocity=100, latch=0, theme=0)
    d.update(kv)
    t = "".join(f"{k}={v}\n" for k, v in d.items()) + "".join(f"tab_on.{i}={int(i in on)}\n" for i in range(9))
    if song:
        t += f"nsong={len(song)}\nsong_loop={loop}\n" + "".join(f"song.{i}={','.join(map(str, b))}\n" for i, b in enumerate(song))
    return t


class Run:
    def __init__(self, script, conf_=None, secs=0, keep=False, name="run", tap=0, code=0, **env):
        """script: a list of "ms:cmd=arg" or plain "cmd=arg" (then the time of the step before)"""
        data = OUT / name
        if not keep:
            shutil.rmtree(data, ignore_errors=True)
            data.mkdir(parents=True)
            (data / "port.conf").write_text(conf_ if conf_ is not None else conf())
        t, steps = 0, []
        for s in script:
            head, _, rest = s.partition(":")
            if head.isdigit():
                t = int(head)
            else:
                rest = s
            steps.append(f"{t}:{rest}")
        steps.append(f"{max(t + 30, secs * 1000)}:quit")
        log = data / "midi.log"
        e = dict(os.environ, SDL_VIDEODRIVER="dummy", S4A_RES="720x720", S4A_DATA=str(data), S4A_MIDI_LOG=str(log), S4A_TAP=str(tap),
                 S4A_SECONDS=str(max(secs, t // 1000) + 5), S4A_SCRIPT=",".join(steps))
        if BIN.suffix in (".asan", ".tsan"):    # Homebrew's SDL2 loads SDL3 by a path these two break
            e.update(DYLD_FALLBACK_LIBRARY_PATH="/opt/homebrew/opt/sdl3/lib:/usr/lib", TSAN_OPTIONS="exitcode=66", UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
        e.update(env)
        r = subprocess.run([BIN], env=e, capture_output=True, text=True, errors="replace", timeout=secs + 60)
        self.data, self.err, self.code = data, r.stderr, r.returncode
        if r.returncode != code or "cannot do" in r.stderr or "too long" in r.stderr:
            check(f"{name}: runs", False, (r.returncode, r.stderr[-700:]))
        self.out = r.stdout
        self.states = []
        for line in r.stdout.splitlines():
            if line.startswith("state "):
                self.states.append(dict(p.partition("=")[::2] for p in line[6:].split("|")))
        self.midi = [(int(a), int(b), int(c, 16), int(x), int(y)) for a, b, c, x, y in (l.split() for l in log.read_text().splitlines())]

    def notes(self, ch=None):
        return [m for m in self.midi if m[2] & 0xF0 == 0x90 and m[4] and (ch is None or m[2] & 15 == ch - 1)]

    def hanging(self):
        on = {}
        for _, _, st, a, b in self.midi:
            k = (st & 15, a)
            if st & 0xF0 == 0x90 and b:
                on[k] = on.get(k, 0) + 1
            elif st & 0xF0 in (0x80, 0x90):
                on.pop(k, None)
            elif st & 0xF0 == 0xB0 and a == 123:
                on = {x: v for x, v in on.items() if x[0] != st & 15}
        return on


def check(name, ok, detail=""):
    global count
    count += 1
    if not ok:
        failed.append(name)
        print("FAILED ", name, "  ", str(detail)[:600])
    return ok


def finish(what):
    print(f"{what}: {count} checks, {len(failed)} failed")
    return len(failed)
