// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "grains.h"

#include <string.h>

static uint8_t  world[WORLD_H][WORLD_W];
static int      gravity = 1;
static uint32_t seed    = 2463534242u, steps;

static uint32_t rnd(void) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed;
}

void grains_clear(void) {
    memset(world, G_AIR, sizeof(world));
}
void grains_gravity(int g) {
    gravity = g > 0 ? 1 : g < 0 ? -1 : 0;
}
int grains_at(int x, int y) {
    return x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H ? G_STONE : world[y][x];
}
void grains_fill(int kind, int x, int y, int w, int h) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < WORLD_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < WORLD_W; i++) world[j][i] = (uint8_t)kind;
}
void grains_blob(int kind, int x, int y, int r) {
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r) grains_fill(kind, x + i, y + j, 1, 1);
}

// Dirt and stone stay. Sand falls, slides, and sinks in water. Water falls and
// runs to the side. Row by row from the side they fall to, so that nobody
// moves twice; left to right and back in turn, so that nothing leans
void grains_step(void) {
    steps++;
    if (gravity == 0) return;
    for (int n = 1; n < WORLD_H; n++) {
        const int y = gravity > 0 ? WORLD_H - 1 - n : n;
        uint8_t * row = world[y], *to = world[y + gravity];
        const int back = (steps + (unsigned)n) & 1;
        for (int i = 0; i < WORLD_W; i++) {
            const int x = back ? WORLD_W - 1 - i : i, k = row[x];
            if (k != G_SAND && k != G_WATER) continue;
#define TRY(X) ((X) >= 0 && (X) < WORLD_W && (to[X] == G_AIR || (k == G_SAND && to[X] == G_WATER)))
            const int side = rnd() & 1 ? 1 : -1;
            const int at   = TRY(x) ? x : TRY(x + side) ? x + side : TRY(x - side) ? x - side : -1;
            if (at >= 0) {
                row[x] = to[at], to[at] = (uint8_t)k;
            } else if (k == G_WATER) {  // along the row, a few pixels at a time
                int go = x;
                for (int d = 1; d <= 4 && x + side * d >= 0 && x + side * d < WORLD_W && row[x + side * d] == G_AIR; d++) go = x + side * d;
                if (go != x) row[x] = G_AIR, row[go] = G_WATER;
            }
        }
    }
}

void grains_draw(uint16_t* out) {
    // four shades of each, by the place: the ground does not look flat
    static const uint16_t colour[G_KINDS][4] = {
        {0x0841, 0x0841, 0x0841, 0x0861}, {0x59C5, 0x6206, 0x5184, 0x6A46}, {0xDD8C, 0xE5CD, 0xD54B, 0xEE2F}, {0x22D6, 0x2B17, 0x2296, 0x3358}, {0x632C, 0x6B6D, 0x5AEB, 0x738E}};
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) *out++ = colour[world[y][x]][(x * 7 + y * 13 + (x ^ y)) >> 2 & 3];
}
