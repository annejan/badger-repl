// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Stone does not hurry. Every scene is a function that is called again when the
// panel is free and its pause is over: it draws, starts one update, and says how
// long to wait after that. The lights and the motor do not wait for the panel.
//
// Every flash of the panel is somebody's: the first is the X-ray of him, the second
// is the light that goes on, the third is the photographer's.

#include "part.h"

#include <math.h>
#include <string.h>

#include "burrow.h"
#include "drawings.h"
#include "flow.h"
#include "line.h"
#include "pen.h"
#include "plat.h"
#include "waves2018.h"

static unsigned now, resume;  // ms
static uint32_t luck = 8042017;
static int dice(int n) {
    luck = luck * 1664525u + 1013904223u;
    return (int)((luck >> 8) % (unsigned)n);
}

// ---- the panel

static uint8_t was[INK_BYTES], next[INK_BYTES];  // what stands there, what comes; black is 0
static bool    known;                            // whether `was` is true
static uint8_t a[INK_BYTES], b[INK_BYTES];       // to make the two memories in; nobody keeps them. Memory is short here

// Two pictures in one refresh: A (the bones) comes up in white on black and stays
// for a second, then the paper turns white and B (he) is left. The last pushes are shared
// out such that each of the four kinds of pixel gets about as much to one side as
// to the other.
static const wave_t WAVE_XRAY[] = {{12, 0x55}, {12, 0x0A}, {48, 0x00}, {4, 0x99}, {12, 0x81}, {0, 0}};
// So short that it is grey, and what moves leaves its way behind
static const wave_t WAVE_STREAK[] = {{3, 0x18}, {1, 0x08}, {0, 0}};
// One frame to black where A is 0 and B is 1: a breath of grey
static const wave_t WAVE_BREATH[] = {{1, 0x04}, {0, 0}};
// Pressed: the old layer goes, but not quite. The first time the greys go as well:
// white gets back what the breaths took
static const wave_t WAVE_PRESS[] = {{1, 0x10}, {8, 0x18}, {3, 0x10}, {0, 0}};
static const wave_t WAVE_PRESS_GREY[] = {{1, 0x10}, {4, 0x98}, {4, 0x18}, {3, 0x10}, {0, 0}};
// No flash: what is black and what is white, once more. After a flash, or the old picture shines through
static const wave_t WAVE_FIRM[] = {{6, 0x99}, {0, 0}};
// Once more where it is black: the pencil becomes ink
static const wave_t WAVE_INK[] = {{9, 0x11}, {0, 0}};

// The ledger: what the frames left in every pixel, to black minus to white. A panel
// that is pushed to one side for years gets stuck there.
static int8_t owed[INK_H][INK_W];

static void drive(const uint8_t* a, const uint8_t* b, const wave_t* w, int flags) {
    int c[4];
    wave_charge(w, flags, c);
    for (int x = 0; x < INK_W; x++)
        for (int y = 0; y < INK_H; y++) {
            const int at = ink_byte(x, y), bit = ink_bit(y), v = owed[y][x] + c[(a[at] & bit ? 2 : 0) + (b[at] & bit ? 1 : 0)];
            owed[y][x] = (int8_t)(v < -127 ? -127 : v > 127 ? 127 : v);
        }
    ink_update(a, b, w, flags);
}
// Gives some of it back; false: nobody is owed much
static bool settle(void) {
    static const wave_t WAVE_SETTLE[] = {{15, 0x24}, {0, 0}};  // A=0 B=1 to black, A=1 B=0 to white
    int many = 0;
    memset(a, 0xFF, sizeof(a)), memset(b, 0xFF, sizeof(b));
    for (int y = 0; y < INK_H; y++)
        for (int x = 0; x < INK_W; x++)
            if (owed[y][x] < -12) a[ink_byte(x, y)] &= (uint8_t)~ink_bit(y), many++;
            else if (owed[y][x] > 12) b[ink_byte(x, y)] &= (uint8_t)~ink_bit(y), many++;
    if (many) drive(a, b, WAVE_SETTLE, 0);
    return many;
}

static void show(const wave_t* w, int flags) {
    pen_plane(next, 3);
    drive(was, next, w, known ? flags : WAVE_FIRST);
    memcpy(was, next, sizeof(was));
    known = true;
}
// One frame on the way to the sheet; false: it stands there
static bool flow(void) {
    const bool more = flow_plan(a, b, owed) > 0;
    if (more) drive(a, b, WAVE_FLOW, 0);
    pen_plane(was, 3);
    return more;
}
// Greys come up like a Polaroid: breath 0 to 3, light stops after the second
#define BREATHS 4
static void breathe(int n) {
    memset(next, 0xFF, sizeof(next));
    memset(a, 0xFF, sizeof(a));
    for (int y = 0; y < INK_H; y++)
        for (int x = 0; x < INK_W; x++)
            if (sheet[y][x] == 2 || (sheet[y][x] == 1 && n < 2)) a[ink_byte(x, y)] &= (uint8_t)~ink_bit(y);
    drive(a, next, WAVE_BREATH, 0);
}

// ---- the lights and the motor

static const float OFF[4], CANDLE[4] = {70, 22, 0, 26}, EMBER[4] = {34, 8, 0, 0}, GOLD[4] = {90, 52, 0, 0}, PINK[4] = {88, 0, 34, 0},
                   PURPLE[4] = {44, 0, 92, 0}, BLUE[4] = {0, 44, 96, 0}, GREEN[4] = {0, 80, 30, 0}, WHITE[4] = {70, 70, 70, 150};
static float lamp[LEDS][4], base[LEDS][4], haste = 0.1f;  // they go from the one to the other

