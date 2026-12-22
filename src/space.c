// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Three scenes, all drawn through a "view": a rectangle with a scale, so that each
// can also be small, as the picture on a television. Far things are drawn first;
// only the hotel's blocks have a depth buffer, as they stand in each other.
//
// Floats are for corners and lines; a pixel costs a few additions and one or two
// looks in a table. The tunnel is mostly that, and its texture is
// only as much of the world as one can see, 128 KB, and so it stays in the cache.

#include "space.h"

#include <math.h>
#include <string.h>

#include "badger.h"
#include "grains.h"
#include "history.h"
#include "hotel.h"
#include "hotel_depth.h"
#include "plat.h"
#include "ride.h"
#include "snake.h"

// newlib's sinf and cosf take a slow way for an angle past some 200: the clock's
// grows all evening. One turn less or more is the same angle (profile on the badge)
static inline float turned(float a) {
    return a - 6.2831853f * floorf(a * 0.15915494f + 0.5f);
}
#define sinf(a) sinf(turned(a))
#define cosf(a) cosf(turned(a))
#include "sound.h"
#include "space_art.h"
#include "term.h"

// What each part costs: make -C desktop CFLAGS="-O2 -DSPACE_TIMER", see PART.md
#ifdef SPACE_TIMER
#include <stdio.h>
#include <time.h>
enum { C_BACK, C_MESH, C_TUNNEL, C_YEARS, C_HOTEL, C_FRIENDS, C_ALL, COSTS };
static double cost_sum[COSTS], cost_worst[COSTS];
static int    cost_n[COSTS];
static double cost_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}
static void cost_add(int what, double ms) {
    cost_sum[what] += ms, cost_n[what]++;
    if (ms > cost_worst[what]) cost_worst[what] = ms;
}
static double cost_second, cost_top;
static void cost_print(void) {
    static const char* const name[COSTS] = {"background", "mesh", "tunnel", "years", "hotel", "friends", "all"};
    for (int i = 0; i < COSTS; i++)
        if (cost_n[i] > 0) fprintf(stderr, "%-10s %6d times, %.3f ms, worst %.3f\n", name[i], cost_n[i], cost_sum[i] / cost_n[i], cost_worst[i]);
}
#define COST(WHAT, ...) do { const double t0 = cost_now(); __VA_ARGS__; cost_add(WHAT, cost_now() - t0); } while (0)
#else
#define COST(WHAT, ...) do { __VA_ARGS__; } while (0)
#endif

#define PI 3.14159265f
#define F  200.f  // pixels for a thing as wide as it is far

enum { GRID, TUNNEL, HOTEL };  // the scenes
static bool riding;                       // somebody steers: ride.c
static unsigned options = SPACE_NO_GLOW | SPACE_HALF_GRID;  // space_options(); the human saw no difference (2026-12-22)
static int  grid_t = 12 * 60, per_unit = 20;  // longer for a ride: space_go() and space_ride() set them
#define GRID_T   grid_t
#define DIVE_T   150
#define TUNNEL_T (15 * 60)
#define HOTEL_T  (13 * 60)
#define REST_T   110  // the last part of that: it comes to rest
#define ZOOM_T   120
#define FALL_T   50   // a television of our own comes down first

static bool     on, leaving, own;  // own: it is not the badger's television
static int      scene, t;          // and the frames that it lasts
static int      zoom, fallen;
static unsigned tick;
static float    tv_x, tv_y, tv_w, tv_h;  // its screen on ours
static uint16_t* flat;                   // the flat world, as it stands
static bool     stale = true, framed;    // that has to be drawn again; our own television is in it
static float    along;                   // how far we flew in this scene
static float    bank, bank_v;            // how we lean in the curves, with a spring
static float    old_bank[64];            // a tail comes after
static unsigned beats;                   // since we came
static uint32_t seed = 20170804u;

static uint32_t rnd(void) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed;
}
static float unit(void) {  // 0 to 1
    return (float)(rnd() >> 16) / 65536.f;
}
static uint32_t hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
static float clampf(float a, float lo, float hi) {
    return a < lo ? lo : a > hi ? hi : a;
}
static float soft(float a) {  // 0 to 1, slow at both ends
    a = clampf(a, 0, 1);
    return a * a * (3 - 2 * a);
}

// ---- The music. Without it: a clock of our own

static float beat(void) {  // 0 to 1
    const int b = sound_beat();
    return b < 0 ? (float)(tick % 29) / 29.f : (float)b / 256.f;
}
static float kick(void) {  // 1 at the drum, then less
    if (sound_beat() < 0) return (1 - beat()) * (1 - beat()) * 0.7f;
    return (float)sound_glow(T_KICK) / 255.f;
}

// ---- Colours

static uint32_t mix(uint32_t a, uint32_t b, float part) {
    const int n = (int)(clampf(part, 0, 1) * 256);
    uint32_t  out = 0;
    for (int s = 0; s < 24; s += 8) {
        const int p = a >> s & 255, q = b >> s & 255;
        out |= (uint32_t)(p + (((q - p) * n) >> 8)) << s;
    }
    return out;
}
static inline uint16_t rgb(uint32_t c) {
    return (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F));
}
// All of it can go into one colour: a light that blinds, or the dark
static uint32_t haze;
static float    hazy;
static uint16_t hued(uint32_t c) {
    return rgb(mix(c, haze, hazy));
}
static inline uint32_t un565(uint16_t c) {
    return (uint32_t)(c >> 11) * 255 / 31 << 16 | (uint32_t)(c >> 5 & 63) * 255 / 63 << 8 | (uint32_t)(c & 31) * 255 / 31;
}
static inline uint32_t spread(uint16_t c) {  // room between the three, to multiply them at once
    return (c | (uint32_t)c << 16) & 0x07E0F81Fu;
}
static inline void blend(uint16_t* p, uint32_t ink, uint32_t part) {  // ink: spread; part: 0 to 32
    const uint32_t was = spread(*p), c = (was + ((ink - was) * part >> 5)) & 0x07E0F81Fu;
    *p = (uint16_t)(c | c >> 16);
}

// ---- The view

static struct {
    uint16_t* px;              // SCREEN_W wide
    int       x0, y0, x1, y1;  // what may be drawn on; x1 and y1 are outside
    float     cx, cy, k;       // the middle, and the scale: 1 is the whole screen
} v;
static void whole(uint16_t* px) {
    v.px = px, v.x0 = v.y0 = 0, v.x1 = SCREEN_W, v.y1 = SCREEN_H, v.cx = SCREEN_W / 2, v.cy = SCREEN_H / 2, v.k = 1;
}

typedef struct {
    float x, y, z;
} vec_t;
static float eye[3][3];  // the rows: to the right, down, and ahead
static vec_t eye_at;
// yaw to the right, pitch down, roll: the horizon turns clockwise; y goes down
static void look(vec_t from, float yaw, float pitch, float roll) {
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
    const float right[3] = {cy, 0, -sy}, down[3] = {-sy * sp, cp, -cy * sp}, ahead[3] = {sy * cp, sp, cy * cp};
    for (int i = 0; i < 3; i++) eye[0][i] = cr * right[i] - sr * down[i], eye[1][i] = sr * right[i] + cr * down[i], eye[2][i] = ahead[i];
    eye_at = from;
}
static vec_t seen(float x, float y, float z) {
    x -= eye_at.x, y -= eye_at.y, z -= eye_at.z;
    return (vec_t){eye[0][0] * x + eye[0][1] * y + eye[0][2] * z, eye[1][0] * x + eye[1][1] * y + eye[1][2] * z, eye[2][0] * x + eye[2][1] * y + eye[2][2] * z};
}
typedef struct {
    float x, y;
} spot_t;
static spot_t project(vec_t p, float f) {
    const float s = f * v.k / p.z;
    return (spot_t){v.cx + p.x * s, v.cy + p.y * s};
}

// ---- Shapes

typedef uint32_t __attribute__((may_alias)) word_t;
static inline void span(int y, int a, int b, uint16_t colour) {  // from a, before b
    if (a < v.x0) a = v.x0;
    if (b > v.x1) b = v.x1;
    uint16_t* p = v.px + y * SCREEN_W + a;
    int       n = b - a;
    if (n <= 0) return;
    if ((uintptr_t)p & 2) *p++ = colour, n--;
    for (const uint32_t two = colour * 0x10001u; n >= 2; n -= 2, p += 2) *(word_t*)(void*)p = two;
    if (n > 0) *p = colour;
}
// The hotel's depth: its faces write how near they are, its lines look there first (draw_hotel)
static void span_z(int y, int a, int b, uint16_t colour);
static bool zquad;  // quad() goes through span_z
static bool zline(int x, int y, int iz);  // a soft line: nothing nearer there, where it is so near
static float zline_at(float part);         // how near, so far along it
static bool zlines;                           // line() asks it
// Four corners, or three with the last one twice; it must not be hollow. Each row
// goes from the first pixel that an edge touches to the last one
PLAT_HOT static void quad(const spot_t c[4], uint16_t colour) {
    float top = c[0].y, end = top, left = c[0].x, right = left;
    for (int i = 1; i < 4; i++) {
        if (c[i].y < top) top = c[i].y;
        if (c[i].y > end) end = c[i].y;
        if (c[i].x < left) left = c[i].x;
        if (c[i].x > right) right = c[i].x;
    }
    if (!(end > (float)v.y0 && top < (float)v.y1 && right > (float)v.x0 && left < (float)v.x1)) return;
    const int y0 = top < (float)v.y0 ? v.y0 : (int)top, y1 = end >= (float)v.y1 ? v.y1 - 1 : (int)end;
    if (y0 == y1) {
        if (zquad) span_z(y0, left < 0 ? 0 : (int)left, right >= SCREEN_W ? SCREEN_W : (int)right + 1, colour);
        else span(y0, left < 0 ? 0 : (int)left, right >= SCREEN_W ? SCREEN_W : (int)right + 1, colour);
        return;
    }
    int lo[SCREEN_H], hi[SCREEN_H];  // 16 bits after the point
    for (int j = y0; j <= y1; j++) lo[j] = INT32_MAX, hi[j] = INT32_MIN;
    for (int i = 0; i < 4; i++) {
        const spot_t *a = &c[i], *b = &c[(i + 1) & 3];
        if (a->y > b->y) {
            const spot_t* s = a;
            a = b, b = s;
        }
        if (b->y < (float)y0 || a->y > (float)(y1 + 1)) continue;
        const int   from = a->y < (float)y0 ? y0 : (int)a->y, to = b->y > (float)y1 ? y1 : (int)b->y;
        const float ax = clampf(a->x, -9000, 9000), bx = clampf(b->x, -9000, 9000), high = b->y - a->y;
        const int   first = (int)(ax * 65536.f), last = (int)(bx * 65536.f);
        const int   least = first < last ? first : last, most = first < last ? last : first;
        if (from == to || high < 0.02f) {
            if (least < lo[from]) lo[from] = least;
            if (most > hi[from]) hi[from] = most;
            continue;
        }
        const float slope = clampf((bx - ax) / high, -9000, 9000);
        const int   step = (int)(slope * 65536.f);
        int         at = (int)(clampf(ax + slope * ((float)from - a->y), -18000, 18000) * 65536.f);
        at = at < least ? least : at > most ? most : at;
        if (step >= 0) {
            for (int j = from; j <= to; j++) {
                if (at < lo[j]) lo[j] = at;
                at += step;
                if (at > most) at = most;
                if (at > hi[j]) hi[j] = at;
            }
        } else {
            for (int j = from; j <= to; j++) {
                if (at > hi[j]) hi[j] = at;
                at += step;
                if (at < least) at = least;
                if (at < lo[j]) lo[j] = at;
            }
        }
    }
    for (int j = y0; j <= y1; j++) {
        if (hi[j] < lo[j]) continue;
        if (zquad) span_z(j, lo[j] >> 16, (hi[j] >> 16) + 1, colour);
        else span(j, lo[j] >> 16, (hi[j] >> 16) + 1, colour);
    }
}
// A soft line; part: 0 to 32
PLAT_HOT static void line(spot_t a, spot_t b, uint16_t colour, int part) {
    if (part <= 3) return;  // it would not be seen: a pixel gets ink only from more than 3 of 32
    const float l = (float)v.x0, r = (float)v.x1 - 1.01f, o = (float)v.y0, u = (float)v.y1 - 1.01f;
    float       from = 0, to = 1;
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float p[4] = {-dx, dx, -dy, dy}, q[4] = {a.x - l, r - a.x, a.y - o, u - a.y};
    for (int i = 0; i < 4; i++) {
        if (fabsf(p[i]) < 1e-6f) {
            if (!(q[i] >= 0)) return;
            continue;
        }
        const float at = q[i] / p[i];
        if (p[i] < 0 && at > from) from = at;
        if (p[i] > 0 && at < to) to = at;
    }
    if (!(from < to)) return;
    const spot_t   s = {a.x + dx * from, a.y + dy * from}, e = {a.x + dx * to, a.y + dy * to};
    const uint32_t ink = spread(colour);
    const bool     steep = fabsf(dy) > fabsf(dx);
    const float    s0 = steep ? s.y : s.x, e0 = steep ? e.y : e.x, s1 = steep ? s.x : s.y, e1 = steep ? e.x : e.y;
    const bool     turn = s0 > e0;
    const float    m0 = turn ? e0 : s0, m1 = turn ? s0 : e0, n0 = turn ? e1 : s1, n1 = turn ? s1 : e1;
    const int      first = (int)m0, last = (int)m1;
    int            n = (int)(n0 * 65536.f);
    const int      dn = last > first ? (int)((n1 - n0) / (m1 - m0) * 65536.f) : 0, along_by = steep ? SCREEN_W : 1, next = steep ? 1 : SCREEN_W;
    const int      most = ((steep ? v.x1 : v.y1) - 1) * 65536 - 1, least = (steep ? v.x0 : v.y0) * 65536;
    uint16_t*      at = v.px + first * along_by;
    float          iz = 0, iz_by = 0;  // the hotel's: how near it is, from a to b
    if (zlines) {
        const float by = (turn ? from - to : to - from) * (m1 > m0 ? 1 / (m1 - m0) : 0);
        iz = zline_at((turn ? to : from) + by * ((float)first - m0)), iz_by = zline_at(1) - zline_at(0);
        iz_by *= by;
    }
    for (int i = first; i <= last; i++, at += along_by, n += dn, iz += iz_by) {
        const int      c = n < least ? least : n > most ? most : n;
        uint16_t*      here = at + (c >> 16) * next;
        const uint32_t w = ((uint32_t)c >> 11 & 31) * (uint32_t)part >> 5;
        if (zlines && !zline(steep ? c >> 16 : i, steep ? i : c >> 16, (int)iz)) continue;  // is anything nearer there
        if ((uint32_t)part - w > 3) blend(here, ink, (uint32_t)part - w);
        if (w > 3) blend(here + next, ink, w);
    }
}
static void disc(float x, float y, float r, uint16_t colour) {
    if (!(x + r > (float)v.x0 && x - r < (float)v.x1 && y + r > (float)v.y0 && y - r < (float)v.y1) || r < 0.3f) return;
    const int y0 = y - r < (float)v.y0 ? v.y0 : (int)(y - r + 0.5f), y1 = y + r >= (float)v.y1 ? v.y1 - 1 : (int)(y + r - 0.5f);
    for (int j = y0; j <= y1; j++) {
        const float d = (float)j + 0.5f - y, w = r * r - d * d;
        if (w <= 0) continue;
        const float h = sqrtf(w);
        span(j, (int)(x - h + 0.5f), (int)(x + h + 0.5f), colour);
    }
}

// ---- The sky: a colour for each height over the horizon. One line of adding a row,
// whatever the camera does, because a height in the picture is a plane

