#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The sprites as PNGs for who draws, and back into the program.

    tools/art.py export DIR           writes DIR/sheets: PNGs, palettes, sheets.json
    tools/art.py look DIR             writes DIR/look: the same, 6 times, with names (needs PIL)
    tools/art.py import DIR [--to D]  reads DIR/sheets into src/badger_art.h and
                                      src/snake_head.h, and DIR/whole into
                                      src/badger_whole.h; or into copies of them in D

A pixel in a PNG is a letter in the header. Every picture has a cell of 32 x 32, and
the point that the program holds still is on the same pixel of every cell in a row
where that helps. A part of the badger may grow as far as its cell goes; the snek's
have a fixed size. Only the legs of the walk may become more: 12 in place of 6.

DIR/whole has all of him in one picture, 72 x 62. tools/kit.py writes it. Those that
are still as they were sent are left alone: his parts are in the program already.
"""
import argparse
import json
import re
import struct
import sys
import zlib
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    Image = None

ROOT = Path(__file__).resolve().parent.parent
CELL, LEGS = 32, 12
BADGER, SNEK, WHOLE = "badger_art.h", "snake_head.h", "badger_whole.h"
WHOLE_W, WHOLE_H, MID = 72, 62, 34  # SHEET_W, SHEET_H and MID in badger.c
# The movements that the program can show as whole pictures, and how many they are: pose() in badger.c
MOVES = {"dig": 8, "toss": 8, "begin": 12, "stop": 8, "climb": 8, "walk": 6}
MIRRORED = ("dig", "climb")

# letter: (the colour in the PNG, the colour on the badge if that is another one, its name).
# Where two letters look the same on the badge they differ here, or they could not be told apart
BADGER_COLOURS = {
    "f": (0xD6CCC5, None, "fur"),
    "s": (0xBAA998, None, "fur in the shade"),
    "o": (0x682684, None, "line"),
    "l": (0x46125E, 0x682684, "glasses (same purple as the line on the badge)"),
    "1": (0xC4F0FF, 0xF9F6FA, "light on the glasses, at rest"),
    "2": (0x80CCF0, 0x682684, "light on the glasses, moves on (2)"),
    "3": (0x3E9AD2, 0x682684, "light on the glasses, moves on (3)"),
    "w": (0xF9F6FA, None, "claws"),
    "u": (0x34182F, None, "inside of the mouth"),
    "p": (0xE8246E, None, "pink, tongue"),
    "a": (0xA25B93, None, "pads of his paws"),
    "e": (0x8B614A, None, "earth, dark"),
    "E": (0xB4906B, None, "earth, light"),
    "O": (0xE8663C, None, "orange"),
    "Y": (0xFCC549, None, "yellow"),
    "h": (0xE6AA51, None, "hat"),
    "t": (0xBFB38E, None, "plastic"),
    "v": (0x8F835F, None, "plastic in the shade"),
    "0": (0x008C8C, 0x34182F, "television screen: leave it where it is"),
    ",": (0x00E676, None, "NO LINE HERE: the part goes on under another one"),
}
SNEK_COLOURS = {
    "y": (0xFFC64A, None, "skin"),
    "s": (0xE7AA52, None, "skin in the shade"),
    "o": (0x6B2484, None, "line"),
    "g": (0x46125E, 0x6B2484, "glasses (same purple as the line on the badge)"),
    "b": (0xB05AD2, 0x6B2484, "line at the back of her head: skin where the neck comes in"),
    "w": (0xFFF7FF, None, "glint on the glasses, it blinks"),
    "t": (0xC4F0FF, 0xFFF7FF, "bow of the strap"),
    "p": (0xEF246B, None, "pink"),
    "h": (0xFFD0E4, 0xFFF7FF, "shine on the heart"),
    "d": (0x311831, None, "the hole in her coil"),
}

# The sheets. A row: its name, what it is, how the pictures lie above each other, and the pictures.
# "top": their top left corner; "foot": the bottom left one; "seat": where the arm turns
SHEETS = [
    ("badger-dig", BADGER, [
        ("dig-arm", "He digs, seen from behind: one stroke of the right arm. 0-2 down, 3-5 out and up, 6-11 back", "seat", [f"dig{i}" for i in range(12)]),
        ("dig-back", "His back: at rest, stretched, squashed; his right shoulder lies on top", "top", ["back", "back_long", "back_short", "shoulder"]),
        ("dig-head", "His head from above: straight, turned, pushing; and the hat on it", "top", ["crown", "crown_turn", "crown_low", "hat_above"]),
        ("dig-ear", "The right ear: out, behind, flopping", "foot", ["ear_out", "ear_back", "ear_flop"]),
        ("dig-tail", "The tail: up, leaning, whipped over, curled", "foot", ["tail_top", "tail_lean", "tail_whip", "tail_curl"]),
        ("dig-leg", "The right hind leg: against the wall, drawn in, half out, kicking", "foot", ["hind_brace", "hind_tuck", "hind_half", "hind_kick"]),
        ("dig-begin", "Before he digs: up on his hind legs, to us, rubbing his paws", "top", ["stand_belly", "stand_foot", "stand_arm", "rub", "rub_on", "look_down"]),
        ("dig-stop", "He stops and looks round at us; the back of his head when he climbs", "top", ["over_shoulder", "nape"]),
    ]),
    ("badger-side", BADGER, [
        ("walk-leg", "A leg of the walk, six pictures; or draw all twelve cells, in the order of the walk", "top", [f"leg{i}" for i in range(6)]),
        ("body", "Body and tail from the side", "top", ["body", "tail", "tail_up", "tail_low"]),
        ("head", "Heads: looks, speaks, nose up, sniffs, at you, happy at you", "top", ["head", "head_happy", "head_up", "head_sniff", "head_front", "head_front_happy"]),
        ("peer", "He looks at you over his glasses, and blinks", "top", ["head_peer", "head_blink"]),
        ("side-arm", "The arm that digs a tunnel: forward, down, back", "top", ["arm0", "arm1", "arm2"]),
        ("hat", "The hat, for adventures", "top", ["hat"]),
    ]),
    ("badger-sit", BADGER, [
        ("sit", "He sits and leans back, one leg over the other", "top", ["sit_body", "sit_tail", "sit_far", "sit_leg", "sit_hand", "head_rest"]),
        ("sit-tv", "With his television and his home computer", "top", ["tv", "sit_arm", "home", "hold"]),
        ("sit-wipe", "The arm that wipes his brow, or scratches behind his ear", "top", ["wipe"]),
        ("sleep", "Asleep", "top", ["lie_body", "lie_tail", "lie_paw"]),
    ]),
    ("badger-dance", BADGER, [
        ("dance-body", "He dances: his body to us, the hips out, his back, half round", "top", ["dance_body", "dance_hips", "dance_back", "dance_side"]),
        ("dance-limb", "The right leg: stands, kicks. The right arm: up, out, on his hip, at his glasses", "top", ["dance_leg", "dance_kick", "dance_up", "dance_out", "dance_akimbo", "dance_shades"]),
        ("dance-head", "His glasses on his brow, and a wink", "top", ["head_cool"]),
    ]),
    ("snek", SNEK, [
        ("snek-head", "Her head: 0, 22, 45 and 67 degrees up. The program turns and mirrors these", "top", [f"snek_head{i}" for i in range(4)]),
        ("snek-bite", "The same, with her mouth open", "top", [f"snek_bite{i}" for i in range(4)]),
        ("snek-rides", "On his head: coil, tail up, small coil; her small head to the side and to you", "top",
         ["coil", "coil_flick", "coil_small", "small_side", "small_front"]),
        ("heart", "A heart", "top", ["heart"]),
    ]),
]
# In snake_head.h: the array, its width and height, and the pictures in it, in that order
FIXED = {"head_pixels": (21, 21, [f"snek_{m}{i}" for m in ("head", "bite") for i in range(4)]),
         "coil_pixels": (21, 11, ["coil", "coil_flick", "coil_small"]),
         "small_pixels": (17, 14, ["small_side", "small_front"]),
         "heart_pixels": (9, 8, ["heart"])}
# the column of these that the program holds still, at the bottom
ROOT_OF = {"tail_top": 5, "tail_lean": 5, "tail_whip": 6, "tail_curl": 6}


def stop(text):  # nothing is written after this
    sys.exit("art.py: " + text)


def rgb(c):
    return c >> 16, c >> 8 & 255, c & 255


def colours_of(header):
    return BADGER_COLOURS if header == BADGER else SNEK_COLOURS


# ---- PNG: by PIL, or by hand


def write_png(path, w, h, pixels):  # pixels: w * h tuples r, g, b, a
    data = bytes(v for p in pixels for v in p)
    raw = b"".join(b"\0" + data[y * w * 4:(y + 1) * w * 4] for y in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def read_png(path):
    if not path.is_file():
        stop(f"{path} is not there")
    if Image:
        try:
            with Image.open(path) as im:
                im = im.convert("RGBA")
                data = im.tobytes()
                return im.width, im.height, [tuple(data[i:i + 4]) for i in range(0, len(data), 4)]
        except (OSError, ValueError, SyntaxError) as e:
            stop(f"{path.name}: {e}")
    try:
        return unpack_png(path.name, path.read_bytes())
    except (IndexError, NameError, struct.error, zlib.error) as e:
        stop(f"{path.name} is broken: {e}")


def unpack_png(name, d):
    if d[:8] != b"\x89PNG\r\n\x1a\n":
        stop(f"{name} is not a PNG")
    at, body, palette, clear = 8, b"", b"", b""
    while at + 8 <= len(d):
        n, kind = struct.unpack(">I4s", d[at:at + 8])
        part = d[at + 8:at + 8 + n]
        at += 12 + n
        if kind == b"IHDR":
            w, h, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", part)
        elif kind == b"PLTE":
            palette = part
        elif kind == b"tRNS":
            clear = part
        elif kind == b"IDAT":
            body += part
    if interlace or colour not in (2, 3, 6) or (depth != 8 and colour != 3):
        stop(f"{name}: save it as PNG with 8 bits a channel, RGBA, not interlaced (or install PIL)")
    each = {2: 3, 3: 1, 6: 4}[colour]
    line, raw = (w * each * depth + 7) // 8, zlib.decompress(body)
    before, out = bytearray(line), []
    for y in range(h):
        how, now = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
        for i in range(line):
            a = now[i - each] if i >= each else 0
            b, c = before[i], before[i - each] if i >= each else 0
            if how == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                a = a if pa <= pb and pa <= pc else b if pb <= pc else c
            now[i] = now[i] + (0, a, b, (a + b) // 2, a)[how] & 255
        before = now
        if colour == 3:
            for x in range(w):
                bit = x * depth
                k = now[bit // 8] >> (8 - depth - bit % 8) & ((1 << depth) - 1)
                out.append((*(palette[k * 3:k * 3 + 3] or b"\0\0\0"), clear[k] if k < len(clear) else 255))
        else:
            out += [(*now[x * each:x * each + 3], now[x * each + 3] if each == 4 else 255) for x in range(w)]
    return w, h, out


# ---- the headers

STRING = re.compile(r'"([^"]*)"|//[^\n]*')


def strings(text):  # where they are: start, end, the text; not those in comments
    return [(m.start(), m.end(), m.group(1)) for m in STRING.finditer(text) if m.group(1) is not None]


def end_of(text, at, closing):  # after the first one that is not in a string or a comment
    for m in re.compile(r'"[^"]*"|//[^\n]*|' + re.escape(closing)).finditer(text, at):
        if m.group() == closing:
            return m.end()
    stop(f"a block in the header has no end: {text[at:at + 40]!r}")


def read_badger(text):
    """name: its place in the text, rows, grown (left, above, right, below), seat or None."""
    parts = {}
    for m in re.finditer(r"^(PART|HEAD|GROWN)\((\w+),", text, re.M):
        end = end_of(text, m.end(), ");")
        block = text[m.start():end]
        found = strings(block)
        numbers = [int(v) for v in re.findall(r"-?\d+", block[m.end() - m.start():found[0][0]].split("//")[0])]
        rows = [s for _, _, s in found]
        if len({len(r) for r in rows}) != 1:
            stop(f"{BADGER}: the rows of {m.group(2)} are not equally long")
        seat = tuple(numbers[:2]) if len(numbers) >= 2 and (m.group(1) == "HEAD" or tuple(numbers[:2]) != (0, 0)) else None
        parts[m.group(2)] = {"place": (m.start(), end), "rows": rows, "grown": tuple(numbers[2:6]) or (0, 0, 0, 0), "seat": seat}
    return parts


def read_snek(text):
    parts = {}
    for name, (w, h, names) in FIXED.items():
        m = re.search(r"^static const char " + name + r"\b[^=]*= \{", text, re.M)
        if not m:
            stop(f"{SNEK}: no {name}")
        found = [(m.start() + a, m.start() + b, s) for a, b, s in strings(text[m.start():end_of(text, m.end(), "};")])]
        if len(found) != h * len(names) or any(len(r) != w for _, _, r in found):
            stop(f"{SNEK}: {name} is not {len(names)} times {w} x {h}: tell tools/art.py")
        for i, key in enumerate(names):
            mine = found[i * h:(i + 1) * h]
            parts[key] = {"where": mine, "rows": [r for _, _, r in mine], "grown": (0, 0, 0, 0), "seat": None}
    return parts


def walk_order(text):
    m = re.search(r"walk_order\[\] = \{([\d, ]+)\}", text)
    return [int(v) for v in m.group(1).split(",")]


def source():
    texts = {h: (ROOT / "src" / h).read_text() for h in (BADGER, SNEK)}
    parts = {BADGER: read_badger(texts[BADGER]), SNEK: read_snek(texts[SNEK])}
    return texts, parts


def anchor(kind, name, part, size, fixed):
    """The pixel of a part that the program holds still, and where that is in the cell."""
    w, h = size
    if kind == "seat":
        return part["seat"], (12, 12)
    if kind == "foot":
        return (ROOT_OF.get(name, 0), h - 1), (ROOT_OF.get(name, 0) + 5, CELL - 6)
    return (0, 0), ((CELL - w) // 2, (CELL - h) // 2) if fixed else (5, 5)


def logical(part):
    l, a, r, b = part["grown"]
    return len(part["rows"][0]) - l - r, len(part["rows"]) - a - b


def plan(texts, parts):
    """Which picture is in which cell."""
    used, sheets = set(), []
    for name, header, rows in SHEETS:
        out = []
        for j, (row, what, kind, names) in enumerate(rows):
            if row == "walk-leg":
                names = [f"leg{i}" for i in walk_order(texts[header])]
            frames = []
            for i, n in enumerate(names):
                part = parts[header].get(n)
                if part is None:
                    stop(f"{header} has no {n}")
                used.add(n)
                point, spot = anchor(kind, n, part, logical(part), header == SNEK)
                frames.append({"name": n, "cell": [i * CELL, j * CELL, CELL, CELL], "size": list(logical(part)), "anchor": list(point),
                               "at": [spot[0] - point[0], spot[1] - point[1]], **({"seat": list(part["seat"])} if part["seat"] else {})})
            out.append({"name": row, "what": what, "may_grow": header == BADGER, "frames": frames})
        wide = max(LEGS if r["name"] == "walk-leg" else len(r["frames"]) for r in out)
        sheets.append({"png": name + ".png", "header": header, "palette": "badger.gpl" if header == BADGER else "snek.gpl",
                       "width": wide * CELL, "height": len(out) * CELL, "rows": out})
    for header in parts:
        for n in parts[header]:
            if n not in used:
                stop(f"{n} of {header} is on no sheet: add it to SHEETS in tools/art.py")
    return sheets


def letters(sheet, parts):
    """The sheet as letters."""
    px = {}
    for row in sheet["rows"]:
        for f in row["frames"]:
            part = parts[sheet["header"]][f["name"]]
            x0, y0 = f["cell"][0] + f["at"][0] - part["grown"][0], f["cell"][1] + f["at"][1] - part["grown"][1]
            for y, r in enumerate(part["rows"]):
                for x, k in enumerate(r):
                    if k != ".":
                        if not (f["cell"][0] <= x0 + x < f["cell"][0] + CELL and f["cell"][1] <= y0 + y < f["cell"][1] + CELL):
                            stop(f"{f['name']} does not fit in its cell")
                        px[x0 + x, y0 + y] = k
    return px


def export(folder):
    texts, parts = source()
    out = folder / "sheets"
    out.mkdir(parents=True, exist_ok=True)
    sheets = plan(texts, parts)
    for sheet in sheets:
        px, colours = letters(sheet, parts), colours_of(sheet["header"])
        w, h = sheet["width"], sheet["height"]
        write_png(out / sheet["png"], w, h, [(*rgb(colours[px[x, y]][0]), 255) if (x, y) in px else (0, 0, 0, 0) for y in range(h) for x in range(w)])
    for name, header in (("badger", BADGER), ("snek", SNEK)):
        rows = [f"{r:3} {g:3} {b:3}\t{what}" for (r, g, b), what in ((rgb(c), what) for c, _, what in colours_of(header).values())]
        (out / f"{name}.gpl").write_text(f"GIMP Palette\nName: {name}\nColumns: 4\n#\n" + "\n".join(rows) + "\n")
    (out / "sheets.json").write_text(json.dumps({
        "format": 1,
        "help": "cell: x, y, width, height in the PNG. size: of the part as the program knows it; its top left pixel is at 'at' in the cell. "
                "anchor: the pixel of the part that stays in place from picture to picture. seat: the pixel of the part where she sits (or, for the arm, the shoulder).",
        "sheets": sheets}, indent=1) + "\n")
    print(f"{sum(len(r['frames']) for s in sheets for r in s['rows'])} pictures on {len(sheets)} sheets in {out}")


# ---- and back

def read_cell(px, w, cell, header):
    """The letters in a cell, and the pixels that cannot be one: x, y, why."""
    cx, cy, cw, ch = cell
    colours = colours_of(header)
    letter = {rgb(c): k for k, (c, _, _) in colours.items()}
    grid, bad = {}, []
    for y in range(ch):
        for x in range(cw):
            r, g, b, a = px[(cy + y) * w + cx + x]
            if a == 0:
                continue
            if a < 255:
                bad.append((x, y, f"is {100 * a // 255}% there; a pixel is there or not"))
            elif (r, g, b) not in letter:
                near = min(letter, key=lambda c: sum((p - q) ** 2 for p, q in zip(c, (r, g, b))))
                bad.append((x, y, f"#{r:02x}{g:02x}{b:02x} is not in {'badger' if header == BADGER else 'snek'}.gpl; the nearest is "
                                  f"#{near[0]:02x}{near[1]:02x}{near[2]:02x}, {colours[letter[near]][2]}"))
            else:
                grid[x, y] = letter[r, g, b]
    return grid, bad


def tell(wrong, text, cell, bad):  # three of them are enough
    for x, y, why in bad[:3]:
        wrong.append(f"{text}: pixel {x},{y} of the cell ({cell[0] + x},{cell[1] + y} of the sheet) {why}")
    if len(bad) > 3:
        wrong.append(f"{text}: and {len(bad) - 3} more pixels like that")


def give_up(wrong):
    if wrong:
        print("\n".join(wrong[:40]) + (f"\nand {len(wrong) - 40} more" if len(wrong) > 40 else ""), file=sys.stderr)
        stop("nothing was changed")


def mark(px):  # of a sheet, to see later if somebody drew on it
    return zlib.crc32(bytes(v for p in px for v in (p if p[3] else (0, 0, 0, 0))))


def write_whole(folder, moves):
    """For kit.py. moves: name: the pictures, each WHOLE_H rows of letters."""
    out = folder / "whole"
    out.mkdir(parents=True, exist_ok=True)
    book = {}
    for name, pictures in moves.items():
        px = [(0, 0, 0, 0) if r[x] == "." else (*rgb(BADGER_COLOURS[r[x]][0]), 255) for y in range(WHOLE_H) for r in (p[y] for p in pictures) for x in range(WHOLE_W)]
        write_png(out / f"{name}.png", WHOLE_W * len(pictures), WHOLE_H, px)
        book[name] = {"pictures": len(pictures), "shown": name in MOVES, "as_sent": mark(px)}
    (out / "whole.json").write_text(json.dumps({
        "format": 1, "cell": [WHOLE_W, WHOLE_H],
        "help": "as_sent: the sum of the pixels as we sent them; the script only takes what has changed. shown: the program can show new ones.",
        "moves": book}, indent=1) + "\n")


def read_whole(folder, everything, wrong):
    """name: the pictures that were drawn anew."""
    path = folder / "whole" / "whole.json"
    if not path.is_file():
        stop(f"{path} is not there")
    try:
        book = json.loads(path.read_text())["moves"]
    except (ValueError, KeyError, TypeError) as e:
        stop(f"{path} is broken: {e}")
    new = {}
    for f in sorted(path.parent.glob("*.png")):
        if f.stem not in book:
            wrong.append(f"whole/{f.name}: not a name we know. To be shown, it must be one of: {', '.join(n + '.png' for n in MOVES)}")
    for name, was in book.items():
        file = path.parent / f"{name}.png"
        if not file.is_file():  # sent back only what is new: fine
            continue
        w, h, px = read_png(file)
        if mark(px) == was["as_sent"] and not (everything and name in MOVES):
            continue
        if name not in MOVES:
            print(f"whole/{name}.png: is new, but the program cannot show it yet (only {', '.join(MOVES)}): left out")
            continue
        n = MOVES[name]
        if (w, h) != (n * WHOLE_W, WHOLE_H):
            wrong.append(f"whole/{name}.png: is {w} x {h}, must be {n * WHOLE_W} x {WHOLE_H}: {n} pictures of {WHOLE_W} x {WHOLE_H} next to each other, at 1x")
            continue
        if all(p[3] for p in px):
            wrong.append(f"whole/{name}.png: no pixel is transparent: hide the background before you save it")
            continue
        new[name] = []
        for i in range(n):
            cell, text = (i * WHOLE_W, 0, WHOLE_W, WHOLE_H), f"whole/{name}.png, picture {i + 1}"
            grid, bad = read_cell(px, w, cell, BADGER)
            for (x, y), k in grid.items():
                if k in ",0":
                    bad.append((x, y, f"has the colour \"{BADGER_COLOURS[k][2].split(':')[0]}\": that is only for the parts in sheets/"))
                elif name in MIRRORED and x > 2 * MID:
                    bad.append((x, y, f"is too far to the right: the program mirrors this one, so columns {2 * MID + 1} to {WHOLE_W - 1} must stay empty"))
            tell(wrong, text, cell, sorted(bad, key=lambda b: (b[1], b[0])))
            if not grid and not bad:
                wrong.append(f"{text}: there is nothing in it")
            new[name].append(["".join(grid.get((x, y), ".") for x in range(WHOLE_W)) for y in range(WHOLE_H)])
    return new


def whole_header(old, new):
    """badger_whole.h with the new movements in it; the others stay as they are."""
    blocks = {m.group(1): m.group(0) for m in re.finditer(r"^static const char whole_(\w+)\[.*?^\};\n", old, re.M | re.S)}
    for name, pictures in new.items():
        blocks[name] = (f"static const char whole_{name}[{len(pictures)}][{WHOLE_H}][{WHOLE_W + 1}] = {{\n"
                        + "".join("    {\n" + "".join(f'        "{r}",\n' for r in p) + "    },\n" for p in pictures) + "};\n")
    return ("""// SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), and who drew these
