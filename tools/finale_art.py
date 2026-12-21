#!/usr/bin/env python3
# SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), Anne Jan Brouwer (these drawings)
# SPDX-License-Identifier: CC-BY-4.0
#
# badge.team's logo as a picture that can move, for src/finale.c. Each shape is
# placed by hand here, in the logo's own units (567 x 425), and what moves is bent
# a bit for each pose before it is made of pixels. Written to src/finale_art.h.
# python3 tools/finale_art.py [a folder for PNGs to look at]

import sys
from math import cos, pi, sin
from PIL import Image, ImageDraw

SCALE = 0.62  # pixels to a unit
LEFT, TOP = 50, 22  # the unit that is pixel 0, 0
FINE = 8  # samples to a pixel, each way
COLOUR = [('.', None), ('f', 0xD4CEC5), ('s', 0xB4A3B0), ('o', 0x6A2A8C), ('m', 0x9C7CA4), ('t', 0xC4B790), ('v', 0x8C7A78), ('w', 0xFFFFFF),
          ('p', 0xF03C80), ('q', 0xA81E66), ('y', 0xFFC84A), ('d', 0xE09034), ('u', 0x3A3440), ('l', 0x4A1670), ('n', 0xB47A5C), ('F', 0xF1E9E4)]
KEYS = ''.join(c for c, _ in COLOUR)
MIXED = {'f': 'm', 's': 'm', 'F': 'm', 'y': 'n', 'd': 'n', 't': 'v', 'p': 'q'}  # a line that only half fills the pixel


def smooth(p, closed=False):  # through all points
    n, out = len(p), []
    for i in range(n if closed else n - 1):
        a, b, c, d = (p[(i + k) % n] if closed else p[max(0, min(n - 1, i + k))] for k in (-1, 0, 1, 2))
        for s in range(10):
            t = s / 10
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    if not closed:
        out.append(p[-1])
    return out


def join(*runs):  # smooth runs that meet in corners
    return [q for r in runs for q in smooth(r)]


def ease(a):
    a = max(0.0, min(1.0, a))
    return a * a * (3 - 2 * a)


def turned(p, at, degrees):
    a = degrees * pi / 180
    x, y = p[0] - at[0], p[1] - at[1]
    return at[0] + x * cos(a) - y * sin(a), at[1] + x * sin(a) + y * cos(a)


class Part:
    def __init__(self, name, box, bend=None):  # box in units: what it needs
        self.name, self.bend = name, bend
        self.x, self.y = int((box[0] - LEFT) * SCALE) - 1, int((box[1] - TOP) * SCALE) - 1
        self.w, self.h = int((box[2] - box[0]) * SCALE) + 4, int((box[3] - box[1]) * SCALE) + 4
        self.im = Image.new('L', (self.w * FINE, self.h * FINE), 0)
        self.d = ImageDraw.Draw(self.im)

    def at(self, pts):
        if self.bend:
            pts = [self.bend(p) for p in pts]
        return [(((x - LEFT) * SCALE - self.x) * FINE, ((y - TOP) * SCALE - self.y) * FINE) for x, y in pts]

    def fill(self, pts, c):
        self.d.polygon(self.at(pts), fill=KEYS.index(c))

    def blob(self, pts, c, line=0):
        self.fill(smooth(pts, True), c)
        if line:
            p = smooth(pts, True)
            self.ink(p + p[:1], line, raw=True)

    def ink(self, pts, w0=2.2, w1=None, c='o', raw=False):  # a brush: from as wide as w0 to as wide as w1
        pts = self.at(pts if raw else smooth(pts))
        w1 = w0 if w1 is None else w1
        k, n = SCALE * FINE / 2, len(pts)
        for i in range(n - 1):
            (x0, y0), (x1, y1) = pts[i], pts[i + 1]
            steps = max(1, int(max(abs(x1 - x0), abs(y1 - y0)) / 2))
            for s in range(steps + 1):
                t = s / steps
                r = (w0 + (w1 - w0) * (i + t) / (n - 1)) * k
                x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
                self.d.ellipse((x - r, y - r, x + r, y + r), fill=KEYS.index(c))

    def ticks(self, *strokes, w=2.0):  # hairs: thick, then thin
        for s in strokes:
            self.ink(s, w, 0.7)

    def oval(self, x, y, rx, ry, c=None, line=0, lean=0.0, k='o'):
        p = [(x + rx * cos(a * pi / 18) - ry * sin(a * pi / 18) * lean, y + ry * sin(a * pi / 18)) for a in range(37)]
        if c:
            self.fill(p, c)
        if line:
            self.ink(p, line, raw=True, c=k)

    def rows(self):
        out, px = [], self.im.load()
        for j in range(self.h):
            row = ''
            for i in range(self.w):
                n = {}
                for v in range(FINE):
                    for u in range(FINE):
                        c = KEYS[px[i * FINE + u, j * FINE + v]]
                        n[c] = n.get(c, 0) + 1
                all_ = FINE * FINE
                line = n.get('o', 0) / all_
                rest = {c: k for c, k in n.items() if c != 'o'}
                most = max(rest, key=rest.get) if rest else 'o'
                if line > 0.5 or (line > 0.36 and most == '.'):
                    c = 'o'
                elif line > 0.24 and most in MIXED:
                    c = MIXED[most]
                else:
                    c = most if rest[most] + n.get('o', 0) * 0.5 > all_ * 0.4 else max(n, key=n.get)
                row += c
            out.append(row)
        return out


