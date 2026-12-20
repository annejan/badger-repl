#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The demo's ground as a real thing: three printed layers of earth that hold the badges.

ground.py [--out DIR] [--only NAME]...  computes the shapes and builds them with SolidCraft.
SOLIDCRAFT_CLI is the command that starts solidcraft-cli. Needs shapely.

All in mm, seen from the front: x to the right, y up, z towards you. Each part is a
stack of flat shapes: it prints on its back, without supports.
"""
import argparse
import json
import math
import os
import random
import re
import subprocess
import sys
import time
from pathlib import Path

from shapely import affinity
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import unary_union

HERE = Path(__file__).resolve().parent
BOARDS = json.loads((HERE / "boards.json").read_text())

# ---- What one may want to change
W = 214           # a bed of 220 takes it
T = 14            # how thick the ground is
BOARD = 1.6       # a bare board
SUNK = 0.8        # and how far its front lies under the surface
FIT = 0.4         # air around a board
JOINT = 0.15      # air on each side between two layers
LEDGE = 3.0       # how much of its edge a board rests on
RAISED = 1.2      # letters and stones
SCREW = 2.5       # an M3 screw cuts its own thread in this
SMALL = 2.1       # and an M2.5 in this
TINY = 1.7        # and an M2 in this: the holes of the MCH2022 are 2.5
CASE = (120, 135, 17.5)  # the Tanmatsu's case, release 6
DEEP = 10         # and how far it goes into the ground
LEAN = 12         # degrees

S_TOP, M_TOP, T_TOP = 112, 224, 378            # where the layers end, from below
TANMATSU = (72, M_TOP + 8 + CASE[1] / 2)       # the middle of each
MCH = (107, S_TOP + 8 + 49)
SHA = (154, 52)
STAR = (181, 358)                              # its hole, so the middle of its holder
STRAPS = [(54, S_TOP), (174, S_TOP), (5.5, M_TOP), (177, M_TOP)]  # they hold one layer flat to the next
NAMES = {"2027": "#8a5a35", "2022": "#5d3f86", "2017": "#256a72"}  # the demo's earth

rnd = random.Random(2017)


def wave(y, amp, seed):
    r = random.Random(seed)
    p = [r.uniform(0, 6.28) for _ in range(3)]
    return [(x, y + amp * (math.sin(x / 31 + p[0]) + 0.5 * math.sin(x / 13 + p[1]) + 0.25 * math.sin(x / 6 + p[2])) / 1.75) for x in [i * 2 for i in range(W // 2 + 1)]]


def tails(line, places):  # a board slides in from the front: dovetails that the upper layer has
    out = []
    for x in places:
        y = min(line, key=lambda p: abs(p[0] - x))[1]
        out.append(Polygon([(x - 6, y + 4), (x + 6, y + 4), (x + 6, y), (x + 10, y - 9), (x - 10, y - 9), (x - 6, y)]))
    return unary_union(out)


def shape(name, at):
    b = BOARDS[name]
    return affinity.translate(Polygon(b["outline"]), *at)


def seat(name, at):
    """The hole for a bare board: where it lies, and what is open behind it."""
    b, o = BOARDS[name], shape(name, at)
    lies = o.buffer(FIT, join_style="mitre")
    inner = o.buffer(-LEDGE)
    parts = [affinity.translate(box(*p["box"]), *at).buffer(1.5, join_style="mitre") for p in b["parts"] if not re.match("protoboard|TOUCH", p["name"])]  # those are flat
    behind = unary_union([inner] + [p.intersection(lies) for p in parts])
    posts = [(Point(h[0] + at[0], h[1] + at[1]), TINY if h[2] < 3 else SCREW) for h in b["holes"] if h[2] >= 2.5]
    behind = behind.difference(unary_union([p.buffer(4.2) for p, _ in posts])).buffer(-0.6).buffer(0.6)
    return lies, behind, unary_union([p.buffer(d / 2, 8) for p, d in posts])


def glyphs():
    t = (HERE / "../micropython/extmod/font_petme128_8x8.h").read_text()
    n = [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{2})", t[t.index("{"):])]
    return lambda c: n[(ord(c) - 32) * 8:(ord(c) - 32) * 8 + 8]


def text(words, x, y, size):  # the badges' own letters, the left lower corner, a pixel of that size
    font, out = glyphs(), []
    for i, c in enumerate(words):
        for a, col in enumerate(font(c)):
            out += [box(x + (i * 8 + a) * size, y + (7 - b) * size, x + (i * 8 + a + 1) * size, y + (8 - b) * size) for b in range(8) if col >> b & 1]
    return unary_union(out).buffer(0.06, join_style="mitre").buffer(-0.02, join_style="mitre")


def stones(region, many):
    x0, y0, x1, y1 = region.bounds
    out = []
    for _ in range(many * 30):
        if len(out) == many:
            break
        r, x, y = rnd.uniform(1.8, 5), rnd.uniform(x0, x1), rnd.uniform(y0, y1)
        s = Polygon([(x + r * rnd.uniform(0.8, 1.15) * 1.3 * math.cos(a * 0.7854), y + r * rnd.uniform(0.8, 1.15) * math.sin(a * 0.7854)) for a in range(8)])
        if region.contains(s) and all(s.distance(o) > 3 for o in out):
            out.append(s)
    return unary_union(out)


def tidy(g):  # nothing that is too thin to print, and no loose crumbs
    g = g.buffer(-0.5, join_style="mitre").buffer(0.5, join_style="mitre").intersection(g)
    return unary_union([p for p in rings(g) if p.area > 8])


def ground():
    """For each layer its levels: (from z, to z, shape)."""
    edge_s, edge_m = wave(S_TOP, 3, 5), wave(M_TOP, 3, 8)
    r = random.Random(3)
    grass = []
    for x, y in wave(T_TOP - 7, 1.5, 12)[:-1]:  # blades of a pixel wide, as in the demo
        h = y + r.choice((0, 0, 1.5, 3, 5))
        grass += [(x, h), (x + 2, h)]
    below_s = Polygon([(0, 0), (W, 0)] + edge_s[::-1])
    below_m = Polygon([(0, 0), (W, 0)] + edge_m[::-1])
    below_t = Polygon([(0, 0), (W, 0)] + grass[::-1]).buffer(0)
    tail_m, tail_t = tails(edge_s, (30, 78, 190)), tails(edge_m, (24, 160, 194))
    layer = {"2017": below_s.difference(tail_m.buffer(JOINT, join_style="mitre")),
             "2022": below_m.difference(below_s.buffer(JOINT, join_style="mitre")).union(tail_m).difference(tail_t.buffer(JOINT, join_style="mitre")),
             "2027": below_t.difference(below_m.buffer(JOINT, join_style="mitre")).union(tail_t)}

    # the boards
    m_lies, m_open, m_screw = seat("mch2022", MCH)
    s_lies, s_open, s_screw = seat("sha2017", SHA)
    tx, ty = TANMATSU
    case = box(tx - CASE[0] / 2, ty - CASE[1] / 2, tx + CASE[0] / 2, ty + CASE[1] / 2).buffer(FIT, join_style="mitre")
    thumb = box(tx - 34, ty - 44, tx + 34, ty + 40).buffer(6)  # to push it out, and less to print
    # its plugs: USB-C on top; USB-A, the card and the pins on the left; buttons and sound on the right
    plugs = unary_union([box(tx - 50, ty + 60, tx - 26, T_TOP + 20), box(-1, ty - 2, tx, ty + 60), box(tx, ty - 6, tx + 86, ty + 56)])
    # the tunnel: where he dug, and where the cables go, from one badge to the next
    m_usb, s_usb = box(MCH[0] - 8, S_TOP - 14, MCH[0] + 8, MCH[1] - 38), box(SHA[0] - 8, SHA[1] + 36, SHA[0] + 8, S_TOP + 6)
    out_back = Point((MCH[0] + SHA[0]) / 2, S_TOP - 6).buffer(6)
    way = LineString([(tx + 6, ty - 70), (tx + 4, M_TOP - 2), (tx - 2, MCH[1] + 30)]).buffer(8)
    way2 = box(MCH[0] - 8, S_TOP - 14, SHA[0] + 8, S_TOP + 1)
    groove = unary_union([way.difference(m_lies), way2, m_usb, s_usb])

    holder = box(STAR[0] - 16, STAR[1] - 11, STAR[0] + 16, STAR[1] + 11)
    star_screws = unary_union([Point(STAR[0] + d, STAR[1]).buffer(SCREW / 2, 8) for d in (-11, 11)])
    star_cable = LineString([(STAR[0], STAR[1] - 50), (STAR[0], STAR[1] - 62)]).buffer(7)

    # on the back, over the joints
    straps = unary_union([Point(x, y + d).buffer(SCREW / 2, 8) for x, y in STRAPS for d in (-14, 14)])

    # what stands out
    busy = unary_union([m_lies, s_lies, case, plugs, groove, box(0, 0, W, 9), holder, star_cable, tail_m, tail_t]).buffer(3)
    words = {"2017": [text("2017", 8, 62, 2.2), text("SHA", 8, 40, 2.2)], "2022": [text("2022", 6, 203, 1.0), text("MCH", 182, 203, 1.0)],
             "2027": [text("2027", 146, 246, 1.9), text("badge.team", 141, 234, 0.85)]}
    out = {}
    for n, whole in layer.items():
        through = unary_union([m_open, s_open, out_back, thumb, star_cable, m_screw, s_screw]).intersection(whole.buffer(5))
        floor = whole.difference(through)
        low = T - BOARD - SUNK
        mid = floor.difference(unary_union([case, plugs, groove, star_screws]))
        top = mid.difference(unary_union([m_lies, s_lies]))
        floor, mid = floor.difference(straps), mid.difference(straps)  # they end under the front
        floor, mid, top = (tidy(g) for g in (floor, mid, top))
        word = unary_union(words[n])
        bad = word.difference(top.buffer(-0.5))
        assert bad.area < 0.01, f"the words of {n} stand over a hole at {bad.bounds}"
        assert not word.intersects(unary_union([m_lies, s_lies, case, plugs, groove, holder])), f"the words of {n} are under something"
        rock = stones(whole.buffer(-4).difference(busy).difference(word.buffer(4)), 16)
        out[n] = [(0, T - DEEP, floor), (T - DEEP, low, mid), (low, T, top), (T, T + RAISED, unary_union([word, rock]))]
    return out


def star_holder():
    """On two screws, so that another one can come. The star hangs on an M2.5 screw; its back and plug have 16 mm."""
    plate = box(-16, -11, 16, 11).buffer(-3).buffer(3)
    holes = unary_union([Point(d, 0).buffer(1.7, 8) for d in (-11, 11)])
    stem, bore = Point(0, 0).buffer(5.5, 12), Point(0, 0).buffer(SMALL / 2, 8)
    return [(0, 4, plate.difference(holes)), (4, 12, stem), (12, 22, stem.difference(bore))]


def fitting(name):
    """Only the rim of a board's seat, to try the board in before the long prints."""
    lies, behind, screws = seat(name, (0, 0))
    low = lies.buffer(4, join_style="mitre").difference(unary_union([behind, screws]))
    return [(0, 1.2, low), (1.2, 1.2 + BOARD + SUNK, low.difference(lies))]