#define SKY_MID  700
#define SKY_STEP 256.f  // steps for a height as big as it is far
static uint16_t heaven[2 * SKY_MID];
static uint16_t sun[256];  // from its top down
static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static void sky_make(void) {
    static const struct {
        int      at;
        uint32_t c;
    } knot[] = {{-700, 0x06020C}, {-190, 0x10061C}, {-60, 0x3A1650}, {-3, 0x5E2468}, {0, 0xD84888}, {9, 0xA83280}, {40, 0x54206C}, {100, 0x281048}, {180, 0x120828}, {320, 0x060310}, {700, 0x020106}};
    for (int i = 0, n = 0; i < 2 * SKY_MID; i++) {
        while (i - SKY_MID > knot[n + 1].at) n++;
        heaven[i] = rgb(mix(knot[n].c, knot[n + 1].c, (float)(i - SKY_MID - knot[n].at) / (float)(knot[n + 1].at - knot[n].at)));
    }
    for (int i = 0; i < 256; i++) sun[i] = rgb(i < 110 ? mix(0xFFE070, 0xF88A3C, (float)i / 110) : mix(0xF88A3C, 0xE8246E, (float)(i - 110) / 110));
}
PLAT_HOT static void draw_sky(float f, int floor) {  // so many steps below the horizon something else covers all; 0: nothing does
    static uint16_t dimmed[2 * SKY_MID];
    const uint16_t* sky = heaven;
    if (hazy > 0) {
        const uint32_t to = spread(rgb(haze)), part = (uint32_t)(hazy * 32);
        for (int i = 0; i < 2 * SKY_MID; i++) dimmed[i] = heaven[i], blend(&dimmed[i], to, part);
        sky = dimmed;
    }
    const float s = SKY_STEP / (f * v.k);
    const int   dx = (int)(-eye[0][1] * s * 65536), dy = (int)(-eye[1][1] * s * 65536);
    const int   mid = (int)(((float)SKY_MID - eye[2][1] * SKY_STEP) * 65536);
    for (int y = v.y0; y < v.y1; y++) {
        int at = mid + (int)(((float)v.x0 - v.cx) * (float)dx) + (int)(((float)y - v.cy) * (float)dy);
        const int low = 8 << 16, high = (2 * SKY_MID - 24) << 16, end = at + (v.x1 - v.x0) * dx;
        uint16_t* p = v.px + y * SCREEN_W + v.x0;
        const int bare = (SKY_MID - floor) << 16;  // and from here on down nobody sees it
        if (floor > 0 && at < bare && end < bare) continue;
        if (at < low || at > high || end < low || end > high) {  // only when somebody looks straight up
            at = at < low || end < low ? low : high;
            for (int x = v.x0; x < v.x1; x++) *p++ = sky[at >> 16];
            continue;
        }
        const int d0 = bayer[y & 3][0] << 15, d1 = bayer[y & 3][1] << 15, d2 = bayer[y & 3][2] << 15, d3 = bayer[y & 3][3] << 15;
        int       n = v.x1 - v.x0;
        if (floor > 0 && dx > 0 && at < bare) {
            const int skip = (bare - at) / dx;
            p += skip, n -= skip, at += skip * dx;
        } else if (floor > 0 && dx < 0 && end < bare) {
            n -= (bare - end) / -dx;
        }
        while (n > 0 && (uintptr_t)p & 2) *p++ = sky[at >> 16], n--, at += dx;
        for (int more = dx == 0 ? n / 4 * 4 : 8; n >= more && more > 0; at += more * dx) {  // so few pixels that the height is the same
            const uint32_t a = sky[(at + d0) >> 16] | (uint32_t)sky[(at + d1) >> 16] << 16, b = sky[(at + d2) >> 16] | (uint32_t)sky[(at + d3) >> 16] << 16;
            for (int i = 0; i < more; i += 4, p += 4, n -= 4) ((word_t*)(void*)p)[0] = a, ((word_t*)(void*)p)[1] = b;
        }
        for (; n > 0; n--, at += dx) *p++ = sky[at >> 16];
    }
}
// Striped, and the stripes go down. They stay level with the horizon
static void draw_sun(vec_t way, float size) {
    const vec_t c = seen(eye_at.x + way.x, eye_at.y + way.y, eye_at.z + way.z);
    if (c.z < 0.2f) return;
    const spot_t m = project(c, F);
    const float  r = size * F * v.k, to = 110.f / r;  // 256: 2.3 times its radius, for the colours
    const int    dx = (int)(eye[0][1] * to * 65536), run = (int)(tick / 3 % 26);
    uint16_t     now[256];  // 0: a gap
    for (int i = 0; i < 256; i++) now[i] = i > 96 && (i - 70 - run) % 26 < (i - 96) / 8 ? 0 : sun[i];
    for (int y = m.y - r < (float)v.y0 ? v.y0 : (int)(m.y - r); y < v.y1 && (float)y < m.y + r; y++) {
        const float d = (float)y + 0.5f - m.y, w = r * r - d * d;
        if (w <= 0) continue;
        const float h = sqrtf(w);
        int         a = (int)(m.x - h + 0.5f), b = (int)(m.x + h + 0.5f);
        if (a < v.x0) a = v.x0;
        if (b > v.x1) b = v.x1;
        int       at = (int)(((((float)a - m.x) * eye[0][1] + d * eye[1][1]) * to + 110) * 65536);
        uint16_t* p = v.px + y * SCREEN_W + a;
        int       x = a;
        for (; x + 1 < b; x += 2, p += 2, at += 2 * dx) {  // two at once: a colour is wider than that
            const uint16_t k = now[at >> 16 & 255];
            if (k != 0) p[0] = p[1] = k;
        }
        if (x < b && now[at >> 16 & 255] != 0) *p = now[at >> 16 & 255];
    }
}
#define STARS 110
static void draw_stars(float f, bool round) {
    for (int i = 0; i < STARS; i++) {
        const uint32_t h = hash(i, 77);
        const float    a = round ? (float)(h & 1023) * (PI / 512) : ((float)(h & 1023) - 512) / 400.f, up = 0.06f + (float)(h >> 10 & 255) / 255.f * 0.85f;
        const vec_t    p = seen(eye_at.x + sinf(a), eye_at.y - up, eye_at.z + cosf(a));
        if (p.z < 0.1f) continue;
        const spot_t s = project(p, f);
        const int    x = (int)s.x, y = (int)s.y;
        if (s.x < (float)v.x0 || s.y < (float)v.y0 || x >= v.x1 - 1 || y >= v.y1 - 1) continue;
        const int      twinkle = 12 + (int)((h >> 18) + tick / 4) % 13;
        const uint32_t ink = spread(h >> 24 & 1 ? 0xFFFF : 0xFD3A);
        uint16_t*      at = v.px + y * SCREEN_W + x;
        blend(at, ink, (uint32_t)twinkle);
        if ((h >> 25 & 7) == 0 && v.k > 0.8f) {
            blend(at + 1, ink, (uint32_t)twinkle), blend(at + SCREEN_W, ink, (uint32_t)twinkle), blend(at + SCREEN_W + 1, ink, (uint32_t)twinkle);
        }
    }
}

// ---- Confetti, as in the logo: it blows out from behind the board

#define PAPERS 56
static struct {
    vec_t    p, go;
    int      life;
    uint8_t  colour;
} paper[PAPERS];
static const uint32_t confetti[4] = {0xE8246E, 0x00A0D4, 0x6CC08C, 0xFCC549};

static void paper_new(vec_t p, vec_t go, int life) {
    static unsigned next;
    const unsigned  i = next++ % PAPERS;
    paper[i].p = p, paper[i].go = go, paper[i].life = life, paper[i].colour = (uint8_t)(rnd() >> 8 & 3);
}
static void papers_step(float fall) {
    for (int i = 0; i < PAPERS; i++) {
        if (paper[i].life <= 0) continue;
        paper[i].life--;
        paper[i].go.y += fall;
        paper[i].p.x += paper[i].go.x + 0.004f * sinf((float)(tick + (unsigned)i * 37) * 0.13f), paper[i].p.y += paper[i].go.y, paper[i].p.z += paper[i].go.z;
    }
}
static void draw_papers(float size) {  // they live in front of the camera, not in the world
    for (int i = 0; i < PAPERS; i++) {
        if (paper[i].life <= 0 || paper[i].p.z < 0.25f) continue;
        const spot_t m = project(paper[i].p, F);
        const float  s = size * F * v.k / paper[i].p.z, a = (float)(tick + (unsigned)i * 29) * 0.17f, w = s * cosf(a), h = s * 0.7f;
        const float  lean = (float)(i % 7 - 3) * 0.2f;
        const spot_t c[4] = {{m.x - w, m.y - h - lean * w}, {m.x + w, m.y - h + lean * w}, {m.x + w, m.y + h + lean * w}, {m.x - w, m.y + h - lean * w}};
        quad(c, rgb(mix(confetti[paper[i].colour], 0x180820, cosf(a) < 0 ? 0.35f : 0)));
    }
}

// ---- The two on their board

static uint16_t ink[128];  // for the letters of space_art.h
static struct {
    float x, y, s, c, n;  // where they are on the screen, how big, and how they lean
} team;
static float  duck;   // so deep he ducks; only in a ride
static spot_t mouth;  // hers, for her tongue

static void inks(uint32_t light, float part) {  // the light where they fly
    static const struct {
        char     k;
        uint32_t c;
    } all[] = {{'f', 0xD6CCC5}, {'s', 0xBAA998}, {'L', 0xEEE8E4}, {'o', 0x682684}, {'u', 0x34182F}, {'w', 0xF9F6FA}, {'y', 0xFCC549}, {'d', 0xDC9230}, {'p', 0xE8246E},
               {'q', 0xA01858}, {'l', 0xFF6CA4}, {'a', 0xA25B93}, {'t', 0xBFB38E}, {'v', 0x8F835F}, {'b', 0x00A0D4}, {'c', 0x00709C}};
    for (unsigned i = 0; i < sizeof(all) / sizeof(all[0]); i++) ink[(int)all[i].k] = hued(mix(all[i].c, light, all[i].k == 'o' ? part * 0.5f : part));
}
static spot_t on_team(float x, float y) {
    return (spot_t){team.x + team.s * (x * team.c - y * team.n), team.y + team.s * (x * team.n + y * team.c)};
}
// For which i is at + i * step from 0 to end? More or less: one too many does no harm
static void inside(int at, int step, int end, int* from, int* to) {
    if (step > -64 && step < 64) return;
    int a = (step > 0 ? -at : end - at) / step, b = (step > 0 ? end - at : -at) / step + 1;
    if (a > *from) *from = a;
    if (b < *to) *to = b;
}
// A drawing's letters, copied out of flash once: a picture reads them all over, and from flash that is slow
static const char* letters_of(const drawing_t* d) {
    static const drawing_t* from[12];
    static char*            to[12];
    for (int i = 0; i < 12; i++) {
        if (from[i] == d) return to[i];
        if (from[i] == NULL) {
            char* copy = plat_alloc((size_t)d->w * (size_t)d->h);
            if (copy == NULL) return d->letters;
            memcpy(copy, d->letters, (size_t)d->w * (size_t)d->h);
            from[i] = d, to[i] = copy;
            return copy;
        }
    }
    return d->letters;
}
// A drawing with its middle at (x, y) of the board, turned by so much more
PLAT_HOT static void put(const drawing_t* d, float x, float y, float turn, float size, bool mirror) {
    const spot_t m = on_team(x, y);
    const float  c0 = cosf(turn), n0 = sinf(turn), c = team.c * c0 - team.n * n0, n = team.n * c0 + team.c * n0, s = team.s * size / 2;
    if (s < 0.02f) return;
    const float left = (float)-d->x, right = (float)(d->w - d->x), top = (float)-d->y, end = (float)(d->h - d->y);
    float       x0 = 1e6f, x1 = -1e6f, y0 = 1e6f, y1 = -1e6f;
    for (int i = 0; i < 4; i++) {
        const float u = (i & 1 ? right : left) * (mirror ? -1 : 1), w = i & 2 ? end : top, px = m.x + s * (u * c - w * n), py = m.y + s * (u * n + w * c);
        if (px < x0) x0 = px;
        if (px > x1) x1 = px;
        if (py < y0) y0 = py;
        if (py > y1) y1 = py;
    }
    if (x1 <= (float)v.x0 || y1 <= (float)v.y0 || x0 >= (float)v.x1 || y0 >= (float)v.y1) return;
    const int   a = x0 < (float)v.x0 ? v.x0 : (int)x0, b = x1 >= (float)v.x1 ? v.x1 : (int)x1 + 1, e = y1 >= (float)v.y1 ? v.y1 : (int)y1 + 1;
    const int   du = (int)(c / s * 65536) * (mirror ? -1 : 1), dw = (int)(-n / s * 65536);
    const char* letters = letters_of(d);
    for (int j = y0 < (float)v.y0 ? v.y0 : (int)y0; j < e; j++) {
        const float px = (float)a + 0.5f - m.x, py = (float)j + 0.5f - m.y;
        int         u = (int)(((px * c + py * n) / s * (mirror ? -1 : 1) + (float)d->x) * 65536), w = (int)(((py * c - px * n) / s + (float)d->y) * 65536);
        int         from = 0, to = b - a;  // the part of the row that is in the drawing
        inside(u, du, d->w << 16, &from, &to), inside(w, dw, d->h << 16, &from, &to);
        uint16_t*   p = v.px + j * SCREEN_W + a + from;
        u += du * from, w += dw * from;
#define OUT(U, W) ((unsigned)((U) >> 16) >= (unsigned)d->w || (unsigned)((W) >> 16) >= (unsigned)d->h)
        while (from < to && OUT(u, w)) from++, p++, u += du, w += dw;
        while (from < to && OUT(u + (to - 1 - from) * du, w + (to - 1 - from) * dw)) to--;
        for (int i = from; i < to; i++, p++, u += du, w += dw) {
            const char k = letters[(w >> 16) * d->w + (u >> 16)];
            if (k != '.') *p = ink[(int)k];
        }
    }
}
// Something long and round that waves: her neck, the tails. x, y and how thick
typedef struct {
    float x, y, r;
} bead_t;
static void string_of(const bead_t* b, int n, char light, char dark) {
    spot_t p[24];
    for (int i = 0; i < n; i++) p[i] = on_team(b[i].x, b[i].y);
    for (int i = 0; i < n; i++) disc(p[i].x, p[i].y, (b[i].r + 1.3f) * team.s, ink['o']);
    for (int i = 0; i < n; i++) disc(p[i].x, p[i].y, b[i].r * team.s, ink[(int)dark]);
    for (int i = 0; i < n; i++) disc(p[i].x - b[i].r * 0.2f * team.s, p[i].y - b[i].r * 0.16f * team.s, b[i].r * 0.78f * team.s, ink[(int)light]);
}
static void stroke(float x0, float y0, float x1, float y1, char k) {
    const spot_t a = on_team(x0, y0), b = on_team(x1, y1), c = {a.x + 1, a.y}, d = {b.x + 1, b.y};
    line(a, b, ink[(int)k], 28);
    if (team.s > 0.9f) line(c, d, ink[(int)k], 18);
}
static float was_bank(int ago) {
    return old_bank[(tick - (unsigned)ago) & 63];
}
static void draw_team(float x, float y, float size, float lean) {
    team.x = v.cx + (x - SCREEN_W / 2) * v.k, team.y = v.cy + (y - SCREEN_H / 2) * v.k, team.s = size * v.k, team.c = cosf(lean), team.n = sinf(lean);
    if (team.s < 0.06f) return;
    const float now = (float)tick, hit = kick(), bob = hit * 2.2f, sway = (was_bank(0) - was_bank(10)) * 2;
    const int   turn = (int)(tick % 560);
    const bool  he = turn > 210 && turn < 330, she = turn > 250 && turn < 370;  // a look at each other
    // the jets under it
    for (int i = 0; i < 2; i++) {
        const float fx = i ? 38 : -38, jump = 1 + 0.25f * sinf(now * 1.9f + (float)i * 2);
        bead_t      b = {fx, 18, 0};
        for (int j = 0; j < 4; j++) {
            const spot_t p = on_team(b.x + (float)j * was_bank(j * 3) * -6, b.y + (float)j * 3.4f * jump);
            disc(p.x, p.y, (9.f - (float)j * 2) * (0.8f + hit * 0.5f) * team.s, rgb(mix(j == 0 ? 0x00A0D4 : 0x40D0F0, 0xFFFFFF, (float)j * 0.3f)));
        }
    }
    put(&board_art, 0, 0, 0, 1, false);
    // her tail sticks out behind, and waves
    bead_t s[20];
    for (int i = 0; i < 17; i++) {  // the beads come closer where it gets thin
        const float b = 1 - (float)i / 16, a = 1 - b * sqrtf(b), wave = sinf(now * 0.16f - a * 6) * 7 * a;
        s[i] = (bead_t){50 + 25 * a, 4 + was_bank((int)(a * 20)) * -26 * a - 20 * a * a + wave, 4.6f - 3.6f * a};
    }
    string_of(s, 17, 'y', 'd');
    for (int i = 1; i < 10; i += 2) stroke(s[i].x - 0.6f, s[i].y - 2, s[i].x + 0.6f, s[i].y + 2, 'o');
    // he holds out his arms, more on the side that goes up
    const float lift = 0.1f + 0.07f * sinf(now * 0.09f);
    put(&arm_art, -8, -38 + bob + duck, -lift + sway * 0.7f + lean * 0.5f, 1, false);
    put(&arm_art, -36, -38 + bob + duck, lift + sway * 0.7f + lean * 0.5f, 1, true);
    put(&back_art, -22, 5, -lean * 0.25f + sway * 0.1f, 1 - hit * 0.02f, false);
    // his tail: thick, with a point
    for (int i = 0; i < 18; i++) {
        const float b = 1 - (float)i / 17, a = 1 - b * sqrtf(b), wave = sinf(now * 0.11f - a * 4.4f) * 6 * a;
        s[i] = (bead_t){-23 - 37 * sinf(a * 1.7f) + was_bank((int)(a * 26)) * 20 * a, -3 + 9 * sinf(a * 2.6f) - 31 * a * a + wave, a < 0.55f ? 4 + 6.6f * a : 7.6f * (1 - a) / 0.45f + 0.6f};
    }
    string_of(s, 18, 'f', 's');
    for (int i = 2; i < 11; i += 2) stroke(s[i].x - 2, s[i].y - 2.4f, s[i].x - 4.4f, s[i].y + 1, 'o');
    put(he ? &look_art : &head_art, -22 + lean * 4, -38 + bob * 1.3f + duck, -lean * 0.55f + sway * 0.2f, 1, false);
    // she is coiled up next to him; her neck, and then her head
    put(&coil_art, 28, 10, 0, 1 + hit * 0.03f, false);
    const float nod = sinf(now * 0.07f) * 2;
    for (int i = 0; i < 9; i++) {
        const float a = (float)i / 8;
        s[i] = (bead_t){29 + sinf(a * PI) * 5 + a * a * (nod - was_bank(6) * 12), -13 - 27 * a + bob * a, 6.4f - 0.8f * a};
    }
    string_of(s, 9, 'y', 'd');
    const bead_t top = s[8];
    mouth            = on_team(top.x, top.y - 4);
    put(she ? &wink_art : &snek_art, top.x, top.y + 1, -lean * 0.5f - sway * 0.3f, 1, false);
    // her scarf: once around, and two ends in the wind
    for (int e = 1; e >= 0; e--) {
        spot_t up[11], down[11];
        for (int i = 0; i < 11; i++) {
            const float a = (float)i / 10, w = 2.6f + 1.8f * a, wave = sinf(now * 0.24f - (float)i * 0.62f + (float)e * 1.4f) * 6 * a;
            const float px = top.x + 4 + (e ? 27 : 33) * a, py = top.y + 5 + wave - (e ? 4 : 15) * a - was_bank(i * 2) * 22 * a;
            up[i] = on_team(px, py - w), down[i] = on_team(px + 1, py + w);
        }
        for (int i = 0; i < 10; i++) {
            const spot_t c[4] = {up[i], up[i + 1], down[i + 1], down[i]};
            quad(c, ink[sinf(now * 0.24f - (float)i * 0.62f + (float)e * 1.4f) > 0.2f ? 'c' : 'b']);
        }
        for (int i = 0; i < 10; i++) line(up[i], up[i + 1], ink['o'], 32), line(down[i], down[i + 1], ink['o'], 32);
        line(up[10], down[10], ink['o'], 32);
    }
    for (int i = 0; i < 7; i++) s[i] = (bead_t){top.x - 7.5f + (float)i * 2.5f, top.y + 4.4f + sinf((float)i * PI / 6) * 2, 2.8f};
    string_of(s, 7, 'b', 'c');
}

// ---- The first scene: a valley of neon, and the sun at its end

