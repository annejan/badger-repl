// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "finale.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "demo.h"
#include "finale_art.h"
#include "plat.h"
#include "sound.h"
#include "term.h"

// ---- The credits. A card is a few rows; she eats it from the last row up
typedef struct {
    uint8_t     card;
    bool        big;  // 16 pixels a letter and at most 12 of them; else 8, and 25
    uint8_t     colour;
    const char* text;
} row_t;
enum { YELLOW, PINK, BLUE, GREEN, PALE, COLOURS };
static const row_t credit[] = {
    {0, true, YELLOW, ">>> badger"},
    {1, true, PINK, "ten years of"},
    {1, true, YELLOW, "badge.team"},
    {1, true, BLUE, "2017-2027"},
    {2, false, PALE, "every badge was made by"},
    {2, true, YELLOW, "volunteers"},
    {3, true, PALE, "thank you"},
    {3, true, YELLOW, "for drawing"},
    {3, true, PINK, "soldering"},
    {3, true, BLUE, "coding"},
    {3, true, GREEN, "and sharing"},
    {4, false, PALE, "badger and snek:"},
    {4, false, YELLOW, "Stichting Badge.Team"},
    {4, false, PALE, "CC BY 4.0"},
    {4, false, GREEN, "runs on MicroPython"},
    {5, false, PALE, "she eats all, except"},
    {5, true, YELLOW, "volunteers"},  // the last row of all: she leaves it
};
#define ROWS  ((int)(sizeof(credit) / sizeof(credit[0])))
#define CARDS (credit[ROWS - 1].card + 1)
static const uint32_t rgb[COLOURS] = {0xFFC84A, 0xFF4C90, 0x2CB8F0, 0x84D8A8, 0xE8DCEC};

// ---- When. In pictures, 60 a second
#define ZOOM_T  110  // out of the television, and into it
#define FALL_T  8    // from one letter of BADGE.TEAM to the next
#define PROUD_T 80   // the logo alone, before they make room
#define SLIDE_T 45
#define READ_T  156  // a card stands, from its last letter to her first bite
#define QUIET_T (15 * FPS)
#define DARK_T  60
enum { OUT, LETTERS, PROUD, SLIDE, READ, EAT, LOOK, HOME, QUIET, DARK, IN };

#define MIDDLE 61  // where the picture lies on the screen, and where when there are credits
#define ASIDE  2

static bool     on, waits, last;
static int      part, t, card;  // what happens, since when, and which card
static unsigned tick;
static float    left;   // the picture's place now
static float    night;  // 0 to 1
static int      shake, gulp;
static uint32_t dice = 2017;
static uint16_t *back, *shot, *pic;  // what is behind them; what was on our screen; the picture to look at from nearby
static uint16_t* dusk;               // back in the dark, as last made
static uint32_t  dusk_k;             // how much of it is kept, plus one; 0: not made yet

static float unit(void) {
    dice = dice * 1664525u + 1013904223u;
    return (float)(dice >> 8) / 16777216.f;
}
static uint32_t hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
static float soft(float a) {
    a = a < 0 ? 0 : a > 1 ? 1 : a;
    return a * a * (3 - 2 * a);
}
static uint16_t to565(uint32_t c, float k) {  // the dark is violet
    const float r = (float)(c >> 16) * k + 4 * night, g = (float)(c >> 8 & 255) * k * (1 - 0.2f * night), b = (float)(c & 255) * k + 8 * night;
    return (uint16_t)((int)(r > 255 ? 255 : r) >> 3 << 11 | (int)g >> 2 << 5 | (int)(b > 255 ? 255 : b) >> 3);
}
static float beat(void) {  // 0 to 1; without music his own
    const int b = sound_beat();
    return b < 0 ? (float)(tick % 62) / 62 : (float)b / 256;
}

// ---- The parts. Their places are those of finale_art.h
enum { TAIL, BOARD, COIL, BODY, STAND, LEG, TV, ARM, HEAD, TAPE, L_B, L_A, L_D, L_G, L_E, L_DOT, L_T, L_E2, L_A2, L_M, PARTS };
#define LETTERS_N (PARTS - L_B)
#define POSES(art) art, (int)(sizeof(art) / sizeof(art[0]))
static const struct {
    const pose_t* pose;
    int           n, x;  // x: the second E and A of the same shape
} is[PARTS] = {
    {POSES(tail_art), 0}, {POSES(board_art), 0}, {POSES(coil_art), 0}, {POSES(body_art), 0}, {POSES(stand_art), 0}, {POSES(leg_art), 0}, {POSES(tv_art), 0}, {POSES(arm_art), 0}, {POSES(head_art), 0}, {POSES(tape_art), 0},
    {POSES(letter_B_art), 0}, {POSES(letter_A_art), 0}, {POSES(letter_D_art), 0}, {POSES(letter_G_art), 0}, {POSES(letter_E_art), 0}, {POSES(letter_dot_art), 0}, {POSES(letter_T_art), 0}, {POSES(letter_E_art), 58}, {POSES(letter_A_art), 168}, {POSES(letter_M_art), 0},
};
static int     now[PARTS], dx[PARTS], dy[PARTS];  // the pose, and how far from its place
static int16_t* top[PARTS];                       // for each pose and column the first row that is not empty
static uint8_t* pile[PARTS];                      // for each column, what lies there already

static uint16_t ink[INKS], glow[INKS];  // the colours now, and where light runs over them
static int      ray_ink, ray_at;        // which colour it runs over; it leans like /. 0: none
#define RAY 9
static void put(uint16_t* px, const pose_t* p, int x, int y, bool flip) {
    x += p->x, y += p->y;
    const int end = flip ? x + p->w : 0;
    for (int j = y < 0 ? -y : 0; j < p->h && y + j < SCREEN_H; j++) {
        uint16_t* to = px + (y + j) * SCREEN_W;
        int       at = x;
        for (const uint8_t *r = p->runs + p->row[j], *stop = p->runs + p->row[j + 1]; r < stop; r++) {
            const int c = *r & 15, n = (*r >> 4) + 1;
            int       a = flip ? end - (at - x) - n : at, b = a + n;
            at += n;
            if (c == INK_NONE) continue;
            if (a < 0) a = 0;
            if (b > SCREEN_W) b = SCREEN_W;
            const uint16_t v = ink[c];
            for (int i = a; i < b; i++) to[i] = v;
            if (c != ray_ink) continue;
            int from = ray_at - (y + j) / 2, till = from + RAY;
            from = from < a ? a : from, till = till > b ? b : till;
            for (int i = from; i < till; i++) to[i] = glow[c];
        }
    }
}
static void draw(uint16_t* px, int which) {
    put(px, &is[which].pose[now[which]], (int)left + is[which].x + dx[which], dy[which] + shake, false);
}