static void lamps(const float c[4], float much) {
    for (int i = 0; i < LEDS; i++)
        for (int k = 0; k < 4; k++) base[i][k] = c[k] * much;
}
static void kick(int i, const float c[4], float much) {
    if (i < 0 || i >= LEDS) return;
    for (int k = 0; k < 4; k++) lamp[i][k] = fmaxf(lamp[i][k], c[k] * much);
}
static void kick_at(float x, const float c[4], float much) {  // between two lamps: both a bit
    const float at = x / INK_W * LEDS - 0.5f;
    for (int i = 0; i < LEDS; i++) kick(i, c, much * fmaxf(0, 1 - fabsf((float)i - at) * 0.7f));
}

static struct {
    unsigned from, to;
} hum[6];
static void buzz(unsigned wait, unsigned ms) {
    for (int i = 0; i < 6; i++)
        if ((int)(now - hum[i].to) >= 0) {
            hum[i].from = now + wait, hum[i].to = now + wait + ms;
            return;
        }
}
static void hush(void) {
    for (int i = 0; i < 6; i++) hum[i].from = hum[i].to = now;
}

// ---- what is wanted

enum { NOTHING, ASLEEP, DIG, BREAK, FALLS, DARK, SKETCH, SNEK, PAGE, LAYERS, KEEP, KEPT, BURROW, CARD, SCENES };
static const char* const name[SCENES] = {"nothing", "asleep", "dig", "break", "falls", "dark", "sketch", "snek", "page", "layers", "keep", "kept", "burrow", "card"};

static int  scene, step;
static bool resting;
static int  digs, dig_x, hole;                 // scratches not yet seen; where
static bool to_sleep, to_fall, to_land, to_keep, to_snek, to_burrow, to_card;
static unsigned fall_at;

#define TYPED 6
static char typed[TYPED][WORDS_TEXT + 1];       // lines that wait
static int  typeds;
#define OLD 5
static char old[OLD][WORDS_TEXT + 1];           // lines that lie there, the newest first
static int  olds;
static char live[WORDS_TEXT + 1];              // and one that is being typed
static bool living;

static bool told;  // that it waits
static int go(int to) {
    if (to != scene) told = false;
    scene = to, step = -1;
    return 0;
}

// ---- 1: asleep

static void wavy(float y, float high, float w, int tone, float a) {
    for (int x = 0; x < INK_W; x += 4) {
        const float p = y + high * (sinf((float)x * 0.021f + a) + 0.4f * sinf((float)x * 0.067f + a * 3));
        const float q = y + high * (sinf((float)(x + 4) * 0.021f + a) + 0.4f * sinf((float)(x + 4) * 0.067f + a * 3));
        pen_line((float)x, p, (float)x + 4, q, w, tone);
    }
}
static const float SHELL = 322, SHELL_Y = -236, SHELL_SIZE = 0.74f;  // her head at the shell

static void stone(void) {
    pen_clear(1);
    for (int i = 0; i < 9; i++) wavy(6 + (float)i * 14.5f, 3, i % 3 ? 1.1f : 1.9f, i % 3 ? 2 : 3, (float)i * 0.35f);
    for (int i = 0; i < 70; i++) {  // pebbles
        const int x = dice(INK_W), y = dice(INK_H), r = 1 + dice(3);
        pen_line((float)(x - r), (float)y, (float)(x + r), (float)y + 0.4f, (float)r, i % 3 ? 2 : 0);
    }
}
static int asleep(int n) {
    static const char* const label[] = {"Snakestone", "2017, asleep", "", "Please do", "not dig."};
    if (n == 0) {
        lamps(OFF, 0), haste = 0.06f, olds = 0, luck = 8042017;
        stone();
        pen_art(FOSSIL, place(0, 0, 1));
        const place_t p = place_mirror(SHELL, SHELL_Y, SHELL_SIZE);
        pen_art(SNEKNECK, p), pen_art(SNEKHEAD, p), pen_art(SNEKSHUT, p);
        pen_art(PLATE, place(0, 0, 1));
        for (int i = 0; i < 5; i++) pen_text(172, 38 + i * 11, label[i], 1, 8, 3);
        show(WAVE_FULL, 0);
        return 0;
    }
    if (n == 1) {
        show(WAVE_FIRM, 0);
        return 300;
    }
    if (n <= BREATHS + 1) {
        breathe(n - 2);
        return n == BREATHS + 1 ? 0 : 350;
    }
    if (n == BREATHS + 2) ink_rest(), say("ready");
    resting = true;
    if (!digs) return 20;
    resting = false;
    return go(DIG);
}

// ---- 2: somebody digs above

#define TIPS   7
#define CRUMBS 12
static struct {
    float x, y, way;
    int   left;
} tip[TIPS];
static int tips, seen;
static struct {
    int     x, y, speed;
    bool    there;
    uint8_t under[3][3];
} crumb[CRUMBS];

static void lift(int i) {
    if (!crumb[i].there) return;
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 3; x++) sheet[crumb[i].y + y][crumb[i].x + x] = crumb[i].under[y][x];
    crumb[i].there = false;
}
static void lay(int i) {
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 3; x++) {
            uint8_t* p = &sheet[crumb[i].y + y][crumb[i].x + x];
            crumb[i].under[y][x] = *p;
            if (x + y > 0 && x + y < 4) *p = 3;
        }
    crumb[i].there = true;
}
static void claws(int x, int tone) {
    for (int i = -1; i <= 1; i++) {
        const float u = (float)(x + i * 9);
        pen_line(u, -2, u - 1, 8, 5.5f - (float)(i * i), tone), pen_line(u - 1, 8, u - 4, 15 - (float)(i * i) * 2, 2.4f, tone);
    }
}
static int clawed, claw_x;  // for how many pictures more he has his claws through