#define ROWS  17
#define COLS  12  // to each side; the outer ones are wider
#define SPREAD 0.088f
#define PACE  0.075f  // a frame
#define RISE  210     // so long before the hole the camera goes up
#define WHERE ((float)GRID_T * PACE + 1.5f)  // the hole
static float road(float z) {  // where the valley is
    const float tame = 1 - soft((z - WHERE + 22) / 16);  // straight to the hole
    return (2.6f * sinf(z * 0.13f) + 1.5f * sinf(z * 0.071f + 1)) * tame;
}
static float hill_new(int c, int row) {
    const int   far = c < 0 ? -c : c;
    if (far < 4) return 0;
    const float h = (float)(hash(c, row) & 255) / 255.f, big = (float)(hash(c >> 1, row >> 1) >> 8 & 255) / 255.f, w = (float)(far - 3);
    return (0.25f + 0.5f * h + 0.8f * big) * w * (0.34f + 0.035f * w);
}
static const float* hills(int row) {  // of a whole row, from -COLS on; they stay for as long as one sees them
    static float high[32][2 * COLS + 1];
    static int   of[32];  // 0: not made
    float*       h = high[row & 31];
    if (of[row & 31] != row + 1000) {
        for (int c = -COLS; c <= COLS; c++) h[c + COLS] = hill_new(c, row);
        of[row & 31] = row + 1000;
    }
    return h;
}
static float diving(void) {  // 0 to 1 at the end of the scene
    return clampf((float)(t - GRID_T) / DIVE_T, 0, 1);
}
typedef struct {
    spot_t s;
    float  z;
} knot_t;
#define CLOSE 0.12f  // nearer than this nothing is drawn
static knot_t knot_at(float x, float y, float z) {
    const vec_t p = seen(x, y, z);
    return (knot_t){p.z > CLOSE ? project(p, F) : (spot_t){0, 0}, p.z};
}

// The hole: first a funnel, then a tube as wide as the tunnel that it becomes
#define EDGE   4.6f
#define SPOKES 16
#define HOOPS  36
static float open_now(void) {
    return soft((float)(t - GRID_T + RISE + 60) / 130);
}
static void bar(spot_t a, spot_t b, float wide, uint16_t colour) {  // a thick line, or a soft one
    wide -= 1;  // a shape touches a pixel more
    if (wide < 0.8f) {
        line(a, b, colour, 30);
        return;
    }
    const float  dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy), s = len > 0.1f ? wide * 0.5f / len : 0;
    const spot_t c[4] = {{a.x - dy * s, a.y + dx * s}, {b.x - dy * s, b.y + dx * s}, {b.x + dy * s, b.y - dx * s}, {a.x + dy * s, a.y - dx * s}};
    quad(c, colour);
}
static void draw_hole(void) {
    const float open = open_now(), turn_c[2] = {cosf(2 * PI / SPOKES), sinf(2 * PI / SPOKES)}, hit = kick();
    if (open <= 0) return;
    knot_t      hoop[2][SPOKES];
    const float thick = soft((diving() - 0.62f) / 0.38f) * F * v.k;
    // from outside one does not see its end: the near wall is before it
    const float far_wall = WHERE + 1 - eye_at.z, sight = far_wall > 1 && eye_at.y < -0.5f ? 4 * (3.4f - eye_at.y) / far_wall : HOOPS;
    const int   last_hoop = sight < HOOPS - 13 ? 12 + (int)sight : HOOPS;
    for (int i = last_hoop; i >= 0; i--) {  // from the depth up
        const float a = clampf((float)i / 9, 0, 1), wide = EDGE + (1 - EDGE) * sqrtf(1 - (1 - a) * (1 - a)), r = EDGE + (wide - EDGE) * open;
        const float deep = (a * a * 3.4f + (i > 9 ? (float)(i - 9) * 0.8f : 0)) * open;
        knot_t *    low = hoop[~i & 1], *here = hoop[i & 1];
        float       c = 1, n = 0;
        for (int k = 0; k < SPOKES; k++) {
            here[k] = knot_at(road(WHERE) + r * n, deep, WHERE + r * c);
            const float was = c;
            c = c * turn_c[0] - n * turn_c[1], n = n * turn_c[0] + was * turn_c[1];
        }
        if (i == last_hoop) continue;
        const float    fog = clampf(1.15f - (here[0].z + here[SPOKES / 2].z) / 22, 0, 1), run = clampf(1 - fabsf(fmodf((float)i - (float)tick * 0.16f + 9000, 7) - 1) * 0.7f, 0, 1);
        const uint32_t neon = mix(mix(0xC848F0, 0x08030E, i == 0 ? 0.2f : 1 - fog), 0x50D8FF, run * fog * (0.5f + 0.5f * hit));
        unsigned shown = 0;
        for (int k = 0; k < SPOKES; k++) {
            const int     l = (k + 1) % SPOKES;
            const knot_t *p = &here[k], *q = &here[l], *e = &low[l], *d = &low[k];
            if (p->z <= CLOSE || q->z <= CLOSE || d->z <= CLOSE || e->z <= CLOSE) continue;
            // we see only its inside
            if ((q->s.x - p->s.x) * (d->s.y - p->s.y) - (q->s.y - p->s.y) * (d->s.x - p->s.x) + (d->s.x - e->s.x) * (q->s.y - e->s.y) - (d->s.y - e->s.y) * (q->s.x - e->s.x) < 0) continue;
            const spot_t w[4] = {p->s, q->s, e->s, d->s};
            quad(w, rgb(mix(0x08030E, mix(0x10061C, 0x3C1454, 0.5f + 0.5f * cosf((float)k * (2 * PI / SPOKES))), fog * fog)));
            shown |= 1u << k;
        }
        for (int k = 0; k < SPOKES; k++) {  // the lines over all of them: the lower hoop, what goes down, and the edge
            const int l = (k + 1) % SPOKES, last = (k + SPOKES - 1) % SPOKES;
            if (shown >> k & 1) {
                bar(low[k].s, low[l].s, thick * 0.036f / low[k].z, rgb(neon));
                if (i == 0) line(here[k].s, here[l].s, rgb(neon), 32);
                if (low[k].z < 2.5f && v.k > 0.8f) line((spot_t){low[k].s.x, low[k].s.y + 1}, (spot_t){low[l].s.x, low[l].s.y + 1}, rgb(neon), 20);
            }
            if ((shown >> k | shown >> last) & 1) {
                bar(here[k].s, low[k].s, thick * 0.025f / low[k].z, rgb(neon));
                if (here[k].z < 2.5f && v.k > 0.8f) line((spot_t){here[k].s.x + 1, here[k].s.y}, (spot_t){low[k].s.x + 1, low[k].s.y}, rgb(neon), 20);
            }
        }
    }
}
static void draw_mesh(void) {
    static knot_t knot[2][2 * COLS + 1];
    static bool   gone[2][2 * COLS + 1];  // over the hole
    const float   gloss = 0.4f * (1 - soft((float)(t - GRID_T + RISE + 60) / 90));  // the sun on the ground, until we go up
    const bool    dives = t > GRID_T - RISE - 70, under = eye_at.y > -0.1f;
    const int     behind = diving() > 0.28f ? 4 : 0,  // only when we look down
                   base = (int)floorf(eye_at.z) - behind, rows = ROWS + behind;
    const float   wave = beat() * 14, hit = kick();
    bool          hole = !dives, bumpy = true;  // drawn already; the row before was not flat
    if (under) {
        draw_hole();
        return;
    }
    for (int j = rows; j >= 0; j--) {
        const int   row = base + j;
        knot_t *    far = knot[j & 1], *near = knot[~j & 1];
        bool *      far_gone = gone[j & 1], *near_gone = gone[~j & 1];
        const float  z = (float)row, mid = road(z), level = (1 + hit * 0.12f) * soft((eye_at.z + ROWS - 0.5f - z) / 4);  // far away they rise out of the mist
        const float* high = hills(row);
        const bool   flat_row = !dives || z < WHERE - EDGE - 1.6f || z > WHERE + EDGE + 1.6f, flat_far = flat_row && !bumpy;
        bumpy = !flat_row;
        for (int c = -COLS; c <= COLS; c++) {
            if (c > -3 && c < 3 && !dives) continue;  // flat: nobody asks
            float x = mid + (float)c * (1 + (float)(c < 0 ? -c : c) * SPREAD), y = -high[c + COLS] * level, u = z;
            near_gone[c + COLS] = false;
            if (dives) {  // what is near the edge goes on the edge
                const float dx = x - road(WHERE), dz = z - WHERE, q = sqrtf(dx * dx + dz * dz);
                near_gone[c + COLS] = q < EDGE + 0.45f;
                if (near_gone[c + COLS] && q > 0.01f) x = road(WHERE) + dx * (EDGE - 0.14f) / q, u = WHERE + dz * (EDGE - 0.14f) / q;
                y *= soft((q - EDGE) / 6);
            }
            near[c + COLS] = knot_at(x, y, u);
        }
        if (j == rows) continue;
        if (!hole && z < WHERE - 1) draw_hole(), hole = true;
        const float away = clampf(1 - (float)(j - behind) / ROWS, 0, 1), fog = away * (2 - away), lit = clampf(1 - fabsf((float)j - wave) * 0.5f, 0, 1) * (0.4f + hit * 0.6f);
        const uint32_t neon = mix(mix(0xA83CA0, 0xE050FF, away), 0xFFC0E8, lit), earth = mix(0x5E2468, 0x0C0418, fog);
        const uint16_t shady = rgb(earth), sunny = rgb(mix(earth, 0xC03878, 0.06f + 0.16f * fog)), wet = rgb(mix(earth, 0xF86848, gloss * (1 - fog)));
        const int      part = (int)((7 + 25 * fog) * clampf((float)(rows - j) / 3, 0, 1));
        uint16_t       lines[COLS + 1];  // pink in the valley, and colder up the hills
        for (int c = 0; c <= COLS; c++) lines[c] = c < 4 ? rgb(neon) : c > 9 ? lines[9] : rgb(mix(neon, 0x30C8FF, (float)(c - 3) / 7));
        for (int i = 0; i < 2 * COLS; i++) {  // the outer ones first
            const int      c = i & 1 ? 2 * COLS - 1 - i / 2 : i / 2, out = i & 1 ? c + 1 : c;
            const uint16_t l = lines[COLS - i / 2];
            if (flat_far && c > COLS - 4 && c < COLS + 3) {  // the valley's floor: all of it at once
                if (c != COLS - 3) continue;
                const spot_t a = far[COLS - 3].s, b = far[COLS + 3].s, d = near[COLS + 3].s, e = near[COLS - 3].s, w[4] = {a, b, d, e};
                if (near[COLS - 3].z <= CLOSE || near[COLS + 3].z <= CLOSE) continue;
                // far away the lines across are closer than a pixel: only their colour is left
                const bool close = j > 14 && !dives;
                quad(w, close ? rgb(mix(mix(earth, 0xF86848, gloss * (1 - fog)), 0xC848C0, (float)part / 60)) : wet);
                if (!close) line(a, b, l, part);
                if (j < 2 && v.k > 0.8f) line((spot_t){a.x, a.y + 1}, (spot_t){b.x, b.y + 1}, l, part / 2);
                // its lines, by width: there is no depth between them
                for (int k = -3; k <= 3; k++) {
                    const float  f = 0.5f + (float)k * (1 + (float)(k < 0 ? -k : k) * SPREAD) / (6 * (1 + 3 * SPREAD));
                    const spot_t p = {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}, q = {e.x + (d.x - e.x) * f, e.y + (d.y - e.y) * f};
                    line(p, q, l, part);
                    if (j < 2 && v.k > 0.8f) line((spot_t){p.x + 1, p.y}, (spot_t){q.x + 1, q.y}, l, part / 2);
                }
                continue;
            }
            const knot_t *a = &far[c], *b = &far[c + 1], *d = &near[c + 1], *e = &near[c];
            if (a->z <= CLOSE || b->z <= CLOSE || d->z <= CLOSE || e->z <= CLOSE) continue;
            if (far_gone[c] && far_gone[c + 1] && near_gone[c] && near_gone[c + 1]) continue;
            const float l0 = (float)v.x0, r0 = (float)v.x1;
            if ((a->s.x < l0 && b->s.x < l0 && d->s.x < l0 && e->s.x < l0) || (a->s.x > r0 && b->s.x > r0 && d->s.x > r0 && e->s.x > r0)) continue;
            const spot_t q[4] = {a->s, b->s, d->s, e->s};
            quad(q, (c < COLS) == (e->s.y - d->s.y > 0) && (c < COLS - 4 || c > COLS + 3) ? sunny : shady);
            if (j - behind < 14) line(a->s, b->s, l, part);  // as on the valley's floor: further away they are one colour
            const knot_t *f = &far[out], *n = &near[out];
            line(f->s, n->s, l, part);
            if (j < 2 && v.k > 0.8f) line((spot_t){f->s.x + 1, f->s.y}, (spot_t){n->s.x + 1, n->s.y}, l, part / 2), line((spot_t){a->s.x, a->s.y + 1}, (spot_t){b->s.x, b->s.y + 1}, l, part / 2);
        }
    }
    if (!hole) draw_hole();
}
static void draw_grid(void) {
    hazy = 0;
    const float d = diving(), down = soft((d - 0.30f) / 0.42f);
    const float yaw = (road(along + 5) - road(along)) * 0.07f;
    vec_t       at = {road(along) + bank * -0.5f, -1.25f - 0.05f * sinf((float)tick * 0.05f), along};
    const float see = soft((float)(t - GRID_T + RISE) / 140) * 0.44f;  // there is something ahead
    if (t > GRID_T - RISE) {  // up, over the edge, and down
        const float from = (float)(GRID_T - RISE) * PACE, a = (float)(t - GRID_T + RISE) / (float)(DIVE_T + RISE), fall = clampf((a - 0.66f) / 0.34f, 0, 1);
        at.z = from + (WHERE - from) * soft(a * 1.22f), at.x = road(at.z);
        at.y = -1.25f - 2.9f * soft(a * 2.6f) + 2.9f * soft((a - 0.6f) * 3) + fall * fall * 14;
    }
    const ride_t* me = riding ? ride_now() : NULL;
    if (me != NULL) at.x += me->look_x, at.y += me->look_y;
    look(at, yaw * (1 - down), 0.06f + see * (1 - down) + down * (PI / 2 - 0.06f), bank * 0.75f + d * d * 1.2f);
    COST(C_BACK, draw_sky(F, at.y < -0.1f ? (int)(at.y * -256 / (ROWS - 3)) + 12 : 0); draw_stars(F, false); draw_sun((vec_t){0, -0.2f, 1}, 0.31f + kick() * 0.008f));
    COST(C_MESH, draw_mesh());
    const float away = soft((d - 0.3f) / 0.6f), air = clampf((float)(t - 290) / 64, 0, 1), jump = 4 * air * (1 - air);  // they go in before us; a jump, for fun
    if (me != NULL) {  // the same way in, from where they are
        spot3_t p;
        if (!space_spot(me->x, me->y, me->ahead, &p)) return;
        COST(C_FRIENDS, inks(0xE8246E, 0.06f); duck = me->duck;
             ride_draw(false);
             draw_team(p.x, p.y + 18 - 30 * sinf(clampf(d * 1.7f, 0, 1) * PI) - away * 70, me->size * (1 - away * 0.76f), me->tilt + d * d * 1.2f);
             duck = 0; ride_draw(true));
        return;
    }
    COST(C_FRIENDS, inks(0xE8246E, 0.06f);
         if (d < 0.3f) draw_papers(0.022f);
         draw_team(200 + bank * 46, 196 + 3 * sinf((float)tick * 0.07f) - 30 * sinf(clampf(d * 1.7f, 0, 1) * PI) - away * 70 - jump * 58, 1 - away * 0.76f, bank * 0.8f + d * d * 1.2f - 0.5f * sinf(air * 2 * PI) * (1 - air)));
}

// ---- The second: his own tunnel, from the bottom up

#define TEX_W    512  // all around; the floor is the middle of the world
#define TEX_H    256
#define PER_UNIT per_unit  // rows of the world for a depth as long as the tunnel's radius
#define LEAD     190  // rows below the world, where the grid turns into earth
#define FAR      11.5f
#define LEVELS   32
#define FULL     23   // a colour as it is; less is darker, more goes to the light outside
enum { P_SAND = 216, P_WATER = 224, P_WOOD = 228, P_FIRE = 232, P_LETTER = 236, P_NEON = 238, P_LINE = 239, P_DARK = 240, P_SKY = 241, P_HOLLOW = 242 };

static uint8_t (*tex)[TEX_W];
static uint16_t shade[LEVELS][256];
static uint8_t  seen_as[2 * LAYERS + 1][256];  // a grain's place in that, for each half of a layer
static int      tex_next;                      // the next row to fetch; they go up