// ---- Confetti: it falls, it turns, and it stays where it lands
#define PIECES 400
#define PILE_W 160  // no part is wider
#define SIZE   7
typedef struct {
    float   x, y, vx, vy;  // in the picture
    uint8_t is, kind, colour, turn;  // is: 2 a crumb, it does not stay
    int8_t  on;       // the part that it lies on; or -1: it falls, -2: it lies on the floor
    uint8_t column;
    uint8_t high;     // on so many others
    int16_t floor;    // the row where it will lie; 0: on whatever comes first
} piece_t;
static piece_t* piece;
static const uint32_t paper[4] = {0x00A8DC, 0xF03C80, 0xFFC84A, 0x7AC89C};
static const uint8_t  form[7][4][SIZE] = {
    // a square, a dot, a star, a ribbon, a curl, a stroke, a heart; and how they turn
    {{0x1C, 0x3E, 0x7E, 0x3F, 0x3E, 0x1C, 0}, {0, 0x1E, 0x3E, 0x3C, 0x3C, 0, 0}, {0, 0, 0x3E, 0x3E, 0, 0, 0}, {0, 0x3C, 0x3C, 0x3E, 0x1E, 0, 0}},
    {{0, 0x1C, 0x3E, 0x3E, 0x1C, 0, 0}, {0, 0x0C, 0x1E, 0x1E, 0x0C, 0, 0}, {0, 0x08, 0x0C, 0x0C, 0x08, 0, 0}, {0, 0x0C, 0x1E, 0x1E, 0x0C, 0, 0}},
    {{0x08, 0x08, 0x7F, 0x3E, 0x1C, 0x36, 0x22}, {0x04, 0x0C, 0x3F, 0x1E, 0x1C, 0x36, 0x20}, {0x08, 0x08, 0x1C, 0x1C, 0x08, 0x14, 0x14}, {0x10, 0x18, 0x7E, 0x3C, 0x1C, 0x36, 0x02}},
    {{0x06, 0x09, 0x08, 0x06, 0x08, 0x48, 0x30}, {0, 0x22, 0x55, 0x55, 0x48, 0, 0}, {0x30, 0x48, 0x08, 0x30, 0x08, 0x09, 0x06}, {0, 0x44, 0x2A, 0x2A, 0x11, 0, 0}},
    {{0x1C, 0x22, 0x49, 0x55, 0x4D, 0x41, 0x22}, {0x1E, 0x21, 0x4D, 0x55, 0x51, 0x22, 0x1C}, {0x22, 0x41, 0x59, 0x55, 0x49, 0x22, 0x1C}, {0x1C, 0x22, 0x45, 0x55, 0x59, 0x42, 0x3C}},
    {{0x20, 0x30, 0x18, 0x0C, 0x06, 0x02, 0}, {0, 0, 0, 0x7E, 0x3F, 0, 0}, {0x02, 0x06, 0x0C, 0x18, 0x30, 0x20, 0}, {0x08, 0x08, 0x0C, 0x0C, 0x08, 0x08, 0}},
    {{0, 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08}, {0, 0x14, 0x3E, 0x3E, 0x1C, 0x1C, 0x08}, {0, 0x08, 0x1C, 0x1C, 0x08, 0x08, 0x08}, {0, 0x14, 0x3E, 0x3E, 0x1C, 0x1C, 0x08}},
};
static uint16_t dye[2][4];  // now; and the half of it
static void fleck(uint16_t* px, const piece_t* p, int x, int y) {
    const uint8_t* bits = form[p->kind][p->turn >> 4 & 3];
    const uint16_t c = dye[p->on == -1 && (p->turn >> 4 & 3) == 2][p->colour];
    x += (int)left - SIZE / 2, y += shake - SIZE / 2;
    if (x < 0 || x > SCREEN_W - SIZE || y < 0 || y > SCREEN_H - SIZE) return;  // at the edge nobody misses it
    uint16_t* to = px + y * SCREEN_W + x;
    for (int j = 0; j < SIZE; j++, to += SCREEN_W)
        for (int b = bits[j], i = 0; b != 0; b >>= 1, i++)
            if (b & 1) to[i] = c;
}
static void settle(piece_t* p, int where) {
    p->on = (int8_t)where, p->turn = (uint8_t)((int)(unit() * 4) << 4);
    if (p->kind == 5) p->turn = 16;  // flat
}
static piece_t* fresh(void) {
    for (int i = 0; i < PIECES; i++)
        if (!piece[i].is) return &piece[i];
    for (int i = 0; i < PIECES; i++) {  // else one that lies somewhere
        piece_t* p = &piece[(int)(unit() * PIECES)];
        if (p->on != -1) return p;
    }
    return NULL;
}
static piece_t* toss(float x, float y, float vx, float vy) {
    static const uint8_t kinds[16] = {0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 5, 5, 6}, colours[8] = {0, 0, 0, 1, 1, 2, 2, 3};
    piece_t* p = fresh();
    if (p == NULL) return NULL;
    *p = (piece_t){.x = x, .y = y, .vx = vx, .vy = vy, .is = 1, .kind = kinds[(int)(unit() * 16)], .colour = colours[(int)(unit() * 8)], .turn = (uint8_t)(unit() * 63), .on = -1};
    p->floor = unit() < 0.55f ? (int16_t)(186 + unit() * 50) : 0;
    return p;
}
static int surface(int x, int* on_what) {
    int best = SCREEN_H + 20;
    for (int i = 0; i < PARTS; i++) {
        const pose_t* p = &is[i].pose[now[i]];
        const int     c = x - p->x - is[i].x - dx[i];
        if (c < 0 || c >= p->w || dy[i] < -20) continue;
        const int y = p->y + dy[i] + top[i][now[i] * p->w + c];
        if (y < best) best = y, *on_what = i;
    }
    return best;
}
static void pieces_step(void) {
    for (int i = 0; i < PIECES; i++) {
        piece_t* p = &piece[i];
        if (!p->is || p->on != -1) continue;
        p->vy += p->vy < 0 ? 0.11f : (0.75f - p->vy) * 0.06f;
        p->vx *= 0.975f;
        p->x += p->vx + 0.45f * sinf((float)tick * 0.05f + (float)i), p->y += p->vy;
        p->turn = (uint8_t)(p->turn + 2 + i % 3);
        if (p->vy < 0) continue;
        if (p->floor > 0) {
            if (p->y >= p->floor) settle(p, -2), p->is &= 1;
            continue;
        }
        const int x = (int)p->x;
        int       what = 0, other;
        const int here = surface(x, &what);
        if (p->y > 190 && here > SCREEN_H) p->floor = (int16_t)(192 + unit() * 44);  // nothing there but the floor
        if (p->y < (float)(here - 1) || p->y > (float)(here + 12)) continue;
        const int a = surface(x - 2, &other), b = surface(x + 2, &other);
        if (a > here + 3 || b > here + 3) {  // too steep
            p->x += a > b ? -1 : 1, p->y = (float)here - 1.5f, p->vy = 0.2f;
            continue;
        }
        const pose_t* q = &is[what].pose[now[what]];
        p->column       = (uint8_t)(x - q->x - is[what].x - dx[what]);
        settle(p, what);
        if (pile[what][p->column] > 3) {  // no more: this one falls off, to the floor
            p->on = -1, p->floor = (int16_t)(192 + unit() * 44), p->vx = unit() < 0.5f ? -1 : 1;
            continue;
        }
        for (int c = p->column - 2; c <= p->column + 2; c++)  // the next one lies higher
            if (c >= 0 && c < PILE_W) pile[what][c]++;
        p->high = pile[what][p->column];
    }
}
static void pieces_draw(uint16_t* px, int from, int to) {  // those that lie on these parts
    for (const piece_t* p = piece; p < piece + PIECES; p++) {
        if (!p->is || p->on < from || p->on > to) continue;
        const pose_t* q = &is[p->on].pose[now[p->on]];
        const int     c = p->column < q->w ? p->column : q->w - 1;
        fleck(px, p, q->x + is[p->on].x + dx[p->on] + c, q->y + dy[p->on] + top[p->on][now[p->on] * q->w + c] + 1 - p->high / 2);
    }
}
static void pieces_floor(uint16_t* px, int from, int to) {
    for (const piece_t* p = piece; p < piece + PIECES; p++)
        if (p->is && p->on == -2 && p->y >= (float)from && p->y < (float)to) fleck(px, p, (int)p->x, (int)p->y);
}
static void pieces_air(uint16_t* px, int odd) {
    for (int i = odd; i < PIECES; i += 2)
        if (piece[i].is && piece[i].on == -1) fleck(px, &piece[i], (int)piece[i].x, (int)piece[i].y);
}

