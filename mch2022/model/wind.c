// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The kite of the MCH2022 badge in golden wind: the model for the FPGA.
// pixel() is what the hardware must do, bit for bit: integers, no picture
// memory, at most 4 reads from each table. The tables are made once, on the PC.
//   wind SECONDS > raw rgb565 320x240, 60 a second
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define W   320
#define H   240
#define T   128  // the tables' side
#define TAU 6.28318530718

// ---- Tables
static uint8_t swirl[T][T];  // 16 KB: the turn of a spiral, 256 is once around
static uint8_t kite[T][T];   // 2 bits are enough for the kite, 3 with its lights
static int8_t  wave[256];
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

// ---- What the ESP32 sends for each picture
static struct {
    int      turn, sx, sy;       // the wind: the spirals turn, the sky goes by
    int      ux, uy, vx, vy;     // the kite: one step to the right and down, 8.8
    int      kx, ky;             // its middle
    int      light[5], kick;     // 0 to 255
    uint8_t  y0[W], y1[W];       // the line, for each column
    uint8_t  t0[W], t1[W];       // and the tail
} r;

// ---- For each pixel
static uint16_t rgb(int red, int green, int blue) {
    return (uint16_t)((red >> 3) << 11 | (green >> 2) << 5 | blue >> 3);
}
static uint16_t pixel(int x, int y) {
    // the kite: turned and swollen, without a multiplication (the hardware adds from pixel to pixel)
    const int u = (r.ux * (x - r.kx) + r.uy * (y - r.ky)) / 256 + 58, v = (r.vx * (x - r.kx) + r.vy * (y - r.ky)) / 256 + 52;
    const int c = u >= 0 && v >= 0 && u < T && v < T ? kite[v][u] : 0;
    if (c >= 3) return rgb(120 + r.light[c - 3] / 2, 60 + r.light[c - 3] * 3 / 4, 150 + r.light[c - 3] / 3);
    if (c == 2) return rgb(236, 224, 244);
    if (c == 0 && y >= r.y0[x] && y <= r.y1[x]) return rgb(232, 220, 240);
    if (c == 0 && y >= r.t0[x] && y <= r.t1[x]) return rgb(255, 80, 150);
    // the wind: four neighbours in the table, mixed; the waves bend it
    const int px = x + r.sx + wave[(y + r.turn / 4) & 255] / 12, py = y + r.sy + wave[(x + r.turn / 3) & 255] / 10;
    const int tx = px >> 1 & 127, ty = py >> 1 & 127;
    const int a = swirl[ty][tx];
    const int b = (int8_t)(swirl[ty][(tx + 1) & 127] - a), d = (int8_t)(swirl[(ty + 1) & 127][tx] - a);
    const int p = (a + (b * (px & 1) + d * (py & 1)) / 2 + r.turn / 2) & 255;
    const int far = y / 4;  // the sky is lighter below
    if (c == 1) return rgb(84 + r.kick / 6, 0, 104 + r.kick / 5);
    if (p < 62) {  // the ribbon of a curl: a bright edge, then hatched as in the engraving
        if (p < 22 || p > 56) return rgb(255, 214 + (p & 15), 90 + r.kick / 4);
        if (p < 27) return rgb(60, 0, 66);
        return ((x + y * 2 + p) & 7) < 3 - (p > 42) ? rgb(255, 214, 90) : rgb(120 + r.kick / 8, 40, 96);
    }
    if (p > 82 && p < 88) return rgb(214, 160, 84);  // a thin line goes along
    if (p > 150 && p < 153) return rgb(150, 84, 110);
    return rgb(58 + far / 2 + r.kick / 12, 0, 70 + far + r.kick / 10);
}

// ---- The ESP32's part: here floats are fine
static void curve(uint8_t* low, uint8_t* high, double x0, double y0, double x1, double y1, double sag, double t, double swing, int thick) {
    for (int x = 0; x < W; x++) {
        const double k = (x - x0) / (x1 - x0);
        low[x] = 255, high[x] = 0;
        if (k < 0 || k > 1) continue;
        const double y  = y0 + (y1 - y0) * k + sag * 4 * k * (1 - k) + swing * k * sin(k * 9 - t * 5);
        const double dy = fabs((y1 - y0) + sag * 4 * (1 - 2 * k) + swing * (sin(k * 9 - t * 5) + 9 * k * cos(k * 9 - t * 5))) / fabs(x1 - x0);
        const int    h  = (int)(thick * (1 + dy * .6));
        const int    a = (int)y - h / 2, b = a + h;
        if (b < 0 || a >= H) continue;
        low[x] = (uint8_t)(a < 0 ? 0 : a), high[x] = (uint8_t)(b > H - 1 ? H - 1 : b);
    }
}
static void esp32(int n) {
    const double t = n / 60., beat = t * 124 / 60, in = beat - floor(beat), kick = exp(-in * 5);
    static double gone;
    gone += 1.1 + 1.6 * kick;  // a gust on every beat
    r.sx = (int)gone, r.sy = (int)(12 * sin(t * .35)), r.turn = (int)(gone * 1.3), r.kick = (int)(kick * 255);
    const double turn = .12 * sin(t * 1.1) + .10 * sin(t * 2.7) - .16 * kick, big = 1.02 + .10 * sin(t * .6) + .05 * kick;
    r.kx = (int)(112 + 22 * sin(t * .8) - 5 * kick), r.ky = (int)(88 + 18 * sin(t * 1.25 + 1));
    r.ux = r.vy = (int)(cos(turn) / big * 256), r.uy = (int)(sin(turn) / big * 256), r.vx = -r.uy;
    for (int l = 0; l < 5; l++) {
        const double d = fmod(beat - l * .25 + 8, 2);
        r.light[l] = (int)(255 * exp(-d * 2));
    }
    // from its lowest corner (114, 76) to the two, who are below the screen at the right; the tail from (38, 76)
    const double ax = r.kx + ((114 - 58) * cos(turn) - (76 - 52) * sin(turn)) * big, ay = r.ky + ((114 - 58) * sin(turn) + (76 - 52) * cos(turn)) * big;
    const double bx = r.kx + ((38 - 58) * cos(turn) - (76 - 52) * sin(turn)) * big, by = r.ky + ((38 - 58) * sin(turn) + (76 - 52) * cos(turn)) * big;
    curve(r.y0, r.y1, ax, ay, 318, 250, 24 - 16 * kick, t, 3 + 3 * kick, 2);
    curve(r.t0, r.t1, bx, by, bx - 78, by + 60, 14, t, 13, 4);
}
int main(int argc, char** argv) {
    make_swirl(), make_kite();
    for (int i = 0; i < 256; i++) wave[i] = (int8_t)lround(sin(i * TAU / 256) * 127);
    static uint16_t line[W];
    for (int n = 0; n < atof(argc > 1 ? argv[1] : "10") * 60; n++) {
        esp32(n);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) line[x] = pixel(x, y);
            fwrite(line, sizeof(line), 1, stdout);
        }
    }
    return 0;
}
