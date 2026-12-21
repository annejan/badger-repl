// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badger. His feet are at (X, Y): he stands on the row below that one.
// "Up" is away from his feet, so everything works on the ceiling too. Dirt and
// stone hold him; sand does too, but he pushes through it.
//
// He is badge.team's mascot; the drawings are in badger_art.h.

#include "badger.h"

#include <string.h>

#include "badger_art.h"
#include "badger_whole.h"
#include "cave.h"
#include "demo.h"
#include "sound.h"
#include "term.h"

enum { IDLE, WALK, CROUCH, AIR, SWIM, PLUNGE, DOWN, SIDE, UP, ROUND, SHAKE, WAKE };  // what he does; ROUND: looks round at you, still head down
enum { STILL, SNIFF, LOOK, SCRATCH, HAPPY, TIRED, SIT, SLEEP, DANCE };       // while idle
enum { NOTHING, GO, DIG_DOWN, DIG_SIDE };                                    // what he was told

static bool     here;
static int      X, Y, fx, fy, vx, vy;  // the last four: 256 is a pixel; vy > 0: to his feet
static int      s, g;                  // his own down, 1 or -1; the world's gravity
static int      act, t, mood, mood_t, bored;
static int      want, want_dir, want_px;
static bool     digging;               // he began already: no wind-up after a fall
static int      sink;                  // a tunnel from open ground: first so deep
static bool     sunk;                  // once is enough
static int      face, turned;          // where he looks; 256 to -256 while he turns
static int      rolled;                // the same for upside down
static int      squash, squash_v;      // 256: as drawn; less is flat
static int      lag;                   // his picture follows small steps softly; 16 is a pixel
static unsigned afloat;                // he looked for the shore so often
static bool     seek;                  // he does it now
static int      steps_made, deep, stuck, fails, best, wet, looked;
static int      rough_l, rough_r;      // the tunnel's edges wander
static int      low;                   // he ducks: his head is so many pixels lower
static int      worn;                  // pixels he dug since he had a rest
static int      beat, beat_is, arm_side;  // a stroke of his arms: how far, in sixteenths of a frame; which kind; 1: the right one
static int      beats_left;            // so many, then he does something else
static int      dug;                   // pixels since he was told: after many he gets slow
static int      crumbs;                // earth on his head
static int      den;                   // he made himself room to sit, or tried it, and then went to look elsewhere
static bool     shelf;                 // he dug a way out of the water
static int      sat, shown;            // frames that he sits, that the television is there
static bool     hat_on;
static int      hat_up;                // it comes from above, and goes there
static int      held;                  // frames that the music is gone, or 0: he waits in mid-stroke
static int      tempo, cheer;          // beats a minute that he dances to; frames that he still cheers
static unsigned tick;
static uint32_t seed = 88172645u;

static int rnd(int n) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return (int)(seed % (unsigned)n);
}
static int size(int a) {
    return a < 0 ? -a : a;
}

// ---- what flies around him

enum { CLOD, DUST, SPARK, DROP, BUBBLE, ZED };
#define BITS 160
static struct {
    int      x, y, vx, vy;
    int16_t  life;
    uint8_t  kind;
    bool     real;  // it becomes a grain of sand where it lands
    uint16_t colour;
} bit[BITS];
static unsigned next_bit;

static void fly(int kind, int x, int y, int to_x, int to_y, int life) {
    static const uint16_t clod[4] = {0x8B09, 0x9BAB, 0x72A7, 0xB48D};
    const unsigned        i       = next_bit++ % BITS;
    if (bit[i].life > 0 && bit[i].real) {  // rather another one than a lost grain
        for (int k = 0; k < 8 && bit[next_bit % BITS].life > 0; k++) next_bit++;
    }
    const unsigned n = next_bit++ % BITS;
    bit[n].x = x * 256, bit[n].y = y * 256, bit[n].vx = to_x, bit[n].vy = to_y;
    bit[n].kind = (uint8_t)kind, bit[n].life = (int16_t)life, bit[n].real = false;
    bit[n].colour = kind == CLOD ? clod[rnd(4)] : kind == DUST ? 0x9C0F : kind == SPARK ? 0xFF2C : kind == DROP ? 0x64DB : 0xAEDF;
}
static bool is_free(int kind) {
    return kind == G_AIR || kind == G_WATER;
}
static void bits_step(void) {
    for (int i = 0; i < BITS; i++) {
        if (bit[i].life <= 0) continue;
        bit[i].life--;
        const int was_x = bit[i].x >> 8, was_y = bit[i].y >> 8, kind = bit[i].kind;
        if (kind == CLOD || kind == DROP || kind == SPARK) bit[i].vy += 30 * g;
        if (kind == DUST) bit[i].vx -= bit[i].vx / 16, bit[i].vy -= bit[i].vy / 16;
        if (kind == BUBBLE || kind == ZED) bit[i].vx = ((bit[i].life >> 3 & 3) - 1) * 24 - 12;
        bit[i].x += bit[i].vx, bit[i].y += bit[i].vy;
        const int x = bit[i].x >> 8, y = bit[i].y >> 8;
        if (kind == BUBBLE && grains_at(x, y) != G_WATER) bit[i].life = 0;
        if (kind != CLOD && kind != DROP) continue;
        if ((y < 0 && g > 0) || is_free(grains_at(x, y))) {
            if (kind == CLOD && bit[i].life == 0 && bit[i].real) bit[i].life = 1;
            continue;
        }
        if (bit[i].real && y >= 0 && is_free(grains_at(was_x, was_y))) grains_fill(G_SAND, was_x, was_y, 1, 1);
        bit[i].life = 0;
    }
}

// ---- the ground around him: dx to the right, up from his feet

static int at(int dx, int up) {
    const int y = Y - s * up;
    if (g != 0 && (s > 0 ? y < 0 : y >= WORLD_H)) return G_AIR;  // he may come in from there
    const int kind = grains_at(X + dx, y);
    return (kind == G_CRYSTAL || kind == G_BONE) && y >= CAVE_TOP ? G_STONE : kind;  // what he must not break
}
static bool hard(int kind) {  // neither air, water nor sand
    return !is_free(kind) && kind != G_SAND;
}
static int solids(int x0, int x1, int up) {
    int n = 0;
    for (int dx = x0; dx <= x1; dx++) n += !is_free(at(dx, up));
    return n;
}
static int hards(int x0, int x1, int up0, int up1) {
    int n = 0;
    for (int up = up0; up <= up1; up++)
        for (int dx = x0; dx <= x1; dx++) n += hard(at(dx, up));
    return n;
}
static int stones(int x0, int x1, int up0, int up1) {
    int n = 0;
    for (int up = up0; up <= up1; up++)
        for (int dx = x0; dx <= x1; dx++) n += at(dx, up) == G_STONE;
    return n;
}
static bool ground(void) {
    return solids(-6, 6, -1) >= 3;
}
static void put(int kind, int dx, int up) {
    grains_fill(kind, X + dx, Y - s * up, 1, 1);
}
static void rise(int n) {  // his picture comes after
    Y -= s * n;
    lag -= n * 16;
}

static void throw_clods(int n, int dx, int up, int to_x, int spread, int to_up, bool real) {
    while (n-- > 0) {
        fly(CLOD, X + dx + rnd(5) - 2, Y - s * (up + rnd(4)), to_x + rnd(spread * 2 + 1) - spread, -s * (to_up + rnd(320)), 150);
        bit[(next_bit - 1) % BITS].real = real;
    }
}
static void dust(int n) {
    while (n-- > 0) fly(DUST, X + rnd(21) - 10, Y - s * rnd(2), (rnd(2) ? 1 : -1) * (80 + rnd(260)), -s * rnd(90), 14 + rnd(16));
}
static void sparks(int dx, int up) {
    for (int n = 7; n > 0; n--) fly(SPARK, X + dx + rnd(5) - 2, Y - s * up, rnd(900) - 450, -s * (150 + rnd(500)), 10 + rnd(14));
}
static void carve(int dx, int up, bool edge) {
    const int kind = at(dx, up);
    if (kind == G_AIR || kind == G_WATER || kind == G_STONE) return;
    put(edge && rnd(9) == 0 ? G_SAND : G_AIR, dx, up);
}
static void carve_room(void) {  // enough to stand, to turn and to sit down
    for (int up = 0; up <= 35; up++) {
        const int w = up < 18 ? 20 + (up * 5 & 1) : 20 - (up - 18) * (up - 18) / 22;
        for (int dx = -w; dx <= w; dx++) carve(dx, up, false);
    }
}
// Nobody wants a thing of him, and there is no room to sit: he digs his own. Only in earth
static void make_den(void) {
    for (int up = 0; up <= 34; up++)
        for (int dx = -22; dx <= 22; dx++)
            if (at(dx, up) == G_DIRT && size(dx) + up * up / 100 <= 22) put(G_AIR, dx, up);
    throw_clods(14, -face * 12, 8, -face * 250, 250, 200, true);
    sound_event(SOUND_DIG);
}
static void wander(int* edge, int least, int most) {
    *edge += rnd(3) - 1;
    if (*edge < least) *edge = least;
    if (*edge > most) *edge = most;
}

// Sand that falls on him goes down along his sides, as long as there is room.
// While he digs he throws it away
static int sand_on_him;
static void push_sand(void) {
    const bool dig = act == DOWN || act == SIDE || act == UP || act == ROUND;
    const int  w = act == DOWN ? 9 : 10, top = act == DOWN ? 18 : 12;
    int        n = 0;
    for (int up = 1; up <= top; up++)
        for (int dx = -w + (int)((tick + (unsigned)up) & 1); dx <= w; dx += 2) {
            if (at(dx, up) != G_SAND) continue;
            n++;
            if (dig) {
                if (rnd(3) != 0) continue;
                put(G_AIR, dx, up);
                if (rnd(6) == 0) throw_clods(1, dx, top, 0, 200, 300, false);
                continue;
            }
            if (up < 5) continue;
            const int out = dx < 0 ? -1 : 1;
            for (int i = w + 1; i < w + 5; i++) {
                const int to = at(out * i, up);
                if (!is_free(to)) continue;
                put(to, dx, up);
                put(G_SAND, out * i, up);
                break;
            }
        }
    sand_on_him = n;
}
// Under too much of it he climbs up through it
static void unbury(void) {
    static bool under;
    if (sand_on_him > 60) {
        if (tick % 3 == 0 && hards(-4, 4, 13, 14) < 4) rise(1), under = true;
    } else if (under && sand_on_him < 20) {  // out of it
        under = false;
        if (act == IDLE && want == NOTHING) act = SHAKE, t = 0;
    }
}
// Can he sit here? 2: with the television behind him. He may lean into a wall a little
static int seats(void) {
    const int a = face > 0 ? -8 : -14, b = face > 0 ? -21 : 8;
    if (g == 0 || hards(a, a + 22, 3, 26) > 50 || hards(-7, 7, 20, 33) > 24) return 0;
    int wets = 0;
    for (int dx = b; dx <= b + 13; dx++) wets += at(dx, 2) == G_WATER;
    return wets < 4 && hards(b, b + 13, 2, 12) <= 26 && solids(b, b + 13, -1) >= 7 && solids(b, b + 13, -3) >= 7 ? 2 : 1;
}
// Under a low roof he lowers his head
static void duck(void) {
    int       to = act == SIDE ? 5 : 0;
    const int a  = face > 0 ? 0 : -14;
    for (int up = 19; up <= 25 && act != AIR && act != SWIM; up++)
        if (hards(a, a + 14, up, up) >= 3) {
            if (26 - up > to) to = 26 - up;
            break;
        }
    low += (low < to) - (low > to);
}
// Somebody filled the world where he is
static bool rescue(void) {
    int dirt = 0, stone = 0;
    for (int up = 2; up <= 12; up += 2)
        for (int dx = -6; dx <= 6; dx += 3) {
            const int kind = at(dx, up);
            if (kind == G_STONE) stone++;
            else if (hard(kind)) dirt++;
        }
    if (dirt + stone < 20) return false;
    if (stone > 10) {
        if (s > 0 ? Y < 20 : Y >= WORLD_H - 20) return false;
        Y -= s * 4;
        return true;
    }
    carve_room();
    return false;
}