static int half_of(int row) {  // as grains.c does it
    int l = 0;
    while (l < LAYERS - 1 && row >= layers[l + 1].top) l++;
    return row < GROUND + 9 ? 0 : 1 + 2 * l + (row >= (layers[l].top + layers[l + 1].top) / 2);
}
static int row_of(int half) {
    const int l = half == 0 ? 0 : (half - 1) / 2, top = layers[l].top, end = layers[l + 1].top;
    return half == 0 ? 0 : half & 1 ? top + 10 : end - 2;
}
// In 17 parts, one in a frame: all of it at once makes a picture late
static void shades_make(int part) {
    static uint32_t colour[256];
    static uint8_t  glows[256];  // of 255: so much of it is its own light
    if (part > 0) {
        for (int l = part * 2 - 2; l < part * 2; l++)
            for (int i = 0; i < 256; i++) {
                const float own_part = (float)glows[i] / 255, lit = (float)l / FULL, much = lit > 1 ? 1 : lit + (sqrtf(lit) - lit) * own_part;
                uint32_t    c = mix(0x08030E, colour[i], much);
                if (l > FULL) c = mix(colour[i], 0xFFF4C8, (float)(l - FULL) / (LEVELS - 1 - FULL));
                shade[l][i] = rgb(i == P_SKY ? 0xFFF4C8 : c);
            }
        return;
    }
    memset(glows, 0, sizeof(glows));
    for (int h = 2 * LAYERS; h >= 0; h--) {
        const uint16_t* look_up = grains_look(row_of(h));
        const int       n = h == 0 ? 0 : (h - 1) / 2, near = n + (h == 0 || h & 1 ? -1 : 1), other = near < 0 || near == LAYERS ? n : near;
        for (int g = 0; g < 256; g++) {
            const int k = g & 15, s = g >> 4, dirt = (s >> 3) == (n & 1) ? n : other;
            int       i = P_DARK, own_light = 0;
            switch (k) {
                case G_AIR: i = h == 0 ? P_SKY : P_HOLLOW + dirt; break;
                case G_DIRT: i = dirt * 24 + (s & 7); break;
                case G_STONE: i = n * 24 + 8 + (s >> 2), own_light = 60; break;
                case G_BONE: i = n * 24 + (s < 8 ? 12 + (s >> 1) : 8 + s), own_light = s > 3 ? 110 : 0; break;
                case G_SAND: i = P_SAND + (s >> 1); break;
                case G_WATER: i = P_WATER + (s >> 2), own_light = 100; break;
                case G_WOOD: i = P_WOOD + (s >> 2); break;
                case G_FIRE: i = P_FIRE + (s >> 2), own_light = 255; break;
                case G_LETTER: i = P_LETTER + (s >> 3), own_light = 160; break;
                case G_NEON: i = P_NEON, own_light = 255; break;
                default: break;
            }
            seen_as[h][g] = (uint8_t)i;
            colour[i] = un565(look_up[g]), glows[i] = (uint8_t)own_light;
        }
    }
    colour[P_SKY] = 0xFFF4C8, glows[P_SKY] = 255;
    colour[P_LINE] = 0xC848F0, glows[P_LINE] = 200;
    colour[P_DARK] = 0x240C38;
}
static void tex_row(int row) {  // any row, also below the world
    uint8_t* to = tex[row & (TEX_H - 1)];
    if (row >= WORLD_H) {  // the grid that we came from, then earth falls over it
        const int deep = (row - WORLD_H) * 2 / 3, cross = row % 20 < 1;
        for (int x = 0; x < TEX_W; x++) {
            const bool earth = (int)(hash(x >> 3, row >> 2) & 63) + (int)(hash(x, row) & 15) > deep;
            to[x] = earth ? (uint8_t)((LAYERS - 1) * 24 + (int)(hash(x >> 1, row) % 5)) : cross || (x & 31) < 2 ? P_LINE : P_DARK;
        }
        return;
    }
    if (row < 0) {
        memset(to, P_SKY, TEX_W);
        return;
    }
    const uint8_t *as = seen_as[half_of(row)], *from = grains_row(row);
    for (int x = 0; x < TEX_W; x++) to[x] = as[from[WORLD_W / 2 + (x < TEX_W / 2 ? x : x - TEX_W) * 3 / 4]];
}
static int row_here(void) {
    return WORLD_H + LEAD - (int)(along * PER_UNIT);
}
static void fetch(int here, int most) {  // what comes into sight
    const int last = here - (int)(FAR * PER_UNIT) - 6;
    while (tex_next >= last && most-- > 0) tex_row(tex_next--);
}
#define ALL ((float)(WORLD_H + LEAD - GROUND) / PER_UNIT)  // how long it is

static spot_t shaft(float z) {  // where its middle is
    const float tame = soft((z - 2) / 9) * (1 - soft((z - ALL + 11) / 9));
    return (spot_t){(2.3f * sinf(z * 0.37f) + 1.1f * sinf(z * 0.61f + 2)) * tame, (1.5f * sinf(z * 0.29f + 1) + 0.7f * sinf(z * 0.53f)) * tame};
}
static float around(float x, float y) {  // the angle from straight down, to the right, 0 to 1 all around
    const float ax = fabsf(x), ay = fabsf(y), big = ax > ay ? ax : ay, r = big > 0 ? (ax > ay ? ay : ax) / big : 0, q = r * r;
    float       a = r * (0.15915494f + q * (-0.05191f + q * (0.02527f - q * 0.00753f)));
    if (ax > ay) a = 0.25f - a;
    if (y < 0) a = 0.5f - a;
    return x < 0 ? 1 - a : a;
}

// Where a ray hits the wall: exact at every 8 x 8 pixels, and lines in between
#define BLOCKS_X (SCREEN_W / 8)
#define BLOCKS_Y (SCREEN_H / 8)
typedef struct {
    int   u, w, l;  // 16.16: around, along, light
} hit_t;
static hit_t   hit[2][BLOCKS_X + 1];                  // the corners above and below a row of blocks
static uint8_t wall[BLOCKS_Y + 1][BLOCKS_X + 1];      // how far it is there, in twentieths: what is behind a bend?
#define RINGS 17
static float  ring_z[RINGS], ring_x[RINGS], ring_y[RINGS];
static float  light;  // of the world outside, 0 to 1
static spot_t lens;   // how much the camera looks aside
static spot_t aside;  // and how far it is from the middle, the other way around
static spot_t middle; // of the tunnel, where we are
static float  rolled;

static void rings_make(void) {
    const spot_t here = shaft(along), next = shaft(along + 2.4f);
    const float  sx = (next.x - here.x) / 2.4f, sy = (next.y - here.y) / 2.4f;
    lens = (spot_t){sx, sy}, middle = here, aside = (spot_t){bank * 0.25f, 0.22f};
    if (riding) aside = (spot_t){-ride_now()->look_x, -ride_now()->look_y};
    for (int i = 0; i < RINGS; i++) {
        const float  z = (float)i * (0.36f + (float)i * 0.0218f);  // to 11.3
        const spot_t c = shaft(along + z);
        ring_z[i] = z, ring_x[i] = c.x - here.x - sx * z + aside.x, ring_y[i] = c.y - here.y - sy * z + aside.y;
    }
}
static inline int ray(hit_t* h, float dx, float dy, float wave, float hits) {
    float z = FAR, before = -1, x = 0, y = 0;
    for (int i = 1; i < RINGS; i++) {
        x = dx * ring_z[i] - ring_x[i], y = dy * ring_z[i] - ring_y[i];
        const float over = x * x + y * y - 1;
        if (over < 0) {
            before = over;
            continue;
        }
        // between this ring and the one before: twice a straight line through both
        const float lx = ring_x[i] - ring_x[i - 1], ly = ring_y[i] - ring_y[i - 1], lz = ring_z[i] - ring_z[i - 1];
        float       a = 0, b = 1, fa = i == 1 ? ring_x[0] * ring_x[0] + ring_y[0] * ring_y[0] - 1 : before, fb = over;
        for (int n = 0; n < 2; n++) {
            const float m = a + (b - a) * fa / (fa - fb);
            z = ring_z[i - 1] + lz * m, x = dx * z - ring_x[i - 1] - lx * m, y = dy * z - ring_y[i - 1] - ly * m;
            const float f = x * x + y * y - 1;
            if (f < 0) a = m, fa = f;
            else b = m, fb = f;
        }
        break;
    }
    const float off = 1 - z / FAR, fog = off < 0 ? 0 : off * (0.35f + 0.65f * off), w = (z - wave) * 1.6f, glow = w * w < 1 ? (1 - w * w) * hits * 4 * fog * (z < 2 ? z * 0.5f : 1) : 0;  // not next to us: that is a flash
    const float day = light * soft(z * 0.16f + light * 0.5f - 0.1f), l = fog * (float)FULL * 1.12f + glow;
    h->u = (int)(around(x, y) * (TEX_W * 65536.f));
    h->w = (int)(((float)(WORLD_H + LEAD) - (along + z) * PER_UNIT) * 65536);
    h->l = (int)(clampf(l + ((float)LEVELS - 1 - l) * fmaxf(day, hazy), 0.1f, LEVELS - 1.7f) * 65536);
    return (int)(z * 20);
}
#define SMALL(A) ((A) < 0x8000 && (A) > -0x8000)  // less than half a texel
static void blocks(int j, int bx0, int bx1, const uint8_t* texels, const uint16_t* colours) {  // a row of them
    for (int i = bx0; i < bx1; i++) {
        const hit_t *a = &hit[j & 1][i], *b = a + 1, *d = &hit[~j & 1][i], *e = d + 1;
        // the shorter way around, at each corner
#define NEAR_U(P) (a->u + ((int)((uint32_t)((P)->u - a->u) << 7) >> 7))
        const int bu = NEAR_U(b), du = NEAR_U(d), eu = NEAR_U(e);
        // at the block's left side, the steps to the right, and what a row adds to both
        int       u0 = a->u, w0 = a->w, l0 = a->l, su = (bu - a->u) >> 3, sw = (b->w - a->w) >> 3, sl = (b->l - a->l) >> 3;
        const int du0 = (du - a->u) >> 3, dw0 = (d->w - a->w) >> 3, dl0 = (d->l - a->l) >> 3, su1 = (eu - du) >> 3, sw1 = (e->w - d->w) >> 3;
        const int dsu = (su1 - su) >> 3, dsw = (sw1 - sw) >> 3, dsl = (((e->l - d->l) >> 3) - sl) >> 3;
        uint16_t* p = v.px + j * 8 * SCREEN_W + i * 8;
#define TEXEL(L, U, W) colours[((L) >> 8 & 0x1F00) | texels[((W) >> 7 & (TEX_H - 1) * TEX_W) | ((U) >> 16 & (TEX_W - 1))]]
        if (v.k != 1) {  // small, or not all of it
            for (int y = j * 8; y < j * 8 + 8; y++, p += SCREEN_W, u0 += du0, w0 += dw0, l0 += dl0, su += dsu, sw += dsw, sl += dsl)
                for (int x = 0; x < 8 && y >= v.y0 && y < v.y1; x++)
                    if (i * 8 + x >= v.x0 && i * 8 + x < v.x1) p[x] = TEXEL(l0 + sl * x + ((x ^ y) & 1 ? 0x8000 : 0), u0 + su * x, w0 + sw * x);
            continue;
        }
        // Two pixels share a texel: it flies past. And two rows, where it is as big as that
#define PAIR(N) TEXEL(N & 1 ? light1 : light0, u, w) * 0x10001u
        if (SMALL(du0) && SMALL(dw0) && SMALL(su) && SMALL(sw) && SMALL(su1) && SMALL(sw1)) {
            for (int y = 0; y < 4; y++, p += 2 * SCREEN_W, u0 += 2 * du0, w0 += 2 * dw0, l0 += 2 * dl0, su += 2 * dsu, sw += 2 * dsw, sl += 2 * dsl) {
                const int light0 = l0 + sl * 2 + (y & 1 ? 0x8000 : 0), light1 = l0 + sl * 5 + (y & 1 ? 0 : 0x8000), su2 = 2 * su, sw2 = 2 * sw;
                word_t *  to = (word_t*)(void*)p, *under = (word_t*)(void*)(p + SCREEN_W);
                int       u = u0, w = w0;
                to[0] = under[0] = PAIR(0), u += su2, w += sw2;
                to[1] = under[1] = PAIR(1), u += su2, w += sw2;
                to[2] = under[2] = PAIR(2), u += su2, w += sw2;
                to[3] = under[3] = PAIR(3);
            }
            continue;
        }
        for (int y = 0; y < 8; y++, p += SCREEN_W, u0 += du0, w0 += dw0, l0 += dl0, su += dsu, sw += dsw, sl += dsl) {
            const int light0 = l0 + sl * 2 + (y & 1 ? 0x8000 : 0), light1 = l0 + sl * 5 + (y & 1 ? 0 : 0x8000), su2 = 2 * su, sw2 = 2 * sw;
            word_t*   to = (word_t*)(void*)p;
            int       u = u0, w = w0;
            to[0] = PAIR(0), u += su2, w += sw2;
            to[1] = PAIR(1), u += su2, w += sw2;
            to[2] = PAIR(2), u += su2, w += sw2;
            to[3] = PAIR(3);
        }
    }
}
static void draw_tunnel(float roll) {
    const float c = cosf(roll), n = sinf(roll), s = 1 / (F * v.k * (1 - kick() * 0.05f)), wave = beat() * 11, hits = 0.35f + 0.65f * kick();
    rings_make();
    const int bx0 = v.x0 / 8, bx1 = (v.x1 + 7) / 8, by0 = v.y0 / 8, by1 = (v.y1 + 7) / 8;
    const uint8_t*  texels = tex[0];
    const uint16_t* colours = shade[0];
    for (int j = by0; j <= by1; j++) {
        for (int i = bx0; i <= bx1; i++) {
            const float x = ((float)i * 8 - v.cx) * s, y = ((float)j * 8 - v.cy) * s;
            wall[j][i] = (uint8_t)ray(&hit[j & 1][i], x * c + y * n, y * c - x * n, wave, hits);
        }
        if (j > by0) blocks(j - 1, bx0, bx1, texels, colours);
    }
}
// A year, as high as a house. From the depth's end to us: first its sides, then its face.
// Close to us it breaks into grains, and they make way
static void draw_year(int layer, float roll, bool before_us) {
    const float z = ((float)(WORLD_H + LEAD - layers[layer + 1].top) + 14) / PER_UNIT - along;
    if (z < 0.32f || z > 9 || (z < 1.35f) != before_us) return;
    const float    c = cosf(roll), n = sinf(roll), cell = 0.052f, burst = soft((1.75f - z) / 1.3f);
    const spot_t   here = shaft(along), there = shaft(along + z);
    const float    mx = there.x - here.x - lens.x * z + aside.x, high = there.y - here.y - lens.y * z + aside.y, my = high - (riding ? 0.6f : 0.44f);
    // which of its two colours: by its place as it was with 2023, which the faces were made for
    const int      odd  = (layer + (layers[layer].year < 2023)) & 1;
    const uint32_t face = mix(layers[layer].stain[odd], 0xFFF0D0, 0.35f), fog = 0x08030E;
    const float    far = clampf(z / 9, 0, 1);
    char           text[4];
    for (int i = 3, y = layers[layer].year; i >= 0; i--, y /= 10) text[i] = (char)('0' + y % 10);
    if (burst > 0) {
        const uint16_t lit = rgb(mix(face, 0xFFFFFF, kick() * 0.5f)), dim = rgb(mix(face, 0x682684, 0.6f));
        const float    s = F * v.k / z;
        for (int i = 0; i < 32 * 8; i++) {
            const int x = i & 31, y = i >> 5;
            if (!(term_bits(text[x >> 3])[x & 7] >> y & 1)) continue;
            const uint32_t h = hash(i, layer);
            const float    ox = ((float)x - 15.5f) * cell, oy = ((float)y - 3.5f) * cell - (riding ? 0.6f : 0.44f), far_out = 1 + burst * burst * (1.1f + (float)(h & 255) / 160);
            const float    turn = burst * ((float)(h >> 8 & 255) / 32 - 4), half = cell * (0.52f - 0.3f * burst), tc = cosf(turn) * half, tn = sinf(turn) * half;
            const float    px = mx + ox * far_out, py = high + oy * far_out + (far_out - 1) * 0.25f;
            spot_t         q[4];
            for (int k = 0; k < 4; k++) {
                const float a = k == 0 || k == 3 ? -1 : 1, b = k < 2 ? -1 : 1, bx = px + a * tc - b * tn, by = py + a * tn + b * tc;
                q[k] = (spot_t){v.cx + (bx * c - by * n) * s, v.cy + (by * c + bx * n) * s};
            }
            quad(q, (float)(h >> 16 & 255) < burst * 160 ? dim : lit);
        }
        return;
    }
    for (int pass = 0; pass < 4; pass++) {
        const float    d = z + 0.13f - (float)pass * 0.13f / 3, s = F * v.k / d;
        const uint16_t colour = rgb(mix(pass == 3 ? mix(face, 0xFFFFFF, kick() * 0.5f) : mix(mix(face, 0x682684, 0.75f), 0, 0.25f), fog, far * far * 0.9f));
        for (int i = 0; i < 4; i++) {
            const uint8_t* bits = term_bits(text[i]);
            for (int r = 0; r < 8; r++)
                for (int a = 0; a < 8; a++) {
                    if (!(bits[a] >> r & 1)) continue;
                    int b = a + 1;
                    while (b < 8 && bits[b] >> r & 1) b++;
                    const float x0 = mx + ((float)(i * 8 + a) - 16) * cell, x1 = mx + ((float)(i * 8 + b) - 16) * cell, y0 = my + ((float)r - 4) * cell, y1 = y0 + cell;
                    a = b;
                    const float  bx[4] = {x0, x1, x1, x0}, by[4] = {y0, y0, y1, y1};
                    spot_t       q[4];
                    for (int k = 0; k < 4; k++) q[k] = (spot_t){v.cx + (bx[k] * c - by[k] * n) * s, v.cy + (by[k] * c + bx[k] * n) * s};
                    // behind a bend?
                    const int gx = (int)(q[0].x + q[2].x) >> 4, gy = (int)(q[0].y + q[2].y) >> 4;
                    if (gx >= v.x0 / 8 && gy >= v.y0 / 8 && gx < (v.x1 + 7) / 8 && gy < (v.y1 + 7) / 8 && (float)wall[gy][gx] < z * 20 - 10) continue;
                    quad(q, colour);
                }
        }
    }
}
static void draw_motes(float roll) {  // grains that fly past: so fast is it
    const float c = cosf(roll), n = sinf(roll);
    for (int i = 0; i < 34; i++) {
        const uint32_t h = hash(i, 5);
        const float    z = 6 - fmodf(along * 1.5f + (float)(h & 1023) / 1024 * 6, 6) + 0.15f, a = (float)(h >> 10 & 1023) * (PI / 512), r = 0.45f + (float)(h >> 20 & 255) / 600;
        spot_t         p[2];
        for (int k = 0; k < 2; k++) {
            const float  d = z + (float)k * 0.22f;
            const spot_t here = shaft(along), there = shaft(along + d);
            const float  x = there.x - here.x - lens.x * d + cosf(a) * r, y = there.y - here.y - lens.y * d + 0.2f + sinf(a) * r, s = F * v.k / d;
            p[k] = (spot_t){v.cx + (x * c - y * n) * s, v.cy + (y * c + x * n) * s};
        }
        line(p[0], p[1], i % 5 == 0 ? 0xFE6A : 0xD5B2, (int)(18 * clampf((6 - z) / 3, 0, 1)));
    }
}
static float loop_now(void) {  // they ride up the wall, over the roof and down: the angle
    const float a = (float)(t - 330) / 115, b = (float)(t - 660) / 115;
    return 2 * PI * (a > 0 && a < 1 ? soft(a) : b > 0 && b < 1 ? -soft(b) : 0);
}
static void draw_shaft(void) {
    const float in = soft((float)t / 70), loop = riding ? 0 : loop_now(), roll = bank * (riding ? 0.3f : 0.9f) + (1 - in) * 1.2f - sinf(loop) * 0.35f;  // as they fell in
    light = soft((along - ALL + 13) / 13);
    haze = 0xFFF4C8, hazy = clampf((along - ALL + 1.6f) / 1.5f, 0, 1);
    COST(C_TUNNEL, draw_tunnel(roll));
    COST(C_YEARS, if (!riding) draw_motes(roll); for (int l = 0; l < LAYERS; l++) draw_year(l, roll, false));
    const float   out = soft((along - ALL + 3) / 3);
    const layer_t* l = &layers[(half_of(row_here() < WORLD_H ? row_here() : WORLD_H - 1) + 1) / 2 > 0 ? (half_of(row_here() < WORLD_H ? row_here() : WORLD_H - 1) - 1) / 2 : 0];
    COST(C_FRIENDS, inks(mix(l->dirt[0], 0xFFF4C8, light), 0.2f + light * 0.15f);
         if (riding) {
             const ride_t* me = ride_now();
             spot3_t       p  = {200, 120, 1, 1, 0};
             rolled = roll, duck = me->duck;
             space_spot(me->x, me->y, me->ahead, &p);
             ride_draw(false);
             draw_team(p.x, p.y + 16 - out * 30 - (1 - in) * 50, me->size * (1 - 0.45f * out) * (0.3f + 0.7f * in), me->tilt + (1 - in) * 1.2f);
             duck = 0;
             ride_draw(true);
         } else {
         if (t > 60) draw_papers(0.022f);
         draw_team(200 + bank * 74 - sinf(loop) * 104, 200 + 4 * sinf((float)tick * 0.06f) - fabsf(bank) * 26 - out * 60 - (1 - in) * 74 - (1 - cosf(loop)) * 78,
                   0.94f - 0.5f * out - 0.7f * (1 - in) - 0.1f * (1 - cosf(loop)), bank * 1.15f + (1 - in) * 1.2f + loop);
         });
    COST(C_YEARS, for (int i = 0; i < LAYERS; i++) draw_year(i, roll, true));
}

