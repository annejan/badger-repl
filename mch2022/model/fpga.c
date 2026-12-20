// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "fpga.h"

#include <string.h>

enum { AIR, DIRT, SAND, WATER, STONE, FIRE, WOOD, BONE, LETTER, NEON, CRYSTAL };

void model_init(model_t* m) {
    memset(m, 0, sizeof(*m));
    m->luck = 1;
}

// ---- The grains: 2 x 2 at a time. Where the blocks begin changes with each pass

static int heavy(uint8_t g) {  // 4: it stays where it is
    static const uint8_t is[16] = {[DIRT] = 4, [STONE] = 4, [WOOD] = 4, [BONE] = 4, [NEON] = 4, [CRYSTAL] = 4, [AIR] = 1, [SAND] = 3, [WATER] = 2, [LETTER] = 3, [11] = 4, [12] = 4, [13] = 4, [14] = 4, [15] = 4};
    return is[g & 15];
}
static void swap(uint8_t* a, uint8_t* b) {
    const uint8_t c = *a;
    *a = *b, *b = c;
}
static int bit(unsigned r, int n) {
    return r >> n & 1;
}
// c: upper left, upper right, lower left, lower right, as the grains fall
static void rule(uint8_t c[4], const int held[4], unsigned r) {
    int h[4];  // it goes along with the grain
    for (int i = 0; i < 4; i++) h[i] = held[i] ? 4 : heavy(c[i]);
#define SWAP(A, B) (swap(&c[A], &c[B]), was = h[A], h[A] = h[B], h[B] = was)
    int was;
    // down; sand sinks in water at half the speed
    for (int i = 0; i < 2; i++) {
        const int up = h[i], low = h[i + 2];
        if (up < 4 && up > low && !(up == 3 && low == 2 && bit(r, i))) SWAP(i, i + 2);
    }
    // to the side and down: past a corner where something can move
    {
        const int a = h[0], b = h[1], l = h[2], d = h[3];
        const int right = a < 4 && b < 4 && a > d, left = b < 4 && a < 4 && b > l, still = bit(r, 2) && bit(r, 3);
        if (right && !still && !(left && bit(r, 4))) SWAP(0, 3);
        else if (left && !still) SWAP(1, 2);
    }
    // to the side: water, and fire
    for (int i = 0; i < 4; i += 2) {
        const int a = h[i], b = h[i + 1];
        if (a < 3 && b < 3 && a != b && (bit(r, 5 + i / 2) || bit(r, 11 + i / 2))) SWAP(i, i + 1);
    }
    // fire goes out, at once in water; wood beside it begins to burn
    int hot = 0, wet = 0;
    for (int i = 0; i < 4; i++) hot |= h[i] == 0, wet |= h[i] == 2;
    const int less = (r >> 7 & 3) == 0, catches = (r >> 9 & 15) == 5;
    for (int i = 0; i < 4; i++) {
        if ((c[i] & 15) == FIRE && (wet || (less && c[i] >> 4 == 0))) c[i] = AIR;
        else if ((c[i] & 15) == FIRE && less) c[i] -= 16;
        else if ((c[i] & 15) == WOOD && hot && catches) c[i] = 15 << 4 | FIRE;
    }
}
static void pass(model_t* m) {
    const int way = m->reg[R_FLAGS] & 3, px = (m->passes ^ m->passes >> 1) & 1, py = m->passes & 1;
    const int wx = m->reg[R_WINDOW_X] << 8 | m->reg[R_WINDOW_X + 1], wy = m->reg[R_WINDOW_Y];
    m->passes++;
    for (int i = 0; i < 160; i++)
        for (int j = 0; j < 128; j++) {
            const unsigned r = m->luck;
            m->luck = (uint16_t)(r >> 1 ^ (r & 1 ? 0xB400 : 0));
            if ((px && i == 159) || (py && j == 127)) continue;
            uint8_t  c[4], *at[4];
            int      held[4];
            for (int k = 0; k < 4; k++) {
                const int row = k >> 1, col = k & 1;
                const int down = way == 0 ? row : way == 1 ? !row : col, right = way < 2 ? col : way == 2 ? row : !row;
                const int x = 2 * i + px + right, y = (m->reg[R_BASE] + 2 * j + py + down) & 255;
                at[k] = &m->grain[y][x], c[k] = *at[k];
                held[k] = x >= wx && x < wx + WINDOW && ((y - wy) & 255) < WINDOW && (m->shape[(y & 63) * 8 + (x & 63) / 8] >> (7 - (x & 7)) & 1);
            }
            rule(c, held, r);
            for (int k = 0; k < 4; k++) *at[k] = c[k];
        }
}
void model_move(model_t* m) {
    for (int i = 0; i < m->reg[R_PASSES]; i++) pass(m);
}

