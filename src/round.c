// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "round.h"

#include "badger.h"
#include "cave.h"
#include "demo.h"
#include "finale.h"
#include "grains.h"
#include "plat.h"
#include "sound.h"
#include "space.h"

#define ASK   6          // frames from one question to the next: each badge is asked 3 times a second
#define LOST  (2 * FPS)  // without an answer: pulled out
#define MOST  (90 * FPS) // nobody keeps him longer
#define FIRST LINE_MCH2022
#define LAST  LINE_STAR

static struct {
    unsigned heard;  // the frame, or 0
    uint8_t  state, count;
} of[LAST + 1];
static line_t   back;
static unsigned frame;
static int      turn = LINE_TANMATSU, number, known;
static uint8_t  way[LAST + 1];  // still to go to
static int      ways;
static enum { HOME, LEAVES, AWAY, RETURNS } is;
static int      t, gold, leapt;

static void hand(int who) {
    turn = who, number = (number + 1) & 255, t = 0;
}
bool round_there(int who) {
    return who >= FIRST && who <= LAST && of[who].heard != 0 && frame - of[who].heard < LOST;
}
int round_visit(int who) {
    int x, y, n = 0;
    if (is == HOME && !badger_where(&x, &y)) return 0;
    for (int w = FIRST; w <= LAST; w++)
        if ((who == LINE_ALL || who == w) && round_there(w) && ways <= LAST) way[ways++] = (uint8_t)w, n++;
    if (n > 0 && is == HOME) is = LEAVES, t = 0, badger_walk(1, -1);
    return n;
}
bool round_back(void) {
    return is == HOME && ways == 0;
}
void round_reset(void) {
    is = HOME, ways = gold = leapt = 0;
    if (turn != LINE_TANMATSU) hand(LINE_TANMATSU);
}
void round_byte(uint8_t in) {
    if (line_byte(&back, in, 0) != LINE_ANSWERED) return;
    const int who = back.got[2] & 15;
    if (who < FIRST || who > LAST) return;
    const bool was = round_there(who);
    of[who].state = back.got[2] >> 4, of[who].heard = frame > 0 ? frame : 1;
    if (was && of[who].count != back.got[3] >> 4) gold += 40, sound_event(SOUND_FOUND);  // somebody touched it: here it rains a little
    of[who].count = back.got[3] >> 4;
}
static void home(void) {
    hand(LINE_TANMATSU), is = RETURNS;
    badger_enter((LEDGE_L + LEDGE_R) / 2, demo_camera() + 8);
}
void round_step(void) {
    int        x, y;
    const bool here = badger_where(&x, &y);
    for (; gold > 0 && frame % 2 == 0; gold--) {
        const int u = (int)(frame * 7919u >> 3) % SCREEN_W, v = demo_camera() + 2;
        if (grains_at(u, v) == G_AIR) grains_put(G_LETTER, (int)(frame >> 1 & 15), u, v);
        if (gold % 4 == 0) {
            gold--;
            break;
        }
    }
    t++;
    switch (is) {
        case LEAVES:  // into the badge on the cave's wall, and out of the next one
            if (here && t < 5 * FPS && !(leapt > 0 && t > leapt + 17)) {
                if (leapt == 0 && t > 20 && badger_resting()) leapt = t, badger_leap(1);  // he looks at it first
                break;
            }
            for (int i = 0; here && i < 90; i++) {
                const int u = x - 6 + i * 37 % 31, v = y - 20 + i * 23 % 29;
                if (grains_at(u, v) == G_AIR) grains_put(G_LETTER, i & 15, u, v);
            }
            sound_event(SOUND_DROP), sound_event(SOUND_FOUND), badger_reset(), is = AWAY, leapt = 0;
            hand(way[0]);
            break;
        case AWAY: {
            if (here) {  // somebody called him: b = Badger()
                round_reset();
                break;
            }
            const int w = way[0];
            if (round_there(w) && t < MOST && (t < FPS || of[w].state != LINE_DONE)) break;
            for (int i = 1; i < ways; i++) way[i - 1] = way[i];
            ways--;
            if (ways > 0) hand(way[0]);
            else home();
            break;
        }
        case RETURNS:
            if (t > 20 && badger_resting()) is = HOME;
            break;
        default: break;
    }
}
int round_tell(uint8_t to[LINE_SIZE]) {
    static int asked = FIRST;
    frame++;
    if (frame % ASK != 0) return 0;
    asked   = asked == LAST ? FIRST : asked + 1;
    int now = 0;
    for (int w = FIRST; w <= LAST; w++) now |= round_there(w) << w;
    // At the end all of them play. And who was just plugged in hears whose turn it is
    const bool together = is == HOME && (space_on() || finale_on());
    if (is == HOME && (turn != (together ? LINE_ALL : LINE_TANMATSU) || now != known)) hand(together ? LINE_ALL : LINE_TANMATSU);
    known = now;
    line_message(to, LINE_TURN, turn | asked << 4, number, known);
    return LINE_SIZE;
}
