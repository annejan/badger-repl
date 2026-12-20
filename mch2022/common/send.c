// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "send.h"

#include <string.h>

#include "grains.h"
#include "history.h"
#include "plat.h"

static const uint16_t fire[16] = {0x4841, 0x7881, 0xA8E1, 0xD161, 0xE1E1, 0xF261, 0xFAE1, 0xFB61, 0xFC02, 0xFC83, 0xFD24, 0xFDA6, 0xFE48, 0xFEEB, 0xFF70, 0xFFF6};

static void (*out)(const uint8_t*, size_t);
static uint32_t (*changed)[WORLD_W / 32];  // of the world
static bool     quiet;                     // it is what the FPGA told us
#define NOTHING_THERE (-100000)
static int      there = NOTHING_THERE;                // the first of the 256 rows that the FPGA has
static int      window_x, window_y, window_was_x = -1, window_was_y;
static uint8_t  light[WORLD_H];
static uint16_t rows[256];                 // as the FPGA has them
static int      set_is[8], turn;
static _Alignas(4) uint8_t buffer[SEND_MOST + 4];
static size_t   n;

static void begin(int what) {
    buffer[0] = (uint8_t)what, n = 1;
}
static void end(void) {
    if (n > 1) out(buffer, n);
    n = 1;
}
static void room(size_t want) {
    if (n + want > SEND_MOST) end();
}
static void two(int v) {
    buffer[n++] = (uint8_t)(v >> 8), buffer[n++] = (uint8_t)v;
}

// ---- The overlay: the badger and what he says. 15 colours; words of 4 pixels, one above the other

static const uint16_t palette[16] = {0,      0xD659, 0xBD53, 0x30C5, 0xFFBF, 0xA2D2, 0xE12D, 0x8B09,   // the badger's own, from ../../src/badger.c
                                     0xB48D, 0xEB27, 0xFE29, 0xE54A, 0xBD91, 0x8C2B, 0x6930, 0x7DFC};  // and light blue
static uint16_t (*now)[60], (*was)[60];
static int       fade = 32, fade_was = -1;
static uint64_t  touched[SCREEN_W], before[SCREEN_W];
static uint8_t*  nearest;  // for each colour; 0: not known yet

static int index_of(uint16_t c) {
    if (nearest[c]) return nearest[c];
    int best = 1, far = 1 << 30;
    for (int i = 1; i < 16; i++) {
        const int r = (c >> 11) - (palette[i] >> 11), g = ((c >> 5 & 63) - (palette[i] >> 5 & 63)) / 2, b = (c & 31) - (palette[i] & 31), d = 3 * r * r + 6 * g * g + 2 * b * b;
        if (d < far) best = i, far = d;
    }
    return nearest[c] = (uint8_t)best;
}
void overlay_dot(int x, int y, uint16_t colour) {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    const int word = y >> 2, at = 12 - 4 * (y & 3);
    if (!(touched[x] >> word & 1)) touched[x] |= 1ull << word, now[x][word] = 0;
    now[x][word] = (uint16_t)((now[x][word] & ~(15 << at)) | index_of(colour) << at);
}
static void send_overlay(void) {
    begin(TO_OVERLAY);
    for (int x = 0; x < SCREEN_W; x++) {
        uint64_t look = touched[x] | before[x], other = 0;
        for (; look; look &= look - 1) {
            const int w = __builtin_ctzll(look);
            if (!(touched[x] >> w & 1)) now[x][w] = 0;
            if (now[x][w] != was[x][w]) was[x][w] = now[x][w], other |= 1ull << w;
        }
        before[x] = touched[x], touched[x] = 0;
        while (other) {
            const int from = __builtin_ctzll(other);
            int       k    = 0;
            while (from + k < 60 && (other >> (from + k) & 1)) k++;
            other &= ~(((1ull << k) - 1) << from);
            room(4 + 2 * (size_t)k);
            two(x), buffer[n++] = (uint8_t)from, buffer[n++] = (uint8_t)k;
            for (int i = 0; i < k; i++) two(now[x][from + i]);
        }
    }
    end();
}

