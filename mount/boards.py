#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Outline, holes and parts of the real boards, for ground.py, in mm with y up.

boards.py HW STAR.kicad_pcb writes boards.json. HW is a folder with clones of
badgeteam/mch2022-badge-hardware, SHA2017-badge/PCB (as PCB) and
Nicolai-Electronics/tanmatsu-hardware.
"""
import json
import math
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from shapely.geometry import LineString, Polygon
from shapely.ops import polygonize, unary_union


def parse(s):
    out, st = [], []
    st.append(out)
    for m in re.finditer(r'"((?:[^"\\]|\\.)*)"|([()])|([^\s()"]+)', s):
        if m[2] == "(":
            n = []
            st[-1].append(n)
            st.append(n)
        elif m[2] == ")":
            st.pop()
        else:
            st[-1].append(m[1] if m[1] is not None else m[3])
    return out[0]


def get(n, k):
    return next((x for x in n if isinstance(x, list) and x and x[0] == k), None)


def num(n, k):
    g = get(n, k)
    return [float(v) for v in g[1:3]] if g else None


def arc(a, m, b, n=24):
    d = 2 * (a[0] * (m[1] - b[1]) + m[0] * (b[1] - a[1]) + b[0] * (a[1] - m[1]))
    if abs(d) < 1e-9:
        return [a, b]
    s = [p[0] ** 2 + p[1] ** 2 for p in (a, m, b)]
    cx = (s[0] * (m[1] - b[1]) + s[1] * (b[1] - a[1]) + s[2] * (a[1] - m[1])) / d
    cy = (s[0] * (b[0] - m[0]) + s[1] * (a[0] - b[0]) + s[2] * (m[0] - a[0])) / d
    r = math.hypot(a[0] - cx, a[1] - cy)
    t = [math.atan2(p[1] - cy, p[0] - cx) for p in (a, m, b)]
    sweep = (t[2] - t[0]) % (2 * math.pi)
    if (t[1] - t[0]) % (2 * math.pi) > sweep:
        sweep -= 2 * math.pi
    return [(cx + r * math.cos(t[0] + sweep * i / n), cy + r * math.sin(t[0] + sweep * i / n)) for i in range(n + 1)]


def edge_lines(node, kinds, place=lambda p: p):
    lines = []
    for n in node:
        if not (isinstance(n, list) and n and n[0].startswith(kinds) and get(n, "layer") and get(n, "layer")[1] == "Edge.Cuts"):
            continue
        what = n[0].split("_")[1]
        if what == "line":
            p = [num(n, "start"), num(n, "end")]
        elif what == "arc":
            p = arc(num(n, "start"), num(n, "mid"), num(n, "end"))
        elif what == "rect":
            (a, b), (c, d) = num(n, "start"), num(n, "end")
            p = [(a, b), (c, b), (c, d), (a, d), (a, b)]
        elif what == "circle":
            c, e = num(n, "center"), num(n, "end")
            r = math.dist(c, e)
            p = [(c[0] + r * math.cos(i * math.pi / 16), c[1] + r * math.sin(i * math.pi / 16)) for i in range(33)]
        elif what in ("poly", "curve"):
            q = [[float(v) for v in x[1:3]] for x in get(n, "pts")[1:] if x[0] == "xy"]
            if what == "poly":
                p = q + [q[0]]
            else:
                p = [[sum(k * c[a] for k, c in zip(((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3), q)) for a in (0, 1)] for t in (i / 24 for i in range(25))]
        else:
            continue
        lines.append([place(x) for x in p])
    return lines


def join(lines, snap=0.05):  # ends that nearly touch, touch
    ends = []

    def near(p):
        for e in ends:
            if math.dist(e, p) < snap:
                return e
        ends.append(tuple(p))
        return ends[-1]
    return [LineString([near(l[0])] + [tuple(p) for p in l[1:-1]] + [near(l[-1])]) for l in lines if len(l) > 1]


def outline(lines):
    shapes = sorted(polygonize(unary_union(join(lines))), key=lambda p: Polygon(p.exterior).area, reverse=True)
    return Polygon(shapes[0].exterior), [list(p.exterior.coords) for p in shapes[1:]] + [list(i.coords) for i in shapes[0].interiors]


def kicad(path):
    r = parse(Path(path).read_text())
    lines, parts, holes = edge_lines(r, "gr_"), [], []
    for v in (n for n in r if isinstance(n, list) and n and n[0] == "via"):
        if float(get(v, "drill")[1]) >= 2:
            holes.append((*num(v, "at"), float(get(v, "drill")[1])))
    for f in (n for n in r if isinstance(n, list) and n and n[0] == "footprint"):
        at = [float(v) for v in get(f, "at")[1:]]
        a = math.radians(at[2] if len(at) > 2 else 0)

        def place(p):
            return (at[0] + p[0] * math.cos(a) + p[1] * math.sin(a), at[1] - p[0] * math.sin(a) + p[1] * math.cos(a))
        lines += edge_lines(f, "fp_", place)
        pts = []
        for p in (n for n in f if isinstance(n, list) and n):
            if p[0] == "pad":
                (x, y), (w, h) = num(p, "at"), num(p, "size")
                pts += [place((x + i * max(w, h) / 2, y + j * max(w, h) / 2)) for i in (-1, 1) for j in (-1, 1)]
                d = get(p, "drill")
                d = [float(v) for v in d[1:] if re.match(r"^[\d.]+$", str(v))] if d else []
                if d and min(d) >= 2:
                    holes.append((*place((x, y)), min(d)))
            elif p[0] in ("fp_line", "fp_rect") and get(p, "layer")[1].endswith((".CrtYd", ".Fab")):
                pts += [place(num(p, "start")), place(num(p, "end"))]
        ref = next((p[2] for p in f if isinstance(p, list) and p[0] == "property" and p[1] == "Reference"), "?")
        if pts:
            xs, ys = [p[0] for p in pts], [p[1] for p in pts]
            parts.append((ref, f[1].split(":")[-1], get(f, "layer")[1] == "B.Cu", [min(xs), min(ys), max(xs), max(ys)]))
    return lines, parts, holes


def eagle(path):
    b = ET.parse(path).getroot().find(".//board")
    lines, parts, holes = [], [], []
    for w in b.findall("plain/wire"):
        if w.get("layer") != "20":
            continue
        p, q = (float(w.get("x1")), float(w.get("y1"))), (float(w.get("x2")), float(w.get("y2")))
        c = math.radians(float(w.get("curve") or 0))
        if c:
            mx, my, h = (p[0] + q[0]) / 2, (p[1] + q[1]) / 2, math.tan(c / 4) / 2
            lines.append(arc(p, (mx + (q[1] - p[1]) * h, my - (q[0] - p[0]) * h), q))
        else:
            lines.append([p, q])
    holes += [(float(h.get("x")), float(h.get("y")), float(h.get("drill"))) for h in b.findall("plain/hole")]
    pack = {(l.get("name"), p.get("name")): p for l in b.findall(".//library") for p in l.findall("packages/package")}
    for e in b.findall("elements/element"):
        p, rot = pack[(e.get("library"), e.get("package"))], e.get("rot") or "R0"
        m, a = "M" in rot, math.radians(float(re.sub("[A-Z]", "", rot) or 0))
        pts = []
        for s in p.findall("smd") + p.findall("pad"):
            x, y = float(s.get("x")), float(s.get("y"))
            w = max(float(s.get("dx") or 1.5), float(s.get("dy") or 1.5)) / 2
            for i in (-w, w):
                for j in (-w, w):
                    u, v = (-(x + i) if m else x + i), y + j
                    pts.append((float(e.get("x")) + u * math.cos(a) - v * math.sin(a), float(e.get("y")) + u * math.sin(a) + v * math.cos(a)))
        if pts:
            xs, ys = [q[0] for q in pts], [q[1] for q in pts]
            parts.append((e.get("name"), e.get("package"), m, [min(xs), min(ys), max(xs), max(ys)]))
    return lines, parts, holes


def board(kind, path):
    lines, parts, holes = kind(path)
    poly, inner = outline(lines)
    x0, y0, x1, y1 = poly.bounds
    up = -1 if kind is kicad else 1
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2

    def at(p):
        return [round(p[0] - cx, 3), round((p[1] - cy) * up, 3)]
    poly = Polygon([at(p) for p in poly.simplify(0.08).exterior.coords])
    near = []
    for ref, name, back, (a, b, c, d) in parts:
        (a, b), (c, d) = at((a, b)), at((c, d))
        near.append({"ref": ref, "name": name, "back": back, "box": [min(a, c), min(b, d), max(a, c), max(b, d)]})
    return {"size": [round(x1 - x0, 2), round(y1 - y0, 2)], "outline": [list(p) for p in poly.exterior.coords][:-1],
            "cut": [[at(p) for p in i] for i in inner], "holes": [at(h) + [h[2]] for h in holes], "parts": near}


if __name__ == "__main__":
    hw = Path(sys.argv[1])
    out = {"mch2022": board(kicad, hw / "mch2022-badge-hardware/mch2022.kicad_pcb"), "sha2017": board(eagle, hw / "PCB/sha2017_rev1_0_1.brd"),
           "starfish": board(kicad, sys.argv[2]), "tanmatsu": board(kicad, hw / "tanmatsu-hardware/tanmatsu.kicad_pcb")}
    for n, b in out.items():
        o = Polygon(b["outline"])
        print(n, b["size"], len(b["outline"]), "points; cuts", [[round(v, 1) for v in Polygon(c).bounds] for c in b["cut"] if len(c) > 3], "holes", b["holes"][:12])
        for p in b["parts"]:
            x = [(p["box"][0] + p["box"][2]) / 2, (p["box"][1] + p["box"][3]) / 2]
            if re.match(r"(J|X|CN|USB|SW|BT|U$)", p["ref"]) and o.exterior.distance(__import__("shapely").box(*p["box"])) < 4:
                print("   edge:", p["ref"], p["name"][:44], "back" if p["back"] else "front", [round(v) for v in p["box"]])
    keep = {n: {**b, "parts": [p for p in b["parts"] if p["back"] and n != "tanmatsu"]} for n, b in out.items()}
    Path(__file__).with_name("boards.json").write_text(json.dumps(keep, separators=(",", ":")))