# ---- The badger. His body breathes: more above, nothing at the hips
def breath(a, still=lambda p: 1):
    return lambda p: (p[0] + (p[0] - 195) * 0.006 * a * still(p) * ease((290 - p[1]) / 90), p[1] - a * ease((285 - p[1]) / 130) * still(p))


A, U, V = (225, 46), (0.637, 0.771), (-0.771, 0.637)  # his computer: along its long side, and across


def on(a, b):
    return A[0] + a * U[0] + b * V[0], A[1] + a * U[1] + b * V[1]


def computer(p):
    case = [on(0, 0), on(149, 0), on(149, 74), on(0, 74)]
    p.fill(case, 't')
    p.fill([on(142, 0), on(149, 0), on(149, 74), on(142, 74)], 'v')
    p.ink([on(142, 3), on(142, 74)], 2.2, raw=True)
    p.ink([on(6, 23), on(141, 23)], 2.6, raw=True)
    for b in (5.5, 10, 14.5, 18.5):  # the ribs of its lid
        p.ink([on(50, b), on(109, b)], 1.5, raw=True)
    p.blob([on(9, 7), on(40, 6), on(46, 10), on(46, 16), on(40, 19), on(9, 19)], 'F', 1.8)
    p.blob([on(116, 6), on(138, 5), on(138, 18), on(116, 18), on(112, 12)], 'v', 1.6)
    p.oval(*on(120, 12), 2, 2, 'p')
    for row in range(4):
        for col in range(6):
            a, b = 41 + col * 13 + row * 3, 27 + row * 11.6
            if a > 111:
                continue
            p.fill([on(a + 1, b + 1.6), on(a + 11.4, b + 1.6), on(a + 11.4, b + 10.4), on(a + 1, b + 10.4)], 'v')
            p.fill([on(a, b), on(a + 10, b), on(a + 10, b + 8.6), on(a, b + 8.6)], 'F' if (row * 4 + col * 3) % 11 else 'p')
    p.ink([on(123, 24), on(138, 24), on(138, 58), on(123, 58), on(123, 24)], 1.4, raw=True)
    for i in range(4):
        p.fill([on(125, 26 + i * 8), on(136, 26 + i * 8), on(136, 32 + i * 8), on(125, 32 + i * 8)], 'F')
    p.ink(case + case[:1], 3.2, raw=True)


def body(p):
    # the elbow behind the computer
    p.blob([(258, 200), (280, 178), (296, 178), (295, 194), (291, 205), (299, 211), (288, 222), (272, 226)], 'f')
    p.ink([(295.5, 180), (295, 194), (290, 206), (298, 211), (288, 219), (275, 224)], 3.2, 3.4)
    p.fill(smooth([(150, 121), (128, 144), (118, 162), (114, 182), (106, 198), (105, 215), (103, 240), (108, 300), (180, 308), (222, 303), (230, 307), (240, 307.5), (250, 301), (268, 295), (290, 297), (310, 280), (300, 240), (276, 224), (262, 208), (250, 172), (240, 140), (200, 128)], True), 'f')
    p.blob([(160, 128), (190, 146), (232, 152), (240, 160), (226, 172), (196, 160), (170, 146)], 's')  # what his head keeps from the light
    p.blob([(221, 250), (236, 284), (268, 284), (266, 294), (240, 307), (221, 303)], 's')
    p.ink([(150, 122), (138, 133), (127, 145), (121, 154), (118, 166), (115, 180), (110, 190), (107, 199), (106, 210)], 3.4, 4.4)
    p.ticks([(122, 152), (129, 149)], [(118, 172), (126, 161)], [(113, 188), (121, 179)], [(107, 205), (118, 193)], w=3.6)
    p.ink([(221, 302.5), (229, 307), (240, 307.5), (249, 302), (258, 298), (270, 295.5), (284, 298)], 2.8)
    p.ticks([(172, 150), (181, 153), (184, 160), (191, 168), (188, 172), (192, 177)], [(163, 147), (168, 155)], [(192, 168), (199, 171), (201, 176)], [(187, 160), (181, 155)], w=2.4)
    p.ticks([(240, 155), (236, 162), (231, 162)], [(241, 170), (237, 174), (232, 176)], [(197, 181), (200, 188)], [(203, 184), (205, 192)], w=2.2)
    p.ink([(203, 202), (214, 197), (227, 195), (235, 194), (239, 189)], 1.4, 2.0)
    p.ink([(231, 200), (245, 202), (258, 207), (270, 220), (279, 228), (283, 235)], 3.0, 2.0)
    p.ink([(277, 237), (279, 245), (275, 253), (266, 260)], 2.2, 1.0)
    p.ticks([(249, 289), (253, 283)], [(257, 287), (260, 282)], [(240, 289), (250, 289)], [(240, 303), (247, 295)], [(247, 301), (253, 294)], w=1.8)
    computer(p)
    # and the fingers that hold it
    p.blob([(268, 99), (275, 97), (283, 98), (289, 104), (293, 114), (295, 129), (287, 118), (279, 111), (272, 108)], 'f')
    p.ink([(270, 100), (275, 97.5), (283, 98.5), (289, 105), (292.5, 114), (294.5, 129)], 2.6, 3.2)
    p.ink([(270, 102), (274, 109), (281, 112), (287, 119)], 2.6, 1.6), p.ink([(275, 104), (283, 102), (285, 107), (281, 112)], 1.8)