// ---- the way around a stone: cells of 8 x 8 seen from where he is

#define COLS 52
#define ROWS 64
#define BELOW 24  // so many of the rows are below him
enum { UNSEEN, FROM_LEFT, FROM_RIGHT, FROM_BELOW, FROM_ABOVE, START };
static uint8_t  seen[ROWS][COLS], stone_cell[ROWS][COLS];  // stone: 0 not known, else its grains of stone + 1
static uint16_t queue[ROWS * COLS];
static uint8_t  path[200];
static int      path_n, path_at, path_x, path_y, path_t;

static int      path_tight;  // so many of 16 grains make a stone; more: he squeezes through

static bool cell_is_stone(int c, int r, int c0) {
    if (c < 0 || r < 0 || c >= COLS || r >= ROWS) return true;
    if (stone_cell[r][c] == 0) {
        const int dx = (c - c0) * 8 - 4, up = (r - BELOW) * 8;
        int       n = 0;
        for (int j = 0; j < 8; j += 2)
            for (int i = 0; i < 8; i += 2) n += at(dx + i, up + j) == G_STONE;
        stone_cell[r][c] = (uint8_t)(n + 1);
    }
    return stone_cell[r][c] > path_tight;
}
// While the sparks fly he looks around, two rows in a frame: all of it at once is too slow
static void look_around(int frame) {
    if (frame == 0) memset(stone_cell, 0, sizeof(stone_cell));
    for (int r = frame * 2; r < frame * 2 + 2 && r < ROWS; r++)
        for (int c = 0; c < COLS; c++) cell_is_stone(c, r, X / 8);
}
static bool fits(int c, int r, int c0) {
    for (int j = 0; j < 2; j++)
        for (int i = -1; i <= 1; i++)
            if (cell_is_stone(c + i, r + j, c0)) return false;
    return true;
}
static bool find_way(void) {
    const int c0 = X / 8;
    int       head = 0, tail = 0, goal = -1;
    memset(seen, UNSEEN, sizeof(seen));
    seen[BELOW][c0] = START;
    queue[tail++]   = (uint16_t)(BELOW * COLS + c0);
    while (head < tail && goal < 0) {
        const int q = queue[head++], c = q % COLS, r = q / COLS;
        if (r <= BELOW - 3) {
            goal = q;
            break;
        }
        static const int8_t way[4][3] = {{0, -1, FROM_ABOVE}, {1, 0, FROM_LEFT}, {-1, 0, FROM_RIGHT}, {0, 1, FROM_BELOW}};
        for (int i = 0; i < 4; i++) {
            const int c1 = c + way[i][0], r1 = r + way[i][1];
            if (c1 < 0 || r1 < 0 || c1 >= COLS || r1 >= ROWS || seen[r1][c1] != UNSEEN || !fits(c1, r1, c0)) continue;
            if (i == 3 && solids((c1 - c0) * 8 - 14, (c1 - c0) * 8 + 14, (r1 - BELOW) * 8 + 8) == 0) continue;  // nothing to climb on
            seen[r1][c1]  = (uint8_t)way[i][2];
            queue[tail++] = (uint16_t)(r1 * COLS + c1);
        }
    }
    path_n = path_at = 0;
    if (goal < 0) return false;
    int n = 0;
    for (int pass = 0; pass < 2; pass++) {  // count, then write it from the end
        int q = goal, i = n;
        for (n = 0; seen[q / COLS][q % COLS] != START; n++) {
            const int from = seen[q / COLS][q % COLS];
            if (pass == 1) path[--i] = (uint8_t)from;
            q += from == FROM_LEFT ? -1 : from == FROM_RIGHT ? 1 : from == FROM_ABOVE ? COLS : -COLS;
        }
        if (n > (int)sizeof(path)) return false;
    }
    path_n = n, path_x = X, path_y = Y, path_t = 0;
    return true;
}

// ---- orders

#define PLUNGE_END 52
enum { STROKE, AGAIN, TOSS };  // the arm; back for a second one; shakes the earth off his head
static void start(int what) {
    if ((what == DOWN || what == UP) && act != DOWN && act != UP) beat = 0, beat_is = STROKE, beats_left = 5;
    act = what, t = 0;
}
static void set_mood(int m, int frames) {
    mood = m, mood_t = frames;
}
static void done(int m) {  // after digging: out of the hole he made, shakes it off
    want = NOTHING, digging = false, sink = 0, path_n = 0;
    set_mood(m, m == HAPPY ? 260 : 110);
    if (act == DOWN) {
        start(ROUND);
        return;
    }
    carve_room();
    start(SHAKE);
}
static void order(int what, int dir, int px) {
    if (!here) return;
    want = px == 0 ? NOTHING : what, want_dir = dir, want_px = px;
    if (act != DOWN && act != AIR) dug = 0;
    digging = sunk = seek = false, den = 0, sink = 0, bored = 0, looked = -1, path_n = 0, stuck = fails = 0, best = s > 0 ? 0 : WORLD_H;
    const bool dig = act == DOWN || act == SIDE || act == UP;
    if (act == DOWN && want == NOTHING) {
        start(ROUND);
        set_mood(LOOK, 60);
    } else if (act == ROUND && want == NOTHING) {  // he does it already
    } else if ((dig || act == ROUND) && (want == NOTHING || want == GO)) {
        carve_room();
        start(SHAKE);
        set_mood(LOOK, 60);
    } else if (dig || act == ROUND) {
        start(want == DIG_DOWN ? DOWN : SIDE);
        digging = true;
    } else if (act == PLUNGE || act == WALK) start(IDLE);
    if (what != NOTHING && dir != 0) face = dir;
    if (act == IDLE && mood == SLEEP) start(WAKE);
    if (act == IDLE) {
        if (mood == SIT || mood == TIRED) squash = 200, squash_v = 0;  // up again
        set_mood(STILL, 100);
    }
}
void badger_walk(int dir, int px) {
    order(GO, dir, px);
}
void badger_dig(int dir, int px) {
    order(dir == 0 ? DIG_DOWN : DIG_SIDE, dir, px);
}
void badger_stop(void) {
    order(NOTHING, 0, 0);
}
void badger_jump(void) {
    if (!here) return;
    if (want != GO || act == DOWN || act == SIDE || act == UP || act == ROUND) badger_stop();
    if (act == ROUND) carve_room(), start(IDLE);
    bored = 0, looked = -1;
    if (act == IDLE || act == WALK || act == SWIM || act == SHAKE || act == WAKE) start(CROUCH);
}
static void fall(int speed);
void badger_leap(int dir) {
    if (!here) return;
    badger_stop();
    face = dir, turned = dir * 256;
    fall(dir * 420);
    vy = -s * 800, squash = 300;
}
void badger_drop(int x) {
    here = true;
    X = x < 16 ? 16 : x > WORLD_W - 17 ? WORLD_W - 17 : x;
    s = grains_gravity_now() < 0 ? -1 : 1;
    Y = s > 0 ? 6 : WORLD_H - 7;
    fx = fy = vx = vy = lag = wet = deep = squash_v = 0;
    low = worn = sat = shown = dug = crumbs = 0, arm_side = 1;
    squash = 256, face = X > WORLD_W / 2 + 60 ? -1 : 1, turned = face * 256, rolled = s * 256;
    order(NOTHING, 0, 0);
    start(AIR);
    set_mood(LOOK, 130);
}
void badger_enter(int x, int y) {
    badger_drop(x);
    Y = y;
}
void badger_reset(void) {
    here = hat_on = false, hat_up = 10, held = tempo = cheer = 0;
    memset(bit, 0, sizeof(bit));
    badger_say("", 0);
}
bool badger_where(int* x, int* y) {
    if (!here) return false;
    *x = X, *y = Y - s * 7;
    return true;
}
bool badger_resting(void) {
    return here && g != 0 && act == IDLE && want == NOTHING;
}
bool badger_cosy(void) {
    return badger_resting() && mood == SIT && shown > 90;
}
// He waits as he is, then stands up, looks at us, over his glasses, blinks, and
// one bubble comes up. What falls and runs goes on meanwhile
#define TURNS 34
static bool waits(void) {
    return held > 0 && (act == DOWN || act == SIDE);
}
void badger_hold(int frames) {
    held = frames;
}
void badger_glance(int to, int frames) {
    if (!badger_resting()) return;
    if (to != 0) face = to;
    bored = 0;
    set_mood(to == 0 ? LOOK : STILL, frames);
}
void badger_dance(int bpm) {
    tempo = bpm;
}
void badger_cheer(void) {
    cheer = 2;
}
bool badger_dances(void) {
    return badger_resting() && mood == DANCE;
}
void badger_bonk(int high) {
    if (here) squash = high, squash_v = 0;
}
void badger_hat(bool on) {
    if (on && !hat_on) hat_up = 10;
    hat_on = on;
}

// ---- a brain from Python (badger.think in src/py/modbadger.c): when it is asked.
// When he rests, soon; else once a second, so that an order has time to happen
static bool     minded, asks;
static unsigned asked_at;
void badger_minded(bool on) {
    minded = on, asks = false, asked_at = tick;
}
static void wonder(void) {
    if (minded && !asks && tick - asked_at >= (badger_resting() ? 20u : 60u)) asks = true;
}
bool badger_asks(void) {
    return asks && here;
}
bool badger_wonders(void) {
    const bool was = asks && here;
    if (was) asks = false, asked_at = tick;
    return was;
}
bool badger_doing(bool dig, int dir) {
    if (!here) return false;
    if (dig && dir == 0) return want == DIG_DOWN;
    return want == (dig ? DIG_SIDE : GO) && want_dir == dir;
}
void badger_puzzled(void) {
    if (!here) return;
    badger_say("?", 1);
    squash = 216, squash_v = 0;  // a shrug
    if (act == IDLE) set_mood(LOOK, 90);
}

// ---- moving

// One pixel to the side. Climbs; pushes sand. False: something is in the way
static bool side_step(int d, int climb) {
    if (X + d < 14 || X + d > WORLD_W - 15) return false;
    int n = 0;
    while (n <= climb && solids(d - 6, d + 6, n) >= 3) n++;
    if (n > climb) {
        if (hards(d - 6, d + 6, 1, climb) >= 3 * climb) return false;
        n = 1;
    }
    const int a = d > 0 ? 8 : -10;
    if (hards(a, a + 2, n + 4, n + 11) >= 5 || hards(-4, 4, n + 10, n + 11) >= 6) return false;
    X += d;
    if (n > 0) rise(n);
    return true;
}
static void fall(int speed) {
    vx = speed, vy = 0, fy = 0, sink = 0;
    start(AIR);
}
static void pace(void) {  // a pixel of what he was told is done
    if (want_px > 0 && --want_px == 0) want = NOTHING;
}
static void follow_ground(void) {
    for (int i = 0; i < 5 && !ground(); i++) rise(-1);
}