def strap():
    """Four of these."""
    return [(0, 3, box(-5.5, -20, 5.5, 20).buffer(-2).buffer(2).difference(unary_union([Point(0, d).buffer(1.7, 8) for d in (-14, 14)])))]


def foot():
    """Two of these. Prints on its side: the ground leans back in a slot, and a long heel stands behind it."""
    slot = affinity.rotate(box(0, 0, T + 0.4, 200), -LEAN, origin=(0, 0))
    slot = affinity.translate(slot, 22, 9)
    body = Polygon([(0, 0), (170, 0), (170, 6), (110, 20), (62, 70), (30, 70), (20, 20), (8, 18), (0, 8)])
    body = body.difference(slot)
    front = Polygon([(-5, 18.5), (30, 18.5), (60, 99), (-5, 99)])  # nothing before the lowest board
    body = body.difference(front.difference(affinity.translate(slot, T, 0)).difference(Polygon([(38, 0), (200, 0), (200, 99), (56, 99)])))
    body = max(rings(body), key=lambda g: g.area).buffer(-0.8).buffer(0.8)
    return [(0, 12, body)]


def parts():
    out = {n: (NAMES[n], l) for n, l in ground().items()}
    out["star-holder"] = ("#d8d0c8", star_holder())
    out["strap"] = ("#d8d0c8", strap())
    out["try-mch2022"] = (NAMES["2022"], fitting("mch2022"))
    out["try-sha2017"] = (NAMES["2017"], fitting("sha2017"))
    out["foot"] = ("#3a2a20", foot())
    return out


