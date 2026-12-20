// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Nothing here changes a grain, but for the letters that the little snake eats and
// the tin on ETH0's board: those stay until somebody makes the years again.
// A badge is drawn on only where its own bone still is; only light, smoke and a
// kite come out of it. What each of them does is from its page on the badge.team
// website.

#include "wake.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "badger.h"
#include "grains.h"
#include "plat.h"
#include "sound.h"
#include "term.h"

#define COUNT(A) ((int)(sizeof(A) / sizeof((A)[0])))
#define RGB(c)   (uint16_t)(((c) >> 8 & 0xF800) | ((c) >> 5 & 0x07E0) | ((c) >> 3 & 0x1F))

// Where they lie: the numbers of history_fill(). He wakes them at the row `at`,
// for so many frames: one joke after the other, as well as it goes. CampZone's keys
// play just before the door falls shut
enum { EGG, KONSOOL, TELEGRAPH, TABLET, MCH, CAT, HEART, PANE, MASK, SLAB, MATRIX, PROTO, FOSSILS };
static const struct {
    int16_t  x, y, w, h;
    float    turn;
    int16_t  at, frames;
    uint32_t led;
} fossil[FOSSILS] = {
    [EGG]       = {306, 216, 80, 104, 0.16f, 178, 190, 0x60181C},
    [KONSOOL]   = {86, 344, 90, 102, -0.09f, 306, 210, 0x603008},
    [TELEGRAPH] = {308, 468, 84, 106, 0.1f, 430, 190, 0x584010},
    [TABLET]    = {92, 580, 74, 86, 0.05f, 545, 205, 0x504018},
    [MCH]       = {304, 682, 112, 74, -0.03f, 615, 210, 0x501060},
    [CAT]       = {44, 802, 62, 108, -0.05f, 762, 190, 0x600804},
    [PANE]      = {357, 792, 64, 92, 0.04f, 708, 150, 0x104858},
    [HEART]     = {128, 798, 79, 90, 0.05f, 786, 180, 0x600840},
    [MATRIX]    = {286, 942, 99, 31, 0, 862, 170, 0x405000},
    [SLAB]      = {146, 950, 49, 106, -0.05f, 905, 190, 0x281860},
    [MASK]      = {56, 946, 92, 95, 0.04f, 945, 180, 0x183860},
    [PROTO]     = {344, 998, 73, 72, 0.05f, 915, 190, 0x602000},
};
static int      awake[FOSSILS];  // frames; 0: not yet, -1: it did it
static int      deep;            // his row

// ---- Light

static uint16_t* out;
static int       cam;

static inline uint16_t blend(uint16_t p, uint32_t to, int part) {  // 0 to 32; to: spread()
    const uint32_t a = (p | (uint32_t)p << 16) & 0x07E0F81F, c = (a + (((to - a) * (uint32_t)part) >> 5)) & 0x07E0F81F;
    return (uint16_t)(c | c >> 16);
}
static inline uint32_t spread(uint16_t c) {
    return (c | (uint32_t)c << 16) & 0x07E0F81F;
}
static uint16_t mix(uint16_t a, uint16_t b, int part) {
    return blend(a, spread(b), part < 0 ? 0 : part > 32 ? 32 : part);
}
static uint16_t hue(int n) {  // 0 to 95, round and round
    const int k = n % 96 / 32, f = n % 32;
    return k == 0 ? (uint16_t)((31 - f) << 11 | f << 6) : k == 1 ? (uint16_t)((63 - f * 2) << 5 | f) : (uint16_t)(f << 11 | (31 - f));
}
// It falls on the ground: what is light there takes more of it than what is dark, so
// the grains stay grains; but what is nearly white has no room for more of it. The three colours at once, in one word with room between
// them. strength: 0 to 32 and over; lee: not on the badge itself, it comes from behind
static void light(float fx, float fy, int r, uint16_t colour, int strength, bool lee) {
    static uint8_t takes[64];  // by how light it is there
    static uint8_t falls[65];  // from the middle to the edge, by the square of the way
    if (falls[0] == 0)
        for (int i = 0; i < 64; i++) falls[i] = (uint8_t)(64 * powf(1 - (float)i / 64, 1.4f) + 0.5f), takes[i] = (uint8_t)(i < 36 ? 6 + i : 78 - i);
    if (strength <= 0) return;
    const int      x = (int)lrintf(fx), y = (int)lrintf(fy) - cam, rr = r * r, by = (64 << 16) / rr;
    const uint32_t to = spread(colour);
    int            power[65];
    for (int i = 0; i < 65; i++) power[i] = falls[i] * strength;
    for (int j = -r; j <= r; j++) {
        if (y + j < 0 || y + j >= SCREEN_H || y + j + cam < 0 || y + j + cam >= WORLD_H) continue;
        const int half = (int)sqrtf((float)(rr - j * j));
        const int from = x - half < 0 ? -x : -half, end = x + half >= SCREEN_W ? SCREEN_W - 1 - x : half;
        uint16_t*      p   = out + (y + j) * SCREEN_W + x;
        const uint8_t* row = grains_row(y + j + cam) + x;
        for (int i = from, d = (i * i + j * j) * by; i <= end; d += (2 * i + 1) * by, i++) {
            if (lee && (row[i] & 15) == G_BONE) continue;
            const uint32_t a = (p[i] | (uint32_t)p[i] << 16) & 0x07E0F81F;
            int            part = (power[d >> 16] * takes[a >> 21] + ((i ^ j) & 1 ? 1500 : 400)) >> 11;
            if (part > 31) part = 31;
            uint32_t       c    = a + ((to * (uint32_t)part >> 5) & 0x07E0F81F);
            const uint32_t over = c & 0x08010020;
            c |= over - ((over & 0x00010020) >> 5) - ((over & 0x08000000) >> 6);
            c &= 0x07E0F81F;
            p[i] = (uint16_t)(c | c >> 16);
        }
    }
}

// ---- On a badge, in its own pixels; it lies askew as lay() in history.c laid it

