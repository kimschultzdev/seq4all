#!/usr/bin/env python3
"""Draw the app icon at every size (macOS, needs Pillow): daw4all's layout with eight steps in the tab colours."""
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).parent
FONT = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
BG, OFF, WHITE, ORANGE = (11, 13, 22), (36, 42, 48), (245, 245, 245), (255, 140, 32)
GREEN, BLUE, TEAL, PURPLE, PINK, YELLOW, RED = (87, 214, 109), (77, 163, 255), (41, 196, 181), (160, 120, 255), (255, 92, 168), (255, 200, 60), (255, 84, 74)
STEPS = [GREEN, OFF, BLUE, TEAL, OFF, PINK, YELLOW, RED]


def art(size, scale=1.0, background=True):
    n = 2048
    k = n / 256 * scale
    off = (n - 256 * k) / 2
    im = Image.new("RGBA", (n, n), BG + (255,) if background else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    p = lambda x, y: (off + x * k, off + y * k)
    for i, c in enumerate(STEPS):
        x, y = 18 + i % 4 * 56.7, 28 + i // 4 * 62
        d.rounded_rectangle([*p(x, y), *p(x + 50, y + 55)], round(9 * k), fill=c + (255,))
    f = ImageFont.truetype(FONT, round(60 * k))
    left, _, right, _ = d.textbbox((0, 0), "seq4all", font=f, anchor="ls")
    f = ImageFont.truetype(FONT, round(60 * k * 218 * k / (right - left)))
    d.text(p(17, 216), "seq4all", font=f, fill=WHITE + (255,), anchor="ls")
    d.rectangle([*p(18, 236), *p(165, 241)], fill=ORANGE + (255,))
    return im.resize((size, size), Image.LANCZOS)


big = art(1024)
big.resize((512, 512), Image.LANCZOS).convert("RGB").save(HERE / "seq4all.png", optimize=True)
big.resize((256, 256), Image.LANCZOS).convert("RGB").save(HERE / "switch.jpg", quality=92)
art(432, 0.56, False).save(HERE / "android-foreground.png", optimize=True)       # Android cuts its own shape out of the middle
big.save(HERE / "seq4all.ico", sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
with tempfile.TemporaryDirectory() as t:
    t = Path(t) / "seq4all.iconset"
    t.mkdir()
    tile = art(824)                             # macOS icons are a rounded tile with a margin around it
    mask = Image.new("L", (3296, 3296), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, 3295, 3295], 740, fill=255)
    mac = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
    mac.paste(tile, (100, 100), mask.resize((824, 824), Image.LANCZOS))
    for s in (16, 32, 128, 256, 512):
        mac.resize((s, s), Image.LANCZOS).save(t / f"icon_{s}x{s}.png")
        mac.resize((s * 2, s * 2), Image.LANCZOS).save(t / f"icon_{s}x{s}@2x.png")
    subprocess.run(["iconutil", "-c", "icns", t, "-o", HERE / "seq4all.icns"], check=True)
