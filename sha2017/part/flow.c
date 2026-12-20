// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "flow.h"

#include <math.h>
#include <string.h>

#include "pen.h"

#define FAR   63  // white, 0 is black: in the upper six bits
#define WHITE 54  // white enough. The rest is the ghost: to wipe that out too costs twice the charge
#define SHORT 3   // who begins to turn black gets so many frames at least: else a grain that falls by is not seen

// For each pixel: how white, and in the lower two bits how much of SHORT is left. In two
// halves: the ESP32's memory has no large holes
#define HALF (INK_W / 2)
static uint8_t* ink[2];
static uint8_t* column(int x) { return ink[x / HALF] + x % HALF * INK_H; }
static uint8_t  darker[FAR + 1], lighter[FAR + 1];

void flow_start(const uint8_t was[INK_BYTES]) {
    if (!ink[0]) {
        for (int i = 0; i < 2; i++) ink[i] = plat_alloc(HALF * INK_H);
        const float b = expf(-1 / INK_TAU_BLACK), w = expf(-1 / INK_TAU_WHITE);
        for (int i = 0; i <= FAR; i++) {
            darker[i]  = (uint8_t)((float)i * b);
            lighter[i] = (uint8_t)ceilf(FAR - (float)(FAR - i) * w);
        }
    }
    for (int x = 0; x < INK_W; x++)
        for (int y = 0; y < INK_H; y++) column(x)[y] = was[ink_byte(x, y)] & ink_bit(y) ? FAR << 2 : 0;
}

int flow_plan(uint8_t a[INK_BYTES], uint8_t b[INK_BYTES], int8_t owed[INK_H][INK_W]) {
    int moved = 0;
    for (int x = 0; x < INK_W; x++) {
        uint8_t *it = column(x), *to_a = a + ink_byte(x, 0), *to_b = b + ink_byte(x, 0);
        for (int y = 0; y < INK_H; it += 8) {
            unsigned black = 0, white = 0;
            for (int k = 0; k < 8; k++, y++) {
                const int is = it[k] >> 2, must = it[k] & 3;
                black <<= 1, white <<= 1;
                if (must || sheet[y][x] >= 3) {
                    // black enough; but what white has had too much of, it gets back here, where nobody sees it
                    if ((is <= 4 && owed[y][x] >= 0) || owed[y][x] >= FLOW_MOST) {
                        it[k] = (uint8_t)(is << 2);
                        continue;
                    }
                    black |= 1, moved++;
                    it[k] = (uint8_t)(darker[is] << 2 | (must ? must - 1 : is > FAR * 3 / 4 ? SHORT - 1 : 0));
                } else if ((is < WHITE || owed[y][x] > 0) && owed[y][x] > -FLOW_MOST) {
                    white |= 1, moved++;
                    it[k] = (uint8_t)(lighter[is] << 2);
                }
            }
            *to_a++ = (uint8_t)~black, *to_b++ = (uint8_t)~white;
        }
    }
    return moved;
}
