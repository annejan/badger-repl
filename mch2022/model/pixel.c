// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "pixel.h"
#include <math.h>
#define TAU 6.28318530718

// ---- Tables, made once, on the PC
uint8_t tables[2][T][T];
int8_t  wave[2][256];
#define swirl tables[0]
#define kite  tables[1]
static void make_swirl(void) {
    static const struct { double x, y, s; } eye[] = {
        {.20, .22, 1}, {.70, .12, -1}, {.45, .62, 1}, {.93, .66, -1}};
    static double p[T + 1][T];
    for (int y = 0; y <= T; y++)
        for (int x = 0; x < T; x++) {
            double re = 1, im = 0, size = 0;
            for (int e = 0; e < 4; e++)
                for (int k = -3; k <= 3; k++) {  // sin(pi z) repeats in x by itself, in y by adding its copies
                    const double a = TAU / 2 * ((x + .5) / T - eye[e].x), b = TAU / 2 * ((y + .5) / T - eye[e].y + k);
                    const double r = sin(a) * cosh(b), i = cos(a) * sinh(b) * eye[e].s, l = hypot(r, i) + 1e-9;
                    const double q = re * r / l - im * i / l;
                    im = re * i / l + im * r / l, re = q;
                    size += (log(l) - fabs(b)) * 3.6;  // how tight the spiral is
                }
            p[y][x] = atan2(im, re) + size;
        }
    for (int x = 0; x < T; x++) {
        const double jump = remainder(p[T][x] - p[0][x], TAU);
        for (int y = 0; y < T; y++) swirl[y][x] = (uint8_t)(int)floor((p[y][x] - jump * y / T) / TAU * 256);
    }
}
static double near_line(double x, double y, const double* a, const double* b) {
    const double dx = b[0] - a[0], dy = b[1] - a[1];
    double       k  = ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy);
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    return hypot(x - a[0] - k * dx, y - a[1] - k * dy);
}
static void make_kite(void) {  // the one on the badge, with its five lights
    static const double at[5][2] = {{8, 30}, {60, 24}, {114, 76}, {38, 76}, {48, 49}};
    static const int    line[8][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 0}, {4, 1}, {4, 2}, {4, 3}};
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            int in = 0;
            for (int a = 0, b = 3; a < 4; b = a++)
                if ((at[a][1] > y) != (at[b][1] > y) && x < (at[b][0] - at[a][0]) * (y - at[a][1]) / (at[b][1] - at[a][1]) + at[a][0]) in ^= 1;
            int c = in;  // 1: cloth, 2: frame, 3 to 7: a light
            for (int l = 0; l < 8; l++)
                if (near_line(x, y, at[line[l][0]], at[line[l][1]]) < (l < 4 ? 1.7 : 1.2)) c = 2;
            for (int l = 0; l < 5; l++) {
                const double d = hypot(x - at[l][0], y - at[l][1]);
                if (d < 6) c = d < 4 ? 3 + l : 2;
            }
            kite[y][x] = (uint8_t)c;
        }
}
void make_tables(void) {
    make_swirl(), make_kite();
    for (int i = 0; i < 256; i++) {
        const int w = (int)lround(sin(i * TAU / 256) * 127);
        wave[0][i] = (int8_t)(w / 12), wave[1][i] = (int8_t)(w / 10);
    }
}

// ---- For each pixel
static uint16_t rgb(int red, int green, int blue) {
    return (uint16_t)((red >> 3) << 11 | (green >> 2) << 5 | blue >> 3);
}
static int get(const uint8_t* at, int bytes) {  // signed, the low byte first
    int v = (int8_t)at[bytes - 1];
    for (int i = bytes - 2; i >= 0; i--) v = v * 256 + at[i];
    return v;
}
uint16_t pixel(const uint8_t* packet, int x, int y) {
    const uint8_t *r = packet + KITE_REGS, *column = packet + x * 4;  // 36 bytes of registers: see kite_picture()
    // the kite: turned and swollen, without a multiplication: the hardware adds from pixel to pixel
    const int u = (get(r + 13, 3) + get(r + 5, 2) * x + get(r + 7, 2) * y) >> 8;
    const int v = (get(r + 16, 3) + get(r + 9, 2) * x + get(r + 11, 2) * y) >> 8;
    const int c = u >= 0 && v >= 0 && u < T && v < T ? kite[v][u] : 0;
    if (c >= 3) return (uint16_t)get(r + 19 + (c - 3) * 2, 2);
    if (c == 2) return rgb(236, 224, 244);
    if (c == 1) return (uint16_t)get(r + 29, 2);
    if (y >= column[0] && y <= column[1]) return rgb(232, 220, 240);
    if (y >= column[2] && y <= column[3]) return rgb(255, 80, 150);
    // the wind: three neighbours in the table, mixed; the waves bend it
    const int px = x + r[0] + wave[0][(y + r[3]) & 255], py = y + r[1] + wave[1][(x + r[4]) & 255];
    const int tx = px >> 1 & 127, ty = py >> 1 & 127;
    const int a = swirl[ty][tx];
    const int b = (int8_t)(swirl[ty][(tx + 1) & 127] - a), d = (int8_t)(swirl[(ty + 1) & 127][tx] - a);
    const int p = (a + ((b * (px & 1) + d * (py & 1)) >> 1) + r[2]) & 255;
    if (p < 62) {  // the ribbon of a curl: a bright edge, then hatched as in the engraving
        if (p < 22 || p > 56) return (uint16_t)(rgb(255, 214 + (p & 15), 0) | r[33]);
        if (p < 27) return rgb(60, 0, 66);
        return ((x + y * 2 + p) & 7) < 3 - (p > 42) ? rgb(255, 214, 90) : (uint16_t)get(r + 31, 2);
    }
    if (p > 82 && p < 88) return rgb(214, 160, 84);  // a thin line goes along
    if (p > 150 && p < 153) return rgb(150, 84, 110);
    return rgb(r[34] + y / 8, 0, r[35] + y / 4);  // the sky is lighter below
}
uint16_t test_card(int x, int y) {  // red to the right, green down, blue to the left, white in the top left corner
    return x < 16 && y < 16 ? 0xffff : (uint16_t)((x >> 3 & 31) << 11 | (y >> 2) << 5 | (~x >> 3 & 31));
}
