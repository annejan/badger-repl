// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Ten years of badge.team as layers in the ground. The badges and their years
// come from the badge.team website; the fossils are drawn here, by hand, after
// its pictures, or from a badge's own board files. 2018 and 2021 have no badge
// there, so they have no layer. Nor has 2023: its Hacker Hotel badge, Anesidora,
// was made by Anesidora Corporation, not by badge.team. WICCON 2024 is badge.team's,
// and lies in 2024 next to that year's Hacker Hotel.

#include "history.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "extmod/font_petme128_8x8.h"
#include "cave.h"
#include "grains.h"
#include "plat.h"

#ifndef OWN_GROUND
const layer_t layers[LAYERS + 1] = {
    {2027, 96, {0x24160E, 0x6A4628}, 0x8C6838, {0x3C342E, 0xA89C88}, {0x32241A, 0xF0E0BC}, {0x8CB040, 0xD02818}},
    {2026, 152, {0x4A2812, 0x9A5E2E}, 0xC89050, {0x40352E, 0xC4B49C}, {0x2C1A10, 0xF6E6C4}, {0xE8B090, 0xB02818}},
    {2025, 282, {0x5A3C14, 0xB08038}, 0xE0B860, {0x443C30, 0xD4C8A4}, {0x241A10, 0xFAF0D4}, {0xF0C030, 0xE86040}},
    {2024, 408, {0x4C1E14, 0xA04C2E}, 0xD88858, {0x40302C, 0xCCB0A4}, {0x28140E, 0xF6E8D4}, {0xD8A848, 0x7A3CB0}},
    {2022, 630, {0x281838, 0x644080}, 0x9C78B8, {0x2C2838, 0xB0ACC8}, {0x140C1C, 0xECE6EC}, {0x8828A8, 0xF0C050}},
    {2020, 734, {0x1A2040, 0x46588C}, 0x7C90C0, {0x282C3C, 0xA8B4CC}, {0x0C1018, 0xE8ECF0}, {0xE0A818, 0xC82838}},
    {2019, 886, {0x0C2830, 0x2C6870}, 0x68A8A0, {0x20302E, 0x9CBCB8}, {0x08141A, 0xE4F0EC}, {0xD02C3C, 0x5C48B8}},
    {2017, 1038, {0x0A1020, 0x283C60}, 0x50709C, {0x1C2438, 0x80A8CC}, {0x060A14, 0xE8F2FA}, {0x2C60B0, 0x30B8D0}},
    {0, WORLD_H, {0, 0}, 0, {0, 0}, {0, 0}, {0, 0}},
};
#endif

static uint32_t luck;
static int dice(int n) {
    luck = luck * 1664525u + 1013904223u;
    return (int)((luck >> 8) % (unsigned)n);
}

// ---- A fossil is drawn here first, then turned and laid in the ground ----

#define PLATE 128
static uint8_t (*plate)[PLATE];
enum { NOTHING = G_AIR };  // the ground shows
#define BONE(S)  ((S) << 4 | G_BONE)     // 0 dark to 7 light
#define STAIN(S) ((8 + (S)) << 4 | G_BONE)  // 0 to 3: the first colour of the layer
#define OTHER(S) ((12 + (S)) << 4 | G_BONE)
#define ROCK(S)  ((S) << 4 | G_STONE)
#define BLUE(S)  ((S) << 4 | G_CRYSTAL)  // 0 dark to 7 light: no layer has a blue of its own
#define COUNT(A) ((int)(sizeof(A) / sizeof((A)[0])))
typedef int8_t spot_t[2];

static void dot(int tone, int x, int y) {
    if (x >= 0 && y >= 0 && x < PLATE && y < PLATE) plate[y][x] = (uint8_t)tone;
}
static void box(int tone, int x, int y, int w, int h) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) dot(tone, i, j);
}
static void frame(int tone, int x, int y, int w, int h) {
    box(tone, x, y, w, 1), box(tone, x, y + h - 1, w, 1), box(tone, x, y, 1, h), box(tone, x + w - 1, y, 1, h);
}
static void oval(int tone, float x, float y, float rx, float ry) {
    for (int j = (int)(y - ry); j <= (int)(y + ry) + 1; j++)
        for (int i = (int)(x - rx); i <= (int)(x + rx) + 1; i++) {
            const float u = ((float)i - x) / rx, v = ((float)j - y) / ry;
            if (u * u + v * v <= 1) dot(tone, i, j);
        }
}
static void disc(int tone, float x, float y, float r) {
    oval(tone, x, y, r, r);
}
static void ring(int tone, float x, float y, float r, float thick) {
    for (int j = (int)(y - r); j <= (int)(y + r) + 1; j++)
        for (int i = (int)(x - r); i <= (int)(x + r) + 1; i++) {
            const float d = ((float)i - x) * ((float)i - x) + ((float)j - y) * ((float)j - y);
            if (d <= r * r && d >= (r - thick) * (r - thick)) dot(tone, i, j);
        }
}
static void line(int tone, float x0, float y0, float x1, float y1, float thick) {
    const float dx = x1 - x0, dy = y1 - y0;
    const int   n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) + 1;
    for (int i = 0; i <= n; i++) {
        const float x = x0 + dx * (float)i / (float)n, y = y0 + dy * (float)i / (float)n;
        if (thick <= 1) dot(tone, (int)(x + 0.5f), (int)(y + 0.5f));
        else disc(tone, x, y, thick / 2);
    }
}
static void path(int tone, const spot_t* p, int n, float thick, bool round) {
    for (int i = 0; i + 1 < n; i++) line(tone, p[i][0], p[i][1], p[i + 1][0], p[i + 1][1], thick);
    if (round) line(tone, p[n - 1][0], p[n - 1][1], p[0][0], p[0][1], thick);
}
static void shape(int tone, const spot_t* p, int n) {
    for (int y = 0; y < PLATE; y++) {
        bool turn[PLATE + 1] = {false};  // where an edge is crossed
        for (int i = 0, j = n - 1; i < n; j = i++) {
            if ((p[i][1] > y) == (p[j][1] > y)) continue;
            const int x = (int)ceilf((float)((p[j][0] - p[i][0]) * (y - p[i][1])) / (float)(p[j][1] - p[i][1]) + p[i][0]);
            if (x >= 0 && x <= PLATE) turn[x] = !turn[x];
        }
        for (int x = 0, in = 0; x < PLATE; x++)
            if (in ^= turn[x]) plate[y][x] = (uint8_t)tone;
    }
}
// From the inside out, turns times round
static void curl(int tone, float x, float y, float r, float from, float turns, float thick) {
    const int n = (int)(r * (turns < 0 ? -turns : turns) * 5);
    for (int i = n / 8; i <= n; i++) {
        const float a = from + turns * 6.2832f * (float)(i - n) / (float)n, d = r * (float)i / (float)n;
        if (thick <= 1) dot(tone, (int)(x + d * cosf(a) + 0.5f), (int)(y + d * sinf(a) + 0.5f));
        else disc(tone, x + d * cosf(a), y + d * sinf(a), thick / 2);
    }
}
static bool ink(char c, int i, int j) {
    return c > 32 && c < 127 && font_petme128_8x8[(c - 32) * 8 + i] >> j & 1;
}
static void print(int tone, const char* t, int x, int y) {
    for (; *t; t++, x += 8)
        for (int k = 0; k < 64; k++)
            if (ink(*t, k & 7, k >> 3)) dot(tone, x + (k & 7), y + (k >> 3));
}
// Letters of 3 x 5 for what is written small on a badge
static void tiny(int tone, const char* t, int x, int y) {
    static const char     have[] = "0123456789ABCDEHKLMNORSTZ+";
    static const uint16_t is[]   = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071122, 075757, 075717, 025755, 065656, 034443, 065556,
                                    074647, 055755, 055655, 044447, 057755, 065555, 025552, 065655, 034216, 072222, 071247, 002720};
    for (; *t; t++, x += 4) {
        const char* at = strchr(have, *t);
        if (at == NULL) continue;
        for (int k = 0; k < 15; k++)
            if (is[at - have] >> (14 - k) & 1) dot(tone, x + k % 3, y + k / 3);
    }
}

