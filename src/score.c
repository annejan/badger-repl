// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "score.h"

#include <string.h>

#include "badger.h"
#include "demo.h"
#include "play.h"
#include "sound.h"
#include "term.h"

#define STEP  9    // pixels from one step to the next, and two more after each fourth
#define NAME  44   // for the name of the track
#define WIDE  (NAME + 16 * STEP + 6 + 6)
#define LOW   9    // the height of a row of drums
#define HIGH  19   // of one with notes, when there is room
#define MOST  106  // below the text there is no more than that

enum { BY_HAND, ALL, NOTHING };  // what is shown
static int  show, part, left_side;  // part: 0 to 16, how much of it is there
static bool theirs;                 // not the film started the music
static int  rows, high;             // high: it grows and shrinks, in pixels
static uint8_t row[TRACKS];

// The colours of the light on the badge (sound.c), as bright as a screen has them
static const uint16_t colour[TRACKS] = {0xFC46, 0xFD98, 0xE92D, 0xAEBD, 0x3DBC, 0x8E8B, 0x5C9F, 0xFE29, 0xE54A, 0xBFDB, 0xB33A};

void score_reset(void) {
    show = BY_HAND, part = rows = high = 0, theirs = false;
    badger_dance(0);
}
void score_hand(void) {
    theirs = !demo_film();
}
void score_show(bool is) {
    show = is ? ALL : NOTHING;
}
bool score_plays(void) {
    int  at;
    bool mine;
    for (int t = 0; t < TRACKS; t++)
        if (sound_pattern(t, &at, &mine) != NULL && mine) return true;
    return false;
}
static int height(int t, bool tight) {
    return t <= T_DROP || tight ? LOW : HIGH;
}
static int all_rows(bool tight) {
    int sum = 0;
    for (int i = 0; i < rows; i++) sum += height(row[i], tight);
    return sum;
}
void score_step(void) {
    const bool music = sound_bar() >= 0;
    badger_dance(music && theirs && !play_on() ? (int)sound_bpm() : 0);
    int  at;
    bool mine;
    rows = 0;
    for (int t = 0; t < TRACKS && show != NOTHING && !play_on(); t++)
        if (sound_pattern(t, &at, &mine) != NULL && (mine || show == ALL)) row[rows++] = (uint8_t)t;
    const int tall = rows == 0 ? 0 : all_rows(all_rows(false) > MOST) + 7;
    high += tall > high ? (tall - high + 3) / 4 : (tall - high - 3) / 4;
    // he is there: then on the other side, but first it goes out
    int        x, y;
    const bool him = badger_where(&x, &y) && y - demo_camera() > SCREEN_H - high - 30 && y - demo_camera() < SCREEN_H + 20;
    const int  side = him && x > SCREEN_W - WIDE - 40 ? 1 : him && x < WIDE + 40 ? 0 : left_side;
    if (part == 0) left_side = side;
    const int goal = rows == 0 || side != left_side ? 0 : term_bright();
    part += part < goal ? 1 : part > goal ? -1 : 0;
}

