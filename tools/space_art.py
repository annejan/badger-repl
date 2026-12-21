#!/usr/bin/env python3
# SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), Anne Jan Brouwer (these drawings)
# SPDX-License-Identifier: CC-BY-4.0
#
# The two friends from behind, for the flight in src/space.c. The shapes are
# placed by hand here, after badge.team's logo, and written as rows of letters
# to src/space_art.h, two letters to a pixel: they get turned, and a line must
# then stay whole. python3 tools/space_art.py [a folder for PNGs to look at]

import sys
from math import cos, pi, sin
from PIL import Image, ImageDraw

FINE = 4  # samples to a letter, each way
COLOUR = {'.': (255, 0, 255), 'f': (0xD6, 0xCC, 0xC5), 's': (0xBA, 0xA9, 0x98), 'o': (0x68, 0x26, 0x84), 'u': (0x34, 0x18, 0x2F),
          'w': (0xF9, 0xF6, 0xFA), 'p': (0xE8, 0x24, 0x6E), 'q': (0xA0, 0x18, 0x58), 'l': (0xFF, 0x6C, 0xA4), 'y': (0xFC, 0xC5, 0x49),
          'd': (0xDC, 0x92, 0x30), 't': (0xBF, 0xB3, 0x8E), 'v': (0x8F, 0x83, 0x5F), 'a': (0xA2, 0x5B, 0x93), 'L': (0xEE, 0xE8, 0xE4)}
KEYS = list(COLOUR)
K = 2 * FINE


class Part:
    def __init__(self, name, w, h, px, py):
        self.name, self.w, self.h, self.px, self.py = name, w, h, px, py
        self.im = Image.new('L', (w * K, h * K), 0)
        self.d = ImageDraw.Draw(self.im)

    def poly(self, pts, fill, line=0.0, closed=True):
        pts = [(x * K, y * K) for x, y in pts]
        if fill:
            self.d.polygon(pts, fill=KEYS.index(fill))
        if line:
            self.line([(x / K, y / K) for x, y in (pts + pts[:1] if closed else pts)], line)
        return self

    def line(self, pts, wide=1.3, c='o'):
        pts = [(x * K, y * K) for x, y in pts]
        self.d.line(pts, fill=KEYS.index(c), width=int(wide * K), joint='curve')
        r = wide * K / 2
        for x, y in pts:
            self.d.ellipse((x - r, y - r, x + r, y + r), fill=KEYS.index(c))
        return self

    def oval(self, x, y, rx, ry, fill, line=0.0, turn=0.0, a=0, b=360):
        pts = []
        for i in range(0, 61):
            t = (a + (b - a) * i / 60) * pi / 180
            u, v = rx * cos(t), ry * sin(t)
            pts.append((x + u * cos(turn) - v * sin(turn), y + u * sin(turn) + v * cos(turn)))
        return self.poly(pts, fill, line, b - a == 360)

    def curve(self, pts, wide=1.3, c='o'):
        return self.line(smooth(pts, False), wide, c)

    def blob(self, pts, fill, line=1.3):
        return self.poly(smooth(pts, True), fill, line)

    def rows(self):
        out = []
        for j in range(self.h * 2):
            row = ''
            for i in range(self.w * 2):
                n = {}
                for v in range(FINE):
                    for u in range(FINE):
                        c = self.im.getpixel((i * FINE + u, j * FINE + v))
                        n[c] = n.get(c, 0) + 1
                row += KEYS[max(n, key=lambda c: n[c] + (KEYS[c] == 'o') * 1.5)]
            out.append(row)
        return out


def smooth(p, closed):  # through all points
    n, out = len(p), []
    for i in range(n if closed else n - 1):
        a, b, c, d = (p[(i + k) % n] if closed else p[max(0, min(n - 1, i + k))] for k in (-1, 0, 1, 2))
        for s in range(10):
            t = s / 10
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    if not closed:
        out.append(p[-1])
    return out


DIGIT = {'0': ['010', '101', '101', '101', '010'], '1': ['010', '110', '010', '010', '111']}


def digit(part, c, x, y, size=1.0, lean=0.0):
    for j, row in enumerate(DIGIT[c]):
        for i, b in enumerate(row):
            if b == '1':
                u, v = x + i * size + (2 - j) * lean, y + j * size
                part.d.rectangle((u * K, v * K, (u + size) * K, (v + size) * K), fill=KEYS.index('o'))


parts = []


def part(*a):
    parts.append(Part(*a))
    return parts[-1]