// floorf() for what fits in an int, the same to the bit; newlib's is a call
static inline int ifloor(float f) {
    const int i = (int)f;
    return (float)i > f ? i - 1 : i;
}
// The waves in the wear are the same for every fossil: each spot is worked out
// once, the first time a fossil lies on it. INT8_MIN: not yet
#define WAVE 77  // the largest r in lay(): sha(), 111 by 100
static int8_t (*wave)[2 * WAVE + 1];
static int ripple(int i, int j) {
    const float fi = (float)i, fj = (float)j;
    if (i < -WAVE || j < -WAVE || i > WAVE || j > WAVE) return (int)(16 * sinf(fi * 0.21f + fj * 0.13f) * sinf(fj * 0.17f - fi * 0.09f));
    if (wave == NULL) wave = plat_alloc(sizeof(*wave) * (2 * WAVE + 1)), memset(wave, INT8_MIN, sizeof(*wave) * (2 * WAVE + 1));
    int8_t* at = &wave[j + WAVE][i + WAVE];
    if (*at == INT8_MIN) *at = (int8_t)(int)(16 * sinf(fi * 0.21f + fj * 0.13f) * sinf(fj * 0.17f - fi * 0.09f));
    return *at;
}

// Into the ground, its middle at x, y. Edges that face the light are lighter,
// and time took a grain here and there. lay() says where and lays it at once;
// in history_fill() lay_band() lays it later, a third at a time, so that the
// picture goes on in between
#define BANDS 3
static struct {
    int   w, h, x, y, r, worn;
    float c, s;
} job;
static bool later;  // history_fill() lays it in steps
static void lay_band(int band);
static void lay(int w, int h, int x, int y, float turn, int worn) {
    job.w = w, job.h = h, job.x = x, job.y = y, job.worn = worn;
    job.c = cosf(turn), job.s = sinf(turn);
    job.r = (int)(sqrtf((float)(w * w + h * h)) / 2) + 3;
    if (!later)
        for (int b = 0; b < BANDS; b++) lay_band(b);
}
static void lay_band(int band) {
    const int   w = job.w, h = job.h, x = job.x, y = job.y, r = job.r, worn = job.worn;
    const float c = job.c, s = job.s;
#define PLATE_AT(I, J) ((I) < 0 || (J) < 0 || (I) >= PLATE || (J) >= PLATE ? NOTHING : plate[J][I])
    for (int j = -r + band * (2 * r + 1) / BANDS; j < -r + (band + 1) * (2 * r + 1) / BANDS; j++)
        for (int i = -r; i <= r; i++) {
            const float fi = (float)i, fj = (float)j;
            const int   u = ifloor(c * fi + s * fj + (float)w / 2 + 0.5f), v = ifloor(c * fj - s * fi + (float)h / 2 + 0.5f);
            const int   tone = PLATE_AT(u, v);
            if (tone == NOTHING) {  // its shadow in the earth
                if ((PLATE_AT(u - 1, v - 1) != NOTHING || PLATE_AT(u - 2, v - 2) != NOTHING) && grains_at(x + i, y + j) != G_AIR && grains_at(x + i, y + j) != G_CRYSTAL) grains_put(G_BONE, 0, x + i, y + j);
                continue;
            }
            int shade = tone >> 4, low = (tone & 15) == G_STONE ? 0 : shade < 8 ? 0 : shade & 12, top = (tone & 15) == G_STONE ? 15 : shade < 8 ? 7 : low + 3;
            if (PLATE_AT(u - 1, v - 1) == NOTHING) shade++;
            if (PLATE_AT(u + 1, v + 1) == NOTHING) shade--;
            const int d = dice(100) + ripple(i, j) + 8;
            if (d < worn) shade -= 1 + (d & 1);
            else if (d > 112) shade++;
            if (d < worn - 14) continue;  // earth in it
            grains_put(tone & 15, shade < low ? low : shade > top ? top : shade, x + i, y + j);
        }
    if (band == BANDS - 1) memset(plate, NOTHING, PLATE * PLATE);
}

// ---- The badges ----

