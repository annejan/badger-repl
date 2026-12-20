// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "show.h"

#include <stdbool.h>
#include <string.h>

#include "demo.h"
#include "history.h"
#include "plat.h"
#include "sound.h"
#include "term.h"

static uint32_t seed = 88675123u;
static int dice(int most) {  // its own, so that the ground moves as it did without us
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return (int)((seed >> 4) % (unsigned)most);
}

// ---- The neon ----

#define LONG (10 * FPS)  // it shines
#define EACH 9           // frames from one letter to the next

static char sign[SIGN_MOST + 1];
static int  letters, size, left, foot;  // a glyph is size x size; the row under it
static int  lit, fallen, timer;

// The badge's own letters, 8x8, made larger: each time two neighbours that are
// the same round off a corner (Scale2x). What is left is the edge: a tube
static uint8_t (*dots)[66], (*twice)[66];
static void shape(char c) {
    const uint8_t* bits = term_bits(c);
    int n = 8;
    memset(dots, 0, 66 * 66);
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) dots[y + 1][x + 1] = bits[x] >> y & 1;
    for (; n < size; n *= 2) {
        memset(twice, 0, 66 * 66);
        for (int y = 1; y <= n; y++)
            for (int x = 1; x <= n; x++) {
                const uint8_t e = dots[y][x], b = dots[y - 1][x], h = dots[y + 1][x], d = dots[y][x - 1], f = dots[y][x + 1];
                const bool    odd = b != h && d != f;
                uint8_t *     p = &twice[2 * y - 1][2 * x - 1], *q = &twice[2 * y][2 * x - 1];
                p[0] = odd && d == b ? d : e, p[1] = odd && b == f ? f : e;
                q[0] = odd && d == h ? d : e, q[1] = odd && h == f ? f : e;
            }
        memcpy(dots, twice, 66 * 66);
    }
}
static bool tube(int x, int y) {
    if (!dots[y + 1][x + 1]) return false;
    if (size < 32) return true;  // too thin to be hollow
    const int thick = size / 32;
    for (int j = -thick; j <= thick; j++)
        for (int i = -thick; i <= thick; i++)
            if (x + i < 0 || y + j < 0 || x + i >= size || y + j >= size || !dots[y + 1 + j][x + 1 + i]) return true;
    return false;
}
static void light(int n) {
    shape(sign[n]);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
            if (tube(x, y)) grains_put(G_NEON, 6 + dice(10), left + n * size + x, foot - size + y);
}
static void drop(int n) {
    for (int y = foot - size; y < foot; y++)
        for (int x = left + n * size; x < left + (n + 1) * size; x++)
            if (grains_at(x, y) == G_NEON) grains_put(G_LETTER, dice(16), x, y);
}
void show_sign(const char* text) {
    for (int n = fallen; n < lit; n++) drop(n);
    letters = lit = fallen = timer = 0;
    for (const char* t = text; *t != '\0' && letters < SIGN_MOST; t++) sign[letters++] = *t;
    if (letters == 0) return;
    size = letters <= 6 ? 64 : letters <= 12 ? 32 : 16;
    left = (SCREEN_W - letters * size) / 2;
    foot = GROUND - 8;
    grains_fill(G_AIR, left, foot - size, letters * size, size);
    demo_look(0);
}
static void sign_step(void) {
    if (fallen == letters) return;
    timer++;
    if (lit < letters) {
        if (timer < EACH) return;
        light(lit++), timer = 0;
        if (sign[lit - 1] != ' ') sound_event(SOUND_KEY);
    } else if (timer < LONG) {
        // one letter has a bad contact, as it should be
        const int bad = letters / 3, t = timer % 170;
        if (t == 0 || t == 5 || t == 9 || t == 16)
            for (int y = foot - size; y < foot; y++)
                for (int x = left + bad * size; x < left + (bad + 1) * size; x++)
                    if (grains_at(x, y) == G_NEON) grains_put(G_NEON, t == 0 || t == 9 ? 0 : 6 + dice(10), x, y);
    } else if (timer >= LONG + EACH) {
        drop(fallen++), timer = LONG;
    }
}

// ---- The fireworks ----

#define ROCKETS 12
#define SPARKS  640
#define BITS    8  // of a pixel