static int dig(int n) {
    if (n == 0) tips = seen = 0, clawed = 0, memset(crumb, 0, sizeof(crumb)), haste = 0.09f;
    bool awake = false;
    if (clawed && --clawed == 0) claws(claw_x, 0);  // and light comes through
    for (int i = CRUMBS - 1; i >= 0; i--) lift(i);
    if (digs && !clawed) {
        digs--, seen++;
        const int x = dig_x < 12 ? 12 : dig_x > 283 ? 283 : dig_x;
        int       t = tips < TIPS ? tips++ : dice(TIPS);
        tip[t].x = (float)x, tip[t].y = 0, tip[t].way = 1.57f + (float)(dice(100) - 50) * 0.008f, tip[t].left = 5 + seen;
        for (int i = 0, k = 0; i < CRUMBS && k < 4; i++)
            if (!crumb[i].speed) crumb[i].x = x - 14 + dice(28), crumb[i].y = 1 + dice(5), crumb[i].speed = 5 + dice(4), k++;
        if (seen >= 3) claws(x, 3), clawed = 3, claw_x = x;
        if (seen == 3) {  // that she felt: one eye
            const float u = SHELL - 296 * SHELL_SIZE, v = SHELL_Y + 411 * SHELL_SIZE;
            pen_disc(u, v, 8, 0), pen_disc(u, v, 6, 3), pen_disc(u, v, 4.6f, 0), pen_disc(u + 1, v - 1.6f, 2.4f, 3);
            awake = true;
        }
    }
    bool more = clawed || digs;
    for (int t = 0; t < tips; t++) {
        if (!tip[t].left) continue;
        const float w = 0.8f + (float)tip[t].left * 0.32f;
        for (int k = 0; k < 2; k++) {
            tip[t].way += (float)(dice(100) - 50) * 0.016f + (1.57f - tip[t].way) * 0.25f;
            const float x = tip[t].x + cosf(tip[t].way) * 8, y = tip[t].y + sinf(tip[t].way) * 8;
            pen_line(tip[t].x, tip[t].y, x, y, w, 3);
            if (dice(3) == 0) {  // a side way that goes nowhere
                const float a = tip[t].way + (dice(2) ? 0.9f : -0.9f), l = 5 + (float)dice(9);
                pen_line(x, y, x + cosf(a) * l, y + sinf(a) * l, 1.2f, 3);
            }
            tip[t].x = x, tip[t].y = y;
        }
        tip[t].left--, more = true;
        if (tip[t].y > INK_H || (tip[t].x < 156 && tip[t].y > 22)) tip[t].left = 0;  // she is harder than the stone
    }
    for (int i = 0; i < CRUMBS; i++) {
        if (!crumb[i].speed) continue;
        crumb[i].y += crumb[i].speed, crumb[i].speed += 5;
        if (crumb[i].y >= INK_H - 4) crumb[i].y = INK_H - 4, crumb[i].speed = 0;
        if (crumb[i].x < 0) crumb[i].x = 0;
        if (crumb[i].x > INK_W - 3) crumb[i].x = INK_W - 3;
        lay(i), more = true;
        if (!crumb[i].speed) crumb[i].there = false;  // stays
    }
    if (more) show(awake ? WAVE_NORMAL : WAVE_FASTEST, WAVE_PARTIAL);
    return more ? 0 : 20;
}

// ---- 3: the X-ray

static int breaks(int n) {
    if (n == 0) {
        to_fall = false;
        hush(), buzz(0, 650);
        for (int i = 0; i < LEDS; i++) kick(i, WHITE, 1);
        kick_at((float)hole, WHITE, 1.4f), lamps(WHITE, 0.55f), haste = 0.03f;
        pen_clear(0), pen_art(BONES, place(0, 0, 1)), pen_art(CHIP, place(0, 0, 1)), pen_plane(a, 3);  // the bones
        pen_clear(0), pen_art(FALL, place(0, 0, 1)), pen_plane(next, 3);
        drive(a, next, WAVE_XRAY, 0);
        memcpy(was, next, sizeof(was)), known = true;
        return 450;
    }
    if (n == 1) {  // he has time to be drawn well
        show(WAVE_INK, 0);
        return 350;
    }
    if (n == 2) {
        pen_clear(0), show(WAVE_NORMAL, WAVE_PARTIAL);
        return 0;
    }
    return go(FALLS);
}

// ---- 4: the fall

static int falls(int n) {
    static const struct {
        const char* year;
        int         x, y;
    } sign[] = {{"2019", 4, 4}, {"2018", 164, 46}, {"2017", 20, 92}};
    static float y, speed, turn;
    static int   pass, wait;
    const int    side[] = {INK_W * 5 / 8, INK_W * 3 / 8, INK_W / 2, INK_W / 2};
    if (n == 0) pass = wait = 0, y = 70, speed = 8, turn = 0.15f, haste = 0.12f;
    if (wait > 0 && pass > 0) {  // the year he comes by: grey, so that he does not wipe it out
        if (--wait < 3) {
            pen_clear(0);
            const int i = pass - 1;
            pen_text(sign[i].x, sign[i].y, sign[i].year, 4, 32, 1);
            breathe(0);
            return 0;
        }
    }
    pen_clear(0);
    const float size = pass ? 0.48f : 0.96f - (y - 64) * 0.004f;
    const int   x = pass ? side[(pass - 1) & 3] + (int)(y * 0.12f) : 150;
    place_t p = place_turned((float)x, y, size, turn, 150, 64);
    if (pass) p.size *= 1.9f;  // a fat pen: he is there for four frames only
    pen_art(FALL, p);
    const int lit = (int)(y * LEDS / 2 / INK_H);  // the hole above him gets smaller
    for (int i = 0; i < LEDS; i++)
        for (int k = 0; k < 4; k++) base[i][k] = pass == 0 && i >= lit && i < LEDS - lit ? WHITE[k] * 0.3f : pass == 1 ? EMBER[k] * 0.3f : 0;
    if (y - speed < 70 && y >= 70 && pass) kick_at((float)x, CANDLE, 0.5f);
    show(WAVE_STREAK, WAVE_PARTIAL);
    y += speed, speed += pass ? 1.0f : 3.2f, turn += pass ? 0.42f : 0.12f;
    if (y > INK_H + (pass ? 50 : 70)) {
        if (to_land && pass >= 1) return go(DARK);
        if (pass == 9) return go(DARK);  // nobody said that he landed; he did
        y = -50, speed = 10 + (float)(pass > 2 ? 3 : pass);
        wait = ++pass <= 3 ? 3 : 0;
        if (pass > 3) return 120;
        return 60;
    }
    return 0;
}

