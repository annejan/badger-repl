// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "play.h"

#include <math.h>
#include <stdatomic.h>
#include <string.h>

#include "badger.h"
#include "demo.h"
#include "grains.h"
#include "history.h"
#include "plat.h"
#include "score.h"
#include "snake.h"
#include "sound.h"
#include "space.h"
#include "term.h"

#define PI     3.14159265f
#define CELL   16
#define COLS   (SCREEN_W / CELL)
#define ROWS   (SCREEN_H / CELL)
#define WAY    80    // cells of the way that are kept: more than MOST letters take
#define MOST   132   // letters on her skin: 66 cells. After that the oldest one falls off
#define EACH   8     // pixels from one to the next
#define NECK   10    // from the middle of her head to the first one
#define TAPER  18    // the end of her gets thin
#define FOODS  20
#define BITS   48
#define SLOW   112.0f  // beats a minute when it begins; in a beat she goes two cells
#define FAST   186.0f
#define ALONE  (20 * FPS)  // nobody steers: it is over
// Pixels that she grows for each one that she goes. Her end never stands still, also when
// she eats a whole screen of code: so one does not sit in a knot in the first half minute
#define GROWS  (timer < 60 * FPS ? 0.22f + 0.28f * (float)timer / (60 * FPS) : 0.5f)
#define PAUSE  16    // frames that she hesitates before she bites herself
#define BIG    3     // what a letter that fell in counts; one that was typed: 1
#define WHOLE  10    // a whole keyword, on top of that

enum { OFF, COME, READY, RUN, HURT, FALL };  // COME: she pulls herself in and hops to her place; FALL: in letters
enum { RIGHT, DOWN, LEFT, UP, NOWHERE };
static const int8_t go_x[5] = {1, 0, -1, 0, 0}, go_y[5] = {0, 1, 0, -1, 0};

// The logo's colours
#define YELLOW 0xFE29
#define SHADE  0xE54A
#define PURPLE 0x6930
#define DARK   0x30C6
#define PINK   0xE92D
#define WHITE  0xFFBF
#define BLUE   0x3DBC
#define GREEN  0x8E8B

typedef struct {
    uint8_t  x, y, in, out;  // out: NOWHERE as long as that is not known
    uint16_t dug;            // grains that she took away here
} Cell;
typedef struct {
    int8_t  x, y;    // the cell where it ends
    char    c;       // '\0': there is none
    uint8_t word;    // this many letters has its keyword; 0: it is no keyword
    uint8_t last;    // frames that it still blinks before it is sand
    int16_t left;    // frames that it stays; 0: until she eats it
    float   high, v; // pixels that it still has to fall
} Food;
typedef struct {
    float    x, y, vx, vy;
    int16_t  life;
    uint16_t colour;
} Bit;

static atomic_bool on;
static int      phase, timer, quiet;     // quiet: frames since somebody steered
static uint8_t  wall[ROWS][COLS], body[ROWS][COLS];
static Cell*    way;                     // way[now] is where her head is
static unsigned now;
static float    t;                       // how far she is in it, 0 to 16: at 8 she is in the middle
static unsigned shut;                    // the first cell that her tail did not leave
static float    length;                  // pixels of her that are out of the ground
static int      wish[3], wishes, waits;  // keys that still wait for their turn, and for how many cells
static bool     stands;                  // against something
static int      since;                   // frames that she does
static char*    skin;                    // a ring; skin[first] is next to her head
static uint8_t* tone;
static int      first, letters;
static float    late;                    // pixels that they still have to go down
static float    gulp[3];
static char     mouthful[2][52];         // of the two rows that she eats: a word goes down as a whole
static int      chewed[2];
static int      mouth, facing;
static float    head_x, head_y, gaze;    // as it is drawn
static float    from_x, from_y;          // where she hops from
static int      score, best, panel;  // panel: frames that the score is still there
static bool     record;
static Food*    food;
static int      calm, to_word, words;    // frames to the next letter, and to the next keyword
static Bit*     bit;
static unsigned next_bit;
static struct {
    int  x, y, n, left;
} pop;                                   // "+10"
static float    bpm, bpm_was;
static int      song_was;
static bool     ours;                    // the game brought the music
static int      camera_was, steady, bumped, his_turn, cheers;
static unsigned tick;
static uint32_t seed = 362436069u;

static void     tile_make(void);

static int dice(int n) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return (int)((seed >> 4) % (unsigned)n);
}
static float some(void) {  // -1 to 1
    return (float)(dice(2001) - 1000) * 0.001f;
}

// ---- where she is

static const uint8_t sines[17] = {0, 25, 50, 74, 98, 121, 142, 162, 181, 198, 213, 226, 237, 245, 251, 254, 255};  // a quarter
static float sine(float u) {  // 0 to 32 is half a turn
    if (u > 16) u = 32 - u;
    if (u <= 0) return 0;
    const int i = (int)u;
    return i >= 16 ? 1 : ((float)sines[i] + (float)(sines[i + 1] - sines[i]) * (u - (float)i)) / 255;
}
#define WIND 1.5f  // pixels that she winds
static void place(const Cell* c, float at, float* x, float* y) {  // on the screen
    const float mx = (float)(c->x * CELL) + 7.5f, my = (float)(c->y * CELL) + 7.5f;
    const int   d = c->in, e = c->out;
    if (e == d || e == NOWHERE) {
        const float far = at - 8, side = sine(at * 2) * WIND * ((go_x[d] != 0 ? c->x : c->y) & 1 ? 1 : -1);
        *x = mx + (float)go_x[d] * far + (go_x[d] == 0 ? side : 0);
        *y = my + (float)go_y[d] * far + (go_y[d] == 0 ? side : 0);
        return;
    }
    const float a = 8 - 8 * sine(16 - at), b = 8 * sine(at) - 8;  // a quarter of a circle
    *x = mx + (float)go_x[e] * a + (float)go_x[d] * b;
    *y = my + (float)go_y[e] * a + (float)go_y[d] * b;
}
static unsigned behind(float far, float* at) {  // so many pixels behind her head
    unsigned i = now;
    float    u = t - far;
    while (u < 0 && now - i < WAY - 1) u += CELL, i--;
    *at = u < 0 ? 0 : u;
    return i;
}
static void spot(float far, float* x, float* y) {
    float          at;
    const unsigned i = behind(far, &at);
    place(&way[i % WAY], at, x, y);
}
static float all_of_her(void) {
    return (float)(NECK + letters * EACH + 6);
}
static bool inside(int x, int y) {
    return x >= 0 && y >= 0 && x < COLS && y < ROWS;
}
static bool hard(int x, int y) {
    return !inside(x, y) || wall[y][x];
}
// Her tail goes on too: the cell that it leaves in time is free
static bool her(int x, int y) {
    if (!inside(x, y) || body[y][x] == 0) return false;
    if (body[y][x] > 1) return true;
    float       at;
    const Cell* end = &way[behind(length, &at) % WAY];
    return !(end->x == x && end->y == y && at > (all_of_her() > length ? 9 : 5));
}