static struct {
    float x, y, w, h, c, s;
} on;
static void aim(int f) {
    on.x = fossil[f].x, on.y = fossil[f].y, on.w = (float)fossil[f].w / 2, on.h = (float)fossil[f].h / 2;
    on.c = cosf(fossil[f].turn), on.s = sinf(fossil[f].turn);
}
static float at_x(float u, float v) {
    return on.x + on.c * (u - on.w) - on.s * (v - on.h);
}
static float at_y(float u, float v) {
    return on.y + on.s * (u - on.w) + on.c * (v - on.h);
}
static void shine(float u, float v, int r, uint16_t colour, int strength) {
    light(at_x(u, v), at_y(u, v), r, colour, strength, false);
}
// Every pixel of the screen that is in this box of the badge, and what it is there
typedef struct {
    int x, y, end_x, end_y, from_x, fu, fv, c, s;
    int u0, v0, w, h;
    int u, v;  // in the box
    const uint8_t* row;
} scan_t;
static scan_t scan(int u, int v, int w, int h) {
    const float hw = (float)w / 2, hh = (float)h / 2, a = (float)u + hw - 0.5f, o = (float)v + hh - 0.5f, x = at_x(a, o), y = at_y(a, o);
    const float wide = fabsf(on.c) * hw + fabsf(on.s) * hh, high = fabsf(on.s) * hw + fabsf(on.c) * hh;
    const float l = x - wide, r = x + wide, t = y - high, b = y + high;
    scan_t k = {.u0 = u, .v0 = v, .w = w, .h = h};
    k.from_x = (int)floorf(l), k.end_x = (int)ceilf(r), k.y = (int)floorf(t), k.end_y = (int)ceilf(b);
    if (k.from_x < 0) k.from_x = 0;
    if (k.end_x > SCREEN_W - 1) k.end_x = SCREEN_W - 1;
    if (k.y < cam) k.y = cam;  // the camera stays in the world, so these rows are too
    if (k.end_y > cam + SCREEN_H - 1) k.end_y = cam + SCREEN_H - 1;
    k.c = (int)(on.c * 65536), k.s = (int)(on.s * 65536);
    k.x = k.end_x, k.y--;
    return k;
}
static bool next(scan_t* k);
// It stays so: that is for the whole box, also what is not on the screen yet. only: just
// the grains of that shade, or -1
static void put(int u, int v, int w, int h, int shade, int only) {
    const int was = cam;
    for (cam = 0; cam < WORLD_H; cam += SCREEN_H)
        for (scan_t k = scan(u, v, w, h); next(&k);)
            if (only < 0 || k.row[k.x] >> 4 == only) grains_put(G_BONE, shade, k.x, k.y);
    cam = was;
}
static bool next(scan_t* k) {
    for (;;) {
        if (++k->x > k->end_x) {
            if (++k->y > k->end_y || k->from_x > k->end_x) return false;
            k->x   = k->from_x;
            k->row = grains_row(k->y);
            const int i = k->x - (int)on.x, j = k->y - (int)on.y;
            k->fu = k->c * i + k->s * j + (int)((on.w + 0.5f) * 65536), k->fv = k->c * j - k->s * i + (int)((on.h + 0.5f) * 65536);
        } else {
            k->fu += k->c, k->fv -= k->s;
        }
        k->u = (k->fu >> 16) - k->u0, k->v = (k->fv >> 16) - k->v0;
        if ((unsigned)k->u < (unsigned)k->w && (unsigned)k->v < (unsigned)k->h && (k->row[k->x] & 15) == G_BONE) return true;
    }
}
static uint16_t* pixel(const scan_t* k) {
    return out + (k->y - cam) * SCREEN_W + k->x;
}
static void box(int u, int v, int w, int h, uint16_t colour, int part) {
    const uint32_t to = spread(colour);
    for (scan_t k = scan(u, v, w, h); next(&k);) *pixel(&k) = part >= 32 ? colour : blend(*pixel(&k), to, part);
}
// One pixel, also beside the badge
static void dot(float x, float y, uint16_t colour, int part) {
    const int i = (int)lrintf(x), j = (int)lrintf(y) - cam;
    if (i >= 0 && i < SCREEN_W && j >= 0 && j < SCREEN_H) out[j * SCREEN_W + i] = mix(out[j * SCREEN_W + i], colour, part);
}
static void line(float u0, float v0, float u1, float v1, uint16_t colour, int part, bool loose) {
    const float x0 = at_x(u0, v0), y0 = at_y(u0, v0), dx = at_x(u1, v1) - x0, dy = at_y(u1, v1) - y0;
    const int   n  = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) + 1;
    for (int i = 0; i <= n; i++) {
        const float x = x0 + dx * (float)i / (float)n, y = y0 + dy * (float)i / (float)n;
        if (loose || grains_at((int)lrintf(x), (int)lrintf(y)) == G_BONE) dot(x, y, colour, part);
    }
}
static int glyph(char c) {  // 3 x 5, the first bit at the top left
    static const char     have[] = "HETOL0R3P";
    static const uint16_t is[]   = {055755, 074647, 072222, 075557, 044447, 075557, 065655, 071717, 075744};
    const char*           at     = strchr(have, c);
    return c == '\0' || at == NULL ? 0 : is[at - have];
}
static void small(char c, int u, int v, int size, uint16_t colour) {
    const int bits = glyph(c);
    for (scan_t k = scan(u, v, 3 * size, 5 * size); next(&k);)
        if (bits >> (14 - k.u / size - k.v / size * 3) & 1) *pixel(&k) = colour;
}
// The same for a picture of columns, the lowest bit at the top
static void columns(const uint8_t* is, int n, int high, int u, int v, int size, uint16_t colour) {
    for (scan_t k = scan(u, v, n * size, high * size); next(&k);)
        if (is[k.u / size] >> (k.v / size) & 1) *pixel(&k) = colour;
}
// E-paper makes a new picture: black, white, black. False: it is ready, now draw
static bool ink(int t, int u, int v, int w, int h) {
    if (t < 0 || t >= 30) return false;
    box(u, v, w, h, t / 8 & 1 ? RGB(0xF4EEDC) : RGB(0x14100E), 32);
    return true;
}
static float ease(float x) {
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    return x * x * (3 - 2 * x);
}
static int fade(int t, int from, int frames) {  // 0 to 32
    const int k = (t - from) * 32 / frames;
    return k < 0 ? 0 : k > 32 ? 32 : k;
}
static int side(int f, float v) {  // is he above that eye, beside it or below it
    const int way = deep - fossil[f].y - (int)(v - on.h);
    return way < -22 ? -1 : way > 22 ? 1 : 0;
}

// ---- What each of them does