def tail(p):
    shape = join([(112, 313), (93, 311), (82, 305), (73, 296), (66, 285), (58, 270), (54, 255), (53.5, 242), (55, 228), (59, 212), (64, 200), (71, 192), (78, 187)],
                 [(78, 187), (75, 198), (74.5, 208)], [(74.5, 208), (77, 202)], [(77, 202), (80, 211), (88, 218), (95, 228), (104, 237), (112, 242)])
    p.fill(shape + [(116, 242), (116, 313)], 'f')
    p.fill(smooth([(116, 240), (104, 240), (96, 252), (90, 275), (76, 296), (90, 309), (116, 312)], True), 's')
    p.ink(shape, 3.2, raw=True)
    p.ink([(77, 190), (73, 206), (72, 220), (74, 233)], 2.2, 1)
    p.ticks([(80, 224), (84, 240)], [(88, 222), (91, 232)], [(68, 226), (67, 238)], [(87, 250), (93, 262), (100, 268)], [(62, 258), (66, 268)], [(96, 274), (104, 284)], w=2.2)


def stand(p):  # the leg that he stands on
    shape = [(284, 286), (290, 268), (300, 252), (311, 241), (318, 235.5), (326, 243), (332, 257), (334, 268), (329, 279), (320, 286)]
    foot = [(320, 286), (331, 291), (343, 294), (351, 300), (358, 306), (356, 311), (349, 314), (335, 313.5), (318, 309.5), (302, 305.5), (288, 303), (279, 299)]
    p.fill(smooth(shape) + smooth(foot) + [(270, 293), (268, 287)], 'f')
    p.blob([(322, 250), (333, 266), (326, 280), (318, 287), (306, 290), (314, 272)], 's'), p.blob([(290, 300), (318, 302), (346, 309), (340, 313), (318, 309), (296, 304)], 's')
    p.ink(shape[4:], 3.2), p.ink(foot, 2.8, 3.4)
    p.ink([(268, 288), (276, 285), (284, 284)], 2.2), p.ink([(268, 288), (270, 294), (279, 299)], 2.2)
    p.ink([(336, 300), (345, 301), (349, 311)], 2.4), p.ink([(341, 297), (349, 298)], 2)
    p.ticks([(309, 269), (305, 275), (298, 277)], w=1.8)


def leg(p):  # and the one that he taps the time with
    top = join([(272, 226), (284, 221), (298, 211), (309, 202), (320, 194)], [(320, 194), (327, 195), (332, 191), (336, 188)], [(336, 188), (341, 193), (347, 196), (352, 203), (353, 211), (350, 218), (344, 224), (338, 225.5), (331, 222)])
    low = smooth([(331, 222), (326, 226), (319, 233), (309, 242), (299, 253), (291, 266), (286, 277), (283, 285)])
    p.fill(top + low + [(262, 284), (250, 250), (256, 222)], 'f')
    p.blob([(345, 206), (350, 216), (338, 224), (328, 222), (312, 236), (296, 252), (286, 270), (284, 258), (300, 238), (322, 218), (338, 216)], 's')
    p.ink(top, 3.2, raw=True), p.ink(low, 2.8, raw=True)
    p.ink([(322, 199), (332, 198), (336, 191)], 2.0), p.ink([(329, 208), (341, 206), (349, 214)], 2.4, 2.6)