// ---- The letters of the credits: on the screen, not in the picture
#define MOST 64
typedef struct {
    float   x, y;  // its middle
    uint8_t c, big, colour, row;
    int16_t age;   // less than 0: not here yet
    bool    gone;
} sign_t;
static sign_t  sign[MOST];
static int     signs, bites;
static uint8_t twice[96][32];  // MicroPython's letters, twice as big and with round corners; 16 rows of 16 bits

static void twice_make(void) {
    for (int c = 33; c < 127; c++) {
        const uint8_t* bits = term_bits((char)c);
#define BIT(X, Y) ((X) >= 0 && (X) < 8 && (Y) >= 0 && (Y) < 8 && bits[X] >> (Y) & 1)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                const int p = BIT(x, y), a = BIT(x, y - 1), b = BIT(x + 1, y), l = BIT(x - 1, y), d = BIT(x, y + 1);
                const int q[4] = {l == a && l != d && a != b ? a : p, a == b && a != l && b != d ? b : p, d == l && d != b && l != a ? l : p, b == d && b != a && d != l ? d : p};
                for (int i = 0; i < 4; i++)
                    if (q[i]) twice[c - 32][(y * 2 + i / 2) * 2 + (x * 2 + i % 2) / 8] |= (uint8_t)(1 << (x * 2 + i % 2) % 8);
            }
#undef BIT
    }
}
static void sign_draw(uint16_t* px, char c, bool big, int x, int y, uint16_t colour, uint16_t under) {  // x, y: its middle
    if (c <= 32 || c >= 127) return;
    if (!big) {
        term_glyph(px, c, x - 3, y - 3, under);
        term_glyph(px, c, x - 4, y - 4, colour);
        return;
    }
    x -= 8, y -= 8;
    if (x < 0 || x > SCREEN_W - 19) return;
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; j < 16; j++) {
            const int row = y + j + (pass == 0);
            if (row < 0 || row >= SCREEN_H) continue;
            const uint8_t* b  = &twice[c - 32][j * 2];
            uint16_t*      to = px + row * SCREEN_W + x + (pass == 0 ? 2 : 0);
            for (int m = b[0] | b[1] << 8, i = 0; m != 0; m >>= 1, i++)
                if (m & 1) to[i] = pass == 0 ? under : colour;
        }
}
static int eat_row;  // the row that she eats now; below the first one: the card is gone
static int first_row(int of) {
    int r = 0;
    while (r < ROWS && credit[r].card < of) r++;
    return r;
}
static void card_make(void) {
    const int from = first_row(card);
    int       to = from, high = 0;
    for (; to < ROWS && credit[to].card == card; to++) high += credit[to].big ? 19 : 12;
    int y = 52 - high / 2;
    signs = 0;
    for (int r = from; r < to; r++) {
        const int each = credit[r].big ? 16 : 8, n = (int)strlen(credit[r].text);
        for (int i = 0; i < n && signs < MOST; i++)
            if (credit[r].text[i] != ' ')
                sign[signs] = (sign_t){.x = (float)(296 - n * each / 2 + i * each + each / 2), .y = (float)(y + each / 2), .c = (uint8_t)credit[r].text[i], .big = credit[r].big, .colour = credit[r].colour, .row = (uint8_t)r, .age = (int16_t)(-signs)}, signs++;
        y += credit[r].big ? 19 : 12;
    }
    eat_row = card == CARDS - 1 ? to - 2 : to - 1;  // the very last one stays
}
static bool eaten(void) {
    return eat_row < first_row(card);
}