// Bornhack 2026, a Tamagotchi: the pet sees him, and likes him. He is gone before he knows
static void egg(int t) {
    static const uint8_t love[5] = {0x0E, 0x1F, 0x3E, 0x1F, 0x0E};  // columns
    const bool           beats   = t > 84 && t < 178 && (t - 84) % 36 < 22 && (t - 84) % 12 < 8;
    if (ink(t, 22, 34, 36, 36)) {
        if (t / 8 & 1) shine(40, 52, 36, 0xFFFF, 12);
        return;
    }
    const bool shut = t % 64 > 56;
    for (int i = 0; i < 2; i++) {
        box(35 + i * 6, 45, 5, 5, RGB(0x2C1A10), 32);
        if (shut) box(35 + i * 6, 47, 5, 1, RGB(0xF6E6C4), 32);
        else box(35 + i * 6, 45, 5, 4, RGB(0xFFF8E8), 32), box(35 + i * 6, 46 + side(EGG, 47), 2, 2, 0x0000, 32);
    }
    if (t > 84 && t < 178) {
        const int up = t < 100 ? (t - 84) / 4 : 4;
        columns(love, 5, 6, 51, 42 - up, 1, RGB(0xD01820));
    }
    // its light on the board
    if (beats) box(71, 48, 3, 3, RGB(0xFF90A0), 32), shine(73, 49, 38, RGB(0xFF3048), 26);
}

// The Tanmatsu, 2025. This demo runs on one: so, after the sunset, it runs on this one too
#define MINI_W 66
#define MINI_H 40
static uint16_t (*mini)[MINI_W];  // the last picture, one pixel of 6 x 6
static bool mini_wanted(void) {
    return awake[KONSOOL] > 50 && awake[KONSOOL] < 180;
}
static void konsool(int t) {
    const float down = t < 60 ? 34 * ease((float)t / 56) : t > 186 ? 34 * (1 - ease((float)(t - 186) / 22)) : 34;
    const int   open = t < 70 ? (t - 62) * 4 : t > 172 ? (180 - t) * 4 : 20;  // half of the rows that show
    for (scan_t k = scan(11, 12, MINI_W, MINI_H); next(&k);) {
        const int u = k.u, v = k.v;
        uint16_t* p = pixel(&k);
        if (t >= 60 && t <= 186) {
            const int far = v < 20 ? 19 - v : v - 20;
            *p = t < 62 || far >= open || open < 1 ? RGB(0x0C0808) : open < 8 ? 0xFFFF : mini[v][u];
            continue;
        }
        const int hill = 30 - (u < 12 ? u / 2 : u < 24 ? (24 - u) / 2 : u < 33 ? u - 24 : u < 44 ? (44 - u) * 4 / 5 : u < 56 ? (u - 44) / 2 : (66 - u) / 2);
        if (v >= hill) {  // the land gets dark after it
            *p = blend(*p, spread(RGB(0x180C18)), (int)(down * 0.7f));
            continue;
        }
        const float dx = (float)u - 33, dy = (float)v - 19 - down;
        const bool  bar = v >= 18 && (v - 18) % 4 <= (v >= 26) && v < 32;
        if (dx * dx + dy * dy <= 256 && !bar) *p = mix(RGB(0xF87040), RGB(0xD01830), (int)down);
        else *p = mix(RGB(0x180E14), RGB(0x702838), (int)(v * 0.8f * (1 - fabsf(down - 17) / 20)));
    }
    // the sun on the hills of 2025, then the cold light of a screen
    const int warm = t < 60 ? (int)(26 * (1 - ease((float)(t - 20) / 36)) * ease((float)t / 14)) : 0, cold = open > 0 && t > 62 && t < 180 ? (open > 14 ? 14 : open) : 0;
    const uint16_t c = warm > 0 ? RGB(0xFF7020) : RGB(0x80C0FF);
    for (int i = 0; i < 2; i++) shine(89, 16 + (float)i * 26, 21, c, warm + cold), shine(27 + (float)i * 32, 0, 17, c, warm + cold);
    // who types now, types on it too
    static const char keys[4][12] = {"1234567890-", "qwertyuiop[", "asdfghjkl;'", "zxcvbnm,./\\"};
    static size_t     had;
    static int        key = -1, lit;
    const char*       typed = term_line();
    const size_t      n     = strlen(typed);
    if (n > had)
        for (int i = 0; i < 44; i++)
            if (keys[i / 11][i % 11] == typed[n - 1]) key = i, lit = 16;
    had = n;
    if (lit > 0 && key >= 0) lit--, box(12 + key % 11 * 6, 64 + key / 11 * 6, 5, 5, RGB(0xFFF0B0), 12 + lit), shine(14 + (float)(key % 11) * 6, 66 + (float)(key / 11) * 6, 14, RGB(0xFFC050), lit * 2);
}

// Hacker Hotel 2024, after the telegraph of Cooke and Wheatstone: two needles point
// at one letter. Between the first and second that is H, between the next two I
static void telegraph(int t) {
    static const uint16_t gold = RGB(0xFFC040);
    const int             word = t < 70 ? 0 : 1;
    const float           h = ease((float)(t - 30) / 14) * (1 - ease((float)(t - 78) / 10)), i = ease((float)(t - 92) / 14) * (1 - ease((float)(t - 172) / 14));
    const float           tilt[5] = {h, i - h, -i, 0, 0};
    if (!ink(t, 6, 9, 62, 29) && !ink(t - 160, 6, 9, 62, 29) && t < 160) {
        for (scan_t k = scan(6, 9, 62, 29); next(&k);) {
            const int  i = k.u - 10, j = k.v - 3, l = i < 22 ? 0 : 1, n = i - l * 22;
            const bool is = n >= 0 && n < 24 && j >= 0 && j < 24 && t >= (l == 0 ? 48 : 110) && term_bits("HI"[l])[n / 3] >> (j / 3) & 1;
            *pixel(&k) = !is ? RGB(0xF4EEDC) : l == 0 ? RGB(0x28140E) : RGB(0xB02020);
        }
    }
    box(27, 67, 31, 9, RGB(0xE8D8C8), 32);
    line(26, 71, 58, 71, RGB(0x28140E), 32, false);
    for (int n = 0; n < 5; n++) {
        const float u = 30 + (float)n * 6, a = tilt[n] * 0.42f + (n > 2 ? 0.1f * sinf((float)t * 0.11f + (float)n) : 0), c = cosf(a) * 5, s = sinf(a) * 5;
        const bool  points = fabsf(tilt[n]) > 0.1f;
        line(u - s, 71 + c, u + s, 71 - c, points ? RGB(0x801010) : RGB(0x28140E), 32, false);
        line(u - s + 1, 71 + c, u + s + 1, 71 - c, points ? RGB(0xE02818) : RGB(0x28140E), points ? 32 : 10, false);
    }
    const float there = word == 0 ? h : i, u = word == 0 ? 33 : 39;
    if (there > 0.9f) {
        line(u - 2, 66, u, 63, gold, 24, false), line(u + 2, 66, u, 63, gold, 24, false);
        box((int)u - 1, 61, 3, 3, 0xFFFF, 32);
    }
    shine(u, 64, 31, gold, (int)(15 * there));
}

