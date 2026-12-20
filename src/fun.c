// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "fun.h"

#include <string.h>

#include "badger.h"
#include "demo.h"
#include "history.h"
#include "play.h"
#include "repl.h"
#include "sound.h"
#include "term.h"

static int  crumb, climb;        // the next character that falls; frames that the prompt goes up
static int  flows, hole;         // frames that the heap runs to the hole, and where that begins
static bool fell;                // once for each time that he starts at the top
static bool heard;               // there was music
static int  silent;              // frames without it
static int  named, take;         // how often he was printed; frames of his double take
static char mute[64];            // what he could not say
static int  mute_n, mended;

#define FALLS  5    // characters in a frame
#define GO_ON  300  // without music he does not wait any longer
#define WAITED 180  // the gag is over

void fun_reset(void) {
    crumb = -1, climb = flows = silent = named = take = mute_n = mended = 0;
    fell = heard = false;
}

// ---- The typed lines lose their hold when he digs under them: the grains that a
// character is drawn with, from the last line up. Then the prompt is alone, and goes up

static void crumble(int camera) {
    for (int n = 0; n < FALLS; crumb--) {
        if (crumb < 0) {
            climb = 1;
            return;
        }
        const int  c = crumb % TERM_W, r = crumb / TERM_W;
        const char k = term_take(c, r);
        if (k == ' ') continue;
        n++;
        const uint8_t* bits = term_bits(k);
        for (int i = 0; i < 64; i++) {
            const int x = c * 8 + i / 8, y = camera + r * 8 + i % 8;
            if (bits[i / 8] >> (i % 8) & 1 && grains_at(x, y) == G_AIR) grains_put(G_LETTER, 8 + i % 8, x, y);
        }
    }
}
// What lies beside the hole runs into it, after him: in each column the upper grains
// go to the side, so the heap slides, and at the edge it pours
static void flow(void) {
    int y = GROUND;
    for (int x = hole - 1 - (flows & 1); x > 0 && x > hole - 190; x -= 2) {
        while (y > GROUND - 60 && grains_at(x, y) != G_AIR) y--;  // from the top of the column beside it
        while (y < GROUND + 8 && grains_at(x, y) == G_AIR) y++;
        for (int n = 0; n < 3 && grains_at(x, y + n) == G_LETTER && grains_at(x, y + n + 1) != G_AIR; n++) {
            const int to = x + 2 < hole ? x + 2 : x + 2 + (x + flows * 8 + n * 5) % 23;  // from the edge some jump further
            if (grains_at(to, y + n - 1) != G_AIR) break;
            grains_fill(G_AIR, x, y + n, 1, 1);
            grains_put(G_LETTER, 8 + (x & 7), to, y + n - 1);
        }
    }
}
static void text_step(int camera) {
    int x, y;
    if (badger_where(&x, &y)) {
        if (y < GROUND + 10) fell = false;
        else if (y > GROUND + 16 && !fell) {
            fell = true;
            if (y < GROUND + 120 && !play_on() && grains_gravity_now() > 0) crumb = TERM_W * TERM_H - 1, climb = 0, flows = 480, hole = x - 15, sound_event(SOUND_LAND);
        }
    }
    if (flows > 0) flow(), flows--, flow(), flows--;
    if (crumb >= 0) crumble(camera);
    else if (climb > 0 && ++climb > 45 && climb % 3 == 0 && !term_up()) climb = 0;
}

// ---- He digs as long as the music plays

// In the lake of 2022 he notices it a little later: when its water has reached him
static bool not_yet(void) {
    int x, y;
    return badger_where(&x, &y) && y > 680 && y < 712 && !badger_resting();
}
static void silence_step(void) {
    if (sound_bar() >= 0) heard = true, silent = 0;
    else if (heard && silent < GO_ON && (silent > 0 || !not_yet())) silent++;
    badger_hold(heard && silent < GO_ON ? silent : 0);
}
bool fun_waited(void) {
    return (silent > WAITED && heard) || badger_resting();
}

// ---- [b] * 3

static bool it_is_there(void) {
    int n = 0;
    for (int y = GROUND - 8; y < GROUND + 8; y++) n += grains_at(MUSHROOM, y) == G_BONE;
    return n > 5;
}
static void take_step(void) {
    static const struct {
        int16_t at;
        int8_t  to;
        int16_t frames;
    } turn[] = {{50, 1, 50}, {88, -1, 90}, {134, 1, 130}, {228, 0, 130}, {318, 1, 60}, {352, -1, 200}};
    int x, y;
    if (!badger_where(&x, &y)) named = take = 0;
    if (!repl_busy()) {
        if (named >= 3 && take == 0 && badger_resting() && x > MUSHROOM - 90 && x < MUSHROOM + 90 && it_is_there()) take = 1;
        named = 0;
    }
    if (take == 0) return;
    if (!badger_resting()) {  // somebody told him something
        take = 0;
        return;
    }
    const int side = x < MUSHROOM ? 1 : -1;
    for (size_t i = 0; i < sizeof(turn) / sizeof(turn[0]); i++)
        if (turn[i].at == take) badger_glance(turn[i].to * side, turn[i].frames);
    if (take == 134) badger_bonk(310);  // what?
    if (++take > 380) take = 0;
}
void fun_named(void) {
    named++;
}
bool fun_noticed(void) {
    return take == 0 && named == 0;
}

// ---- She ate 'say': his mouth moves, and nothing comes

void fun_mute(const char* text, size_t len) {
    mute_n = (int)(len < sizeof(mute) ? len : sizeof(mute));
    memset(mute, ' ', sizeof(mute));
    badger_say(mute, mute_n < 3 ? 3 : (size_t)mute_n);
    memcpy(mute, text, (size_t)mute_n);
    mended = 0;
}
static void mute_step(void) {
    if (mute_n == 0 || !repl_whole("say")) return;
    if (++mended < 40) return;
    badger_say(mute, (size_t)mute_n);
    mute_n = 0;
}
bool fun_spoke(void) {
    return mute_n == 0;
}

void fun_step(int camera) {
    text_step(camera);
    silence_step();
    take_step();
    mute_step();
}