static void konsool(int x, int y, float turn) {
    static const spot_t edge[] = {{4, 0}, {86, 0}, {90, 4}, {90, 60}, {86, 65}, {86, 77}, {90, 82}, {90, 98}, {86, 102}, {72, 102}, {68, 99}, {22, 99}, {18, 102}, {4, 102}, {0, 98}, {0, 82}, {4, 77}, {4, 65}, {0, 60}, {0, 4}};
    shape(STAIN(2), edge, COUNT(edge));
    path(STAIN(3), edge, COUNT(edge), 1, true);
    box(BONE(6), 5, 3, 80, 52), box(BONE(6), 8, 55, 74, 40);
    box(BONE(1), 22, 1, 46, 2);
    for (int i = 0; i < 3; i++) box(BONE(2), 9, 4 + i * 2, 12, 1), box(BONE(2), 69, 4 + i * 2, 12, 1);
    for (int i = 0; i < 4; i++) line(BONE(1), 81, 14 + i * 6, 84, 11 + i * 6, 2);
    box(STAIN(3), 9, 10, 70, 44);
    box(BONE(0), 11, 12, 66, 40);
    disc(OTHER(3), 44, 31, 16);  // the sun over the hills
    for (int i = 0; i < 4; i++) box(BONE(0), 26, 30 + i * 4, 37, 1 + (i > 1));
    for (int i = 0; i < 66; i++) {
        const int hill = 42 - (i < 12 ? i / 2 : i < 24 ? (24 - i) / 2 : i < 33 ? i - 24 : i < 44 ? (44 - i) * 4 / 5 : i < 56 ? (i - 44) / 2 : (66 - i) / 2);
        box(STAIN(0), 11 + i, hill, 1, 43 - hill);
    }
    box(OTHER(0), 11, 43, 66, 9);
    for (int i = -5; i <= 5; i++) line(OTHER(2), 44 + (float)i * 4, 43, 44 + (float)i * 9 > 76 ? 76 : 44 + (float)i * 9 < 11 ? 11 : 44 + (float)i * 9, 51, 1);
    box(OTHER(3), 11, 43, 66, 1), box(OTHER(2), 11, 47, 66, 1);
    for (int i = 0; i < 8; i++) box(i == 3 ? BONE(4) : BONE(1), 12 + i * 8 + (i > 3), 57, 7, 5);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 11; i++) box(BONE(1), 12 + i * 6, 64 + j * 6, 5, 5), dot(BONE(5), 14 + i * 6, 66 + j * 6);
    for (int i = 0; i < 11; i++)
        if (i < 3 || i > 6) box(BONE(1), 12 + i * 6, 88, 5, 5);
    box(BONE(1), 30, 88, 23, 5);
    lay(90, 102, x, y, turn, 14);
}
static void egg(int x, int y, float turn) {
    for (int in = 0; in < 3; in++)
        for (int j = in * 2; j < 104 - in * 2; j++) {
            const float v = ((float)j - 60) / (j < 60 ? 60.f : 44.f), half = 39 * sqrtf(1 - v * v < 0 ? 0 : 1 - v * v) * (j < 60 ? 0.97f + 0.03f * v : 1) - (float)in * 1.3f;
            if (half > 0) box(in == 0 ? BONE(6) : in == 1 ? BONE(1) : STAIN(2), 40 - (int)half, j, 2 * (int)half + 1, 1);
        }
    disc(BONE(2), 40, 9, 4), disc(NOTHING, 40, 9, 2.5f);
    ring(BONE(6), 28, 18, 7, 1.2f);
    line(BONE(2), 23, 25, 27, 17, 2), line(BONE(2), 27, 17, 34, 14, 1), line(BONE(2), 27, 18, 33, 20, 1);  // the bird
    line(BONE(2), 53, 17, 64, 29, 6), line(BONE(6), 53, 17, 64, 29, 1);
    box(BONE(1), 20, 32, 40, 43), box(BONE(7), 22, 34, 36, 36);  // the paper
    // a small one that just came out of its egg, in black and red
    disc(BONE(0), 40, 48, 8), disc(BONE(7), 37, 47, 1.6f), disc(BONE(7), 43, 47, 1.6f), dot(BONE(0), 37, 47), dot(BONE(0), 43, 47);
    line(BONE(7), 38, 52, 42, 52, 1);
    line(BONE(0), 34, 42, 32, 38, 2), line(BONE(0), 46, 42, 48, 38, 2);
    for (int i = 0; i < 6; i++) line(OTHER(2), 29 + (float)i * 4, i & 1 ? 57 : 53, 33 + (float)i * 4, i & 1 ? 53 : 57, 1.6f);
    oval(OTHER(2), 41, 60, 12, 6), box(OTHER(2), 29, 57, 25, 3);
    for (int i = 0; i < 6; i++) box(BONE(0), 24 + i * 6, 72, 3, 1);
    box(BONE(1), 28, 78, 22, 4), box(NOTHING, 29, 79, 20, 2);
    disc(BONE(5), 18, 84, 5.5f), disc(BONE(1), 18, 84, 3);
    line(BONE(1), 54, 86, 57, 83, 8), line(BONE(1), 64, 77, 66, 75, 8);
    disc(BONE(4), 55.5f, 84.5f, 2), disc(BONE(4), 65, 76, 2);
    for (int i = 0; i < 9; i++) box(BONE(2), 29 + i * 3, 95, 1, 6);
    box(BONE(1), 8, 34, 5, 9), box(BONE(6), 10, 37, 3, 3);
    disc(STAIN(0), 6, 49, 2), disc(STAIN(0), 72, 49, 2), disc(STAIN(0), 72, 84, 2);
    for (int i = 0; i < 4; i++) line(BONE(2), 10, 60 + (float)i * 4, 17, 64 + (float)i * 3, 1), line(BONE(2), 66, 58 + (float)i * 3, 71, 55 + (float)i * 4, 1);
    lay(80, 104, x, y, turn, 12);
}
static void telegraph(int x, int y, float turn) {
    static const spot_t gem[] = {{42, 40}, {64, 71}, {42, 103}, {20, 71}};
    static const spot_t in[]  = {{42, 47}, {59, 71}, {42, 96}, {25, 71}};
    box(BONE(5), 4, 0, 76, 51), frame(STAIN(2), 4, 0, 76, 51);
    disc(STAIN(3), 8, 4, 3), disc(STAIN(3), 75, 4, 3), ring(BONE(1), 64, 4, 3, 1.2f);
    box(STAIN(2), 4, 7, 68, 33), box(BONE(7), 6, 9, 62, 29), box(STAIN(3), 74, 16, 5, 14);
    tiny(BONE(0), "HACKER", 12, 13), tiny(BONE(0), "HOTEL", 36, 20), tiny(OTHER(2), "2024", 27, 29);
    box(BONE(1), 67, 43, 7, 5);
    for (int k = 0; k < 2; k++) {
        const float m = k ? 1 : -1, c = 42;
        disc(BONE(5), c + m * 31, 83, 11), curl(BONE(1), c + m * 31, 83, 10, k ? -1.6f : -1.5f, m * 2.2f, 1.5f);
        disc(BONE(5), c + m * 31, 56, 6), curl(BONE(1), c + m * 31, 56, 5, 1.6f, m * -1.5f, 1.2f);
        line(BONE(5), c + m * 33, 61, c + m * 24, 74, 3), line(STAIN(2), c + m * 35, 63, c + m * 27, 73, 1);
    }
    box(STAIN(2), 0, 94, 84, 2), box(BONE(5), 0, 96, 84, 4), box(STAIN(1), 0, 100, 84, 2);
    for (int i = 0; i < 5; i++) disc(BONE(5), 12 + (float)i * 15, 103, 3), disc(BONE(1), 12 + (float)i * 15, 103, 1.2f);
    shape(BONE(6), gem, 4), path(BONE(1), gem, 4, 1.6f, true), path(STAIN(1), in, 4, 1, true);
    for (int j = -3; j <= 3; j++)
        for (int i = -3; i <= 3; i++)
            if (j != 0 && (i + j) % 2 == 0 && (i < 0 ? -i : i) + (j < 0 ? -j : j) <= 4) disc(STAIN(0), 42 + (float)i * 4.2f, 71 + (float)j * 6.f, 1.5f);
    line(BONE(0), 26, 71, 58, 71, 1);
    for (int i = 0; i < 5; i++) line(BONE(0), 30 + (float)i * 6, 68 + (float)(i & 1) * 2, 30 + (float)i * 6 + (i & 1 ? -2 : 2), 74 - (float)(i & 1) * 2, 1);
    lay(84, 106, x, y, turn, 12);
}
static void wiccon(int x, int y, float turn) {
    // WICCON 2024: a cat's head that keeps your add-ons safe, with room for a name and
    // seven SAO headers; the social battery sits on the one between the ears. Blue and
    // white, as the real one; the battery is purple, printed in gold
    static const spot_t edge[]  = {{15, 0}, {6, 19}, {3, 32}, {1, 44}, {0, 52}, {2, 60}, {7, 66}, {15, 69}, {28, 73}, {34, 77}, {44, 80}, {54, 77}, {60, 73}, {73, 69}, {81, 66}, {86, 60},
                                   {88, 52}, {87, 44}, {85, 32}, {82, 19}, {73, 0}, {69, 2}, {65, 10}, {61, 18}, {59, 19}, {44, 18}, {29, 19}, {27, 18}, {23, 10}, {19, 2}};
    static const spot_t tag[]   = {{4, 33}, {2, 44}, {1, 52}, {3, 59}, {8, 65}, {16, 68}, {72, 68}, {80, 65}, {85, 59}, {87, 52}, {86, 44}, {84, 33}};
    static const spot_t sao[]   = {{19, 29}, {69, 29}, {12, 61}, {76, 61}, {44, 75}};
    static const spot_t cells[] = {{28, 19}, {34, 19}, {40, 19}, {46, 19}, {52, 19}};
    shape(BLUE(3), edge, COUNT(edge)), path(BLUE(1), edge, COUNT(edge), 1, true);
    shape(BONE(7), tag, COUNT(tag));
    disc(NOTHING, 15, 7, 2), disc(NOTHING, 73, 7, 2);  // for the lanyard
    for (int i = 0; i < COUNT(sao); i++) box(BONE(0), sao[i][0] - 3, sao[i][1] - 2, 7, 4), box(BONE(5), sao[i][0] - 2, sao[i][1] - 1, 5, 2);
    line(BLUE(6), 9, 15, 13, 11, 2), line(BLUE(6), 75, 11, 79, 15, 2);
    // its owner's name in permanent marker: "Anus", in Permanent Marker (Font Diner,
    // Apache-2.0), the letters badge.team writes with; drawn once at 22 points
    static const char* const name[] = {
        "         ##",
        "        ####",
        "       ######",
        "     ########       ##    ##           #      #######",
        "     ########      ####   ### #        ##   #########",
        "    #########      ####  #### ##      ### ############",
        "    #########      ####  #######      #########",
        "   #####  ####    #####  ### ####     ##########",
        "   ####   #####   #####  ### ####    #### #######",
        "  ############## ###### #### ###     ####   ######",
        "  ############## ###### #### ###    ####        ##",
        " ############## ###########  ###  #####        ###",
        " ####  ##  #### ###########  #########        ####",
        " ####     ##### #### ######   ########    #######",
        " ###      ####  ###   ####    #######     ######",
        " ###       ##    ##    ##      ####       #####",
        "",
    };
    for (int j = 0; j < COUNT(name); j++)
        for (int i = 0; name[j][i]; i++)
            if (name[j][i] == '#') dot(BONE(0), 17 + i, 39 + j);
    // the social battery, + to the right: purple, printed in gold
    box(OTHER(1), 24, 14, 37, 21), frame(STAIN(3), 24, 14, 37, 21), box(OTHER(1), 61, 20, 4, 9), frame(STAIN(3), 61, 20, 4, 9);
    box(STAIN(2), 28, 15, 29, 2), box(STAIN(2), 28, 32, 29, 2), ring(STAIN(3), 59, 24.5f, 5, 1.2f);
    for (int i = 0; i < COUNT(cells); i++) frame(STAIN(3), cells[i][0], cells[i][1], 5, 11), box(OTHER(i < 2 ? 3 : 2), cells[i][0] + 1, cells[i][1] + 1, 3, 9);
    lay(88, 80, x, y, turn, 12);
}
static void mch(int x, int y, float turn) {
    static const spot_t edge[] = {{1, 33}, {6, 26}, {13, 20}, {13, 13}, {18, 10}, {16, 6}, {30, 4}, {35, 4}, {39, 1}, {44, 1}, {47, 6}, {44, 12}, {53, 11}, {62, 7}, {69, 2}, {77, 3}, {82, 8}, {87, 5}, {95, 6}, {99, 12}, {97, 19},
                                  {95, 22}, {103, 28}, {109, 35}, {111, 46}, {110, 58}, {103, 66}, {88, 71}, {73, 73}, {56, 73}, {37, 71}, {22, 66}, {9, 63}, {2, 55}, {0, 42}};
    static const spot_t hole[] = {{43, 17}, {49, 14}, {62, 13}, {73, 13}, {80, 18}, {66, 17}, {55, 18}};
    static const spot_t kite[] = {{17, 6}, {30, 5}, {42, 17}, {25, 17}};
    shape(STAIN(1), edge, COUNT(edge));
    path(OTHER(2), edge, COUNT(edge), 2, true);
    shape(NOTHING, hole, COUNT(hole)), path(OTHER(2), hole, COUNT(hole), 1, true);
    curl(OTHER(3), 40, 8, 6, 0.5f, -1.6f, 1.5f), curl(OTHER(3), 91, 13, 6, 2.4f, 1.6f, 1.5f), curl(OTHER(3), 73, 8, 5, 0.3f, 1.4f, 1.2f);
    curl(OTHER(3), 98, 27, 5, 2.f, 1.5f, 1.2f), curl(OTHER(3), 15, 23, 4, 4.f, -1.4f, 1.2f), curl(OTHER(2), 105, 42, 4, 1.5f, 1.4f, 1), curl(OTHER(2), 104, 54, 4, 1.5f, 1.4f, 1);
    line(OTHER(2), 47, 8, 62, 12, 1), line(OTHER(2), 62, 12, 74, 5, 1), line(OTHER(2), 74, 13, 84, 18, 2);
    path(BONE(7), kite, 4, 1, true), line(BONE(6), 17, 6, 42, 17, 1), line(BONE(6), 30, 5, 25, 17, 1);
    for (int i = 0; i < 4; i++) disc(BONE(7), kite[i][0], kite[i][1], 1.5f);
    line(BONE(6), 42, 17, 80, 18, 1), line(BONE(6), 80, 18, 85, 27, 1), line(BONE(6), 85, 27, 84, 45, 1);
    box(BONE(0), 33, 23, 46, 33), box(BONE(7), 34, 24, 41, 31);
    static const spot_t up[] = {{45, 29}, {54, 29}, {57, 36}, {41, 36}}, down[] = {{53, 43}, {68, 43}, {64, 50}, {57, 50}};
    shape(STAIN(3), up, 4), shape(STAIN(3), down, 4);
    box(STAIN(1), 39, 36, 31, 8), tiny(OTHER(3), "MCH2022", 41, 38);
    line(BONE(5), 17, 33, 17, 41, 1), line(BONE(6), 14, 37, 20, 37, 5), disc(BONE(1), 17, 37, 2);
    for (int i = 0; i < 4; i++) box(BONE(0), 38 + i * 10, 58, 5, 5), box(BONE(3), 39 + i * 10, 59, 3, 3);
    box(BONE(0), 87, 36, 5, 5), box(BONE(0), 95, 33, 5, 5), box(BONE(6), 79, 26, 4, 5);
    for (int i = 0; i < 3; i++) line(BONE(7), 95, 50 + (float)i * 2.5f, 101, 48 + (float)i * 2.5f, 1);
    for (int j = 0; j < 5; j++)
        for (int i = 0; i < 5 + j / 2; i++) dot(OTHER(1), 4 + i * 5 + (j & 1) * 2, 41 + j * 5), dot(OTHER(0), 5 + i * 5 + (j & 1) * 2, 42 + j * 5);
    // the animal that looks up along the line of the kite
    static const spot_t beast[] = {{85, 47}, {88, 46}, {92, 50}, {94, 57}, {98, 62}, {94, 66}, {84, 67}, {86, 60}, {84, 53}};
    path(OTHER(3), beast, COUNT(beast), 1, true), line(OTHER(2), 88, 56, 91, 64, 1), line(OTHER(2), 97, 63, 102, 56, 2);
    for (int i = 0; i < 5; i++) line(OTHER(2), 72, 68, 67 + (float)i * 3, 62 + (float)((i - 2) * (i - 2)), 1);
    lay(112, 74, x, y, turn, 8);
}
static void cat(int x, int y, float turn) {
    oval(STAIN(2), 31, 45, 31, 45);  // the wings
    for (int i = 0; i < 22; i++) {  // their feathers
        const float a = 0.4f + (float)i * 0.262f;
        line(BONE(0), 31 + 24 * cosf(a), 45 + 36 * sinf(a), 31 + 31 * cosf(a), 45 + 45 * sinf(a), 1);
    }
    oval(BONE(0), 31, 45, 24, 36), oval(STAIN(0), 31, 45, 22, 34);
    for (int i = 0; i < 26; i++) {
        const int x = 11 + dice(8) + (i & 1) * 30, w = 2 + dice(3);
        box(STAIN(2), x, 24 + i * 5 / 3, w, 1);
    }
    oval(BONE(6), 31, 20, 10, 16), oval(BONE(0), 31, 21, 8, 14);  // the gate, and who stands in it
    disc(BONE(6), 31, 14, 2.5f), line(BONE(6), 31, 16, 30, 24, 2.5f), line(BONE(6), 30, 24, 33, 30, 1), line(BONE(6), 30, 24, 28, 31, 1), line(BONE(6), 29, 19, 35, 21, 1), disc(OTHER(2), 35, 20, 1.3f);
    static const spot_t body[] = {{20, 62}, {42, 62}, {49, 78}, {52, 95}, {48, 104}, {14, 104}, {10, 95}, {13, 78}};
    static const spot_t ear1[] = {{16, 28}, {28, 38}, {17, 46}}, ear2[] = {{46, 28}, {34, 38}, {45, 46}};
    shape(STAIN(2), body, COUNT(body));
    static const spot_t fur[] = {{22, 62}, {40, 62}, {46, 79}, {49, 95}, {45, 102}, {17, 102}, {13, 95}, {16, 79}};
    shape(BONE(0), fur, COUNT(fur));
    shape(STAIN(3), ear1, 3), shape(STAIN(3), ear2, 3);
    line(BONE(0), 18, 33, 22, 40, 2), line(BONE(0), 44, 33, 40, 40, 2);
    oval(STAIN(3), 31, 48, 15, 13), oval(BONE(0), 31, 48, 13, 11);
    line(STAIN(3), 31, 37, 31, 47, 3), ring(STAIN(3), 31, 41, 4, 1.4f);
    oval(STAIN(3), 24.5f, 48, 4, 2.5f), oval(STAIN(3), 37.5f, 48, 4, 2.5f), disc(BONE(0), 24.5f, 48, 1.3f), disc(BONE(0), 37.5f, 48, 1.3f);
    line(STAIN(2), 28, 55, 34, 55, 1), line(STAIN(3), 31, 52, 31, 54, 2);
    for (int i = 0; i < 3; i++) line(STAIN(2 + (i == 1)), 17 + (float)i, 60 + (float)i * 3, 31, 66 + (float)i * 3, 1.5f), line(STAIN(2 + (i == 1)), 45 - (float)i, 60 + (float)i * 3, 31, 66 + (float)i * 3, 1.5f);
    for (int i = 0; i < 2; i++) box(STAIN(2), 16 + i * 25, 76, 4, 24), box(BONE(0), 17 + i * 25, 79, 2, 14);
    box(BONE(7), 21, 81, 21, 14), tiny(BONE(0), "HOTEL", 22, 85);
    oval(STAIN(2), 31, 104, 28, 4), oval(BONE(0), 31, 104, 25, 2);
    for (int i = 0; i < 6; i++) box(STAIN(2), 10 + i * 8, 102, 2, 4);
    line(STAIN(2), 58, 102, 56, 86, 4), disc(BONE(0), 55, 86, 2);
    lay(62, 108, x, y, turn, 10);
}
static void pane(int x, int y, float turn) {
    box(BONE(1), 2, 0, 60, 22), frame(BONE(4), 2, 0, 60, 22);
    for (int k = 0; k < 2; k++) box(BONE(0), 4 + k * 43, 3, 13, 14), frame(BONE(6), 4 + k * 43, 3, 13, 14), ring(BONE(6), 10 + (float)k * 43, 9.5f, 5, 1), disc(BONE(4), 10 + (float)k * 43, 9.5f, 2);
    frame(BONE(6), 20, 7, 24, 10);
    for (int i = 0; i < 4; i++) box(BONE(5), 23 + i * 5, 8, 1, 8), box(BONE(7), 22 + i * 5, 9 + (i * 5) % 6, 3, 2);
    tiny(BONE(6), "CZ2020", 20, 1);
    box(BONE(0), 0, 22, 64, 6);
    for (int i = 0; i < 5; i++) disc(STAIN(3), 13 + (float)i * 9 + (i > 2), 25, 1.6f);
    box(BONE(3), 0, 28, 64, 62), box(BONE(1), 32, 28, 1, 62), box(BONE(1), 0, 59, 64, 1);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            const int u = 4 + i * 15 + (i > 1), v = 31 + j * 15;
            box(BONE(1), u, v + 1, 12, 11), box(BONE(6), u, v, 11, 11), box(BONE(7), u + 1, v + 1, 9, 8);
            dot(BONE(3), u, v), dot(BONE(3), u + 10, v), dot(BONE(3), u, v + 10), dot(BONE(3), u + 10, v + 10);
        }
    disc(BONE(0), 1, 89, 2.5f), disc(BONE(0), 62, 89, 2.5f);
    lay(64, 92, x, y, turn, 10);
}
static void heart(int x, int y, float turn) {
    static const spot_t edge[] = {{12, 22}, {20, 16}, {32, 16}, {40, 12}, {52, 7}, {64, 8}, {73, 15}, {78, 26}, {77, 36}, {72, 42}, {77, 54}, {78, 68}, {74, 80}, {62, 87}, {48, 88}, {34, 84}, {20, 74}, {8, 62}, {3, 48}, {5, 33}};
    ring(OTHER(2), 24, 12, 12, 5);  // the loop for the cord
    shape(OTHER(1), edge, COUNT(edge)), path(OTHER(3), edge, COUNT(edge), 1.6f, true);
    line(OTHER(1), 5, 34, 0, 30, 6), line(OTHER(3), 0, 27, 6, 30, 1);
    box(BONE(0), 44, 14, 20, 12), frame(BONE(3), 44, 14, 20, 12), disc(BONE(7), 48, 20, 2);
    for (int i = 0; i < 5; i++) box(BONE(7), 52 + i * 2, 18, 1, 3);
    for (int i = 0; i < 4; i++) line(BONE(6), 8 + (float)i * 3, 42 + (float)i * 8, 23 + (float)i * 2, 53 + (float)i * 6, 1.4f);  // claws
    for (int i = 0; i < 3; i++) line(BONE(6), 48 + (float)i * 5, 30, 58 + (float)i * 5, 43 - (float)i * 3, 1.4f);
    // two heads and their shoulders, in white lines
    oval(BONE(7), 23, 37, 8, 10), oval(OTHER(1), 24, 38, 6.4f, 8.4f);
    for (int i = 0; i < 4; i++) line(BONE(7), 14 + (float)i, 44 - (float)i * 2, 20 + (float)i * 2, 27 + (float)i, 1);
    ring(BONE(7), 26, 37, 2.6f, 1), dot(BONE(7), 20, 37), line(BONE(7), 23, 43, 26, 43, 1);
    oval(BONE(7), 42, 34, 7, 9), oval(OTHER(1), 42, 35, 5.6f, 7.4f);
    line(BONE(7), 38, 33, 47, 35, 3), line(OTHER(0), 40, 33, 46, 35, 1), line(BONE(7), 41, 40, 44, 40, 1);
    line(BONE(7), 24, 47, 30, 62, 1), line(BONE(7), 30, 62, 42, 58, 1), line(BONE(7), 42, 58, 36, 48, 1), line(BONE(7), 30, 62, 36, 82, 1);
    line(BONE(7), 49, 41, 60, 50, 1), line(BONE(7), 60, 50, 64, 64, 1), line(BONE(7), 45, 44, 50, 66, 1), line(BONE(7), 36, 82, 50, 66, 1);
    box(OTHER(0), 57, 64, 18, 19), frame(BONE(6), 57, 64, 18, 19);
    for (int j = 0; j < 5; j++)
        for (int i = 0; i < 5; i++) box(BONE(6), 59 + i * 3, 66 + j * 3, 2, 2);
    lay(79, 90, x, y, turn, 10);
}
static void mask(int x, int y, float turn) {
    static const spot_t edge[] = {{5, 18}, {22, 4}, {33, 6}, {44, 0}, {56, 5}, {74, 4}, {86, 17}, {91, 44}, {87, 58}, {72, 72}, {62, 88}, {48, 94}, {38, 92}, {27, 78}, {20, 70}, {4, 58}, {0, 42}};
    shape(STAIN(2), edge, COUNT(edge)), path(STAIN(1), edge, COUNT(edge), 1.6f, true);
    for (int i = 0; i < 11; i++) {  // feathers, all round the head
        const float a = 3.0f + (float)i * 0.327f, c = cosf(a), s = sinf(a), r = i & 1 ? 37 : 42;
        line(BONE(7), 45 + 20 * c, 44 + 20 * s, 45 + r * c, 45 + r * s, 6.5f);
        line(STAIN(1), 45 + 22 * c, 44 + 22 * s, 45 + (r + 2) * c, 45 + (r + 2) * s, 1);
        line(STAIN(2), 45 + (r - 8) * c - 3 * s, 45 + (r - 8) * s + 3 * c, 45 + (r - 4) * c - 4 * s, 45 + (r - 4) * s + 4 * c, 1);
    }
    for (int i = 0; i < 2; i++) line(BONE(7), 5, 22 + (float)i * 5, 18 + (float)i * 2, 11 + (float)i * 4, 1.5f), line(BONE(7), 72 - (float)i * 2, 11 + (float)i * 4, 86, 22 + (float)i * 5, 1.5f);
    static const spot_t head[] = {{24, 30}, {33, 22}, {58, 22}, {67, 30}, {68, 52}, {72, 62}, {60, 84}, {46, 92}, {32, 84}, {20, 62}, {24, 52}};
    shape(STAIN(1), head, COUNT(head));
    disc(BONE(7), 45, 26, 6.5f), disc(STAIN(1), 45, 26, 5), box(BONE(7), 42, 27, 2, 1), box(BONE(7), 45, 27, 3, 1);
    static const spot_t beak[] = {{45, 56}, {50, 64}, {56, 58}, {62, 60}, {54, 78}, {46, 90}, {37, 78}, {29, 60}, {35, 58}, {41, 64}};
    shape(BONE(7), beak, COUNT(beak)), line(STAIN(0), 45, 78, 45, 88, 2), line(STAIN(0), 42, 62, 41, 70, 2), line(STAIN(0), 49, 62, 50, 70, 2);
    line(BONE(7), 20, 58, 33, 80, 1), line(BONE(7), 33, 80, 46, 92, 1), line(BONE(7), 71, 58, 58, 80, 1), line(BONE(7), 58, 80, 46, 92, 1);
    oval(BONE(7), 57, 47, 9, 7), disc(BONE(0), 58, 47, 5.5f), disc(BONE(7), 58, 47, 1.6f);
    box(BONE(0), 23, 40, 23, 15), box(BONE(4), 25, 42, 19, 11), tiny(BONE(0), "2019", 27, 45);
    line(BONE(7), 34, 30, 37, 36, 1), line(BONE(7), 37, 36, 35, 39, 1), line(BONE(7), 60, 28, 57, 33, 1), line(BONE(7), 57, 33, 62, 36, 1);
    lay(92, 95, x, y, turn, 10);
}
static void slab(int x, int y, float turn) {
    for (int j = 0; j < 102; j++) {  // torn at both sides
        const int a = dice(3), b = dice(3);
        box(OTHER(1), 2 - (j / 5 % 3) + (a == 0), j + 2, 45 + (j / 7 % 3) + (j / 5 % 3) - (b == 0), 1);
    }
    disc(OTHER(1), 25, 2, 3), disc(NOTHING, 25, 2, 1.2f);
    static const char name[] = "HACKER HOTEL";
    for (int n = 0; name[n]; n++)  // from the top down
        for (int k = 0; k < 64; k++)
            if (ink(name[n], k & 7, k >> 3)) dot(BONE(5), 12 - (k >> 3), 5 + n * 8 + (k & 7));
    box(BONE(5), 19, 5, 22, 5), box(BONE(3), 23, 4, 12, 2);
    box(BONE(3), 18, 9, 24, 41), box(BONE(7), 20, 11, 20, 37);
    tiny(BONE(0), "HOTEL", 21, 20), tiny(BONE(1), "2019", 23, 30);
    box(BONE(7), 20, 55, 7, 3), box(BONE(7), 33, 55, 7, 3), disc(BONE(7), 22, 64, 3.2f), disc(BONE(7), 39, 64, 3.2f);
    disc(OTHER(0), 31, 81, 11), ring(BONE(0), 31, 81, 11, 1), box(BONE(7), 28, 74, 6, 15), box(BONE(7), 23, 79, 16, 5), disc(BONE(0), 30.5f, 81, 1.6f);
    lay(49, 106, x, y, turn, 8);
}
static void matrix(int x, int y, float turn) {
    static const uint8_t font[6][5] = {{15, 1, 1, 1, 15}, {15, 8, 6, 1, 15}, {15, 8, 15, 1, 15}, {15, 9, 9, 9, 15}, {4, 6, 4, 4, 14}, {15, 9, 15, 8, 15}};
    box(BONE(0), 0, 3, 99, 28), frame(BONE(3), 0, 3, 99, 28), box(BONE(1), 18, 0, 10, 4);
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 32; i++) {
            const int  n   = (i - 1) / 5, c = (i - 1) % 5;
            const bool lit = i > 0 && n < 6 && c < 4 && j > 0 && j < 6 && font[n][j - 1] >> c & 1;
            box(lit ? STAIN(3) : BONE(2), 2 + i * 3, 5 + j * 3, 2, 2);
        }
    lay(99, 31, x, y, turn, 6);
}
static void proto(int x, int y, float turn) {
    static const spot_t edge[] = {{5, 0}, {67, 0}, {72, 5}, {72, 66}, {67, 71}, {5, 71}, {0, 66}, {0, 5}};
    shape(OTHER(1), edge, COUNT(edge)), path(OTHER(3), edge, COUNT(edge), 1, true);
    box(BONE(7), 15, 4, 42, 9), disc(NOTHING, 7, 7, 2.5f), disc(NOTHING, 65, 7, 2.5f);
    static const spot_t snake[] = {{11, 3}, {5, 2}, {3, 8}, {6, 14}, {14, 18}, {26, 18}, {38, 17}, {48, 19}, {57, 23}, {65, 23}, {68, 19}, {64, 16}};
    path(BONE(6), snake, COUNT(snake), 4, false), disc(BONE(6), 63, 16, 3), dot(BONE(0), 62, 15), line(BONE(6), 60, 16, 56, 13, 1);
    for (int i = 0; i < 18; i++) dot(BONE(1), 10 + i * 3, 18 + (i > 12) + (i > 14) * 2);
    box(OTHER(0), 2, 27, 69, 42);
    for (int j = 0; j < 10; j++)
        for (int i = 0; i < 17; i++) box(BONE(5), 3 + i * 4, 28 + j * 4, 3, 3), dot(BONE(0), 4 + i * 4, 29 + j * 4);
    lay(73, 72, x, y, turn, 8);
}
static void sha(int x, int y, float turn) {
    static const spot_t edge[] = {{6, 0}, {104, 0}, {110, 6}, {110, 93}, {104, 99}, {6, 99}, {0, 93}, {0, 6}};
    shape(STAIN(1), edge, COUNT(edge)), path(STAIN(3), edge, COUNT(edge), 1.6f, true);
    disc(NOTHING, 6, 5, 2.8f), disc(NOTHING, 104, 5, 2.8f), disc(BONE(6), 6, 12, 2), disc(BONE(6), 105, 32, 2);
    for (int i = 0; i < 6; i++) box(BONE(7), 14 + i * 15, 2, 6, 6), disc(OTHER(3), 16.5f + (float)i * 15, 4.5f, 2);
    box(BONE(5), 10, 9, 91, 43), box(BONE(7), 19, 11, 80, 39), box(BONE(6), 10, 9, 8, 43), box(BONE(5), 4, 20, 7, 21), box(STAIN(0), 7, 22, 3, 16);
    print(BONE(0), "SHA2017", 31, 26), print(BONE(0), "SHA2017", 32, 26);
    for (int i = 0; i < 24; i++) {  // SHA, big, as an outline
        static const char t[] = "SHA";
        for (int j = 0; j < 8; j++) {
            if (!ink(t[i / 8], i & 7, j)) continue;
            const int u = 41 + i, v = 54 + j;
            dot(BONE(6), u, v);
        }
    }
    tiny(BONE(6), "+2017", 70, 63);
    disc(STAIN(0), 25, 74, 20), disc(STAIN(2), 25, 74, 18), box(BONE(7), 20, 60, 10, 29), box(BONE(7), 11, 69, 28, 10), disc(STAIN(0), 25, 74, 3);
    disc(BONE(7), 97, 63, 6), disc(BONE(7), 86, 73, 6);
    line(BONE(7), 52, 89, 58, 83, 5), line(BONE(7), 68, 89, 74, 83, 5);
    lay(111, 100, x, y, turn, 4);
}