// Hacker Hotel 2023, Anesidora: that is Pandora. All of it flies out of the urn and
// through the cracks. What stays in it stands on the stone, and in binary in the lights
static void tablet(int t) {
    static const int8_t crack[][2] = {{34, 10}, {29, 19}, {37, 30}, {33, 40}, {41, 50}, {38, 62}, {43, 74}, {40, 86}};
    static const uint16_t gold = RGB(0xFFC850);
    const int glows = fade(t, 10, 30) - fade(t, 150, 36), stays = (int)(22 + 6 * sinf((float)t * 0.16f)) * glows / 32;
    shine(37, 40, 25, gold, stays);
    for (int i = 0; i + 1 < COUNT(crack); i++) line(crack[i][0], crack[i][1], crack[i + 1][0], crack[i + 1][1], RGB(0xFFF0B0), (fade(t, 16 + (i > 3 ? i - 3 : 4 - i) * 5, 10) * glows) >> 5, false);
    line(37, 30, 50, 27, gold, glows, false), line(50, 27, 57, 33, gold, glows, false), line(33, 40, 21, 46, gold, glows, false), line(21, 46, 15, 42, gold, glows, false);
    // the lid
    const int up = (int)(4 * (ease((float)(t - 8) / 8) - ease((float)(t - 128) / 8)));
    if (up > 0) box(30, 24, 15, 2, RGB(0xFFF8D0), glows), box(29, 24 - up, 17, 2, RGB(0xFFE080), 32);
    for (int i = 0; i < 14; i++) {
        const int n = t - 12 - i * 6;
        if (n < 0 || n > 84) continue;
        const float a = (float)i * 2.4f, u = 37 + (float)n * 0.42f * sinf(a) + 4 * sinf((float)n * 0.09f + a), v = 22 - (float)n * (0.5f + 0.09f * (float)(i % 4));
        const int   k = n < 60 ? 32 : 32 - (n - 60) * 4 / 3;
        const uint16_t c = i % 3 == 0 ? RGB(0x70A0FF) : i % 3 == 1 ? gold : RGB(0xFF80C0);
        shine(u, v, n < 40 ? 8 : 6, c, n < 12 ? n : k / 2);
        dot(at_x(u, v), at_y(u, v), 0xFFFF, k), dot(at_x(u + 1, v), at_y(u, v), c, k);
    }
    for (int l = 0; l < 4; l++) {  // a letter, and its bits for who reads those
        const int n = t - 24 - l * 30;
        if (n < 3) continue;
        const int u = 10 + l * 14;
        small("HOPE"[l], u + 1, 57, 2, RGB(0x181030)), small("HOPE"[l], u, 56, 2, t > 192 ? gold : n < 8 ? 0xFFFF : RGB(0xFFE898));
        shine((float)u + 3, 61, 11, RGB(0xFF9020), 26 - n);
        if (n >= 30 && l < 3) continue;
        for (int i = 0; i < 8; i++) {
            const bool is = "HOPE"[l] >> (7 - i) & 1;
            box(8 + i * 7, 70, 2, 2, is ? RGB(0xFFF4C0) : RGB(0x302830), 32);
            if (is) shine(8.5f + (float)i * 7, 70.5f, 6, RGB(0xFF9020), 16);
        }
    }
}

// MCH2022: five lights in a kite. It goes up once more
static void mch(int t) {
    static const float    p[5][2] = {{17, 6}, {30, 5}, {42, 17}, {25, 17}, {27.5f, 11}};
    static const uint16_t c[5]    = {RGB(0x40FF70), RGB(0xFFD040), RGB(0x40E0FF), RGB(0xFF50C0), RGB(0xA070FF)};
    const float up = ease((float)(t - 40) / 50) - ease((float)(t - 146) / 44), wave = up * sinf((float)t * 0.07f), du = wave * 9 - up * 4, dv = -up * 30;
    const float tip = wave * 0.35f;
    const int   all = fade(t, 0, 16) - fade(t, 190, 18);
    float       u[5], v[5];
    for (int i = 0; i < 5; i++) {
        const float a = p[i][0] - 28, b = p[i][1] - 11;
        u[i] = 28 + du + a * cosf(tip) - b * sinf(tip), v[i] = 11 + dv + b * cosf(tip) + a * sinf(tip);
    }
    for (int i = 0; i < 5; i++) {  // one after the other, and all of them in the air
        const int run = (t / 7) % 5 == i ? 30 : up > 0.1f ? 17 : 5;
        shine(u[i], v[i], 15, c[i], run * all / 56);
    }
    if (up > 0.02f) {
        const int k = (int)(32 * (up > 0.3f ? 1 : up / 0.3f));
        for (int i = 0; i < 4; i++) line(u[i], v[i], u[(i + 1) % 4], v[(i + 1) % 4], 0xFFFF, k, true);
        line(u[0], v[0], u[2], v[2], RGB(0xD0C0FF), k * 3 / 4, true), line(u[1], v[1], u[3], v[3], RGB(0xD0C0FF), k * 3 / 4, true);
        float lu = u[2], lv = v[2];
        for (int i = 1; i <= 8; i++) {  // the line hangs through, to the paw
            const float f = (float)i / 8, nu = u[2] + (80 - u[2]) * f, nv = v[2] + (18 - v[2]) * f + 5 * up * sinf(f * 3.14f);
            line(lu, lv, nu, nv, RGB(0xE8E0F0), k * 5 / 8, true);
            lu = nu, lv = nv;
        }
    }
    for (int i = 0; i < 5; i++) {
        const bool first = (t / 7) % 5 == i;
        for (int k = 0; k < 9; k++)
            if (first || k % 2 == 0) dot(at_x(u[i], v[i]) + (float)(k % 3 - 1), at_y(u[i], v[i]) + (float)(k / 3 - 1), k == 4 ? 0xFFFF : c[i], (first ? 30 : 16) * all / 32);
    }
}

