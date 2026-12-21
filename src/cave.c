// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The walls are stone all round, so the earth above stays out; only the shaft
// is open. What comes down there runs off: the ledge has cracks and the water
// has an overflow, or the hall would be full of sand after a minute.
//
// The light is in the shades of the air: they belong to the place, so a grain
// that falls through leaves them as they were.

#include "cave.h"

#include <math.h>
#include <stddef.h>

#include "grains.h"
#include "plat.h"
#include "term.h"

#define POOL_L  250
#define POOL_R  384
#define SHELF   1156  // the letters stand on it
#define SHELF_R 144
#define LEFT    12    // the hall, from wall to wall
#define RIGHT   392

static int      awake;  // frames that the badge is
static uint32_t luck;
static int dice(int n) {
    luck = luck * 1664525u + 1013904223u;
    return (int)((luck >> 8) % (unsigned)n);
}
static uint32_t chance = 88172645u;
static uint32_t rnd(void) {
    chance ^= chance << 13, chance ^= chance >> 17, chance ^= chance << 5;
    return chance;
}
static uint32_t hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
static inline int ifloor(float f) {  // floorf() for what fits in an int, the same to the bit
    const int i = (int)f;
    return (float)i > f ? i - 1 : i;
}
static float noise(float x, float y) {  // 0 to 1
    const int   i = ifloor(x), j = ifloor(y);
    const float u = x - (float)i, v = y - (float)j, a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v);
#define KNOT(I, J) ((float)(hash(I, J) & 255) / 255)
    const float p = KNOT(i, j) + (KNOT(i + 1, j) - KNOT(i, j)) * a, q = KNOT(i, j + 1) + (KNOT(i + 1, j + 1) - KNOT(i, j + 1)) * a;
    return p + (q - p) * b;
}

// ---- its shape

static int roof(int x) {
    const float u = (float)(x - 202) / 191, arch = 1 - u * u * u * u * u * u;
    if (arch <= 0) return 1150;
    return 1152 - (int)(93 * sqrtf(arch) + 5 * noise((float)x * 0.09f, 3) + 3 * noise((float)x * 0.31f, 9));
}
static int bottom(int x) {
    if (x < SHELF_R) return SHELF - (x < 20 ? (20 - x) : 0);
    if (x <= LEDGE_R) return LEDGE;
    if (x < POOL_L) return LEDGE;
    if (x > POOL_R) return 1168 - (x - POOL_R) / 2;
    // deep on his side: there she comes up
    const int l = x - POOL_L, r = POOL_R - x;
    return 1178 + (l < 5 ? l * 4 : r < 40 ? r / 2 : 20) + (int)(3 * noise((float)x * 0.12f, 20));
}
static bool in_shaft(int x) {
    return x > 178 && x < 222;
}

// ---- the light

static const struct {
    int16_t x, y;
    int8_t  way;  // degrees from straight up (or down, from the roof)
    int8_t  n, size;
    bool    hangs, pink;
} cluster[] = {
    {26, 1076, 18, 5, 26, true, true},    {62, 1069, -6, 4, 17, true, false},  {104, 1064, 4, 5, 24, true, false}, {150, 1060, -8, 4, 20, true, true},
    {238, 1060, 6, 3, 13, true, false},   {372, 1078, -14, 5, 25, true, true}, {15, 1152, 24, 5, 26, false, false}, {386, 1166, -20, 6, 34, false, false},
    {146, 1166, -10, 4, 15, false, true}, {371, 1186, -8, 4, 22, false, true},
};
#define CLUSTERS ((int)(sizeof(cluster) / sizeof(cluster[0])))

#define CELL 4
static uint8_t (*light)[WORLD_W / CELL + 2];