// ---- What is written in the ground ----

// Small stones, or bone; each pixel of a letter is one of size by size
static void clear(const char* t, int x, int y, int size) {
    grains_fill(G_DIRT, x - size - 2, y - size - 2, (int)strlen(t) * 8 * size + size + 4, 9 * size + 4);
}
static void carve(const char* t, int x, int y, int size, int kind) {
    for (; *t; t++, x += 8 * size)
        for (int k = 0; k < 64; k++) {
            if (!ink(*t, k & 7, k >> 3)) continue;
            const int u = x + (k & 7) * size, v = y + (k >> 3) * size, tone = kind == G_BONE ? 5 + dice(3) : 13 + dice(3);
            for (int j = 1; j <= size; j++)  // the shadow
                if (grains_at(u + size, v + j) == G_DIRT) grains_put(G_BONE, 0, u + size, v + j);
            for (int j = 0; j < size; j++)
                for (int i = 0; i < size; i++) {
                    if (size > 2 && i + j == 2 * size - 2 && dice(3) > 0) continue;  // round, more or less
                    int s = tone + (i + j == 0) - (i + j >= size) * (kind == G_BONE ? 2 : 3);
                    grains_put(kind, s > 15 ? 15 : kind == G_BONE && s > 7 ? 7 : s, u + i, v + j);
                }
        }
}