static void walk_step(void) {
    if (want != GO && want != DIG_SIDE) {
        start(IDLE);
        return;
    }
    const int a = face > 0 ? 8 : -10;
    int       heap = 0;
    for (int up = 4; up <= 10; up += 2) heap += at(a + 1, up) == G_SAND;
    fx += t < 8 ? 90 : heap >= 3 ? 60 : 190;
    if (fx < 256) return;
    fx -= 256;
    if (!side_step(want_dir, 4)) {
        if (want == DIG_SIDE) {
            start(SIDE);
            return;
        }
        if (stuck++ == 0) squash = 220, squash_v = 0;  // bump
        if (den > 1 && stuck == 8) {                   // he looks for a place of his own accord: over it
            start(CROUCH);
            return;
        }
        if (stuck > 14) {
            want = NOTHING, stuck = 0;
            start(IDLE);
            set_mood(LOOK, 120);
        }
        return;
    }
    stuck = 0, steps_made++;
    if (want == GO) pace();  // only a tunnel counts when he was told to dig
    if (ground()) return;
    const int was = Y, was_lag = lag;
    follow_ground();
    if (!ground()) {
        Y = was, lag = was_lag;
        fall(want_dir * 170);
    }
}

static bool bottom(void);
static void land(void) {
    const int hit = vy;
    fy = vy = vx = 0, deep = 0;
    if (hit > 300) {
        squash = 256 - (hit > 900 ? 120 : hit / 8), squash_v = 0;
        dust(hit > 700 ? 16 : 7);
        sound_event(SOUND_LAND);
    }
    if (want == DIG_DOWN && bottom()) {  // there it is: the first badge
        face = 1;
        done(HAPPY);
        return;
    }
    start(want == GO && hit < 800 ? WALK : want == DIG_DOWN && digging ? DOWN : IDLE);
    t = want == GO ? 8 : 0;
}
static void sideways(int climb) {  // vx, in the air and in water
    fx += vx;
    while (size(fx) >= 256) {
        const int d = fx > 0 ? 1 : -1;
        fx -= d * 256;
        if (act == AIR ? hards(d > 0 ? 8 : -9, d > 0 ? 9 : -8, 2, 11) >= 4 || X + d < 14 || X + d > WORLD_W - 15 : !side_step(d, climb)) {
            vx = g == 0 ? -vx / 2 : 0, fx = 0;
            break;
        }
        if (act == AIR) X += d;
        if (want == GO && d == want_dir) pace(), steps_made++;
    }
}
static bool bump_head(void) {
    return hards(-5, 5, 14, 14) >= 4;
}
static void air_step(void) {
    if (g == 0) {  // swims in nothing
        if (s > 0 ? Y < 16 : Y > WORLD_H - 17) Y += s;  // a jump took him out of the world
        vx -= vx / 32, vy -= vy / 32;
        if (want == GO || want == DIG_SIDE) vx += want_dir * 4;
        if (want == DIG_DOWN) vy += 5;
        vy += ((int)(tick >> 5 & 3) == 0) - ((int)(tick >> 5 & 3) == 2);
    } else {
        if ((want == GO || want == DIG_SIDE) && vx == 0 && vy < 100) vx = want_dir * 170;  // the top of a wall is there
        vy += 30;
        if (vy > 1100) vy = 1100;
        if (want == DIG_DOWN && wet > 40) vy = vy > 190 ? vy - 60 : 190;
    }
    sideways(0);
    fy += vy;
    while (fy <= -256) {
        fy += 256;
        if (bump_head()) vy = g == 0 ? size(vy) / 2 : 0, fy = 0;
        else Y -= s;
    }
    if (vy > 0 && g == 0 && ground()) {
        if (want == DIG_DOWN) start(PLUNGE);
        vy = fy = 0;
        return;
    }
    while (fy >= 256 && !ground()) {
        fy -= 256, Y += s;
        if (want == DIG_DOWN && want_px > 0) pace();
    }
    if (g != 0 && vy >= 0 && ground()) land();
}
static void ashore(void) {  // nobody told him a thing: first to the side with the most room
    const int left = hards(-60, -8, 4, 11), right = hards(8, 60, 4, 11);
    if (left != right && afloat++ % 4 == 0) face = left < right ? -1 : 1;
    else face = -face;
    want = GO, want_dir = face, want_px = -1, seek = true, shelf = false;
}
static void swim_step(void) {
    if (want == NOTHING && ++bored > 4 * FPS) bored = 0, ashore();
    if (want == DIG_DOWN) {
        fall(0);
        return;
    }
    vy += (58 - wet) * 2, vy -= vy / 10;
    vx += (want == GO || want == DIG_SIDE ? want_dir * 135 - vx : -vx) / 8;
    if (vy < -230) vy = -230;
    const int x = X;
    sideways(4);
    if (want == GO || want == DIG_SIDE) stuck = X == x ? stuck + 1 : 0;
    if (stuck == 12) {  // out of the water with a leap
        stuck++;
        fall(0);
        vy = -650, squash = 300;
        for (int i = 0; i < 12; i++) fly(DROP, X + rnd(25) - 12, Y - s * 8, rnd(400) - 200, -s * (200 + rnd(300)), 60);
        return;
    }
    if (seek && !shelf && stuck > 12) {  // no shore: he digs one, just above the water
        int top = 0;
        while (top < 20 && at(want_dir * 5, top) == G_WATER) top++;
        const int far = (stuck - 13) * 2;
        for (int i = far; i < far + 2; i++)
            for (int up = top; up <= top + 33 - i * i / 260; up++)
                if (at(want_dir * (i + 5), up) == G_DIRT) put(G_AIR, want_dir * (i + 5), up);
        if (stuck % 5 == 0) throw_clods(4, want_dir * 10, top + 4, -want_dir * 300, 200, 250, true);
        if (stuck % 9 == 0) sound_event(SOUND_DIG);
        if (stuck > 38) shelf = true, stuck = 11;
    }
    if (stuck > 40) {
        stuck = 0;
        if (want == DIG_SIDE) {
            start(SIDE);
            return;
        }
        want = NOTHING;
    }
    fy += vy;
    while (fy <= -256) fy += 256, Y -= bump_head() ? 0 : s;
    while (fy >= 256) fy -= 256, Y += ground() ? 0 : s;
    if (tick % 40 == 0 && wet > 60) fly(BUBBLE, X + face * 20, Y - s * 15, 0, -s * 130, 90);
    if (seek && wet < 36 && ground()) seek = false, want_px = 12;
    if (wet < 36 && ground()) start(want == GO ? WALK : IDLE);
    else if (wet < 12) fall(vx);
}

// ---- digging

static const int16_t stroke[9] = {0, 0, 120, 330, 390, 330, 220, 100, 46};  // 6 pixels

// Down and up it is one stroke of 18 frames for 14 pixels, 256 to a pixel. The
// picture goes by the same clock: while the body goes down, the paw stays where it
// holds on in the earth
static const int16_t pulls[18] = {128, 128, 60, 90, 106, 384, 384, 512, 512, 384, 384, 256, 200, 56, 0, 0, 0, 0};

static bool weary(void) {  // 240 pixels with good courage, 160 without
    return dug % 400 >= 240;
}
static int beat_step(bool* bite) {  // what he moves in this frame; bite: the claws go in
    static const int16_t frames[3] = {18, 12, 32};
    const int was = beat >> 4, speed = !weary() ? 16 : was < 3 && beat_is == STROKE ? 8 : 12;  // tired: the next one costs him most
    const int move  = beat_is == STROKE ? pulls[was] * speed / 16 : 0;
    beat += speed;
    *bite = beat_is == STROKE && was < 3 && beat >> 4 >= 3;
    if (beat_is == TOSS && beat >> 4 >= 22) crumbs = 0;
    if (beat >> 4 < frames[beat_is]) return move;
    beat = 0;
    if (beat_is != STROKE) {
        beat_is = STROKE;
        return move;
    }
    if (crumbs < 8) crumbs++;
    if (--beats_left > 0) arm_side = -arm_side;
    else if (crumbs >= 7) beats_left = 5 + rnd(4), beat_is = TOSS, arm_side = -arm_side;
    else beats_left = 4 + rnd(5), beat_is = AGAIN;
    return move;
}