// Hacker Hotel 2020. Two red eyes and a red diamond: its own sign that its memory is
// broken. A friend of badge.team comes by, and then it is well: she looks after him
static void cat(int t) {
    static const uint16_t red = RGB(0xFF2010);
    const bool sick = t < 84;
    const int  wave = sick ? (t % 28 < 18 ? 32 : 0) : 0, beat = t > 104 && t < 186 ? ((t - 104) % 40 < 5 || (t - 104) % 40 - 10u < 8u ? 32 : 5) : 0;
    for (int i = 0; i < 2; i++) {
        const int u = 21 + i * 13;
        if (sick && wave > 0) box(u + 1, 47, 6, 3, RGB(0xFF6040), 32), box(u, 48, 8, 1, red, 32);
        if (t > 92) {  // and she looks
            const bool shut = t - 92 < 6 || (t > 150 && t < 157);
            box(u, 46, 8, 5, RGB(0x0C1018), 32);
            if (!shut) box(u + 1, 46, 6, 5, RGB(0xF8D040), 32), box(u, 47, 8, 3, RGB(0xF8D040), 32), box(u + 4, 47 + side(CAT, 48), 2, 2, 0x0000, 32);
            else box(u, 48, 8, 1, RGB(0xE0A818), 32);
        }
    }
    const int heart = sick ? wave : beat;
    if (heart > 0) {
        box(34, 18, 3, 5, RGB(0xFF5040), heart), box(33, 19, 5, 3, red, heart);
        shine(35, 20, 19, red, heart * 5 / 8);
    }
    if (wave > 0) shine(23, 48, 20, red, 20), shine(39, 48, 20, red, 20);
}

// Disobey 2020: the buttons hide in the drawing, and they are a Game Boy's. Where:
// from the photo on its page, that shows all but the right one
static void heart(int t) {
    static const struct {
        uint8_t u, v;
    } key[6] = {{46, 49}, {54, 63}, {46, 71}, {54, 76}, {48, 56}, {64, 54}};
    static const uint8_t code[10] = {0, 0, 1, 1, 2, 3, 2, 3, 4, 5};
    static const uint8_t arrow[6][7] = {{4, 6, 127, 127, 127, 6, 4}, {16, 48, 127, 127, 127, 48, 16}, {8, 28, 62, 127, 28, 28, 28}, {28, 28, 28, 127, 62, 28, 8}, {127, 73, 73, 73, 73, 54, 0}, {126, 9, 9, 9, 9, 126, 0}};
    const int n = t / 10, all = fade(t, 102, 8) - fade(t, 150, 28);
    if (t < 178) box(45, 15, 18, 10, 0x0000, 32);
    if (n < 10) {
        const int k = code[n], on_ = t % 10 < 8 ? 32 - t % 10 * 2 : 0;
        if (on_) columns(arrow[k], 7, 7, 51, 16, 1, RGB(0xC0F0FF));
        box(key[k].u - 2, key[k].v - 1, 5, 3, RGB(0xFFE0F0), on_), box(key[k].u - 1, key[k].v - 2, 3, 5, RGB(0xFFE0F0), on_);
        shine(key[k].u, key[k].v, 16, RGB(0xFF70B0), on_ / 2);
    } else if (t > 106 && t < 178) {  // what that code is good for: thirty lives
        static const uint8_t life[5] = {6, 15, 30, 15, 6};
        columns(life, 5, 5, 47, 17, 1, t % 16 < 10 ? RGB(0xFF3040) : RGB(0xA01828));
        small('3', 54, 17, 1, RGB(0xC0F0FF)), small('0', 58, 17, 1, RGB(0xC0F0FF));
    }
    static const uint8_t edge[6][2] = {{12, 24}, {56, 5}, {81, 34}, {79, 72}, {44, 89}, {7, 66}};
    for (int i = 0; i < 6 && all > 0; i++)  // the lamps are behind it
        light(at_x(edge[i][0], edge[i][1]), at_y(edge[i][0], edge[i][1]), 16, (i + t / 10) % 3 ? RGB(0xFF50B0) : RGB(0x6060FF), all, true);
}

// CampZone 2020: sixteen keys, made to make music. They play what you hear
static void pane(int t) {
    static const uint16_t c[4]    = {RGB(0xFF7020), RGB(0xFF30A0), RGB(0x30D0FF), RGB(0xB0F040)};
    static uint8_t        held[16];
    const int             all = fade(t, 0, 10) - fade(t, 136, 20), step = sound_step();
    static int            was;
    int                   most[4] = {0};
    if (t == 1) memset(held, 0, sizeof(held));
    const bool fresh = step != was || (step < 0 && t % 8 == 0);
    was              = step;
    const int col    = step < 0 ? t / 8 % 4 : step % 4;
    for (int i = 0; i < 16; i++) {
        const int r = i / 4;
        const int loud = step < 0 ? (i * 7 + t / 8 * 5) % 11 < 3 ? 255 : 0 : r == 0 ? sound_glow(T_KICK) : r == 1 ? sound_glow(T_CLAP) | sound_glow(T_SNARE) : r == 2 ? sound_glow(T_ARP) : sound_glow(T_LEAD) | sound_glow(T_BELL);
        if (fresh && i % 4 == col && loud > 90) held[i] = 32;
        else if (held[i] > 0) held[i]--;
        const int k = held[i] * all / 32, u = 4 + i % 4 * 15 + (i % 4 > 1), v = 31 + r * 15;
        if (k < 2) continue;
        box(u, v, 11, 11, c[r], k), box(u + 3, v + 3, 5, 5, 0xFFFF, k * 3 / 4);
        if (k > most[r]) most[r] = k;
    }
    for (int r = 0; r < 4; r++) shine(0, 36 + (float)r * 15, 15, c[r], most[r]), shine(63, 36 + (float)r * 15, 10, c[r], most[r]);
    const int kick = sound_glow(T_KICK) * all / 32;
    for (int i = 0; i < 2; i++) box(9 + i * 43, 8, 3, 3, RGB(0xFFC080), kick / 8), shine(10 + (float)i * 43, 9.5f, 13, RGB(0xFF8030), kick / 11);
}

