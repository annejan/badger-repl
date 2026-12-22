// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// BADGER: the starfish's part in ">>> badger", an app for the Hacker Hotel 2027 badge
// (github.com/badgeteam/hackerhotel2027-firmware, apps/). The Tanmatsu conducts it over the
// wire, as the others (../src/line.h); infrared is for the people that stand around it: their
// stars say hello, and it tells the Tanmatsu. Alone it sleeps, as deep in the sea.
// No floats and no library: an app has neither.
#include "hhapp.h"

static const hh_api_t* hh;
// ---- The wire
#ifdef WIRE  // sim.c
bool wire_read(uint8_t* byte);
void wire_write(const uint8_t* bytes, int n);
static void wire_open(void) {}
#elif defined(HH_UART_BUFFER)  // J3: pin 1 in, pin 2 back, on the wire that all badges share (API 10 went to HH_ANIMATION upstream)
static uint8_t wire_in[HH_UART_BUFFER(127)];
static void wire_open(void) { hh->uart_open(115200, HH_UART_8N1 | HH_UART_OPEN_DRAIN, wire_in, sizeof(wire_in)); }
static bool wire_read(uint8_t* byte) {
    int n;
    while ((n = hh->uart_read(byte, 1)) < 0) {}  // the CRC finds what is lost
    return n > 0;
}
static void wire_write(const uint8_t* bytes, int n) { hh->uart_write(bytes, (unsigned)n); }
#else  // a firmware without a UART for apps: infrared and buttons only
static void wire_open(void) {}
static bool wire_read(uint8_t* byte) { return (void)byte, false; }
static void wire_write(const uint8_t* bytes, int n) { (void)bytes, (void)n; }
#endif
enum { START = 0xB5, BEAT = 1, QUIET, EVENT, TURN, ANSWER };          // as in ../src/line.h
enum { SLAM = 2, DROP };
enum { ALL = 0, TANMATSU, MCH2022, SHA2017, STAR };
enum { WAITS, PLAYS, DONE };
enum { TOUCHED = 1, FRIEND };
#define HELLO 'B'  // our infrared packet: one byte, the colour of who sends it

static uint32_t now, heard_at, beat_at, beat_ms, slam_at, turn_at, look_at;
static bool     turned, conducted, music, slammed, greeted;
static uint8_t  beats, turn, number, friends, state, kind, count, value;
static struct {
    uint32_t at;
    uint8_t  hue, arm;
    bool     on;
} guest[4];

static uint8_t crc(const uint8_t* p, int n) {
    uint8_t c = 0xFF;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 7 : c << 1);
    }
    return c;
}
static void report(uint8_t what, uint8_t with) { kind = what, value = with, count = (count + 1) & 15; }
static void answer(void) {
    uint8_t m[6] = {START, ANSWER, (uint8_t)(STAR | state << 4), (uint8_t)(kind | count << 4), value, 0};
    m[5] = crc(m, 5);
    wire_write(m, 6);
}
static void message(const uint8_t* m) {
    heard_at = now, conducted = true;
    if (m[1] == QUIET) music = false;
    if (m[1] == BEAT && m[4]) {
        beat_ms = 60000u / m[4], beats = m[2] >> 2 & 3;
        beat_at = now - m[3] * beat_ms / 256, music = true;
    }
    if (m[1] == TURN) {
        if (number != m[3] || !turned) turn = m[4] >> STAR & 1 ? m[2] & 15 : TANMATSU, number = m[3], turned = true, turn_at = now, greeted = false, state = turn == STAR ? PLAYS : WAITS;
        if (m[2] >> 4 == STAR) answer();
    }
    if (m[1] == EVENT && (m[2] == SLAM || m[2] == DROP)) slam_at = now, slammed = true;
}
static void listen(void) {
    static uint8_t got[6], n;
    for (uint8_t b; wire_read(&b);) {
        got[n++] = b;
        if (n == 6 && got[0] == START && crc(got, 5) == b) message(got), n = 0;
        while (n == 6 || (n && got[0] != START)) {
            n--;
            for (int i = 0; i < n; i++) got[i] = got[i + 1];
        }
    }
    if (conducted && now - heard_at > 1000) conducted = music = turned = false, turn = TANMATSU, state = WAITS;
}

