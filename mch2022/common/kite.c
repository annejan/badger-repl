// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "kite.h"
#include <math.h>
#include <string.h>

// One string from (x0, y0) to (x1, y1), as the first and last y of each column.
// Floats, and no sinf() per column: the sine turns on by a fixed step.
static void string(uint8_t* at, float x0, float y0, float x1, float y1, float sag, float t, float swing, int thick) {
    const float wide = x1 - x0, step = 9 / wide, cs = cosf(step), ss = sinf(step);
    float       s = sinf(-x0 * step - t), c = cosf(-x0 * step - t);
    for (int x = 0; x < KITE_W; x++, at += 4) {
        const float k = (x - x0) / wide, sine = s, cosine = c;
        s = sine * cs + cosine * ss, c = cosine * cs - sine * ss;
        at[0] = 255, at[1] = 0;  // nothing here
        if (k < 0 || k > 1) continue;
        const float y  = y0 + (y1 - y0) * k + sag * 4 * k * (1 - k) + swing * k * sine;
        const float dy = fabsf((y1 - y0) + sag * 4 * (1 - 2 * k) + swing * (sine + 9 * k * cosine)) / fabsf(wide);
        const int   h  = (int)(thick * (1 + dy * .6f));
        const int   a = (int)y - h / 2, b = a + h;
        if (b < 0 || a >= KITE_H) continue;
        at[0] = (uint8_t)(a < 0 ? 0 : a), at[1] = (uint8_t)(b > KITE_H - 1 ? KITE_H - 1 : b);
    }
}
static uint8_t* put(uint8_t* to, int value, int bytes) {  // the low byte first
    for (; bytes; bytes--, value >>= 8) *to++ = (uint8_t)value;
    return to;
}
static uint8_t* colour(uint8_t* to, int red, int green, int blue) {
    return put(to, (red >> 3) << 11 | (green >> 2) << 5 | blue >> 3, 2);
}
void kite_picture(kite_t* k, double t, double dt, uint8_t packet[KITE_PACKET]) {
    const double beat = k->beat, in = beat - floor(beat), kick = fmax(exp(-in * 5), k->gust);
    k->gone += (1.1 + 1.6 * kick + 5 * k->gust) * dt * 60;  // a gust on every beat
    k->gust *= exp(-dt * 2.5);
    const int    blow = (int)(k->gone * 1.3), hit = (int)(kick * 255);
    const double turn = .12 * sin(t * 1.1) + .10 * sin(t * 2.7) - .16 * kick, big = 1.02 + .10 * sin(t * .6) + .05 * kick;
    const double c = cos(turn) * big, s = sin(turn) * big;
    const int    kx = (int)(112 + 22 * sin(t * .8) - 5 * kick), ky = (int)(88 + 18 * sin(t * 1.25 + 1));
    const int    ux = (int)(cos(turn) / big * 256), uy = (int)(sin(turn) / big * 256), vx = -uy, vy = ux;
    uint8_t*     to = packet + KITE_REGS;
    to = put(to, (int)k->gone, 1);                         //  0: the sky goes by
    to = put(to, (int)(12 * sin(t * .35)), 1);             //  1
    to = put(to, blow / 2, 1);                             //  2: the spirals turn
    to = put(to, blow / 4, 1);                             //  3: the two waves
    to = put(to, blow / 3, 1);                             //  4
    to = put(to, ux, 2), to = put(to, uy, 2);              //  5: a step in the kite's picture to the right, and down
    to = put(to, vx, 2), to = put(to, vy, 2);              //  9
    to = put(to, 58 * 256 - ux * kx - uy * ky, 3);         // 13: where in it the screen's corner is
    to = put(to, 52 * 256 - vx * kx - vy * ky, 3);         // 16
    for (int l = 0; l < 5; l++) {                          // 19
        const int on = k->light[l] = (uint8_t)(255 * exp(-fmod(beat - l * .25 + 8, 2) * 2));
        to = colour(to, 120 + on / 2, 60 + on * 3 / 4, 150 + on / 3);
    }
    to = colour(to, 84 + hit / 6, 0, 104 + hit / 5);       // 29: the cloth
    to = colour(to, 120 + hit / 8, 40, 96);                // 31: between the hatches
    to = put(to, (90 + hit / 4) >> 3, 1);                  // 33: the blue of a curl's edge
    to = put(to, 40 + hit / 12, 1);                        // 34: the sky's red and blue, at the top: as dark as the board around it
    put(to, 46 + hit / 10, 1);                             // 35
    // From its lowest corner (114, 76) to the two, who are below the screen at the right; the tail from (38, 76).
    const float ax = (float)(kx + 56 * c - 24 * s), ay = (float)(ky + 56 * s + 24 * c);
    const float bx = (float)(kx - 20 * c - 24 * s), by = (float)(ky - 20 * s + 24 * c);
    const float wave = (float)fmod(t * 5, 6.28318530718);
    string(packet, ax, ay, 318, 250, (float)(24 - 16 * kick), wave, (float)(3 + 3 * kick), 2);
    string(packet + 2, bx, by, bx - 78, by + 60, 14, wave, 13, 4);
}