# ---- For SolidCraft
def rings(g):
    for p in (g.geoms if isinstance(g, MultiPolygon) else [g]):
        if p.geom_type == "Polygon" and p.area > 0.3:
            yield p


def script(name, colour, levels, out):
    c, n = [], 0
    for k, (z0, z1, g) in enumerate(levels):
        for p in rings(g.simplify(0.04)):
            n += 1
            c.append({"command": "sketch.create", "params": {"name": f"S{n}", "plane": {"origin": [0, 0, z0], "x_dir": [1, 0, 0], "y_dir": [0, 1, 0]}}})
            for r in [p.exterior] + list(p.interiors):
                q = [[round(x, 3), round(y, 3)] for x, y in r.coords[:-1]]
                c.append({"command": "sketch.line", "params": {"points": q, "closed": True, "infer": False, "connect": False}})
            c.append({"command": "sketch.finish", "params": {}})
            first = n == 1
            e = {"sketch": f"S{n}", "distance": round(z1 - z0, 3), "operation": "new" if first else "join", "name": f"level {k}"}
            e["body_name" if first else "targets"] = name if first else [name]
            c.append({"command": "solid.extrude", "params": e})
    c.append({"command": "appearance.assign", "params": {"bodies": [name], "color": colour}})
    f = out / f"{name}.json"
    f.write_text(json.dumps({"commands": c}))
    return f


