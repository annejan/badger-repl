// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A grain is a byte: its kind in the low half, its shade in the high half. The
// shade is made once and travels with the grain, so drawing is one look in a
// table. The table goes by the row: each layer has its own colours.

#include "grains.h"

#include <stdbool.h>
#include <string.h>

#include "cave.h"
#include "history.h"
#include "hotel.h"
#include "plat.h"

#define AROUND 40  // rows above and below the screen that move too
#define KIND(B) ((B) & 15)
#define EMBER 12  // fire of this shade or more is a thing that burns, and falls; less is a flame

static uint8_t (*world)[WORLD_W];
static uint8_t (*earth)[WORLD_W];  // the shade that dirt has at each place; also for the air in a tunnel
static uint8_t (*wind)[WORLD_W];  // 64 rows, round and round: where a flame lives long and where it does not
static int      gravity = 1, lean;
static uint32_t seed    = 2463534242u, steps;

// Where something can move, for each row: from lo to hi. Rows with nothing in
// them cost nothing. Fire has its own, because it goes the other way
typedef struct {
    int16_t lo, hi;
} span_t;
static span_t awake[WORLD_H], burning[WORLD_H];

static uint32_t rnd(void) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed;
}
static inline void widen(span_t* s, int lo, int hi) {
    if (lo < s->lo) s->lo = (int16_t)lo;
    if (hi > s->hi) s->hi = (int16_t)hi;
}
static void sleep(span_t* s) {
    s->lo = WORLD_W, s->hi = -1;
}
// Something changed at x: the grains around it may move now
static inline void wake(int y, int lo, int hi) {
#ifdef OWN_GROUND
    ground_changed(y, lo, hi);  // it goes to the FPGA
#endif
    lo = lo > 0 ? lo - 1 : 0, hi = hi < WORLD_W - 1 ? hi + 1 : WORLD_W - 1;
    if (y > 0) widen(&awake[y - 1], lo, hi);
    widen(&awake[y], lo, hi);
    if (y < WORLD_H - 1) widen(&awake[y + 1], lo, hi);
}

// ---- The earth: noise, once ----

static uint32_t hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
// 0 to 255, smooth, one knot every w by h pixels
static int noise(int x, int y, int w, int h) {
    const int i = x / w, j = y / h, u = x % w * 256 / w, v = y % h * 256 / h;
    const int a = hash(i, j) & 255, b = hash(i + 1, j) & 255, c = hash(i, j + 1) & 255, d = hash(i + 1, j + 1) & 255;
    const int p = a * 256 + (b - a) * u, q = c * 256 + (d - c) * u;
    return (p * 256 + (q - p) * v) >> 16;
}
// The same for a whole row
static void noise_row(uint8_t* out, int x0, int y, int w, int h) {
    const int j = y / h, v = y % h * 256 / h;
    int       p = 0, q = 0, u = w;
    for (int x = x0, i = x0 / w; x < x0 + WORLD_W; x++, u++) {
        if (u == w || x == x0) {
            i = x / w, u = x % w;
            p = (int)(hash(i, j) & 255) * (256 - v) + (int)(hash(i, j + 1) & 255) * v;
            q = (int)(hash(i + 1, j) & 255) * (256 - v) + (int)(hash(i + 1, j + 1) & 255) * v;
        }
        *out++ = (uint8_t)((p + (q - p) / w * u) >> 8);
    }
}
// Two layers that touch use the two halves of the shades: so a border can go
// up and down while the table only goes by the row
static void earth_make(void) {
    static int16_t border[LAYERS + 1][WORLD_W];
    static uint8_t in[WORLD_W], clod[WORLD_W], crumb[WORLD_W];
    for (int l = 0; l <= LAYERS; l++)
        for (int x = 0; x < WORLD_W; x++) border[l][x] = (int16_t)(layers[l].top + (l == 0 || l == LAYERS ? 0 : (noise(x, l * 977, 61, 1) - 128) / 14 + (noise(x, l * 571, 13, 1) - 128) / 50));
    memset(in, 0, sizeof(in));
    for (int y = 0; y < WORLD_H; y++) {
        noise_row(clod, 0, y + 5000, 9, 6), noise_row(crumb, 7000, y, 3, 2);
        for (int x = 0; x < WORLD_W; x++) {
            while (in[x] < LAYERS - 1 && y >= border[in[x] + 1][x]) in[x]++;
            const int l = in[x], top = border[l][x], end = border[l + 1][x];
            // beds that lean a little, clods, and single grains
            const int lean = y + noise(x, l * 331, 90, 1) / 12;
            int v = noise(x + l * 999, lean, 47, 5) * 5 + clod[x] * 4 + crumb[x] * 3 + (int)(hash(x, y) >> 8 & 255) * 4;
            v = (v >> 4) + 24 - (y - top) * 40 / (end - top);
            if (end - y < 3) v -= 50;
            int s = (v - 70) / 20;
            s = s < 0 ? 0 : s > 5 ? 5 : s;
            const uint32_t odd = hash(x + 3000, y) & 511;
            if (odd < 3) s = 6;
            else if (odd < 8) s = 7;
            earth[y][x] = (uint8_t)((s | (l & 1) << 3) << 4 | G_DIRT);
        }
    }
}