#define LIGHT_ROWS ((WORLD_H - CAVE_TOP) / CELL + 2)
static void light_make(int half) {  // the top half, then the bottom one: each a short while
    if (light == NULL) light = plat_alloc(LIGHT_ROWS * sizeof(*light));
    for (int j = half * LIGHT_ROWS / 2; j < (half + 1) * LIGHT_ROWS / 2; j++)
        for (int i = 0; i < WORLD_W / CELL + 2; i++) {
            const float x = (float)(i * CELL), y = (float)(CAVE_TOP + j * CELL);
            // from the badge's edge on
            const float bx = x < 256 ? 256 - x : x > 350 ? x - 350 : 0, by = y < 1074 ? 1074 - y : y > 1160 ? y - 1160 : 0;
            float       sum = 0.95f / (1 + (bx * bx + by * by) / (38 * 38));
            for (int c = 0; c < CLUSTERS; c++) {
                const float dx = x - cluster[c].x, dy = y - (float)(cluster[c].y + (cluster[c].hangs ? 1 : -1) * cluster[c].size / 2), r = 13 + (float)cluster[c].size / 2;
                sum += 0.5f / (1 + (dx * dx + dy * dy) / (r * r));
            }
            light[j][i] = (uint8_t)(sum > 1.5f ? 255 : sum * 170);
        }
}
static float lit(int x, int y) {
    const int dx = x % CELL, dy = (y - CAVE_TOP) % CELL, i = x / CELL, j = (y - CAVE_TOP) / CELL;
    const int a = light[j][i] * (CELL - dx) + light[j][i + 1] * dx, b = light[j + 1][i] * (CELL - dx) + light[j + 1][i + 1] * dx;
    return (float)(a * (CELL - dy) + b * dy) / (CELL * CELL * 170);
}
static void stone(int x, int y, float shade) {
    if (x < 0 || x >= WORLD_W || y < CAVE_TOP || y >= WORLD_H) return;
    shade += (float)(hash(x, y) & 255) / 256;
    grains_put(G_STONE, shade < 0 ? 0 : shade > 12 ? 12 : (int)shade, x, y);
}

// ---- what is in it

// Round, and bright on the side of the light
static void rock(int x, int y, int rx, int ry) {
    const float gx = lit(x < 8 ? 8 : x > 390 ? 390 : x, y), to = x < 300 ? 1 : -1;
    for (int j = -ry; j <= ry; j++)
        for (int i = -rx; i <= rx; i++) {
            const float u = (float)i / (float)rx, v = (float)j / (float)ry, d = u * u + v * v + 0.25f * noise((float)(x + i) * 0.3f, (float)(y + j) * 0.3f);
            if (d > 1.1f || grains_at(x + i, y + j) != G_STONE) continue;
            const float face = u * to * 0.5f - v * 0.8f;
            stone(x + i, y + j, d > 0.95f ? 0 : 2 + face * 2.2f + gx * (2.5f + 4 * (face > 0 ? face : 0)));
        }
}
// Six sides, of which one sees three
static void crystal(float x, float y, float way, int length, float w, bool pink) {
    const float c = cosf(way), s = sinf(way);
    for (int t = 0; t <= length * 2; t++) {
        const float at = (float)t / 2, part = at / (float)length, half = part > 0.72f ? w * (1 - part) / 0.28f : w * (0.82f + part * 0.25f);
        for (int k = (int)(-half * 2); k <= (int)(half * 2); k++) {
            const float u = (float)k / 2, q = u / (half + 0.01f);
            const int   px = ifloor(x + s * at - c * u + 0.5f), py = ifloor(y - c * at - s * u + 0.5f);
            if (px > 184 && px < 216 && py < LEDGE) continue;  // his way down
            int         shade = q > 0.45f ? 5 : q > -0.4f ? 3 : 2;
            if (q > 0.3f && q < 0.6f && half > 1.4f) shade = 7;  // the edge that shines
            if (part > 0.72f) shade++;
            if (part < 0.22f) shade -= 2;
            else if (part < 0.4f) shade--;
            shade = shade < 0 ? 0 : shade > 7 ? 7 : shade;
            grains_put(G_CRYSTAL, shade + (pink ? 8 : 0), px, py);
        }
    }
}
static void clusters(int from, int to) {
    for (int c = from; c < to; c++)
        for (int i = 0; i < cluster[c].n; i++) {
            // the smaller ones first, at the sides; the big one last, before them
            const int   k    = cluster[c].n - 1 - i, side = k & 1 ? 1 : -1, out = (k + 1) / 2;
            const float lean = ((float)cluster[c].way + (float)(side * out * 17 + dice(7) - 3)) * 0.01745f;
            const int   size = cluster[c].size * (10 - out * 3) / 10 + dice(3);
            const float x = (float)(cluster[c].x + side * out * 4), w = 1.3f + (float)size * 0.085f;
            crystal(x, (float)cluster[c].y, cluster[c].hangs ? 3.14159f - lean : lean, size < 5 ? 5 : size, w, cluster[c].pink != (k == 2));
        }
}