def arm(p):
    top = smooth([(119, 221), (126, 211), (134, 203.5), (150, 201), (173, 199), (186, 205), (200, 212), (208, 217), (213.5, 218), (215, 224), (214, 231), (209, 235)])
    low = smooth([(209, 235), (207, 239), (198, 238.5), (190, 238), (181, 234), (176, 230.5), (169, 233), (158, 238), (148, 244), (139, 250), (130, 252), (118, 251), (109, 249), (104, 252)])
    side = smooth([(104, 252), (102.5, 240), (104, 228), (106.5, 216), (106, 206)])
    p.fill(top + low + side + [(110, 196)], 'f')
    p.blob([(106, 246), (124, 238), (150, 232), (172, 222), (190, 228), (206, 234), (196, 238), (180, 233), (168, 232), (150, 242), (132, 250), (114, 249)], 's')
    p.ink(top, 2.4, raw=True), p.ink(low, 2.8, raw=True), p.ink(side, 3.2, raw=True)
    p.ink([(189, 226.5), (194, 228), (197, 233), (196.5, 238)], 2), p.ink([(197, 221), (204, 222.5), (207, 229), (208, 237)], 2.2)
    p.ticks([(107, 250), (113, 244)], [(150, 238), (154, 231)], [(130, 250), (138, 246)], [(125, 198), (134, 201)], [(140, 194), (147, 200)], [(161, 227), (163, 222)], w=2.2)
    p.ink([(184, 187), (191, 193), (193, 202), (196, 209)], 1.6, 3.0)


def head(p):
    skull = join([(140, 83), (136, 70), (135.5, 56), (138, 48), (143, 43)], [(143, 43), (150, 48), (156, 51.5), (161, 55)], [(161, 55), (166, 51), (173, 48), (180, 45)],
                 [(180, 45), (181, 36), (183, 28)], [(183, 28), (195, 34), (205, 41), (210, 50), (213, 56)], [(213, 56), (220, 59), (225, 63), (229, 71), (234, 84)],
                 [(234, 84), (240, 100), (239, 118), (239.5, 130), (238.5, 142), (236, 149), (230, 153), (222, 153), (210, 151.5), (200, 149), (192, 146), (183, 144), (176, 139), (170, 133), (163, 128), (150, 122)],
                 [(150, 122), (151, 117), (145, 113)], [(145, 113), (147, 108), (143, 100)], [(143, 100), (144, 93), (139, 85)])
    p.fill(skull, 'f')
    p.fill(join([(150, 122), (163, 119), (180, 131), (200, 138), (218, 144), (239, 132)], [(238.5, 142), (236, 149), (230, 153), (210, 151.5), (192, 146), (176, 139), (163, 128)]), 's')
    p.blob([(143, 48), (155, 56), (168, 62), (175, 74), (163, 70), (146, 70), (139, 60)], 's'), p.blob([(184, 34), (196, 41), (206, 49), (209, 58), (198, 47), (184, 45)], 's')
    p.ink(skull + skull[:1], 2.8, raw=True)
    p.ink([(162, 54), (171, 58), (176, 65), (178, 74)], 3, 2.6), p.ink([(163, 57), (170, 65)], 2.4, 1)
    p.ink([(183, 47), (195, 45), (206, 50), (211, 58), (210, 65)], 2.6, 2.2)
    p.ticks([(190, 46), (192, 50)], [(197, 46), (200, 53)], [(174, 50), (172, 47)], [(221, 70), (223, 75)], w=2)
    p.ticks([(146, 113), (151, 114), (157, 112)], [(147, 117), (152, 117), (157, 119)], [(141, 88), (145, 92)], [(144, 99), (152, 97)], w=2.2)
    p.ink([(141, 84), (160, 90), (181, 101)], 3.4, 3)
    p.ticks([(174, 92), (183, 95)], [(165, 88), (174, 91)], w=1.8)
    for lens in ([(180, 101), (186, 93), (195, 90), (208, 90), (212.5, 96), (212, 107), (208, 116), (199, 123), (190, 124.5), (183, 122), (180.5, 112)],
                 [(219, 89), (226, 86.5), (238, 86), (244, 91), (248, 102), (248, 111), (244, 117), (237, 118.5), (229, 114), (222, 102)]):
        p.blob(lens, 'l', 3)
    p.ink([(208, 92), (213, 89), (219, 91)], 3)
    p.blob([(185, 101), (190, 96), (196, 95), (195, 100), (190, 105), (186, 105)], 'w'), p.blob([(224, 93), (230, 90), (234, 91), (232, 96), (228, 99), (225, 97)], 'w')
    p.ink([(201, 120), (205, 116), (207.5, 112)], 1.4, 1.8, 'w'), p.ink([(241, 115), (245, 111)], 2.4, 1.6, 'w'), p.ink([(183, 111), (185, 119)], 1.6, 1.4, 'w')
    p.fill(smooth([(222, 144), (230, 140), (235.5, 138.5), (235.5, 144), (232, 149.5), (226, 148)], True), 'o')
    p.fill(smooth([(225, 143.8), (231, 141.5), (233.5, 141), (232, 144), (227, 145.5)], True), 'w')
    p.ticks([(233, 119), (232, 127)], [(201, 124), (207, 125)], [(204, 128), (208, 127)], w=1.8)


