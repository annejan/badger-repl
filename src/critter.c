// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A critter is seven by five pixels in a colour of its own. It burrows: left,
// right, up and down go through earth, sand, wood and letters, not through
// stone, bone, crystal or neon. 'dig' goes down, wider. In the open it falls.

#include "critter.h"

#include "demo.h"
#include "sound.h"

#define EVERY 6  // frames from one step to the next: ten a second
#define PUFF  24

enum { FREE, LIVE, PUFFS, POPS };

static struct {
    int  x, y;      // the middle of its feet
    int  is, t;     // FREE...; frames since its last step, or into its end
    int  dir;       // where it looks: -1 or 1
    int  rise;      // frames that it still goes up
    int  what, a, b;
    bool asked;
} c[CRITTERS];
static int made;  // so many were spawned: the colour of the next

static const uint16_t colour[CRITTERS] = {0xF8B2, 0x07FF, 0xFFE0, 0x87E0, 0xFC00, 0xA81F, 0x5D9F, 0xF800, 0xFFFF, 0x07E8, 0xFD9C, 0xC618};
static uint8_t        hue[CRITTERS];

void critters_reset(void) {
    for (int i = 0; i < CRITTERS; i++) c[i].is = FREE;
    made = 0;
}
static bool open(int kind) {
    return kind == G_AIR || kind == G_WATER || kind == G_FIRE;
}
static bool soft(int kind) {  // what it burrows through
    return open(kind) || kind == G_DIRT || kind == G_SAND || kind == G_WOOD || kind == G_LETTER;
}
// Its box: x - 3 to x + 3, y - 4 to y
static bool fits(int x, int y, bool burrow) {
    for (int j = y - 4; j <= y; j++)
        for (int i = x - 3; i <= x + 3; i++)
            if (burrow ? !soft(grains_at(i, j)) : !open(grains_at(i, j))) return false;
    return true;
}
static void carve(int x0, int y0, int x1, int y1) {
    for (int j = y0; j <= y1; j++)
        for (int i = x0; i <= x1; i++)
            if (!open(grains_at(i, j)) && soft(grains_at(i, j))) grains_fill(G_AIR, i, j, 1, 1);
}
// A pixel at a time, as far as it can
static void move(int i, int dx, int dy, bool burrow) {
    while (dx != 0 || dy != 0) {
        const int sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
        if (!fits(c[i].x + sx, c[i].y + sy, burrow)) return;
        c[i].x += sx, c[i].y += sy, dx -= sx, dy -= sy;
        if (burrow) carve(c[i].x - 3, c[i].y - 4, c[i].x + 3, c[i].y);
    }
}
int critter_new(int x) {
    int i = 0;
    while (i < CRITTERS && c[i].is != FREE) i++;
    if (i == CRITTERS) return -1;
    x = x < 4 ? 4 : x > WORLD_W - 5 ? WORLD_W - 5 : x;
    int y = demo_camera() + 3;
    while (y < WORLD_H - 1 && open(grains_at(x, y + 1))) y++;  // on what is there
    c[i].x = x, c[i].y = y, c[i].is = LIVE, c[i].t = c[i].rise = 0;
    c[i].dir = x < WORLD_W / 2 ? 1 : -1, c[i].what = DO_NOTHING, c[i].asked = true;
    carve(x - 3, y - 4, x + 3, y);
    hue[i] = (uint8_t)(made++ % CRITTERS);
    return i;
}
bool critter_asks(int i) {
    if (i < 0 || i >= CRITTERS || c[i].is != LIVE || !c[i].asked) return false;
    c[i].asked = false;
    return true;
}
void critter_do(int i, int what, int a, int b) {
    if (i < 0 || i >= CRITTERS || c[i].is != LIVE) return;
    c[i].what = what, c[i].a = a, c[i].b = b;
    if (what == DO_END || what == DO_POP) c[i].is = what == DO_END ? PUFFS : POPS, c[i].t = 0, sound_event(what == DO_END ? SOUND_DROP : SOUND_BITE);
}
bool critters_asking(void) {
    for (int i = 0; i < CRITTERS; i++)
        if (c[i].is == LIVE && c[i].asked) return true;
    return false;
}
static void act(int i) {
    const int x = c[i].x, y = c[i].y, a = c[i].a, b = c[i].b;
    switch (c[i].what) {
        case DO_LEFT: c[i].dir = -1, move(i, -2, 0, true); break;
        case DO_RIGHT: c[i].dir = 1, move(i, 2, 0, true); break;
        case DO_UP: move(i, 0, -2, true); break;
        case DO_DOWN: move(i, 0, 2, true); break;
        case DO_DIG:  // wider, and so a way down for the badger too
            carve(x - 5, y - 4, x + 5, y + 3);
            move(i, 0, 3, true);
            if (c[i].y == y) move(i, c[i].dir * 2, 0, true);  // something hard: along it
            break;
        case DO_JUMP:
            if (!fits(x, y + 1, false)) c[i].rise = 8;
            break;
        case DO_DROP: grains_blob(a, x - c[i].dir * 7, y - 2, 2); break;
        case DO_MOVE:
            if (a != 0) c[i].dir = a < 0 ? -1 : 1;
            move(i, a < -6 ? -6 : a > 6 ? 6 : a, b < -6 ? -6 : b > 6 ? 6 : b, true);
            break;
    }
    c[i].what = DO_NOTHING;
}
void critters_step(void) {
    for (int i = 0; i < CRITTERS; i++) {
        if (c[i].is == FREE) continue;
        if (c[i].is != LIVE) {
            if (++c[i].t > PUFF) c[i].is = FREE;
            continue;
        }
        if (c[i].rise > 0) {
            c[i].rise--;
            move(i, 0, -1, false);
        } else if (fits(c[i].x, c[i].y + 1, false) && open(grains_at(c[i].x - 4, c[i].y)) && open(grains_at(c[i].x + 4, c[i].y))) {
            move(i, 0, 2, false);  // nothing to hold on to
        }
        if (c[i].y >= WORLD_H - 1) c[i].is = PUFFS, c[i].t = 0;
        if (++c[i].t < EVERY || c[i].asked) continue;  // no answer yet: it waits
        c[i].t = 0;
        act(i);
        c[i].asked = true;
    }
}