// ---- The light. What is brightest wins
static uint8_t most(uint32_t a, uint32_t b) { return (uint8_t)(a > b ? a > 255 ? 255 : a : b > 255 ? 255 : b); }
static void mono(uint16_t s, uint32_t v) {
    if (s != HH_NONE) hh->set(s, most(v, hh->get(s)));
}
static void colour(int i, uint8_t hue, uint8_t full, uint32_t v) {
    const hh_rgb_t* l = &hh->rgb[i];
    const uint32_t  c = hh->hsv(hue, full, (uint8_t)(v > 255 ? 255 : v));
    mono(l->r, HH_RED(c)), mono(l->g, HH_GREEN(c)), mono(l->b, HH_BLUE(c));
}
// v at r, less beside it
static uint32_t ridge(int at, int r, int v, int wide) {
    const int far = (at > r ? at - r : r - at) * v / wide;
    return far < v ? (uint32_t)(v - far) : 0;
}
static void ring(int r, int v, int wide, uint8_t hue, uint8_t full) {
    if (v <= 0) return;
    for (int y = 0; y < HH_GRID_H; y++)
        for (int x = 0; x < HH_GRID_W; x++)
            if (hh->grid[y][x] != HH_NONE) mono(hh->grid[y][x], ridge(hh->polar[hh->grid[y][x]][0], r, v, wide));
    for (int i = 0; i < HH_EDGE_COUNT; i++) mono(hh->edge[i], ridge(hh->polar[hh->edge[i]][0], r, v, wide));
    for (int i = 0; i < HH_RGB_COUNT; i++) colour(i, hue, full, ridge(hh->polar[hh->rgb[i].r][0], r, v, wide));
}

// Our badger, with his sunglasses: . nothing, - dim, + half, # full
static const char* const badger[14] = {
    ".##...........##.", ".#+#.........#+#.", ".#++#########++#.", "..#####---#####..", "..####-###-####..", ".#####-###-#####.", ".---------------.",
    ".#-----###-----#.", ".##---#####---##.", "..#####---#####..", "...####---####...", "....####-####....", ".....##+++##.....", "......#####......"};
static void face(int dy, uint32_t v) {
    for (int y = 0; y < 14; y++)
        for (int x = 0; x < HH_GRID_W; x++) {
            const char c = badger[y][x];
            const int  at = y + 1 + dy;
            if (c != '.' && at >= 0 && at < HH_GRID_H) mono(hh->grid[at][x], c == '#' ? v : c == '+' ? v / 3 : v / 12);
        }
}
static void eyes(int look, int open, uint32_t v) {  // open: 0 to 4
    for (int e = -1; e <= 1; e += 2)
        for (int y = -open; y <= open; y++)
            for (int x = -2; x <= 2; x++) {
                if ((x == -2 || x == 2) && (y == open || y == -open) && open > 1) continue;
                const bool pupil = open > 1 && x >= look && x <= look + 1 && y >= -1 && y <= 1;
                if (!pupil) mono(hh->grid[8 + y][8 + e * 4 + x], v);
            }
}
static void sea(uint32_t v) {  // slow water
    const uint8_t w = (uint8_t)(now / 24), u = (uint8_t)(now / 61);
    for (uint16_t s = 0; s < HH_SLOTS; s++) {
        const uint8_t a = hh->sin8((uint8_t)(hh->polar[s][0] * 2 - w)), b = hh->sin8((uint8_t)(hh->polar[s][1] * 3 + u));
        const uint32_t l = (uint32_t)a * b / 255;
        hh->set(s, (uint8_t)(l * l / 255 * v / 255));
    }
    for (int i = 0; i < HH_RGB_COUNT; i++) {
        const hh_rgb_t* l = &hh->rgb[i];
        const uint32_t  d = hh->sin8((uint8_t)(l->rank * 22 - w + l->arm * 51)) * v / 255, c = hh->hsv((uint8_t)(132 + l->rank * 6), 255, (uint8_t)d);
        hh->set(l->r, HH_RED(c)), hh->set(l->g, HH_GREEN(c)), hh->set(l->b, HH_BLUE(c));
    }
}