def tv(p):
    p.fill([(114, 328), (216, 328), (212, 337), (118, 337)], 'v'), p.ink([(114, 329), (118, 336.5), (212, 336.5), (216, 329)], 2, raw=True)
    case = [(109, 232), (220, 232), (220, 316), (218, 329), (111, 329), (109, 316)]
    p.fill(case, 't')
    p.fill([(211, 240), (218, 234), (218, 314), (211, 309)], 'v'), p.fill([(111, 309), (211, 309), (218, 315), (111, 315)], 'v')
    p.ink(case + case[:1], 3, raw=True)
    p.ink([(114, 239), (216, 239), (216, 313.5), (114, 313.5), (114, 239)], 1.8, raw=True)
    p.fill([(119, 241), (210, 241), (210, 309.5), (119, 309.5)], 'o')
    p.ink([(110, 316.5), (219, 316.5)], 1.8, raw=True)
    p.fill([(112, 318), (200, 318), (200, 321.5), (112, 321.5)], 'F'), p.ink([(112, 322.5), (200, 322.5)], 1.4, raw=True)
    for x in (128, 133, 138, 143):
        p.ink([(x, 325), (x, 327.5)], 1.6, raw=True)
    p.ink([(201, 317), (201, 329)], 1.8, raw=True)
    p.oval(206, 323, 2.4, 2.4, 'p', 1.2), p.oval(213.5, 323, 2.4, 2.4, 'F', 1.2)


# ---- The snek and her board. Her neck and her tongue are made in src/finale.c
def digits(p, places):  # as in the logo: rings and strokes
    for c, x, y, lean in places:
        if c == '0':
            p.oval(x, y, 2.5, 4.6, None, 1.7, lean)
        else:
            p.ink([(x + lean * 4.6, y - 4.6), (x - lean * 4.6, y + 4.6)], 2, raw=True)


def board(p):
    shape = [(320, 238), (340, 241), (370, 247), (420, 254), (470, 261), (486, 265), (494, 274), (498, 289), (494, 303), (485, 313), (475, 317.5), (464, 318.5), (440, 315), (400, 309), (350, 301), (322, 297)]
    p.blob(shape, 'p')
    p.fill(smooth([(350, 292), (400, 301), (440, 307), (466, 310), (480, 304), (492, 284), (497, 290), (493, 304), (484, 313), (464, 318), (440, 315), (400, 309), (350, 301)], True), 'q')
    for x in (343, 349.5):
        p.ink([(x, 242), (x + 22, 298)], 2.4, raw=True)
    p.ink([(341, 296), (330, 263)], 2.4, raw=True)
    p.ink([(472, 270), (482, 273), (488, 284), (486, 296), (478, 306), (466, 310.5), (440, 307), (420, 304)], 2.4)
    for a, b in (((461, 294), (477, 308)), ((467, 291), (483, 302)), ((432, 294), (420, 305)), ((440, 294), (430, 306))):
        p.ink([a, b], 2.2, raw=True)
    p.ink([(476, 281), (487, 283)], 2, raw=True), p.ink([(475, 285), (487, 287)], 2, raw=True)
    p.ink(smooth(shape, True), 3.4, raw=True)


def coil(p):
    ring = [(358, 275), (360, 262), (369, 250), (390, 243), (420, 237), (448, 240), (462, 248), (472, 260), (474.5, 274), (469, 287), (458, 295), (445, 295.5), (430, 297), (410, 301.5), (390, 301.5), (372, 296), (362, 287)]
    p.blob(ring, 'y')
    p.fill(smooth([(361, 284), (380, 293), (408, 296), (434, 290), (456, 289), (470, 276), (473, 276), (468, 287), (458, 294.5), (445, 295), (430, 296.5), (410, 301), (390, 301), (372, 295.5)], True), 'd')
    p.blob([(451, 263), (458, 270), (459, 279), (453, 285), (443, 286), (446, 276)], 'p', 2.2)
    p.ink(smooth(ring, True), 3.2, raw=True)
    digits(p, [('1', 364, 263, 1.0), ('0', 366, 275, 0.5), ('0', 381, 288, -0.2), ('0', 392, 290, 0), ('1', 400, 290, -0.15), ('0', 408, 290, 0), ('1', 416, 287.5, -0.3),
               ('0', 457, 255, 0.7), ('0', 463, 266, 0.5), ('1', 468, 275, 1.4), ('0', 461, 283, 0.3), ('1', 450, 290.5, 0)])