// Disobey 2019: a ring of lamps at its back, all round the outline
static void mask(int t) {
    static const uint8_t edge[][2] = {{5, 18}, {22, 4}, {33, 6}, {44, 0}, {56, 5}, {74, 4}, {86, 17}, {91, 44}, {87, 58}, {72, 72}, {62, 88}, {48, 94}, {38, 92}, {27, 78}, {20, 70}, {4, 58}, {0, 42}};
    const int all = fade(t, 0, 12) - fade(t, 150, 28);
    for (int i = 0; i < 5; i++) {  // a head and its tail
        const float at = fmodf((float)t * 0.2f - (float)i * 1.15f + 34, 17);
        const int   k  = (int)at, m = (k + 1) % 17;
        const float f = at - (float)k, u = edge[k][0] + (float)(edge[m][0] - edge[k][0]) * f, v = edge[k][1] + (float)(edge[m][1] - edge[k][1]) * f;
        if (all > 0 && i % 2 == 0) light(at_x(u, v), at_y(u, v), 20 - i, hue(t + i * 11), all * (31 - i * 4) / 32, true);
        if (all > 12) box((int)u - 1, (int)v - 1, 3, 3, mix(hue(t + i * 11), 0xFFFF, 16 - i * 2), 30 - i * 4);
    }
    // it has one eye
    const int way = side(MASK, 47), shut = t % 76 > 68;
    for (scan_t k = scan(50, 41, 16, 13); next(&k);) {
        const float dx = (float)k.u - 8 - (shut ? 0 : 1), dy = (float)k.v - 6 - (float)way;
        uint16_t*   p = pixel(&k);
        const float eu = ((float)k.u - 7) / 8, ev = ((float)k.v - 6) / 6;
        if (eu * eu + ev * ev > 1) continue;
        if (shut) *p = k.v == 6 ? RGB(0x101018) : RGB(0x80182C);
        else *p = dx * dx + dy * dy < 3 ? RGB(0xF8E040) : dx * dx + dy * dy < 19 ? RGB(0x08080C) : RGB(0xE4F0EC);
    }
}

// Hacker Hotel 2019: its audio jack was mounted in reverse. As long as he is beside
// it, left is right: see wake_step(). This is the only sign of it
static void slab(int t) {
    if (ink(t, 20, 11, 20, 37) || ink(t - 160, 20, 11, 20, 37) || t >= 160) return;
    box(20, 11, 20, 37, RGB(0xF4EEDC), 32);
    const bool swapped = t > 62;
    if (ink(t - 50, 20, 11, 20, 37)) return;
    small(swapped ? 'R' : 'L', 22, 16, 2, 0x0000), small(swapped ? 'L' : 'R', 32, 16, 2, 0x0000);
    for (int i = 0; i < 2; i++) {  // two ears, and what they hear
        const int loud = sound_glow(i ? T_ARP : T_CLAP) / 43, u = 22 + i * 10;
        for (int k = 0; k < 6; k++) box(u, 44 - k * 3, 6, 2, k <= loud ? RGB(0x303030) : RGB(0xD8D0C0), 32);
    }
}

// CampZone 2019: before its first update it could do one thing: play snake. It eats
// the name. Nobody here has seen a snake yet
static void matrix(int t) {
    static const uint8_t font[6][5] = {{15, 1, 1, 1, 15}, {15, 8, 6, 1, 15}, {15, 8, 15, 1, 15}, {15, 9, 9, 9, 15}, {4, 6, 4, 4, 14}, {15, 9, 15, 8, 15}};
#define LAMP(I, J) ((I) > 0 && ((I) - 1) / 5 < 6 && ((I) - 1) % 5 < 4 && (J) > 0 && (J) < 6 && font[((I) - 1) / 5][(J) - 1] >> (((I) - 1) % 5) & 1)
    const int head = t - 8;
    static int ate, way;  // way: how far, for a picture can be left out
    if (t < 12) ate = way = 0;
    // its way: the five rows with the name in them, there and back
#define WAY(N, I, J) const int J = (N) < 0 ? 1 : (N) / 30 + 1, I = (N) < 0 ? (N) : J & 1 ? (N) % 30 : 29 - (N) % 30
    for (; way < head && way < 150; way++) {
        WAY(way, i, j);
        if (!LAMP(i, j)) continue;  // and else it stays eaten, until somebody makes the years again
        ate++;
        put(2 + i * 3, 5 + j * 3, 2, 2, 2, -1);
        shine(3 + (float)i * 3, 6 + (float)j * 3, 10, RGB(0xFF3020), 24);
    }
    const int body = 4 + ate / 3;
    for (int k = body; k >= 0; k--) {
        const int n = head - k;
        if (n < 0 || n >= 150) continue;
        WAY(n, i, j);
        box(2 + i * 3, 5 + j * 3, 2, 2, k == 0 ? 0xFFFF : k < body / 2 ? RGB(0xFFD030) : RGB(0xC08810), 32);
        if (k % 6 == 0) shine(3 + (float)i * 3, 6 + (float)j * 3, k == 0 ? 14 : 10, RGB(0xFFC020), k == 0 ? 9 : 5);
    }
}

// ETH0 2019, a board to solder on: so somebody solders
static void proto(int t) {
    static uint8_t joint[40][2];
    static int     joints;
    if (joints == 0)
        for (int l = 0; l < 4; l++)
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 5; j++) {
                    const int r = i & 1 ? 4 - j : j;  // up and down
                    if (glyph("ETH0"[l]) >> (14 - r * 3 - i) & 1) joint[joints][0] = (uint8_t)(1 + l * 4 + i), joint[joints++][1] = (uint8_t)(2 + r);
                }
    // the other holes step back, from the left to the right, and the tin stays
    static int swept, cold;  // how far, for a picture can be left out
    if (t < 6) swept = cold = 0;
    for (; swept < t && swept < 35; swept++)
        put(2 + swept * 2, 27, 2, 42, 2, 5);
    const int at = t * 2 / 5;
    for (; cold < joints && t - cold * 5 / 2 >= 50; cold++)
        put(3 + joint[cold][0] * 4, 28 + joint[cold][1] * 4, 4, 4, 7, -1);
    for (int i = cold; i < joints && i <= at; i++) {
        const int old = t - i * 5 / 2, u = 3 + joint[i][0] * 4, v = 28 + joint[i][1] * 4;
        // white, yellow, red, and then it is tin
        box(u, v, 4, 4, old < 6 ? 0xFFFF : old < 26 ? mix(RGB(0xFFD860), RGB(0xFF5010), (old - 6) * 8 / 5) : mix(RGB(0xFF5010), RGB(0xF8FCFF), (old - 26) * 4 / 3), 32);
        if (old < 16 && i % 3 == 0) shine((float)u + 1, (float)v + 1, 17, RGB(0xFF8028), 22 - old);
    }
    for (int i = 0; i < 26; i++) {  // and it smokes
        const int born = i * 5, n = t - born, k = born * 2 / 5 < joints ? born * 2 / 5 : joints - 1;
        if (n < 0 || n > 54) continue;
        const float x = at_x(4 + (float)joint[k][0] * 4, 0) + 3.5f * sinf((float)n * 0.1f + (float)i * 1.9f) * (float)n / 30, y = at_y(0, 28 + (float)joint[k][1] * 4) - (float)n * 0.75f;
        const int   thick = (54 - n) / 3, r = 1 + n / 14;
        for (int b = -r; b <= r; b++)
            for (int a = -r; a <= r; a++)
                if (a * a + b * b <= r * r) dot(x + (float)a, y + (float)b, RGB(0xE0E8F0), thick);
    }
}