// ---- 5: eyes in the dark

static void eyes(float x, float y, float gap, float r, float look, float open) {
    for (int i = -1; i <= 1; i += 2) {
        const float u = x + (float)i * gap;
        if (open <= 0) pen_line(u - r, y, u + r, y, 1.6f, 0);
        else pen_disc(u, y, r, 0), pen_disc(u + look * r * 0.45f, y, r * 0.45f, 3);
        if (open > 0 && open < 1) pen_box((int)(u - r) - 1, (int)(y - r) - 1, (int)(r * 2) + 3, (int)(r * 1.1f), 3);
    }
}
static int dark(int n) {
    // what he does, what she does, how long: 9 not there, 0 shut, 5 half open, and a look: 1 left, 2 ahead, 3 right
    static const struct {
        int8_t   he, she;
        int16_t  ms;
    } act[] = {{9, 9, 1000}, {2, 9, 900}, {0, 9, 60}, {2, 9, 700}, {3, 9, 800}, {2, 2, 250}, {2, 2, 600}, {1, 2, 700}, {1, 3, 800}, {1, 0, 60}, {1, 3, 350}, {0, 3, 60}, {1, 3, 700}, {0, 0, 350}};
    if (n == 0) {
        to_land = false, hush(), buzz(0, 380);
        lamps(OFF, 0), memset(lamp, 0, sizeof(lamp));
        pen_clear(3), show(WAVE_NORMAL, WAVE_FIRST);
        return act[0].ms;
    }
    if (n >= (int)(sizeof(act) / sizeof(act[0]))) return go(SKETCH);
    pen_clear(3);
    if (act[n].he != 9) eyes(188, 50, 14, 9, (float)(act[n].he - 2), act[n].he != 0);
    if (act[n].she != 9) eyes(58, 82, 8, 5, (float)(act[n].she - 2), act[n].she != 0);
    if (n == 5) kick(1, GOLD, 0.25f);
    show(WAVE_FASTER, WAVE_PARTIAL);
    return act[n].ms;
}

// ---- 6: the pen

static const place_t* him(void) {
    static place_t p;
    p = place(140, 2, 0.45f);
    return &p;
}
static const place_t* her(void) {
    static place_t p;
    p = place_mirror(283, -235, 0.705f);
    return &p;
}
// Types it letter by letter; true as long as there is more
static bool type(int x, int y, const char* t, int* done, int some) {
    char part[WORDS_TEXT + 1];
    const int length = (int)strlen(t);
    *done = *done + some > length ? length : *done + some;
    memcpy(part, t, (size_t)*done), part[*done] = 0;
    pen_text(x, y, part, 1, 8, 3);
    return *done < length;
}

static int sketch(int n) {
    static int    at, letters;
    static hand_t hand;
    static const art_t* const order[] = {&HEAD, &SHUT, &HATCH, &NECK, &BODY, &TAIL};
    if (n == 0) {  // somebody has a light
        at = 0, letters = 0, hand = (hand_t){0, 0};
        lamps(CANDLE, 0.45f), haste = 0.05f;
        pen_clear(0), show(WAVE_FULL, 0);
        return 350;
    }
    if (at < 6) {
        const bool more = pen_draw(*order[at], *him(), &hand, at == 2 ? 38 : 58);
        if (!more) at++, hand = (hand_t){0, 0};
        float x, y;
        pen_at(&x, &y), kick_at(x, CANDLE, 0.8f);
        buzz(0, 28);
        show(WAVE_FASTEST, WAVE_PARTIAL);
        return 0;
    }
    if (at == 6) {
        at++, show(WAVE_INK, 0);
        return 500;
    }
    if (at == 7) {
        if (!type(4, 4, ">>> b.energy", &letters, 2)) at++, letters = 0;
        show(WAVE_FASTEST, WAVE_PARTIAL);
        return at == 8 ? 500 : 30;
    }
    pen_text(4, 15, "0", 1, 8, 3), show(WAVE_FASTER, WAVE_PARTIAL);
    return go(PAGE) + 900;
}

// ---- 7: she

static void smartie(int tone) {
    pen_disc(128, 64, 5.6f, tone);
    if (tone) pen_line(125.5f, 62.5f, 127.5f, 60.5f, 1.6f, 0);  // it shines
}
static bool brought;  // she is there