// ---- His shape
static uint8_t shape[SHAPE];
static struct {
    int16_t x, y;
} body[4000];
static int bodies;
void body_dot(int x, int y) {
    if (bodies < (int)(sizeof(body) / sizeof(body[0]))) body[bodies].x = (int16_t)x, body[bodies++].y = (int16_t)y;
}
static void send_shape(void) {  // where the window is now
    memset(shape, 0, sizeof(shape));
    for (int i = 0; i < bodies; i++) {
        const int x = body[i].x, y = body[i].y;
        if (x >= window_x && x < window_x + WINDOW && y >= window_y && y < window_y + WINDOW) shape[(y & 63) * 8 + (x & 63) / 8] |= (uint8_t)(128 >> (x & 7));
    }
    bodies = 0;
    begin(TO_SHAPE);
    memcpy(buffer + n, shape, SHAPE), n += SHAPE;
    end();
}

// ---- The grains

void ground_changed(int y, int lo, int hi) {
    if (quiet || changed == NULL) return;
    for (int x = lo; x <= hi; x++) changed[y][x >> 5] |= 1u << (x & 31);
}
static void run(int y, int x, int k) {
    const uint8_t* row = grains_row(y);
    for (; k > 0; k -= 256, x += 256) {
        const int part = k > 256 ? 256 : k;
        room(4 + (size_t)part);
        two(x), buffer[n++] = (uint8_t)y, buffer[n++] = (uint8_t)part;
        memcpy(buffer + n, row + x, (size_t)part), n += (size_t)part;
    }
}
static void send_changed(int y) {
    for (int i = 0; i < WORLD_W / 32; i++) {
        if (changed[y][i] == 0) continue;
        for (int x = i * 32; x < i * 32 + 32;) {
            if (!(changed[y][x >> 5] >> (x & 31) & 1)) {
                x++;
                continue;
            }
            int k = 0;  // over the edge of the word too
            while (x + k < WORLD_W && (changed[y][(x + k) >> 5] >> ((x + k) & 31) & 1)) changed[y][(x + k) >> 5] &= ~(1u << ((x + k) & 31)), k++;
            run(y, x, k), x += k;
        }
    }
}
static int base_of(int camera) {
    return (camera & ~1) - 8;
}
static bool has(int y) {
    return y >= 0 && y < WORLD_H;
}
static void send_grains(int camera) {
    static const uint8_t end_of_world[WORLD_W / 2] = {0};
    const int            base = base_of(camera);
    begin(TO_GRAINS);
    for (int y = base; y < base + 256; y++) {
        const bool new = y < there || y >= there + 256;
        if (!has(y)) {  // above the sky, below the deepest stone: air and stone
            if (!new) continue;
            for (int x = 0; x < WORLD_W; x += 160) {
                room(4 + 160);
                two(x), buffer[n++] = (uint8_t)y, buffer[n++] = 160;
                memcpy(buffer + n, end_of_world, 160), n += 160;
            }
        } else if (new) memset(changed[y], 0, sizeof(changed[y])), run(y, 0, WORLD_W);
        else send_changed(y);
    }
    there = base;
    end();
}
void send_window(const uint8_t* answer) {
    const uint8_t* window = answer + 2 + HEARD;  // its id, a count and what it heard come first
    if (window_was_x < 0) return;
    quiet = true;
    for (int y = window_y > window_was_y ? window_y : window_was_y; y < window_y + WINDOW && y < window_was_y + WINDOW; y++) {
        if (!has(y)) continue;
        const uint8_t *row = grains_row(y), *from = window + (y & 63) * 32;
        for (int x = window_x > window_was_x ? window_x : window_was_x; x < window_x + WINDOW && x < window_was_x + WINDOW; x++) {
            const int kind = x & 1 ? from[(x & 63) / 2] & 15 : from[(x & 63) / 2] >> 4;
            if (kind == (row[x] & 15)) continue;
            if (kind == G_AIR) grains_fill(G_AIR, x, y, 1, 1);
            else grains_put(kind, 4 + (x * 7 + y * 5) % 8, x, y);
        }
    }
    quiet = false;
}

// ---- The colours