#ifndef NO_FIRE
static void wind_make(void) {
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < WORLD_W; x++) {
            // the last row goes over into the first
            const int a = noise(x + 900, y, 8, 13), b = noise(x + 900, y + 64, 8, 13);
            const int n = (a * y + b * (64 - y)) >> 6, sharp = (n - 128) * 3 + 120;
            wind[y][x] = (uint8_t)(sharp < 4 ? 4 : sharp > 226 ? 226 : sharp);
        }
}
#endif

// ---- The colours ----

#define CAVE (1 + 2 * LAYERS)
static uint16_t look[CAVE + 1][256];  // the sky, the upper and lower half of each layer, and the last cave
static uint8_t  table[WORLD_H];             // which one a row uses; the sky's goes on between the grass

static uint32_t mix(uint32_t a, uint32_t b, int part, int of) {
    uint32_t out = 0;
    for (int s = 0; s < 24; s += 8) {
        const int p = a >> s & 255, q = b >> s & 255;
        out |= (uint32_t)(p + (q - p) * part / of) << s;
    }
    return out;
}
static uint16_t rgb(uint32_t c) {
    return (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
}
static uint32_t dirt(const layer_t* l, int s) {
    return s == 6 ? l->speck : s == 7 ? mix(0, l->dirt[0], 2, 3) : mix(l->dirt[0], l->dirt[1], s, 5);
}
static uint32_t ramp(uint32_t a, uint32_t b, uint32_t c, int part) {  // 0 to 64
    part = part < 0 ? 0 : part > 64 ? 64 : part;
    return part < 32 ? mix(a, b, part, 32) : mix(b, c, part - 32, 32);
}
static uint32_t crystal(int s, int more) {
    return s < 8 ? ramp(0x08243C, 0x2C90C0, 0xC8FCFF, s * 9 + more) : ramp(0x220C38, 0xB03CA8, 0xFFD0F4, (s - 8) * 9 + more);
}
static void look_make(void) {
    for (int t = 0; t <= CAVE; t++) {
        const int      n = t == 0 ? 0 : t == CAVE ? LAYERS - 1 : (t - 1) / 2, near = n + (t == 0 || t & 1 ? -1 : 1);
        const layer_t *own = &layers[n], *other = &layers[near < 0 || near == LAYERS ? n : near];
        for (int s = 0; s < 16; s++) {
            uint16_t* c = &look[t][s << 4];
            // in the cave the upper half is how light a place is: earth that comes there later shows it too
            const uint32_t d = t == CAVE && s >= 8 ? mix(own->dirt[0], own->dirt[1], s - 8, 8) : dirt((s >> 3) == (n & 1) ? own : other, s & 7);
            c[G_DIRT]   = rgb(d);
            c[G_AIR]    = t == 0 ? 0 : rgb(mix(0x040306, d, 4, 16));
            c[G_SAND]   = rgb(mix(mix(0xB07838, 0xF6D48C, s, 15), own->dirt[1], 1, 5));
            c[G_STONE]  = rgb(mix(own->stone[0], own->stone[1], s, 15));
            c[G_WOOD]   = rgb(s < 12 ? mix(0x3A2010, 0x9C6C3C, s, 11) : mix(0x2C5A1C, 0x86B43C, s - 12, 3));
            c[G_NEON]   = rgb(mix(0xC8C414, 0xFFFF60, s, 15));
            c[G_LETTER] = rgb(mix(0xD07000, 0xFFD060, s, 15));
            c[G_CRYSTAL] = rgb(crystal(s, 0));
            c[G_BONE]   = rgb(s < 8 ? mix(own->bone[0], own->bone[1], s, 7) : mix(mix(0, own->stain[s >> 2 & 1], 2, 5), own->stain[s >> 2 & 1], s & 3, 3));
        }
    }
    for (int y = 0, l = 0; y < WORLD_H; y++) {
        while (y >= layers[l + 1].top) l++;
        table[y] = y >= CAVE_TOP ? CAVE : y < GROUND + 9 ? 0 : (uint8_t)(1 + 2 * l + (y >= (layers[l].top + layers[l + 1].top) / 2));
    }
}
// The cave breathes: the badge, the crystals and the light on the air
static void look_cave(void) {
    static const int8_t wave[16] = {0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3};
#define WAVE(T) ((wave[(T) >> 4 & 15] * (16 - ((T) & 15)) + wave[(((T) >> 4) + 1) & 15] * ((T) & 15)) / 16)
    const layer_t* own  = &layers[LAYERS - 1];
    const int      t = (int)(steps & 0xFFFF), slow = WAVE(t), blue = WAVE(t * 5 / 4 + 90), pink = WAVE(t * 3 / 4 + 30);
    for (int s = 0; s < 16; s++) {
        uint16_t* c = &look[CAVE][s << 4];
        c[G_CRYSTAL] = rgb(crystal(s, s < 8 ? blue * 5 / 8 : pink * 5 / 8));
        if (s >= 8) c[G_AIR] = rgb(ramp(0x05050D, 0x0B2036, 0x1F5868, (s - 8) * (56 + slow) / 7));
        const uint32_t bone = s < 8 ? mix(own->bone[0], own->bone[1], s, 7) : mix(mix(0, own->stain[s >> 2 & 1], 2, 5), own->stain[s >> 2 & 1], s & 3, 3);
        c[G_BONE] = rgb(mix(bone, s < 8 && s > 4 ? 0xFFFFFF : s < 8 ? bone : 0x4C8CFF, 8 + slow, 50));
        c[G_WATER] = rgb(mix(0x2864A8, 0xB0E4F8, (s * 5 + (int)(steps >> 3)) & 15, 18));
    }
}
// Water glitters and fire flickers: their colours change, the grains do not
static void look_move(int t) {
    static const uint32_t flame[6] = {0x300808, 0x7C1406, 0xD03A08, 0xFF8010, 0xFFC838, 0xFFF4B0};
    const layer_t* own = &layers[t == 0 ? 0 : t == CAVE ? LAYERS - 1 : (t - 1) / 2];
    for (int s = 0; s < 16; s++) {
        const int      wave = (s * 5 + (int)(steps >> 3)) & 15, spark = (s * 19 + (int)(steps >> 2)) & 63;
        const uint32_t deep = mix(0x14489C, own->stain[1], t == 0 ? 0 : 1, 5);
        look[t][s << 4 | G_WATER] = rgb(spark == 0 ? 0x9CD8F4 : mix(deep, 0x3C90DC, wave < 8 ? wave : 15 - wave, 12));
        const int hot = (s < EMBER ? s * 72 / 11 : 44 + (s - EMBER) * 11) + (int)(hash(s, (int)(steps >> 2)) & 15) - 8, h = hot < 0 ? 0 : hot > 79 ? 79 : hot;
        look[t][s << 4 | G_FIRE] = rgb(mix(flame[h >> 4], flame[(h >> 4) + 1], h & 15, 16));
    }
    if (t == CAVE) look_cave();
}

// ---- What one can do with it ----

// What is left behind is the air of that place
static uint8_t hollow(int x, int y) {
    return y < GROUND ? G_AIR : earth[y][x] & 0xF0;
}
void grains_init(void) {
    world = plat_alloc(WORLD_H * WORLD_W);
    earth = plat_alloc(WORLD_H * WORLD_W);
    earth_make();
#ifndef NO_FIRE  // a badge with little memory: then nobody may light anything
    wind = plat_alloc(64 * WORLD_W);
    wind_make();
#endif
    look_make();
    grains_clear();
}
void grains_clear(void) {
    memset(world, G_AIR, WORLD_H * WORLD_W);
    for (int y = 0; y < WORLD_H; y++) sleep(&awake[y]), sleep(&burning[y]);
    gravity = 1, lean = 0;
}
void grains_lean(int l) {
    l = l < -8 ? -8 : l > 8 ? 8 : l;
    if (l == lean) return;
    lean = l;
    for (int y = 0; y < WORLD_H; y++) widen(&awake[y], 0, WORLD_W - 1);
}
void grains_gravity(int g) {
    gravity = g > 0 ? 1 : g < 0 ? -1 : 0;
    for (int y = 0; y < WORLD_H; y++) widen(&awake[y], 0, WORLD_W - 1);
}
int grains_gravity_now(void) {
    return gravity;
}
const uint8_t* grains_row(int y) {
    return world[y];
}
const uint16_t* grains_look(int y) {
    if (y >= GROUND + 9) look_move(table[y]);  // its water and fire may never have been drawn
    return look[table[y]];
}
int grains_table(int y) {
    return table[y];
}
int grains_at(int x, int y) {
    return x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H ? G_STONE : KIND(world[y][x]);
}
void grains_put(int kind, int shade, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return;
    world[y][x] = (uint8_t)(shade << 4 | kind);
    wake(y, x, x);
    if (kind == G_FIRE) widen(&burning[y], x, x);
}
void grains_light(int light, int x, int y) {
    if (x < 0 || y < CAVE_TOP || x >= WORLD_W || y >= WORLD_H) return;
    earth[y][x] = (uint8_t)((8 + light) << 4 | G_DIRT);
    if (KIND(world[y][x]) == G_AIR) world[y][x] = hollow(x, y);
}
void grains_fill(int kind, int x, int y, int w, int h) {
    // no sum that goes over the edge of an int
    const int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    const int x1 = x >= WORLD_W || w <= 0 ? 0 : w > WORLD_W - x ? WORLD_W : x + w;
    const int y1 = y >= WORLD_H || h <= 0 ? 0 : h > WORLD_H - y ? WORLD_H : y + h;
    if (x0 >= x1) return;
    for (int j = y0; j < y1; j++) {
        uint8_t* row = world[j];
        const uint8_t* soil = earth[j];
        if (kind == G_DIRT) {
            memcpy(row + x0, soil + x0, (size_t)(x1 - x0));
        } else if (kind == G_AIR && j < GROUND) {
            memset(row + x0, G_AIR, (size_t)(x1 - x0));
        } else if (kind == G_AIR || kind == G_WOOD) {
            for (int i = x0; i < x1; i++) row[i] = (uint8_t)((soil[i] & (kind == G_AIR ? 0xF0 : 0x70)) | kind);
        } else if (kind == G_STONE || kind == G_BONE) {  // the earth's own spots, in the light half
            const int up = kind == G_STONE ? 4 : 2;
            for (int i = x0; i < x1; i++) row[i] = (uint8_t)((((soil[i] >> 4 & 7) % 6) + up) << 4 | kind);
        } else if (kind == G_FIRE) {
            for (int i = x0; i < x1; i++) row[i] = (uint8_t)((EMBER + ((wind[j & 63][i] + (soil[i] >> 4 & 3) * 9) >> 6)) << 4 | kind);  // 226 + 27 at most
        } else {
            for (int i = x0; i < x1; i++) row[i] = (uint8_t)(rnd() >> 20 << 4 | kind);
        }
        wake(j, x0, x1 - 1);
        if (kind == G_FIRE) widen(&burning[j], x0, x1 - 1);
    }
}
void grains_blob(int kind, int x, int y, int r) {
    if (r > 2000) r = 2000;
    for (int j = -r, w = 0; j <= r; j++) {
        while (w * w + j * j <= r * r) w++;
        while (w > 0 && w * w + j * j > r * r) w--;
        grains_fill(kind, x - w, y + j, 2 * w + 1, 1);
    }
}

void grains_hotel(void) {
    grains_fill(G_AIR, 0, 0, WORLD_W, SCREEN_H);
    grains_fill(G_DIRT, 0, SCREEN_H, WORLD_W, WORLD_H);
    for (int y = 0; y < HOTEL_H; y++)
        for (int x = 0; x < HOTEL_W; x++)
            if (hotel[y][x >> 3] >> (x & 7) & 1) grains_put(G_NEON, (int)(hash(x, y) & 15), (WORLD_W - HOTEL_W) / 2 + x, SCREEN_H - HOTEL_H + y);
}
void grains_let_go(void) {
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            if (KIND(world[y][x]) == G_NEON) grains_put(G_LETTER, world[y][x] >> 4, x, y);
}

// ---- A step ----

#define BIT(K) (1u << (K))
#define MOVES  (BIT(G_SAND) | BIT(G_WATER) | BIT(G_LETTER) | BIT(G_FIRE))
#define FLAME(B) (KIND(B) == G_FIRE && (B) < EMBER << 4)
#define BURNS  (BIT(G_WOOD) | BIT(G_LETTER))

// Sand falls, slides, and sinks in water. Water falls and runs to the side. Row
// by row from the side they fall to, so that nobody moves twice; left to right
// and back in turn, so that nothing leans
static void fall(int from, int end) {
    for (int n = 1; n < end - from; n++) {
        const int    y = gravity > 0 ? end - 1 - n : from + n;
        const span_t s = awake[y];
        if (s.hi < s.lo) continue;
        sleep(&awake[y]);
        uint8_t * row = world[y], *to = world[y + gravity];
        const int step = (steps + (unsigned)n) & 1 ? -1 : 1, last = step > 0 ? s.hi + 1 : s.lo - 1;
        int       lo = WORLD_W, hi = -1;
        for (int x = step > 0 ? s.lo : s.hi; x != last; x += step) {
            const int k = KIND(row[x]);
            if (!(BIT(k) & MOVES) || FLAME(row[x])) continue;
            const unsigned into = k == G_WATER || k == G_FIRE ? BIT(G_AIR) : BIT(G_AIR) | BIT(G_WATER);
#define TRY(X) ((X) >= 0 && (X) < WORLD_W && ((BIT(KIND(to[X])) & into) || FLAME(to[X])))
            int at = x;
            if (!TRY(x)) {
                const int side = lean != 0 && (int)(rnd() >> 9 & 7) < (lean < 0 ? -lean : lean) ? (lean < 0 ? -1 : 1) : rnd() & 1 ? 1 : -1;
                at             = TRY(x + side) ? x + side : TRY(x - side) ? x - side : -1;
                if (at < 0 && k == G_WATER) {  // along the row, up to ten pixels at a time
                    int way = side, go = x;
                    const int turns = lean != 0 && side * lean > 0 ? 1 : 2;  // not back up the slope
                    for (int turn = 0; turn < turns && go == x; turn++, way = -way)
                        for (int d = 1; d <= 10 && x + way * d >= 0 && x + way * d < WORLD_W && KIND(row[x + way * d]) == G_AIR; d++) go = x + way * d;
                    if (go != x) {
                        row[go] = row[x], row[x] = hollow(x, y);
                        if (x < lo) lo = x;
                        if (go < lo) lo = go;
                        if (x > hi) hi = x;
                        if (go > hi) hi = go;
                    }
                }
                if (at < 0) continue;
            }
            int far = 0;  // what falls free falls faster, and not all the same
            if (at == x && k != G_FIRE && KIND(to[x]) == G_AIR) {
                const int most = rnd() >> 8 & 3;
                while (far < most && far < 2 && y + (far + 2) * gravity >= 0 && y + (far + 2) * gravity < WORLD_H && KIND(world[y + (far + 2) * gravity][x]) == G_AIR) far++;
            }
            if (far > 0) {
                world[y + (far + 1) * gravity][x] = row[x], row[x] = hollow(x, y);
                wake(y + (far + 1) * gravity, x, x);
                if (x < lo) lo = x;
                if (x > hi) hi = x;
                continue;
            }
            const uint8_t was = k == G_FIRE ? (EMBER - 1) << 4 | G_FIRE : KIND(to[at]) == G_WATER ? to[at] : hollow(x, y);
            to[at] = row[x], row[x] = was;
            if (k == G_FIRE) widen(&burning[y + gravity], at, at), widen(&burning[y], x, x);
            if (x < lo) lo = x;
            if (at < lo) lo = at;
            if (x > hi) hi = x;
            if (at > hi) hi = at;
        }
        if (hi >= 0) wake(y, lo, hi), wake(y + gravity, lo, hi);
    }
}
// Tilted: what lies loose goes to the low side too, along its row or one up. Against
// the falling that makes a slope, water a flat one and sand a steep one. Half of
// the rows each step
static void slide(int from, int end) {
    const int way = lean < 0 ? -1 : 1, much = lean * way;
    if (much < 2) return;
    for (int y = from + 1 + (int)(steps & 1); y < end - 1; y += 2) {
        uint8_t *row = world[y], *up = world[y - gravity];
        int      lo = WORLD_W, hi = -1;
        for (int x = way > 0 ? WORLD_W - 2 : 1; x >= 0 && x < WORLD_W; x -= way) {
            const int k = KIND(row[x]);
            if (!(BIT(k) & (BIT(G_SAND) | BIT(G_WATER) | BIT(G_LETTER)))) continue;
            // sand only starts to run when it is steep
            if ((int)(rnd() >> 9 & 15) >= (k == G_WATER ? much * 2 : much * 2 - 4)) continue;
            uint8_t*       to   = KIND(row[x + way]) == G_AIR ? row : KIND(up[x + way]) == G_AIR && KIND(up[x]) == G_AIR ? up : NULL;
            if (to == NULL) continue;
            const int v = to == row ? y : y - gravity;
            to[x + way] = row[x], row[x] = hollow(x, y);
            if (v != y) wake(v, x + way, x + way);
            if (x - 1 < lo) lo = x - 1;
            if (x + 1 > hi) hi = x + 1;
        }
        if (hi >= 0) wake(y, lo < 0 ? 0 : lo, hi >= WORLD_W ? WORLD_W - 1 : hi);
    }
}
// Fire: its shade is how long it still lives. An ember stays, lights what burns
// next to it and makes flames; a flame rises, and the wind decides how far. Row
// by row from the side it rises to
static int alight;  // grains on fire, one time through
static void burn(int from, int end) {
    // a very big fire takes turns: a part of the rows each step
    static int      count, part;
    static unsigned gusts;
    const int       parts = 1 + alight / 40000, size = (end - from) / parts + 1;
    if (part >= parts) part = 0;
    if (part == 0) gusts++;
    const int up = gravity < 0 ? 1 : -1;
    for (int n = part * size; n < (part + 1) * size && n < end - from; n++) {
        const int y = up < 0 ? from + n : end - 1 - n;
        span_t    s = burning[y];
        if (s.hi < s.lo) continue;
        sleep(&burning[y]);
        if (s.lo > 0) s.lo--;
        if (s.hi < WORLD_W - 1) s.hi++;
        const bool     edge = y + up < 0 || y + up >= WORLD_H || gravity == 0, seam = parts > 1 && n == (part + 1) * size - 1;
        uint8_t *      row = world[y], *to = edge ? row : world[y + up];
        const uint8_t *blow = wind[(y * -up + (int)gusts) & 63], *sway = wind[(y * 2 + (int)gusts) & 63], *fuel = wind[y & 63];
        int            lo = WORLD_W, hi = -1;
        // the next row takes its flames from this one, a bit from the side
        for (int x = s.lo; x <= s.hi && !edge; x++) {
            if (KIND(to[x]) != G_AIR && !FLAME(to[x])) continue;
            const uint32_t r    = rnd();
            const int      way  = (r & 3) != 0 ? 0 : sway[x >> 1] > 128 ? -1 : 1;
            const int      of   = x + way < 0 || x + way >= WORLD_W ? x : x + way;
            if (KIND(row[of]) != G_FIRE) continue;
            int life = row[of] >= EMBER << 4 ? EMBER - 1 : row[of] >> 4;
            if ((int)(r >> 8 & 255) >= blow[x]) life--;
            if (KIND(row[x]) != G_FIRE) life -= 2;
            to[x] = life < 0 ? hollow(x, y + up) : (uint8_t)(life << 4 | G_FIRE);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (hi >= 0) widen(&burning[y + up], lo, hi);
        lo = WORLD_W, hi = -1;
        for (int x = s.lo; x <= s.hi; x++) {
            if (KIND(row[x]) != G_FIRE) continue;
            const uint32_t r = rnd();
            count++;
            if (x < lo) lo = x;
            if (x > hi) hi = x;
            // one neighbour each time
            const int u = x + ((r & 3) == 0) - ((r & 3) == 1), v = y + ((r & 3) == 2) - ((r & 3) == 3);
            if (u >= 0 && v >= 0 && u < WORLD_W && v < WORLD_H) {
                const unsigned it = BIT(KIND(world[v][u]));
                if (it & BIT(G_WATER)) {
                    row[x] = hollow(x, y), wake(y, x, x);
                    continue;
                }
                if ((it & BURNS) && (r >> 2 & 7) == 0) world[v][u] = 15 << 4 | G_FIRE, widen(&burning[v], u, u), wake(v, u, u);
            }
            if (!FLAME(row[x])) {
                if ((int)(r >> 8 & 255) > 2 + (fuel[x] >> 3)) continue;  // in patches
                row[x] -= 1 << 4;
                if (FLAME(row[x])) wake(y, x, x);  // nothing rests on it any more
            } else if (!edge && (KIND(to[x]) == G_AIR || FLAME(to[x]))) {
                if (!seam) row[x] = hollow(x, y);  // it went up; the row below comes the next time
            } else if ((r >> 8 & 3) == 0) {
                row[x] = row[x] >> 4 == 0 ? hollow(x, y) : (uint8_t)(row[x] - (1 << 4));
            }
        }
        if (hi >= 0) widen(&burning[y], lo, hi);
    }
    if (++part < parts) return;
    part = 0, alight = count, count = 0;
}
void grains_step(int top) {
    steps++;
    const int from = top > AROUND ? top - AROUND : 0;
    const int end  = top + SCREEN_H + AROUND < WORLD_H ? top + SCREEN_H + AROUND : WORLD_H;
    if (gravity != 0) fall(from, end), slide(from, end);
    burn(from, end);
}

// Four grains and two words at a time
typedef uint32_t __attribute__((may_alias)) word_t;
void grains_draw(uint16_t* out, int top) {
    word_t* to = (word_t*)(void*)out;
    for (int y = top, last = -1; y < top + SCREEN_H; y++) {
        const uint16_t* c    = look[table[y]];
        const word_t*   from = (const word_t*)(const void*)world[y];
        if (table[y] != last) look_move(last = table[y]);
        for (const word_t* end = from + WORLD_W / 4; from < end; from++, to += 2) {
            const uint32_t g = *from;
            if (g == 0) {  // nothing but air: most of the sky
                to[0] = to[1] = c[0] * 0x10001u;
                continue;
            }
            to[0] = c[g & 255] | (uint32_t)c[g >> 8 & 255] << 16;
            to[1] = c[g >> 16 & 255] | (uint32_t)c[g >> 24] << 16;
        }
    }
}