def drawing(out):
    """plan.svg: the levels on top of each other, and the boards as red lines."""
    top, shade = T_TOP + 10, {0: 0.45, 1: 0.65, 2: 1, 3: 1.35}

    def d(g):
        return "".join("M" + "L".join(f"{x:.1f} {top - y:.1f}" for x, y in r.coords) + "Z" for p in rings(g) for r in [p.exterior, *p.interiors])
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-10 0 {W + 30} {top + 5}" width="{(W + 30) * 3}"><rect x="-10" width="999" height="999" fill="#fff"/>']
    for n, levels in ground().items():
        c = [int(NAMES[n][i:i + 2], 16) for i in (1, 3, 5)]
        for k, (_, _, g) in enumerate(levels):
            s.append(f'<path fill-rule="evenodd" fill="rgb({",".join(str(min(255, int(v * shade[k]))) for v in c)})" d="{d(g)}"/>')
    hang = BOARDS["starfish"]["cut"][0]
    hole = Polygon(hang).centroid
    seen = [shape("mch2022", MCH), shape("sha2017", SHA), shape("starfish", (STAR[0] - hole.x, STAR[1] - hole.y)), box(TANMATSU[0] - 60, TANMATSU[1] - 67.5, TANMATSU[0] + 60, TANMATSU[1] + 67.5)]
    s += [f'<path fill="none" stroke="#e02020" stroke-width=".6" d="{d(g)}"/>' for g in seen]
    (out / "plan.svg").write_text("".join(s) + "</svg>")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, default=HERE / "out")
    ap.add_argument("--only", action="append")
    ap.add_argument("--shapes", action="store_true", help="only compute and check")
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    drawing(a.out)
    cli, jobs = os.environ.get("SOLIDCRAFT_CLI", "solidcraft-cli").split(), []
    for name, (colour, levels) in parts().items():
        if a.only and name not in a.only:
            continue
        want = sum(g.area * (z1 - z0) for z0, z1, g in levels)
        b = unary_union([g for _, _, g in levels]).bounds
        loose = [len(list(rings(g))) for _, _, g in levels]
        print(f"{name}: {b[2] - b[0]:.0f} x {b[3] - b[1]:.0f} x {levels[-1][1]:.1f} mm, {want / 1000:.0f} cm3, pieces a level {loose}")
        f = script(name, colour, levels, a.out)
        if not a.shapes:
            log = open(a.out / f"{name}.log", "w")
            jobs.append((name, want, time.time(), subprocess.Popen(cli + ["run", str(f), "--save", str(a.out / f"{name}.sc"), "--out", str(a.out / f"{name}.3mf"), "--out", str(a.out / f"{name}.stl"),
                         "--json-out", str(a.out / f"{name}.result.json")], stdout=log, stderr=subprocess.STDOUT)))
    bad = 0
    for name, want, t0, p in jobs:
        ok = p.wait() == 0
        bodies = json.loads((a.out / f"{name}.result.json").read_text())["bodies"] if ok else []
        got = sum(b["volume_mm3"] for b in bodies)
        good = len(bodies) == 1 and bodies[0]["closed"] and abs(got - want) < 0.005 * want
        bad += not good
        print(f"{name}: {'ok' if good else 'WRONG, see its .log'}, {got / 1000:.1f} cm3 in {len(bodies)} body, of {want / 1000:.1f}, {time.time() - t0:.0f} s")
    sys.exit(bad)


if __name__ == "__main__":
    main()