// ---- For ride.c: where things are, and what it draws with

bool space_spot(float x, float y, float ahead, spot3_t* to) {
    if (scene == GRID) {
        const vec_t p = seen(road(along + ahead) + x, y, along + ahead);
        if (p.z < 0.3f) return false;
        const spot_t s = project(p, F);
        *to = (spot3_t){s.x, s.y, F * v.k / p.z, eye[0][0], eye[1][0]};
        return true;
    }
    if (ahead < 0.3f) return false;
    const spot_t there = shaft(along + ahead);
    const float  c = cosf(rolled), n = sinf(rolled), s = F * v.k / ahead;
    x += there.x - middle.x - lens.x * ahead + aside.x, y += there.y - middle.y - lens.y * ahead + aside.y;
    *to = (spot3_t){v.cx + (x * c - y * n) * s, v.cy + (y * c + x * n) * s, s, c, n};
    const int gx = (int)to->x >> 3, gy = (int)to->y >> 3;  // behind a bend?
    return !(to->x >= 0 && to->y >= 0 && gx < BLOCKS_X && gy < BLOCKS_Y && (float)wall[gy][gx] < ahead * 20 - 12);
}
int space_layer(float z) {
    const int row = WORLD_H + LEAD - (int)(z * PER_UNIT), half = half_of(row < 0 ? 0 : row >= WORLD_H ? WORLD_H - 1 : row);
    return half == 0 ? 0 : (half - 1) / 2;
}
void space_mouth(float* x, float* y) {
    *x = mouth.x, *y = mouth.y;
}
void space_quad(const float xy[8], uint32_t colour) {
    const spot_t c[4] = {{xy[0], xy[1]}, {xy[2], xy[3]}, {xy[4], xy[5]}, {xy[6], xy[7]}};
    quad(c, rgb(colour));
}
void space_disc(float x, float y, float r, uint32_t colour) {
    disc(x, y, r, rgb(colour));
}
void space_box(int x0, int y0, int x1, int y1, uint32_t colour) {
    for (int y = y0 < v.y0 ? v.y0 : y0; y < (y1 > v.y1 ? v.y1 : y1); y++) span(y, x0, x1, rgb(colour));
}
uint32_t space_mix(uint32_t a, uint32_t b, float part) {
    return mix(a, b, part);
}
float space_kick(void) {
    return kick();
}
void space_confetti(float x, float y, int n) {  // from a place of the screen
    for (int i = 0; i < n; i++) paper_new((vec_t){(x - 200) * 1.5f / F, (y - 120) * 1.5f / F, 1.5f}, (vec_t){(unit() - 0.5f) * 0.03f, (unit() - 0.65f) * 0.03f, -0.006f}, 36);
}
void space_papers(void) {
    draw_papers(0.02f);
}

// ---- The third: the hotel. Its drawing is flat; this gives each line a depth

// How far each grain is comes from the real building (tools/hotel_depth.py): Hotel Zuiderduin, whose
// rounded corner the drawing shows. Its block is the body; the drawing has more than the block: those get their own
enum { H_WALL, H_SIGN, H_STAR, H_DOOR, H_BALL, H_TREE, H_FENCE, H_BACK, H_ROOF, H_KINDS };
// The rest of the hotel is drawn as the drawing is: its edges, and finer things that only show near.
// Rails and the front edges of balconies (ledges) stand out from the wall; seams are the joints of panels
enum { W_EDGE = H_KINDS, W_FLOOR, W_PANE, W_BRICK, W_SLAB, W_BAY, W_RAIL, W_LEDGE, W_SEAM };
// What a wall looks like, from photos (tools/hotel_depth.py, hotel_wall_look): rows of windows; galleries
// with posts in front (the rooms on the dunes and on the courtyard); balconies, one floor this way and the
// next that way (the rooms by the street); tall narrow windows in brick (beside the entrance); panels (the halls)
enum { LOOK_WINDOWS, LOOK_GALLERY, LOOK_BALCONIES, LOOK_SLITS, LOOK_PANELS };
typedef struct {
    int16_t x0, y0, z0, x1, y1, z1;  // pixels of the drawing, from the middle of the block; y goes down, z to the front
    uint8_t kind, luck;
    int8_t  nx, nz;  // a wall: which way it looks, out of 127
} stick_t;
#define STICKS 6000
#define MIDDLE HOTEL_MIDDLE
#define FLOOR  196  // the row of the drawing where the ground is
#define FRONT  HOTEL_FRONT
#define LENS   430.f  // a long lens: from so far a pixel of the drawing is a pixel at the front
#define PANELS 48
#define FLY    700.f  // how much further away it is while we fly around it
#define WIDE_AWAY 2.8f  // and half way: so far, for all of the hotel
#define WIDE_UP   0.1f  // and so much higher
#define WIDE_AT   1.5f  // when: most where a to this power is a half, so from the side
#define GRID_N    15  // the ground: lines to each side of its middle; every other one goes while we are far
#define NEAR_PX   16.f  // and they go when they are so many pixels apart, near
#define FINE_T    540  // the windows of the rest of the hotel are gone by then: we come back
static stick_t* stick;
static int      sticks;
typedef struct {
    float x0, z0, x1, z1, top0, top1, nx, nz, turn;  // a piece of its walls: where, how high its roof is, which way it looks
} panel_t;
static panel_t panel[PANELS];
static int     panels;
static float   mid_x, mid_z, mid_top;  // the middle of its roof
#define ROOFS 256
static int16_t roof[ROOFS];  // which sticks are on its roof (and the balls): only the faces let us see them
static int     roofs;
// The rest of the hotel: blocks of sticks after the entrance's, which only the flight shows
#define WING_CORNERS (int)(sizeof hotel_wing / sizeof hotel_wing[0])
typedef struct {
    float x, z, top, nx, nz, turn;  // a corner, and the wall from it to the next: which way it looks
} wing_t;
static wing_t wing[WING_CORNERS];
static uint8_t* wall_of;  // of each stick of the rest of the hotel: the corner its wall starts at, from wing_from on
static int      wall_now;
static int    wing_from, wing_to[HOTEL_WINGS];  // its sticks
static float  all_x, all_z, all_r;  // the middle of all of it, and how far it reaches
static float  wing_x[HOTEL_WINGS], wing_z[HOTEL_WINGS];  // the middle of each block
#define METRE 16.3f  // pixels a metre at the front corner (tools/hotel_depth.py says so)