// ---- the ground as a board

// Stone, crystal and the fossils are walls, when there is enough of it in a cell.
// Then no hole may be left with one way in, or she would be caught there, and
// only the largest room counts. No room at all: then nothing stops her
static void board(int camera) {
    static uint8_t room[ROWS][COLS];
    static int16_t queue[ROWS * COLS];
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int n = 0;
            for (int j = 1; j < CELL; j += 2)
                for (int i = 1; i < CELL; i += 2) {
                    const int k = grains_at(x * CELL + i, camera + y * CELL + j);
                    n += k == G_STONE || k == G_BONE || k == G_CRYSTAL;
                }
            wall[y][x] = n >= 20;
        }
    for (bool more = true; more;) {
        more = false;
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++) {
                if (wall[y][x]) continue;
                int ways = 0;
                for (int d = 0; d < 4; d++) ways += !hard(x + go_x[d], y + go_y[d]);
                if (ways < 2) wall[y][x] = 1, more = true;
            }
    }
    int most = 0, which = 0, rooms = 0;
    memset(room, 0, sizeof(room));
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            if (wall[y][x] || room[y][x]) continue;
            int head = 0, tail = 0;
            queue[tail++] = (int16_t)(y * COLS + x), room[y][x] = (uint8_t)++rooms;
            while (head < tail) {
                const int q = queue[head++];
                for (int d = 0; d < 4; d++) {
                    const int u = q % COLS + go_x[d], v = q / COLS + go_y[d];
                    if (hard(u, v) || room[v][u]) continue;
                    room[v][u]    = (uint8_t)rooms;
                    queue[tail++] = (int16_t)(v * COLS + u);
                }
            }
            if (tail > most) most = tail, which = rooms;
        }
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) wall[y][x] = most >= 70 && room[y][x] != which;
}
bool play_bare(void) {
    int n = 0;
    const int camera = demo_camera();
    for (int y = 4; y < SCREEN_H; y += 8)
        for (int x = 4; x < SCREEN_W; x += 8) n += grains_at(x, camera + y) != G_AIR;
    return n < (camera < GROUND ? 350 : 60);  // of 1500; under the sky 900 are ground, and many games make a hole of it
}

// ---- little things that fly

static void fly(float x, float y, float vx, float vy, int life, uint16_t colour) {
    bit[next_bit++ % BITS] = (Bit){x, y, vx, vy, (int16_t)life, colour};
}
static void confetti(float x, float y, int n) {  // as in the logo
    static const uint16_t is[4] = {PINK, BLUE, GREEN, YELLOW};
    while (n-- > 0) fly(x, y, some() * 2.2f, -1.2f - 1.6f * (float)dice(100) / 100, 40 + dice(40), is[dice(4)]);
}
static void bits_step(void) {
    for (int i = 0; i < BITS; i++) {
        if (bit[i].life <= 0) continue;
        bit[i].life--;
        bit[i].vy += 0.07f, bit[i].vx *= 0.98f;
        bit[i].x += bit[i].vx, bit[i].y += bit[i].vy;
    }
}

// ---- what falls in

static const char* const keyword[] = {"def", "for", "while", "try", "yield", "import", "with", "class", "lambda", "else", "pass", "None", "True", "del"};
#define KEYWORDS ((int)(sizeof(keyword) / sizeof(keyword[0])))