static void send_set(int t, int y, bool all) {
    const uint16_t* look = grains_look(y);
    for (int kind = 0; kind < G_KINDS; kind++) {
        if (!all && kind != G_WATER) continue;
        room(3 + 32);
        two(AT_LOOK + (t & 7) * 256 + kind * 16), buffer[n++] = 16;
        for (int s = 0; s < 16; s++) two(t == 0 && kind == G_AIR ? (s < 8 ? 0x41F3 : s < 12 ? 0xC69F : 0xFFDC) : t == 0 && kind == G_WATER ? ((s + turn / 8) % 5 == 0 ? 0xBF1F : s & 1 ? 0x6D3C : 0x543A) : kind == G_FIRE ? fire[s] : look[s << 4 | kind]);  // the night, its stars and its rain
    }
}
static void send_colours(int camera) {
    const int base = base_of(camera);
    int       sets[8], ys[8], k = 0;
    begin(TO_COLOURS);
    for (int y = base; y < base + 256; y++) {
        const int  in = y < 0 ? 0 : y >= WORLD_H ? WORLD_H - 1 : y, t = grains_table(in);
        if (k == 0 || sets[k - 1] != t) {
            if (k < 8) sets[k] = t, ys[k++] = in;
            if (set_is[t & 7] != t) set_is[t & 7] = t, send_set(t, in, true);
        }
        const uint16_t is = (uint16_t)(light[in] << 3 | (t & 7));
        if (rows[y & 255] != is) {
            rows[y & 255] = is;
            room(5);
            two(AT_ROWS + (y & 255)), buffer[n++] = 1, two(is);
        }
    }
    turn++;  // the water of one set each time
    send_set(sets[turn % k], ys[turn % k], false);
    end();
}
void send_fade(int l) {
    fade = l < 0 ? 0 : l > 32 ? 32 : l;
}
static void send_palette(void) {
    if (fade == fade_was) return;
    fade_was = fade;
    begin(TO_COLOURS);
    two(AT_PALETTE), buffer[n++] = 16;
    for (int i = 0; i < 16; i++) two((palette[i] >> 11) * fade / 32 << 11 | (palette[i] >> 5 & 63) * fade / 32 << 5 | (palette[i] & 31) * fade / 32);
    end();
}
void send_light(int y, int l) {
    if (has(y)) light[y] = (uint8_t)(l < 0 ? 0 : l > 31 ? 31 : l);
}

// ---- All of it

void send_init(void (*to)(const uint8_t*, size_t)) {
    out = to;
    changed = plat_alloc(sizeof(*changed) * WORLD_H);
    now = plat_alloc(SCREEN_W * sizeof(*now)), was = plat_alloc(SCREEN_W * sizeof(*was)), nearest = plat_alloc(65536);
}
static void put(uint8_t* to, int bytes, int v) {
    while (bytes-- > 0) to[bytes] = (uint8_t)v, v >>= 8;
}
void send_picture(const picture_t* p) {
    const int base = base_of(p->camera);
    send_grains(p->camera);
    send_colours(p->camera);
    send_palette();
    send_overlay();
    window_was_x = window_x, window_was_y = window_y;
    window_x = (p->window_x - WINDOW / 2) & ~1, window_y = (p->window_y - WINDOW / 2) & ~1;
    if (window_x < 0) window_x = 0;
    if (window_x > WORLD_W - WINDOW) window_x = WORLD_W - WINDOW;
    if (window_y < base) window_y = base;
    if (window_y > base + 256 - WINDOW) window_y = base + 256 - WINDOW;
    send_shape();
    begin(TO_REGISTERS);
    uint8_t* r = buffer + 1;
    memset(r, 0, REGISTERS);
    r[R_TOP] = (uint8_t)p->camera, r[R_BASE] = (uint8_t)base, r[R_PASSES] = (uint8_t)p->passes, r[R_FLAGS] = (uint8_t)p->way;
    put(r + R_WINDOW_X, 2, window_x), r[R_WINDOW_Y] = (uint8_t)window_y;
    memcpy(r + R_LED, p->led, 3);
    for (int i = 0; i < 2; i++, r += LAMP_SIZE) {
        const int x = p->lamp[i].x, y = p->lamp[i].y - p->camera;
        if (p->lamp[i].strong <= 0 || y < -400 || y > 400 + SCREEN_H || x < -100 || x > 400) continue;  // off; and the FPGA's numbers have 20 bits
        put(r + R_LAMP, 2, x), put(r + R_LAMP + 2, 2, y), put(r + R_LAMP + 4, 3, p->lamp[i].strong), put(r + R_LAMP + 7, 3, x * x + y * y);
    }
    n = 1 + REGISTERS;
    end();
}
void send_all(int camera) {
    (void)camera;
    there = NOTHING_THERE, window_was_x = -1;
    for (int i = 0; i < 8; i++) set_is[i] = -1;
    memset(rows, 255, sizeof(rows));
    begin(TO_OVERLAY);
    for (int x = 0; x < SCREEN_W; x++) {
        room(4 + 128);
        two(x), buffer[n++] = 0, buffer[n++] = 64;
        memset(buffer + n, 0, 128), n += 128;
    }
    end();
    memset(was, 0, SCREEN_W * sizeof(*was)), memset(before, 0, sizeof(before)), memset(touched, 0, sizeof(touched));
    fade_was = -1;
}