// ---- She. Her head can go anywhere; her neck follows from the board
#define FOOT_X 242.4f
#define FOOT_Y 163.f
#define REST_X 227.f
#define REST_Y 114.f
#define WAIT_X 236.f  // next to the credits
#define WAIT_Y 109.f
#define GULPS  40
static float head_x, head_y, turn;  // on the screen: where her neck ends; -1: she looks left, 1: right
static int   way, wide;             // the same, but at once; how long her mouth stays open
static struct {
    float   s;  // how far it went down her neck
    uint8_t c;
} gulped[GULPS];
static int gulps;
static float hover(void) {
    return 1.3f * sinf((float)tick * 0.037f);
}
#define STEPS 40
static float neck_x[STEPS + 1], neck_y[STEPS + 1], neck_s[STEPS + 1];
static void neck_make(void) {
    const float bx = left + FOOT_X, by = FOOT_Y + hover(), ex = head_x - bx, ey = head_y - by, d = sqrtf(ex * ex + ey * ey);
    const float back_ = d * 0.36f > 46 ? 46 : d * 0.36f;
    const float x1 = bx + 9 + d * 0.05f, y1 = by - d * 0.52f, x2 = head_x - turn * back_ * 1.15f, y2 = head_y + 3 + back_ * (1 - fabsf(turn));
    float s = 0;
    for (int i = 0; i <= STEPS; i++) {  // from her head down
        const float u = 1 - (float)i / STEPS, w = 1 - u, a = w * w * w, b = 3 * w * w * u, c = 3 * w * u * u, e = u * u * u;
        neck_x[i] = a * bx + b * x1 + c * x2 + e * head_x, neck_y[i] = a * by + b * y1 + c * y2 + e * head_y;
        if (i > 0) s += sqrtf((neck_x[i] - neck_x[i - 1]) * (neck_x[i] - neck_x[i - 1]) + (neck_y[i] - neck_y[i - 1]) * (neck_y[i] - neck_y[i - 1]));
        neck_s[i] = s;
    }
}
static void neck_at(float s, float* x, float* y, float* tx, float* ty) {
    int i = 1;
    while (i < STEPS && neck_s[i] < s) i++;
    const float l = neck_s[i] - neck_s[i - 1], u = l > 0 ? (s - neck_s[i - 1]) / l : 0;
    *x = neck_x[i - 1] + (neck_x[i] - neck_x[i - 1]) * u, *y = neck_y[i - 1] + (neck_y[i] - neck_y[i - 1]) * u;
    *tx = l > 0 ? (neck_x[i] - neck_x[i - 1]) / l : 0, *ty = l > 0 ? (neck_y[i] - neck_y[i - 1]) / l : 1;
}
static void disc(uint16_t* px, float cx, float cy, float r, uint16_t c) {
    const int y0 = (int)ceilf(cy - r), y1 = (int)floorf(cy + r);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < SCREEN_H; y++) {
        const float q = r * r - ((float)y - cy) * ((float)y - cy), h = q > 0 ? sqrtf(q) : 0;
        int         a = (int)ceilf(cx - h), b = (int)floorf(cx + h);
        a = a < 0 ? 0 : a, b = b >= SCREEN_W ? SCREEN_W - 1 : b;
        for (uint16_t *p = px + y * SCREEN_W + a, *end = px + y * SCREEN_W + b; p <= end; p++) *p = c;
    }
}
static void neck_draw(uint16_t* px) {
#define STAMPS 110
    static float x[STAMPS], y[STAMPS], r[STAMPS];
    const float  all = neck_s[STEPS];
    int          n = 0;
    for (float s = 0; s <= all && n < STAMPS; s += 2.4f, n++) {
        float tx, ty;
        neck_at(s, &x[n], &y[n], &tx, &ty);
        const float thin = 6.6f - (all > 60 ? (all - 60) * 0.008f : 0);
        r[n] = thin * (s > all - 16 ? 0.45f + 0.55f * (all - s) / 16 : 1) - (s < 8 ? (8 - s) * 0.12f : 0);
        for (int i = 0; i < gulps; i++) {
            const float d = fabsf(gulped[i].s - s);
            if (d < 7 && r[n] < 9) r[n] += (7 - d) * 0.36f;
        }
    }
    for (int i = 0; i < n; i++) disc(px, x[i], y[i], r[i] + 1.4f, ink[INK_LINE]);
    for (int i = 0; i < n; i++) disc(px, x[i], y[i], r[i], ink[INK_YELLOW2]);
    for (int i = 0; i < n; i++) disc(px, x[i] - 1.1f, y[i] - 1.3f, r[i] - 1.4f, ink[INK_YELLOW]);
    // ones and zeros, and what she ate
    static const char code[] = "0110100101101";
    int k = 0;
    for (float s = all - 17; s > 13; s -= 9, k++) {
        bool full = false;
        for (int i = 0; i < gulps; i++) full |= fabsf(gulped[i].s - s) < 9;
        if (full) continue;
        float cx, cy, tx, ty;
        neck_at(s, &cx, &cy, &tx, &ty);
        for (int a = 0; a < 16; a++) {
            const bool  one = code[k % 13] == '1';
            const float u = one ? ((float)a - 7.5f) * 0.42f : 3.1f * cosf((float)a * 0.3927f), v = one ? 0.2f * u : 1.9f * sinf((float)a * 0.3927f);
            const int   qx = (int)(cx - ty * u + tx * v), qy = (int)(cy + tx * u + ty * v);  // u: across her
            if (qx >= 0 && qx < SCREEN_W && qy >= 0 && qy < SCREEN_H) px[qy * SCREEN_W + qx] = ink[INK_LINE];
        }
    }
    for (int i = 0; i < gulps; i++) {
        float cx, cy, tx, ty;
        neck_at(gulped[i].s, &cx, &cy, &tx, &ty);
        if (gulped[i].s > 4 && gulped[i].s < all - 8) term_glyph(px, (char)gulped[i].c, (int)cx - 4, (int)cy - 4, ink[INK_LENS]);
    }
}
static void snek_head(uint16_t* px) {
    const pose_t* p = wide > 0 ? bite_art : snek_art;
    // it lies in the picture as it looks left, with her neck at REST
    const int x = (int)floorf(head_x + 0.5f), y = (int)floorf(head_y + 0.5f);
    if (way < 0) put(px, p, x - (int)REST_X, y - (int)REST_Y, false);
    else put(px, p, x + (int)REST_X - 2 * p->x - p->w, y - (int)REST_Y, true);
    const int lick = (int)(tick % 190);  // her tongue
    if (wide > 0 || lick > 34 || part == EAT) return;
    const int far = lick < 5 ? lick : lick > 29 ? 34 - lick : 5;
    for (int i = 0; i <= far; i++) {
        const int tx = x + way * (15 + i), ty = y + 6 + (i > 2) + (int)(1.3f * sinf((float)lick * 0.7f) * (float)i / 5);
        if (tx < 1 || tx >= SCREEN_W - 1 || ty < 1 || ty >= SCREEN_H - 1) return;
        px[ty * SCREEN_W + tx] = ink[INK_PINK];
        if (i == 5) px[(ty - 1) * SCREEN_W + tx + way] = px[(ty + 1) * SCREEN_W + tx + way] = ink[INK_PINK];
    }
}
static bool head_to(float x, float y, float fast) {
    const float ex = x - head_x, ey = y - head_y, d = sqrtf(ex * ex + ey * ey);
    if (d <= fast) {
        head_x = x, head_y = y;
        return true;
    }
    head_x += ex / d * fast, head_y += ey / d * fast;
    return false;
}
static void look(int to) {
    way = to;
}
#define MOUTH 17
static void bite_at(sign_t* s) {
    s->gone = true, wide = 4;
    if (gulps < GULPS) gulped[gulps].s = 0, gulped[gulps++].c = s->c;
    if (bites++ % 4 == 0) sound_event(SOUND_BITE);
    static const uint8_t dyes[COLOURS] = {2, 1, 0, 3, 3};
    for (int i = 0; i < 3; i++) {  // crumbs
        piece_t* p = toss(s->x - left, s->y, (unit() - 0.5f) * 1.6f, -0.6f - unit());
        if (p == NULL) break;
        p->kind = 1, p->colour = dyes[s->colour], p->floor = 190 + (int16_t)(unit() * 40), p->is = unit() < 0.12f ? 1 : 2;
    }
}
static void she_eats(void) {  // row after row, there and back again
    const int dir = (eat_row - first_row(card)) % 2 == 0 ? 1 : -1;
    sign_t*   next = NULL;
    for (int i = 0; i < signs; i++)
        if (!sign[i].gone && sign[i].row == eat_row && (next == NULL || (sign[i].x - next->x) * (float)dir < 0)) next = &sign[i];
    if (next == NULL) {
        eat_row--;
        return;
    }
    const float gx = next->x - (float)(dir * MOUTH), gy = next->y - 4;
    if (way != dir && fabsf(gy - head_y) < 14) look(dir);
    if (fabsf(gx - head_x) + fabsf(gy - head_y) < 26) wide = wide > 2 ? wide : 2;
    if (head_to(gx, gy, fabsf(gy - head_y) > 4 ? 7.5f : 5.6f)) bite_at(next);
}

