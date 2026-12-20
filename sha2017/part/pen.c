// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "pen.h"

#include <math.h>
#include <string.h>

#include "drawings.h"

#include "art.h"
#include "font_petme128_8x8.h"

uint8_t sheet[INK_H][INK_W];
static float last_x, last_y;

place_t place(float x, float y, float size) { return (place_t){size, 0, 0, size, x, y, size}; }
place_t place_mirror(float x, float y, float size) { return (place_t){-size, 0, 0, size, x, y, size}; }
place_t place_turned(float x, float y, float size, float turn, float cx, float cy) {
    const float c = cosf(turn) * size, s = sinf(turn) * size;
    return (place_t){c, -s, s, c, x - cx * c + cy * s, y - cx * s - cy * c, size};
}
static float at_x(const place_t* p, const nib_t* n) { return ((float)n->x * p->xx + (float)n->y * p->xy) / 8 + p->x; }
static float at_y(const place_t* p, const nib_t* n) { return ((float)n->x * p->yx + (float)n->y * p->yy) / 8 + p->y; }

static int low(float v, int most) { return v < 0 ? 0 : v > (float)most ? most : (int)v; }

void pen_clear(int tone) { memset(sheet, tone, sizeof(sheet)); }
void pen_box(int x, int y, int w, int h, int tone) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < INK_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < INK_W; i++) sheet[j][i] = (uint8_t)tone;
}

// From a to b, half as wide as ra and rb
static void limb(float ax, float ay, float ra, float bx, float by, float rb, int tone) {
    const float r = (ra > rb ? ra : rb) + 1, dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
    const float l = fminf(ax, bx) - r, t = fminf(ay, by) - r, right = fmaxf(ax, bx) + r, under = fmaxf(ay, by) + r;
    if (!(right >= 0 && under >= 0 && l < INK_W && t < INK_H)) return;
    for (int y = low(t, INK_H), y1 = low(under, INK_H - 1); y <= y1; y++)
        for (int x = low(l, INK_W), x1 = low(right, INK_W - 1); x <= x1; x++) {
            const float px = (float)x + 0.5f - ax, py = (float)y + 0.5f - ay;
            float       k = len > 0 ? (px * dx + py * dy) / len : 0;
            k = k < 0 ? 0 : k > 1 ? 1 : k;
            const float u = px - dx * k, v = py - dy * k, w = ra + (rb - ra) * k;
            if (u * u + v * v <= w * w) sheet[y][x] = (uint8_t)tone;
        }
}
void pen_disc(float x, float y, float r, int tone) { limb(x, y, r, x, y, r, tone); }
void pen_line(float ax, float ay, float bx, float by, float w, int tone) { limb(ax, ay, w / 2, bx, by, w / 2, tone); }

static float half(const place_t* p, const nib_t* n) {
    const float w = (float)n->w * p->size / 32;
    return w < 0.56f ? 0.56f : w;  // less than this leaves holes
}

static void fill(const stroke_t* s, const place_t* p, int tone, bool spare) {
    float top = INK_H, under = 0;
    for (int i = 0; i < s->count; i++) {
        const float y = at_y(p, &nibs[s->first + i]);
        top = fminf(top, y), under = fmaxf(under, y);
    }
    for (int y = low(top, INK_H), y1 = low(under, INK_H - 1); y <= y1; y++) {
        float     cut[24];
        int       cuts = 0;
        const float m = (float)y + 0.5f;
        for (int i = 0; i < s->count; i++) {
            const nib_t *a = &nibs[s->first + i], *b = &nibs[s->first + (i + 1) % s->count];
            const float  ay = at_y(p, a), by = at_y(p, b);
            if ((ay <= m) == (by <= m) || cuts == 24) continue;
            const float ax = at_x(p, a), x = ax + (at_x(p, b) - ax) * (m - ay) / (by - ay);
            int         k = cuts++;
            for (; k > 0 && cut[k - 1] > x; k--) cut[k] = cut[k - 1];
            cut[k] = x;
        }
        for (int i = 0; i + 1 < cuts; i += 2)
            for (int x = low(ceilf(cut[i] - 0.5f), INK_W), x1 = low(ceilf(cut[i + 1] - 0.5f), INK_W); x < x1; x++)
                if (!spare || sheet[y][x] == 0) sheet[y][x] = (uint8_t)tone;
    }
}

bool pen_draw(art_t a, place_t p, hand_t* h, float length) {
    while (h->stroke < a.count && length > 0) {
        const stroke_t* s = &strokes[a.first + h->stroke];
        if (s->big && hypotf(p.xx, p.yx) < 0.52f) {
            h->stroke++, h->nib = 0;
            continue;
        }
        if (s->kind == FILL) {
            fill(s, &p, s->tone, false);
            last_x = at_x(&p, &nibs[s->first]), last_y = at_y(&p, &nibs[s->first]);
            length -= 30, h->stroke++, h->nib = 0;
            continue;
        }
        bool seen = false;  // what is beside the paper costs no time
        for (; h->nib < s->count - 1 && length > 0; h->nib++) {
            const nib_t *from = &nibs[s->first + h->nib], *to = from + 1;
            const float  ax = at_x(&p, from), ay = at_y(&p, from);
            last_x = at_x(&p, to), last_y = at_y(&p, to);
            limb(ax, ay, half(&p, from), last_x, last_y, half(&p, to), s->tone);
            if (ay < INK_H && ax < INK_W) length -= hypotf(last_x - ax, last_y - ay), seen = true;
        }
        if (h->nib >= s->count - 1) h->stroke++, h->nib = 0, length -= seen ? 6 : 0;  // lifting the pen takes time too
    }
    return h->stroke < a.count;
}
void pen_art(art_t a, place_t p) {
    hand_t h = {0, 0};
    pen_draw(a, p, &h, 1e9f);
}
void pen_tone(art_t a, place_t p, int tone) {
    for (int i = 0; i < a.count; i++)
        if (strokes[a.first + i].kind == FILL) fill(&strokes[a.first + i], &p, tone, true);
}
void pen_at(float* x, float* y) { *x = last_x, *y = last_y; }

void pen_text(int x, int y, const char* t, int wide, int high, int tone) {
    for (; *t; t++, x += 8 * wide) {
        if (*t < 33 || *t > 126) continue;
        const uint8_t* bits = &font_petme128_8x8[(*t - 32) * 8];
        for (int j = 0; j < high; j++)
            for (int i = 0; i < 8 * wide; i++) {
                const int u = x + i, v = y + j;
                if (u >= 0 && u < INK_W && v >= 0 && v < INK_H && bits[i / wide] >> (j * 8 / high) & 1) sheet[v][u] = (uint8_t)tone;
            }
    }
}

void pen_plane(uint8_t plane[INK_BYTES], int from) {
    memset(plane, 0xFF, INK_BYTES);
    for (int y = 0; y < INK_H; y++)
        for (int x = 0; x < INK_W; x++)
            if (sheet[y][x] >= from) plane[ink_byte(x, y)] &= (uint8_t)~ink_bit(y);
}