static void (*const does[FOSSILS])(int) = {
    [EGG] = egg, [KONSOOL] = konsool, [TELEGRAPH] = telegraph, [TABLET] = tablet, [MCH] = mch, [CAT] = cat,
    [HEART] = heart, [PANE] = pane, [MASK] = mask, [SLAB] = slab, [MATRIX] = matrix, [PROTO] = proto,
};
// Most of it is there: nobody filled the place with something else
static bool there(int f) {
    int bone = 0;
    for (int i = -2; i <= 2; i++)
        for (int j = -2; j <= 2; j++) bone += grains_at(fossil[f].x + i * fossil[f].w / 7, fossil[f].y + j * fossil[f].h / 7) == G_BONE;
    return bone > 14;
}

// ---- SLAM: the last picture of the comic of Hacker Hotel 2020, by hand

#define DOOR 757  // his row
enum { HIS = 46, HERS = 96, SAYS = 126, BIG = 212, THIRD = 238, LIGHT = 274, LATEST = 306 };
#define HOLE_X 246  // an empty place in the earth there, and who lives in it
#define HOLE_Y 806
static int  dark, after;
static bool shut;

typedef int16_t spot_t[2];
static void blob(int x, int y, float r) {
    const int n = (int)r + 1;
    for (int j = -n; j <= n; j++)
        for (int i = -n; i <= n; i++)
            if ((float)(i * i + j * j) <= r * r && x + i >= 0 && x + i < SCREEN_W && y + j >= 0 && y + j < SCREEN_H) out[(y + j) * SCREEN_W + x + i] = 0xFFFF;
}
static int wobble(int n) {  // the hand that draws it again, twelve times a second
    const uint32_t h = (uint32_t)(n * 7919 + dark / 5 * 104729) * 2654435761u;
    return (int)(h >> 29) % 3 - 1;
}
static void stroke(const spot_t* p, int n, float size, int x, int y, float thick, int seed_) {
    float x0 = 0, y0 = 0;
    for (int i = 0; i < n; i++) {
        const float x1 = (float)x + (float)p[i][0] * size + (float)wobble(seed_ + i) * 0.6f, y1 = (float)y + (float)p[i][1] * size + (float)wobble(seed_ + i + 50) * 0.6f;
        const int   m  = i == 0 ? -1 : (int)(fabsf(x1 - x0) > fabsf(y1 - y0) ? fabsf(x1 - x0) : fabsf(y1 - y0)) + 1;
        for (int k = 0; k <= m; k++) blob((int)lrintf(x0 + (x1 - x0) * (float)k / (float)m), (int)lrintf(y0 + (y1 - y0) * (float)k / (float)m), thick);
        x0 = x1, y0 = y1;
    }
}
#define STROKE(SIZE, X, Y, THICK, SEED, ...) stroke((const spot_t[]){__VA_ARGS__}, COUNT(((const spot_t[]){__VA_ARGS__})), SIZE, X, Y, THICK, SEED)
static void slam(int x, int y) {
    STROKE(0.5f, x, y, 3.2f, 1, {132, 107}, {106, 110}, {98, 125}, {106, 138}, {134, 138}, {164, 132}, {177, 137}, {164, 155}, {142, 170}, {119, 174});
    STROKE(0.5f, x, y, 3.2f, 21, {172, 75}, {184, 105}, {198, 138}, {217, 115});
    STROKE(0.5f, x, y, 3.2f, 31, {232, 115}, {236, 85}, {240, 57}, {259, 75}, {282, 93});
    STROKE(0.5f, x, y, 2.6f, 41, {234, 102}, {260, 85});
    STROKE(0.5f, x, y, 3.2f, 51, {292, 85}, {286, 68}, {292, 42}, {310, 60}, {322, 38}, {338, 22}, {348, 50}, {350, 82});
}
static void burst(int x, int y) {
    STROKE(0.5f, x, y, 1.6f, 61, {12, 112}, {68, 113});
    STROKE(0.5f, x, y, 1.6f, 63, {0, 167}, {59, 155});
    STROKE(0.5f, x, y, 1.6f, 65, {11, 225}, {66, 198});
    STROKE(0.5f, x, y, 1.6f, 67, {77, 264}, {68, 306});
    STROKE(0.5f, x, y, 1.6f, 69, {145, 243}, {145, 297});
    STROKE(0.5f, x, y, 1.6f, 71, {222, 233}, {225, 266});
    STROKE(0.5f, x, y, 1.9f, 73, {302, 213}, {326, 231});
    STROKE(0.5f, x, y, 1.6f, 75, {366, 168}, {381, 176}, {397, 176});
    STROKE(0.5f, x, y, 1.6f, 78, {397, 123}, {449, 124});
    STROKE(0.5f, x, y, 1.6f, 80, {414, 58}, {434, 65}, {465, 64});
    STROKE(0.5f, x, y, 1.6f, 83, {399, 41}, {450, 30});
    STROKE(0.5f, x, y, 2.0f, 85, {384, 20}, {394, 8}, {411, 0});
}
static void off_and_on(int x, int y) {
    static const char big[] = "OFF AND ON?";
    for (int i = 0; big[i]; i++) {
        const uint8_t* bits = term_bits(big[i]);
        const int      dx = wobble(101 + i), dy = wobble(121 + i);
        for (int a = 0; a < 8; a++)
            for (int b = 0; b < 8; b++)
                for (int k = 0; (bits[a] >> b & 1) && k < 9; k++) {
                    const int u = x + (i * 8 + a) * 3 + dx + k % 3, v = y + b * 3 + dy + k / 3;
                    if (u >= 0 && u < SCREEN_W && v >= 0 && v < SCREEN_H) out[v * SCREEN_W + u] = 0xFFFF;
                }
    }
}
// An egg of light, wider below, that leans a little; open 0 to 1
static void eye(int x, int y, float rx, float ry, float lean, float open) {
    ry = ry * open < 1 ? 0.7f : ry * open;
    for (int j = -(int)ry - 1; j <= (int)ry + 1; j++)
        for (int i = -(int)rx - 3; i <= (int)rx + 3; i++) {
            const float v = (float)j / ry, u = ((float)i + lean * (float)j) / (rx * (1 + 0.18f * v));
            if (u * u + v * v <= 1 && x + i >= 0 && x + i < SCREEN_W && y + j >= 0 && y + j < SCREEN_H) out[(y + j) * SCREEN_W + x + i] = 0xFFFF;
        }
}
static float lids(int t, int from, int b1, int b2) {  // they open, and they shut for a moment twice
    const float o = ease((float)(t - from) / 5);
    return (t >= b1 && t < b1 + 5) || (t >= b2 && t < b2 + 5) ? 0 : o;
}
static void third(int t) {  // who is that
    const int x = HOLE_X, y = HOLE_Y - cam;
    const float o = lids(t, 0, 14, 62);
    eye(x, y, 2.2f, 5, 0.1f, o), eye(x + 13, y + 7, 1.6f, 3.4f, 0.1f, o);
    if (o > 0.5f) blob(x + 5, y + 9, 1.2f), STROKE(1, x - 4, y + 13, 0.8f, 181, {0, 0}, {5, 1});
}