static bool bottom(void) {
    return s > 0 ? Y >= WORLD_H - 2 || cave_ledge(X, Y) : Y <= 1;
}
static bool stroke_sound(void) {
    if (t % 9 != 2) return false;
    sound_event(SOUND_DIG);
    return true;
}
// Water that came with him out of a lake: the earth drinks it, and he throws some
// of it out. Else he digs on in a blue tube and nobody sees what he does
static void drain(void) {
    if (hards(-21, -19, 0, 8) + hards(19, 21, 0, 8) < 36) return;  // still in the lake
    for (int i = 0; i < 40; i++) {
        const int dx = rnd(37) - 18, up = rnd(52) - 6;
        if (at(dx, up) != G_WATER) continue;
        put(G_AIR, dx, up);
        if (i % 8 == 0) fly(DROP, X + dx, Y - s * up, rnd(240) - 120, -s * (200 + rnd(300)), 60);
    }
}
static void down_step(void) {
    const int p = t % 9, side = arm_side * (turned < 0 ? -1 : 1);  // on the screen
    bool      bite = false;
    const int move = stuck > 0 ? 0 : beat_step(&bite), k = beat >> 4;
    const bool out = deep < 44;  // over the edge
    if (wet > 0 || at(-5, -2) == G_WATER || at(5, -2) == G_WATER) drain();
    if (bite) sound_event(SOUND_DIG);
    if (stuck > 0) stroke_sound();
    else if (beat_is == STROKE && weary() && k == 2 && rnd(2)) fly(DROP, X + side * 10, Y - s * 4, side * (150 + rnd(120)), -s * 220, 40);  // sweat
    else if (beat_is == STROKE && k >= 5 && k < 11) {  // past his side, off the paw
        throw_clods(out ? 3 : 1, side * (10 + k / 2), k - 4, side * 40, 90, out ? 520 : 380, out || (k & 1));
        throw_clods(1, side * (9 + k / 2), k + 2, -side * 30, 110, 480, false);
        if (k & 1) throw_clods(1, side * 12, k, -side * 60, 120, 420, false);
    } else if (beat_is == STROKE && k >= 12 && k < 15) throw_clods(out ? 2 : 1, -side * 9, 24, side * 30, 70, 420, out);  // and his foot sends it on
    else if (beat_is == TOSS && k >= 6 && k < 22) throw_clods(2, (k / 3 & 1 ? 5 : -5), 5, (k / 3 & 1 ? 260 : -260), 120, 160, false);
    if (stuck > 0 && sink > 0) {  // not deep enough for a tunnel: on foot
        stuck = sink = 0;
        carve_room();
        start(WALK);
        return;
    }
    if (stuck > 0) {
        stuck++;
        look_around(stuck - 2);
        if (p == 4) sparks(t / 9 & 1 ? 7 : -7, -1);
        if (stuck < 46) return;
        stuck = 0;
        const bool deeper = s > 0 ? Y > best + 4 : Y < best - 4;
        if (deeper) best = Y, fails = 0;
        path_tight = 1;
        bool way   = want_px < 0 && ++fails <= 6 && find_way();
        path_tight = 9;
        if (want_px < 0 && fails <= 6 && !way) way = find_way();
        if (!way) {
            done(LOOK);
            badger_say("?", 1);
        }
        return;
    }
    fy += move;
    while (fy >= 256) {
        fy -= 256;
        if (bottom()) {
            done(HAPPY);
            return;
        }
        if (stones(-8, 8, -2, -1) >= 5) {
            stuck = 1, fy = 0;
            return;
        }
        if (rnd(2)) wander(&rough_l, -1, 4), wander(&rough_r, -1, 4);
        static const int8_t wide[6] = {14, 14, 13, 11, 8, 5};
        for (int i = 0; i < 6; i++)
            for (int dx = -wide[i] - rough_l; dx <= wide[i] + rough_r; dx++) carve(dx, -i, dx == -wide[i] - rough_l || dx == wide[i] + rough_r);
        Y += s, deep++, worn++, dug++;
        if (sink > 0) {
            if (--sink == 0) {
                carve_room();
                start(SIDE);
                return;
            }
        } else if (want_px > 0 && --want_px == 0) {
            done(LOOK);
            return;
        }
        if (solids(-7, 7, -5) + solids(-7, 7, -6) + solids(-7, 7, -8) < 4) {
            fall(0);
            vy = 200;
            return;
        }
    }
}
static void cut_side(int d) {
    if (rnd(2)) wander(&rough_l, -1, 3);
    const int top = 21 + rough_l;
    for (int up = 0; up <= top; up++) {
        const int far = 16 - size(up - 9) / 3;
        for (int i = far - 4; i <= far; i++) carve(d * i, up, up == top);
    }
}
static void side_dig_step(void) {
    const int p = t % 9, d = want_dir;
    if (want != DIG_SIDE) {
        done(LOOK);
        return;
    }
    if (stroke_sound() && stuck == 0) {
        throw_clods(6, -d * 9, 5, -d * 330, 200, 150, true);
        throw_clods(3, d * 10, 6, -d * 200, 200, 250, false);
    }
    if (stuck > 0) {
        stuck++;
        if (p == 4) sparks(d * 13, 6);
        if (stuck > 46) {
            stuck = 0;
            done(LOOK);
        }
        return;
    }
    fx += stroke[p];
    while (fx >= 256) {
        fx -= 256;
        const int a = d > 0 ? 8 : -13;
        if (X + d < 14 || X + d > WORLD_W - 15 || stones(a, a + 5, 2, 13) >= 8) {
            stuck = 1, fx = 0;
            return;
        }
        cut_side(d);
        X += d, steps_made++, worn++;
        for (int i = 0; i < 4 && solids(-6, 6, 0) >= 3; i++) rise(1);
        pace();
        if (want == NOTHING) return;
        follow_ground();
        if (!ground()) {
            fall(d * 120);
            return;
        }
        const int b = d > 0 ? 9 : -22;
        if (hards(b, b + 13, 3, 12) < 12) {  // a cave: on foot
            start(WALK);
            return;
        }
    }
}
// Along the way that find_way() found. He holds on to the walls
static void way_step(void) {
    const int from = path[path_at], p = t % 9;
    const int dx = from == FROM_LEFT ? 1 : from == FROM_RIGHT ? -1 : 0, up = from == FROM_BELOW ? 1 : from == FROM_ABOVE ? -1 : 0;
    const int pose = dx != 0 ? SIDE : up > 0 ? UP : DOWN;
    if (act != pose) start(pose);
    if (path_t == 0) path_x += dx * 8, path_y -= s * up * 8;
    if (dx != 0) face = dx;
    bool bite = false;
    const int move = dx != 0 ? stroke[p] : beat_step(&bite);
    if (dx != 0 ? stroke_sound() : bite) throw_clods(dx != 0 ? 3 : 5, -dx * 9, up > 0 ? 2 : 8, -dx * 300, 150, up > 0 ? 0 : 200, true);
    if (bite) sound_event(SOUND_DIG);
    if (++path_t > 80 || hards(-20, 20, -2, 22) < 8) {  // it goes wrong: from here, again
        path_n = 0;
        fall(0);
        return;
    }
    fx += move;
    while (fx >= 256) {
        fx -= 256;
        if (dx != 0) {
            if (X + dx < 14 || X + dx > WORLD_W - 15) {  // the end of the world is not on the grid
                path_x = X;
                break;
            }
            cut_side(dx);
            X += dx, steps_made++;
        } else {
            for (int i = -13; i <= 13; i++) carve(i, up > 0 ? 19 - size(i) / 5 : size(i) / 5 - 4, false), carve(i, up > 0 ? 18 - size(i) / 5 : size(i) / 5 - 3, false);
            Y -= s * up, worn++;
        }
        if (X == path_x && Y == path_y) break;
    }
    if (X == path_x && Y == path_y) {
        path_t = 0;
        if (++path_at >= path_n) path_n = 0, start(DOWN);
    }
}

// ---- every frame

// Nothing to tunnel into: no wall near, the sky above, and no stone to stand on
static bool open_ground(int d) {
    return hards(d > 0 ? 8 : -40, d > 0 ? 40 : -8, 4, 11) < 20 && hards(-6, 6, 18, 60) == 0 && stones(-8, 8, -36, -1) < 5;
}
static void idle_step(void) {
    if (want == GO) {
        start(WALK);
        return;
    }
    if (want == DIG_SIDE) {
        start(WALK);
        if (!sunk && open_ground(want_dir)) sunk = true, sink = 34, start(PLUNGE);
        return;
    }
    if (want == DIG_DOWN) {
        start(digging ? DOWN : PLUNGE);
        return;
    }
    if (tempo > 0 || cheer > 0) {
        if (mood != DANCE) set_mood(DANCE, 0), squash = 190, squash_v = 0, shown = sat = 0;
        mood_t = cheer > 0 ? 1 : 0, bored = 0;
        if (cheer > 0) cheer--;
        return;
    }
    if (mood == DANCE) {  // and he sits down again
        if (mood_t == 0 && seats() > 0) sat = shown = 0, squash = 220, set_mood(SIT, 0);
        else set_mood(STILL, 60);
        return;
    }
    bored++;
    if (mood == SLEEP) {
        if (tick % 70 == 0) fly(ZED, X + face * 14, Y - s * 18, 0, -s * 70, 110);
        return;
    }
    if (mood == SIT) {
        sat++;
        const int room = sat % 16 == 0 ? seats() : shown > 0 ? 2 : 1;
        if (room == 0) {  // the world around him is another one
            squash = 200, set_mood(STILL, 100);
            return;
        }
        if (room < 2) shown = 0;
        else if (shown > 0 || sat > 40) shown++;
        if (shown == 8) squash = 236, dust(5);
        if (sat > 90 * FPS) set_mood(SLEEP, 0);
        return;
    }
    if (mood == TIRED && mood_t % 60 == 20) fly(DROP, X + face * 4, Y - s * 22, face * (150 + rnd(120)), -s * 260, 60);
    if (--mood_t > 0) return;
    const bool room = seats() > 0;
    if (!room && den > 0 && den < 5 && bored > 6 * FPS) {  // stone, or wet feet: somewhere else, two times each way
        if (den == 3) face = -face;
        den++, bored = 3 * FPS;
        want = GO, want_dir = face, want_px = 45;
        return;
    }
    if (!room && den == 0 && bored > 6 * FPS) {
        den = 1, bored = 3 * FPS;
        make_den();
        start(SHAKE);
        return;
    }
    if (mood == TIRED || (mood == STILL && bored > 7 * FPS && room)) {
        sat = shown = 0, squash = 220, set_mood(SIT, 0);
        return;
    }
    if (worn > 150 && room) {
        worn = 0, squash = 210, set_mood(TIRED, 330);
        return;
    }
    if (bored > 22 * FPS) {
        set_mood(SLEEP, 0);
        return;
    }
    if (mood != STILL) {
        set_mood(STILL, 60 + rnd(150));
        return;
    }
    const int r = rnd(10);
    if (r < 3) set_mood(SNIFF, 90);
    else if (r < 6 || !room) set_mood(LOOK, 80 + rnd(60));
    else if (r < 8) set_mood(SCRATCH, 84);
    else face = -face, set_mood(STILL, 50);
}
static void turn_to(int* now, int to, int speed) {
    *now += *now < to ? (to - *now < speed ? to - *now : speed) : (*now - to < speed ? to - *now : -speed);
}
static void look_at_him(void) {
    const int y = Y - s * 7;
    int       go = (y - 150) * 2;
    if (go > y - 124) go = y - 124;
    if (go < 0) go = 0;
    if (go != looked) demo_look(looked = go);
}

static char said[64];
static int  said_n, said_t;

void badger_step(void) {
    tick++;
    g = grains_gravity_now();
    bits_step();
    if (!here) return;
    wonder();
    if (said_n > 0 && ++said_t > 180 + said_n * 2) said_n = 0;
    t++;
    if (g != 0 && g != s) {  // his box stays where it is, his feet go to the other end
        Y -= s * 14;
        s = g;
        Y = Y < 0 ? 0 : Y >= WORLD_H ? WORLD_H - 1 : Y;
        lag = 0, path_n = 0, best = s > 0 ? 0 : WORLD_H;
        mood = mood == SLEEP ? STILL : mood;
        fall(0);
    }
    turn_to(&turned, face * 256, 64);
    turn_to(&rolled, s * 256, 22);
    duck();
    hat_up += hat_on ? -(hat_up > 0) : hat_up < 10;
    squash_v += (256 - squash) / 5, squash_v -= squash_v / 3, squash += squash_v;
    if (size(squash - 256) < 6 && size(squash_v) < 4) squash = 256, squash_v = 0;
    lag -= lag / 4 + (lag > 0) - (lag < 0);

    if (path_n == 0 && rescue()) {
        fall(0);
        look_at_him();
        return;
    }
    if (!waits()) push_sand();
    wet = 0;
    for (int up = 1; up <= 13; up += 2)
        for (int dx = -8; dx <= 8; dx += 4) wet += at(dx, up) == G_WATER;
    wet = wet * 100 / 35;
    const bool loose = act == IDLE || act == WALK || act == SHAKE || act == WAKE || act == PLUNGE || act == CROUCH;
    if (loose) unbury();
    if (g == 0 && (act == IDLE || act == WALK || act == SHAKE || act == WAKE) && want != DIG_DOWN) {
        fall(0);
        vy = -70;
    } else if (g != 0 && wet > (ground() ? 60 : 50) && (act == IDLE || act == WALK || act == SHAKE || act == WAKE || (act == AIR && vy >= 0)) && want != DIG_DOWN) {
        if (act == AIR && vy > 400) {
            for (int i = 0; i < 24; i++) fly(DROP, X + rnd(25) - 12, Y - s * 14, rnd(500) - 250, -s * (200 + rnd(500)), 60);
            sound_event(SOUND_LAND);
        }
        mood = STILL, bored = 0;
        start(SWIM);
    } else if (loose && g != 0 && !ground()) {
        const int was = Y, was_lag = lag;
        follow_ground();
        if (!ground()) {
            Y = was, lag = was_lag;
            fall(0);
        }
    }
    if (waits()) t--;
    else if (path_n > 0) way_step();
    else switch (act) {
        case IDLE: idle_step(); break;
        case WALK: walk_step(); break;
        case AIR: air_step(); break;
        case SWIM: swim_step(); break;
        case DOWN: down_step(); break;
        case UP: start(DOWN); break;
        case SIDE: side_dig_step(); break;
        case CROUCH:
            squash = 256 - (t < 8 ? t * 7 : 56), squash_v = 0;
            if (t < 11) break;
            fall(want == GO ? want_dir * 200 : 0);
            vy = -690, squash = 300;
            dust(5);
            break;
        case PLUNGE:
            if (want != DIG_DOWN && sink == 0) start(IDLE);
            else if (t == 17) {  // into his paws
                for (int i = 0; i < 3; i++) fly(DROP, X + rnd(3) - 1, Y - s * 18, rnd(80) - 40, s * 60, 12);
            } else if (t >= PLUNGE_END) {
                start(DOWN), digging = want == DIG_DOWN, deep = 0, rough_l = rough_r = 0;
                squash = 216, squash_v = 0;
                dust(10);
            }
            break;
        case ROUND:
            if (t > 66 || (mood == HAPPY && t > 84)) carve_room(), start(SHAKE), squash = 210, squash_v = 0, crumbs = 0, dust(8);
            break;
        case SHAKE:
            if (t < 26 && t % 3 == 0) throw_clods(2, rnd(21) - 10, 15, 0, 420, 150, rnd(3) == 0);
            if (t > 34) start(IDLE);
            break;
        case WAKE:
            if (t == 1) squash = 180;
            if (t > 24) start(SHAKE), set_mood(STILL, 60);
            break;
    }
    look_at_him();
}