static int snek(int n) {
    static int    at, letters;
    static hand_t hand;
    static const art_t* const order[] = {&SNEKHEAD, &SNEKEYE, &SNEKBODY, &SNEKBITS, &TONGUE};
    if (n == 0) at = letters = 0, hand = (hand_t){0, 0}, to_snek = false, brought = true, lamps(GOLD, 0.16f), haste = 0.08f;
    if (at == 0) {
        if (!type(4, 26, ">>> import snek", &letters, 3)) at++;
        show(WAVE_FASTEST, WAVE_PARTIAL);
        return at ? 350 : 30;
    }
    if (at <= 5) {
        const art_t* a = order[at - 1];
        const bool   more = pen_draw(*a, *her(), &hand, at == 4 ? 18 : 60);
        if (at == 4)  // her lamps count her bits
            for (int i = 0; i < LEDS; i++)
                if (hand.stroke >> (LEDS - 1 - i) & 1) kick(i, GOLD, 1);
        buzz(0, 24);
        if (!more) at++, hand = (hand_t){0, 0};
        show(WAVE_FASTEST, WAVE_PARTIAL);
        return 0;
    }
    switch (at++) {
        case 6: smartie(3), show(WAVE_FASTER, WAVE_PARTIAL); return 100;
        case 7: show(WAVE_INK, 0); return 1100;
        case 8:  // gone
            smartie(0), pen_box(109, 55, 14, 14, 0), pen_art(SNEKHEAD, *her());
            show(WAVE_NORMAL, WAVE_PARTIAL), buzz(0, 60);
            return 0;
        case 9: show(WAVE_FIRM, 0); return 600;
        case 10: {  // off and on again
            static const float* const party[LEDS] = {PINK, BLUE, GREEN, GOLD, PURPLE, PINK};
            const float sx = 140 + 97 * 0.45f, sy = 2 + 114 * 0.45f;
            pen_box(4, 15, 8, 8, 0), pen_text(4, 15, "1", 1, 8, 3);
            pen_box((int)sx - 7, (int)sy - 5, 15, 10, 0), pen_art(AWAKE, *him()), pen_art(SMILE, *him());
            for (int i = 0; i < LEDS; i++) kick(i, party[i], 1);
            lamps(PINK, 0.12f), haste = 0.03f;
            show(WAVE_NORMAL, WAVE_PARTIAL), buzz(0, 70), buzz(160, 110);
            return 900;
        }
        default: break;
    }
    if (at - 12 < BREATHS) {
        if (at == 12) pen_tone(HIDE, *him(), 1);  // she is gold: that is lighter
        breathe(at - 12);
        return 400;
    }
    return go(PAGE) + 400;
}
static int page(int n) {  // they sit there until something comes
    if (n == 0) say("ready");
    resting = true;
    if (brought) to_snek = false;
    if (!to_snek && !typeds && !living) return 20;
    resting = false;
    return go(to_snek ? SNEK : LAYERS);
}

// ---- 8: layers

static const int THICK[OLD + 1] = {0, 26, 20, 15, 11, 8};  // the newest, and what lies on the older ones presses them

// The sheet as it was when the first line came: the two of them become a layer too
static uint8_t deep[INK_H][INK_W / 8];
static void press(int top) {
    for (int y = top; y < INK_H; y++) {
        const int a = (y - top) * INK_H / (INK_H - top), b = (y + 1 - top) * INK_H / (INK_H - top);
        for (int x = 0; x < INK_W; x++)
            for (int v = a; v < b && v < INK_H && v < a + 2; v++)
                if (deep[v][x / 8] >> (x & 7) & 1) sheet[y][x] = 3;
    }
}
static void take(void) {  // the line that waits longest
    memcpy(old[0], typed[0], sizeof(old[0]));
    memmove(typed[0], typed[1], sizeof(typed[0]) * (TYPED - 1));
    typeds--;
}
static int layers(int n) {
    static int letters, at, lines;  // since the last quake
    if (n == 0 || at == 0) {  // one more
        if (n == 0) {
            memset(deep, 0, sizeof(deep)), olds = 0, at = 0, lines = 0;
            for (int y = 0; y < INK_H; y++)
                for (int x = 0; x < INK_W; x++)
                    if (sheet[y][x] == 3) deep[y][x / 8] |= (uint8_t)(1 << (x & 7));
        }
        if (!typeds && !living) {
            if (!told) say("ready"), told = true;
            resting = true;
            return 20;
        }
        resting = false;
        olds = olds < OLD ? olds + 1 : OLD;
        memmove(old[1], old[0], sizeof(old[0]) * (OLD - 1));
        if (living) old[0][0] = 0;
        else take();
        letters = living, at = 1, told = false, lines++;
        lamps(EMBER, 0.5f), haste = 0.06f, buzz(0, 130);
        pen_clear(0);
        int y = THICK[1];
        for (int i = 1; i < olds; i++) {
            wavy((float)y + 1.5f, 1.2f, 1.2f, 3, (float)(strlen(old[i]) + (size_t)olds));
            pen_text(4, y + 4, old[i], strlen(old[i]) <= 18 ? 2 : 1, THICK[i + 1] - 5, 3);
            y += THICK[i + 1];
        }
        press(y + 3);
        wavy((float)y + 1.5f, 1.2f, 2.2f, 3, 1);
        if (lines == 9) {  // the ground settles: the only flash while people type, and the ghosts are gone
            lines = 1, hush(), buzz(0, 700), show(WAVE_FULL, 0);
            for (int i = 0; i < LEDS; i++) kick(i, EMBER, 2);
        } else if (lines == 1) show(WAVE_PRESS_GREY, 0);
        else show(WAVE_PRESS, WAVE_PARTIAL);
        return 60;
    }
    if (at == 1) {
        static bool hand;  // somebody types it; else it comes a letter with every frame
        if (letters <= 1) hand = living, flow_start(was);
        if (hand && living) strcpy(old[0], live);
        else if (hand && typeds) take(), hand = false, letters = WORDS_TEXT;
        else if (hand) hand = false, letters = WORDS_TEXT;  // it never came
        const int length = (int)strlen(old[0]), wide = length <= 18 ? 2 : 1;
        char      part[WORDS_TEXT + 1];
        letters = hand ? 2 : letters + 1;
        memcpy(part, old[0], sizeof(part));
        if (!hand && letters < length) part[letters] = 0;
        pen_box(0, 0, INK_W, 23, 0), pen_text(4, 5, part, wide, 16, 3);
        if (hand || letters <= length) kick_at((float)(4 + (int)strlen(part) * 8 * wide), GOLD, 0.7f);
        if (!flow() && !hand && letters >= length) at = 2;
        return 0;
    }
    at = 0, show(WAVE_INK, 0);
    return 500;
}

// ---- 9: the photograph