// The drawing is what one eye saw: a thing at depth z goes where that eye saw it, so as wide as it was there
static void placed(float x, float y, float z, float* to_x, float* to_y) {
    const float k = (LENS + FRONT - z) / LENS;
    *to_x = (x - MIDDLE) * k, *to_y = (y - HOTEL_HORIZON) * k + HOTEL_HORIZON - FLOOR;
}
static float ground_z(float row) {  // the ground that the drawing has on this row: how far to the front
    return FRONT + HOTEL_FOCAL - HOTEL_FOCAL * HOTEL_EYE / (row - HOTEL_HORIZON);
}
static void stick_new(float x0, float y0, float z0, float x1, float y1, float z1, int kind) {
    if (sticks >= STICKS) return;
    stick_t s = {(int16_t)x0, (int16_t)y0, (int16_t)z0, (int16_t)x1, (int16_t)y1, (int16_t)z1, (uint8_t)kind, (uint8_t)(hash((int)x0 * 3 + (int)z0, (int)y0) & 255), 0, 0};
    float   best = 1e9f;
    for (int i = 0; i < panels && (kind == H_WALL || kind == H_BACK); i++) {  // it looks the way of the nearest wall
        const panel_t* p = &panel[i];
        const float    x = (x0 + x1) / 2 - p->x0, z = (z0 + z1) / 2 - p->z0, dx = p->x1 - p->x0, dz = p->z1 - p->z0;
        const float    along = clampf((x * dx + z * dz) / (dx * dx + dz * dz), 0, 1), ox = x - along * dx, oz = z - along * dz;
        if (ox * ox + oz * oz < best) best = ox * ox + oz * oz, s.nx = (int8_t)(p->nx * 127), s.nz = (int8_t)(p->nz * 127);
    }
    stick[sticks++] = s;
}
static int depth(int x, int y, float* z) {  // what is there in the drawing, and how far to the front
    int n = hotel_z_row[y];
    for (int i = 0; i < x >> 3; i++) n += __builtin_popcount(hotel[y][i]);
    *z = hotel_z[n + __builtin_popcount(hotel[y][x >> 3] & ((1u << (x & 7)) - 1))];
    const float rim = hotel_rim[x];  // the canopy over it
    if (y < 20 && x > 190) return *z = rim - 14, H_STAR;
    if (y < 53 && x > 104 && x < 290 && y < 47 + (x < 125 || x > 270 ? 6 : 0)) return *z = rim - 8, H_SIGN;
    if (y > 198 && (x < 100 || x > 290)) return *z = ground_z(231), H_BALL;  // on the ground where they stand
    if (y > 186 && x < 72 && y < 208) return *z = ground_z(206), H_BALL;
    if (y > 186 && x > 100 && x < 290) return H_DOOR;  // the step: on the ground
    if (y > 126 && x > 138 && x < 258) {
        const float w = (float)(x - 198) / 60;
        *z += x > 166 && x < 220 && y > 142 ? -10 : 46 * sqrtf(clampf(1 - w * w, 0, 1));  // round, and what one sees through it
        return H_DOOR;
    }
    if (x > 334 && y > 120 && !(x < 345 && y < 130)) return *z = rim - 60 - (float)(hash(x / 14, y / 12) & 63), H_TREE;
    return x < 33 ? H_FENCE : H_WALL;
}
static bool drawn(const uint8_t* left, int x, int y) {
    return x >= 0 && y >= 0 && x < HOTEL_W && y < HOTEL_H && left[y * HOTEL_W + x];
}
// The drawing is grains; here they become sticks, as long as they are straight
static void sticks_of(uint8_t* left) {
    for (int at = 0; at < HOTEL_W * HOTEL_H; at++) {
        int x = at % HOTEL_W, y = at / HOTEL_W;
        if (!left[at]) continue;
        left[at] = 0;
        for (bool more = true; more;) {  // one after the other, along the line
            const int x0 = x, y0 = y;
            float     z0, z1;
            const int kind = depth(x, y, &z0);
            int       px[32], py[32], n = 0;
            more = false;
            for (; n < 31; n++) {
                int   best = -1;
                float good = -9;
                for (int d = 0; d < 9; d++) {
                    const int ax = d % 3 - 1, ay = d / 3 - 1;
                    float     z;
                    if (d == 4 || !drawn(left, x + ax, y + ay) || depth(x + ax, y + ay, &z) != kind || fabsf(z - z0) > 24) continue;
                    const float tx = (float)(x + ax - x0), ty = (float)(y + ay - y0), len = sqrtf(tx * tx + ty * ty);
                    float       off = 0;  // how far the corners so far are from this line
                    for (int i = 0; i < n; i++) off = fmaxf(off, fabsf((float)(px[i] - x0) * ty - (float)(py[i] - y0) * tx) / len);
                    if (off > 0.8f || (n > 0 && (float)(x - x0) * (float)ax + (float)(y - y0) * (float)ay < 0) || fabsf(tx) > 14) continue;
                    if (-off - (ax != 0 && ay != 0) * 0.1f > good) good = -off - (ax != 0 && ay != 0) * 0.1f, best = d;
                }
                if (best < 0) break;
                x += best % 3 - 1, y += best / 3 - 1;
                px[n] = x, py[n] = y, left[y * HOTEL_W + x] = 0, more = true;
            }
            if (n == 0 && (x0 != at % HOTEL_W || y0 != at / HOTEL_W)) break;  // only the end of the one before
            depth(x, y, &z1);
            float ax, ay, bx, by;
            placed((float)x0, (float)y0, z0, &ax, &ay), placed((float)x, (float)y, z1, &bx, &by);
            stick_new(ax, ay, z0, bx, by, z1, kind);
        }
    }
}
// Each is a block with a flat roof, drawn as the drawing is: yellow lines on the dark. The roof's edge
// twice, as the canopy's; floors with a band of windows each, the posts between them; bricks on a
// wall too narrow for windows. Finer things only show near (wing_lines)
static void wing_new(float x0, float y0, float z0, float x1, float y1, float z1, int kind, float nx, float nz) {
    const int n = sticks;
    stick_new(x0, y0, z0, x1, y1, z1, H_ROOF);
    if (sticks > n) stick[n].kind = (uint8_t)kind, stick[n].nx = (int8_t)(nx * 127), stick[n].nz = (int8_t)(nz * 127), wall_of[n - wing_from] = (uint8_t)wall_now;
}
static float metre_at(float z) {  // across or up, at this depth: as the drawing's eye saw it, put through placed()
    const float front = HOTEL_FOCAL / METRE, ahead = front + (FRONT - z) / METRE;  // metres from that eye
    return METRE * front * (LENS + FRONT - z) / (ahead * LENS);
}
// A wall, to put lines on it in metres: along it (0 to 1), up from the ground and out of it
typedef struct {
    const wing_t *a, *b;
    float         dx, dz, ox, oz, high;  // along it; a metre out of it; how high
} wall_t;
static void wall_line(const wall_t* w, float s0, float h0, float o0, float s1, float h1, float o1, int kind) {
    const wing_t *a = w->a, *b = w->b;
    wing_new(a->x + w->dx * s0 + w->ox * o0, (a->top + (b->top - a->top) * s0) * h0 / w->high, a->z + w->dz * s0 + w->oz * o0,
             a->x + w->dx * s1 + w->ox * o1, (a->top + (b->top - a->top) * s1) * h1 / w->high, a->z + w->dz * s1 + w->oz * o1, kind, a->nx, a->nz);
}
// A balcony or a gallery from S0 to S1 on the floor at H metres: the front of its floor, its rail and the rail's ends
static void balcony(const wall_t* w, float s0, float s1, float h, float deep) {
    wall_line(w, s0, h, deep, s1, h, deep, W_LEDGE);
    wall_line(w, s0, h + 1, deep, s1, h + 1, deep, W_RAIL);
    wall_line(w, s0, h + 1, 0, s0, h + 1, deep, W_RAIL), wall_line(w, s1, h + 1, 0, s1, h + 1, deep, W_RAIL);
}
// The walls that the photos show other than with rows of windows. Base: where the wall begins, in metres
// (on the ground or on a lower roof); plain: how many floors at the top have no galleries
static void looks_new(const wall_t* w, int look, int plain, float long_m, float base) {
    const float high = w->high;
    if (look == LOOK_PANELS) {  // the halls: panels from the ground up, and a band under the roof's edge
        const int n = (int)(long_m / 1.5f + 0.5f);
        for (int i = 1; i < n; i++) wall_line(w, (float)i / (float)n, base, 0, (float)i / (float)n, high - 1.2f, 0, W_SEAM);
        wall_line(w, 0, high - 1.2f, 0, 1, high - 1.2f, 0, W_LEDGE);
        return;
    }
    if (look == LOOK_SLITS) {  // brick, as the drawing's wall beside the entrance: a pair of tall narrow windows in each bay
        const int   bays = (int)fmaxf(1, long_m / 4.5f + 0.5f);
        const float lo = base + 1, hi = high - 1.4f, e[4] = {-0.95f, -0.45f, 0.45f, 0.95f};  // metres from the middle of the bay
        for (int i = 0; i < bays && lo < hi; i++)
            for (int k = 0; k < 4; k++) {
                const float s = ((float)i + 0.5f) / (float)bays + e[k] / long_m;
                wall_line(w, s, lo, 0, s, hi, 0, k == 0 || k == 3 ? W_BAY : W_PANE);
            }
        return;
    }
    // Rooms: a floor of glass on the ground, then floors of rooms 3.6 m wide with galleries or balconies, and
    // plain floors at the top
    const int   floors = (int)fmaxf(1, (high - 0.6f) / 3 + 0.5f), bays = (int)fmaxf(1, long_m / 3.6f + 0.5f), last = floors - 1 - plain;
    const float storey = (high - 0.6f) / (float)floors, deep = 1.5f;  // a gallery is so deep
    float       lo = 2 * high, hi = 0;  // the windows: from the lowest to the highest
    for (int f = 0; f < floors; f++) {
        const float at = (float)f * storey, sill = f ? at + 0.28f * storey : at + 0.1f, head = at + 0.84f * storey;
        if (sill < base) continue;  // it stands on a lower roof here
        wall_line(w, 0, head, 0, 1, head, 0, W_FLOOR);
        lo = fminf(lo, sill), hi = fmaxf(hi, head);
        if (f == 0) continue;
        if (f > last) {  // plain: a row of windows
            wall_line(w, 0, sill, 0, 1, sill, 0, W_FLOOR), wall_line(w, 0, at, 0, 1, at, 0, W_SLAB);
            continue;
        }
        if (look == LOOK_GALLERY) {
            balcony(w, 0.01f, 0.99f, at, deep);
            continue;
        }
        wall_line(w, 0, at, 0, 1, at, 0, W_SLAB);  // between the balconies, two rooms wide, half of that further on the next floor
        for (float i = (float)(f & 1) * 1.5f; i + 2 <= (float)bays; i += 3) balcony(w, (i + 0.1f) / (float)bays, (i + 1.9f) / (float)bays, at, 1.2f);
    }
    if (lo >= hi) return;
    const float top = (float)last * storey + 1;  // the posts of the galleries: from the ground to the highest rail
    for (int i = 0; i <= bays; i++) {
        const float s = fminf(fmaxf((float)i / (float)bays, 0.01f), 0.99f);
        if (look == LOOK_GALLERY && last >= 1 && top > base) wall_line(w, s, base, deep, s, top, deep, W_BAY);
        else if (i > 0 && i < bays) wall_line(w, s, lo, 0, s, hi, 0, W_BAY);
        if (i < bays) wall_line(w, ((float)i + 0.4f) / (float)bays, lo, 0, ((float)i + 0.4f) / (float)bays, hi, 0, W_PANE);  // a door and a window
    }
}
static void wings_make(void) {
    float lo_x = 1e9f, hi_x = -1e9f, lo_z = 1e9f, hi_z = -1e9f;
    for (int w = 0, from = 0; w < HOTEL_WINGS; from = hotel_wing_end[w++]) {
        const int n = hotel_wing_end[w] - from;
        wing_t*   c = wing + from;
        float     turn = 0;
        wing_x[w] = wing_z[w] = 0;
        for (int k = 0; k < n; k++) {
            const float* h = hotel_wing[from + k];
            c[k].z = h[2];
            placed(h[0], h[1], h[2], &c[k].x, &c[k].top);
            lo_x = fminf(lo_x, c[k].x), hi_x = fmaxf(hi_x, c[k].x), lo_z = fminf(lo_z, c[k].z), hi_z = fmaxf(hi_z, c[k].z);
        }
        for (int k = 0; k < n; k++) turn += c[k].x * c[(k + 1) % n].z - c[(k + 1) % n].x * c[k].z, wing_x[w] += c[k].x / (float)n, wing_z[w] += c[k].z / (float)n;
        for (int k = 0; k < n; k++) {
            wing_t *a = &c[k], *b = &c[(k + 1) % n];
            wall_now = from + k;
            const float dx = b->x - a->x, dz = b->z - a->z, len = sqrtf(dx * dx + dz * dz), on = hotel_wing[from + k][3];
            a->nx = (turn > 0 ? dz : -dz) / len, a->nz = (turn > 0 ? -dx : dx) / len, a->turn = atan2f(a->nz, a->nx);
            wing_new(a->x, a->top, a->z, b->x, b->top, b->z, W_EDGE, 0, 0);  // the roof's edge: from every side; the depth says where it is hidden
            if (on < 0) continue;  // a higher roof hides this wall
            // in metres: how long, how high, and its rim as the canopy's, a double line
            const float m = (metre_at(a->z) + metre_at(b->z)) / 2, mx = dx / m, mz = dz / METRE, long_m = sqrtf(mx * mx + mz * mz), high = -(a->top + b->top) / 2 / m;
            const float rim = 1 - 0.5f / high;
#define ALONG(Q0, Q1, KIND) wing_new(a->x, a->top * (Q0), a->z, b->x, b->top * (Q1), b->z, KIND, a->nx, a->nz)
#define UP(S, Q0, Q1, KIND) wing_new(a->x + dx * (S), (a->top + (b->top - a->top) * (S)) * (Q0), a->z + dz * (S), a->x + dx * (S), (a->top + (b->top - a->top) * (S)) * (Q1), a->z + dz * (S), KIND, a->nx, a->nz)
            ALONG(rim, rim, W_EDGE);
            UP(0, on, 1, W_EDGE);  // its corner
            const int look = hotel_wall_look[from + k] & 15, plain = hotel_wall_look[from + k] >> 4;
            if (look != LOOK_WINDOWS && long_m >= 4.5f) {
                const float  nmx = (turn > 0 ? mz : -mz) / long_m, nmz = (turn > 0 ? -mx : mx) / long_m;  // out of the wall, in metres
                const wall_t wl = {a, b, dx, dz, nmx * m, nmz * METRE, high};
                looks_new(&wl, look, plain, long_m, high * on);
                continue;
            }
            if (long_m < 4.5f) {  // too narrow for windows: bricks, as on the drawing's blank wall
                for (float h = high * on + 0.6f; h < high - 0.7f; h += 0.6f) ALONG(h / high, h / high, W_BRICK);
                continue;
            }
            // floors of some 3 m, a band of windows on each, with mullions; the same everywhere, from the ground up
            const int   floors = (int)fmaxf(1, (high - 0.6f) / 3 + 0.5f), bays = (int)fmaxf(1, long_m / 3.4f + 0.5f);
            const float storey = (high - 0.6f) / (float)floors;
            float       lo = 2, hi = 0;  // the windows: from the lowest sill to the highest head
            for (int f = 0; f < floors; f++) {
                const float sill = ((float)f + 0.28f) * storey / high, head = ((float)f + 0.84f) * storey / high;
                if (sill < on) continue;  // it stands on a lower roof here
                ALONG(sill, sill, W_FLOOR), ALONG(head, head, W_FLOOR);
                if (f > 0) ALONG((float)f * storey / high, (float)f * storey / high, W_SLAB);
                lo = fminf(lo, sill), hi = fmaxf(hi, head);
            }
            for (int i = 0; i < bays && lo < hi; i++)
                for (int k = 0; k < 3; k++) UP(((float)i + 0.2f + 0.3f * (float)k) / (float)bays, lo, hi, k ? W_PANE : W_BAY);  // one a window from afar
#undef ALONG
#undef UP
        }
        wing_to[w] = sticks;
    }
    for (int i = 0; i < panels; i++)  // and the entrance
        lo_x = fminf(lo_x, panel[i].x0), hi_x = fmaxf(hi_x, panel[i].x0), lo_z = fminf(lo_z, panel[i].z0), hi_z = fmaxf(hi_z, panel[i].z0);
    all_x = (lo_x + hi_x) / 2, all_z = (lo_z + hi_z) / 2, all_r = sqrtf((hi_x - lo_x) * (hi_x - lo_x) + (hi_z - lo_z) * (hi_z - lo_z)) / 2;
}
static void hotel_make(void) {
    // the block: its corners, and its walls in pieces
    float corner[HOTEL_CORNERS][3];  // x, z, the roof
    mid_x = mid_z = mid_top = 0;
    for (int i = 0; i < HOTEL_CORNERS; i++) {
        const float* c = hotel_corner[i];
        corner[i][1] = c[2];
        placed(c[0], c[1], c[2], &corner[i][0], &corner[i][2]);
        mid_x += corner[i][0] / HOTEL_CORNERS, mid_z += c[2] / HOTEL_CORNERS, mid_top += corner[i][2] / HOTEL_CORNERS;
    }
    panels = 0;
    for (int i = 0; i < HOTEL_CORNERS; i++) {
        const float *a = corner[i], *b = corner[(i + 1) % HOTEL_CORNERS];
        const float  dx = b[0] - a[0], dz = b[1] - a[1], len = sqrtf(dx * dx + dz * dz);
        float        nx = dz / len, nz = -dx / len;
        if (nx * (a[0] - mid_x) + nz * (a[1] - mid_z) < 0) nx = -nx, nz = -nz;  // out
        const int n = (int)(len / 56) + 1;
        for (int k = 0; k < n && panels < PANELS; k++) {
            const float s = (float)k / (float)n, e = (float)(k + 1) / (float)n;
            panel[panels++] = (panel_t){a[0] + dx * s, a[1] + dz * s, a[0] + dx * e, a[1] + dz * e, a[2] + (b[2] - a[2]) * s, a[2] + (b[2] - a[2]) * e, nx, nz, atan2f(nz, nx)};
        }
    }
    uint8_t* left = tex[0];  // borrowed: it is big enough, and nobody flies yet
    for (int y = 0; y < HOTEL_H; y++)
        for (int x = 0; x < HOTEL_W; x++) left[y * HOTEL_W + x] = hotel[y][x >> 3] >> (x & 7) & 1;
    sticks_of(left);
    // the roof, which nobody sees from the street: flat, in rings and spokes
    for (int i = 0; i < HOTEL_CORNERS; i++) {
        const float *a = corner[i], *b = corner[(i + 1) % HOTEL_CORNERS];
        for (int r = 1; r <= 4; r++) {
            const float s = (float)r / 4, t = (float)(r - 1) / 4;
            stick_new(mid_x + (a[0] - mid_x) * s, mid_top + (a[2] - mid_top) * s, mid_z + (a[1] - mid_z) * s, mid_x + (b[0] - mid_x) * s, mid_top + (b[2] - mid_top) * s, mid_z + (b[1] - mid_z) * s, H_ROOF);
            stick_new(mid_x + (a[0] - mid_x) * t, mid_top + (a[2] - mid_top) * t, mid_z + (a[1] - mid_z) * t, mid_x + (a[0] - mid_x) * s, mid_top + (a[2] - mid_top) * s, mid_z + (a[1] - mid_z) * s, H_ROOF);
        }
    }
    // and its other sides, which the drawing does not have: posts and floors
    static const float level[5] = {0, 0.05f, 0.29f, 0.49f, 0.63f};  // of the height
    for (int i = 0; i < panels; i++) {
        const panel_t* p = &panel[i];
        if ((0 - p->x0) * p->nx + (LENS + FRONT - p->z0) * p->nz > 0) continue;  // the drawing has it
        stick_new(p->x0, p->top0, p->z0, p->x0, 0, p->z0, H_BACK);
        for (int k = 0; k < 5; k++) stick_new(p->x0, p->top0 * level[k], p->z0, p->x1, p->top1 * level[k], p->z1, H_BACK);
        stick_new(p->x0, p->top0, p->z0, p->x1, p->top1, p->z1, H_BACK);
    }
    static const int16_t ball[4][3] = {{39, 198, 9}, {62, 193, 6}, {78, 216, 14}, {312, 218, 15}};  // in the drawing
    for (int b = 0; b < 4; b++) {  // a circle becomes a ball with two more of them
        const float z = ground_z((float)(ball[b][1] + ball[b][2])), r = (float)ball[b][2] * (LENS + FRONT - z) / LENS;
        float       x, y;
        placed(ball[b][0], ball[b][1], z, &x, &y);
        for (int i = 0; i < 14; i++) {
            const float a = (float)i * (PI / 7), c = (float)(i + 1) * (PI / 7);
            stick_new(x, y + r * sinf(a), z + r * cosf(a), x, y + r * sinf(c), z + r * cosf(c), H_ROOF);
            stick_new(x + r * cosf(a), y, z + r * sinf(a), x + r * cosf(c), y, z + r * sinf(c), H_ROOF);
        }
    }
    wing_from = sticks;  // and after it, the rest of the hotel
    roofs = 0;
    for (int i = 0; i < wing_from && roofs < ROOFS; i++)
        if (stick[i].kind == H_ROOF) roof[roofs++] = (int16_t)i;
    wings_make();
}
// The faces of the hotel are solid. Each square of 2 by 2 pixels keeps how near they are: 1/d, a
// bit more than 15 bits of it, and in the lowest bit whether it is the entrance's. A face draws
// where it is not further than what is there, a line where nothing is nearer. One buffer for all
// the hotel: its blocks stand in each other, and their own corners hide their own walls. The far
// ones are drawn first, so that a near face's edge does not leave a square of it unpainted
#define ZNEAR 150.f              // nearer than that is as near (1/d: 32767)
#define ZK    (32767.f * ZNEAR)  // 1/d, in what the buffer keeps
#define ZW    (SCREEN_W / 2)
#define ZH    (SCREEN_H / 2)
static uint16_t* zrow[ZH];       // its rows, ZW each: 48 KB, of the picture's own kind (its own RAM is better left to the code)
static struct {
    float a, b, c, lo, hi;  // a face: 1/d = a x + b y + c on the screen, and no more or less than at its corners; c: its far side in a square
    int   tag;              // 1: the entrance
    bool  look;             // only look, as a line does: a window on a wall
} zf;
static struct {
    bool  on;       // lines look at the buffer
    int   own;      // 1: the entrance's, which is drawn and not quite on its faces
    float a, b;     // 1/d at the two ends
    int   through;  // 0 to 32: so much of a line is seen where a face is nearer; as we come to rest
} zl;
static inline bool zsees(int x, int y, int iz) {  // nothing nearer there; a line's own face lets it through
    const int f = zrow[y >> 1][x >> 1];
    return iz + (iz >> (f & zl.own ? 4 : 6)) >= f >> 1;
}
// A row of a face. All its pixels in a square have one 1/d: of the face's far side in it. So a line
// on the face is not behind it, and the two rows of a square agree
PLAT_HOT static void span_z(int y, int a, int b, uint16_t colour) {
    if (a < v.x0) a = v.x0;
    if (b > v.x1) b = v.x1;
    if (b <= a) return;
    const int   zy = y >> 1, c0 = a >> 1, c1 = (b - 1) >> 1;
    const float i0 = clampf(zf.a * (float)(c0 * 2 + 1) + zf.b * (float)(zy * 2 + 1) + zf.c, zf.lo, zf.hi), i1 = clampf(i0 + zf.a * (float)(2 * (c1 - c0)), zf.lo, zf.hi);
    int         iz = (int)(i0 * 65536.f);
    const int   step = c1 > c0 ? (int)((i1 - i0) * 65536.f / (float)(c1 - c0)) : 0;
    uint16_t*   p = v.px + y * SCREEN_W;
    if (zf.look) {
        for (int c = c0; c <= c1; c++, iz += step)
            if (zsees(c * 2, y, iz >> 16))
                for (int x = c * 2 < a ? a : c * 2, e = c * 2 + 2 > b ? b : c * 2 + 2; x < e; x++) p[x] = colour;
        return;
    }
    uint16_t* z = zrow[zy];
    int run = -1;  // where the squares that it paints begin
    for (int c = c0; c <= c1; c++, iz += step) {
        const unsigned d = ((unsigned)iz >> 15 & ~1u) | (unsigned)zf.tag;
        if (d + (d >> 6) < z[c]) {  // nearer is there; as near: two faces meet in this square
            if (run >= 0) span(y, run, c * 2, colour), run = -1;
            continue;
        }
        if (d > z[c]) z[c] = (uint16_t)d;
        if (run < 0) run = c * 2 < a ? a : c * 2;
    }
    if (run >= 0) span(y, run, b, colour);
}
static float zline_at(float part) {
    return zl.a + (zl.b - zl.a) * part;
}
static bool zline(int x, int y, int iz) {
    return zsees(x, y, iz);
}
static float per[601];  // 65536 / n
PLAT_HOT static void thin(int x0, int y0, int x1, int y1, uint16_t colour) {  // a line without soft edges
    int       dx = x1 - x0, dy = y1 - y0;
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
    if (n > 600 || (x0 < v.x0 && x1 < v.x0) || (x0 >= v.x1 && x1 >= v.x1) || (y0 < v.y0 && y1 < v.y0) || (y0 >= v.y1 && y1 >= v.y1)) return;
    const bool all = x0 >= v.x0 && x1 >= v.x0 && x0 < v.x1 && x1 < v.x1 && y0 >= v.y0 && y1 >= v.y0 && y0 < v.y1 && y1 < v.y1;
    int        x = x0 * 65536 + 32768, y = y0 * 65536 + 32768;
    if (zl.on) {  // the hotel's: many short lines, so without dividing
        const float by = n > 0 ? per[n] : 0;
        int         iz = (int)(zl.a * 65536.f);
        const int   step = (int)((zl.b - zl.a) * by);
        dx = (int)((float)dx * by), dy = (int)((float)dy * by);
        if (zl.through > 0) {  // the faces go: what is behind them comes, as they get dark
            const uint32_t k = (uint32_t)zl.through;
            const uint16_t ghost = (uint16_t)(((colour & 0xF81Fu) * k >> 5 & 0xF81Fu) | ((colour & 0x07E0u) * k >> 5 & 0x07E0u));
            for (int i = 0; i <= n; i++, x += dx, y += dy, iz += step)
                if (all || (x >> 16 >= v.x0 && x >> 16 < v.x1 && y >> 16 >= v.y0 && y >> 16 < v.y1)) v.px[(y >> 16) * SCREEN_W + (x >> 16)] = zsees(x >> 16, y >> 16, iz >> 16) ? colour : ghost;
            return;
        }
        for (int i = 0; i <= n; i++, x += dx, y += dy, iz += step)
            if ((all || (x >> 16 >= v.x0 && x >> 16 < v.x1 && y >> 16 >= v.y0 && y >> 16 < v.y1)) && zsees(x >> 16, y >> 16, iz >> 16)) v.px[(y >> 16) * SCREEN_W + (x >> 16)] = colour;
        return;
    }
    if (n > 0) dx = dx * 65536 / n, dy = dy * 65536 / n;
    for (int i = 0; i <= n; i++, x += dx, y += dy)
        if (all || (x >> 16 >= v.x0 && x >> 16 < v.x1 && y >> 16 >= v.y0 && y >> 16 < v.y1)) v.px[(y >> 16) * SCREEN_W + (x >> 16)] = colour;
}
// Where the camera is, and how it looks
typedef struct {
    float ox, oz, cy, sy, cp, sp, mid_y, away, sc_x, sc_y, eye_x, eye_z, eye_y, r, yaw;
    int   lit;
} cam_t;
static spot_t cam_toz(const cam_t* c, float x, float y, float z, float* iz) {  // both, with one division
    const float x_ = (x - c->ox) * c->cy + (z - c->oz) * c->sy, z_ = (x - c->ox) * c->sy - (z - c->oz) * c->cy, y_ = y - c->mid_y;
    const float d_ = c->away + z_ * c->cp + y_ * c->sp;
    float       s_;
    if (d_ >= ZNEAR) {
        const float one = 1 / d_;
        s_ = LENS * v.k * one, *iz = ZK * one;
    } else s_ = LENS * v.k / (d_ < 30 ? 30 : d_), *iz = ZK / ZNEAR;
    return (spot_t){c->sc_x + x_ * s_, c->sc_y + (y_ * c->cp - z_ * c->sp) * s_};
}
// A face of four corners, or three with the last one twice: flat, so 1/d is flat on the screen too
PLAT_HOT static void face(const cam_t* c, const float p[4][3], uint16_t colour, int tag) {
    spot_t s[4];
    float  iz[4];
    for (int k = 0; k < 4; k++) s[k] = cam_toz(c, p[k][0], p[k][1], p[k][2], &iz[k]);
    static const uint8_t three[4][3] = {{0, 1, 2}, {0, 2, 3}, {0, 1, 3}, {1, 2, 3}};
    float best = 0;
    for (int t = 0; t < 4; t++) {  // the biggest of its triangles says how it lies
        const int   i = three[t][0], j = three[t][1], k = three[t][2];
        const float ux = s[j].x - s[i].x, uy = s[j].y - s[i].y, wx = s[k].x - s[i].x, wy = s[k].y - s[i].y, det = ux * wy - wx * uy;
        if (fabsf(det) <= fabsf(best)) continue;
        const float du = iz[j] - iz[i], dw = iz[k] - iz[i];
        best = det, zf.a = (du * wy - dw * uy) / det, zf.b = (ux * dw - wx * du) / det, zf.c = iz[i] - zf.a * s[i].x - zf.b * s[i].y;
    }
    if (fabsf(best) < 0.01f) return;  // edge on: nothing to see
    zf.c -= fabsf(zf.a) + fabsf(zf.b);  // the far side of a square of 2 by 2 around a point
    zf.lo = fminf(fminf(iz[0], iz[1]), fminf(iz[2], iz[3])), zf.hi = fmaxf(fmaxf(iz[0], iz[1]), fmaxf(iz[2], iz[3])), zf.tag = tag;
    zquad = true;
    quad(s, colour);
    zquad = false;
}
static void stick_to(const cam_t* c, const stick_t* p, int own, spot_t* a, spot_t* b) {  // and how near, for the line that thin() draws next
    *a = cam_toz(c, (float)p->x0, (float)p->y0, (float)p->z0, &zl.a), *b = cam_toz(c, (float)p->x1, (float)p->y1, (float)p->z1, &zl.b), zl.own = own;
}
// A block of the rest of the hotel: the walls that look at us, then its roof if we are over it (its floor if we are under the ground)
static void wing_faces(const cam_t* c, int w) {
    const int from = w ? hotel_wing_end[w - 1] : 0, to = hotel_wing_end[w];
    for (int k = from; k < to; k++) {
        const wing_t *a = &wing[k], *b = &wing[k + 1 < to ? k + 1 : from];
        const float   on = hotel_wing[k][3];
        if (on < 0 || (c->eye_x - a->x) * a->nx + (c->eye_z - a->z) * a->nz < 0) continue;  // hidden, or it looks away
        const float q[4][3] = {{a->x, a->top, a->z}, {b->x, b->top, b->z}, {b->x, b->top * on, b->z}, {a->x, a->top * on, a->z}};
        face(c, q, hued(mix(mix(0x080608, 0x1A161A, 0.5f + 0.5f * cosf(a->turn * 2 + c->yaw)), 0, c->r)), 0);
    }
    float     p[4][3];
    for (int i = w ? hotel_wing_tri_end[w - 1] : 0; i < hotel_wing_tri_end[w]; i++) {
        const wing_t *a = &wing[from + hotel_wing_tri[i][0]], *b = &wing[from + hotel_wing_tri[i][1]], *e = &wing[from + hotel_wing_tri[i][2]];
        const float   ux = b->x - a->x, uy = b->top - a->top, uz = b->z - a->z, wx = e->x - a->x, wy = e->top - a->top, wz = e->z - a->z;
        float         nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx;
        if (ny > 0) nx = -nx, ny = -ny, nz = -nz;  // up: y goes down
        const bool over = (c->eye_x - a->x) * nx + (c->eye_y - a->top) * ny + (c->eye_z - a->z) * nz > 0, under = c->eye_y > 0;
        for (int k = 0; k < 3; k++) {
            const wing_t* q = &wing[from + hotel_wing_tri[i][k]];
            p[k][0] = q->x, p[k][1] = over ? q->top : 0, p[k][2] = q->z;
        }
        p[3][0] = p[2][0], p[3][1] = p[2][1], p[3][2] = p[2][2];
        if (over || under) face(c, p, hued(mix(under && !over ? 0x060406 : w & 1 ? 0x100C10 : 0x141014, 0, c->r)), 0);  // dark, as the drawing's night
    }
}
// and its lines, where nothing nearer is: the finer they are, the nearer we must be to see them. Fine:
// how much of the windows there is (sills, heads, panes); without them the floors and bays are left. They
// are not there near either: so many lines would be too many for a picture
PLAT_HOT static void wing_lines(const cam_t* c, int w, const uint16_t shade[8][4], uint16_t dim, float fine) {
    static const float apart[9] = {0, 1.3f, 1, 0.6f, 3, 3.4f, 1, 3, 1.5f};  // metres to the next one: edges, floors, panes, bricks; from afar floors and bays; rails, ledges, seams
    const float least = options & SPACE_SPARSE ? 4.f : 2.5f;  // pixels to the next line, at least
    // How near each wall is, at its middle: all of a wall's windows come and go together, not some of them
    const int from = w ? hotel_wing_end[w - 1] : 0, to = hotel_wing_end[w];
    float     near[WING_CORNERS];
    for (int k = from; k < to; k++) {
        const wing_t *a = &wing[k], *b = &wing[k + 1 < to ? k + 1 : from];
        cam_toz(c, (a->x + b->x) / 2, (a->top + b->top) / 4, (a->z + b->z) / 2, &near[k]);
    }
    for (int i = w ? wing_to[w - 1] : wing_from; i < wing_to[w]; i++) {
        const stick_t* p = &stick[i];
        const float facing = (c->eye_x - (float)p->x0) * (float)p->nx + (c->eye_z - (float)p->z0) * (float)p->nz;
        if (facing < 0) continue;  // it looks away
        const int order = (p->luck << 1) + 120;
        if (order > c->lit && ((unsigned)p->luck + tick) % 23 != 0) continue;  // not yet: only a shimmer
        const bool fine_one = p->kind == W_FLOOR || p->kind == W_PANE || p->kind == W_RAIL;  // a window's or a rail's: only near, and not on the way back
        if (fine <= 0 && fine_one) continue;
        spot_t a = cam_toz(c, (float)p->x0, (float)p->y0, (float)p->z0, &zl.a), b;
        int    level = 7;
        if (p->kind != W_EDGE) {  // pixels a metre there: 1/d says how far it is; then how far to the next one
            const float iz = near[wall_of[i - wing_from]];
            float       ppm = (METRE * 0.9f * LENS / ZK) * v.k * iz;
            if (p->kind == W_PANE || p->kind == W_BAY || p->kind == W_SEAM) ppm *= fminf(1, facing * iz / (127 * ZK));  // side by side: closer as we see the wall more from the side
            const float px = apart[p->kind - W_EDGE] * ppm, fade = clampf((px - least) / 3.5f, 0, 1) * (fine_one ? fine * clampf((NEAR_PX - px) / 6, 0, 1) : 1);
            const float px_floor = apart[W_FLOOR - W_EDGE] * ppm, floors = clampf((px_floor - least) / 3.5f, 0, 1) * fine * clampf((NEAR_PX - px_floor) / 6, 0, 1);
            const float seen = p->kind == W_SLAB ? fade - floors : fade;  // from afar, and near, where the windows are not
            if (seen <= 0) continue;
            level = (int)(seen * 5.99f);  // and never as bright as the edges
        }
        b = cam_toz(c, (float)p->x1, (float)p->y1, (float)p->z1, &zl.b), zl.own = 0;
        thin((int)a.x, (int)a.y, (int)b.x, (int)b.y, order > c->lit ? dim : shade[level][p->luck & 3]);
    }
}
#define TO(X, Y, Z, S)                                                                         \
    do {                                                                                       \
        const float x_ = ((X)-ox) * cy + ((Z)-oz) * sy, z_ = ((X)-ox) * sy - ((Z)-oz) * cy;     \
        const float y_ = (Y)-mid_y;                                                            \
        const float d_ = away + z_ * cp + y_ * sp, s_ = LENS * v.k / (d_ < 30 ? 30 : d_);       \
        S = (spot_t){sc_x + x_ * s_, sc_y + (y_ * cp - z_ * sp) * s_};                          \
    } while (0)