static void name(const char* t, int x, int y, int size, int kind) {
    clear(t, x, y, size);
    carve(t, x, y, size, kind);
}

// ---- The ground itself ----

// Nothing hard between these: here the badger goes down
#ifndef SHAFT_L
#define SHAFT_L 178
#define SHAFT_R 222
#endif
static bool shaft(int x, int r) {
    return x + r >= SHAFT_L && x - r <= SHAFT_R;
}
static void boulder(int x, int y, int rx, int ry) {
    for (int j = -ry; j <= ry; j++)
        for (int i = -rx; i <= rx; i++) {
            const int d = (i * i * 64) / (rx * rx + 1) + (j * j * 64) / (ry * ry + 1) + dice(10);
            if (d > 66 || grains_at(x + i, y + j) == G_AIR) continue;
            const int s = 8 - i * 4 / (rx + 1) - j * 6 / (ry + 1) - (d > 50 ? 2 : 0) + dice(2);
            grains_put(G_STONE, s < 0 ? 0 : s > 15 ? 15 : s, x + i, y + j);
        }
}
// A hole of no shape in particular, closed all round; the lower part of it full.
// It leans, so that it runs out where the badger opens it
static void pocket(int kind, int x, int y, int rx, int ry, int full, float lean) {
    const float a = (float)dice(60) / 10, b = (float)dice(60) / 10;
    for (int i = -rx; i <= rx; i++) {
        const float u = (float)i / (float)(rx + 1), arch = powf(1 - u * u, 0.4f), f = (float)i;
        const int   mid = y + (int)(f * lean), top = mid - (int)((float)ry * arch * (0.75f + 0.25f * sinf(f * 0.13f + a)) + arch * sinf(f * 0.5f + b));
        const int   low = mid + (int)((float)ry * arch * (0.75f + 0.25f * sinf(f * 0.09f + b)) + arch * sinf(f * 0.7f + a));
        const int   line = (kind == G_WATER ? y : mid) + ry - 2 * ry * full / 100;
        for (int j = top; j <= low; j++) grains_fill(j >= line ? kind : G_AIR, x + i, j, 1, 1);
    }
}
static void root(float x, float y, float way, float thick, int deep) {
    while (thick > 0.6f && y < (float)deep) {
        for (int i = 0; i < (int)(thick + 0.7f); i++)
            if (!shaft((int)x + i, 0)) grains_put(G_WOOD, i == 0 ? 9 + dice(3) : 3 + dice(4), (int)x + i, (int)y);
        way += (float)(dice(100) - 50) / 160;
        way = way > 1.2f ? 1.2f : way < -1.2f ? -1.2f : way;
        x += way, y += 1, thick -= 0.016f;
        if (dice(24) == 0) root(x, y, way + (dice(2) ? 1.f : -1.f), thick * 0.6f, deep);
    }
}
static void grass(void) {
    for (int x = 0; x < WORLD_W; x++) {
        const int top = GROUND + 5 + (int)(2 * sinf((float)x * 0.045f) + 1.4f * sinf((float)x * 0.13f));
        grains_fill(G_AIR, x, GROUND, 1, top - GROUND);
        const int way = x < 200 ? 200 - x : x - 200;  // worn where everybody stands
        const int high = way < 14 ? 0 : way < 24 ? dice(3) : dice(6) == 0 ? 6 + dice(3) : 2 + dice(4);
        for (int j = 0; j < high && top + 3 - j >= GROUND; j++) {  // the dice one by one: in the arguments of a call each compiler has its own order
            const int shade = 12 + (j > high / 2 ? 2 : 0) + dice(2), bend = high > 5 && j > high - 3 ? dice(3) - 1 : 0;
            grains_put(G_WOOD, shade, x + bend, top + 2 - j);
        }
    }
}
// One
static void mushroom(void) {
    static const char* const is[] = {"...RRR...", ".RwRRRwR.", "RRRRwRRRr", "RwRRRRRwr", ".rrrrrrr.", "...sWW...", "...WWW...", "..WsWsW..", "...sWW...", "...sWW..."};
    int foot = GROUND;
    while (grains_at(MUSHROOM, foot) == G_AIR || grains_at(MUSHROOM, foot) == G_WOOD) foot++;
    for (int j = 0; j < 10; j++)
        for (int i = 0; i < 9; i++) {
            const char k = is[j][i];
            if (k != '.') grains_put(G_BONE, k == 'r' ? 13 : k == 'R' ? 15 : k == 's' ? 4 : 7, MUSHROOM - 4 + i, foot - 9 + j);
        }
}
// A spine with ribs: somebody lay here before the snake did
static void spine(int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        const int v = y + (int)(6 * sinf((float)i * 0.07f) * (1 - (float)i / (float)n * 0.6f)), rib = 2 + 4 * (n - i) / n;
        grains_put(G_BONE, 5 + dice(2), x + i, v), grains_put(G_BONE, 3 + dice(2), x + i, v + 1);
        if (i % 4 == 0 && i > 12)
            for (int j = 2; j < rib + 2; j++) grains_put(G_BONE, 6 - j / 2, x + i + j / 2, v + j), grains_put(G_BONE, 6 - j / 2, x + i + j / 2, v + 1 - j);
    }
    for (int j = -3; j <= 3; j++)
        for (int i = -8; i <= 2; i++)
            if (i * i / 8 + j * j <= 9 - (i < -3) * 2) grains_put(G_BONE, j == 1 && i < -2 ? 0 : i == -2 && j == -1 ? 0 : 6 - (j > 1), x + i, y + j);
}
#ifdef OWN_GROUND  // only the MCH2022's own ground has them now
static void shell(int x, int y, float r, float turn) {
    disc(ROCK(8), 20, 20, r), curl(BONE(5), 20, 20, r, turn, 2.6f, 1.6f);
    for (int i = 0; i < 14; i++) line(ROCK(5), 20 + r * 0.72f * cosf((float)i * 0.45f), 20 + r * 0.72f * sinf((float)i * 0.45f), 20 + r * 0.9f * cosf((float)i * 0.45f), 20 + r * 0.9f * sinf((float)i * 0.45f), 1);
    lay(40, 40, x, y, 0, 12);
}
#else
// Each step a short while with the lock: the picture goes on in between. In the
// order of the dice, so that the ground is always the same. A fossil takes F:
// one to draw it, then BANDS to lay it
#define F (1 + BANDS)
enum {
    DIRT, PEBBLES, Y2027 = PEBBLES + 3,  // for all years
    Y2026, EGG, KONSOOL = EGG + F, Y2025 = KONSOOL + F, Y2024, TELEGRAPH, WICCON = TELEGRAPH + F,
    MCH = WICCON + F, Y2022 = MCH + F, CAT, HEART = CAT + F, PANE = HEART + F, Y2020 = PANE + F,
    MASK, SLAB = MASK + F, MATRIX = SLAB + F, PROTO = MATRIX + F, Y2019 = PROTO + F,
    CAVE, Y2017 = CAVE + CAVE_PARTS, SHA, STEPS = SHA + F
};
static const uint8_t first[LAYERS] = {Y2027, Y2026, KONSOOL, Y2024, MCH, CAT, MASK, CAVE};  // of each layer
static void fossil(int part, int at, void (*draw)(int x, int y, float turn), int x, int y, float turn) {
    if (part == at) later = true, draw(x, y, turn), later = false;
    if (part > at && part <= at + BANDS) lay_band(part - at - 1);
}
bool history_fill(int back, int part) {
    if (plate == NULL) plate = plat_alloc(PLATE * PLATE);
    int n = 0;
    while (n < LAYERS && layers[n].year >= 2027 - back) n++;
    const int last = n < LAYERS ? first[n] : STEPS;
    if (n == 0 || part < 0 || part >= last) return false;
    const int end = layers[n].top;
    if (part == DIRT) {
        luck = 20170804;
        memset(plate, NOTHING, PLATE * PLATE);  // Ctrl-C may have come halfway through a fossil
        grains_fill(G_DIRT, 0, GROUND, WORLD_W, end - GROUND);
    }
    if (part >= PEBBLES && part < Y2027)
        for (int i = (part - PEBBLES) * 207; i < 620 && i < (part - PEBBLES + 1) * 207; i++) {  // pebbles, more of them further down
            const int y = GROUND + 12 + dice(WORLD_H - GROUND - 12), r = dice(12) == 0 ? 4 + dice(5) : 1 + dice(3), x = dice(WORLD_W);
            if (y + r < end && !shaft(x, r + 1) && dice(WORLD_H) < y + 300) boulder(x, y, r + dice(r + 1), r);
        }
    if (part == Y2027) {
        // 2027: nothing in it is a fossil yet
        clear("2027", 40, 116, 3), clear("HACKER", 246, 110, 2), clear("HOTEL", 254, 128, 2);
        grass();
        for (int i = 0; i < 13; i++) {
            const int a = dice(14), b = dice(100), c = dice(20), d = dice(70);
            root((float)(10 + i * 31 + a), GROUND + 7, (float)(b - 50) / 90, 1.4f + (float)c / 10, 200 + d);
        }
        mushroom();
        carve("2027", 40, 116, 3, G_STONE);
        carve("HACKER", 246, 110, 2, G_BONE), carve("HOTEL", 254, 128, 2, G_BONE);
    }
    if (part == Y2026) {
        pocket(G_SAND, 162, 178, 33, 11, 95, 0.4f);
        name("2026", 24, 196, 3, G_STONE), name("BORNHACK", 12, 226, 2, G_BONE);
        pocket(G_AIR, 118, 260, 36, 8, 0, 0);
    }
    fossil(part, EGG, egg, 306, 216, 0.16f);
    fossil(part, KONSOOL, konsool, 86, 344, -0.09f);
    if (part == Y2025) {
        name("2025", 254, 304, 3, G_STONE), name("TANMATSU", 250, 334, 2, G_BONE);
        pocket(G_WATER, 250, 378, 46, 13, 70, -0.12f);
    }
    if (part == Y2024) {
        name("2024", 26, 428, 3, G_STONE), name("HACKER", 26, 458, 2, G_BONE), name("HOTEL", 34, 476, 2, G_BONE), name("WICCON", 262, 516, 2, G_BONE);
        pocket(G_SAND, 157, 507, 39, 11, 90, 0.3f);
    }
    // a layer runs from December at the top down to January: WICCON (October) above Hacker Hotel (February)
    fossil(part, WICCON, wiccon, 308, 468, -0.05f);
    fossil(part, TELEGRAPH, telegraph, 96, 574, 0.1f);
    fossil(part, MCH, mch, 304, 682, -0.03f);
    if (part == Y2022) {
        name("2022", 30, 646, 3, G_STONE), name("MCH2022", 24, 676, 2, G_BONE);
        pocket(G_WATER, 150, 709, 45, 11, 75, 0.1f);
    }
    fossil(part, CAT, cat, 44, 802, -0.05f);
    fossil(part, HEART, heart, 128, 798, 0.05f);
    fossil(part, PANE, pane, 357, 792, 0.04f);
    if (part == Y2020) {
        name("2020", 224, 752, 3, G_STONE);
        name("HACKERHOTEL", 4, 864, 1, G_BONE), name("DISOBEY", 102, 850, 1, G_BONE), name("CAMPZONE", 318, 848, 1, G_BONE);
        pocket(G_SAND, 258, 814, 50, 20, 30, -0.2f);
        spine(242, 872, 128);
    }
    fossil(part, MASK, mask, 56, 946, 0.04f);
    fossil(part, SLAB, slab, 146, 950, -0.05f);
    fossil(part, MATRIX, matrix, 286, 942, 0);
    fossil(part, PROTO, proto, 344, 998, 0.05f);
    if (part == Y2019) {
        name("2019", 236, 900, 3, G_STONE);
        name("DISOBEY", 26, 1004, 1, G_BONE), name("HACKER", 122, 1012, 1, G_BONE), name("HOTEL", 126, 1022, 1, G_BONE);
        name("CAMPZONE", 232, 968, 1, G_BONE), name("ETH0", 264, 1004, 1, G_BONE);
        pocket(G_SAND, 226, 1020, 24, 7, 100, -0.5f);
    }
    if (part >= CAVE && part < Y2017) cave_make(part - CAVE);  // 2017: it is the last cave
    if (part == Y2017) carve("2017", 22, 1124, 4, G_STONE), carve("SHA2017", 26, 1173, 2, G_BONE);
    fossil(part, SHA, sha, 305, 1121, 0.025f);
    return part + 1 < last;
}
#endif