// ---- his picture: put together on a small sheet, then on the screen

#define SHEET_W 72
#define SHEET_H 62
#define MID     34  // his middle and his feet there
#define FEET    44
static bool upside;  // place() turns the parts over: what is drawn for going down also goes up
static char sheet[SHEET_H][SHEET_W];

static struct {
    int x, up, wide, high, tilt;  // 256: as drawn; tilt: down to the front
    bool ripple, planted;         // planted: the feet stay down when he tilts
    int  seat_x, seat_y;          // on the sheet: where she can sit
} how;

static int wide(const Part* part) {  // without what was drawn around it
    return (int)strlen(part->row[0]) - part->left - part->right;
}
static char pixel(const Part* part, int w, int c, int r) {
    return c < -part->left || r < -part->above || c >= w + part->right || r >= part->n + part->below ? '.' : part->row[r][c + part->left];
}
static bool empty(const Part* part, int w, int c, int r) {
    const char k = pixel(part, w, c, r);
    return k == '.' || k == ',';
}
// A part with a line around it. far: it is on his other side
static void place(const Part* part, int x, int y, bool mirror, bool far) {
    const int w = wide(part), over = upside ? part->n - 1 : 0;
    for (int r = -1 - part->above; r <= part->n + part->below; r++) {
        const int top = y + (upside ? over - r : r);
        if (top < 0 || top >= SHEET_H) continue;
        for (int c = -1 - part->left; c <= w + part->right; c++) {
            const int  i = mirror ? w - 1 - c : c;
            const char k = pixel(part, w, c, r);
            if (k == ',' || x + i < 0 || x + i >= SHEET_W) continue;
            if (k != '.') sheet[top][x + i] = far && k == 'f' ? 's' : k;
            else if (!empty(part, w, c - 1, r) || !empty(part, w, c + 1, r) || !empty(part, w, c, r - 1) || !empty(part, w, c, r + 1)) sheet[top][x + i] = 'o';
        }
    }
}
static void place_head(const Part* part, int x, int y) {
    place(part, x, y, false, false);
    how.seat_x = x + part->seat_x, how.seat_y = y + part->seat_y;
    if (!hat_on && hat_up >= 10) return;
    const int down = act == IDLE && mood == SLEEP ? 4 : 2;  // over his eyes
    char      ears[6][SHEET_W];
    const bool side = part->seat_x < 8;  // then one ear is enough
    const int  near = how.seat_x - (side ? 1 : 4), other = side ? SHEET_W : how.seat_x + 4;
    how.seat_x += side * 2;
    memcpy(ears, sheet[y - 1], sizeof(ears));
    place(&hat, how.seat_x - 7, how.seat_y + down - hat.n + 1 - hat_up, false, false);
    for (int r = 0; r < 6; r++)
        for (int c = x - 1; c < x + 20; c++)
            if ((c <= near || c >= other) && (ears[r][c] != '.' || (!side && size(c - how.seat_x) > 7))) sheet[y - 1 + r][c] = ears[r][c];
    if (hat_on) how.seat_y += down - hat.n - 1;
    else how.seat_x -= side * 2;
}
// The whole animal from the side. Legs: phase 0 to 5, or less than 0 for "no leg"
static void from_side(const int legs[4], int high, const Part* face_part, int hx, int hy, const Part* tail_part, int tail_y) {
    const int x = MID - 12, y = FEET - 16 - high;
    static const int8_t hip[4] = {0, 12, 4, 15};  // hind, front; far: hind, front
    const int lift = high > 1 ? high - 1 : 0;
    for (int i = 3; i >= 2; i--)
        if (legs[i] >= 0) place(leg[legs[i]], x + hip[i], FEET - 7 - lift, false, true);
    place(tail_part, x - 7, y + tail_y, false, false);
    place(&body, x, y, false, false);
    for (int i = 0; i < 2; i++)
        if (legs[i] >= 0) place(leg[legs[i]], x + hip[i], FEET - 7 - lift, false, false);
    place_head(face_part, x + 12 + hx, y - 10 + hy + low);
}

// What is on: the sun goes down behind a purple grid that comes nearer
static void television(int x, int y) {
    static const char sun[4][11] = {"....YY....", "...YYYY...", "..OOOOOO..", "..pppppp.."};
    place(&tv, x, y, false, false);
    const unsigned n = (unsigned)shown;
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 10; c++) {
            char k = 'u';
            if (n < 30) k = n > 20 && r == 3 && c > 29 - (int)n && c < (int)n - 20 ? 'w' : 'u';  // it warms up
            else if (r < 4) {
                k = sun[r][c];
                if (k == '.') k = (r == 0 && c == 1) || (r == 1 && c == 8 && n / 40 % 3 != 0) ? 'a' : 'u';
            } else if (r == 4) k = 'a';
            else if ((n / 12 + (unsigned)r) % 2 == 0) k = 'o';
            else k = c == 4 || c == 5 || c == (r == 5 ? 2 : 1) || c == (r == 5 ? 7 : 8) ? 'o' : 'u';
            if (n >= 30 && n % 97 < 14 && r == (int)(n % 97) / 2) k = k == 'u' ? 'o' : k == 'o' ? 'a' : 'w';  // a bar rolls by
            sheet[y + 2 + r][x + 2 + c] = k;
        }
}
enum { ON_GROUND, ON_TV, AT_BROW, AT_EAR };
static void sitting(int arm_is, int frame, const Part* face_part, int hx, int hy) {
    const int  x = MID - 8, y = FEET - 21;
    const bool on = arm_is == ON_TV && shown >= 8;  // else it still falls, in front of him
    place(&sit_tail, x - (on ? 19 : 9), FEET - 14, false, false);
    if (on && shown > 60) {  // and out from behind him comes his home computer
        const int low_yet = shown < 75 ? 75 - shown : 0;
        place(&home, x + 12, y - 9 + low_yet, false, false);
        place(&hold, x + 23, y - 1 + low_yet, false, false);
    }
    place(&sit_far, x + 12, FEET - 5, false, true);
    place(&sit_body, x, y, false, false);
    const int tap = on && sat % 300 > 180 && sat / 15 & 1;  // his foot goes with the music
    place(&sit_leg, x + 11, FEET - 12 - tap, false, false);
    if (arm_is == ON_TV && !on) place(&sit_hand, x - 2, FEET - 17, false, false);
    if (arm_is == ON_TV) television(x - 13, FEET - 12 - (on ? 0 : (64 - shown * shown) / 3));
    if (on) place(&sit_arm, x - 12, FEET - 25, false, false);
    else if (arm_is == ON_GROUND || arm_is == AT_BROW) place(&sit_hand, x - 2, FEET - 17, false, false);
    place_head(face_part, x + hx, y - 12 + hy);
    if (arm_is == AT_BROW) place(&wipe, x + 13 - frame, y - 8 + hy, false, false);
    if (arm_is == AT_EAR) place(&wipe, x - 9 + frame, y - 9 + hy, true, false);
}

static void lying(int up) {  // up: he lifts his head
    place(&lie_body, MID - 19, FEET - 12, false, false);
    place(&lie_paw, MID + 7 - up, FEET - 3, false, false);
    place_head(&head, MID - 1, FEET - 16 - up);
    place(&lie_tail, MID - 21, FEET - 7, false, false);
}

// The arms, as far as they are: the earth moves while one goes down, and the other comes back
static const Part* digging_arm(int frame) {
    static const int8_t order_of[18] = {0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 1, 1, 1, 0, 0, 0, 0};
    return arm[order_of[frame % 18]];
}

// ---- The shaft. A stroke has eight pictures, for the right arm; mirrored for the left