void wake_night(uint16_t* screen) {
    int x, y;
    if (!badger_where(&x, &y)) x = SCREEN_W / 2, y = cam + 130;
    out = screen;
    memset(screen, 0, SCREEN_W * SCREEN_H * sizeof(*screen));
    y -= cam;
    const int t = dark;
    if (t < 84) {
        const int far = t < 22 ? (22 - t) / 3 + 1 : 0, sx = t / 2 & 1 ? far : -far, sy = t / 3 & 1 ? far / 2 : -far;
        if (t > 2) slam(8 + sx, 8 + sy);
        if (t > 5 && t < 62) burst(8 + sx, 8 + sy);
    }
    if (t >= HIS) {  // one big, one small: his head is to one side
        const float o = lids(t, HIS, 108, 256), wide = t >= BIG ? 1.22f : 1;
        eye(x + 20, y - 12, 8.5f * wide, 12.5f * wide, 0.22f, o), eye(x + 45, y + 4, 6.2f * wide, 7.4f * wide, 0.3f, o);
        const int up = t >= BIG ? 4 : 0;
        if (o > 0.5f) STROKE(1, x + 16, y - 32 - up, 1.3f, 191, {0, 2}, {8, 1}, {15, -2}), STROKE(1, x + 58 + up, y - 11 - up / 2, 1.3f, 195, {1, 0}, {-1, 4}, {-1, 8}, {1, 12}, {4, 15});
    }
    if (t >= HERS) {  // hers. But she is not here yet
        const float o = lids(t, HERS, 160, 256);
        eye(x - 14, y + 32, 3.8f, 4, 0, o), eye(x - 32, y + 41, 3.1f, 4.2f, 0.1f, o);
        if (o > 0.5f) STROKE(1, x - 20, y + 23, 0.9f, 201, {0, 0}, {7, 1}), STROKE(1, x - 39, y + 34, 0.9f, 203, {2, 0}, {0, 7});
    }
    if (t >= THIRD) third(t - THIRD);
    const bool typed = term_line()[0] != '\0';  // then the upper half is for that
    const int  low = typed ? 170 : 0;
    static const char says[] = "have you tried turning it";
    for (int i = 0; t >= SAYS && says[i]; i++) term_glyph(screen, says[i], 40 + i * 8, 34 + low, 0xDEFB);
    for (int i = 0; i < 3 && t >= SAYS + 28 + i * 13; i++) term_glyph(screen, '.', 240 + i * 8, 34 + low, 0xDEFB);
    if (t >= BIG) {
        const int far = t < BIG + 14 ? (BIG + 14 - t) / 3 : 0;
        off_and_on(68 + (t & 2 ? far : -far), 46 + (low != 0 ? 144 : 0) + (t & 1 ? far : 0));
    }
    if (typed) term_draw_typed(screen);
}

// ----

void wake_reset(void) {
    memset(awake, 0, sizeof(awake));
    dark = after = 0, shut = false;
    sound_dark(0), sound_swap(false);
}
bool wake_dark(void) {
    return dark > 0;
}
static void night_step(void) {
    static int was;
    const int  beat = sound_step() < 0 ? 0 : sound_step() / 4;
    dark++;
    if (dark == BIG) sound_event(SOUND_SLAM);
    if (dark == BIG - 26) sound_event(SOUND_DROP);
    const bool open = dark >= HIS && !(dark >= 108 && dark < 113) && !(dark >= 256 && dark < 261);
    if ((dark >= LIGHT && (beat != was || sound_step() < 0)) || dark > LATEST) dark = 0, after = 1;  // on the beat
    was = beat;
    sound_dark(dark == 0 ? 0 : open ? 2 : 1);
}
void wake_step(int camera) {
    int x, y, was = deep;
    cam = camera;
    if (dark > 0) {
        night_step();
        return;
    }
    if (after > 0 && ++after > 70) after = 0;
    const bool here = badger_where(&x, &y);
    if (here) deep = y;
    if (here && y < 130)  // he starts again: so do they
        for (int f = 0; f < FOSSILS; f++)
            if (awake[f] < 0) awake[f] = 0;
    if (here && !shut && was < DOOR && y >= DOOR && y < DOOR + 60 && y - camera > 60 && y - camera < 190 && !badger_resting() && there(CAT)) {
        shut = true, dark = 1;
        sound_dark(1);
        sound_event(SOUND_SLAM);
        return;
    }
    for (int f = 0; f < FOSSILS; f++) {
        if (awake[f] > 0) {
            if (++awake[f] > fossil[f].frames || !there(f)) awake[f] = -1;
            continue;
        }
        if (!here || awake[f] < 0 || was >= y || y < fossil[f].at || y > fossil[f].at + 60 || !there(f)) continue;
        awake[f] = 1;
        sound_found(fossil[f].led);
    }
    sound_swap(awake[SLAB] > 0);
}
void wake_draw(uint16_t* screen, int camera) {
    out = screen, cam = camera;
    if (mini == NULL) mini = plat_alloc(MINI_H * sizeof(*mini));
    for (int f = 0; f < FOSSILS; f++) {
        if (awake[f] <= 0 || fossil[f].y + 100 < camera || fossil[f].y - 100 > camera + SCREEN_H) continue;
        aim(f);
        does[f](awake[f]);
    }
}
void wake_after(uint16_t* screen, int camera) {
    out = screen, cam = camera;
    // the light is on, and in that hole somebody was late
    if (after > 0 && grains_at(HOLE_X, HOLE_Y) == G_AIR) third(after > 34 && after < 40 ? 14 : 20);
    if (!mini_wanted()) return;
    for (int j = 0; j < MINI_H; j++)
        for (int i = 0; i < MINI_W; i++) mini[j][i] = screen[(j * 6 + 3) * SCREEN_W + 2 + i * 6];
}