static bool typed_in(int x, int y) {
    for (int i = 0; i < 4; i++)
        if (term_at(x * 2 + (i & 1), y * 2 + i / 2) != ' ') return true;
    return false;
}
static bool is_free(int x, int y) {
    if (hard(x, y) || body[y][x] || typed_in(x, y)) return false;
    const int dx = x - way[now % WAY].x, dy = y - way[now % WAY].y;
    if (dx * dx + dy * dy < 5) return false;
    for (int i = 0; i < FOODS; i++)
        if (food[i].c != '\0' && food[i].x == x && food[i].y == y) return false;
    return true;
}
static int lies(void) {  // letters that are there
    int n = 0;
    for (int i = 0; i < FOODS; i++) n += food[i].c != '\0' && food[i].word == 0;
    return n;
}
static void put_food(int x, int y, char c, int word, int left, int wait) {
    for (int i = 0; i < FOODS; i++)
        if (food[i].c == '\0') {
            food[i] = (Food){(int8_t)x, (int8_t)y, c, (uint8_t)word, 0, (int16_t)left, (float)(y * CELL + CELL + wait * 9), 0.5f};
            return;
        }
}
static void letter_falls(char c) {
    for (int n = 0; n < 60; n++) {
        const int x = dice(COLS), y = dice(ROWS);
        if (!is_free(x, y)) continue;
        put_food(x, y, c, 0, 0, 0);
        return;
    }
}
static bool word_falls(void) {
    const char* w = keyword[words % KEYWORDS];
    const int   n = (int)strlen(w);
    for (int m = 0; m < 60; m++) {
        const int x = dice(COLS - n + 1), y = dice(ROWS);
        bool      fits = true;
        for (int i = 0; i < n && fits; i++) fits = is_free(x + i, y);
        if (!fits) continue;
        for (int i = 0; i < n; i++) put_food(x + i, y, w[i], n, 13 * FPS, i);
        words++;
        return true;
    }
    return false;
}
// Where it struck there is a hollow; and what nobody ate turns to grains
static void strike(const Food* f, int camera) {
    const int x = f->x * CELL, y = f->y * CELL;
    int       n = 0;
    for (int j = 0; j < CELL; j++)
        for (int i = 0; i < CELL; i++) {
            const int k = grains_at(x + i, camera + y + j);
            if ((2 * i - 15) * (2 * i - 15) + (2 * j - 15) * (2 * j - 15) > 270) continue;
            if (k == G_DIRT || k == G_WOOD || k == G_SAND) grains_fill(G_AIR, x + i, camera + y + j, 1, 1), n++;
        }
    if (n > 20)
        for (int i = 0; i < 5; i++) fly((float)(x + 8), (float)(y + 4), some() * 1.4f, -1.2f, 24, 0x9BAB);
    sound_event(SOUND_DROP);
}
static void to_grains(const Food* f, int camera) {
    const uint8_t* is = term_bits(f->c);
    for (int i = 0; i < 256; i++) {
        const int x = f->x * CELL + i / 16, y = camera + f->y * CELL + i % 16;
        if (is[i / 32] >> (i % 16 / 2) & 1 && grains_at(x, y) == G_AIR) grains_fill(G_LETTER, x, y, 1, 1);
    }
}
static void food_step(int camera) {
    for (int i = 0; i < FOODS; i++) {
        Food* f = &food[i];
        if (f->c == '\0') continue;
        if (f->high > 0) {
            f->v = f->v < 7 ? f->v + 0.22f : 7;
            f->high -= f->v;
            if (f->high <= 0) f->high = 0, strike(f, camera);
        } else if (f->left > 0 && --f->left == 0) {
            to_grains(f, camera);
            f->c = '\0';
        }
    }
    if (phase != RUN && phase != READY) return;
    if (calm > 0) calm--;
    const int want = phase == READY ? 1 : 3;
    if (calm == 0 && lies() < want) {
        static const char is[] = "0123456789abcdefghijklmnopqrstuvwxyz(){}[]:=*+#@";
        letter_falls(is[dice((int)sizeof(is) - 1)]);
        calm = phase == READY ? 1 : 45;
    }
    if (phase == RUN && --to_word <= 0) to_word = word_falls() ? 17 * FPS : FPS;
}

// ---- she eats

static void tell(int x, int y, int n) {  // beside the way that she goes
    const bool side = go_x[way[now % WAY].in] == 0;
    pop.x = side ? (x > SCREEN_W - 44 ? x - 28 : x + 28) : x, pop.y = side ? y : y - 20, pop.n = n, pop.left = 45;
}
static void down_she_goes(char c, int colour) {
    if (letters == MOST) {  // the oldest one falls out of her
        float x, y;
        spot(length - 6, &x, &y);
        const int i = (first + letters - 1) % MOST;
        snake_drop(skin[i], tone[i] == 1, (int)x, (int)y + camera_was);
        letters--;
    }
    first       = (first + MOST - 1) % MOST;
    skin[first] = c, tone[first] = (uint8_t)colour;
    letters++;
    late += EACH;
}
static void swallow(int r) {
    for (int i = 0; i < chewed[r]; i++) down_she_goes(mouthful[r][i], 0);
    if (chewed[r] == 0) return;
    chewed[r] = 0;
    for (int i = 0; i < 3; i++)
        if (gulp[i] == 0) {
            gulp[i] = 4;
            break;
        }
}
static void bite(float hx, float hy) {
    // What was typed: two characters wide, in the order that she comes to them
    const Cell* c = &way[now % WAY];
    const int   d = t > 8 && c->out != NOWHERE ? c->out : c->in;
    const int   mx = (int)hx + go_x[d] * 6, my = (int)hy + go_y[d] * 6;
    for (int r = 0; r < 2; r++) {
        const int  col = go_x[d] != 0 ? mx >> 3 : c->x * 2 + r, row = go_x[d] != 0 ? c->y * 2 + r : my >> 3;
        const char k = term_take(col, row);
        if (k != ' ') {
            score++, mouth = 7;
            sound_event(SOUND_BITE);
            if (chewed[r] < (int)sizeof(mouthful[r])) mouthful[r][chewed[r]++] = k;
            if (go_x[d] == 0) swallow(r);
        } else if (chewed[r] > 0 && (stands || term_at(col + go_x[d], row) == ' ')) swallow(r);
    }
    for (int i = 0; i < FOODS; i++) {
        Food* f = &food[i];
        if (f->c == '\0') continue;
        const float dx = (float)(f->x * CELL) + 7.5f - hx, dy = (float)(f->y * CELL) + 7.5f - f->high - hy;
        if (dx * dx + dy * dy < 28 * 28 && mouth < 3) mouth = 3;  // it smells good
        if (dx * dx + dy * dy > 11 * 11) continue;
        const int n = f->word;
        swallow(0), swallow(1);
        mouthful[0][chewed[0]++] = f->c;
        f->c = '\0', mouth = 9;
        score += BIG;
        swallow(0);
        if (n > 0) tone[first] = 1;
        sound_event(SOUND_BITE);
        calm = calm > 20 ? calm : 20;
        bool more = n == 0;
        for (int k = 0; k < FOODS; k++) more |= food[k].c != '\0' && food[k].word > 0;
        if (n > 0 && !more) {  // was all of it there? Then nothing of it had turned to sand
            score += WHOLE, cheers = 100;
            tell((int)hx, (int)hy, n * BIG + WHOLE);
            confetti(hx, hy, 22);
            sound_event(SOUND_FOUND);
        } else tell((int)hx, (int)hy, BIG);
    }
}