# The hoverboard, from behind and a bit above: it points away from us
b = part('board', 118, 42, 59, 18)
deck = [(26, 5), (59, 2), (92, 5), (104, 17), (112, 29), (102, 34), (59, 36), (16, 34), (6, 29), (14, 17)]
b.blob([(x, y + 4.5) for x, y in deck], 'q')
b.blob(deck, 'p')
for x0, x1 in ((35, 22), (83, 96)):
    b.poly([(x0, 4.6), (x0 + (4 if x0 < 59 else -4), 4.2), (x1 + (9 if x0 < 59 else -9), 34.3), (x1, 33.6)], 'l')
b.line([(35, 4.8), (22, 33.6)], 0.9), b.line([(83, 4.8), (96, 33.6)], 0.9)
b.line([(39, 4.4), (31, 34.4)], 0.9), b.line([(79, 4.4), (87, 34.4)], 0.9)
b.poly(smooth(deck, True), None, 1.4)
b.line([(52, 3.6), (48, 11)], 0.8, 'l'), b.line([(66, 3.6), (70, 11)], 0.8, 'l')

# The badger's back, with his legs
b = part('back', 56, 52, 28, 48)
for m in (1, -1):
    x = lambda v: 28 + m * v
    b.blob([(x(5), 34), (x(19), 32), (x(21), 41), (x(24), 47), (x(20), 50), (x(9), 50), (x(7), 45)], 's')
    b.line([(x(15), 49.5), (x(14.6), 47)], 0.9), b.line([(x(19.5), 49), (x(19), 46.8)], 0.9)
b.blob([(19, 4), (28, 2), (37, 4), (42, 12), (45, 22), (49, 32), (46, 40), (40, 44), (28, 46), (16, 44), (10, 40), (7, 32), (11, 22), (14, 12)], 'f', 0)
b.blob([(43, 20), (47.6, 32), (44.6, 39), (38, 43), (28, 44.8), (17, 43), (26, 41), (35, 37), (41, 30)], 's', 0)
b.blob([(19, 4), (28, 2), (37, 4), (42, 12), (45, 22), (49, 32), (46, 40), (40, 44), (28, 46), (16, 44), (10, 40), (7, 32), (11, 22), (14, 12)], None)
for p in ([(7.4, 30), (4.6, 33.5), (8, 34)], [(48.6, 30), (51.4, 33.5), (48, 34)], [(11.2, 21), (8.6, 24), (10.6, 25)], [(44.8, 21), (47.4, 24), (45.4, 25)]):
    b.poly(p, 'f' if p[0][0] < 28 else 's'), b.line(p, 1.1)
for p in ([(22, 10), (24, 14), (23, 18)], [(33, 9), (32, 13), (34, 17)], [(17, 22), (19, 26), (18, 30)], [(38, 23), (37, 27), (39, 30)], [(27, 18), (28, 22), (27, 25)], [(23, 36), (25, 39), (25, 42)]):
    b.curve(p, 0.9)

# His arm, out to the side
b = part('arm', 32, 18, 4, 8)
b.blob([(1, 3), (10, 2), (20, 4), (27, 3), (30.4, 7), (29, 12), (23, 13), (14, 13), (3, 15)], 'f', 0)
b.blob([(3, 12), (14, 10), (24, 11), (28, 10.4), (23, 13), (14, 13), (3, 14.6)], 's', 0)
b.curve([(1, 3), (10, 2), (20, 4), (27, 3), (30.4, 7), (29, 12), (23, 13), (14, 13), (3, 15)])
b.line([(27, 12.6), (27.6, 9.8)], 0.9), b.line([(24, 13), (24.4, 10.2)], 0.9)
b.poly([(12, 12.4), (13, 16), (16, 12.6)], 's'), b.line([(12, 12.6), (13, 15.6), (16, 12.8)], 1.0)
b.curve([(8, 5), (11, 6), (12, 8)], 0.9)

# The back of his head
b = part('head', 46, 40, 23, 35)
for m in (1, -1):
    x = lambda v: 23 + m * v
    b.poly([(x(17), 18), (x(22), 20), (x(21), 24.5), (x(16), 24)], 'u', 1.2)  # his glasses, round the corner
    b.poly(smooth([(x(5), 10), (x(10), 4.5), (x(14.8), 0.8)], False) + smooth([(x(14.8), 0.8), (x(17), 8), (x(16), 17)], False), 'f' if m < 0 else 's', 1.3)
    b.poly([(x(9.4), 9), (x(13.6), 4.6), (x(14.6), 13)], 's' if m < 0 else 'f')