static void last_picture(void) {
    static const uint16_t heart[14] = {0x1C38, 0x3E7C, 0x7FFE, 0x7FFE, 0xFFFF, 0xFFFF, 0xFFFF, 0x7FFE, 0x7FFE, 0x3FFC, 0x1FF8, 0x0FF0, 0x07E0, 0x0180};
    const place_t p = place(6, 1, 0.238f);
    pen_clear(0);
    pen_art(FLOOR, p), pen_art(HEAD, p), pen_art(AWAKE, p), pen_art(SMILE, p), pen_art(HATCH, p), pen_art(NECK, p), pen_art(BODY, p), pen_art(LEGS, p), pen_art(TAIL, p);
    pen_tone(HIDE, p, 1);
    const place_t q = place(-14, -47, 0.332f);  // where she sits, but larger, or nobody sees her smile
    pen_art(SNEKMASK, q), pen_art(SNEKHEAD, q), pen_art(SNEKEYE, q), pen_art(SNEKBODY, q), pen_art(SNEKMARKS, q);
    pen_text(152, 8, "10", 4, 32, 3);
    for (int y = 0; y < 28; y++)
        for (int x = 0; x < 32; x++)
            if (heart[y / 2] >> (15 - x / 2) & 1) sheet[10 + y][224 + x] = 2;
    pen_text(152, 47, "2017-2027", 1, 8, 3);
    pen_text(152, 66, ">>> your turn", 1, 8, 3);
    pen_line(152, 84, 290, 84, 1.2f, 3);
    pen_text(152, 91, "Please do dig.", 1, 8, 3);
    if (olds) {  // the last thing that somebody typed
        char t[18];
        memcpy(t, old[0], 17), t[17] = 0;
        pen_text(152, 108, t, 1, 8, 2);
    }
}
static int keep(int n) {
    static const float* const party[LEDS] = {PINK, GOLD, BLUE, GREEN, PINK, PURPLE};
    to_keep = false;
    if (n == 0) lamps(OFF, 0), haste = 0.2f, hush();
    if (n < LEDS) {  // the photographer's lamps: look this way
        kick(n, PINK, 0.9f);
        for (int k = 0; k < 4; k++) base[n][k] = PINK[k] * 0.35f;
        buzz(0, 30), settle();  // the flash will wipe out what one sees of this
        return 100;
    }
    if (n == LEDS) {
        lamps(OFF, 0), haste = 0.02f;
        for (int i = 0; i < LEDS; i++) kick(i, WHITE, 1.4f);
        buzz(0, 90);
        last_picture(), show(WAVE_FULL, 0);
        return 0;
    }
    const int b = n - LEDS - 2;
    if (b < 0) {
        show(WAVE_FIRM, 0);
        return 500;
    }
    if (b < BREATHS) {
        breathe(b);
        return 500;
    }
    if (b == BREATHS) {
        for (int i = 0; i < LEDS; i++)
            for (int k = 0; k < 4; k++) base[i][k] = party[i][k] * 0.3f;
        haste = 0.03f, ink_rest();
        return 1800;
    }
    if (b <= BREATHS + LEDS) {
        const int i = b - BREATHS - 1;
        for (int k = 0; k < 4; k++) base[i][k] = 0;
        haste = 0.12f;
        return 260;
    }
    buzz(200, 70), buzz(420, 110);  // a heart, once
    say("kept");
    return go(KEPT) + 600;
}
static int kept(int n) {
    if (n == 0) digs = 0;
    resting = true;
    if (!digs) return 20;
    resting = false;
    return go(ASLEEP);
}

// ---- "Please do dig."

static int      pads, dig_to = -1;   // which are held; where the cable sends him
static unsigned pad_at;              // when one was held last
static bool     alone_there;         // nobody has touched it yet

static int burrow(int n) {
    static bool stands;
    int x, y;
    if (n == 0) {  // the photograph goes with a bang: there was something under it
        to_burrow = false, stands = false, digs = 0, dig_to = -1, pad_at = now, olds = 0;
        for (int i = 0; i < LEDS; i++) kick(i, WHITE, 0.8f);
        lamps(EMBER, 0.25f), haste = 0.08f, buzz(0, 300);
        burrow_start(), burrow_paint(), show(WAVE_FULL, 0);
        return 0;
    }
    if (n == 1) flow_start(was);
    burrow_where(&x, &y);
    int go = pads;
    if (digs) {
        digs = 0, alone_there = false, dig_to = dig_x, pad_at = now;
    }
    if (dig_to >= 0) {
        if (dig_to > x + 8) go = GO_RIGHT;
        else if (dig_to < x - 8) go = GO_LEFT;
        else go = GO_DOWN, dig_to = -1;
        if (now - pad_at > 6000) dig_to = -1;  // there is a stone
    }
    if (go) pad_at = now;
    if (stands) {  // the voltages are off, and it is a picture on paper
        if (!go) return 20;
        stands = resting = false;
    }
    if (flow()) stands = false;
    else if (burrow_still() && now - pad_at > 4000) {
        stands = resting = true, alone_there = false;
        lamps(OFF, 0), ink_rest(), say("ready");
        return 20;
    }
    // while the panel works, the next picture is made
    burrow_step(go, alone_there), burrow_paint();
    if (burrow_bumps()) buzz(0, 45), kick_at((float)x, CANDLE, 0.8f);
    return 0;
}

// ---- the test card: how fast is this ink?