// A part so far to the right of his spine, or the same on his left
static void place_at(const Part* part, int dx, int up, bool left) {
    const int w = wide(part), x = left ? MID - dx - w + 1 : MID + dx;
    place(part, x, upside ? FEET - 28 + up - part->n + 1 : FEET - up, left, false);
}
static void place_arm(int picture, int up, bool left) {  // up: of his shoulder
    const Part* a = dig_arm[picture];
    place_at(a, 8 - a->seat_x, up + a->seat_y, left);
}
enum { UPRIGHT, CURLS, TILTS, WHIPS };  // CURLS: the root is on its way there, the tip is still behind
typedef struct {
    const Part* back;
    int8_t      top, rump;      // where it begins; how far his rump is to the side of that arm
    const Part* head;
    int8_t      hx, hy;         // to the arm that works; down
    const Part* ear;
    int8_t      tail, tail_to;  // 1: to that arm
    const Part *hind, *other;   // on the side of that arm, and the other one
    int8_t      near, far;      // his shoulders, forward
} Beat;
static const Beat beats[8] = {
    {&back_long, 28, -3, &crown, 1, 1, &ear_back, TILTS, -1, &hind_brace, &hind_tuck, 3, -2},
    {&back_short, 24, 0, &crown_low, 1, 1, &ear_flop, CURLS, 1, &hind_brace, &hind_brace, 2, 0},
    {&back_short, 25, 0, &crown_low, 1, 0, &ear_flop, UPRIGHT, 1, &hind_brace, &hind_brace, 1, 0},
    {&back, 27, 0, &crown_turn, 0, 0, &ear_out, TILTS, 1, &hind_brace, &hind_half, 0, 0},
    {&back, 27, 0, &crown_turn, 0, -1, &ear_out, WHIPS, 1, &hind_tuck, &hind_kick, -1, 1},
    {&back, 27, 0, &crown, 0, -1, &ear_back, WHIPS, 1, &hind_tuck, &hind_half, -2, 1},
    {&back, 28, 0, &crown, 0, 0, &ear_back, TILTS, 1, &hind_brace, &hind_tuck, -3, 2},
    {&back_long, 28, -3, &crown, -1, 0, &ear_back, TILTS, 1, &hind_brace, &hind_brace, -2, 3},
};
static void earth_on_head(int hx, int hy, int n) {
    static const int8_t place_of[8][2] = {{-2, 2}, {3, 1}, {0, 4}, {-5, 3}, {4, 4}, {1, 1}, {-3, 5}, {6, 3}};
    for (int i = 0; i < n; i++) {
        const int x = MID + hx + place_of[i][0], y = FEET - 8 + hy + place_of[i][1] - (hat_on ? 1 : 0);
        sheet[y][x] = 'e', sheet[y][x + 1] = i & 1 ? 'E' : 'e';
        if (i % 3 == 0) sheet[y - 1][x] = 'E';
    }
}
static void shaft(const Beat* b, int arm_near, int arm_far, bool left) {
    const bool deep_in = weary();
    const int  near = deep_in && b->near > 0 ? b->near + 1 : b->near, far = deep_in && b->far > 0 ? b->far + 1 : b->far;
    const int  hx = left ? -b->hx : b->hx, hy = b->hy + (deep_in ? 1 : 0);
    const Part* ear = deep_in && b->ear == &ear_out ? &ear_flop : b->ear;
    place_arm(arm_far, 13 - far, !left);
    place_arm(arm_near, 13 - near, left);
    place_at(b->back, -(wide(b->back) / 2), b->top, left);
    place_at(&shoulder, 3, 18 - far, !left);
    place_at(&shoulder, 3, 18 - near, left);
    place_at(b->hind, 3 + b->rump, b->top - 8 + b->hind->n, left);
    place_at(b->other, 3 - b->rump, b->top - 8 + b->other->n, !left);
    static const struct {
        const Part* part;
        int         root;
    } tails[4] = {{&tail_top, 5}, {&tail_curl, 6}, {&tail_lean, 5}, {&tail_whip, 6}};
    const Part* behind = tails[b->tail].part;  // on his rump, over it: we look at his back
    const bool  away   = left != (b->tail_to < 0);
    place_at(behind, (away == left ? b->rump : -b->rump) - tails[b->tail].root, b->top - 7 + behind->n, away);
    if (b->head == NULL) return;
    const int high = 8 - hy, ear_up = high + ear->n - 4;
    place_at(b->head, -8 + b->hx, high, left);
    if (hat_on || hat_up < 10) place(&hat_above, MID - 7 + hx, FEET - 9 + hy - hat_up, false, false);
    place_at(ear, 4 + b->hx, ear_up, left);
    place_at(ear, 4 - b->hx, ear_up, !left);
    how.seat_x = MID, how.seat_y = FEET - 14;  // in his neck
}
static int stroke_picture(int k) {
    static const int8_t of[18] = {0, 0, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 7};
    return of[k];
}
static void digging_down(void) {
    static const int8_t back_again[8] = {8, 8, 9, 9, 10, 10, 11, 11};  // the other arm, meanwhile
    const bool left = arm_side < 0;
    const int  k = beat >> 4;
    if (stuck > 0) {  // on stone: quick and short
        const bool other = t / 9 & 1;
        shaft(&beats[t % 9 < 4 ? 1 : 2], t % 9 < 4 ? 1 : 2, 11, other);
        how.x = t % 9 == 4 ? 1 : 0;
    } else if (beat_is == STROKE) {
        const int p = stroke_picture(k);
        shaft(&beats[p], p, back_again[p], left);
        earth_on_head(left ? -beats[p].hx : beats[p].hx, beats[p].hy, crumbs);
    } else if (beat_is == AGAIN) {  // the same arm once more, round and quick
        static const int8_t round[6] = {7, 8, 9, 10, 11, 11};
        Beat b = beats[k < 4 ? 6 : k < 8 ? 5 : 7];
        b.near = (int8_t)(k < 4 ? -2 : k < 8 ? 0 : 2), b.hx = (int8_t)(k < 8 ? 0 : 1), b.far = 0;
        shaft(&b, round[k / 2], 8, left);
        earth_on_head(left ? -b.hx : b.hx, b.hy, crumbs);
    } else {  // stops, draws in his head, and there goes the earth
        static const Part* const ears_of[2] = {&ear_flop, &ear_back};
        Beat       b  = beats[1];
        const bool to = k >= 6 && k < 26 && (k / 3 & 1);
        b.near = b.far = (int8_t)(k < 6 || k >= 28 ? 1 : -1);
        if (k >= 6 && k < 26) b.head = &crown_turn, b.hx = 1, b.ear = ears_of[k / 2 & 1], b.hy = -1, b.tail = k / 3 & 1 ? TILTS : UPRIGHT;
        shaft(&b, 1, 1, to);
        if (k < 22) earth_on_head(to ? -b.hx : b.hx, b.hy, (crumbs * (22 - k) + 21) / 22);
    }
}
// In the air he keeps his head down when there is more to dig: the paws are out already
static void diving(void) {
    Beat b = beats[0];
    b.hind = b.other = t / 5 & 1 ? &hind_kick : &hind_tuck, b.hx = 0, b.near = b.far = 2;
    b.back = &back, b.top = 27, b.tail = t / 4 & 1 ? TILTS : UPRIGHT;
    shaft(&b, t / 5 & 1 ? 0 : 11, t / 5 & 1 ? 11 : 0, false);
    earth_on_head(0, b.hy, crumbs);
}
// He stops, and looks back up at us, round his shoulder
static void looking_round(void) {
    Beat b = beats[t < 5 ? 1 : 3];
    const int up = t < 10 ? 0 : t < 15 ? 1 : 2, wag = t > 34 ? t / 6 % 4 : 0;
    b.near = b.far = (int8_t)(t < 5 ? 2 : 0), b.hind = b.other = &hind_brace;
    b.tail = (int8_t)(wag == 1 || wag == 3 ? TILTS : UPRIGHT), b.tail_to = (int8_t)(wag == 1 ? 1 : -1);
    if (t >= 10) b.head = NULL;
    else if (t >= 5) b.head = &crown_turn, b.ear = &ear_out;
    shaft(&b, t < 5 ? 1 : 8, t < 5 ? 1 : 11, false);
    if (t < 10) return;
    if (t < 15) place_head(&head_rest, MID - 6, FEET - 11 - up);
    else place_head(&over_shoulder, MID - 3, FEET - 15 - (t < 18 ? 2 : 0) + (mood == HAPPY && t > 40 ? t / 6 & 1 : 0));
    how.seat_x = MID, how.seat_y = FEET - 16;
}
// Up to us, on his hind legs: so he begins
static void upright(const Part* face_part, int hy, int rub_at) {  // rub_at: which paw is over the other; less than 0: they hang
    place_at(&tail_lean, 4, 17, false);
    place_at(&stand_belly, -10, 17, false);
    place_at(&stand_foot, 2, 3, false);
    place_at(&stand_foot, 2, 3, true);
    if (rub_at < 0) place_at(&stand_arm, 6, 17, false), place_at(&stand_arm, 6, 17, true);
    else {
        place_at(rub_at ? &rub : &rub_on, 0, 16 - rub_at * 2, !rub_at);
        place_at(rub_at ? &rub_on : &rub, 0, 14 + rub_at * 2, rub_at);
    }
    place_head(face_part, MID - 8, FEET - 33 + hy);
}
// His dance: a picture on each beat, or on each half when the music is fast. What
// is drawn for the right is turned over for the left
enum { HIPS, PAWS, STEP_OUT, GROOVE, HALF, BACK, SHADES, KICK, LEFT = 8 };
static void dance_picture(int is, int up) {  // up: he is off the ground so far
    const bool left = is >= LEFT;
    const int  p = is % LEFT, lower = p == GROOVE ? 2 : 0, y = FEET - 35 + lower + low;
    if (p != HALF) place_at(p == HIPS || p == KICK ? &tail_whip : &tail_lean, 4, p == HIPS ? 13 : 18 - lower, p == HIPS);
    if (p != KICK) place_at(&dance_leg, p == STEP_OUT || p == GROOVE ? 4 : 2, 6, false);
    else place_at(&dance_kick, 3, 10, false);
    if (p != HALF) place_at(&dance_leg, p == STEP_OUT ? 1 : p == GROOVE ? 4 : 2, 6, true);
    const Part *right_arm = &dance_out, *left_arm = &dance_out;
    switch (p) {
        case HIPS:
            place_at(&dance_hips, -8, 19, false);
            right_arm = &dance_akimbo, left_arm = &dance_up;
            break;
        case PAWS: right_arm = left_arm = &dance_up; break;
        case BACK: right_arm = left_arm = &dance_up; break;
        case SHADES: right_arm = &dance_shades, left_arm = &dance_akimbo; break;
        case KICK: right_arm = &dance_up; break;
        case HALF:
            place_at(&tail_lean, 2, 16, true);
            place_at(&dance_leg, 3, 6, false);
            place_at(&dance_side, -8, 19, false);
            place_at(&dance_out, 1, 18, false);
            place_head(&head_happy, MID - 8, FEET - 32 + low);
            break;
        default: break;
    }
    if (p != HALF) {
        if (p != HIPS) place_at(p == BACK ? &dance_back : &dance_body, -9, 19 - lower, false);
        if (p == BACK) place_at(&tail_top, -5, 21, false);
        // the shoulder of each is in its lower left corner, but akimbo
        const bool high = p != SHADES;
        for (int i = 0; i < 2; i++) {
            const Part* a = i ? left_arm : right_arm;
            if (a == &dance_shades) continue;
            place_at(a, p == HIPS && i == 0 ? 10 : a == &dance_akimbo ? 7 : 5, (a == &dance_akimbo ? 17 : 13 + a->n) - lower, i == 1);
        }
        place_head(p == SHADES ? &head_cool : p == BACK ? &nape : p == GROOVE || p == HIPS ? &head_front : &head_front_happy, MID - 8 + (p == HIPS ? -1 : p == KICK ? -2 : 0), y + (p == BACK ? 1 : 0));
        if (!high) place_at(&dance_shades, 5, 24, false);
    }
    how.up = up, how.wide = left ? -how.wide : how.wide;
}
static void dancing(void) {
    static const uint8_t slow[16] = {HIPS, HIPS + LEFT, HIPS, HIPS + LEFT, GROOVE, STEP_OUT, GROOVE, STEP_OUT + LEFT, HIPS, HIPS + LEFT, HIPS, HIPS + LEFT, HALF, HALF, SHADES, SHADES};
    static const uint8_t mid[16] = {HIPS, HIPS + LEFT, PAWS, PAWS, KICK, KICK + LEFT, HALF, BACK, HIPS, HIPS + LEFT, PAWS, PAWS, HALF, BACK, HALF + LEFT, SHADES};
    static const uint8_t fast[16] = {PAWS, GROOVE, KICK, GROOVE, PAWS, GROOVE, KICK + LEFT, GROOVE, HALF, BACK, HALF + LEFT, PAWS, HIPS, HIPS + LEFT, SHADES, SHADES};
    static const uint8_t hop[16] = {0, 3, 6, 8, 9, 10, 10, 10, 9, 8, 7, 5, 3, 1, 0, 0};  // sixteenths of how high he jumps
    int n, at;  // the picture, and how far in it, 0 to 255
    const int bar = sound_bar(), is = sound_beat();
    if (mood_t > 0 || bar < 0 || is < 0) {  // he cheers, by his own clock
        n = (int)(tick / 22), at = (int)(tick % 22) * 256 / 22;
        dance_picture(n % 4 == 3 ? KICK + (n & 4 ? LEFT : 0) : PAWS, hop[at >> 4] * 9 / 10);
        if (at < 40) how.high = 226, how.wide = how.wide < 0 ? -286 : 286;
        return;
    }
    n = bar * 4 + (sound_step() < 0 ? 0 : sound_step() / 4), at = is;
    if (tempo >= 140) n = n * 2 + (at >> 7), at = at * 2 & 255;
    const int kind = (tempo < 105 ? slow : tempo < 140 ? mid : fast)[n & 15], hard = kind % LEFT == PAWS || kind % LEFT == KICK;
    dance_picture(kind, hop[at >> 4] * (tempo < 105 ? 2 : tempo < 140 ? 3 : 5) * (hard ? 2 : 1) / 10);
    const int press = at < 50 ? (50 - at) / 2 : 0;  // and down on the beat
    how.high = 256 - press, how.wide = how.wide < 0 ? -256 - press : 256 + press;
}
// In the silence, n frames after he moved
static void getting_up(int n) {
    const int hy = n < 4 ? 8 : n < 8 ? 3 : 0;
    how.high = n < 4 ? 180 : n < 8 ? 275 : 256, how.wide = n < 4 ? 280 : 256;
    upright(n < 42 || n > 126 ? &head_front : (n > 70 && n < 77) || (n > 84 && n < 90) ? &head_blink : &head_peer, hy, -1);
}
static void beginning(void) {
    static const int stand[4] = {1, 1, 1, 1};
    if (t < 8) {  // there?
        from_side(stand, 0, &head, 0, t < 3 ? 2 : 4, t & 4 ? &tail : &tail_up, 0);
    } else if (t < 12) upright(&head_front, t < 10 ? 4 : 1, -1), how.wide = t < 10 ? 190 : 256, how.high = t < 10 ? 230 : 270;
    else if (t < 34) {
        const int k = (t - 16) / 3;
        upright(&look_down, t < 16 || t > 18 ? 1 + (k & 1) : 3, t < 14 ? 0 : k & 1);
    } else if (t < 39) {  // down on his heels, the head goes first
        upright(&look_down, 4 + (t - 34), -1);
        how.high = 250 - (t - 34) * 4, how.wide = 270;
    } else {  // off, over, and in
        static const int8_t high[13] = {3, 8, 12, 15, 16, 16, 15, 13, 11, 8, 5, 2, 0};
        const int k = t - 39 > 12 ? 12 : t - 39;
        Beat      b = beats[k < 4 ? 1 : k < 7 ? 3 : 0];
        b.hx = 0, b.near = b.far = (int8_t)(k < 4 ? 0 : k < 7 ? 1 : 3), b.ear = k < 7 ? &ear_flop : &ear_back;
        if (k >= 7) b.back = &back, b.top = 27;
        b.tail = k < 7 ? UPRIGHT : TILTS, b.hind = b.other = k < 4 ? &hind_tuck : k < 9 ? &hind_kick : &hind_tuck;
        shaft(&b, k < 4 ? 8 : k < 7 ? 10 : 0, k < 4 ? 8 : k < 7 ? 10 : 0, false);
        how.up = high[k], how.high = k < 4 ? 200 + k * 14 : 264, how.wide = 256;
    }
}
// Up: the same arms and legs the other way, and the back of his head
static void climbing(void) {
    const bool left = arm_side < 0;
    const int  p = beat_is == STROKE ? stroke_picture(beat >> 4) : beat_is == AGAIN ? 7 : 1;
    static const int8_t back_again[8] = {8, 8, 9, 9, 10, 10, 11, 11};
    Beat b = beats[p];
    b.head = NULL;
    upside = true;
    shaft(&b, p, back_again[p], left);
    upside = false;
    place_head(&nape, MID - 8 + (p < 3 ? (left ? -1 : 1) : 0), FEET - 32 + (p == 1 || p == 2 ? 2 : p == 0 || p == 7 ? 0 : 1));
    how.up = -14;
}