def tape(p):  # her player, with a handle
    p.ink([(370, 249), (386, 241), (396, 237), (407, 240), (421, 238)], 6.4, 5, 'm'), p.ink([(372, 248), (386, 241.5), (396, 237.5), (407, 240), (420, 238.5)], 3, 2.4, 'u')
    p.oval(401, 234, 6, 5.6, 'u', 2.2, k='m'), p.oval(401, 234, 2, 2, 'l')
    case = [(367, 250), (422, 239), (426, 262), (421, 271), (409, 280), (372, 285)]
    p.fill(case, 'u'), p.fill([(372, 280), (410, 274), (423, 264), (425, 264), (421, 271), (409, 280), (372, 285)], 'o')
    p.ink(case + case[:1], 2.8, raw=True)
    p.fill([(377.5, 260.5), (414, 253.5), (417, 267), (380, 274)], 'l'), p.ink([(377.5, 260.5), (414, 253.5), (417, 267), (380, 274), (377.5, 260.5)], 1.5, raw=True, c='m')
    for x, y in ((387, 266.5), (409, 262)):
        p.oval(x, y, 5, 5, 'w'), p.oval(x, y, 3.4, 3.4, 'o')
    for x, y in ((381, 250), (387, 249), (395, 248), (402, 246)):
        p.oval(x, y, 1.2, 1.2, 'p' if x == 381 else 'm')


def hook(p):  # the end of her tail turns the reel
    out = [(410, 258.5), (419, 259), (427, 263.5), (433, 272), (438, 281), (444, 288)]
    back = [(434, 293), (428, 283), (424, 273), (418, 266), (410, 264)]
    p.fill(smooth(out) + smooth(back), 'y')
    p.ink(out, 2.4, 2.6), p.ink(back, 2.6, 2.4), p.ink([(410, 264), (408, 261), (410, 258.5)], 2)
    digits(p, [('0', 428.5, 274, -0.3)])


CAP = [(387, 190), (396, 186), (400, 184), (412, 184), (418, 189), (421.5, 198)]


def shades(p):
    p.blob([(385, 188.5), (395, 187.5), (410, 187), (417, 189), (417.5, 199), (414.5, 205.5), (408, 206.5), (401, 202), (396, 200), (389, 203), (386, 200), (384.5, 194)], 'l', 2.6)
    p.fill(smooth([(391, 190), (398, 189), (405, 190), (399, 192), (397, 197), (393, 197)], True), 'w'), p.ink([(409, 205), (414, 204), (416, 200)], 1.6, c='w')
    p.ink([(416, 190), (424, 196)], 3)
    for loop in ([(423, 194), (420, 187), (424, 184), (427, 189)], [(424, 195), (430, 192), (434, 194), (429, 198)], [(424, 196), (430, 200), (430, 204), (425, 201)]):
        p.blob(loop, 'p', 1.5)


def snek(p):
    shape = CAP + [(420, 208), (414, 217), (405, 224), (399, 221.5), (393, 218.5), (388.5, 219), (384, 211), (389, 204)]
    p.blob(shape, 'y'), p.blob([(420, 205), (414, 216), (405, 223.5), (396, 219.5), (388, 218.5), (398, 215), (410, 212)], 'd'), p.ink(smooth(shape, True), 2.8, raw=True)
    for x, y in ((390, 214.5), (395, 212.5), (400, 214)):
        p.oval(x, y, 1.1, 1.1, 'o')
    shades(p)


def bite(p):  # the same, with her mouth wide open
    jaw = [(420, 204), (417, 218), (408, 228), (397, 232), (388, 230), (387, 225.5), (396, 223), (404, 215)]
    p.blob([(398, 205), (412, 206), (414, 220), (402, 226), (396, 224)], 'q'), p.ink([(409, 217), (398, 222), (390, 221)], 3, 2, 'p')
    p.blob(jaw, 'd', 2.6)
    shape = CAP + [(420, 207), (411, 212), (401, 211), (392, 211), (383.5, 208), (383, 202), (389, 199)]
    p.blob(shape, 'y'), p.ink(smooth(shape, True), 2.8, raw=True)
    p.fill([(387, 210), (391, 210.5), (389, 215.5)], 'w'), p.oval(387.5, 205.5, 1.1, 1.1, 'o')
    shades(p)