// ---- she digs

static void dig(float hx, float hy, int camera) {
    const int cx = (int)hx, cy = (int)hy + camera;
    int       n = 0;
    for (int j = -7; j <= 7; j++)
        for (int i = -7; i <= 7; i++) {
            if (i * i + j * j > 52) continue;
            const int k = grains_at(cx + i, cy + j);
            if (k == G_AIR || k == G_WATER || k == G_STONE || k == G_BONE || k == G_CRYSTAL) continue;  // what is old stays whole
            grains_fill(G_AIR, cx + i, cy + j, 1, 1);
            n++;
        }
    way[now % WAY].dug = (uint16_t)(way[now % WAY].dug + n);
    if (n > 5 && dice(3) == 0) {
        const int fx = cx + dice(25) - 12, fy = cy - 4 - dice(12);
        if (grains_at(fx, fy) == G_AIR) grains_fill(G_SAND, fx, fy, 1, 1);
    }
}
static void close_up(Cell* c, int camera) {  // her tail has left: it comes down again, loose
    for (int n = c->dug; n > 0; n--) {
        const int x = c->x * CELL + dice(CELL), y = c->y * CELL + dice(CELL) + camera;
        if (grains_at(x, y) == G_AIR) grains_fill(G_SAND, x, y, 1, 1);
    }
    c->dug = 0;
    if (body[c->y][c->x] > 0) body[c->y][c->x]--;
}
static bool in_water(float hx, float hy, int camera) {
    int n = 0;
    for (int j = -6; j <= 6; j += 3)
        for (int i = -6; i <= 6; i += 3) n += grains_at((int)hx + i, (int)hy + j + camera) == G_WATER;
    return n > 8;
}

// ---- she goes where one tells her

static bool leads(int d) {
    const Cell* c = &way[now % WAY];
    return !hard(c->x + go_x[d], c->y + go_y[d]) && !her(c->x + go_x[d], c->y + go_y[d]);
}
static void forget(void) {
    if (--wishes < 0) wishes = 0;
    wish[0] = wish[1], wish[1] = wish[2], waits = 0;
}
// A key that has no sense here waits for the next corner, but not for long
static bool heed(void) {
    Cell* c = &way[now % WAY];
    while (wishes > 0 && (wish[0] - c->in) % 2 == 0) {
        forget();  // she cannot turn on the spot
    }
    if (wishes == 0 || !leads(wish[0])) return false;
    c->out = (uint8_t)wish[0];
    forget();
    return true;
}
static void ahead(void) {  // what comes after this cell
    Cell* c = &way[now % WAY];
    c->out  = NOWHERE;
    if (wishes > 0 && ++waits > 3) forget();
    if (!heed() && leads(c->in)) c->out = c->in;
}
static void enter(int x, int y, int d) {
    way[++now % WAY] = (Cell){(uint8_t)x, (uint8_t)y, (uint8_t)d, NOWHERE, 0};
    body[y][x]++;
    ahead();
}
static void bump(float hx, float hy, int d) {
    for (int i = 0; i < 9; i++) fly(hx + (float)go_x[d] * 9, hy + (float)go_y[d] * 9, some() * 1.5f - (float)go_x[d], some() * 1.2f - 0.6f, 14 + dice(12), i & 1 ? WHITE : YELLOW);
    sound_event(SOUND_LAND);
}
static void ends(void);
static void walk(int camera) {
    float hx, hy;
    Cell* c = &way[now % WAY];
    place(c, t, &hx, &hy);
    const bool wet = in_water(hx, hy, camera);
    // two cells in a beat, in water one; and a bit more or less, until that is when it sounds
    float     v = bpm * (float)(2 * CELL) / (60 * FPS) * (wet ? 0.5f : 1);
    const int b = sound_beat();
    if (b >= 0) {
        float off = (float)(wet ? b : b * 2 % 256) / 256 - t / CELL;
        off -= floorf(off + 0.5f);
        v *= 1 + off * 0.35f;
    }
    if (wet && tick % 14 == 0) fly(hx + some() * 5, hy - 6, some() * 0.3f, -0.9f, 26, 0xAEDF);
    if (stands || (c->out == NOWHERE || (c->out == c->in && t < 7))) heed();  // also a little too late
    if (stands && c->out != NOWHERE) stands = false, since = 0;
    float left = v;
    if (stands) {
        left = 0;
        const bool herself = her(c->x + go_x[c->in], c->y + go_y[c->in]);
        if (since++ == 0 && !herself) bump(hx, hy, c->in);
        const bool out = leads((c->in + 1) % 4) || leads((c->in + 3) % 4);
        if (leads(c->in)) c->out = c->in, stands = false, since = 0;  // her own tail is gone from there
        else if (herself ? since > PAUSE : !out && since > 90) ends();
    }
    while (left > 0 && phase == RUN) {
        const float one = left < 1 ? left : 1;
        left -= one;
        t += one;
        if (c->out == NOWHERE && t >= 8) {
            if (leads(c->in)) c->out = c->in;  // in the meantime
            else {
                t = 8, stands = true, since = 0;
                break;
            }
        }
        if (length < all_of_her()) length += one * (length < 48 ? 1 : GROWS);
        if (t >= CELL) {
            t -= CELL;
            enter(c->x + go_x[c->out], c->y + go_y[c->out], c->out);
            c = &way[now % WAY];
        }
        place(c, t, &hx, &hy);
        dig(hx, hy, camera);
        bite(hx, hy);
    }
    if (stands) bite(hx, hy);
    // and where is the end of her now?
    float          at;
    const unsigned last = behind(length, &at);
    while ((int)(last - shut) > 0) close_up(&way[shut++ % WAY], camera);
}