static void pose_parts(void) {
    static const int stand[4] = {1, 1, 1, 1};
    memset(sheet, '.', sizeof(sheet));
    how.x = how.up = how.tilt = 0, how.ripple = how.planted = false;
    how.high = squash, how.wide = 512 - squash;
    const int   breath = (int)(tick / 34 & 1);
    const bool  talks  = said_n > 0 && said_t > 4 && said_t * 2 / 3 < said_n + 8 && (said_t / 6 & 1);
    const Part* eyes   = talks ? &head_happy : &head;
    const Part* front  = talks ? &head_front_happy : &head_front;
    if (act == IDLE || act == CROUCH || act == PLUNGE || act == SHAKE) {
        if (act == PLUNGE) {
            beginning();
            return;
        }
        if (act == SHAKE) {
            how.ripple = t < 26;
            from_side(stand, 0, t < 26 ? &head : front, 0, 0, t / 2 & 1 ? &tail : &tail_up, 0);
            return;
        }
        if (mood == DANCE) {
            dancing();
            return;
        }
        if (mood == SLEEP) {
            how.high += (int)(tick / 40 & 1) * 14;
            lying(0);
            return;
        }
        if (act == CROUCH) {
            from_side(stand, 0, &head_up, 0, 0, &tail_low, 4);
            return;
        }
        if (mood == SIT) {
            const int   k = sat % 900;  // he listens, looks at you, sniffs
            const Part* h = k > 300 && k < 400 ? front : k > 640 && k < 720 ? &head_up : talks ? &head_happy : &head_rest;
            sitting(shown > 0 ? ON_TV : ON_GROUND, 0, h, 0, (int)(tick / 44 & 1));
        } else if (mood == TIRED) {
            const int k = mood_t % 120;  // twice over his brow, then he only pants
            if (k < 72) sitting(AT_BROW, k % 36 < 18 ? k % 36 / 6 : 5 - k % 36 / 6, &head_rest, 0, 3);
            else sitting(ON_GROUND, 0, tick / 9 & 1 ? &head_happy : &head, 0, 3 + (int)(tick / 9 & 1));
        } else if (mood == SNIFF) {
            const int k = 90 - mood_t;
            const bool in = k > 10 && k < 78 && k % 34 < 24 && (k % 8 < 4);  // three quick ones, and he thinks about it
            from_side(stand, breath, in ? &head_sniff : &head_up, k % 34 >= 24 || k < 10 ? 0 : 1, k < 4 || k > 86 ? 1 : 0, &tail, 0);
        } else if (mood == LOOK) {
            from_side(stand, breath, front, 0, breath, &tail, 0);
        } else if (mood == HAPPY) {
            const int k = mood_t / 8 & 3;
            how.up = k == 1 && mood_t > 160 ? 2 : 0;
            from_side(stand, breath, &head_front_happy, 0, k & 1, k & 1 ? &tail_up : &tail, k & 1 ? -2 : 0);
        } else if (mood == SCRATCH) {  // sits and has an itch behind his ear
            const bool quick = mood_t > 14 && mood_t < 74 && mood_t % 40 > 8;
            sitting(AT_EAR, quick ? (int)(tick / 3 & 1) : 0, &head, 0, quick ? (int)(tick / 3 & 1) : 0);
        } else {
            const int wag = tick % 260 < 48 ? (int)(tick % 260 / 8 & 1) : 0;
            from_side(stand, breath, eyes, 0, 0, wag ? &tail_up : &tail, wag ? -1 : 0);
        }
        return;
    }
    if (act == WAKE) {
        lying(t / 4);
        return;
    }
    if (act == WALK) {
        enum { N = sizeof(walk_order) };
        const int p = steps_made * N / 12, k = steps_made / 2, l[4] = {walk_order[p % N], walk_order[(p + N * 2 / 3) % N], walk_order[(p + N / 2) % N], walk_order[(p + N / 6) % N]};
        from_side(l, k % 3 == 1, eyes, 0, k % 3 == 2, k % 6 < 3 ? &tail : &tail_low, k % 6 < 3 ? 0 : 3);
        return;
    }
    if (act == SWIM || (act == AIR && g == 0)) {
        const int k = (int)tick / 6, l[4] = {k % 6, (k + 3) % 6, (k + 3) % 6, k % 6};
        how.tilt = act == SWIM ? -20 : ((int)(tick / 2) % 128 < 64 ? (int)(tick / 2) % 64 - 32 : 32 - (int)(tick / 2) % 64) * 2;
        from_side(l, 0, act == SWIM ? &head_up : eyes, 0, -1, &tail_low, 2);
        return;
    }
    if (act == ROUND) {
        looking_round();
        return;
    }
    if (act == AIR && digging && want == DIG_DOWN && vy >= 0) {
        diving();
        return;
    }
    if (act == AIR) {  // all legs out
        const int k = t / 5 & 1, l[4] = {k ? 3 : 2, k ? 5 : 0, k ? 2 : 3, k ? 0 : 5};
        if (vy > 500) how.high = 256 + (vy - 500) / 24;
        how.tilt = vy < 0 ? vy / 14 : vy / 24;
        from_side(l, 1, vy > 600 ? front : &head_up, 0, 0, vy > 300 ? &tail_up : &tail_low, vy > 300 ? -3 : 3);
        return;
    }
    if (act == DOWN && held > TURNS) {
        getting_up(held - TURNS);
        return;
    }
    if (act == SIDE) {
        const int p = t % 9, l[4] = {p < 5 ? 1 : 2, -1, p < 5 ? 2 : 1, -1};
        how.tilt = 8, how.planted = true;
        how.x    = p > 2 && p < 7 ? face : 0;
        place(digging_arm(t + 9), MID + 6, FEET - 9, false, true);
        from_side(l, 0, held > TURNS ? front : &head, p > 2 && p < 6, 0, p & 2 ? &tail : &tail_up, p & 2 ? 1 : 0);
        place(digging_arm(t), MID + 2, FEET - 8, false, false);
        return;
    }
    if (act == UP) climbing();
    else digging_down();
}
// Pictures of all of him, when an artist drew them: they come in place of the parts,
// movement by movement. How he is squashed, how he jumps and where she sits stays
static int last_of(const uint8_t* from, int n, int frame) {  // each picture has a frame from which it is seen
    while (n > 1 && from[n - 1] > frame) n--;
    return n - 1;
}
static bool whole_there(int what, int picture, bool left) {
    const char(*rows)[SHEET_W + 1] = whole[what] == NULL ? NULL : whole[what][picture];
    if (rows == NULL) return false;
    for (int y = 0; y < SHEET_H; y++)
        for (int x = 0; x < SHEET_W; x++) sheet[y][x] = !left ? rows[y][x] : x <= 2 * MID ? rows[y][2 * MID - x] : '.';
    return true;
}
static void pose(void) {
    pose_parts();
    if (hat_on || hat_up < 10) return;  // it sits on the parts
    static const uint8_t toss[8] = {0, 6, 8, 10, 12, 14, 16, 18}, begin[12] = {0, 8, 12, 16, 19, 22, 25, 34, 39, 43, 46, 50}, round[8] = {0, 5, 10, 15, 18, 34, 40, 46};
    const bool left = arm_side < 0;
    const int  k = beat >> 4;
    if (act == WALK) whole_there(WHOLE_WALK, steps_made / 2 % 6, false);
    else if (act == PLUNGE) whole_there(WHOLE_BEGIN, last_of(begin, 12, t), false);
    else if (act == ROUND) whole_there(WHOLE_STOP, last_of(round, 8, t), false);
    else if (act == UP) whole_there(WHOLE_CLIMB, beat_is == STROKE ? stroke_picture(k) : beat_is == AGAIN ? 7 : 1, left);
    else if (act == AIR && digging && want == DIG_DOWN && vy >= 0 && g != 0) whole_there(WHOLE_DIG, 0, t / 5 & 1);
    else if (act == DOWN) {
        if (stuck > 0) whole_there(WHOLE_DIG, t % 9 < 4 ? 1 : 2, t / 9 & 1);
        else if (beat_is == STROKE) {
            const int p = stroke_picture(k);
            if (whole_there(WHOLE_DIG, p, left)) earth_on_head(left ? -beats[p].hx : beats[p].hx, beats[p].hy, crumbs);
        } else if (beat_is == AGAIN) whole_there(WHOLE_DIG, k < 4 ? 6 : k < 8 ? 5 : 7, left);
        else if (!whole_there(WHOLE_TOSS, last_of(toss, 8, k), false)) whole_there(WHOLE_DIG, 1, k >= 6 && k < 26 && (k / 3 & 1));
    }
}