// Three rows of 24. Above: 1 to 24 frames to black, on white. In the middle: as many to
// white, on black. Below: so many to black and as many back. Four corners to find it by
#define PATCH 12
static int card(int n) {
    static unsigned began;
    if (n == 0) {
        to_card = false, lamps(OFF, 0), hush();
        pen_clear(0), show(WAVE_FULL, 0);
        return 300;
    }
    if (n == 1) {
        show(WAVE_FIRM, 0);
        return 1000;
    }
    const int f = n - 2;
    if (f == 0) began = now;
    if (f == 48) {
        char t[40] = "card: 00.0 ms for a step";
        const unsigned each = (now - began) * 10 / 48;
        t[6] = (char)('0' + each / 100 % 10), t[7] = (char)('0' + each / 10 % 10), t[9] = (char)('0' + each % 10);
        say(t), ink_rest(), say("ready");
    }
    if (f >= 48) {
        resting = true;
        return 20;
    }
    pen_clear(0);  // here: 3 to black, 2 to white
    for (int k = 0; k < 24; k++) {
        const int x = 4 + k * PATCH;
        if (f <= k) pen_box(x, 12, PATCH, 32, 3);
        pen_box(x, 48, PATCH, 32, f < 24 ? 3 : f - 24 <= k ? 2 : 0);
        pen_box(x, 84, PATCH, 32, f < 24 ? (f >= 23 - k ? 3 : 0) : f - 24 <= k ? 2 : 0);
    }
    for (int i = 0; i < 4; i++)
        if (f < 24) pen_box(i & 1 ? INK_W - 8 : 0, i & 2 ? INK_H - 8 : 0, 8, 8, 3);
    memset(a, 0xFF, sizeof(a)), memset(b, 0xFF, sizeof(b));
    for (int x = 0; x < INK_W; x++)
        for (int y = 0; y < INK_H; y++)
            if (sheet[y][x] == 3) a[ink_byte(x, y)] &= (uint8_t)~ink_bit(y);
            else if (sheet[y][x] == 2) b[ink_byte(x, y)] &= (uint8_t)~ink_bit(y);
    drive(a, b, WAVE_FLOW, 0);
    memset(was, 0xFF, sizeof(was)), known = false;  // all shades: nobody can go on from here
    return 0;
}

static int nothing(int n) {
    (void)n;
    resting = true;
    if (digs) return go(ASLEEP);
    if (to_snek || typeds || living) return go(SKETCH);
    return 20;
}

static int (*const scenes[SCENES])(int) = {nothing, asleep, dig, breaks, falls, dark, sketch, snek, page, layers, keep, kept, burrow, card};

// ---- alone

static const struct {
    int         ms;  // after the last; below 0: when all is quiet, and that much after it
    const char* line;
} solo[] = {
    {-1500, "dig 96"}, {900, "dig 110"}, {500, "dig 104"}, {1500, "dig 210"}, {420, "dig 222"}, {420, "dig 204"}, {1300, "dig 150"}, {260, "dig 158"}, {260, "dig 146"}, {260, "dig 152"},
    {900, "fall 150"}, {6800, "land"}, {-1500, "snek 0"}, {-3500, "line >>> b.friend(snek)"}, {-900, "line True"}, {-900, "line >>> world.years"}, {-900, "line 10"}, {-900, "line >>> import party"},
    {-600, "beat 0"}, {500, "beat 1"}, {500, "beat 2"}, {500, "beat 3"}, {500, "beat 4"}, {900, "keep"},
};
#define SOLO ((int)(sizeof(solo) / sizeof(solo[0])))
static int      playing = -1;  // the next of these
static unsigned since;         // when the last was, or when it got quiet

static int      beat_was = -1;  // of the music on the wire, 0 to 3

static void happens(const event_t* e) {
    switch (e->word) {
        case W_SLEEP: to_sleep = true; break;
        case W_DIG:
            dig_x = e->x < 0 ? INK_W / 2 : e->x;
            if (digs < 3) digs++;
            if (scene > DIG && scene < KEPT) digs = 0;  // in the burrow he goes there
            kick_at((float)dig_x, CANDLE, 1.1f), buzz(0, 60);
            if (scene <= DIG) buzz(130, 60);
            break;
        case W_FALL: to_fall = true, fall_at = now + (unsigned)(e->t < 0 ? 0 : e->t), hole = e->x < 0 ? dig_x : e->x; break;
        case W_LAND: to_land = true; break;
        case W_SNEK: to_snek = true; if (e->x >= 0) kick_at((float)e->x, GOLD, 1); break;
        case W_LINE:
            if (typeds == TYPED) memmove(typed[0], typed[1], sizeof(typed[0]) * (TYPED - 1)), typeds--;  // the oldest one that waits is lost
            memcpy(typed[typeds++], e->text, sizeof(typed[0]));
            living = false;
            kick_at(INK_W / 2, GOLD, 0.4f);
            break;
        case W_BEAT: {
            if (playing >= 0 && beat_was >= 0) break;  // the real one is better
            const int n = e->x < 0 ? 0 : e->x;
            if (n % 4 == 0) buzz(0, 80);
            for (int i = 0; i < LEDS; i++) kick(i, n % 4 == 0 ? PINK : PURPLE, i % 2 == n % 2 || n % 4 == 0 ? 0.9f : 0.2f);
            break;
        }
        case W_KEEP: to_keep = true; break;
        case W_TYPE: memcpy(live, e->text, sizeof(live)), living = true; break;
        case W_BURROW: to_burrow = true, alone_there = true; break;
        case W_CARD: to_card = true; break;
        default: break;
    }
}
static bool     led;     // the cable told something, the last time then
static unsigned led_at;
static bool leads(void) {  // not for ever: when nobody says more, it is the visitors' again
    return led && (int)(now - led_at) < (part_resting() ? 15000 : 40000);
}
static void play_alone(void) {
    if (playing >= 0) return;
    playing = 0, since = now, led = false;
    if (scene != ASLEEP) to_sleep = true, resting = false;
}