// ---- What happens when
static struct {
    int  level, filter;
    bool ours;
} was;
static pattern_t tune;
static void play(int track, const char* text, int every) {
    if (sound_parse(track, text, every, &tune) == NULL) sound_play(track, &tune);
}
// The last eight bars: home, to G. Then nothing more is played
static void coda(void) {
    sound_stop(-1);
    play(T_PAD, "cmaj7 d bm7 em cmaj7 d g g . .", 16);
    play(T_BASS, "c2 d2 b1 e2 c2 d2 g1 g1 . .", 16);
    play(T_DROP, "..x.......x...o.......x.....o...", 1);
    play(T_BELL, ". . e5 - g5 - b5 - a5 - - - f#5 - - - . . d5 - f#5 - a5 - g5 - - - - - - - "
                 ". . e5 - g5 - c6 - b5 - - - a5 - - - g5 - - - b5 - - - d6 - - - - - - - . . . . . . . . . . . . . . . .", 2);
}
static void go_on(int to) {
    part = to, t = 0;
}
void finale_reset(void) {
    on = waits = last = false;
}
void finale_start(void) {
    if (on) return;
    on = waits = true, last = false;
}
void finale_last(void) {
    last = true;
}
bool finale_on(void) {
    return on;
}
bool finale_waits(void) {
    return on && waits;
}
void finale_stop(void) {
    if (!on) return;
    if (!waits && was.ours) sound_song(was.level), sound_filter(was.filter);
    finale_reset();
}
static void tops(void) {  // where each part begins
    for (int i = 0; i < PARTS; i++)
        for (int k = 0; k < is[i].n; k++) {
            const pose_t* p = &is[i].pose[k];
            int16_t*      to = top[i] + k * p->w;
            for (int c = 0; c < p->w; c++) to[c] = 300;
            for (int j = p->h - 1; j >= 0; j--) {
                int x = 0;
                for (const uint8_t *r = p->runs + p->row[j], *stop = p->runs + p->row[j + 1]; r < stop; r++) {
                    const int n = (*r >> 4) + 1;
                    for (int c = x; c < x + n && (*r & 15) != INK_NONE; c++) to[c] = (int16_t)j;
                    x += n;
                }
            }
        }
}
void finale_take(const uint16_t* screen) {
    if (screen != NULL) memcpy(shot, screen, SCREEN_W * SCREEN_H * 2);
    else memset(shot, 0, SCREEN_W * SCREEN_H * 2);
    waits = false, tick = 0, night = 0, shake = gulp = gulps = signs = bites = card = wide = 0;
    left = MIDDLE, head_x = MIDDLE + REST_X, head_y = REST_Y, turn = -1, way = -1;
    memset(dx, 0, sizeof(dx)), memset(dy, 0, sizeof(dy)), memset(now, 0, sizeof(now));
    for (int i = L_B; i < PARTS; i++) dy[i] = -SCREEN_H;
    go_on(OUT);
    memset(piece, 0, PIECES * sizeof(piece_t)), memset(pile[0], 0, PARTS * PILE_W);
    for (int i = 0; i < 170; i++) {  // the floor is full of it
        piece_t* p = toss(unit() * 452 - 58, 188 + unit() * 47, 0, 0);
        if (p != NULL) settle(p, -2);
    }
    was.ours = sound_song_now(&was.level, &was.filter);
    if (was.ours) sound_filter(22);  // it sounds from a small box now
}
static void poses(void) {
    const float b = beat(), quiet = part >= QUIET || sound_beat() < 0 ? 0.35f : 1;
    const float down = (b < 0.14f ? b / 0.14f : 1 - (b - 0.14f) / 0.86f);
    const int   breath = (int)(2.5f + 2.4f * sinf((float)tick * 0.026f));
    now[BODY] = now[ARM] = breath;
    now[HEAD] = (int)(1.5f + (part >= QUIET ? 1.2f : 0) + 3.9f * quiet * soft(down));
    dy[HEAD]  = -(breath * 5 + 4) / 10;
    now[LEG]  = quiet < 1 ? (int)(2 + 2 * sinf((float)tick * 0.03f)) : (int)(4.9f * sinf(b * 3.1416f));
    now[TAIL] = (int)(3 + 2.9f * sinf((float)tick * 0.031f + 1));
    dy[BOARD] = dy[COIL] = dy[TAPE] = (int)floorf(hover() + 0.5f);
    for (int i = L_B; i < PARTS; i++) {
        const int n = i - L_B, since = part == OUT ? -99 : part == LETTERS ? t - (n + 1) * FALL_T : 99;
        static const int8_t lands[8] = {3, 4, 3, 1, -1, -2, -1, 0};
        dy[i] = since < -9 ? -SCREEN_H : since < 0 ? since * 26 : since < 8 ? lands[since] : 0;
        if (part == LETTERS && since == 0) {
            sound_event(n == LETTERS_N - 1 ? SOUND_SLAM : SOUND_LAND);
            const pose_t* p = is[i].pose;
            for (int k = 0; k < 5; k++) toss((float)(p->x + is[i].x) + unit() * (float)p->w, 206, (unit() - 0.5f) * 3, -1.6f - unit() * 2.2f);
            shake = n == LETTERS_N - 1 ? 3 : 1;
        }
    }
}
void finale_step(void) {
    tick++, t++;
    if (shake > 0 && tick % 2 == 0) shake--;
    if (wide > 0) wide--;
    if (gulp > 0) gulp--;
    poses();
    for (int i = 0; i < signs; i++)
        if (++sign[i].age == 0 && i % 4 == 0) sound_event(SOUND_KEY);
    for (int i = 0; i < gulps; i++)
        if ((gulped[i].s += 4) > neck_s[STEPS]) gulped[i--] = gulped[--gulps], gulp = 2;
    const float home_y = REST_Y + hover();
    turn += ((float)way - turn) * 0.2f;
    switch (part) {
        case OUT:
            if (t >= ZOOM_T) {
                go_on(LETTERS);
                if (was.ours) sound_song(3), sound_filter(-1);
            }
            break;
        case LETTERS:
            if (t < LETTERS_N * FALL_T + 10) break;
            go_on(PROUD);
            sound_found(0xFC7030);
            for (int i = 0; i < 80; i++) {  // two cannons
                const bool r = i & 1;
                toss(r ? 330 : -52, 236, (r ? -1.f : 1.f) * (0.8f + unit() * 5.2f), -3.2f - unit() * 3.4f);
            }
            break;
        case PROUD:
            if (t > PROUD_T) go_on(SLIDE);
            break;
        case SLIDE:
            left = MIDDLE + (ASIDE - MIDDLE) * soft((float)t / SLIDE_T);
            if (t == SLIDE_T / 3) card_make();
            if (t == SLIDE_T / 2) look(1);
            head_to(left + REST_X + (WAIT_X - ASIDE - REST_X) * soft((float)t / SLIDE_T), REST_Y + (WAIT_Y - REST_Y) * soft((float)t / SLIDE_T), 9);
            if (t >= SLIDE_T) left = ASIDE, go_on(READ);
            break;
        case READ: {  // she waits next to it, as long as she can
            const float lean = soft((float)(t - signs - READ_T + 30) / 30);
            head_to(WAIT_X + 3 * sinf(beat() * 6.283f) - 12 * lean, WAIT_Y + hover() * 2 + 1.5f * sinf(beat() * 12.566f) + 5 * lean, 5);
            if (t > 8) look(1);
            if (t >= signs + READ_T) go_on(EAT);
            break;
        }
        case EAT:
            she_eats();
            if (!eaten()) break;
            if (card == CARDS - 1) {
                go_on(LOOK);
            } else {
                card++;
                card_make();
                go_on(READ);
            }
            break;
        case LOOK: {  // the last one: she opens her mouth, and lets it be
            const sign_t* s = &sign[signs - 1];
            head_to(s->x + 30, s->y - 2, 4);
            if (t > 12) look(-1);
            if (t > 34 && t < 74) wide = 2;
            if (t > 96) go_on(HOME);
            break;
        }
        case HOME: {
            const float u = soft((float)t / 60);
            left = ASIDE + (MIDDLE - ASIDE) * u;
            head_to(left + REST_X, home_y, 5.5f);
            for (int i = 0; i < signs; i++) sign[i].x += (float)(MIDDLE - ASIDE - 47) * (u - soft((float)(t - 1) / 60)), sign[i].y -= 18 * (u - soft((float)(t - 1) / 60));
            if (t == 76) sound_event(SOUND_BURP);
            if (t > 76 && t < 100) {
                wide = 2;
                if (t % 2 == 0) toss(REST_X - 16, REST_Y + 4, -1 - unit() * 2.4f, -0.9f - unit() * 1.4f);
            }
            if (t == 60 && was.ours) coda();
            if (t > 112) left = MIDDLE, go_on(QUIET);
            break;
        }
        case QUIET:
            if (t > QUIET_T) go_on(DARK);
            break;
        case DARK:
            night = soft((float)t / DARK_T);
            if (t <= DARK_T) break;
            go_on(IN);
            if (last) memset(shot, 0, SCREEN_W * SCREEN_H * 2);
            break;
        default:
            if (t >= ZOOM_T) finale_stop();
            break;
    }
    if (part >= QUIET || part < SLIDE) head_to(left + REST_X, home_y, 2);
    neck_make();
    if (part >= LETTERS && part < DARK && tick % (part == QUIET ? 13 : 9) == 0) toss(unit() * 452 - 58, -6, (unit() - 0.5f) * 0.6f, 0.5f);
    pieces_step();
}

