// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "burrow.h"

#include <string.h>

#include "badger.h"
#include "cave.h"
#include "demo.h"
#include "grains.h"
#include "history.h"
#include "pen.h"
#include "sound.h"
#include "term.h"

// One more than there are: the end of the world. No colours: this is ink
const layer_t layers[LAYERS + 1] = {{.year = 2017, .top = GROUND}, {.top = 90}, {.top = WORLD_H}};

// ---- What his code asks of the demo

static bool bumps;
int  demo_camera(void) { return 0; }
void demo_look(int y) { (void)y; }
int  sound_beat(void) { return -1; }
int  sound_step(void) { return -1; }
int  sound_bar(void) { return -1; }
void sound_event(int sound) {
    if (sound == SOUND_DIG || sound == SOUND_LAND) bumps = true;
}
char term_at(int col, int row) {
    (void)col, (void)row;
    return ' ';
}
bool cave_ledge(int x, int y) {
    (void)x, (void)y;
    return false;
}
void term_glyph(uint16_t* screen, char c, int x, int y, uint16_t colour) {
    (void)screen, (void)colour;
    const char t[2] = {c, 0};
    pen_text(x, y, t, 1, 8, 3);
}
void overlay_dot(int x, int y, uint16_t colour) {  // his lines are dark, he is light
    if (x < 0 || y < 0 || x >= INK_W || y >= INK_H) return;
    const int light = (colour >> 11) * 2 * 3 + (colour >> 5 & 63) * 6 + (colour & 31) * 2;  // to 626
    sheet[y][x] = light < 320 ? 3 : 0;
}

// ---- The ground

static uint32_t luck;
static int dice(int n) {
    luck = luck * 1664525u + 1013904223u;
    return (int)((luck >> 8) % (unsigned)n);
}
static int turn, last, waits, plan;

static void letters(const char* t, int x, int y, int wide, int high) {
    pen_clear(0), pen_text(x, y, t, wide, high, 3);
    for (int j = 0; j < INK_H; j++)
        for (int i = 0; i < INK_W; i++)
            if (sheet[j][i]) grains_put(G_STONE, 8, i, j);
}
void burrow_make(void) {
    static bool made;
    if (!made) grains_init(), made = true;
}
void burrow_start(void) {
    luck = 2017, turn = last = waits = plan = 0, bumps = false;
    grains_clear(), grains_gravity(1);
    grains_fill(G_DIRT, 0, GROUND, WORLD_W, WORLD_H - GROUND);
    for (int i = 0; i < 9; i++) grains_blob(G_STONE, dice(WORLD_W), GROUND + 14 + dice(WORLD_H - GROUND - 14), 1 + dice(2));  // small enough for him
    static const int16_t sand[][3] = {{62, 60, 13}, {84, 68, 10}, {172, 52, 10}, {244, 60, 12}, {150, 112, 11}, {28, 92, 9}};
    for (int i = 0; i < 6; i++) grains_blob(G_SAND, sand[i][0], sand[i][1], sand[i][2]);
    letters("2017", 250, 112, 1, 14), letters("SHA", 8, 110, 1, 14);
    grains_fill(G_SAND, 190, GROUND - 5, 40, 5);  // somebody's heap
    badger_reset(), badger_drop(120);
}

// ---- What happens

static bool in_the_way(int dir, int x, int y) {  // earth, at the height of his body
    int n = 0;
    for (int dx = 10; dx < 16; dx++)
        for (int dy = -5; dy <= 5; dy += 2) {
            const int k = grains_at(x + dir * dx, y + dy);
            n += k != G_AIR && k != G_WATER;
        }
    return n > 6;
}
static void tell(int go) {
    int x, y;
    if (!badger_where(&x, &y)) return;
    const int way = go & GO_UP ? -1 : go & GO_DOWN ? 1 : 0;
    if (way && way != grains_gravity_now()) {  // the whole glass is turned over: he, and the sand
        grains_gravity(way);
        return;
    }
    if (way) badger_dig(0, 400);
    else {
        const int dir = go & GO_LEFT ? -1 : 1;
        if (in_the_way(dir, x, y)) badger_dig(dir, 60);
        else badger_walk(dir, 24);
    }
}
void burrow_step(int go, bool alone) {
    static const uint8_t thinks[] = {GO_DOWN, GO_RIGHT, GO_RIGHT, GO_DOWN, GO_LEFT, GO_LEFT, GO_LEFT, GO_UP, GO_RIGHT, GO_RIGHT, GO_DOWN, GO_LEFT};
    waits = badger_resting() ? waits + 1 : 0;
    if (alone && !go && waits > 24 && plan < (int)sizeof(thinks)) go = thinks[plan++], last = 0;
    if (go && (go != last || waits > 2)) tell(go), waits = 0;
    if (!go && last && !alone) badger_stop();  // the finger went up
    last = alone ? 0 : go;
    for (int i = 0; i < 2; i++) grains_step(0), badger_step();  // they count in 60ths
    turn++;
}
bool burrow_still(void) { return waits > 60; }
bool burrow_bumps(void) {
    const bool was = bumps;
    bumps = false;
    return was;
}
void burrow_where(int* x, int* y) {
    if (!badger_where(x, y)) *x = INK_W / 2, *y = 0;
}

void burrow_paint(void) {
    for (int y = 0; y < INK_H; y++) {
        const uint8_t *row = grains_row(y), *up = grains_row(y ? y - 1 : 0), *low = grains_row(y < INK_H - 1 ? y + 1 : y);
        for (int x = 0; x < INK_W; x++) {
            const int k = row[x] & 15;
            int       tone = 0;
            if (k == G_DIRT) tone = (y % 4 == 0 && (x + y / 4 * 5 + (row[x] >> 4 & 3)) % 11 < 2) || (up[x] & 15) == G_AIR || (low[x] & 15) == G_AIR ? 3 : 0;  // an edge is a line
            else if (k == G_STONE) tone = 3;
            else if (k != G_AIR) tone = 3;
            sheet[y][x] = (uint8_t)tone;
        }
    }
    badger_draw(NULL, 0);
}