skull = [(23, 7.6), (32, 9.6), (38, 16), (39.6, 23), (42, 28), (37.6, 29), (37, 33), (32, 33.4), (28, 36.6), (23, 35), (18, 36.6), (14, 33.4), (9, 33), (8.4, 29), (4, 28), (6.4, 23), (8, 16), (14, 9.6)]
b.poly(skull, 'f')
b.poly([(36, 14), (39.6, 23), (42, 28), (37.6, 29), (37, 33), (32, 33.4), (28, 36.6), (23, 35), (18, 36.4), (25, 32), (33, 26)], 's')
b.poly(skull, None, 1.3)
b.curve([(7.4, 19.5), (11, 18.4), (15.5, 15)], 1.5), b.curve([(38.6, 19.5), (35, 18.4), (30.5, 15)], 1.5)  # the arms of the glasses
for p in ([(21, 13), (22, 16), (21, 19)], [(26, 14), (25, 17), (26, 20)], [(16, 23), (18, 26), (17, 29)], [(30, 23), (29, 26), (31, 29)], [(23, 25), (22.6, 28), (24, 31)]):
    b.curve(p, 0.9)

# And when he looks at her: she is on his right
b = part('look', 52, 40, 23, 35)
b.poly(smooth([(26, 10), (30, 4), (32.4, 1)], False) + smooth([(32.4, 1), (35.4, 7), (34, 14)], False), 's', 1.3)
skull = [(13, 11), (23, 8), (31, 9), (37, 12.6), (41, 18), (48, 23.6), (49.6, 26.6), (47, 29.6), (40, 31), (35, 31), (34, 35), (29, 34), (25, 37), (20, 34.6), (15, 36), (12, 32), (7, 32), (8.6, 28), (5, 25), (8, 19)]
b.poly(skull, 'f')
b.poly([(47, 29.6), (40, 31), (35, 31), (34, 35), (29, 34), (25, 37), (20, 34.6), (15, 36), (12, 32), (22, 31), (32, 28), (42, 28)], 's')
b.poly(skull, None, 1.3)
b.poly(smooth([(8, 14), (9, 6), (12, 1)], False) + smooth([(12, 1), (17, 5), (20, 11)], False), 'f', 1.3), b.poly([(10.6, 13), (12.2, 5), (16.4, 11)], 's')
b.curve([(14, 18), (22, 17), (28, 17.6)], 1.7)
b.blob([(27, 16), (33, 15), (39, 16.4), (40, 21), (36.6, 25), (31, 24.6), (27.6, 21)], 'o', 1.2)
b.poly([(30, 17.6), (33.6, 16.8), (31.6, 21.6), (29.8, 20.6)], 'w')
b.oval(48, 25, 2.2, 1.9, 'u', 0.8)
b.curve([(46, 29.4), (41, 28.6), (37.6, 26.6)], 1.0)
for p in ([(17, 23), (19, 26), (18, 29)], [(23, 25), (24, 28), (23, 31)]):
    b.curve(p, 0.9)

# She: coiled up, with the code on her skin
b = part('coil', 58, 36, 29, 31)
for (x, y, rx, ry), text in zip(((29, 22.6, 27, 10.4), (28, 15.4, 21.5, 8.4), (30, 9.6, 15, 6)), ('0110100101', '10011010', '01101')):
    b.oval(x, y, rx, ry, 'd'), b.oval(x - 0.6, y - 1.8, rx - 0.8, ry - 1.8, 'y'), b.oval(x, y, rx, ry, None, 1.4)
    n = len(text)
    for i, c in enumerate(text):
        t = pi * (0.86 - 0.72 * i / (n - 1))
        digit(b, c, x + (rx - 3.2) * cos(t) - 1.6, y + (ry - 5.4) * sin(t) - 0.6, 1.05, -0.12 * cos(t))
b.oval(30, 7.4, 8.4, 2.6, 'u', 0.9)

# Her head from behind: the strap of her glasses has a bow
b = part('snek', 34, 30, 17, 25)
for m in (1, -1):
    b.poly([(17 + m * 10, 11.6), (17 + m * 14.4, 12.6), (17 + m * 14, 18), (17 + m * 10, 17.4)], 'u', 1.1)