// ---- The picture

static int number(const uint8_t* b, int n) {
    int v = (int8_t)b[0];
    for (int i = 1; i < n; i++) v = v * 256 + b[i];
    return v;
}
uint16_t model_pixel(const model_t* m, int x, int y) {
    static const uint8_t dither[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const int row = (m->reg[R_TOP] + y) & 255, g = m->grain[row][x], kind = g & 15, is = m->colours[AT_ROWS + row];
    int       c = m->colours[AT_LOOK + (is & 7) * 256 + kind * 16 + (g >> 4)], light = (is >> 3 & 31) * 8, full = light ? 255 : 0;  // what shines by itself goes out with its row
    for (int i = 0; i < 2; i++) {
        const uint8_t* l = m->reg + R_LAMP + i * LAMP_SIZE;
        const int      dx = number(l, 2), dy = number(l + 2, 2), far = number(l + 7, 3) + x * x - 2 * x * dx + y * y - 2 * y * dy, on = number(l + 4, 3) - far;
        light += on < 0 ? 0 : on >> 6 > 255 ? 255 : on >> 6;
    }
    if (light > 255) light = 255;
    if (kind == FIRE || kind == LETTER || kind == NEON || kind == CRYSTAL) light = full;
    const int o = m->overlay[y][x];
    if (o) {
        c = m->colours[AT_PALETTE + o], light = full;
        if (kind == WATER) c = ((c & 0xF7DE) >> 1) + (0x22D6 >> 1 & 0x7BEF);
    }
    light += light >> 7;
    const int more = dither[y & 3][x & 3] * 16, red = ((c >> 11) * light + more) >> 8, green = ((c >> 5 & 63) * light + more) >> 8, blue = ((c & 31) * light + more) >> 8;
    return (uint16_t)(red << 11 | green << 5 | blue);
}

// ---- The wire

void model_get(model_t* m, const uint8_t* b, size_t n) {
    const uint8_t* end = b + n;
    const int      what = n ? *b++ : 0;
    if (what == TO_REGISTERS && n == REGISTERS + 1) memcpy(m->reg, b, REGISTERS);
    if (what == TO_SHAPE && n == SHAPE + 1) memcpy(m->shape, b, SHAPE);
    while (what == TO_GRAINS && end - b > 4) {
        int x = b[0] << 8 | b[1], y = b[2], k = b[3] ? b[3] : 256;
        for (b += 4; k > 0 && b < end; k--, x++) m->grain[y][x] = *b++;
    }
    while (what == TO_OVERLAY && end - b > 5) {
        int x = b[0] << 8 | b[1], y = b[2] * 4, k = b[3];
        for (b += 4; k > 0 && b + 1 < end; k--, b += 2, y += 4)
            for (int i = 0; i < 4; i++) m->overlay[y + i][x] = (uint8_t)((b[0] << 8 | b[1]) >> (12 - 4 * i) & 15);
    }
    while (what == TO_COLOURS && end - b > 4) {
        int at = b[0] << 8 | b[1], k = b[2] ? b[2] : 256;
        for (b += 3; k > 0 && b + 1 < end; k--, b += 2) m->colours[at++] = (uint16_t)(b[0] << 8 | b[1]);
    }
}
void model_window(const model_t* m, uint8_t* to) {
    const int wx = m->reg[R_WINDOW_X] << 8 | m->reg[R_WINDOW_X + 1], wy = m->reg[R_WINDOW_Y];
    for (int j = 0; j < WINDOW; j++)
        for (int i = 0; i < WINDOW; i++) {
            const int x = wx + i, y = (wy + j) & 255, kind = x < 320 ? m->grain[y][x] & 15 : 0;
            uint8_t*  b = &to[(y & 63) * 32 + (x & 63) / 2];
            *b = (uint8_t)(x & 1 ? (*b & 0xF0) | kind : (*b & 15) | kind << 4);
        }
}