// In parts, so that the picture goes on: the light; the rock, in strips; the
// rocks in it; the shelf and the water; the light on the air, in strips; the crystals
#define STRIPS 8
#define HEAPS  5  // of the rocks round the hall
enum { P_LIGHT, P_ROCK = P_LIGHT + 2, P_ROCKS = P_ROCK + STRIPS, P_SIDES = P_ROCKS + HEAPS, P_SHELF, P_AIR, P_CRYSTALS = P_AIR + STRIPS, P_END = P_CRYSTALS + 2 };
_Static_assert(P_END == CAVE_PARTS, "CAVE_PARTS in cave.h");
void cave_make(int part) {
    if (part == P_LIGHT) luck = 8042017, awake = 0;
    if (part >= P_LIGHT && part < P_ROCK) light_make(part - P_LIGHT);
    if (part >= P_ROCK && part < P_ROCK + STRIPS)
        for (int x = (part - P_ROCK) * WORLD_W / STRIPS; x < (part - P_ROCK + 1) * WORLD_W / STRIPS; x++) {
            int over = 2000;  // the rock round it is as thick at the sides as above
            for (int i = -9; i <= 9; i += 3) {
                const int y = roof(x + i < LEFT ? LEFT : x + i > RIGHT ? RIGHT : x + i);
                if (y < over) over = y;
            }
            over -= 5 + dice(2) + (int)(5 * noise((float)x * 0.14f, 40));
            const bool in = x > LEFT && x < RIGHT;
            const int  top = roof(x), low = bottom(x);
            for (int y = over < CAVE_TOP ? CAVE_TOP : over; y < WORLD_H; y++) {
                if (in && y >= top && y < low) grains_put(G_AIR, 8, x, y);
                else if (in_shaft(x) && y < top) continue;
                else stone(x, y, 0.4f + 2.6f * noise((float)x * 0.11f, (float)y * 0.19f) + 1.5f * lit(x, y));
            }
        }
    if (part >= P_ROCKS && part < P_ROCKS + HEAPS)
        for (int i = (part - P_ROCKS) * 130 / HEAPS; i < (part - P_ROCKS + 1) * 130 / HEAPS; i++) {  // rocks: round the hall, and under it
            const int x = dice(WORLD_W), y = i % 3 ? 1182 + dice(20) : roof(x < LEFT + 1 ? LEFT + 1 : x > RIGHT - 1 ? RIGHT - 1 : x) - 2 - dice(5), r = 3 + dice(7);
            if (y - r > CAVE_TOP - 12 && !(x > 24 && x < 140 && y > 1160 && y - r < 1192)) rock(x, y < CAVE_TOP ? CAVE_TOP : y, r + dice(3), 2 + r * 2 / 3);
        }
    if (part == P_SIDES)
        for (int i = 0; i < 30; i++) {
            const int x = i & 1 ? dice(14) : 388 + dice(12), y = 1076 + dice(110);
            rock(x, y, 4 + dice(5), 4 + dice(5));
        }
    if (part == P_SHELF) {
        // the shelf and the ledge: flat stones with a bright edge
        for (int x = LEFT + 8; x < POOL_L; x++) {
            const int   top = bottom(x), joint = (x * 7 + x / 37 * 11) % 29;
            const float l = lit(x, top);
            for (int j = 0; j < 5; j++) {
                if (x >= SHELF_R && x < LEDGE_L) continue;
                stone(x, top + j, joint == 0 && j > 0 ? 0 : j == 0 ? 6.5f + 5 * l : j == 1 ? 4.5f + 3.5f * l : j == 4 ? 0 : 2.5f + 2.5f * l);
            }
        }
        for (int y = LEDGE; y < WORLD_H; y++)  // its side, at the water
            for (int i = 0; i < 4; i++) stone(POOL_L - 1 - i, y, (float)(y % 9 == 0 ? 1 : 6 - i * 2) + 2 * lit(POOL_L, y));
        for (int x = POOL_L; x <= POOL_R; x++)
            for (int y = POOL_TOP, low = bottom(x); y < low && y < WORLD_H; y++) grains_put(G_WATER, (int)(hash(x, y) & 15), x, y);
        // a rim of stones, so that he stays dry. Water runs out under it
        for (int j = 2; j < 9; j++)
            for (int i = -5 + j / 3; i <= 4 - j / 4; i++)
                stone(LEDGE_R - 1 + i, LEDGE - 1 - j, i < -3 + j / 3 || j == 2 ? 1 : 3 + (float)i * 0.7f + (float)j * 0.5f);
    }
    if (part >= P_AIR && part < P_AIR + STRIPS) {
        // the light on the air, in eight steps that run into each other
        static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
        const int k = part - P_AIR, wide = RIGHT - LEFT - 1;
        for (int x = LEFT + 1 + k * wide / STRIPS; x < LEFT + 1 + (k + 1) * wide / STRIPS; x++)
            for (int y = roof(x), low = bottom(x); y < low; y++) {
                const float far = noise((float)x * 0.055f + 50, (float)y * 0.08f), l = lit(x, y) * 5.6f * (0.62f + 0.6f * far) + far * 0.9f;
                const int   s   = (int)(l + (float)bayer[y & 3][x & 3] / 16);
                grains_light(s > 7 ? 7 : s, x, y);
            }
    }
    if (part == P_CRYSTALS) clusters(0, CLUSTERS / 2);
    if (part == P_CRYSTALS + 1) clusters(CLUSTERS / 2, CLUSTERS);
}