head = [(17, 3), (25, 5.6), (29, 13), (26.4, 20.4), (21, 24.6), (17, 25.6), (13, 24.6), (7.6, 20.4), (5, 13), (9, 5.6)]
b.blob(head, 'y', 0), b.blob([(28, 11), (26, 20), (21, 24), (17, 25), (12, 23.6), (19, 21.6), (25, 17)], 'd', 0), b.blob(head, None)
b.curve([(5.2, 13.4), (11, 15.4), (17, 16), (23, 15.4), (28.8, 13.4)], 2.4)
b.poly([(17, 16), (11.4, 11.4), (10, 17)], 'a', 1.1), b.poly([(17, 16), (22.6, 11.4), (24, 17)], 'a', 1.1)
b.poly([(16, 16), (11.6, 24.4), (15, 23.6)], 'a', 0.9), b.poly([(18, 16), (22.4, 24.4), (19, 23.6)], 'a', 0.9)
b.oval(17, 16, 1.9, 1.9, 'o')

# And when she looks at him, to the left
b = part('wink', 40, 30, 23, 25)
head = [(22, 3.4), (29, 6), (32.6, 13), (30, 20.6), (25, 24.6), (18, 24.4), (9, 23), (4, 19.6), (4, 15.6), (9, 12.6), (14, 6.4)]
b.blob(head, 'y', 0), b.blob([(31, 14), (29, 20.6), (25, 23.8), (18, 23.4), (9, 22.4), (5, 19.6), (14, 20.6), (24, 19)], 'd', 0), b.blob(head, None)
b.curve([(5.4, 20), (10, 20.4), (15, 18.6), (16.4, 16.6)], 1.1)
b.curve([(17, 10.6), (25, 12), (32, 12.4)], 2.0)
b.blob([(8.4, 10), (13, 8), (19.6, 9), (20, 14), (16, 17.2), (11, 16.4), (8.2, 13.6)], 'o', 1.2)
b.poly([(12, 10.4), (15.4, 9.8), (13.6, 14.6), (11.4, 13.8)], 'w')
b.poly([(31.6, 12.4), (37.6, 8), (38, 13)], 'a', 1.0), b.poly([(31.6, 12.6), (38.6, 18), (34.4, 18.4)], 'a', 1.0)
b.oval(6.6, 16.4, 0.7, 0.7, 'o')
b.curve([(4.4, 18.6), (1.6, 19.6), (0.8, 18.2)], 0.9, 'p')

# A television to fall into, when there is no badger with his
b = part('tv', 74, 62, 37, 31)
b.poly([(16, 57), (58, 57), (61, 61), (13, 61)], 'v', 1.4)
b.poly([(5, 2), (69, 2), (72, 5), (72, 54), (69, 57), (5, 57), (2, 54), (2, 5)], 't', 1.5)
b.poly([(6, 6.4), (68, 6.4), (68, 45.6), (6, 45.6)], 'v', 1.1)
b.poly([(10, 9), (64, 9), (64, 43), (10, 43)], 'u', 1.3)
b.poly([(24, 48), (50, 48), (50, 51), (24, 51)], 'v', 1.0)
b.oval(58, 50, 2.2, 2.2, 'p', 1.0), b.oval(65, 50, 2.2, 2.2, 'v', 1.0)
for i in range(4):
    b.line([(8 + i * 3, 48.6), (8 + i * 3, 52)], 0.9)

# REUSE-IgnoreStart: the headers of the files it writes
out = ['// SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), Anne Jan Brouwer (these pixels)',
       '// SPDX-License-Identifier: CC-BY-4.0',
# REUSE-IgnoreEnd
       '//', "// badge.team's badger and snek on their hoverboard, from behind, after the logo.",
       '// Written by tools/space_art.py, where the shapes are. Two letters to a pixel:',
       '// they get turned, and a line must then stay whole. Only space.c includes this.',
       '//   f fur  s its shade  L its light  o a line  u dark  w white  y her skin  d its shade',
       '//   p board  q its side  l its stripes  a ribbon  t v the television  . nothing',
       '', '#pragma once', '', '#include <stdint.h>', '',
       'typedef struct {', '    int16_t     w, h, x, y;  // in letters; x, y: what it turns around',
       '    const char* letters;         // w times h', '} drawing_t;', '']
for p in parts:
    rows = p.rows()
    out.append(f'static const char {p.name}_letters[] =')
    out += [f'    "{r}"' for r in rows]
    out[-1] += ';'
    out += [f'static const drawing_t {p.name}_art = {{{p.w * 2}, {p.h * 2}, {p.px * 2}, {p.py * 2}, {p.name}_letters}};', '']
    if len(sys.argv) > 1:
        im = Image.new('RGB', (p.w * 2, p.h * 2))
        im.putdata([COLOUR[c] if c != '.' else (40, 16, 60) for r in rows for c in r])
        im.save(f'{sys.argv[1]}/{p.name}.png')
open(sys.path[0] + '/../src/space_art.h', 'w').write('\n'.join(out))