// SPDX-License-Identifier: CC-BY-4.0
//
// All of him in one picture, a movement at a time, for when somebody draws him so.
// Written by tools/art.py import from the folder "whole" of the artist's package.
// What is NULL here is put together from the parts in badger_art.h. The letters
// are the same as there. Only badger.c includes this

#pragma once

#include <stddef.h>

enum { """ + ", ".join(f"WHOLE_{n.upper()}" for n in MOVES) + ", WHOLES };\n"
            + "".join("\n" + blocks[n] for n in MOVES if n in blocks)
            + f"\nstatic const char (*const whole[WHOLES])[{WHOLE_H}][{WHOLE_W + 1}] = {{" + ", ".join(f"whole_{n}" if n in blocks else "NULL" for n in MOVES) + "};\n")


def read_folder(folder, texts, parts, wrong):
    """name: the new rows and how far it has grown. Everything that is wrong is told at once."""
    path = folder / "sheets" / "sheets.json"
    if not path.is_file():
        stop(f"{path} is not there")
    try:
        book = json.loads(path.read_text())
    except ValueError as e:
        stop(f"{path}: {e}")
    if book.get("format") != 1:
        stop(f"{path.name}: format {book.get('format')!r}; this art.py reads 1")
    new, walk = {BADGER: {}, SNEK: {}}, None
    for sheet in book["sheets"]:
        header, name = sheet["header"], sheet["png"]
        w, h, px = read_png(folder / "sheets" / name)
        if (w, h) != (sheet["width"], sheet["height"]):
            wrong.append(f"{name}: is {w} x {h}, must be {sheet['width']} x {sheet['height']}, at 1x")
            continue
        if all(p[3] for p in px):
            wrong.append(f"{name}: no pixel is transparent: hide the background before you save it")
            continue
        cells = []
        for row in sheet["rows"]:
            frames = list(row["frames"])
            if row["name"] == "walk-leg" and len(frames) == 6:  # the cells for six more
                y = frames[0]["cell"][1]
                spare = [{**frames[0], "name": None, "cell": [i * CELL, y, CELL, CELL]} for i in range(6, LEGS)]
                full = [any(px[(y + j) * w + c["cell"][0] + i][3] for j in range(CELL) for i in range(CELL)) for c in spare]
                if all(full):
                    for i in range(LEGS):  # the even ones keep their names: he also stands and swims on them
                        cells.append({**frames[0 if i & 1 else i // 2], "name": f"leg{i // 2 + (i & 1) * 6}", "cell": [i * CELL, y, CELL, CELL], "text": f"walk-leg {i + 1}"})
                    walk = [i // 2 + (i & 1) * 6 for i in range(LEGS)]
                    continue
                if any(full):
                    wrong.append(f"{name}, row walk-leg: {6 + sum(full)} pictures; the walk has 6 or 12")
                    for c, is_full in zip(spare, full):
                        if is_full:
                            cells.append({**c, "text": "walk-leg"})
            elif row["name"] == "walk-leg":
                walk = [int(f["name"][3:]) for f in frames]
            cells += frames
        inside = set()
        for f in cells:
            cx, cy, cw, ch = f["cell"]
            text = f"{name}, {f.get('text', f['name'])}"
            at = f["at"]
            inside |= {(cx + x, cy + y) for y in range(ch) for x in range(cw)}
            found, bad = read_cell(px, w, f["cell"], header)
            grid = {(x - at[0], y - at[1]): k for (x, y), k in found.items()}
            tell(wrong, text, f["cell"], bad)
            n = f["name"]
            if n is None or bad:
                continue
            old = parts[header].get(n)
            if old is None and not (walk and n in [f"leg{i}" for i in range(6, LEGS)]):
                wrong.append(f"{text}: the program has no place for this picture; only the walk may have more")
                continue
            lw, lh = f["size"]
            if old and [lw, lh] != list(logical(old)):
                wrong.append(f"{text}: size in sheets.json is {lw} x {lh}, the program knows {logical(old)[0]} x {logical(old)[1]}: export again")
                continue
            if not any(k != "," for k in grid.values()):
                wrong.append(f"{text}: there is nothing in it")
                continue
            xs, ys = [x for x, _ in grid], [y for _, y in grid]
            l, a = max(0, -min(xs)), max(0, -min(ys))
            r, b = max(0, max(xs) - lw + 1), max(0, max(ys) - lh + 1)
            if header == SNEK and (l or a or r or b):
                wrong.append(f"{text}: must stay within {lw} x {lh}: from {at[0]},{at[1]} to {at[0] + lw - 1},{at[1] + lh - 1} of the cell")
                continue
            screen = {p for p, k in grid.items() if k == "0"}
            if screen != ({(x, y) for x in range(2, 12) for y in range(2, 9)} if n == "tv" else set()):
                wrong.append(f"{text}: the television's screen must stay 10 x 7, at 2,2 of the television, and nowhere else")
            seat = f.get("seat")
            if seat and not (0 <= seat[0] < lw and 0 <= seat[1] < lh):
                wrong.append(f"{text}: the seat {seat[0]},{seat[1]} is outside the picture")
            rows = ["".join(grid.get((x, y), ".") for x in range(-l, lw + r)) for y in range(-a, lh + b)]
            new[header][n] = {"rows": rows, "grown": (l, a, r, b), "seat": tuple(seat) if seat else None}
        lost = [(i % w, i // w) for i, p in enumerate(px) if p[3] and (i % w, i // w) not in inside]
        if lost and not any(s.startswith(name + ", row walk-leg") for s in wrong):
            wrong.append(f"{name}: something is drawn where there is no picture, at {lost[0][0]},{lost[0][1]} of the sheet ({len(lost)} in all)")
    for header in parts:
        for n in parts[header]:
            if n not in new[header] and not wrong and not (n.startswith("leg") and int(n[3:]) >= len(walk or range(6))):
                wrong.append(f"{n} of {header} is in no sheet")
    return new, walk or list(range(6))


def block(name, part, was=None):
    """The text of a part; as it was, when only its letters are new."""
    grown, seat, rows = part["grown"], part["seat"], part["rows"]
    note = ""
    if was:
        found = strings(was[0])
        if len(found) == len(rows) and was[1]["grown"] == grown and was[1]["seat"] == seat:
            out, at = "", 0
            for (a, b, _), r in zip(found, rows):
                out += was[0][at:a] + f'"{r}"'
                at = b
            return out + was[0][at:]
        m = re.match(r"[^\n\"]*?(  //[^\n]*)\n", was[0])
        note = m.group(1) if m else ""
    x, y = seat or (0, 0)
    first = f"GROWN({name}, {x}, {y}, {', '.join(map(str, grown))}," if any(grown) else f"HEAD({name}, {x}, {y}," if seat else f"PART({name},"
    return first + note + "\n" + ",\n".join(f'     "{r}"' for r in rows) + ");"


def bring(folder, to, everything):
    wrong, has = [], [n for n in ("sheets", "whole") if (folder / n).is_dir()]
    if not has:
        stop(f"{folder} has no folder sheets and no folder whole")
    texts, parts = source()
    new, walk = read_folder(folder, texts, parts, wrong) if "sheets" in has else (None, None)
    drawn = read_whole(folder, everything, wrong) if "whole" in has else {}
    give_up(wrong)
    to.mkdir(parents=True, exist_ok=True)
    if new:
        bring_parts(texts, parts, new, walk, to)
    if "whole" in has:
        (to / WHOLE).write_text(whole_header((ROOT / "src" / WHOLE).read_text(), drawn))
        print(f"{to / WHOLE}: {', '.join(drawn) if drawn else 'nothing new'}")


def bring_parts(texts, parts, new, walk, to):
    text, jobs = texts[BADGER], []
    for n, part in new[BADGER].items():
        if n in parts[BADGER]:
            a, b = parts[BADGER][n]["place"]
            jobs.append((a, b, block(n, part, (text[a:b], parts[BADGER][n]))))
    last = parts[BADGER]["leg5"]["place"][1]
    more = [n for n in new[BADGER] if n not in parts[BADGER]]
    for i, n in enumerate(sorted(more, key=lambda n: int(n[3:]))):
        jobs.append((last, last + i / 100, "\n" + block(n, new[BADGER][n])))  # in this order, after leg5
    for n, part in parts[BADGER].items():
        if n not in new[BADGER]:
            jobs.append((part["place"][0], part["place"][1] + 1, ""))
    for a, b, s in sorted(jobs, reverse=True):
        text = text[:a] + s + text[max(a, int(b)):]
    legs = len(walk)
    text = re.sub(r"(Part\* const leg\[\] = \{)[^}]*\}", lambda m: m.group(1) + ", ".join(f"&leg{i}" for i in range(legs)) + "}", text)
    text = re.sub(r"(walk_order\[\] = \{)[^}]*\}", lambda m: m.group(1) + ", ".join(map(str, walk)) + "}", text)
    snek, jobs = texts[SNEK], []
    for n, part in new[SNEK].items():
        jobs += [(a, b, f'"{r}"') for (a, b, _), r in zip(parts[SNEK][n]["where"], part["rows"])]
    for a, b, s in sorted(jobs, reverse=True):
        snek = snek[:a] + s + snek[b:]
    for name, out, old in ((BADGER, text, parts[BADGER]), (SNEK, snek, parts[SNEK])):
        changed = [n for n, p in new[name].items() if n not in old or any(p[k] != old[n][k] for k in ("rows", "grown", "seat"))]
        print(f"{to / name}: {len(new[name])} pictures, {len(changed)} changed" + (": " + ", ".join(changed[:12]) + (" ..." if len(changed) > 12 else "") if changed else ""))
        (to / name).write_text(out)


# ---- to look at


def seen(px, header):
    """As the badge shows them: its colours, and his line around each part."""
    colours = colours_of(header)
    out = {p: rgb(colours[k][1] if colours[k][1] is not None else colours[k][0]) for p, k in px.items() if k != ","}
    if header == BADGER:
        for (x, y), k in px.items():
            if k != ",":
                for p in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if p not in px:
                        out[p] = rgb(BADGER_COLOURS["o"][0])
    return out


def look(folder):
    if not Image:
        stop("look needs PIL (python3 -m pip install pillow)")
    from PIL import ImageDraw, ImageFont
    texts, parts = source()
    out = folder / "look"
    out.mkdir(parents=True, exist_ok=True)
    big, small, gap = ImageFont.load_default(20), ImageFont.load_default(15), 22
    for sheet in plan(texts, parts):
        px = letters(sheet, parts)
        see = seen(px, sheet["header"])
        z, step_x, step_y = 6, CELL * 6 + 8, CELL * 6 + gap + 46
        wide = max(len(r["frames"]) for r in sheet["rows"])
        im = Image.new("RGB", (max(wide, 6) * step_x + 16, len(sheet["rows"]) * step_y + 8), (44, 40, 52))
        d = ImageDraw.Draw(im)
        for j, row in enumerate(sheet["rows"]):
            top = j * step_y + 8
            d.text((10, top + 4), row["name"], (255, 198, 74), big)
            d.text((24 + d.textlength(row["name"], big), top + 8), row["what"], (214, 204, 197), small)
            for i, f in enumerate(row["frames"]):
                left, y0 = 10 + i * step_x, top + 34
                d.rectangle((left, y0, left + CELL * z - 1, y0 + CELL * z - 1), (74, 70, 84))
                bx, by = left + f["at"][0] * z, y0 + f["at"][1] * z
                d.rectangle((bx, by, bx + f["size"][0] * z - 1, by + f["size"][1] * z - 1), (90, 86, 102))
                for y in range(CELL):
                    for x in range(CELL):
                        p = f["cell"][0] + x, f["cell"][1] + y
                        a, b = left + x * z, y0 + y * z
                        if p in see:
                            d.rectangle((a, b, a + z - 1, b + z - 1), see[p])
                        elif px.get(p) == ",":
                            d.rectangle((a + 2, b + 2, a + 3, b + 3), rgb(BADGER_COLOURS[","][0]))
                d.text((left + 2, y0 + CELL * z + 2), f"{f['name']}  {f['size'][0]}x{f['size'][1]}", (255, 255, 255), small)
        im.save(out / sheet["png"], optimize=True)
    print(f"{out}: written")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("export", "look", "import"))
    p.add_argument("folder", type=Path)
    p.add_argument("--to", type=Path, default=ROOT / "src", help="import: the folder for the headers (default: src)")
    p.add_argument("--all", action="store_true", help="import: take the pictures in whole also if they are as they were sent")
    a = p.parse_args()
    if a.what == "export":
        export(a.folder)
    elif a.what == "look":
        look(a.folder)
    else:
        bring(a.folder, a.to, a.all)


if __name__ == "__main__":
    main()