// ---- the badger, who stands there

static void with_him(float hx, float hy, int camera) {
    int bx, by;
    if (bumped > 0) bumped--;
    if (!badger_where(&bx, &by)) return;
    if (cheers > 0) {
        cheers--;
        badger_cheer();
        return;
    }
    const float dx = hx - (float)bx, dy = hy - (float)(by - camera), near = fabsf(dx);
    const Cell* c  = &way[now % WAY];
    const bool  comes = go_x[c->in] != 0 ? (float)go_x[c->in] * dx < 0 : near < 16;
    // what of her is at his feet, and what over his back
    const int  col = bx / CELL, low = (by - camera + 2) / CELL, high = (by - camera - 18) / CELL;
    const bool under = inside(col, low) && body[low][col] > 0, over = inside(col, high) && high != low && body[high][col] > 0;
    if (--his_turn <= 0) his_turn = 25, badger_glance(near < 14 ? 0 : dx > 0 ? 1 : -1, 60);  // he does not take his eyes off her
    const bool here = near < 14 && fabsf(dy) < 13;
    if (here && badger_resting() && bumped == 0) {
        bumped = 70;
        badger_bonk(130);
        badger_walk(dx > 0 ? -1 : 1, 22);
        sound_event(SOUND_LAND);
        bump(hx, hy, c->in);
        static const char* const says[] = {"oof", "hey!", "snek!"};
        static unsigned          n;
        const char*              say = says[n++ % 3];
        badger_say(say, strlen(say));
    } else if (badger_resting() && !here && ((comes && dy > -9 && dy < 22 && near < 16 + 18 * bpm * 0.009f && go_x[c->in] != 0) || (under && near > 14))) {
        bumped = 60;
        badger_jump();  // over her, as over a rope, until all of her is gone
    } else if ((comes && near < 46 && dy <= -9 && dy > -34) || (over && !under)) badger_bonk(165);  // his head down
}

// ---- a game

