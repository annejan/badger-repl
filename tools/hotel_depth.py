#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Make src/hotel_depth.h: how far each grain of the hotel's drawing is, from the real building.

The drawing (src/hotel.h) is of the entrance of Hotel Zuiderduin, Egmond aan Zee.
The 3D BAG has the building: 3D BAG by tudelft3d and 3DGI, CC BY 4.0. It is not
in this repository: put it in ref/ first, from
https://api.3dbag.nl/collections/pand/items/NL.IMBAG.Pand.0373100000014987

    tools/hotel_depth.py ref/zuiderduin-3dbag.json [preview.png]

A camera was fitted that puts the model on the drawing (the outline of the
building, 89% the same). Through each pixel of the drawing a ray goes into the
model; where it hits, that is the depth. The drawing has more than the model:
the round canopy is wider, and there are a sign, stars, balls and trees. Those
grains get the canopy's depth here; src/space.c gives the others their own.

The rest of the hotel comes from LoD 1.3: each flat roof is a block, with its
corners put where the same camera has them, as the entrance block's are.

Units are the scene's: pixels of the drawing, z to the front, from the middle of
the block. A metre is as wide as the drawing has it at the front corner.
"""
import json
import math
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
BOX = (530, 116, 1132, 484)  # as in tools/hotel.py: the part of the header picture
# The fitted camera, in the Dutch grid (RD, metres; heights over NAP): where the eye is,
# where it looks (radians from north, up, roll), and its lens (log of pixels of the header)
EYE = (103405.687, 514572.039, 13.198)
TURN, UP, ROLL, LOG_F = -0.86971, 0.11356, -0.02291, 6.32436
CENTRE = (831.0, 300.0)  # of the header picture
GROUND = 10.6  # NAP
OUT = 0.6  # metres: the canopy is so far before the edge of the roof below it

# the drawing
text = (ROOT / "src/hotel.h").read_text()
W, H = (int(re.search(rf"#define HOTEL_{k} (\d+)", text).group(1)) for k in "WH")
rows = re.findall(r"\{(0x[^}]*)\}", text)
bits = np.array([[int(b, 16) >> i & 1 for b in r.split(",") for i in range(8)] for r in rows], bool)
assert bits.shape == (H, W)
SX, SY = W / (BOX[2] - BOX[0]), H / (BOX[3] - BOX[1])

# the camera: from the world to the camera, x right, y up, z ahead
E = np.array(EYE)
ahead = np.array([math.sin(TURN), math.cos(TURN), 0.0])  # level
right = np.array([math.cos(TURN), -math.sin(TURN), 0.0])
look = ahead * math.cos(UP) + np.array([0, 0, math.sin(UP)])
up = np.cross(right, look)
R = np.stack([math.cos(ROLL) * right + math.sin(ROLL) * up, -math.sin(ROLL) * right + math.cos(ROLL) * up, look])
FOCAL = math.exp(LOG_F) * SX  # in pixels of the drawing


def drawn(points):
    """Where the drawing has these points: column, row, and the points as the camera has them."""
    c = (np.atleast_2d(points) - E) @ R.T
    return (CENTRE[0] + math.exp(LOG_F) * c[:, 0] / c[:, 2] - BOX[0]) * SX, (CENTRE[1] - math.exp(LOG_F) * c[:, 1] / c[:, 2] - BOX[1]) * SY, c


# the model: its surfaces of LoD 2.2, the outer ring of each
city = json.load(open(sys.argv[1]))
V = np.array(city["feature"]["vertices"], float) * city["metadata"]["transform"]["scale"] + city["metadata"]["transform"]["translate"]
faces, roofs = [], []
for part in city["feature"]["CityObjects"].values():
    for g in part.get("geometry", []):
        if g["lod"] != "2.2":
            continue
        kinds = g["semantics"]["surfaces"]
        for i, s in enumerate(g["boundaries"][0]):
            faces.append(V[s[0]])
            roofs.append(kinds[g["semantics"]["values"][0][i]]["type"] == "RoofSurface")

# a ray through each pixel: the nearest surface, and how far ahead
gx, gy = np.meshgrid(np.arange(W) + 0.5, np.arange(H) + 0.5)
ray = np.stack([(BOX[0] + gx / SX - CENTRE[0]), -(BOX[1] + gy / SY - CENTRE[1]), np.full(gx.shape, math.exp(LOG_F))], -1) / math.exp(LOG_F)
far = np.full((H, W), np.inf)
which = np.full((H, W), -1)
for i, f in enumerate(faces):
    u, v, c = drawn(f)
    if (c[:, 2] < 0.5).any():
        continue
    n = sum(np.cross(a, b) for a, b in zip(c, np.roll(c, -1, 0)))  # its normal, right for any ring
    if np.linalg.norm(n) < 1e-9:
        continue
    mask = Image.new("1", (W, H))
    ImageDraw.Draw(mask).polygon(list(zip(u, v)), fill=1)
    at = np.nonzero(np.asarray(mask))
    if len(at[0]) == 0:
        continue
    d = ray[at] @ n
    z = np.where(np.abs(d) > 1e-9, (c[0] @ n) / np.where(d == 0, 1, d), np.inf)
    better = (z > 0.5) & (z < far[at])
    far[at[0][better], at[1][better]] = z[better]
    which[at[0][better], at[1][better]] = i
hit = np.isfinite(far)
world = E + (ray * np.where(hit, far, 0)[..., None]) @ R
level = (world - E) @ ahead  # how far ahead on the ground: the scene's depth
down = ray @ R  # and where the ray meets the ground, if it goes down
floor = np.where(down[..., 2] < 0, (down * ((GROUND - E[2]) / np.where(down[..., 2] < 0, down[..., 2], -1))[..., None]) @ ahead, np.inf)

# The block whose rounded corner the drawing shows: the roof over the nearest hit, seen from above
near = np.unravel_index(np.argmin(np.where(hit, level, np.inf)), level.shape)
spot = world[near] + ahead * 3


def inside(p, ring):
    x, y = ring[:, 0], ring[:, 1]
    cross = (y > p[1]) != (np.roll(y, -1) > p[1])
    return bool(np.sum(cross & (p[0] < x + (p[1] - y) * (np.roll(x, -1) - x) / np.where(np.roll(y, -1) == y, 1, np.roll(y, -1) - y))) & 1)


roof = max((f for f, r in zip(faces, roofs) if r and inside(spot, f)), key=lambda f: f[:, 2].mean())
TOP = roof[:, 2].mean()


def hull(p):
    p = sorted(map(tuple, p))
    side = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for q in p:
        while len(lo) > 1 and side(lo[-2], lo[-1], q) <= 0:
            lo.pop()
        lo.append(q)
    for q in reversed(p):
        while len(hi) > 1 and side(hi[-2], hi[-1], q) <= 0:
            hi.pop()
        hi.append(q)
    return np.array(lo[:-1] + hi[:-1])


block = hull(roof[:, :2])
keep = [block[0]]  # corners closer than a metre are one
for q in block[1:]:
    if np.linalg.norm(q - keep[-1]) > 1.0:
        keep.append(q)
block = np.array(keep if np.linalg.norm(keep[-1] - keep[0]) > 1.0 else keep[:-1])
a = block[:, 0] * np.roll(block[:, 1], -1) - np.roll(block[:, 0], -1) * block[:, 1]
middle = np.array([((block[:, 0] + np.roll(block[:, 0], -1)) * a).sum(), ((block[:, 1] + np.roll(block[:, 1], -1)) * a).sum()]) / (3 * a.sum())


def near_block(q):  # in the block, or on its edge
    for p0, p1 in zip(block, np.roll(block, -1, 0)):
        t = np.clip((q - p0) @ (p1 - p0) / ((p1 - p0) @ (p1 - p0)), 0, 1)
        if np.linalg.norm(p0 + t * (p1 - p0) - q) < 0.4:
            return True
    return inside(q, block)
body = np.array([all(near_block(q) for q in f[:, :2]) and f[:, 2].max() < TOP + 0.3 for f in faces])
on_body = hit & body[np.where(hit, which, 0)]

FRONT_AHEAD = level[on_body].min()  # metres from the eye to the front corner
K = FOCAL / FRONT_AHEAD  # pixels a metre
MIDDLE_AHEAD = (np.r_[middle, GROUND] - E) @ ahead
FRONT = round((MIDDLE_AHEAD - FRONT_AHEAD) * K)
MIDDLE = round(float(drawn(np.r_[middle, E[2]])[0][0]))
HORIZON = float(drawn(E + ahead * 1e6)[1][0])
z_of = lambda ahead_m: FRONT - (ahead_m - FRONT_AHEAD) * K

# the canopy above each column: a little before the top of the block's wall
top_row = np.full(W, -1)
rim = np.full(W, np.nan)
for x in range(W):
    rows_on = np.nonzero(on_body[:, x])[0]
    if len(rows_on):
        top_row[x] = rows_on[0]
        rim[x] = z_of(level[rows_on[0], x]) + OUT * K
known = np.nonzero(~np.isnan(rim))[0]
rim[: known[0]], rim[known[-1] + 1 :] = rim[known[0]], rim[known[-1]]  # past the walls: as at their ends

# each grain
z = np.zeros((H, W))
for y, x in zip(*np.nonzero(bits)):
    wall = hit[y, x] and level[y, x] < FRONT_AHEAD + 25 and (on_body[y, x] or top_row[x] < 0 or y >= top_row[x] - 2)
    if wall:
        z[y, x] = z_of(level[y, x])
    elif y > HORIZON + 20 and y > np.nonzero(hit[:, x])[0].max(initial=0):  # on the ground
        z[y, x] = z_of(floor[y, x])
    else:
        z[y, x] = rim[x]
z = np.clip(np.round(z), -32000, 32000).astype(int)

# the block's corners, where the drawing would have them: column, row of the roof, z
corners = []
for q in block:
    u, v, _ = drawn(np.r_[q, TOP])
    corners.append((u[0], v[0], z_of((np.r_[q, GROUND] - E) @ ahead)))


# The rest of the complex, from LoD 1.3: each flat roof is a block that stands on the ground or on a
# lower roof. On a grid of half a metre, seen from above: which roof is where, the entrance block left out
CELL = 0.5
roofs13 = []
for part in city["feature"]["CityObjects"].values():
    for g in part.get("geometry", []):
        if g["lod"] == "1.3":
            kinds = g["semantics"]["surfaces"]
            for i, s in enumerate(g["boundaries"][0]):
                if kinds[g["semantics"]["values"][0][i]]["type"] == "RoofSurface":
                    roofs13.append((V[s[0]][:, :2], float(V[s[0]][:, 2].mean())))
roofs13.sort(key=lambda r: r[1])  # the higher one wins where two meet
x_lo, y_lo = np.min([r[0].min(0) for r in roofs13], 0) - 4
x_hi, y_hi = np.max([r[0].max(0) for r in roofs13], 0) + 4
GW, GH = int((x_hi - x_lo) / CELL) + 1, int((y_hi - y_lo) / CELL) + 1
to_grid = lambda p: [((q[0] - x_lo) / CELL, (y_hi - q[1]) / CELL) for q in p]
of_grid = lambda p: np.c_[x_lo + p[:, 0] * CELL, y_hi - p[:, 1] * CELL]
plan = Image.new("I", (GW, GH), -1)
for i, (ring, _) in enumerate(roofs13):
    ImageDraw.Draw(plan).polygon(to_grid(ring), fill=i)
plan = np.asarray(plan).astype(int)
entrance = Image.new("1", (GW, GH))
grown = block + (block - middle) / np.linalg.norm(block - middle, axis=1)[:, None] * 1.5  # and a little around it
ImageDraw.Draw(entrance).polygon(to_grid(grown), fill=1)
entrance = np.asarray(entrance) & (plan >= 0) & (np.array([r[1] for r in roofs13] + [0])[plan] < TOP + 0.5)
high = np.where(plan >= 0, np.array([r[1] for r in roofs13] + [0])[plan], GROUND)
high[entrance] = TOP


def opened(m, n=2):  # without what is thinner than two metres
    def grow(m, k):
        out = m.copy()
        for dy in range(-k, k + 1):
            for dx in range(-k, k + 1):
                out |= np.roll(np.roll(m, dy, 0), dx, 1)
        return out
    return ~grow(~grow(~m, n), n)


def loops(m):  # the outlines of a mask, corners of the grid, the inside to the left as y goes down
    nxt = {}
    m = np.pad(m, 1)
    for i, j in zip(*np.nonzero(m)):
        i, j = i - 1, j - 1
        if not m[i, j + 1]: nxt.setdefault((j, i), []).append((j + 1, i))  # above: go right
        if not m[i + 1, j + 2]: nxt.setdefault((j + 1, i), []).append((j + 1, i + 1))
        if not m[i + 2, j + 1]: nxt.setdefault((j + 1, i + 1), []).append((j, i + 1))
        if not m[i + 1, j]: nxt.setdefault((j, i + 1), []).append((j, i))
    out = []
    while nxt:
        start = next(iter(nxt))
        ring, at, came = [start], start, None
        while True:
            outs = nxt[at]
            if len(outs) > 1 and came is not None:  # two ways: the one that turns away from the inside
                outs.sort(key=lambda q: (came[0] * (q[1] - at[1]) - came[1] * (q[0] - at[0])))
            to = outs.pop(0)
            if not outs:
                del nxt[at]
            came = (to[0] - at[0], to[1] - at[1])
            at = to
            if at == start:
                break
            ring.append(at)
        out.append(np.array(ring, float))
    return out


def simpler(ring, tol):  # Douglas and Peucker, round
    def dp(p):
        if len(p) < 3:
            return p
        a, b = p[0], p[-1]
        d = b - a
        n = np.linalg.norm(d)
        far = np.abs(d[0] * (p[:, 1] - a[1]) - d[1] * (p[:, 0] - a[0])) / n if n > 0 else np.linalg.norm(p - a, axis=1)
        k = int(np.argmax(far))
        return np.r_[dp(p[: k + 1])[:-1], dp(p[k:])] if far[k] > tol else np.array([a, b])
    k = int(np.argmax(np.linalg.norm(ring - ring[0], axis=1)))
    return np.r_[dp(np.r_[ring[: k + 1]])[:-1], dp(np.r_[ring[k:], ring[:1]])[:-1]]


area = lambda p: 0.5 * float(np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]))
wings = []  # each: its corners in RD, its height, and for each wall what it stands on
for i, (_, h) in enumerate(roofs13):
    m = opened((plan == i) & ~entrance)
    for ring in loops(m):
        p = of_grid(ring)
        if area(p) < 80:  # a hole, or too small
            continue
        p = simpler(p, 1.2)
        if len(p) < 3 or area(p) < 80:
            continue
        on = []
        for a, b in zip(p, np.roll(p, -1, 0)):
            out = np.array([b[1] - a[1], a[0] - b[0]]) / np.linalg.norm(b - a)  # to the right of it: outside
            seen = [high[min(GH - 1, max(0, int((y_hi - q[1]) / CELL))), min(GW - 1, max(0, int((q[0] - x_lo) / CELL)))]
                    for t in np.linspace(0.05, 0.95, 10) for q in [a + (b - a) * t + out * 1.5]]
            under = float(min(seen))  # down to the lowest: what stands in a higher block is hidden in it
            on.append(-1.0 if under > h - 0.5 else max(0.0, (under - GROUND) / (h - GROUND)))
        wings.append((p, h, on))


def ears(p):  # the roof in triangles: cut off one ear after the other
    turn = area(p) > 0
    p = p if turn else p[::-1]
    left, out = list(range(len(p))), []
    side = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    while len(left) > 3:
        for k in range(len(left)):
            a, b, c = left[k - 1], left[k], left[(k + 1) % len(left)]
            if side(p[a], p[b], p[c]) <= 1e-9:
                continue
            if any(side(p[a], p[b], p[q]) > 0 and side(p[b], p[c], p[q]) > 0 and side(p[c], p[a], p[q]) > 0 for q in left if q not in (a, b, c)):
                continue
            out.append((a, b, c))
            del left[k]
            break
        else:  # nothing convex left: give up on the rest
            break
    out = out + [tuple(left)] if len(left) == 3 else out
    return out if turn else [tuple(len(p) - 1 - i for i in t) for t in out]  # the corners as they were


# What each wall looks like, from photos of the hotel (NOTES.md, "The hotel from photos"); the 3D BAG
# has only the blocks. The wings by the middle of their roofs (RD), what is in them, and their walls:
WINDOWS, GALLERY, BALCONIES, SLITS, PANELS = range(5)  # as in src/space.c
LOOKS = [  # middle, what, the look of its walls, how many floors at the top have no galleries
    ((103225, 514666), "the kitchen and stores to the north, two floors", WINDOWS, 0),
    ((103243, 514637), "a low part between them", WINDOWS, 0),
    ((103333, 514604), "brick, as left of the entrance: tall narrow windows", SLITS, 0),
    ((103254, 514620), "the halls: theatre, bowling, pool; clad, no windows", PANELS, 0),
    ((103216, 514629), "rooms on the dunes: galleries with blue posts, two plain floors on top", GALLERY, 2),
    ((103353, 514620), "rooms by the street: balconies one floor this way, the next that way", BALCONIES, 1),
    ((103291, 514622), "rooms on the courtyard: galleries", GALLERY, 1),
]


def looks(p, h, on):  # the look of each wall of a wing
    middle = p.mean(0)
    _, what, look, plain = min(LOOKS, key=lambda m: np.linalg.norm(np.array(m[0]) - middle))
    out = []
    for (a, b), o in zip(zip(p, np.roll(p, -1, 0)), on):
        side = np.array([b[1] - a[1], a[0] - b[0]]) / np.linalg.norm(b - a)  # outward
        k = look
        if look in (GALLERY, BALCONIES):  # rooms: their long sides only; the street side of the east one has balconies, its courtyard side galleries
            k = WINDOWS if np.linalg.norm(b - a) < 18 else BALCONIES if look == BALCONIES and side[0] > 0.7 else GALLERY
        out.append(k | plain << 4)
    return out


wall_look = [k for p, h, on in wings for k in looks(p, h, on)]
wing_corners, wing_end, wing_tri, wing_tri_end = [], [], [], []
for p, h, on in wings:
    wing_tri += ears(p)
    wing_tri_end.append(len(wing_tri))
    for q, o in zip(p, on):
        u, v, _ = drawn(np.r_[q, h])
        wing_corners.append((u[0], v[0], z_of((np.r_[q, GROUND] - E) @ ahead), o))
    wing_end.append(len(wing_corners))
print(f"{len(wings)} wings: " + ", ".join(f"{len(p)} corners {h:.1f} m" for p, h, _ in wings))

grains = [int(v) for v in z[bits]]
starts, n = [], 0
for r in bits:
    starts.append(n)
    n += int(r.sum())
num = lambda a: ", ".join(str(int(v)) for v in a)
line = lambda a, k: "".join(f"    {num(a[i:i + k])},\n" for i in range(0, len(a), k))
out = ROOT / "src/hotel_depth.h"
out.write_text(
    "// Made by tools/hotel_depth.py from the drawing in src/hotel.h, which is Hacker Hotel's,\n"
    "// CC BY-SA 4.0, and the 3D BAG's model of Hotel Zuiderduin: © 3DBAG by tudelft3d and\n"
    "// 3DGI, CC BY 4.0 (REUSE.toml). Pixels of the drawing; z to the front, from the middle of the block.\n"
    "#pragma once\n\n#include <stdint.h>\n\n"
    f"#define HOTEL_FRONT   {FRONT}  // the front corner is so far before the middle; there a pixel is a pixel\n"
    f"#define HOTEL_MIDDLE  {MIDDLE}  // the column of the drawing that is over the middle\n"
    f"#define HOTEL_HORIZON {HORIZON:.1f}f  // the row of the drawing at the height of the eye\n"
    f"#define HOTEL_FOCAL   {FOCAL:.1f}f  // the drawing's lens: pixels for a thing as wide as it is far\n"
    f"#define HOTEL_EYE     {(E[2] - GROUND) * K:.1f}f  // how high the eye was\n"
    f"#define HOTEL_CORNERS {len(corners)}\n\n"
    "// how far to the front each grain is, in the order of the bits of hotel[][]; where a row begins\n"
    f"static const int16_t  hotel_z[{len(grains)}] = {{\n{line(grains, 16)}}};\n"
    f"static const uint16_t hotel_z_row[HOTEL_H] = {{\n{line(starts, 16)}}};\n"
    "// how far to the front the canopy is, over each column\n"
    f"static const int16_t hotel_rim[HOTEL_W] = {{\n{line(np.round(rim), 16)}}};\n"
    "// the block, seen from above: its corners as the drawing would have them, the column and the row\n"
    "// of its roof there, and how far to the front\n"
    "static const float hotel_corner[HOTEL_CORNERS][3] = {\n"
    + "".join(f"    {{{c[0]:.1f}f, {c[1]:.1f}f, {c[2]:.1f}f}},\n" for c in corners)
    + "};\n\n"
    f"#define HOTEL_WINGS   {len(wings)}\n"
    "// The rest of the hotel, as blocks with flat roofs: their corners as the drawing would have them\n"
    "// (the column and the row of the roof there, how far to the front), and the wall to the next corner:\n"
    "// how much of it stands on something lower (0: the ground), or -1 where a higher roof hides it\n"
    f"static const float hotel_wing[{len(wing_corners)}][4] = {{\n"
    + "".join(f"    {{{c[0]:.1f}f, {c[1]:.1f}f, {c[2]:.1f}f, {c[3]:.2f}f}},\n" for c in wing_corners)
    + "};\n"
    f"static const uint8_t hotel_wing_end[HOTEL_WINGS] = {{{num(wing_end)}}};  // where each ends\n"
    "// their roofs in triangles: corners of the block, and where each block's end\n"
    f"static const uint8_t hotel_wing_tri[{len(wing_tri)}][3] = {{\n"
    + "".join("    " + ", ".join(f"{{{num(t)}}}" for t in wing_tri[i : i + 8]) + ",\n" for i in range(0, len(wing_tri), 8))
    + "};\n"
    f"static const uint8_t hotel_wing_tri_end[HOTEL_WINGS] = {{{num(wing_tri_end)}}};\n"
    "// the look of each wall, from photos: windows, galleries, balconies, tall slits, panels (src/space.c);\n"
    "// times 16: how many floors at the top have no galleries\n"
    f"static const uint8_t hotel_wall_look[{len(wall_look)}] = {{\n{line(wall_look, 16)}}};\n"
)
print(f"{len(grains)} grains, {int(hit[bits].sum())} on the model; a metre is {K:.2f} pixels; front {FRONT}, middle {MIDDLE}, "
      f"horizon {HORIZON:.1f}, {len(corners)} corners")
if len(sys.argv) > 2:  # the grains by depth: near is pale, far is dark; the block from above beside it
    p = Image.new("RGB", (W * 2 + 8, H), (8, 8, 8))
    lo, hi = z[bits].min(), z[bits].max()
    for y, x in zip(*np.nonzero(bits)):
        t = (z[y, x] - lo) / max(hi - lo, 1)
        p.putpixel((x, y), (int(60 + 195 * t), int(40 + 200 * t * t), int(200 - 120 * t)))
    d = ImageDraw.Draw(p)
    s = 0.25
    ring = []
    for c in corners:
        k = (430 + FRONT - c[2]) / 430  # as src/space.c puts it in the scene
        ring.append((W + 8 + W / 2 + (c[0] - MIDDLE) * k * s, H / 2 - c[2] * s))
    d.polygon(ring, outline=(240, 200, 60))
    for y, x in zip(*np.nonzero(bits)):
        k = (430 + FRONT - z[y, x]) / 430
        d.point((W + 8 + W / 2 + (x - MIDDLE) * k * s, H / 2 - z[y, x] * s), fill=(200, 120, 220))
    p.resize((p.width * 3, H * 3), Image.NEAREST).save(sys.argv[2])
