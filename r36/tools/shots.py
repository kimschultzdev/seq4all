#!/usr/bin/env python3
"""Every page as a PNG. usage: tools/shots.py <binary> <out dir> [WxH ...]   (make shots)"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

BIN, OUT = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
SIZES = sys.argv[3:] or ["720x720", "640x480"]
TABS = ["perform", "song", "steps", "particles", "harmony", "melody", "aleatoric", "breakbeat", "settings"]
ON = "".join(f"tab_on.{i}=1\n" for i in range(9))
CONF = "version=3\ntab=0\nkey=9\nscale=9\noctave=4\ncolour=1\nvelocity=100\ntheme=0\n" + ON
SONG = "nsong=4\nsong_loop=1\nsong.0=0,4,40,55\nsong.1=1,8,60,85\nsong.2=2,8,244,110\nsong.3=7,4,40,60\n"


def run(name, conf, script, size, secs):
    data = OUT / "data"
    shutil.rmtree(data, ignore_errors=True)
    data.mkdir(parents=True)
    (data / "port.conf").write_text(conf)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", S4A_RES=size, S4A_DATA=str(data), S4A_MIDI_IN="none", S4A_MIDI_OUT="none",
               S4A_SECONDS=str(secs), S4A_SCRIPT=script)
    r = subprocess.run([BIN], env=env, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"{name}: exit {r.returncode}\n{r.stderr[-800:]}")


for size in SIZES:
    p = f"{OUT}/{size}"
    noloop = CONF.replace("tab_on.1=1", "tab_on.1=0")
    s, t = ["100:tap=START"], 5200
    for i, n in enumerate(TABS):
        s += [f"{t}:tab={i}", f"{t + 700}:shot={p}-{i + 1}-{n}.png"]
        t += 800
    run("pages", noloop, ",".join(s), size, t // 1000 + 1)
    run("song", CONF + SONG, f"100:tab=1,200:tap=START,9000:shot={p}-2-song.png", size, 10)
    off = noloop.replace("tab_on.4=1", "tab_on.4=0").replace("tab_on.6=1", "tab_on.6=0")
    run("states", off, f"100:tap=START,300:tab=4,2300:shot={p}-off.png,2400:tab=8,2700:shot={p}-9-settings.png,2800:tab=3,2900:down=SELECT,"
        f"3300:shot={p}-edit.png,3400:up=SELECT,3500:down=START,3900:shot={p}-project.png,4000:down=X,4100:up=X,4200:up=START,"
        + ",".join(f"{4300 + i * 200}:tap=R2,{4420 + i * 200}:shot={p}-set-{i + 2}.png" for i in range(8)), size, 7)
    run("inside", noloop, f"100:tab=2,200:tap=DOWN,400:tap=A,600:tap=DOWN,800:tap=RIGHT,1000:shot={p}-steps-inside.png,1200:tab=4,1400:tap=DOWN,"
        f"1600:tap=A,1800:shot={p}-harmony-inside.png,2000:tab=0,2200:down=L2,2250:down=A,2400:shot={p}-perform-chord.png", size, 4)
shutil.rmtree(OUT / "data", ignore_errors=True)
print(f"{len(list(OUT.glob('*.png')))} pictures in {OUT}")