// The drawing and its other sides: what is on the far side of its middle first, for at rest there are no faces
PLAT_HOT static void entrance_lines(const cam_t* c, const uint16_t colour[H_KINDS][4], float hit, bool solid) {
    const float ox = c->ox, oz = c->oz, cy = c->cy, sy = c->sy, cp = c->cp, sp = c->sp, mid_y = c->mid_y, away = c->away, sc_x = c->sc_x, sc_y = c->sc_y;
    const float r = c->r, eye_x = c->eye_x, eye_z = c->eye_z;
    const int   lit = c->lit;
    // the drawing's sticks go one after the other along its lines: where one ends, the next begins
    int16_t     end_x = INT16_MIN, end_y = 0, end_z = 0;
    spot_t      end_s = {0, 0};
    float       end_iz = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < wing_from; i++) {
            const stick_t* p = &stick[i];
            if (p->kind == H_ROOF || (p->kind == H_BACK && r > 0.97f)) continue;
            if (p->kind == H_WALL || p->kind == H_BACK) {
                if (pass == 0) continue;  // the other side: not to be seen
                if ((eye_x - (float)p->x0) * (float)p->nx + (eye_z - (float)p->z0) * (float)p->nz < (p->kind == H_WALL ? -r * 4 * 127 * away : 0)) continue;
            } else {
                const bool before_it = p->kind == H_SIGN || p->kind == H_STAR || (p->kind == H_BALL && cy > 0) || r > 0.6f || (float)p->x0 * sy - (float)p->z0 * cy < 0;
                if (before_it != (pass == 1)) continue;
            }
            const int order = p->kind == H_SIGN || p->kind == H_STAR ? 60 + (p->x0 + 100) * 3 / 2 : (p->luck << 1) + (p->kind == H_BACK ? 120 : 0);
            if (order > lit && ((unsigned)p->luck + tick) % 23 != 0) continue;  // not yet: only a shimmer
            spot_t     a, b;
            const bool joins = p->x0 == end_x && p->y0 == end_y && p->z0 == end_z;
            if (solid) {
                if (joins) a = end_s, zl.a = end_iz;
                else a = cam_toz(c, (float)p->x0, (float)p->y0, (float)p->z0, &zl.a);
                b = cam_toz(c, (float)p->x1, (float)p->y1, (float)p->z1, &zl.b), zl.own = 1, end_iz = zl.b;
            } else {
                if (joins) a = end_s;
                else TO((float)p->x0, (float)p->y0, (float)p->z0, a);
                TO((float)p->x1, (float)p->y1, (float)p->z1, b);
            }
            end_x = p->x1, end_y = p->y1, end_z = p->z1, end_s = b;
            const uint16_t ink = order > lit ? hued(0x9C4C98) : colour[p->kind][p->luck & 3];
            const int      x0 = (int)a.x, y0 = (int)a.y;
            if (r == 0 && v.k > 0.8f && (p->kind == H_SIGN || p->kind == H_STAR) && !(options & SPACE_NO_GLOW)) {  // it shines
                const int part = 8 + (int)(hit * 12);
                zlines = zl.on;
                line((spot_t){a.x + 1, a.y + 1}, (spot_t){b.x + 1, b.y + 1}, p->kind == H_SIGN ? 0xFC60 : 0xF98F, part);
                line((spot_t){a.x - 1, a.y - 1}, (spot_t){b.x - 1, b.y - 1}, p->kind == H_SIGN ? 0xFC60 : 0xF98F, part);
                zlines = false;
            }
            thin(x0, y0, (int)b.x, (int)b.y, ink);
            if (r > 0 || v.k < 0.8f || (p->luck & 3) != 1 || p->kind >= H_TREE) continue;
            // it burns: neon goes up from it, as far as it is
            static const uint16_t flame[4] = {0xF6DF, 0xD39F, 0x915B, 0x48CE};  // purple: the human, 2026-12-22
            const int age = (int)((tick + p->luck * 7u + (unsigned)p->x0) % 40), fy = y0 - age, fx = x0 + (int)((tick >> 2) * (p->luck | 1u) >> 3 & 3) - 1;
            if (order > lit || fy <= v.y0 || fx <= v.x0 || fx >= v.x1 || fy >= v.y1 - 1) continue;
            if (zl.on && !(x0 >= v.x0 && x0 < v.x1 && y0 >= v.y0 && y0 < v.y1 && zsees(x0, y0, (int)zl.a))) continue;  // from where we see it
            uint16_t* f = v.px + fy * SCREEN_W + fx;
            if (!zl.on || zsees(fx, fy, (int)zl.a)) f[0] = flame[age / 10];
            if (age < 24 && (!zl.on || zsees(fx, fy + 1, (int)zl.a))) f[SCREEN_W] = flame[age / 10];
        }
}
static float rest(void) {
    return clampf((float)(t - HOTEL_T + REST_T) / (float)(REST_T - 30), 0, 1);
}
static void draw_hotel(void) {
    const float r = soft(rest()), T = (float)(HOTEL_T - REST_T), a = soft((float)t / T * 0.96f + 0.02f), up = soft((float)t / 90);
    // once around, and it ends where the drawing was made
    // and on the way, from high and far, all of the hotel at once
    const float side = sinf(PI * powf(a, WIDE_AT)), wide = r < 0.97f ? (1 - r) * fminf(1, 1.6f * side * side) : 0, ox = all_x * wide, oz = all_z * wide;
    const float yaw = 2 * PI * a + (1 - r) * 0.06f * sinf((float)t * 0.02f), pitch = (1 - r) * (0.06f + (0.3f + WIDE_UP * wide) * sinf(a * PI) * sinf(a * PI) + (1 - up) * -0.25f);
    const float away = LENS + FRONT * r + (1 - r) * (FLY + 190 - 60 * cosf(a * 4 * PI) - 260 * (1 - up)) + wide * (all_r * WIDE_AWAY - FLY), hit = kick();
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    const float mid_y = -(1 - r) * 78 + r * (HOTEL_HORIZON - FLOOR), sc_y = v.cy + (5 + HOTEL_HORIZON - 120) * r * v.k + (1 - r) * 22 * v.k - wide * 36 * v.k, sc_x = v.cx + (float)(8 + MIDDLE - 200) * r * v.k;
    haze = r > 0 ? 0 : 0xFFF4C8, hazy = r > 0 ? r : clampf(1 - (float)t / 40, 0, 1);
    COST(C_BACK, look((vec_t){0, 0, 0}, -yaw, pitch - 0.02f, 0); v.cy = v.cy + 40 * v.k; draw_sky(F * 1.6f, 0); if (hazy < 0.5f) draw_stars(F * 1.6f, true); v.cy = v.cy - 40 * v.k);
    COST(C_MESH,  // the ground, as it was in the valley
         for (int i = -GRID_N; i <= GRID_N && r < 1; i++) {  // round all of the hotel
             if ((options & SPACE_HALF_GRID) && (i & 1)) continue;
             const float far = all_r * 2.2f, g = (float)i * far / GRID_N, e = sqrtf(fmaxf(0, far * far - g * g));
             for (int k = 0; k < 2; k++) {
                 spot_t p; spot_t q;
                 if (k) TO(all_x + g, 4, all_z - e, p); else TO(all_x - e, 4, all_z + g, p);
                 if (k) TO(all_x + g, 4, all_z + e, q); else TO(all_x + e, 4, all_z + g, q);
                 line(p, q, hued(mix(0x8C3CA8, 0xFF9CD8, hit * 0.6f)), (int)(22 * (1 - r) * (i & 1 ? clampf(1 - 2 * wide, 0, 1) : 1)));
             }
         });
#ifdef SPACE_TIMER
    const double began = cost_now();
#endif
    // its lights: one letter after the other, then the walls
    uint16_t colour[H_KINDS][4];
    static const uint32_t neon[H_KINDS] = {0xF4E830, 0xFFF6A0, 0xFF60A8, 0xFF3C8C, 0x40C8F0, 0x50C870, 0xC89028, 0xF0B030, 0xA858E0};
    for (int k = 0; k < H_KINDS; k++)
        for (int n = 0; n < 4; n++) {
            const float    flick = 0.25f * sinf((float)tick * (0.21f + 0.05f * (float)n) + (float)(n * 2 + k)), glow = clampf(0.66f + flick + hit * 0.5f, 0, 1);
            const uint32_t c = mix(mix(0x200830, neon[k], glow), 0xE4DF30, r);
            colour[k][n] = rgb(r > 0 ? (k >= H_BACK ? mix(c, 0, r) : c) : mix(c, haze, hazy));
        }
    uint16_t shade[8][4];  // the rest of the hotel: the colour of the drawing's lines, fainter as they are finer
    for (int n = 0; n < 4; n++) {
        const float    flick = 0.25f * sinf((float)tick * (0.21f + 0.05f * (float)n) + (float)(n * 2 + H_WALL)), glow = clampf(0.66f + flick + hit * 0.5f, 0, 1);
        const uint32_t c = mix(mix(0x200830, neon[H_WALL], glow), 0xE4DF30, r);
        for (int k = 0; k < 8; k++) shade[k][n] = rgb(r > 0 ? mix(mix(0, c, (float)(k + 1) / 8), 0, r) : mix(mix(0, c, (float)(k + 1) / 8), haze, hazy));
    }
    const uint16_t dim = rgb(r > 0 ? mix(0x3C3810, 0, r) : mix(0x3C3810, haze, hazy));
    const int      lit = t * 3 - 60;
    const float eye_x = ox - sy * away * cp, eye_z = oz + cy * away * cp;  // where we are, seen from above
    const cam_t cam = {ox, oz, cy, sy, cp, sp, mid_y, away, sc_x, sc_y, eye_x, eye_z, mid_y - away * sp, r, yaw, lit};
    // All of it is solid, the rest of the hotel too (it goes dark as we come to rest): the faces first, then the lines where nothing is nearer
    const bool solid = r < 0.97f;
    if (solid) {
        memset(zrow[0], 0, ZW * ZH * sizeof(uint16_t));
        int   by[HOTEL_WINGS + 1];  // the blocks and the entrance, the far ones first
        float far[HOTEL_WINGS + 1];
        for (int w = 0; w <= HOTEL_WINGS; w++) {
            const float dx = (w < HOTEL_WINGS ? wing_x[w] : mid_x) - eye_x, dz = (w < HOTEL_WINGS ? wing_z[w] : mid_z) - eye_z;
            int         k = w;
            for (far[w] = dx * dx + dz * dz; k > 0 && far[by[k - 1]] < far[w]; k--) by[k] = by[k - 1];
            by[k] = w;
        }
        for (int o = 0; o <= HOTEL_WINGS; o++) {
            if (by[o] < HOTEL_WINGS) {
                wing_faces(&cam, by[o]);
                continue;
            }
            for (int i = 0; i < panels; i++) {  // the entrance: its walls, into the night of the drawing
                const panel_t* p = &panel[i];
                if ((eye_x - p->x0) * p->nx + (eye_z - p->z0) * p->nz < 0) continue;  // it looks away
                const float wall[4][3] = {{p->x0, p->top0, p->z0}, {p->x1, p->top1, p->z1}, {p->x1, 2, p->z1}, {p->x0, 2, p->z0}};
                face(&cam, wall, hued(mix(mix(0x0C0418, 0x241040, 0.5f + 0.5f * cosf(p->turn * 2 + yaw)), 0, r)), 1);
            }
            for (int i = 0; i < panels; i += 2) {  // its roof, in pieces from the middle; its floor if we are under the ground
                const panel_t *p = &panel[i], *n = &panel[(i + 1) % panels];
                for (int k = 0; k < 1 + (cam.eye_y > 2); k++) {
                    const float under[4][3] = {{mid_x, 2, mid_z}, {p->x0, 2, p->z0}, {p->x1, 2, p->z1}, {n->x1, 2, n->z1}}, roof[4][3] = {{mid_x, mid_top, mid_z}, {p->x0, p->top0, p->z0}, {p->x1, p->top1, p->z1}, {n->x1, n->top1, n->z1}};
                    face(&cam, k ? under : roof, hued(mix(k ? 0x0C0418 : mix(i & 2 ? 0x1C0A34 : 0x241040, 0x9048C0, hit * 0.15f), 0, r)), 1);
                }
            }
        }
        static const uint32_t party[4] = {0xE8246E, 0x00A0D4, 0xFCC549, 0x9048C0};
        const float on_now = soft((float)(lit - 300) / 300) * (1 - r);
        for (int i = 0; i < panels && on_now > 0; i++) {  // a party: other windows with every beat
            const panel_t* p = &panel[i];
            if ((eye_x - p->x0) * p->nx + (eye_z - p->z0) * p->nz < 0) continue;  // it looks away
            for (int f = 0; f < 3; f++) {
                const uint32_t h = hash(i + f * 40, (int)beats);
                if ((h & 7) > 2) continue;
                const float up0 = p->top0 + 24, up1 = p->top1 + 24, part = 1.f / 3, a = (float)f * part + 0.04f, b = a + part - 0.08f;
                const float pane[4][3] = {{p->x0, up0 * (1 - a) - 4, p->z0}, {p->x1, up1 * (1 - a) - 4, p->z1}, {p->x1, up1 * (1 - b) - 4, p->z1}, {p->x0, up0 * (1 - b) - 4, p->z0}};
                zf.look = zl.on = true, zl.own = 1;
                face(&cam, pane, hued(mix(0x180A28, party[h >> 3 & 3], (0.28f + 0.3f * hit) * on_now)), 1);
                zf.look = zl.on = false;
            }
        }
        zl.on = true;
        for (int k = 0; k < roofs; k++) {  // the lines on its roof
            const stick_t* p = &stick[roof[k]];
            if ((p->luck << 1) + 120 > lit) continue;
            spot_t a, b;
            stick_to(&cam, p, 1, &a, &b);
            thin((int)a.x, (int)a.y, (int)b.x, (int)b.y, colour[H_ROOF][p->luck & 3]);
        }
    }
    zl.through = (int)(clampf(r / 0.97f, 0, 1) * 32);  // the hand-off to the drawing: no line comes at once
    entrance_lines(&cam, colour, hit, solid);  // the drawing and its other sides
    zl.through = 0;
    const float fine = clampf((float)(FINE_T - t) / 120, 0, 1);  // as we come back to the entrance, fewer lines
    for (int w = 0; w < HOTEL_WINGS && solid; w++) wing_lines(&cam, w, shade, dim, fine);
    zl.on = false;
#ifdef SPACE_TIMER
    cost_add(C_HOTEL, cost_now() - began);
#endif
    // They come out of the ground before us, fly with us, and go in by the door
    const float go = soft(rest() * 1.25f), leap = soft((float)t / 70);
    if (r > 0) hazy = 0;  // they stay as they are
    COST(C_FRIENDS, inks(0xF4E830, 0.08f + hit * 0.06f);
         draw_papers(0.03f);
         if (go < 1) draw_team((200 + 70 * sinf((float)t * 0.011f) * up) * (1 - go) + 202 * go, (200 + 90 * (1 - leap) - 22 * sinf(leap * PI) + 5 * sinf((float)tick * 0.05f)) * (1 - go) + 186 * go, (0.5f + 0.2f * leap) * (1 - go), bank + (1 - leap) * 0.5f));
}