static void music(bool back) {
    if (back) {
        sound_tempo(bpm_was);
        if (ours) sound_song(song_was);
        return;
    }
    bpm_was = sound_bpm(), song_was = sound_level();
    ours    = !score_plays();  // somebody's own tune stays, and gets faster
    bpm     = SLOW;
    sound_tempo(bpm);
    if (ours) sound_song(2);
}
static void forget_all(void) {
    phase = OFF, on = false;
    memset(food, 0, FOODS * sizeof(Food));
    pop.left = 0;
}
void play_init(void) {
    way  = plat_alloc(WAY * sizeof(Cell));
    skin = plat_alloc(MOST), tone = plat_alloc(MOST);
    food = plat_alloc(FOODS * sizeof(Food));
    bit  = plat_alloc(BITS * sizeof(Bit));
    tile_make();
}
void play_reset(void) {
    forget_all();
    score = panel = cheers = 0;
    memset(bit, 0, BITS * sizeof(Bit));
}
void play_start(void) {
    forget_all();
    phase = COME, timer = quiet = 0, steady = 0, camera_was = -1;
    score = panel = mouth = cheers = bumped = his_turn = words = 0, record = false;
    from_y = 0, calm = 20, to_word = 9 * FPS;
    badger_stop();
    on = true;
}
static void over(void) {
    for (int i = 0; i < FOODS; i++)  // what she did not eat stays: as sand
        if (food[i].c != '\0' && food[i].high <= 0) to_grains(&food[i], camera_was);
    if (play_still()) music(true);
    snake_back();
    forget_all();
}
void play_quit(void) {
    if (phase != OFF) over();
}
int play_score(void) {
    return score;
}
int play_best(void) {
    return best;
}
bool play_on(void) {
    return on;
}
bool play_still(void) {
    return phase > COME || (phase == COME && steady > 5);
}
bool play_key(int key) {
    if (phase == OFF || space_on() || key == KEY_BREAK) return false;
    const int d = key == KEY_RIGHT ? RIGHT : key == KEY_DOWN ? DOWN : key == KEY_LEFT ? LEFT : key == KEY_UP ? UP : NOWHERE;
    if (d != NOWHERE) {
        quiet = 0;
        if (wishes < 3 && (wishes == 0 || wish[wishes - 1] != d)) wish[wishes++] = d, waits = 0;
    } else if ((phase == READY || phase == RUN) && key > 32 && key < 127 && lies() < 10) letter_falls((char)key);  // somebody else feeds her
    return true;
}
static void ends(void) {
    phase = HURT, timer = 0, mouth = 0;
    record = score > best;
    if (record) best = score;
    sound_event(SOUND_ERROR);
    badger_bonk(310);
}
// Where she begins: as near to where she was as can be, and with room around it
static void begin(int camera) {
    int   best_x = COLS / 2, best_y = ROWS / 2, bx, by;
    float least = 1e9f;
    const bool he = badger_where(&bx, &by);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            if (hard(x, y) || typed_in(x, y)) continue;
            float far = 0;
            for (int d = 0; d < 4; d++)
                for (int n = 1; n < 4; n++) far += hard(x + go_x[d] * n, y + go_y[d] * n) ? 4000 : 0;
            const float dx = (float)(x * CELL + 8) - from_x, dy = (float)(y * CELL + 8) - from_y;
            far += dx * dx + dy * dy;
            if (he && x * CELL > bx - 44 && x * CELL < bx + 28 && y * CELL > by - camera - 40 && y * CELL < by - camera + 24) far += 20000;
            if (far < least) least = far, best_x = x, best_y = y;
        }
    now = shut = 0x10000 / WAY * WAY;
    memset(body, 0, sizeof(body));
    for (int i = 0; i < WAY; i++) way[i] = (Cell){(uint8_t)best_x, (uint8_t)best_y, RIGHT, NOWHERE, 0};
    body[best_y][best_x] = 1;
    t = 8, length = 0, late = 0;
    stands = false, since = wishes = waits = 0;
    chewed[0] = chewed[1] = 0;
    memset(gulp, 0, sizeof(gulp));
    facing = 1, gaze = 0;
    first = letters = 0;
    for (const char* c = "hungry"; *c != '\0'; c++) down_she_goes(*c, 0);
    late = 0;
}
static void turned_to(int d) {
    const float to = d == RIGHT ? 0 : d == DOWN ? PI / 2 : d == LEFT ? PI : -PI / 2;
    float       off = to - gaze;
    while (off > PI) off -= 2 * PI;
    while (off < -PI) off += 2 * PI;
    gaze += off * 0.3f;
    if (d == RIGHT) facing = 1;
    if (d == LEFT) facing = -1;
}
static void come(int camera) {
    if (steady <= 5) {  // the camera first
        steady = camera == camera_was || ++timer > 3 * FPS ? steady + 1 : 0;
        if (steady > 5) timer = 0, music(false);
        return;
    }
    if (timer == 0) {
        int x, y;
        if (!snake_lend(&x, &y)) return;
        from_x = x < 0 ? 200 : (float)x, from_y = x < 0 ? SCREEN_H + 20 : (float)(y - camera);
        if (from_y < -20) from_y = -20;
        if (from_y > SCREEN_H + 20) from_y = SCREEN_H + 20;
        board(camera);
        begin(camera);
        head_x = from_x, head_y = from_y;
    }
    float hx, hy;
    place(&way[now % WAY], t, &hx, &hy);
    const float at = (float)++timer / 30;
    head_x = from_x + (hx - from_x) * at;
    head_y = from_y + (hy - from_y) * at - 160 * at * (1 - at);
    gaze   = -PI / 2 + PI / 2 * at;
    if (timer < 30) return;
    phase = READY, timer = 0;
    dig(hx, hy, camera);
    sound_event(SOUND_LAND);
}
void play_step(int camera) {
    tick++;
    bits_step();
    if (panel > 0) panel--;
    if (pop.left > 0) pop.left--;
    if (phase == OFF) return;
    term_wake();  // it is her food
    timer += phase != COME, quiet++;
    if (mouth > 0) mouth--;
    if (late > 0) late -= 0.9f + late * 0.06f;
    if (late < 0) late = 0;
    for (int i = 0; i < 3; i++)
        if (gulp[i] > 0 && (gulp[i] += 3) > length - TAPER) gulp[i] = 0;
    food_step(camera);
    float hx, hy;
    place(&way[now % WAY], t, &hx, &hy);
    switch (phase) {
        case COME: come(camera); break;
        case READY:
            with_him(hx, hy, camera);
            if (wishes > 0) {
                Cell* c = &way[now % WAY];
                if (hard(c->x + go_x[wish[0]], c->y + go_y[wish[0]])) bump(hx, hy, wish[0]);
                else {
                    c->in = (uint8_t)wish[0], c->out = c->in;
                    for (int i = 0; i < 6 && c->in == LEFT; i++) skin[(first + i) % MOST] = "hungry"[i];  // so that one can read her
                    phase = RUN, timer = 0;
                    sound_event(SOUND_SNAKE);
                }
                forget();
            }
            if (quiet > ALONE) ends();
            break;
        case RUN: {
            const float want = SLOW + (float)(timer / (8 * FPS)) * 7;
            if (want != bpm && want <= FAST) bpm = want, sound_tempo(bpm);
            if (timer == 40 * FPS && ours) sound_song(3);
            walk(camera);
            place(&way[now % WAY], t, &hx, &hy);
            with_him(hx, hy, camera);
            if (quiet > ALONE && stands) ends();
            break;
        }
        case HURT:
            if (timer < 34) break;
            for (int i = 0; i < letters; i++) {
                float       x, y;
                const float far = (float)(NECK + i * EACH);
                if (far > length) break;
                spot(far, &x, &y);
                const int k = (first + i) % MOST;
                snake_drop(skin[k], tone[k] == 1, (int)x, (int)y + camera);
            }
            snake_drop('\0', false, (int)head_x, (int)head_y + camera);
            while ((int)(now + 1 - shut) > 0) close_up(&way[shut++ % WAY], camera);
            phase = FALL, timer = 0, panel = 330;
            if (record) confetti(200, 90, 40), cheers = 200;
            break;
        case FALL:
            if (cheers > 0) cheers--, badger_cheer();
            if (record && timer % 22 == 0 && timer < 90) confetti(100 + (float)dice(200), 80, 12);
            if (timer > 130) over();
            break;
        default: break;
    }
    if (phase == READY || phase == RUN) head_x += (hx - head_x) * 0.55f, head_y += (hy - head_y) * 0.55f;
    if (phase == RUN) turned_to(way[now % WAY].out == NOWHERE || t < 4 ? way[now % WAY].in : way[now % WAY].out);
    camera_was = camera;
}

// ---- drawing

