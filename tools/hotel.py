#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Make src/hotel.h, the hotel as grains, from Hacker Hotel's own picture.

The picture is theirs, and not in this repository: put it in ref/ first, from
https://hackerhotel.nl/ep/2026/11/merchandise-newsletter-and-more/images/header.png

    tools/hotel.py ref/hackerhotel2027-header.png [preview.png]
"""
import sys
from pathlib import Path

from PIL import Image

BOX = (530, 116, 1132, 484)  # the building with its name and stars
W, LEVEL = 384, 60

im = Image.new("RGB", Image.open(sys.argv[1]).size)
src = Image.open(sys.argv[1]).convert("RGBA")
im.paste(src, mask=src.split()[3])
im = im.crop(BOX).convert("L")
H = round(W * im.height / im.width)
im = im.resize((W, H), Image.LANCZOS)
p = im.load()


def on(x, y):
    """A line's brightest pixel across it, so that lines stay one grain thin."""
    v = p[x, y]
    if v < LEVEL:
        return False
    at = lambda i, j: p[i, j] if 0 <= i < W and 0 <= j < H else 0
    return any(v >= at(x - i, y - j) and v >= at(x + i, y + j) for i, j in ((1, 0), (0, 1)))


bits = [[on(x, y) for x in range(W)] for y in range(H)]
rows = []
for r in bits:
    rows.append(", ".join(f"0x{sum(r[x + i] << i for i in range(8)):02x}" for x in range(0, W, 8)))
out = Path(__file__).resolve().parent.parent / "src/hotel.h"
out.write_text(
    "// Made by tools/hotel.py from the header picture of hackerhotel.nl, which is\n"
    "// Hacker Hotel's: CC BY-SA 4.0, as all of hackerhotel.nl (REUSE.toml).\n#pragma once\n\n#include <stdint.h>\n\n"
    f"#define HOTEL_W {W}\n#define HOTEL_H {H}\n\n// one bit a grain, the lowest bit left\n"
    "static const uint8_t hotel[HOTEL_H][HOTEL_W / 8] = {\n" + "".join(f"    {{{r}}},\n" for r in rows) + "};\n")
print(W, H, sum(map(sum, bits)), "grains")
if len(sys.argv) > 2:
    v = Image.new("RGB", (400, 240), (8, 8, 8))
    for y in range(H):
        for x in range(W):
            if bits[y][x]:
                v.putpixel((x + (400 - W) // 2, y + 240 - H), (236, 236, 40))
    v.resize((1200, 720), Image.NEAREST).save(sys.argv[2])