static void dot(uint16_t* screen, int x, int y, uint16_t colour) {
    if (x >= 0 && y >= 0 && x < SCREEN_W && y < SCREEN_H) screen[y * SCREEN_W + x] = colour;
}
void critters_draw(uint16_t* screen, int camera) {
    static const char* const body[7] = {".......", "..ooo..", ".o###o.", "o#####o", "o#####o", "o#####o", ".#o#o#."};  // o: its edge
    for (int i = 0; i < CRITTERS; i++) {
        if (c[i].is == FREE) continue;
        const int      x = c[i].x, y = c[i].y - camera, t = c[i].t;
        const uint16_t k = colour[hue[i]];
        if (y < -8 || y > SCREEN_H + 8) continue;
        if (c[i].is == PUFFS) {  // a grey ring that grows and goes
            for (int n = 0; n < 12; n++) {
                static const int8_t ring[12][2] = {{4, 0}, {3, 2}, {2, 3}, {0, 4}, {-2, 3}, {-3, 2}, {-4, 0}, {-3, -2}, {-2, -3}, {0, -4}, {2, -3}, {3, -2}};
                if ((n + t) % 3 != 0 || t > PUFF - 4) dot(screen, x + ring[n][0] * (4 + t / 2) / 4, y - 2 + ring[n][1] * (4 + t / 2) / 4, t < PUFF / 2 ? 0xBDF7 : 0x6B4D);
            }
            continue;
        }
        if (c[i].is == POPS) {  // its pieces fly
            for (int n = 0; n < 10; n++) {
                const int vx = n * 7 % 9 - 4, vy = -(n * 5 % 7) - 2;
                dot(screen, x + vx * t / 3, y - 2 + vy * t / 3 + t * t / 18, n & 1 ? k : 0xFFFF);
            }
            continue;
        }
        for (int j = 1; j < 7; j++)
            for (int n = 0; n < 7; n++)
                if (body[j][n] != '.') dot(screen, x - 3 + n, y - 5 + j, body[j][n] == '#' ? k : 0x0000);
        dot(screen, x + c[i].dir * 2, y - 2, 0x0000);  // its eye
        dot(screen, x + c[i].dir * 2, y - 3, 0xFFFF);
    }
}