# ---- The letters, with a brush
LETTERS = {
    'B': ([(71, 360), (76, 357), (88, 355), (100, 354), (107, 355), (111, 358), (112.5, 364), (110, 369), (105, 375), (110, 379), (114, 384), (115, 391), (110, 397), (100, 400), (90, 401), (82, 400), (77, 400), (76, 393), (78, 385), (80, 375), (81, 369), (76, 369), (71, 365)],
          [(88, 366), (94, 363.5), (100, 363), (96, 367), (91, 370)], [(89, 391), (91, 384), (97, 381.5), (104, 381), (105, 385), (100, 388), (94, 390)]),
    'A': ([(116, 394), (119, 400), (124, 400), (128, 393), (131, 386.5), (135, 390), (143, 390.5), (145, 393), (142.5, 395), (146, 400), (151, 400.5), (155, 397), (157, 388), (159, 381), (154, 376), (152, 365), (150, 357), (147, 355), (142, 354.5), (136, 361), (131, 363), (126, 372), (121, 383)],
          [(134, 380.5), (138, 375), (141, 371), (142.5, 378), (141, 380.5)]),
    'D': ([(168, 354), (176, 355), (188, 361), (196, 368), (200, 377), (198, 385), (190, 392), (180, 397), (171, 400), (165, 399), (164, 393), (166, 384), (168, 375), (169, 368), (167, 362)],
          [(175, 366), (184, 369), (190, 375), (191, 379), (186, 383), (175, 387), (176, 376)]),
    'G': ([(233, 354), (238, 355), (240, 360), (237, 364), (229, 369), (221, 376), (214, 384), (211, 389), (218, 389.5), (228, 387.5), (235, 385), (233, 381), (235, 375), (240, 373), (246, 377), (253, 383), (252, 389), (245, 393), (232, 397), (218, 400), (209, 399), (203, 393), (201, 385), (204, 376), (210, 367), (220, 360)],),
    'E': ([(256, 362), (260, 359), (270, 356), (285, 354.5), (292, 356), (293, 360), (289, 364), (280, 367), (270, 369), (270, 371.5), (282, 371), (288, 373), (289, 378), (284, 381.5), (275, 383), (268, 384), (264, 389), (275, 389), (286, 388), (290, 391), (287, 395), (278, 398.5), (265, 400.5), (257, 399), (253, 393), (254, 386), (258, 379), (259, 371), (256, 366)],),
    'dot': ([(291, 392), (297, 391), (302, 393), (301, 398), (297, 401.5), (292, 400), (290.5, 396)],),
    'T': ([(308, 357.5), (320, 357), (332, 355), (345, 354), (354, 354), (356, 357), (352, 362), (345, 364), (336, 366), (332, 372), (328, 382), (326, 392), (328, 396), (327, 400), (322, 401), (318, 397), (316, 390), (318, 381), (322, 372), (324, 367.5), (312, 367.5), (308, 363)],),
    'M': ([(434, 395), (435, 386), (439, 374), (444, 363), (450, 355), (455, 354), (458, 358), (461, 366), (463, 371), (468, 371), (475, 365), (481, 359), (480, 356), (485, 355), (490, 356), (493, 361), (493, 370), (489, 380), (487, 392), (485, 399), (481, 400), (478, 396), (479, 387), (480, 377), (473, 382), (464, 386), (457, 385), (452, 380), (450, 380), (446, 388), (443, 397), (440, 401), (436, 400)],),
}


def letter(p, which):
    mask = p.im
    for dx, dy, c in ((6.5, 1.5, 'o'), (0, 0, 'y')):
        im = Image.new('L', mask.size, 0)
        p.im, p.d = im, ImageDraw.Draw(im)
        for i, shape in enumerate(LETTERS[which]):
            p.fill(smooth([(x + dx, y + dy) for x, y in shape], True), '.' if i else c)
        if c == 'y' and which != 'dot':  # darker at the foot, as if painted
            low = Image.new('L', mask.size, 0)
            ImageDraw.Draw(low).rectangle((0, int(mask.size[1] * 0.8), mask.size[0], mask.size[1]), fill=255)
            im.paste(KEYS.index('d'), (0, 0), Image.composite(im.point(lambda v: 255 if v else 0), low.point(lambda v: 0), low))
        mask.paste(im, (0, 0), im.point(lambda v: 255 if v else 0))
    p.im = mask


parts = []


def make(name, box, draw, *bends, **more):
    poses = []
    for b in bends or (None,):
        p = Part(name, box, b)
        draw(p, **more)
        poses.append(p)
    parts.append((name, poses))