// ---- From the one world to the other

static void draw_scene(void) {
    if (scene == GRID) draw_grid();
    else if (scene == TUNNEL) draw_shaft();
    else draw_hotel();
}
static float tv_now(void) {  // where our own one is: it falls, and jumps twice
    const float a = (float)fallen / FALL_T;
    if (a >= 1) return 0;
    if (a < 0.45f) return -170 * (1 - a * a / 0.2025f);
    if (a < 0.8f) return -26 * (1 - (a - 0.625f) * (a - 0.625f) / 0.030625f);
    return -5 * (1 - (a - 0.9f) * (a - 0.9f) / 0.01f);
}
static void own_tv(uint16_t* px) {
    whole(px);
    hazy = 0;
    inks(0, 0);
    team.x = 200, team.y = 130 + tv_now(), team.s = 1.4f, team.c = 1, team.n = 0;
    put(&tv_art, 0, 0, 0, 1, false);
    const bool warm = fallen >= FALL_T;
    const int  x0 = (int)(200 - 26 * 1.4f), y0 = (int)(team.y - 21 * 1.4f);
    for (int y = y0; y < y0 + 46; y++)  // it has no picture yet
        for (int x = x0; x < x0 + 73 && warm; x++)
            if (y >= 0 && y < SCREEN_H && (hash(x >> 1, y + (int)tick * 7) & 3) == 0) px[y * SCREEN_W + x] = hash(x, y) & 64 ? 0xA2D2 : 0x6930;
}
static void flat_make(int camera) {
    const bool frame = own && zoom > 0;
    if (!stale && frame == framed) return;
    stale = false, framed = frame;
    grains_draw(flat, camera), badger_draw(flat, camera), snake_draw(flat, camera);
    if (frame) own_tv(flat);
}
void space_draw(uint16_t* screen, int camera) {
#ifdef SPACE_TIMER
    const double began = cost_now();
#endif
    if (zoom >= ZOOM_T) {
        whole(screen);
        draw_scene();
        if (riding) ride_signs(scene, t);
    } else {
        flat_make(camera);
        if (zoom == 0) {
            memcpy(screen, flat, SCREEN_W * SCREEN_H * 2);
            if (own) own_tv(screen);
        } else {
            // the flat world gets bigger around the one point that stays where it is
            const float most = SCREEN_W / tv_w > SCREEN_H / tv_h ? SCREEN_W / tv_w : SCREEN_H / tv_h, u = (float)zoom / ZOOM_T;
            const float s = powf(most, u * (0.35f + 0.65f * u)), px = (200 - tv_x * most) / (1 - most), py = (120 - tv_y * most) / (1 - most);
            const float mx = px + (tv_x - px) * s, my = py + (tv_y - py) * s, w = tv_w * s / 2, h = tv_h * s / 2;
            const int x0 = mx - w < 0 ? 0 : (int)(mx - w + 0.5f), x1 = mx + w > SCREEN_W ? SCREEN_W : (int)(mx + w + 0.5f), y0 = my - h < 0 ? 0 : (int)(my - h + 0.5f), y1 = my + h > SCREEN_H ? SCREEN_H : (int)(my + h + 0.5f);
            const bool live = tv_w * s > 34;  // before that it is as he sees it
            const int  step = (int)(65536 / s);
            int        last = -1;
            const uint16_t* same = NULL;
            for (int y = 0; y < SCREEN_H; y++) {
                const int row = (int)(py + ((float)y + 0.5f - py) / s);
                uint16_t* to = screen + y * SCREEN_W;
                const bool hole = live && y >= y0 && y < y1;
                if (row == last && same != NULL && !hole) {
                    memcpy(to, same, SCREEN_W * 2);
                    continue;
                }
                const uint16_t* from = flat + (row < 0 ? 0 : row >= SCREEN_H ? SCREEN_H - 1 : row) * SCREEN_W;
                int             at = (int)((px + (0.5f - px) / s) * 65536);
                for (int x = 0; x < SCREEN_W; x++, at += step) {
                    if (hole && x == x0) x = x1, at += step * (x1 - x0);
                    if (x >= SCREEN_W) break;
                    to[x] = from[at < 0 ? 0 : at >> 16 >= SCREEN_W ? SCREEN_W - 1 : at >> 16];
                }
                last = row, same = hole ? NULL : to;
            }
            if (live && x1 > x0 && y1 > y0) {
                whole(screen);
                v.x0 = x0, v.y0 = y0, v.x1 = x1, v.y1 = y1, v.cx = mx, v.cy = my, v.k = tv_w * s / SCREEN_W;
                draw_scene();
                const float snow = clampf((90 - tv_w * s) / 56, 0, 1);  // it finds the channel
                for (int y = y0; y < y1 && snow > 0; y++)
                    for (int x = x0; x < x1; x++) {
                        const uint32_t n = hash(x >> 1, (y >> 1) + (int)(tick >> 1) * 131);
                        if ((float)(n & 255) < snow * 256) screen[y * SCREEN_W + x] = n >> 8 & 1 ? 0x2905 : n >> 9 & 1 ? 0xA2D2 : 0xDEDB;
                    }
            }
        }
    }
#ifdef SPACE_TIMER
    const double all = cost_now() - began;
    cost_add(C_ALL, all), cost_second += all;
    if (all > cost_top) cost_top = all;
    if (cost_n[C_ALL] % 60 == 0) fprintf(stderr, "scene %d, %4d: %.3f worst %.3f\n", scene, t, cost_second / 60, cost_top), cost_second = cost_top = 0;
#endif
}

// ---- What happens when

static void scene_start(int which) {
    scene = which, t = 0, along = 0;
    if (riding) ride_scene(which);
    if (which == HOTEL) {
        sound_event(SOUND_FOUND);
        for (int i = 0; i < PAPERS; i++) {  // and what it took along
            paper_new((vec_t){unit() - 0.5f, 0.7f, 1.6f}, (vec_t){(unit() - 0.5f) * 0.05f, -0.02f - unit() * 0.03f, (unit() - 0.3f) * 0.01f}, 60 + (int)(unit() * 120));
        }
    }
}
void space_init(void) {
    flat  = plat_alloc(SCREEN_W * SCREEN_H * 2);
    tex   = plat_alloc(TEX_H * TEX_W);
    stick = plat_alloc(STICKS * sizeof(stick_t));
    wall_of = plat_alloc(STICKS);
    uint16_t* z = plat_alloc(ZW * ZH * 2);
    for (int y = 0; y < ZH; y++) zrow[y] = z + y * ZW;
    hotel_make();
    sky_make();
    for (int n = 1; n <= 600; n++) per[n] = 65536.f / (float)n;
}
void space_options(unsigned bits) {
    options = bits;
}
void space_reset(void) {
    on = leaving = riding = false, zoom = fallen = 0;
    ride_stop();
}
bool space_on(void) {
    return on;
}
bool space_rests(void) {
    return on && !leaving && scene == HOTEL && t > HOTEL_T - 88;
}
int space_dimensions(void) {
    return on && !leaving ? 3 : 2;
}
static void film_flight(void) {  // nobody steers
    riding = false, grid_t = 12 * 60, per_unit = 20;
}
void space_ride(void) {
    if (!on) space_go(true);
    leaving = false, riding = true, grid_t = 1640, per_unit = 12;
    ride_start();
    scene_start(GRID);
}
void space_go(bool deep) {
    if (!deep) {
        if (on) leaving = true;
        ride_stop();
        if (zoom >= ZOOM_T) stale = true;  // somebody may have changed the world
        return;
    }
    if (on) {
        if ((scene == HOTEL && t > HOTEL_T - REST_T) || (riding && leaving)) film_flight(), scene_start(GRID);  // it was over: again
        leaving = false;
        return;
    }
    film_flight();
    on = true, leaving = false, stale = true, zoom = 0, bank = bank_v = 0;
    memset(paper, 0, sizeof(paper)), memset(old_bank, 0, sizeof(old_bank));
    own = !badger_screen(&tv_x, &tv_y, &tv_w, &tv_h);
    if (own) tv_x = 200, tv_y = 130 - 5 * 1.4f, tv_w = 52 * 1.4f, tv_h = 33 * 1.4f;
    fallen = own ? 0 : FALL_T;
    scene_start(GRID);
}
void space_step(void) {
    static float last;
    const float  now = beat();
    if (now < last) beats++;
    last = now;
    tick++;
    if (leaving) {
        if (zoom > 0) zoom--;
        else if (own && fallen > 0) fallen -= 2;
        if (zoom == 0 && (!own || fallen <= 0)) space_reset();
        if (!on) return;
    } else if (fallen < FALL_T + (own ? 14 : 0)) {
        if (++fallen == (int)(FALL_T * 0.45f)) sound_event(SOUND_LAND);
        return;
    } else if (zoom < ZOOM_T) {
        zoom++;
    }
    if (zoom == 0) return;
    t++;
    float lean = 0;
    if (riding) {
        if (tick % 5 == 0 && scene != HOTEL) paper_new((vec_t){(team.x - 200 + (unit() - 0.5f) * 60) * 1.6f / F, (team.y - 112) * 1.6f / F, 1.6f}, (vec_t){(unit() - 0.5f) * 0.016f, 0.004f + unit() * 0.008f, -0.02f}, 44);
        ride_step(scene, along, scene == GRID ? (float)(GRID_T - RISE) * PACE : ALL);
        if (scene != HOTEL) lean = ride_now()->lean;
    }
    if (riding && scene == GRID && t <= GRID_T - RISE) {  // the clock is the way that they went
        const float end = (float)(GRID_T - RISE) * PACE;
        along += ride_now()->pace;
        t = along >= end ? GRID_T - RISE : (int)(along / PACE);
        if (along > end) along = end;
        papers_step(0);
    } else if (scene == GRID) {
        along += PACE;
        if (!riding) lean = t < GRID_T ? (road(along + 5) - 2 * road(along + 3) + road(along + 1)) * 2.6f : 0;
        if (tick % 4 == 0) paper_new((vec_t){(unit() - 0.5f) * 0.8f + bank * 0.3f, 0.82f, 1.5f}, (vec_t){(unit() - 0.5f) * 0.012f, -0.002f - unit() * 0.006f, -0.016f}, 80);
        if (t == 354 && !riding) {  // and down
            sound_event(SOUND_LAND);
            for (int i = 0; i < 24; i++) paper_new((vec_t){(unit() - 0.5f) * 0.7f + bank * 0.3f, 0.6f, 1.5f}, (vec_t){(unit() - 0.5f) * 0.05f, -0.004f - unit() * 0.016f, -0.008f}, 50);
        }
        papers_step(0);
        if (t == GRID_T + DIVE_T / 2) sound_event(SOUND_LAND);
        if (t == GRID_T) tex_next = WORLD_H + LEAD + 4;  // the tunnel gets ready while they dive
        if (t >= GRID_T && t <= GRID_T + LEVELS / 2) shades_make(t - GRID_T);
        else if (t > GRID_T) fetch(WORLD_H + LEAD, 4);
        if (t >= GRID_T + DIVE_T) scene_start(TUNNEL);
    } else if (scene == TUNNEL) {
        along += riding ? ride_now()->pace : ALL / TUNNEL_T * (0.85f + 0.3f * kick());
        const spot_t a = shaft(along), b = shaft(along + 1.2f), c = shaft(along + 2.4f);
        if (!riding) lean = (a.x - 2 * b.x + c.x) * 0.9f;
        if (tick % 4 == 0 && !riding) paper_new((vec_t){(unit() - 0.5f) * 0.8f + bank * 0.5f, 0.84f, 1.5f}, (vec_t){(unit() - 0.5f) * 0.012f, -0.002f - unit() * 0.008f, -0.014f}, 80);
        papers_step(0);
        fetch(row_here(), 8);
        if (along >= ALL) scene_start(HOTEL);
    } else {
        lean = t < HOTEL_T - REST_T ? 0.16f + 0.08f * sinf((float)t * 0.02f) : 0;
        if (tick % 5 == 0 && t > 200 && t < HOTEL_T - REST_T - 60) paper_new((vec_t){(unit() - 0.5f) * 2.4f, -0.9f, 1.6f}, (vec_t){(unit() - 0.5f) * 0.008f, 0.004f + unit() * 0.006f, 0}, 170);
        papers_step(t < 90 ? 0.0006f : 0);
        if (t >= HOTEL_T && !leaving) space_go(false);
    }
    if (riding && scene != HOTEL) bank_v += (lean - bank) * 0.05f - bank_v * 0.3f;  // it must obey
    else bank_v += (clampf(lean, -0.45f, 0.45f) - bank) * 0.012f - bank_v * 0.13f;
    bank += bank_v;
    old_bank[tick & 63] = bank;
#ifdef SPACE_TIMER
    if (leaving && zoom == 1) cost_print();
#endif
}
