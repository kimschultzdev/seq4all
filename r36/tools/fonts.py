#!/usr/bin/env python3
"""assets/fonts/*.ttf -> a C header, so the program carries its own type. usage: fonts.py <out.h>"""
import sys
from pathlib import Path

FONTS = {"font_semi": "BarlowSemiCondensed-SemiBold.ttf", "font_bold": "BarlowSemiCondensed-Bold.ttf"}
here = Path(__file__).resolve().parent.parent / "assets" / "fonts"
out = ["/* made by tools/fonts.py from assets/fonts (Barlow, SIL Open Font License) */"]
for name, file in FONTS.items():
    data = (here / file).read_bytes()
    out.append(f"static const unsigned char {name}[{len(data)}] = {{")
    out += [",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32)]
    out.append("};")
Path(sys.argv[1]).write_text("\n".join(out) + "\n")
