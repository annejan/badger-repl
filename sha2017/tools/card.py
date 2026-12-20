#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""How fast is this ink? Reads a photo of the test card (the line `card`).

  tools/card.py PHOTO X0 Y0 X1 Y1 X2 Y2 X3 Y3

The numbers are the outer corners of the four black squares in the photo: top left,
top right, bottom right, bottom left. No flash, no reflections. Needs numpy and Pillow.
It prints the two numbers for part/flow.h. --linear: a picture of the simulator.
"""
import math
import sys

import numpy as np
from PIL import Image

W, H, PATCH, N = 296, 128, 12, 24


def main():
    args = [a for a in sys.argv[1:] if a != "--linear"]
    if len(args) != 9:
        sys.exit(__doc__)
    grey = np.asarray(Image.open(args[0]).convert("L")).astype(float) / 255
    if "--linear" not in sys.argv:  # a camera writes light with a curve
        grey = np.where(grey <= 0.04045, grey / 12.92, ((grey + 0.055) / 1.055) ** 2.4)
    to = np.array(list(map(float, args[1:]))).reshape(4, 2)
    rows, right = [], []  # the perspective from the card to the photo
    for (x, y), (u, v) in zip([(0, 0), (W, 0), (W, H), (0, H)], to):
        rows += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        right += [u, v]
    m = np.append(np.linalg.solve(np.array(rows), np.array(right)), 1).reshape(3, 3)

    def light(x0, y0, x1, y1):
        x, y = np.meshgrid(np.linspace(x0, x1, 12), np.linspace(y0, y1, 12))
        u, v, w = m @ np.stack([x.ravel(), y.ravel(), np.ones(x.size)])
        u, v = np.rint(u / w - 0.5).astype(int), np.rint(v / w - 0.5).astype(int)
        return float(np.median(grey[np.clip(v, 0, grey.shape[0] - 1), np.clip(u, 0, grey.shape[1] - 1)]))

    def row(y):  # each patch against the paper above and under it: the light is never even
        out = []
        for k in range(N):
            x = 4 + k * PATCH
            paper = (light(x + 3, y - 3, x + 9, y - 1) + light(x + 3, y + 33, x + 9, y + 35)) / 2
            out.append(light(x + 3, y + 6, x + 9, y + 26) / paper)
        return np.array(out)

    def fit(values, shape):  # a + b * shape(frames): the time where the rest is the smallest
        best = None
        for tau in np.arange(1, 40, 0.05):
            e = shape(tau)
            a = np.stack([np.ones(N), e], 1)
            c, *_ = np.linalg.lstsq(a, values, rcond=None)
            rest = float(np.sqrt(np.mean((a @ c - values) ** 2)))
            if best is None or rest < best[0]:
                best = (rest, tau)
        return best

    frames = np.arange(1, N + 1)
    black, white, ghost = row(12), row(48), row(84)
    for name, r in (("to black", black), ("to white", white), ("there and back", ghost)):
        print(f"{name:15}" + " ".join(f"{100 * v:3.0f}" for v in r))
    for name, r in (("BLACK", black), ("WHITE", white)):
        rest, tau = fit(r, lambda t: np.exp(-frames / t))
        print(f"#define INK_TAU_{name} {tau:.1f}f  // the curve is {100 * rest:.1f} % beside it")
    if black[-1] > 0.6 * white[-1]:
        print("The black is hardly darker than the paper: are the corners right?")
    print(f"worst ghost: {100 * (1 - ghost.min()):.0f} % darker than the paper, after {int(ghost.argmin()) + 1} frames")


main()