AMPS = (0, 0.8, 1.6, 2.4, 3.2)
make('tail', (44, 180, 118, 317), tail, *[(lambda a: lambda p: turned(p, (112, 300), a * ease((300 - p[1]) / 130)))(a) for a in (-7, -3.5, 0, 3.5, 7, 10)])
make('body', (100, 40, 324, 312), body, *[breath(a) for a in AMPS])
make('arm', (98, 182, 220, 256), arm, *[breath(a, lambda p: ease((238 - p[1]) / 50) * ease((214 - p[0]) / 60)) for a in AMPS])
make('stand', (264, 230, 362, 318), stand)
make('leg', (246, 160, 360, 290), leg, *[(lambda a: lambda p: turned(p, (296, 222), a * ease((p[0] - 290) / 36)))(a) for a in (0, -4, -8, -12, -16)])
make('head', (128, 20, 258, 162), head, *[(lambda a: lambda p: turned(p, (178, 142), a))(a) for a in (-5, -2.5, 0, 2.5, 5, 7.5)])
make('tv', (106, 228, 224, 340), tv)
make('board', (314, 234, 503, 322), board)
make('coil', (354, 232, 479, 306), coil)
make('tape', (364, 226, 430, 289), tape)
make('hook', (402, 252, 450, 298), hook, *[(lambda a: lambda p: (p[0], p[1] + a * ease((436 - p[0]) / 26)))(a) for a in (-2, 0, 2)])
make('snek', (378, 178, 438, 228), snek)
make('bite', (378, 178, 438, 236), bite)
for name in LETTERS:
    xs = [x for x, _ in LETTERS[name][0]]
    make('letter_' + name, (min(xs) - 2, 352, max(xs) + 9, 404), letter, which=name)

# REUSE-IgnoreStart: the headers of the files it writes
out = ['// SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), Anne Jan Brouwer (these pixels)',
       '// SPDX-License-Identifier: CC-BY-4.0',
# REUSE-IgnoreEnd
       '//', "// badge.team's logo in parts: the badger with his computer and his television, the",
       '// snek on her hoverboard, the letters. Written by tools/finale_art.py, where the',
       '// shapes are. Only finale.c includes this.',
       '// A byte is a run of pixels: its length less one in the high half, its colour below',
       '', '#pragma once', '', '#include <stdint.h>', '',
       'enum { ' + ', '.join(f'INK_{n}' for n in ('NONE', 'FUR', 'SHADE', 'LINE', 'SOFT', 'CASE', 'CASE2', 'WHITE', 'PINK', 'PINK2', 'YELLOW', 'YELLOW2', 'DARK', 'LENS', 'SKIN', 'LIGHT')) + ', INKS };',
       'static const uint32_t ink_rgb[INKS] = {' + ', '.join(f'0x{v or 0:06X}' for _, v in COLOUR) + '};', '',
       'typedef struct {', '    int16_t         x, y, w, h;  // where it lies in the picture', '    const uint16_t* row;         // where each row starts, and the end', '    const uint8_t*  runs;', '} pose_t;', '']
total = 0
for name, poses in parts:
    table = []
    for k, p in enumerate(poses):
        rows = p.rows()
        used = [i for i, r in enumerate(rows) if r.strip('.')]
        cut = min(len(r) - len(r.lstrip('.')) for r in rows), max(len(r.rstrip('.')) for r in rows)
        rows = [r[cut[0]:cut[1]] for r in rows[used[0]:used[-1] + 1]]
        runs, starts = [], []
        for r in rows:
            starts.append(len(runs))
            r, i = r.rstrip('.'), 0
            while i < len(r):
                n = 1
                while n < 16 and i + n < len(r) and r[i + n] == r[i]:
                    n += 1
                runs.append((n - 1) << 4 | KEYS.index(r[i]))
                i += n
        starts.append(len(runs))
        total += len(runs) + 2 * len(starts)
        tag = f'{name}_{k}'
        for kind, what, values in (('uint16_t', 'row', starts), ('uint8_t', 'runs', runs)):
            out.append(f'static const {kind} {tag}_{what}[] = {{')
            out += ['    ' + ' '.join(f'{v},' for v in values[i:i + 32]) for i in range(0, len(values), 32)] + ['};']
        table.append(f'{{{p.x + cut[0]}, {p.y + used[0]}, {cut[1] - cut[0]}, {len(rows)}, {tag}_row, {tag}_runs}}')
        if len(sys.argv) > 1:
            im = Image.new('RGB', (cut[1] - cut[0], len(rows)))
            im.putdata([((COLOUR[KEYS.index(c)][1] >> 16, COLOUR[KEYS.index(c)][1] >> 8 & 255, COLOUR[KEYS.index(c)][1] & 255) if c != '.' else (26, 12, 44)) for r in rows for c in r.ljust(cut[1] - cut[0], '.')])
            im.save(f'{sys.argv[1]}/{tag}.png')
    out.append(f'static const pose_t {name}_art[{len(poses)}] = {{' + ', '.join(table) + '};')
    out.append('')
open(sys.path[0] + '/../src/finale_art.h', 'w').write('\n'.join(out))
print(total, 'bytes')