// ---- The picture
static void back_make(void) {  // a night with a low sun, and a floor
    static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) {
            const float u = (float)y / 176, ex = (float)x - 214, ey = (float)y - 128, d = sqrtf(ex * ex + ey * ey);
            float       r, g, b;
            if (y < 176) {
                const float halo = d < 220 ? (1 - d / 220) * (1 - d / 220) : 0;
                r = 7 + 26 * u * u + 52 * halo, g = 4 + 6 * u * u + 8 * halo, b = 18 + 44 * u + 40 * halo;
                const int row = y - 96;
                if (d < 104 && !(row > 0 && row % 13 < 1 + row / 15)) {
                    const float k = ((float)y - 24) / 152;
                    r = 126 - 22 * k, g = 40 - 28 * k, b = 62 + 24 * k;
                } else if (hash(x, y) % 500 == 0 && y < 140) {
                    r = g = b = 96, b = 130;
                }
            } else {
                const float z = 620.f / ((float)y - 170), across = ex * z / 100;
                const float lx = fabsf(across / 9 - floorf(across / 9 + 0.5f)) * 9 * 100 / z, lz = fabsf(z / 10 - floorf(z / 10 + 0.5f)) * 10 * ((float)y - 170) / z;
                const float far = ((float)y - 176) / 64, shine = d < 200 ? (1 - d / 200) : 0;
                r = 16 + 46 * shine, g = 7 + 6 * shine, b = 32 + 26 * shine;
                if (lx < 0.5f || lz < 0.5f) r += 10 + 20 * far, g += 3 + 6 * far, b += 16 + 34 * far;
            }
            const float n = ((float)bayer[(y & 3) * 4 + (x & 3)] + 0.5f) / 16;
            back[y * SCREEN_W + x] = (uint16_t)((int)(r / 8 + n) << 11 | (int)(g / 4 + n) << 5 | (int)(b / 8 + n));
        }
}
#define GLASS_X 43  // the television's, in the picture
#define GLASS_Y 136
#define GLASS_W 56
#define GLASS_H 42
static void sunset(uint16_t* px) {
    static const uint16_t sun[6] = {0xFE4A, 0xFDC8, 0xFC88, 0xF38A, 0xEA4C, 0xE98F};
    const int x0 = (int)left + GLASS_X, y0 = GLASS_Y + shake;
    for (int y = 0; y < GLASS_H; y++) {
        uint16_t* to = px + (y0 + y) * SCREEN_W + x0;
        const int in = y == 0 || y == GLASS_H - 1 ? 3 : y == 1 || y == GLASS_H - 2 ? 1 : 0;
        if (y < 27) {
            const int up = y - 23, r2 = 19 * 19 - up * up, slit = (y * 8 + (int)tick) / 8;  // the sun sinks for ever
            const int half = r2 > 0 ? (int)sqrtf((float)r2) : 0;
            const bool cut = y > 10 && (slit % 6 + 6) % 6 < (y - 4) / 8;
            for (int x = in; x < GLASS_W - in; x++) to[x] = !cut && abs(x - GLASS_W / 2) < half ? sun[(y - 4) / 4 > 5 ? 5 : y < 4 ? 0 : (y - 4) / 4] : hash(x, y) % 46 == 0 && (((hash(x, y) >> 9) + tick / 24) & 3) != 0 ? 0x4C76 : 0x2086;
        } else {
            const int  z = 1800 / (y - 25);
            const bool line = y == 27 || ((z + (int)tick * 2) % 128 < (y < 32 ? 40 : 1800 / (y - 25) - 1800 / (y - 24) + 8) && y > 28);
            for (int x = in; x < GLASS_W - in; x++) to[x] = line ? 0x8156 : 0x1084;
            for (int k = -6; k <= 6 && !line; k++) {
                const int x = GLASS_W / 2 + k * (y - 21) * 3 / 4;
                if (x >= in && x < GLASS_W - in) to[x] = 0x8156;
            }
        }
    }
    const int roll = (int)(tick / 2 % 160);  // the hum of an old one
    if (roll < GLASS_H - 2 && roll > 1)
        for (int x = 1; x < GLASS_W - 1; x++) px[(y0 + roll) * SCREEN_W + x0 + x] |= 0x3186;
}
typedef uint32_t __attribute__((may_alias)) word_t;
static void picture(uint16_t* px) {
    const float day = 1 - 0.82f * night;
    for (int i = 0; i < INKS; i++) ink[i] = to565(ink_rgb[i], i == INK_LENS ? 1 : i == INK_WHITE ? 1 - 0.3f * night : day);
    glow[INK_LENS] = 0xC59F, glow[INK_YELLOW] = to565(0xFFF4C8, day);
    for (int i = 0; i < 4; i++) dye[0][i] = to565(paper[i], day), dye[1][i] = to565(paper[i], day * 0.6f);
    if (night == 0) {
        memcpy(px, back, SCREEN_W * SCREEN_H * 2);
    } else {
        const uint32_t keep = (uint32_t)(256 * day);
        if (keep + 1 != dusk_k) {  // at the end the night stands still: the same each picture
            if (!plat_fade(dusk, back, SCREEN_W, SCREEN_H, keep)) {  // the badge's PPA does it while we wait; else 32 steps here
                const uint32_t k = keep >> 3;
                for (int i = 0; i < SCREEN_W * SCREEN_H; i++) dusk[i] = (uint16_t)(((back[i] & 0xF81F) * k >> 5 & 0xF81F) | ((back[i] & 0x07E0) * k >> 5 & 0x07E0));
            }
            dusk_k = keep + 1;
        }
        memcpy(px, dusk, SCREEN_W * SCREEN_H * 2);
    }
    ray_ink = INK_LENS, ray_at = (int)(tick * 2 % 520) + (int)left - 40;
    pieces_floor(px, 0, 204);
    pieces_air(px, 0);
    draw(px, TAIL);
    draw(px, BOARD);
    draw(px, BODY), draw(px, STAND), draw(px, LEG), draw(px, TV);
    sunset(px);
    draw(px, ARM), draw(px, HEAD);
    pieces_draw(px, TAIL, BOARD), pieces_draw(px, BODY, HEAD);
    pieces_floor(px, 204, 300);
    ray_ink = INK_YELLOW, ray_at = (int)(tick * 3 % 900) + (int)left;
    for (int i = L_B; i < PARTS; i++) draw(px, i);
    pieces_draw(px, L_B, L_M);
    pieces_air(px, 1);
    for (int i = 0; i < signs; i++) {
        const sign_t* s = &sign[i];
        if (s->gone || s->age < 0) continue;
        const float in = s->age < 12 ? (1 - (float)s->age / 12) : 0, kept = part >= HOME ? 2.2f * sinf((float)tick * 0.04f + (float)i * 0.6f) : 1.2f * sinf(beat() * 6.283f + s->x * 0.04f);
        const bool  dim = part >= HOME && hash(i, (int)tick / 5) % 41 == 0;  // neon
        sign_draw(px, (char)s->c, s->big, (int)s->x, (int)(s->y - 70 * in * in + kept + 0.5f), to565(rgb[s->colour], dim ? 0.55f : 1), 0x2807);
    }
    if (gulp > 0) ink[INK_YELLOW] = to565(0xFFE08C, 1);  // it arrives
    ray_ink = 0;
    draw(px, COIL), pieces_draw(px, COIL, COIL);
    ink[INK_YELLOW] = to565(ink_rgb[INK_YELLOW], day);
    neck_draw(px);
    draw(px, TAPE);
    for (int k = 0; k < 2; k++) {  // the reels
        const float a = (float)tick * 0.09f, cx = left + (k ? 222.6f : 209) + 0.5f, cy = (k ? 148.8f : 151.9f) + (float)dy[TAPE] + 0.5f;
        for (int i = 0; i < 3; i++) px[(int)(cy + 1.8f * sinf(a + (float)i * 2.094f)) * SCREEN_W + (int)(cx + 2.2f * cosf(a + (float)i * 2.094f))] = ink[INK_WHITE];
    }
    put(px, &hook_art[(int)(1.5f + 1.4f * sinf((float)tick * 0.18f))], (int)left, dy[COIL] + shake, false);
    pieces_draw(px, TAPE, TAPE);
    ray_ink = INK_LENS, ray_at = (int)(tick * 2 % 520) + (int)left - 40;
    snek_head(px);
}
void finale_draw(uint16_t* screen) {
    if (part != OUT && part != IN) {
        picture(screen);
        return;
    }
    // All of it from nearby: his television is as big as our screen, and what was on that is on his
    const float u = part == OUT ? 1 - (float)t / ZOOM_T : (float)t / ZOOM_T, most = (float)SCREEN_W / (GLASS_W - 4), s = powf(most, soft(u));
    const float gx = left + GLASS_X + GLASS_W / 2.f, gy = GLASS_Y + GLASS_H / 2.f, cx = (200 - gx * most) / (1 - most), cy = (120 - gy * most) / (1 - most);
    const float mx = cx + (gx - cx) * s, my = cy + (gy - cy) * s, w = GLASS_W * s / 2, h = GLASS_H * s / 2;
    const int   step = (int)(65536 / s);
    const float see = s < 1.5f ? 0 : s > 2.4f ? 1 : (s - 1.5f) / 0.9f;  // which channel; between them it snows
    const int x0 = mx - w < 0 ? 0 : (int)(mx - w), x1 = mx + w > SCREEN_W ? SCREEN_W : (int)ceilf(mx + w), y0 = my - h < 0 ? 0 : (int)(my - h), y1 = my + h > SCREEN_H ? SCREEN_H : (int)ceilf(my + h);
    const bool  hides = see > 0.5f;  // then his glass is drawn over all that lies behind it
    const bool  all   = hides && x0 == 0 && x1 == SCREEN_W && y0 == 0 && y1 == SCREEN_H;
    if (!all) picture(pic);
    int  row   = -1;
    bool whole = false;  // the row above has all of its pixels
    for (int y = 0; y < SCREEN_H && !all; y++) {
        uint16_t* to   = screen + y * SCREEN_W;
        const int from = (int)(cy + ((float)y + 0.5f - cy) / s);
        int       a = SCREEN_W, b = SCREEN_W;  // from a to b his glass comes: nothing to fetch there
        if (hides && y >= y0 && y < y1) {
            const float edge = fabsf((float)y + 0.5f - my) / h;  // as in the glass below
            const int   in   = edge > 0.96f ? (int)((edge - 0.96f) * 25 * 3 * s) : 0;
            a = x0 + (x0 > 0 ? in : 0), b = x1 - (x1 < SCREEN_W ? in : 0);
            if (a >= b) a = b = SCREEN_W;
        }
        if (from == row && y > 0 && whole) {
            memcpy(to, to - SCREEN_W, SCREEN_W * 2);
        } else {
            const uint16_t* of = pic + (from < 0 ? 0 : from >= SCREEN_H ? SCREEN_H - 1 : from) * SCREEN_W;
            int             at = (int)((cx + (0.5f - cx) / s) * 65536);
            if (at < 0) at = 0;
            for (int x = 0; x < a; x++, at += step) to[x] = of[at >> 16 >= SCREEN_W ? SCREEN_W - 1 : at >> 16];
            at += (b - a) * step;
            for (int x = b; x < SCREEN_W; x++, at += step) to[x] = of[at >> 16 >= SCREEN_W ? SCREEN_W - 1 : at >> 16];
            whole = a == SCREEN_W;
        }
        row = from;
    }
    if (see == 0) return;
    const int wide_ = (int)(65536 * SCREEN_W / (2 * w)), chance = (int)(256 * (see < 0.5f ? see * 2 : 2 - see * 2));
    for (int y = y0; y < y1; y++) {
        const int       v = (int)(((float)y - my + h) * SCREEN_H / (2 * h));
        const uint16_t* of = shot + (v < 0 ? 0 : v >= SCREEN_H ? SCREEN_H - 1 : v) * SCREEN_W;
        const float     edge = fabsf((float)y + 0.5f - my) / h;  // its corners are round
        const int       in = edge > 0.96f ? (int)((edge - 0.96f) * 25 * 3 * s) : 0;
        int             at = (int)(((float)(x0 + in) - mx + w) * (float)wide_);
        uint16_t*       to = screen + y * SCREEN_W;
        if (at < 0) at = 0;
        for (int x = x0 + (x0 > 0 ? in : 0); x < x1 - (x1 < SCREEN_W ? in : 0); x++, at += wide_) {
            if (chance > 0) {
                const uint32_t n = hash(x >> 1, (y >> 1) + (int)(tick >> 1) * 131);
                if ((int)(n & 255) < chance) {
                    to[x] = n >> 8 & 1 ? 0x2905 : n >> 9 & 1 ? 0xA2D2 : 0xDEDB;
                    continue;
                }
            }
            if (see > 0.5f) to[x] = of[at >> 16 >= SCREEN_W ? SCREEN_W - 1 : at >> 16];
        }
    }
}
void finale_init(void) {
    back  = plat_alloc(SCREEN_W * SCREEN_H * 2);
    shot  = plat_alloc(SCREEN_W * SCREEN_H * 2);
    pic   = plat_alloc(SCREEN_W * SCREEN_H * 2);
    dusk  = plat_alloc(SCREEN_W * SCREEN_H * 2);
    piece = plat_alloc(PIECES * sizeof(piece_t));
    int all = 0;
    for (int i = 0; i < PARTS; i++)
        for (int k = 0; k < is[i].n; k++) all += is[i].pose[k].w;
    int16_t* room = plat_alloc((size_t)all * sizeof(int16_t));
    pile[0]       = plat_alloc(PARTS * PILE_W);
    for (int i = 0; i < PARTS; i++) {
        top[i] = room, pile[i] = pile[0] + i * PILE_W;
        for (int k = 0; k < is[i].n; k++) room += is[i].pose[k].w;
    }
    tops();  // once: the poses do not change, and in finale_take() it cost a picture 3 ms on the badge
    back_make();
    twice_make();
}