// ---- What it shows
static void on_the_beat(uint32_t in, uint32_t v) {  // in: ms since the beat
    ring((int)(in * 190 / beat_ms), (int)(v * (beat_ms - in) / beat_ms), 26, (uint8_t)(beats * 64 + now / 90), 220);
    for (int i = 0; i < HH_RGB_COUNT; i++)
        if ((hh->rgb[i].arm + beats) % 5 < 2) colour(i, (uint8_t)(hh->rgb[i].arm * 51 + now / 40), 235, v * (beat_ms - in) / beat_ms);
}
// Its turn: arm after arm wakes up, 1 s each; then ten years, and out to everybody's star
static void my_turn(uint32_t t) {
    for (int i = 0; i < HH_RGB_COUNT; i++) {
        const hh_rgb_t* l = &hh->rgb[i];
        const int       on = (int)t - l->arm * 900 - l->rank * 90;
        if (on > 0) colour(i, (uint8_t)(l->arm * 51 + l->rank * 5), 240, most((uint32_t)on / 3, 0));
    }
    const uint32_t around = t < 4500 ? t * t / 4500 * HH_EDGE_COUNT / 1300 : 0;
    for (int k = 0; k < 14 && t < 4500; k++) mono(hh->edge[(around + HH_EDGE_COUNT * 4u - (uint32_t)k) % HH_EDGE_COUNT], 255 - (uint32_t)k * 18);
    if (t < 4500) eyes(t / 900 % 2 ? 1 : -2, t < 400 ? 1 : 3, 200);
    else {
        hh->draw_text(HH_CENTER, 4, "10", 255);
        for (uint32_t k = 0; k < 3; k++)
            if (t > 4500 + k * 450) ring((int)(t - 4500 - k * 450) / 5, 255 - (int)(t - 4500 - k * 450) / 8, 30, (uint8_t)(k * 80), 200);
    }
    if (t >= 4500 && !greeted) greeted = hh->ir_send_packet(HELLO, &turn, 1);  // all stars in sight
    if (t > 6500) state = DONE;
}
static void party(uint32_t in) {
    for (int i = 0; i < HH_RGB_COUNT; i++) colour(i, (uint8_t)(hh->rgb[i].arm * 51 + hh->rgb[i].rank * 9 - now / 8), 245, 150 + 105 * (beat_ms - in) / beat_ms);
    for (int i = 0; i < HH_EDGE_COUNT; i++) mono(hh->edge[i], (i * 5 + now / 14) % 71 < 18 ? 220 : 12);
    ring((int)(in * 210 / beat_ms), (int)(90 * (beat_ms - in) / beat_ms), 20, 0, 0);
    face(in < beat_ms / 3 ? 1 : 0, 255);
}
static void hello(uint8_t hue, int arm) {
    for (int i = 0; i < 4; i++)
        if (!guest[i].on) {
            guest[i].on = true, guest[i].at = now, guest[i].hue = hue, guest[i].arm = (uint8_t)arm;
            friends++, look_at = now;
            return;
        }
}
static void guests(void) {  // who says hello swims in along an arm, and it makes a ring
    for (int g = 0; g < 4; g++) {
        if (!guest[g].on) continue;
        const uint32_t t = now - guest[g].at;
        if (t > 1500) {
            guest[g].on = false;
            continue;
        }
        const int at = 185 - (int)t / 4;
        for (int i = 0; i < HH_RGB_COUNT; i++)
            if (hh->rgb[i].arm == guest[g].arm) colour(i, guest[g].hue, 235, ridge(hh->polar[hh->rgb[i].r][0], at, 255, 60));
        if (t > 650) ring((int)(t - 650) / 4, 255 - (int)(t - 650) * 255 / 850, 24, guest[g].hue, 235);
    }
}
static void tick(uint32_t elapsed) {
    static const uint8_t arm_of[4] = {4, 3, 1, 2};  // beside which arm the buttons are: A, C, B, D
    (void)elapsed;
    now = hh->millis();
    listen();
    const uint8_t down = hh->pressed();
    for (int i = 0; i < 4; i++)
        if (down >> i & 1) hello((uint8_t)(i * 64 + 10), arm_of[i]), report(TOUCHED, (uint8_t)i);
    for (hh_ir_packet_t p; hh->ir_receive_packet(&p);)
        if (p.type == HELLO && p.length == 1) hello(p.data[0], (int)(friends % 5)), report(FRIEND, p.data[0]);
    for (hh_ir_t m; hh->ir_receive(&m);) (void)m;

    uint32_t in = 0;
    if (music) {
        if (now - beat_at >= beat_ms) beats += (uint8_t)((now - beat_at) / beat_ms), beat_at += (now - beat_at) / beat_ms * beat_ms;
        in = now - beat_at;
    }
    hh->clear();
    const uint32_t t = now - turn_at;
    const bool     theirs = conducted && (turn == MCH2022 || turn == SHA2017);
    if (conducted && turn == STAR) my_turn(t);
    else if (conducted && turn == ALL && music && turned) party(in);
    else {
        sea(theirs ? 60 : 120);
        if (music) on_the_beat(in, theirs ? 90 : 200);
        // now and then somebody looks out of it
        const uint32_t k = now % 11000;
        if (now - look_at < 2500 && look_at) face(0, 230);
        else if (!music && k > 7000 && !slammed) eyes(k < 8600 ? -2 : k < 9800 ? 1 : 0, k < 7150 || k > 10850 || (k > 9300 && k < 9420) ? 0 : 3, 190);
    }
    if (slammed) {
        const uint32_t s = now - slam_at;
        if (s < 700) ring((int)s / 3, 255 - (int)s / 4, 90, 24, 120);
        else if (s < 3400) eyes(s % 900 < 450 ? -2 : 1, 4, 235);
        else slammed = false;
    }
    guests();
}
static void init(const hh_api_t* api) {
    hh = api, turn = TANMATSU;
    wire_open();
    for (int i = 0; i < 4; i++) guest[i].on = false;
}
HH_APP(init, tick);
