// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "fault.h"

#include "badger.h"
#include "demo.h"
#include "sound.h"
#include "term.h"

static uint32_t seed = 2463534242u;
static int dice(int most) {  // its own: the ground's dice stay as they were
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return (int)((seed >> 4) % (unsigned)most);
}
static int sign(int a) {
    return a > 0 ? 1 : a < 0 ? -1 : 0;
}
static int size(int a) {
    return a < 0 ? -a : a;
}

// ---- ZeroDivisionError: a black hole. It grows, pulls the grains round and in,
// eats what comes to its middle, and closes again

#define HOLES 3
#define LIFE  (7 * FPS)
#define REACH 48  // pixels, at its largest
#define EATS  6
#define PULLS 2000  // grains it tries to move, each picture

static struct {
    int x, y, age;  // age 0: none
} hole[HOLES];
static int holes;  // made so far

static int reach(int h) {
    const int a = hole[h].age, left = LIFE - a;
    const int r = a < 2 * REACH ? a / 2 : left < REACH ? left : REACH;
    return r < EATS + 2 ? EATS + 2 : r;
}
void fault_hole(void) {
    const int h = holes++ % HOLES;
    int       x = 200, y;
    if (badger_where(&x, &y)) x += x < WORLD_W / 2 ? 80 : -80;  // beside him, where it can be seen
    else x = 120 + holes * 53 % 160;
    hole[h].x = x, hole[h].y = demo_camera() + 128, hole[h].age = 1;
    sound_event(SOUND_SLAM);
}
static void suck(int h) {
    const int R = reach(h), hx = hole[h].x, hy = hole[h].y;
    for (int n = 0; n < PULLS; n++) {
        const int dx = dice(2 * R + 1) - R, dy = dice(2 * R + 1) - R, d2 = dx * dx + dy * dy;
        const int x = hx + dx, y = hy + dy;
        if (d2 > R * R || x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) continue;
        const uint8_t g = grains_row(y)[x];
        const int     kind = g & 15;
        if (kind == G_AIR || kind == G_BONE || kind == G_CRYSTAL) continue;  // the fossils hold
        // inwards, and a little round
        const int ax = -2 * dx + dy, ay = -2 * dy - dx;
        const int tx = x + (2 * size(ax) >= size(ay) ? sign(ax) : 0), ty = y + (2 * size(ay) >= size(ax) ? sign(ay) : 0);
        if ((tx - hx) * (tx - hx) + (ty - hy) * (ty - hy) <= EATS * EATS) {
            grains_fill(G_AIR, x, y, 1, 1);  // gone
            continue;
        }
        if (grains_at(tx, ty) != G_AIR) continue;
        grains_fill(G_AIR, x, y, 1, 1);
        grains_put(kind, g >> 4, tx, ty);
    }
}
static void draw_hole(uint16_t* screen, int h, int camera) {
    const int R = reach(h) < 2 * EATS ? reach(h) / 2 : EATS, a = hole[h].age;
    for (int dy = -R - 5; dy <= R + 5; dy++)
        for (int dx = -R - 5; dx <= R + 5; dx++) {
            const int x = hole[h].x + dx, y = hole[h].y + dy - camera, d2 = dx * dx + dy * dy;
            if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H || d2 > (R + 5) * (R + 5)) continue;
            uint16_t* p = &screen[y * SCREEN_W + x];
            if (d2 <= R * R) *p = 0x0000;
            else if (d2 <= (R + 1) * (R + 1)) *p = 0xFFFF;                                   // where light just escapes
            else if (d2 <= (R + 3) * (R + 3)) *p = (dx * 3 + dy * 5 + a) % 8 < 3 ? 0xFD20 : 0xA01F;  // the light that goes round it
            else *p = (*p >> 1 & 0x7BEF) + 0x0802;                                          // bent and dark
        }
}

// ---- RecursionError: a pit, each level narrower, as the calls that did not come
// back. Another one digs the same pit again at its bottom

#define LEVEL  8   // rows
#define LEVELS 9   // for each error
static int pit_x, pit_top, pit_dug, pit_goal;

void fault_pit(void) {
    if (pit_goal == 0) {
        int x = 200, y;
        if (badger_where(&x, &y)) x += x < WORLD_W / 2 ? -60 : 60;  // the other side than the black hole
        x = x < 40 ? 40 : x > WORLD_W - 41 ? WORLD_W - 41 : x;
        int top = demo_camera();
        while (top < WORLD_H - 1 && grains_at(x, top) == G_AIR) top++;
        pit_x = x, pit_top = top, pit_dug = 0;
    }
    pit_goal += LEVELS * LEVEL;
    if (pit_top + pit_goal > WORLD_H - 2) pit_goal = WORLD_H - 2 - pit_top;
}
static void dig_pit(void) {
    if (pit_dug >= pit_goal) return;
    const int level = pit_dug / LEVEL % LEVELS, half = 36 - level * 4, y = pit_top + pit_dug;  // the next error: a pit in the pit
    for (int x = pit_x - half; x <= pit_x + half; x++) {
        const int kind = grains_at(x, y);
        if (kind != G_AIR && kind != G_BONE && kind != G_CRYSTAL && kind != G_NEON) grains_fill(G_AIR, x, y, 1, 1);
    }
    if (pit_dug % LEVEL == 0) sound_event(SOUND_DIG);
    pit_dug++;
}

// ---- KeyboardInterrupt: he starts, and jumps

void fault_startle(void) {
    badger_bonk(310);
    badger_jump();
}

// ---- The rest: its last line falls, as letters, from the top of the screen: over
// his hole, if there is a badger

void fault_letters(const char* text, size_t len) {
    if (len > TERM_W) len = TERM_W;
    int x = SCREEN_W / 2, y;
    badger_where(&x, &y);
    int left = x - (int)len * 4;
    left = left < 0 ? 0 : left > SCREEN_W - (int)len * 8 ? SCREEN_W - (int)len * 8 : left;
    const int top = demo_camera() + 2;
    for (size_t k = 0; k < len; k++) {
        const uint8_t* bits = term_bits(text[k]);
        for (int i = 0; i < 64; i++) {
            const int x = left + (int)k * 8 + i / 8, y = top + i % 8;
            if (bits[i / 8] >> (i % 8) & 1 && grains_at(x, y) == G_AIR) grains_put(G_LETTER, 8 + i % 8, x, y);
        }
    }
}

void fault_reset(void) {
    for (int h = 0; h < HOLES; h++) hole[h].age = 0;
    holes = pit_goal = pit_dug = 0;
}
void fault_step(void) {
    for (int h = 0; h < HOLES; h++) {
        if (hole[h].age == 0) continue;
        suck(h);
        if (++hole[h].age > LIFE) hole[h].age = 0;
    }
    static unsigned frame;
    if (++frame % 2 == 0) dig_pit();  // a row every other picture
}
void fault_draw(uint16_t* screen, int camera) {
    for (int h = 0; h < HOLES; h++)
        if (hole[h].age > 0) draw_hole(screen, h, camera);
}