// The wire. It never starts a thing that is not over, and it never ends one
static line_t wire;
static bool   turns, mine, over, was_all;  // it goes from badge to badge; it is her turn; it was
static void   wire_beat(void) {
    double    at;
    const int b = line_now(&wire, now / 1000., &at) == LINE_MUSIC ? (int)at & 3 : -1;
    if (b == beat_was) return;
    beat_was = b;
    if (b < 0) return;
    const bool waits = part_resting();  // then only a little light: it may take all evening
    for (int i = 0; i < LEDS; i++) kick(i, b == 0 ? PINK : PURPLE, (i % 2 == b % 2 || b == 0 ? 0.9f : 0.2f) * (waits ? 0.3f : 0.6f));
    if (b == 0 && !waits) buzz(0, 60);
}
void part_wire(uint8_t byte) {
    const int event = line_byte(&wire, byte, now / 1000.);
    if (event == 0) return;
    if (event >= LINE_TURN_OF && event < LINE_ANSWERED) {  // he goes from badge to badge, and somebody hears that she answers
        turns = wire.known >> LINE_SHA2017 & 1, mine = turns && event == LINE_TURN_OF + LINE_SHA2017, over = false;
        if (mine && !leads()) play_alone();
        if (was_all && event == LINE_TURN_OF + LINE_TANMATSU && !leads() && playing < 0) to_sleep = true, resting = false;  // the next round: a fossil again
        was_all = event == LINE_TURN_OF + LINE_ALL;
        return;
    }
    if (event == LINE_SLAM || event == LINE_DROP) {
        for (int i = 0; i < LEDS; i++) kick(i, WHITE, 0.6f);
        buzz(0, 120);
        if (part_resting() && !leads() && !turns) play_alone();  // that woke her up
    } else if (event == LINE_LAND || event == LINE_FOUND) kick((int)(now / 7 % LEDS), GOLD, 0.5f);
}
int part_answer(uint8_t to[LINE_SIZE]) {
    if (mine && playing < 0 && part_resting()) mine = false, over = true;
    wire.state = mine ? LINE_PLAYS : over ? LINE_DONE : LINE_WAITS;
    return line_reply(&wire, LINE_SHA2017, to);
}
void part_event(const event_t* e) {
    if (e->word == W_HELLO) {
        say("sha2017 1");
        return;
    }
    if (e->word == W_PLAY) {
        play_alone();
        return;
    }
    playing = -1, led = true, led_at = now;  // somebody leads: no longer alone
    happens(e);
}
void part_touch(void) {
    line_report(&wire, LINE_TOUCHED, 0);
    if (playing >= 0) return;
    if (leads()) kick((int)(now / 7 % LEDS), CANDLE, 0.8f);
    else play_alone();
}

// The story first; when it is over, or when nothing has begun, he can be sent around
bool part_pad(int to) {
    if (scene != BURROW && (!to || playing >= 0 || (scene != KEPT && scene != NOTHING))) return pads = 0, false;
    if (scene != BURROW) to_burrow = true;
    if (to) alone_there = false;
    pads = to;
    return true;
}

// ---- time

void part_start(void) {
    scene = NOTHING, step = 0, playing = -1;
    known = resting = brought = to_sleep = to_fall = to_land = to_keep = to_snek = to_burrow = to_card = living = led = false;
    memset(&wire, 0, sizeof(wire)), turns = mine = over = was_all = false, beat_was = -1, pads = 0, digs = typeds = olds = 0, resume = now;
    memset(lamp, 0, sizeof(lamp)), lamps(OFF, 0), hush();
    burrow_make(), flow_start(was);  // they take their memory now: if it is not there, one sees that at the start
    say("ready");
}
bool part_resting(void) { return resting && playing < 0; }
const char* part_scene(void) { return name[scene]; }
const char* part_alone(void) { return playing > 0 ? solo[playing - 1].line : ""; }

static void change(int to) {
    scene = to, step = 0, resume = now, resting = false;
}

void part_tick(unsigned ms) {
    static unsigned lit;
    now = ms;
    if (playing >= 0) {
        const bool quiet = solo[playing].ms < 0;
        if (quiet && (!resting || to_sleep)) since = now;
        if ((int)(now - since) >= (quiet ? -solo[playing].ms : solo[playing].ms)) {
            event_t e;
            if (words_line(solo[playing].line, &e)) happens(&e);
            since = now, resting = false;
            if (++playing == SOLO) playing = -1;
        }
    }

    wire_beat();

    if ((int)(now - lit) >= 20) {
        lit = now;
        // while it waits, one light at a time comes up and goes: somebody is in there
        const unsigned long_is = 5000, in = now % long_is;
        const float    glow = part_resting() && beat_was < 0 && in < 2000 ? sinf((float)in * 0.0015708f) * 0.10f : 0;
        const int      who  = (int)(now / long_is * 5 % LEDS);
        uint8_t out[LEDS][4];
        for (int i = 0; i < LEDS; i++)
            for (int k = 0; k < 4; k++) {
                lamp[i][k] += (base[i][k] - lamp[i][k]) * haste;
                const float v = lamp[i][k] + (i == who ? CANDLE[k] * glow : 0);
                out[i][k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f);
            }
        leds_set(out);
        bool on = false;
        for (int i = 0; i < 6; i++) on |= (int)(now - hum[i].from) >= 0 && (int)(now - hum[i].to) < 0;
        motor_set(on);
    }

    if (ink_busy()) return;
    // these do not wait for the end of a scene
    if (to_sleep) to_sleep = to_fall = to_land = to_keep = to_snek = to_burrow = to_card = living = brought = false, typeds = digs = 0, change(ASLEEP);
    else if (to_card) change(CARD);
    else if (to_keep && scene != KEEP) change(KEEP), to_fall = to_land = to_snek = living = false, typeds = 0;
    else if (to_burrow) change(BURROW), to_fall = to_land = to_snek = living = false, typeds = 0;
    else if (to_fall && (int)(now - fall_at) >= 0 && scene != BREAK && scene != FALLS) brought = false, change(BREAK), to_land = to_snek = false;
    else if (to_land && scene <= DIG) change(DARK);
    else if (to_land && scene != BREAK && scene != FALLS) to_land = false;
    if ((int)(now - resume) < 0) return;
    const int pause = scenes[scene](step);
    step++;
    resume = now + (unsigned)pause;
}