static void dot(uint16_t* screen, int x, int y, uint16_t c, int much) {  // much: 0 to 16
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    uint16_t* p = &screen[y * SCREEN_W + x];
    much        = much * part >> 4;
    if (much >= 16) {
        *p = c;
        return;
    }
    const int r = *p >> 11, g = *p >> 5 & 63, b = *p & 31;
    *p = (uint16_t)((r + (((c >> 11) - r) * much >> 4)) << 11 | (g + (((c >> 5 & 63) - g) * much >> 4)) << 5 | (b + (((c & 31) - b) * much >> 4)));
}
static void box(uint16_t* screen, int x, int y, int w, int h, uint16_t c, int much) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(screen, x + i, y + j, c, much);
}
// A hit: the louder, the bigger; round
static void hit(uint16_t* screen, int x, int y, int r, uint16_t c, int much) {
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + 1) dot(screen, x + i, y + j, c, much);
}
static int column(int x0, int s) {  // the middle of a step
    return x0 + NAME + s * STEP + s / 4 * 2 + STEP / 2;
}
static void draw_row(uint16_t* screen, int t, int x0, int y, int h) {
    int              at;
    bool             mine;
    const pattern_t* p = sound_pattern(t, &at, &mine);
    if (p == NULL) return;
    const uint16_t c = colour[t];
    const int      steps = p->len * p->every, now = sound_step(), glow = sound_glow(t);
    const char*    name = sound_name(t);
    for (int i = 0; name[i] != '\0'; i++)
        if (part > 8) term_glyph(screen, name[i], x0 + 3 + i * 8, y + (h - 8) / 2, c);
    int low = 127, top = 0;
    for (int i = 0; i < p->len && h == HIGH; i++)
        for (int n = 0; n < 4; n++)
            if (p->note[i][n] != 0 && p->note[i][n] != HOLD) {
                if (p->note[i][n] < low) low = p->note[i][n];
                if (p->note[i][n] > top) top = p->note[i][n];
            }
    const int room = h - 6;
    for (int s = 0; s < 16; s++) {
        const int      i = ((at - now + s) % steps + steps) % steps, x = column(x0, s);
        int            cell = i / p->every;
        const uint8_t* note = p->note[cell];
        const bool     first = i % p->every == 0 && note[0] != HOLD;
        if (t <= T_DROP) {
            if (note[0] == 0 || !first) {
                dot(screen, x, y + h / 2, s % 4 == 0 ? 0xBDD7 : 0x6B6D, 16);
                continue;
            }
            const bool lit = s == now && glow > 60;
            if (lit) hit(screen, x, y + h / 2, 5, c, glow / 24);
            hit(screen, x, y + h / 2, note[0] + (lit ? 1 : 0), lit ? 0xFFFF : c, 16);
            continue;
        }
        for (int back = 0; note[0] == HOLD && back < p->len; back++) cell = (cell + p->len - 1) % p->len, note = p->note[cell];
        if (note[0] == 0 || note[0] == HOLD) {
            dot(screen, x, y + h / 2, s % 4 == 0 ? 0xBDD7 : 0x6B6D, 16);
            continue;
        }
        const bool lit = s == now && glow > 30;
        for (int n = 0; n < 4 && note[n] != 0; n++) {
            const int up = h != HIGH || top == low ? h / 2 - 1 : h - 4 - (note[n] - low) * room / (top - low) - (top - low < 5 ? 1 : 0);
            // a held one goes on from the step before, over the gap between the fours too
            const int from = first ? x - STEP / 2 + 1 : x - STEP / 2 - (s % 4 == 0 && s > 0 ? 2 : 0);
            box(screen, from, y + up, x + STEP / 2 - from + 1, 2, lit ? 0xFFFF : c, 16);
            if (first) box(screen, from, y + up - 1, 2, 4, lit ? 0xFFFF : c, 16);
        }
    }
}
void score_draw(uint16_t* screen) {
    if (part == 0 || rows == 0) return;
    const int  x0 = left_side ? 4 : SCREEN_W - WIDE - 4, y0 = SCREEN_H - 4 - high;
    const bool tight = all_rows(false) > MOST;
    // dark glass, so that it can be read on every layer
    const uint32_t k = (uint32_t)(16 - part * 11 / 16);
    for (int y = y0; y < y0 + high; y++) {
        const int in = y == y0 || y == y0 + high - 1 ? 2 : y == y0 + 1 || y == y0 + high - 2 ? 1 : 0;
        for (uint16_t *p = screen + y * SCREEN_W + x0 + in, *end = p + WIDE - 2 * in; p < end; p++)
            *p = (uint16_t)(((*p & 0xF81F) * k >> 4 & 0xF81F) | ((*p & 0x07E0) * k >> 4 & 0x07E0));
    }
    // the light: it stands on the step that sounds, and on the edge it runs from one to the next
    const int now = sound_step(), beat = sound_beat();
    if (now >= 0) {
        box(screen, column(x0, now) - STEP / 2, y0 + 3, STEP, high - 5, 0xFFFF, 3);
        const int run = NAME + (now / 4 * 4 * 64 + beat) * (4 * STEP + 2) / 256;
        for (int i = 0; i < 26; i++) {
            const int x = run - i;
            if (x >= NAME) box(screen, x0 + x, y0, 1, 2, i < 3 ? 0xFFFF : 0xFE29, 16 - i * 16 / 26);
        }
    }
    for (int i = 0, y = y0 + 4; i < rows; i++) {
        const int h = height(row[i], tight);
        if (y + h <= y0 + high - 1) draw_row(screen, row[i], x0, y, h);
        y += h;
    }
}