// Her body in a cell, for each way through it: the path has the same place in each
// cell, so these are made once. 0, 1: to the side; 2, 3: up and down, with the two
// windings; 4 to 7: the bends, with the middle in that corner
static uint16_t (*tiles)[CELL][CELL];
static uint8_t  piece[8][CELL][2][2];  // each row of it is one piece, or two: where, and how many bytes
static void tile_make(void) {
    tiles = plat_alloc(8 * sizeof(*tiles));
    for (int k = 0; k < 8; k++)
        for (int j = 0; j < CELL; j++)
            for (int i = 0; i < CELL; i++) {
                float x, y, d;  // how far from her middle, and which way
                if (k < 4) {
                    const int   along = k < 2 ? i : j, over = k < 2 ? j : i;
                    d = (float)over - 7.5f - WIND * sine((float)along * 2 + 1) * (k & 1 ? 1 : -1);
                    x = k < 2 ? 0 : d, y = k < 2 ? d : 0;
                } else {
                    const float dx = (float)i + 0.5f - (k & 1 ? 16 : 0), dy = (float)j + 0.5f - (k & 2 ? 16 : 0), r = sqrtf(dx * dx + dy * dy);
                    d = r - 8;
                    x = dx / r * d, y = dy / r * d;
                }
                if (fabsf(d) <= 6.6f) tiles[k][j][i] = fabsf(d) > 5.6f ? PURPLE : x + y > 3.2f ? SHADE : YELLOW;
            }
    for (int k = 0; k < 8; k++)
        for (int j = 0; j < CELL; j++) {
            for (int n = 0, a = 0; n < 2; n++) {
                while (a < CELL && tiles[k][j][a] == 0) a++;
                int b = a;
                while (b < CELL && tiles[k][j][b] != 0) b++;
                piece[k][j][n][0] = (uint8_t)a, piece[k][j][n][1] = (uint8_t)(2 * (b - a));
                a = b;
            }
        }
}
static void dot(uint16_t* screen, int x, int y, uint16_t c) {
    if (x >= 0 && y >= 0 && x < SCREEN_W && y < SCREEN_H) screen[y * SCREEN_W + x] = c;
}
static void draw_cell(uint16_t* screen, const Cell* c, int dx, int dy) {
    const int out = c->out == NOWHERE ? c->in : c->out;
    int       k;
    if (out == c->in) k = go_x[out] != 0 ? c->x & 1 : 2 + (c->y & 1);
    else k = 4 + (go_x[out] - go_x[c->in] > 0) + 2 * (go_y[out] - go_y[c->in] > 0);
    int x = c->x * CELL + dx, y = c->y * CELL + dy;
    x = x < 0 ? 0 : x > SCREEN_W - CELL ? SCREEN_W - CELL : x, y = y < 0 ? 0 : y > SCREEN_H - CELL ? SCREEN_H - CELL : y;
    for (int j = 0; j < CELL; j++)
        for (int n = 0; n < 2 && piece[k][j][n][1] > 0; n++) memcpy(screen + (y + j) * SCREEN_W + x + piece[k][j][n][0], tiles[k][j] + piece[k][j][n][0], piece[k][j][n][1]);
}
static float thick(float far) {
    const float left = (length - far) / 3.4f;
    return left > 5 ? 5 : left < 1 ? 1 : left;
}
// Her neck, what she just swallowed, and the end of her: round pieces. The line
// around them is drawn before her body, so it only shows outside of it
static void round_ones(uint16_t* screen, int pass, float thin) {  // thin: from there on it is the end of her
    const float far = t < length ? t : length;
    for (int part = 0; part < 2; part++) {
        const float a = part == 0 ? 4 : thin < far ? far : thin, b = part == 0 ? far : length;
        for (float s = b, r_is = 0; s >= a; s -= r_is > 4 ? 3 : 2) {
            float x, y;
            spot(s, &x, &y);
            r_is        = thick(s);
            const int r = (int)(r_is + 0.5f), px = (int)(x + 0.5f), py = (int)(y + 0.5f);
            if (pass == 0) snake_disc(screen, px, py, r + 1, PURPLE);
            else if (pass == 1) snake_disc(screen, px, py, r, r > 2 ? SHADE : YELLOW);
            else if (r > 2) snake_disc(screen, px - 1, py - 1, r - 1, YELLOW);
        }
    }
    for (int i = 0; i < 3; i++)
        for (int k = -3; gulp[i] > 0 && k <= 3; k += 6) {
            const float s = gulp[i] + (float)k;
            if (s < 2 || s > length - TAPER) continue;
            float x, y;
            spot(s, &x, &y);
            const int r = 7;
            snake_disc(screen, (int)(x + 0.5f), (int)(y + 0.5f), pass == 0 ? r + 1 : pass == 1 ? r : r - 1, pass == 0 ? PURPLE : pass == 1 ? SHADE : YELLOW);
        }
}
static void draw_her(uint16_t* screen) {
    const bool shake = phase == HURT;
    if (length > 1) {
        float          at;
        const unsigned end = behind(length - TAPER, &at);
        const float    thin = t + (float)(CELL * (int)(now - 1 - end));
        round_ones(screen, 0, thin);
        for (unsigned i = end + 1; length > TAPER && (int)(now - i) > 0; i++) draw_cell(screen, &way[i % WAY], shake ? dice(3) - 1 : 0, shake ? dice(3) - 1 : 0);
        round_ones(screen, 1, thin), round_ones(screen, 2, thin);
        for (int i = 0; i < letters; i++) {
            const float far = (float)(NECK + i * EACH) - late;
            if (far < 2) continue;
            if (far > length - 12) break;
            float x, y;
            spot(far, &x, &y);
            const int k = (first + i) % MOST;
            term_glyph(screen, skin[k], (int)x - 4 + (shake ? dice(3) - 1 : 0), (int)y - 4 + (shake ? dice(3) - 1 : 0), tone[k] == 1 ? PINK : PURPLE);
        }
    }
    const int s = shake ? dice(3) - 1 : 0;
    snake_head(screen, (int)(head_x + 0.5f) + s, (int)(head_y + 0.5f) - s, gaze, facing, mouth > 0 || shake, length > 4);
}
// A character, n times as big, with a line around it
static void big(uint16_t* screen, char c, int x, int y, int n, uint16_t fill, uint16_t edge) {
    const uint8_t* is = term_bits(c);
    uint64_t       row[8 * 4 + 2] = {0};
    const int      h = 8 * n;
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            if (is[i] >> j & 1)
                for (int k = 0; k < n; k++) row[1 + j * n + k] |= (((uint64_t)1 << n) - 1) << (1 + i * n);
    for (int j = 0; j < h + 2; j++) {
        if (y + j - 1 < 0 || y + j - 1 >= SCREEN_H) continue;
        const uint64_t in = row[j], up = j > 0 ? row[j - 1] : 0, low = j < h + 1 ? row[j + 1] : 0, round = in | up | low;
        uint64_t       m = round | round << 1 | round >> 1;
        uint16_t*      to = screen + (y + j - 1) * SCREEN_W;
        for (; m != 0; m &= m - 1) {
            const int i = __builtin_ctzll(m), px = x + i - 1;
            if (px >= 0 && px < SCREEN_W) to[px] = in >> i & 1 ? fill : edge;
        }
    }
}
static int number(char* to, int n) {
    int len = 0;
    for (int k = n; k > 0 || len == 0; k /= 10) len++;
    for (int i = len - 1, k = n; i >= 0; i--, k /= 10) to[i] = (char)('0' + k % 10);
    to[len] = '\0';
    return len;
}
static void draw_number(uint16_t* screen, int n, int right, int y, int size, uint16_t fill, uint16_t edge) {
    char      text[12];
    const int len = number(text, n);
    for (int i = 0; i < len; i++) big(screen, text[i], right - (len - i) * 8 * size, y, size, fill, edge);
}
static void draw_food(uint16_t* screen) {
    const int b = sound_beat(), hop = b >= 0 && b < 70 ? 1 : 0;
    for (int i = 0; i < FOODS; i++) {
        const Food* f = &food[i];
        if (f->c == '\0') continue;
        const int x = f->x * CELL, y = f->y * CELL - (f->high > 0 ? (int)f->high : hop);
        if (f->word == 0) {
            big(screen, f->c, x, y, 2, f->c & 1 ? BLUE : GREEN, WHITE);
            continue;
        }
        if (f->left < 3 * FPS && f->high <= 0 && f->left / 6 & 1) continue;  // soon it is sand
        const bool lit = (tick / 8 + (unsigned)f->x) % 4 != 0;
        big(screen, f->c, x, y, 2, lit ? PINK : WHITE, lit ? WHITE : PINK);
    }
}
static void draw_arrows(uint16_t* screen) {  // what one can press
    static const int8_t wave[8] = {0, 1, 2, 3, 3, 2, 1, 0};
    const Cell* c = &way[now % WAY];
    for (int d = 0; d < 4; d++) {
        if (hard(c->x + go_x[d], c->y + go_y[d])) continue;
        const int far = 25 + wave[tick / 5 % 8], x = (int)head_x + go_x[d] * far, y = (int)head_y + go_y[d] * far;
        for (int pass = 0; pass < 2; pass++)
            for (int n = 0; n < (pass ? 7 : 9); n++)  // from the point back
                for (int k = -n; k <= n; k++) {
                    const int u = (pass ? 5 : 7) - n;
                    dot(screen, x + go_x[d] * u + (go_x[d] == 0 ? k : 0), y + go_y[d] * u + (go_y[d] == 0 ? k : 0), pass ? PINK : WHITE);
                }
    }
}
static void text(uint16_t* screen, const char* s, int x, int y, uint16_t colour) {
    for (; *s != '\0'; s++, x += 8) {
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) term_glyph(screen, *s, x + i, y + j, DARK);
        term_glyph(screen, *s, x, y, colour);
    }
}
void play_draw(uint16_t* screen, int camera) {
    if (phase == OFF && panel == 0) return;
    if (phase >= READY) draw_food(screen);
    if ((phase == COME && timer > 0) || (phase >= READY && phase < FALL)) draw_her(screen);
    if (phase == READY) draw_arrows(screen);
    if (phase == RUN && stands && her(way[now % WAY].x + go_x[way[now % WAY].in], way[now % WAY].y + go_y[way[now % WAY].in])) text(screen, "!", (int)head_x - 4, (int)head_y - 24, PINK);
    if (pop.left > 0) {
        char      is[13] = "+";
        const int len = number(is + 1, pop.n) + 1;
        text(screen, is, pop.x - len * 4, pop.y - (45 - pop.left) / 3, pop.n > BIG ? PINK : WHITE);
    }
    for (int i = 0; i < BITS; i++)
        if (bit[i].life > 0)
            for (int k = 0; k < 4; k++) dot(screen, (int)bit[i].x + (k & 1), (int)bit[i].y + k / 2, bit[i].colour);
    if (panel > 0) {
        int        bx, by;
        const bool low = badger_where(&bx, &by) && by - camera < 100 && by - camera > 20;  // not on him
        const int  up = panel > 318 ? (panel - 318) * 3 : 0, y = (low ? 130 : 46) - up;
        char      is[12];
        const int len = number(is, score);
        if (panel < 40 && panel / 4 & 1) return;
        draw_number(screen, score, 200 + len * 16, y, 4, YELLOW, PURPLE);
        if (record) text(screen, "new best!", 200 - 36, y + 40, tick / 8 & 1 ? PINK : WHITE);
        else {
            text(screen, "best", 200 - 8 * 4, y + 40, WHITE);
            number(is, best);
            text(screen, is, 208, y + 40, YELLOW);
        }
        return;
    }
    if (phase < READY) return;
    draw_number(screen, score, SCREEN_W - 4, 4, 2, YELLOW, PURPLE);
    if (best > 0) {
        char      is[12];
        const int len = number(is, best);
        text(screen, is, SCREEN_W - 4 - len * 8, 23, WHITE);
    }
}
