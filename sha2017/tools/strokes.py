#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""art/strokes.txt to part/art.h and part/drawings.h:
tools/strokes.py strokes.txt art.h drawings.h"""
import math
import sys

PEN, WIPE, FILL = 0, 1, 2
drawings, order = {}, []


def curve(p, n=5):
    """Catmull-Rom through the points, and where each one is along them"""
    if len(p) < 3:
        return [(x, y, i / (len(p) - 1)) for i, (x, y) in enumerate(p)]
    closed = p[0] == p[-1]
    q = [p[-2] if closed else p[0]] + p + [p[1] if closed else p[-1]]
    out = []
    for i in range(1, len(q) - 2):
        a, b, c, d = q[i - 1:i + 3]
        for k in range(n):
            t = k / n
            f = [0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t
                        + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)]
            out.append((f[0], f[1], (i - 1 + t) / (len(p) - 1)))
    return out + [(*p[-1], 1.0)]


def thick(w, t):
    k = t * (len(w) - 1)
    i = min(int(k), len(w) - 2) if len(w) > 1 else 0
    return w[i] + (w[i + 1] - w[i]) * (k - i) if len(w) > 1 else w[0]


def stroke(w, p, smooth=True, kind=PEN, big=False, tone=3):
    pts = curve(p) if smooth else [(x, y, i / max(1, len(p) - 1)) for i, (x, y) in enumerate(p)]
    return (kind, tone, big, [(x, y, thick(w, t)) for x, y, t in pts])


def along(p, n, ends=True):
    """n places at equal distances on a way: x, y, direction"""
    c = [(x, y) for x, y, _ in curve(p, 12)]
    d = [0]
    for a, b in zip(c, c[1:]):
        d.append(d[-1] + math.dist(a, b))
    out = []
    for k in range(n):
        s = d[-1] * (k / (n - 1) if ends else (k + 0.5) / n)
        i = max(j for j in range(len(c) - 1) if d[j] <= s + 1e-9)
        u = (s - d[i]) / ((d[i + 1] - d[i]) or 1)
        a, b = c[i], c[i + 1]
        out.append((a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u, math.atan2(b[1] - a[1], b[0] - a[0])))
    return out


def digit(b, x, y, way, h, wide, pen, big):
    """a 0 or a 1, across the way"""
    ux, uy, vx, vy = math.cos(way), math.sin(way), -math.sin(way), math.cos(way)
    at = lambda u, v: (x + ux * u + vx * v, y + uy * u + vy * v)
    if b == '1':
        return stroke([pen], [at(0, -h / 2), at(0, h / 2)], False, PEN, big)
    e, f = wide / 2, h / 2
    return stroke([pen], [at(-e, -f), at(e, -f), at(e, f), at(-e, f), at(-e, -f)], False, PEN, big)


def shell(cx, cy, size):
    """An ammonite: ribs, ones and zeros on the outer turn; it opens at the right, upwards"""
    out, grow, turns, start = [], 0.155, 3.15, 0.40
    r = lambda a: size * math.exp(-grow * a)  # a: the angle back from the opening
    at = lambda a, k=1.0: (cx + r(a) * k * math.cos(start + a), cy + r(a) * k * math.sin(start + a))
    inner = math.exp(-grow * 2 * math.pi)
    end = turns * 2 * math.pi
    n = int(end / 0.16)
    out.append((FILL, 0, False, [(*at(2 * math.pi * i / 60), 0) for i in range(60)]))
    out.append(stroke([3.2, 3, 2.4, 1.6, 1], [at(end * i / n) for i in range(n + 1)][::-1], False))
    bits = '01110011011011100110010101101011'  # snek, in ASCII
    a, k, step = 0.10, 0, 0.29
    while a < end - 2 * math.pi:
        small = a > 2 * math.pi
        out.append(stroke([2.2, 1.4, 1] if not small else [1.2, 1], [at(a, 0.98), at(a + 0.07, 0.80), at(a + 0.02, inner * 1.04)]))
        if not small:
            x, y = at(a + step / 2 + 0.05, 0.765)
            out.append(digit(bits[k % len(bits)], x, y, start + a + step / 2 + 0.05, r(a) * 0.21, r(a) * 0.10, 1.2, False))
            k += 1
        a += step
    return out


def use(name, scale, turn, x, y, cx, cy):
    c, s = math.cos(math.radians(turn)) * scale, math.sin(math.radians(turn)) * scale
    return [(k, t, big, [(x + (u - cx) * c - (v - cy) * s, y + (u - cx) * s + (v - cy) * c, w * scale) for u, v, w in p])
            for k, t, big, p in drawings[name]]


def read(path):
    lines = [l.split('#')[0].strip() for l in open(path)]
    late = []
    for l in lines:
        if not l:
            continue
        if l[0] == '@':
            now = drawings[l[1:]] = []
            order.append(l[1:])
            continue
        big, l = l[0] == '?', l.lstrip('?')
        head, _, rest = l.partition(':')
        word, *arg = head.split()
        p = [tuple(float(v) for v in q.split(',')) for q in rest.split()]
        if word in ('pen', 'wipe', 'line'):
            now.append(stroke([float(a) for a in arg], p, word != 'line', WIPE if word == 'wipe' else PEN, big, 0 if word == 'wipe' else 3))
        elif word == 'fill':
            now.append((FILL, int(arg[0]), big, [(x, y, 0) for x, y in p]))
        elif word == 'bits':
            for b, (x, y, d) in zip(arg[0], along(p, len(arg[0]))):
                now.append(digit(b, x, y, d, 8.5, 5, 1.7, big))
        elif word == 'bone':
            w = float(arg[0])
            now.append(stroke([w * 1.8, w * .8, w * .7, w * .8, w * 1.8], [tuple(p[0][j] + (p[1][j] - p[0][j]) * t for j in (0, 1)) for t in (0, .15, .5, .85, 1)], False))
        elif word == 'spine':
            w = float(arg[0])
            for x, y, d in along(p, int(arg[1])):
                u, v = math.cos(d + math.pi / 2) * w, math.sin(d + math.pi / 2) * w
                now.append(stroke([w * .6, w * .95, w * .6], [(x - u, y - v), (x, y), (x + u, y + v)], False))
        elif word == 'shell':
            now += shell(*(float(a) for a in arg))
        elif word == 'use':
            late.append((now, len(now), arg, big))
        else:
            sys.exit(f'what is "{word}"?')
    for where in {id(w): w for w, *_ in late}.values():
        for w, i, arg, big in sorted((l for l in late if l[0] is where), key=lambda l: -l[1]):
            w[i:i] = [(k, t, big or b, p) for k, t, b, p in use(arg[0], *(float(a) for a in arg[1:]))]


read(sys.argv[1])
pts, items, heads = [], [], []
for name in order:
    first = len(items)
    for kind, tone, big, p in drawings[name]:
        items.append((kind, tone, int(big), len(pts), len(p)))
        pts += p
    heads.append((name, first, len(items) - first))
# REUSE-IgnoreStart: the headers of the files it writes
with open(sys.argv[2], 'w') as f:
    f.write('// SPDX-FileCopyrightText: 2026 Stichting Badge.Team (the mascots)\n'
            '// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer (these pixels)\n'
            '// SPDX-License-Identifier: CC-BY-4.0\n//\n// Made by tools/strokes.py from art/strokes.txt: change that one.\n\n'
            '#pragma once\n\n// x and y in 1/8 of a pixel, the width in 1/16\nstatic const nib_t nibs[] = {\n')
    for i in range(0, len(pts), 8):
        f.write('    ' + ' '.join('{%d, %d, %d},' % (round(x * 8), round(y * 8), min(255, round(w * 16))) for x, y, w in pts[i:i + 8]) + '\n')
    f.write('};\nstatic const stroke_t strokes[] = {\n')
    for i in range(0, len(items), 6):
        f.write('    ' + ' '.join('{%d, %d, %d, %d, %d},' % (a, b, c, d, e) for a, b, c, d, e in items[i:i + 6]) + '\n')
    f.write('};\n')
    for name, a, n in heads:
        f.write('const art_t %s = {%d, %d};\n' % (name.upper(), a, n))
with open(sys.argv[3], 'w') as f:
    f.write('// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer\n// SPDX-License-Identifier: MIT\n//\n'
            '// Made by tools/strokes.py: the names of the drawings.\n\n#pragma once\n\n#include "pen.h"\n\n'
            + ''.join('extern const art_t %s;\n' % name.upper() for name in order))
# REUSE-IgnoreEnd
print(len(pts), 'points,', len(items), 'strokes')