// ---- it stays as it is

bool cave_whole(void) {  // the rock at some places: nobody filled the world with something else
    static const int16_t at[][2] = {{4, 1190}, {170, LEDGE}, {230, LEDGE}, {POOL_L - 2, 1180}, {240, 1198}, {396, 1190}, {60, 1198}};
    for (size_t i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        if (grains_at(at[i][0], at[i][1]) != G_STONE) return false;
    return true;
}
bool cave_ledge(int x, int y) {
    return y == LEDGE - 1 && x >= LEDGE_L && x <= LEDGE_R && cave_whole();
}
void cave_step(int camera) {
    static int row;
    if (camera + SCREEN_H < CAVE_TOP + 60 || grains_gravity_now() <= 0 || !cave_whole()) return;
    for (int n = 0; n < 3; n++) {
        if (++row < 1090 || row >= WORLD_H - 2) row = 1090;
        for (int x = LEFT + 1; x < RIGHT; x++) {
            const int  k     = grains_at(x, row);
            const bool basin = x >= POOL_L && x <= POOL_R && row >= POOL_TOP;
            if (k == G_AIR && basin) {
                grains_fill(G_WATER, x, row, 1, 1);
                continue;
            }
            if ((k != G_SAND && k != G_LETTER && k != G_WATER) || (k == G_WATER && basin)) continue;
            const int under = grains_at(x, row + 1);
            if (under == G_AIR || (under == G_WATER && k != G_WATER)) continue;  // it falls
            if ((rnd() >> 9 & (k == G_WATER ? 1 : 3)) != 0) continue;
            grains_fill(basin ? G_WATER : G_AIR, x, row, 1, 1);
        }
    }
}

// ---- what moves

static void dot(uint16_t* screen, int x, int y, uint16_t c) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) screen[y * SCREEN_W + x] = c;
}
static uint16_t half(uint16_t a, uint16_t b) {
    return (uint16_t)(((a & 0xF7DE) >> 1) + ((b & 0xF7DE) >> 1));
}
static void glow(uint16_t* screen, int x, int y, uint16_t c) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) screen[y * SCREEN_W + x] = half(screen[y * SCREEN_W + x], c);
}