#define RGB(c) (uint16_t)(((c) >> 8 & 0xF800) | ((c) >> 5 & 0x07E0) | ((c) >> 3 & 0x1F))
static uint16_t colour_of(char c) {
    const unsigned n     = tick % 300 / 6;  // now and then a light goes over his glasses
    const char     light = act == ROUND ? (char)(t > 24 && t < 36 ? '3' - (t - 24) / 4 : '1') : (char)(n < 4 ? '4' - (int)n : '1');  // ping
    if (c >= '1' && c <= '3') c = c == light ? 'w' : 'l';
    switch (c) {
        case 'f': return RGB(0xD6CCC5);
        case 's': return RGB(0xBAA998);
        case 'u': return RGB(0x34182F);
        case 'w': return RGB(0xF9F6FA);
        case 'a': return RGB(0xA25B93);
        case 'p': return RGB(0xE8246E);
        case 'e': return RGB(0x8B614A);
        case 'E': return RGB(0xB4906B);
        case 'O': return RGB(0xE8663C);
        case 'Y': return RGB(0xFCC549);
        case 'h': return RGB(0xE6AA51);
        case 't': return RGB(0xBFB38E);
        case 'v': return RGB(0x8F835F);
        default: return RGB(0x682684);  // the lines, his glasses, the band of the hat
    }
}
#ifdef OWN_GROUND
#define dot(SCREEN, X, Y, COLOUR) ((void)(SCREEN), overlay_dot(X, Y, COLOUR))
#else
static void dot(uint16_t* screen, int x, int y, uint16_t colour) {
    if (x >= 0 && y >= 0 && x < SCREEN_W && y < SCREEN_H) screen[y * SCREEN_W + x] = colour;
}
#endif
static struct {
    int flip, tall, foot;  // foot: the row of his feet in the world
} now;
static void aim(void) {  // how the sheet comes into the world
    pose();
    now.flip = turned * how.wide / 256, now.tall = rolled * how.high / 256;
    int foot = Y * 16 - s * lag - s * how.up * 16;
    // while he rolls over, around his middle
    if (size(rolled) < 256) foot += (s * 256 - rolled) * 7 * 16 / 256 * -1;
    now.foot = foot >> 4;
    if (size(now.flip) < 90) now.flip = now.flip < 0 ? -90 : 90;
    if (size(now.tall) < 110) now.tall = now.tall < 0 ? -110 : 110;
}
static int tilted(int dx, int up) {
    const int soft = how.planted ? (up < 0 ? 0 : up < 5 ? up : 5) : 5, tilt = (now.flip > 0 ? how.tilt : -how.tilt) * soft / 5;
    return dx * tilt / 256;
}
static int waved(int up) {
    return how.ripple ? ((t + up / 4) >> 1 & 1) * 2 - 1 : 0;
}
static char seen_at(int dx, int up) {  // what of the sheet is drawn there
    const int row = FEET - ((up * (65536 / size(now.tall)) + 128) >> 8), col = MID + ((dx * (65536 / now.flip) + 128) >> 8);
    return row < 0 || row >= SHEET_H || col < 0 || col >= SHEET_W ? '.' : sheet[row][col];
}
bool badger_head(int* x, int* y, int* dir) {
    if (!here || s < 0 || rolled < 200) return false;
    aim();
    const int d = now.tall > 0 ? 1 : -1, dx = (how.seat_x - MID) * now.flip / 256;
    int       up = (FEET - how.seat_y) * size(now.tall) / 256;
    if (sheet[how.seat_y][how.seat_x] == '.') {  // just above him, also when he is squashed
        for (int i = 0; i < 4 && seen_at(dx, up) != '.'; i++) up += d;
        for (int i = 0; i < 4 && seen_at(dx, up - d) == '.'; i++) up -= d;
    }
    *x = X + dx + waved(up) + how.x, *y = now.foot - d * up + d * tilted(dx, up), *dir = turned < 0 ? -1 : 1;
    return true;
}
bool badger_screen(float* x, float* y, float* w, float* h) {
    if (!here || s < 0 || rolled < 200 || act != IDLE || mood != SIT || shown < 30) return false;
    aim();
    const float wide = (float)now.flip / 256, high = (float)now.tall / 256;  // the same places as in sitting()
    *x = (float)(X + how.x) + 0.5f + ((float)(MID - 8 - 13 + 2) + 4.5f - MID) * wide;
    *y = (float)(now.foot - demo_camera()) + 0.5f - (10 - 3.f) * high;
    *w = 10 * (wide < 0 ? -wide : wide), *h = 7 * (high < 0 ? -high : high);  // on his head, it is too
    return *w > 5 && *h > 3.5f && *x > 8 && *y > 6 && *x < SCREEN_W - 8 && *y < SCREEN_H - 6;
}
static void draw_him(uint16_t* screen, int camera) {
    aim();
    const int flip = now.flip, tall = now.tall, foot = now.foot - camera;
    const int w = (SHEET_W - 1 - MID) * size(flip) / 256, up1 = FEET * size(tall) / 256, up0 = -(SHEET_H - 1 - FEET) * size(tall) / 256;
    const int to_x = 65536 / flip, to_y = 65536 / size(tall), d = tall > 0 ? 1 : -1;  // as in seen_at()
    int16_t   below[2 * SHEET_W * 2];  // tilted, the rows may leave a gap: it gets the colour of the upper one
    for (int i = 0; i < 4 * SHEET_W; i++) below[i] = INT16_MIN;
    for (int up = up0; up <= up1; up++) {
        const int row = FEET - ((up * to_y + 128) >> 8);
        if (row < 0 || row >= SHEET_H) continue;
        const int wave = waved(up);
        for (int dx = -w; dx <= w; dx++) {
            const int col = MID + ((dx * to_x + 128) >> 8);
            if (col < 0 || col >= SHEET_W || sheet[row][col] == '.') continue;
            const int x = X + dx + wave + how.x, y = foot - d * up + d * tilted(dx, up);
            uint16_t  c = colour_of(sheet[row][col]);
#ifndef OWN_GROUND  // there the FPGA does it
            if (grains_at(x, y + camera) == G_WATER) c = (uint16_t)(((c & 0xF7DE) >> 1) + (0x22D6 >> 1 & 0x7BEF));
#endif
            dot(screen, x, y, c);
#ifdef OWN_GROUND
            body_dot(x, y + camera);
#endif
            int16_t* was = &below[dx + 2 * SHEET_W];
            if (how.planted && *was == y + 2 * d) dot(screen, x, y + d, c);
            *was = (int16_t)y;
        }
    }
}

void badger_say(const char* text, size_t len) {
    said_n = 0, said_t = 0;
    for (size_t i = 0; i < len && said_n < (int)sizeof(said) - 1; i++) said[said_n++] = text[i] >= 32 && text[i] < 127 ? text[i] : ' ';
    said[said_n] = '\0';
}
static bool text_there(int x, int y, int w, int h) {
    for (int r = y / 8; r <= (y + h) / 8; r++)
        for (int c = x / 8; c <= (x + w) / 8; c++)
            if (r >= 0 && c >= 0 && term_at(c, r) != ' ') return true;
    return false;
}
static void draw_balloon(uint16_t* screen, int camera) {
    enum { LONG = 21 };
    int from[5], len[5], lines = 0, wide = 0;
    for (int i = 0; i < said_n && lines < 5;) {  // break at spaces
        int n = said_n - i > LONG ? LONG : said_n - i;
        if (i + n < said_n) {
            int k = n;
            while (k > 0 && said[i + k] != ' ') k--;
            if (k > 0) n = k;
        }
        from[lines] = i, len[lines++] = n;
        if (n > wide) wide = n;
        i += n;
        while (i < said_n && said[i] == ' ') i++;
    }
    const int pop = said_t < 6 ? 6 - said_t : 0;  // it comes out of his mouth
    const int w = wide * 8 + 9 - pop * wide, h = lines * 9 + 7 - pop;
    const int mouth = X + face * 13, middle = Y - s * 7 - camera, over = s > 0 ? 26 : 16;
    int       x = mouth + face * 4 - (face > 0 ? 8 : w - 8);
    if (x < 2) x = 2;
    if (x + w > SCREEN_W - 2) x = SCREEN_W - 2 - w;
    int       y     = middle - over - h;
    bool      under = y < 2 || text_there(x, y, w, h);
    if (under) y = middle + (s > 0 ? 17 : 27);
    if (y + h > SCREEN_H - 2) y = SCREEN_H - 2 - h;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const bool edge = i == 0 || j == 0 || i == w - 1 || j == h - 1;
            const int  cx = i < w - 1 - i ? i : w - 1 - i, cy = j < h - 1 - j ? j : h - 1 - j;
            if (cx + cy < 2) continue;
            dot(screen, x + i, y + j, edge || cx + cy == 2 ? 0x2945 : 0xFFFF);
        }
    for (int j = 0; j < 6; j++)  // the tail, to his mouth
        for (int i = 0; i <= 6 - j; i++) dot(screen, mouth + face * (i + 1), under ? y - j : y + h - 1 + j, i == 0 || i == 6 - j ? 0x2945 : 0xFFFF);
    const int told = (said_t - 6) * 2 / 3;
    for (int l = 0; l < lines; l++)
        for (int i = 0; i < len[l] && from[l] + i <= told; i++) term_glyph(screen, said[from[l] + i], x + 5 + i * 8, y + 4 + l * 9, 0x10A2);
}

// The one that comes up beside him: it wobbles, waits at the top, and is gone
static void draw_bubble(uint16_t* screen, int camera) {
    const int n = held - TURNS - 100;
    if (!waits() || act != DOWN || n < 0 || n > 64) return;
    int up = 0;
    while (up < 26 && up < n / 2 && at(11, up + 1) == G_WATER) up++;
    if (up == 0) return;
    static const char* const ring[2][5] = {{".....", ".www.", ".w.w.", ".www.", "....."}, {".www.", "w...w", "w.w.w", "w...w", ".www."}};
    const int x = X + 11 + (n / 7 & 1), y = Y - s * up - camera;
    for (int i = 0; i < 25; i++)
        if (ring[n > 10][i / 5][i % 5] == 'w') dot(screen, x + i % 5 - 2, y + i / 5 - 2, 0xDFFF);
}
void badger_draw(uint16_t* screen, int camera) {
    if (here) draw_him(screen, camera);
    if (here) draw_bubble(screen, camera);
    for (int i = 0; i < BITS; i++) {
        if (bit[i].life <= 0) continue;
        const int x = bit[i].x >> 8, y = (bit[i].y >> 8) - camera, kind = bit[i].kind;
        if (kind == ZED) {
            term_glyph(screen, bit[i].life > 60 ? 'z' : 'Z', x, y, bit[i].life > 25 ? 0xE71C : 0x7BEF);
            continue;
        }
        dot(screen, x, y, bit[i].colour);
        if (kind == DUST || kind == BUBBLE || (kind == CLOD && i % 3 == 0)) dot(screen, x + 1, y, bit[i].colour);
        if (kind == CLOD && i % 3 == 0) dot(screen, x, y + 1, bit[i].colour);
    }
    if (here && said_n > 0) draw_balloon(screen, camera);
}