typedef struct {
    int16_t x, y, goal, wait;  // pixels; wait < 0: there is none
    int     vy;
    uint8_t colour;
} rocket_t;
typedef struct {
    int     x, y, vx, vy;
    uint8_t life, colour;
} spark_t;
static rocket_t rocket[ROCKETS];
static spark_t* spark;
static int      rockets, next;
static const uint32_t colours[6] = {0xFFD23C, 0xFF4F9A, 0x3CD8FF, 0xB070FF, 0x7CF070, 0xFF8A30};

void show_fireworks(int n) {
    n = n < 1 ? 1 : n > ROCKETS ? ROCKETS : n;
    demo_look(0);
    for (int i = 0; i < n && rockets < ROCKETS; i++) {
        rocket[rockets++] = (rocket_t){
            .x = (int16_t)(40 + dice(SCREEN_W - 80)), .y = GROUND - 2, .goal = (int16_t)(14 + dice(34)), .wait = (int16_t)(i * 16 + dice(12)), .vy = 0, .colour = (uint8_t)dice(6)};
    }
}
static void burst(const rocket_t* r) {
    // a ball seen from the side: not all equally fast, and not a square
    const int many = 70 + dice(40);
    for (int i = 0; i < many; i++) {
        int vx, vy;
        do vx = dice(1001) - 500, vy = dice(1001) - 500;
        while (vx * vx + vy * vy > 500 * 500);
        spark[next] = (spark_t){.x = r->x << BITS, .y = r->y << BITS, .vx = vx, .vy = vy - 60, .life = (uint8_t)(70 + dice(60)), .colour = dice(5) == 0 ? 0 : r->colour};
        next = (next + 1) % SPARKS;
    }
    sound_event(SOUND_LAND);
    sound_found(colours[r->colour]);
}
static void fireworks_step(void) {
    for (int i = 0; i < rockets; i++) {
        rocket_t* r = &rocket[i];
        if (r->wait > 0) {
            r->wait--;
            continue;
        }
        r->y -= 2;
        spark[next] = (spark_t){.x = r->x << BITS, .y = (r->y + 2) << BITS, .vx = dice(61) - 30, .vy = 90, .life = (uint8_t)(8 + dice(12)), .colour = 5};
        next = (next + 1) % SPARKS;
        if (r->y > r->goal) continue;
        burst(r);
        *r = rocket[--rockets], i--;
    }
    for (int i = 0; i < SPARKS; i++) {
        spark_t* s = &spark[i];
        if (s->life == 0) continue;
        s->vx -= s->vx / 32, s->vy += 6 - s->vy / 48;
        const int x = (s->x + s->vx) >> BITS, y = (s->y + s->vy) >> BITS;
        if (x < 0 || x >= SCREEN_W || y >= WORLD_H) {
            s->life = 0;
            continue;
        }
        const bool hit = y >= 0 && grains_at(x, y) != G_AIR;
        s->life--;
        if (!hit && s->life > 0) {
            s->x += s->vx, s->y += s->vy;
            continue;
        }
        // what burned out falls on as a grain
        s->life = 0;
        const int u = s->x >> BITS, v = s->y >> BITS;
        if (v >= 0 && dice(2) == 0 && grains_at(u, v) == G_AIR) grains_put(s->colour == 0 ? G_LETTER : G_SAND, dice(16), u, v);
    }
}
void show_init(void) {
    dots  = plat_alloc(66 * 66);
    twice = plat_alloc(66 * 66);
    spark = plat_alloc(SPARKS * sizeof(spark_t));
}
void show_reset(void) {  // gone, without a trace
    letters = lit = fallen = rockets = 0;
    memset(spark, 0, SPARKS * sizeof(spark_t));
}
void show_step(void) {
    sign_step();
    fireworks_step();
}
void show_draw(uint16_t* screen, int top) {
    for (int i = 0; i < SPARKS; i++) {
        const spark_t* s = &spark[i];
        const int x = s->x >> BITS, y = (s->y >> BITS) - top;
        if (s->life == 0 || x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) continue;
        if (s->life < 24 && (s->life + i) % 3 == 0) continue;  // it glimmers at the end
        uint32_t c = s->life > 105 ? 0xFFFFFF : colours[s->colour];
        if (s->life < 40) c = c >> 1 & 0x7F7F7F;
        const uint16_t p = (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
        screen[y * SCREEN_W + x] = p;
        if (s->life > 30 && x + 1 < SCREEN_W) screen[y * SCREEN_W + x + 1] = p;
        if (s->life > 60 && x + 1 < SCREEN_W && y + 1 < SCREEN_H) screen[(y + 1) * SCREEN_W + x] = screen[(y + 1) * SCREEN_W + x + 1] = p;
    }
}