// The first badge wakes up when the two are together: its lights go round, and its
// e-ink, which keeps a picture for ten years without power, makes a new one. It
// does that as e-ink does: all black, all white, and then slowly what it is
#define ASLEEP 150  // frames, after she sits down
#define PAGE   (13 * 60)
static bool page(int n, int x, int y) {  // 78 x 37
    static const uint16_t heart[14] = {0x1C38, 0x3E7C, 0x7FFE, 0x7FFE, 0xFFFF, 0xFFFF, 0xFFFF, 0x7FFE, 0x7FFE, 0x3FFC, 0x1FF8, 0x0FF0, 0x07E0, 0x0180};
    const char* line = n == 0 ? "2017-2027" : "your turn";
    if (x < 0 || y < 0) return false;
    if (n == 0 && x < 48 && y >= 1 && y < 25) return term_bits("10"[x / 24])[x % 24 / 3] >> ((y - 1) / 3) & 1;
    if (n == 0 && x >= 50 && x < 66 && y >= 5 && y < 19) return heart[y - 5] >> (15 - (x - 50)) & 1;
    if (n == 1 && x >= 3 && x < 51 && y >= 2 && y < 18) return term_bits('>')[(x - 3) % 16 / 2] >> ((y - 2) / 2) & 1;
    if (n == 1 && x >= 54 && x < 66 && y >= 2 && y < 16) return true;
    return y >= 27 && y < 35 && x >= 3 && x < 75 && term_bits(line[(x - 3) / 8])[(x - 3) % 8] >> (y - 27) & 1;
}
void cave_wake(bool together) {
    if (!cave_whole()) awake = 0;
    else if ((awake > 0 || together) && ++awake == ASLEEP + 4 * PAGE) awake -= 2 * PAGE;
}
void cave_badge(uint16_t* screen, int camera) {
    static const uint16_t lamp[6] = {0xE92D, 0xFE29, 0x2E6B, 0x1D5A, 0x8A3F, 0xFC60};
    const int t = awake - ASLEEP, in = t % PAGE, now = t / PAGE & 1;
    if (t < 0 || !cave_whole()) return;
    for (int y = 1070; y < 1124; y++) {
        const int on = y - camera;
        if (on < 0 || on >= SCREEN_H) continue;
        uint16_t* to = screen + on * SCREEN_W;
        const int v = y - 1121, left = (v + 56 * 40) / 40 - 305;
        for (int x = 262; x < 351; x++) {
            // where that is on the badge: it lies 1/40 askew, see sha() in history.c
            const int i = x + left, j = (v * 40 - (x - 305) + 50 * 40 + 20) / 40;
            if (j >= 2 && j < 8) {
                // the parts of the badge have slipped a bit: white just beside it is a lamp too
                const int l = (i - 13) / 15, off = (i - 13) % 15, white = to[x] >> 11 > 20;
                if (i < 13 || l > 5 || off > (white ? 8 : 6) || (off == 0 && !white) || grains_at(x, y) != G_BONE) continue;
                const int wave = (t * 2 - l * 24) & 127, lit = wave < 64 ? wave : 127 - wave;  // one after the other
                to[x] = lit > 40 ? lamp[(l + t / 64) % 6] : half(lamp[(l + t / 64) % 6], lit > 16 ? 0x4208 : 0x0000);
                continue;
            }
            if (i < 20 || i > 97 || j < 12 || j > 48 || grains_at(x, y) != G_BONE) continue;
            const bool old = to[x] >> 11 < 14;  // its ink of 2017, or a hole
            bool       black;
            if (in < 10 || (in >= 26 && in < 42)) black = true;
            else if (in < 58) black = false;
            else black = page(now, i - 20, j - 12) && (in > 90 || (hash(x, y) & 31) < (unsigned)(in - 58));  // grain by grain
            if (black) to[x] = 0x1083;
            else if (old) to[x] = in < 240 && in > 42 && t < PAGE ? 0xCE9A : 0xE75D;  // it still shows through
        }
    }
}

// A drop grows at the tip of a crystal, falls, and makes a ring
static const struct {
    int16_t x, from, to, every, start;
} drip[] = {{370, 1108, POOL_TOP, 340, 60}, {257, 1066, POOL_TOP, 530, 300}, {104, 1092, SHELF, 610, 480}};
#define DRIPS ((int)(sizeof(drip) / sizeof(drip[0])))
static int fallen(int i, unsigned t) {  // frames since it fell into the water or on the stone; below 0: not yet
    const int n = (int)((t + (unsigned)drip[i].start) % (unsigned)drip[i].every) - 60;
    return n - (int)sqrtf((float)(drip[i].to - drip[i].from) / 0.06f);
}

void cave_draw(uint16_t* screen, int camera) {
    static unsigned t;
    t++;
    if (screen == NULL || camera + SCREEN_H <= POOL_TOP || !cave_whole()) return;
    static const int8_t sway[32] = {0, 0, 1, 1, 1, 1, 1, 0, 0, 0, -1, -1, -1, -1, 0, 0, 0, 1, 1, 2, 2, 1, 1, 0, 0, -1, -1, -2, -2, -1, -1, 0};
    for (int y = POOL_TOP; y < WORLD_H; y++) {
        const int on = y - camera, d = y - POOL_TOP;
        if (on < 0 || on >= SCREEN_H) continue;
        // further down one sees higher up; and the rings shake it
        const int  from = POOL_TOP - 1 - d - d / 2 - camera;
        uint16_t * to = screen + on * SCREEN_W;
        int        dx = sway[((unsigned)d * 5 + t / 5) & 31] * (d + 6) / 12;
        if (from < 0) continue;
        for (int x = POOL_L; x <= POOL_R; x++) {
            if (grains_at(x, y) != G_WATER) continue;
            int at = x + dx;
            for (int i = 0; i < 2; i++) {
                const int n = fallen(i, t), r = (x > drip[i].x ? x - drip[i].x : drip[i].x - x) + d * 2;
                if (n > 0 && n < 70 && r < n && r > n - 14) at += (r + n) / 3 & 1 ? 2 : -2;
            }
            at = at < POOL_L - 3 ? POOL_L - 3 : at > SCREEN_W - 1 ? SCREEN_W - 1 : at;
            uint16_t c = half(half(to[x], 0x0844), screen[from * SCREEN_W + at]);  // the water itself is darker where it is deep
            if (d == 0) c = half(c, (hash(x / 5, (int)(t / 14)) & 7) == 0 ? 0xFFFF : 0x4D5B);
            else if (d < 14 && (hash(x / 4 + (int)(t / 24), d) & 127) == 0) c = half(c, 0xBF1F);  // glitter
            to[x] = c;
        }
    }
    for (int i = 0; i < DRIPS; i++) {
        const int n = (int)((t + (unsigned)drip[i].start) % (unsigned)drip[i].every) - 60, hit = fallen(i, t);
        if (n < 0) {
            if (n > -50) dot(screen, drip[i].x, drip[i].from - camera, 0x7E9E);
            if (n > -20) dot(screen, drip[i].x, drip[i].from + 1 - camera, 0xDFBF);
        } else if (hit < 0) {
            const int y = drip[i].from + (int)(0.06f * (float)(n * n));
            for (int k = 0; k < 2 + n / 12; k++) glow(screen, drip[i].x, y - k - camera, 0xDFBF);
            dot(screen, drip[i].x, y - camera, 0xFFFF);
        } else if (hit < 22) {  // it jumps up once more
            const int up = hit * (22 - hit) / 16, out = hit / 3;
            dot(screen, drip[i].x - out, drip[i].to - 1 - up * 2 / 3 - camera, 0xBF1F), dot(screen, drip[i].x + out, drip[i].to - 1 - up * 2 / 3 - camera, 0xBF1F);
            if (i < 2) dot(screen, drip[i].x, drip[i].to - 1 - up - camera, 0xFFFF);
        }
        if (i < 2 && hit >= 0 && hit < 60)
            for (int k = -1; k <= 1; k += 2)
                for (int j = 0; j < 4; j++) {
                    const int x = drip[i].x + k * (hit / 2 + j);
                    if (x >= POOL_L && x <= POOL_R) glow(screen, x, drip[i].to - camera, hit < 40 ? 0xDFBF : 0x5D7C);
                }
    }
    // a star on one of the crystals, now and then
    const int n = (int)(t % 74), c = (int)(hash((int)(t / 74), 5) % (unsigned)CLUSTERS);
    if (n < 20) {
        const int big = n < 10 ? n / 3 : (19 - n) / 3, x = cluster[c].x + (int)(hash((int)(t / 74), 6) % 5) - 2, y = cluster[c].y + (cluster[c].hangs ? 1 : -1) * cluster[c].size * 2 / 3 - camera;
        dot(screen, x, y, 0xFFFF);
        for (int i = 1; i <= big; i++) glow(screen, x + i, y, 0xFFFF), glow(screen, x - i, y, 0xFFFF), glow(screen, x, y + i, 0xFFFF), glow(screen, x, y - i, 0xFFFF);
    }
}
