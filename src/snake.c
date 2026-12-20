// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "snake.h"

#include <math.h>
#include <string.h>

#include "badger.h"
#include "cave.h"
#include "demo.h"
#include "plat.h"
#include "repl.h"
#include "snake_head.h"
#include "sound.h"
#include "term.h"

#define PI     3.14159265f
#define MOST   2000  // characters that she can hold
#define SHOWN  22    // and that fit on her skin: 176 pixels, 44 % of the screen's width
#define YOUNG  14    // before she ate
#define EACH   8     // pixels from one to the next
#define NECK   8     // from the middle of the head to where the body begins
#define FIRST  6     // from there to the first character
#define TRAIL  512   // pixels of the way that are kept: more than SHOWN * EACH + NECK
#define THICK  6     // the body's radius
#define GULPS  12
#define CIRCLE (9 * 60)  // frames, once round when there is nothing to eat
#define WAVE   84    // pixels, one winding
#define HUNGRY (20 * 60)
#define READ   (3 * 60)  // frames that a line can be read before she eats it
#define BORED  (5 * 60)  // without food for so long, then she goes to her friend
#define LEAVE  20    // frames, from small to big
#define DUCK   10
#define FALLEN 400   // letters that fall at the same time

enum { NONE, TREMBLE, ALIVE, SHAKE, LENT };      // what there is; LENT: the game has her
// And what she does. MEET: she comes up next to the badger and looks at him;
// TYPE: at the prompt; BURP: next to him, with a word that has to come out;
// FRIEND: on her way to his head; COIL: there, she gets small; RIDE: she sits on it
enum { IDLE, REST, REACH, EAT, LURED, MEET, TYPE, BURP, FRIEND, COIL, RIDE };
enum { PLAIN, STOLEN };                          // a character; stolen: of a word that Python misses now

typedef struct {
    int16_t x, y;  // sixteenths of a pixel, in the world
} Point;
typedef struct {
    float   x, y, vx, vy;
    char    c;
    uint8_t colour;
    int16_t rest;  // frames that it still lies there; 0: it falls; below 0: it is gone
    int16_t age;
} Letter;
typedef struct {
    char    c;
    uint8_t colour;
} Char;

// The logo's colours
#define YELLOW 0xFE29
#define SHADE  0xE54A
#define PURPLE 0x6930
#define DARK   0x30C6
#define PINK   0xE92D
#define WHITE  0xFFBF

static int     state, mood, timer;  // timer: frames in this state or mood
static bool    coming;              // the tail is still in the ground, below where she came in
static bool    wanted;              // "snake" is a name in Python
static Point*  trail;               // trail[now] is the head, before it where it was
static uint8_t* dug;                // how many grains she took away there
static unsigned now;

// Everything she ate, as a ring. Her skin shows SHOWN of them, from "from" on.
// What she swallows comes in at the head and goes down the skin; the older ones
// leave it at the tail, and come round again later.
// reads: 1: from the head to the tail, when the head is on the left; -1: from the tail
static Char*   tape;
static int     count, from, reads;
static int     fresh;               // so many have still to come out of the head
static float   slide;               // pixels, 0 to EACH
static int     flip, turning;       // she has just turned: so many show it already

static int     size;                // pixels of body that are there
static float   x, y, aim, heading, look, phase, way;  // way: the part of a pixel not yet walked
static float   gaze;                // where she looks: the heading, when she moves
static int     facing;              // 1: the right
static int     raise;               // pixels that she still holds her head up, before she stands still
static float   speed;
static int     hunger;
static int     row, side;           // the line she eats, and the way: 1 to the right
static unsigned scrolled;
static char    word[TERM_W + 1];
static int     letters;             // of the word in her mouth
static int     gulp[GULPS];         // how far each bulge is, in pixels; 0: none
static int     mouth, tongue, glint, quake;
static int     lure_x, lure_y;
static unsigned frame;

static bool    met, stopped;        // she has looked at the badger already; she stands still now
static bool    behind_him;          // on her way to his head: past the place behind it
static bool    stay;                // snake.friend(): only lines from after that bring her down
static int     heart, heart_x, heart_y;
static int     ride;                // frames on his head
static int     peek, peek_to;       // and where she looks there: 1 or -1 as he does or not, 0: to us
static bool    nest;                // a coil of hers lies on his head: she is not all out of it, or not all in it
static int     leaving;             // frames until she comes out of it: LEAVE to 1
static int     duck;                // and until she is in it: 1 to DUCK
static int     nest_x, nest_y;      // where it was
static int     away;                // frames that he is not on the screen, with her on his head
static int     lost, lost_dir;      // frames without his head, while he is there
static int     peck;                // frames since she hit a key, backwards
static int     burping;             // frames; 0: no
static char    out[16];             // the word that comes out
static int     flown;               // so many of its letters have hit him
static float   still;               // 0 to 1: she stands still with her head up

static char    text[TERM_H][TERM_W];  // the screen as it was, to know how long each line is there
static int     age[TERM_H];
static bool    passed[TERM_H];      // it was there before snake.friend()
static unsigned watched;

static Letter  fallen[FALLEN + 1];  // the last one is the head
static Char*   spill;               // what was not on the skin falls out after that
static int     spills, spilt;
static Point   spot[SHOWN];         // and from these places
static int     spots;
static int16_t heap[WORLD_W];       // how high the letters lie in each column
static uint32_t seed = 88172645u;

static uint32_t rnd(void) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed;
}
static float some(void) {  // -1 to 1
    return (float)(int)(rnd() % 2001) * 0.001f - 1;
}
static float turned(float a) {  // -PI to PI
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}
static bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// Her place on the badger: on his head, between his ears; on his back while he
// digs head down. up: -1 in an upside-down world. False: no badger
static int     place_x, place_y;    // from his middle, in sixteenths: she slides from one to the other
static bool hers(int* px, int* py, int* dir, int* up) {
    int bx, by;
    if (!badger_where(&bx, &by)) return false;
    if (badger_head(px, py, dir)) lost_dir = *dir;
    else if (lost > 0 && lost < 30) *dir = lost_dir;  // he turns over, or so: she holds on
    else return false;
    *up = grains_gravity_now() < 0 ? -1 : 1;
    *px = bx + place_x / 16, *py = by + place_y / 16;
    return true;
}
static void place_step(bool at_once) {
    int bx, by, hx, hy, dir;
    if (!badger_where(&bx, &by)) return;
    if (!badger_head(&hx, &hy, &dir)) {
        if (lost < 30) lost++;
        return;
    }
    lost         = 0;
    const int up = grains_gravity_now() < 0 ? -1 : 1;
    if ((by - hy) * up < 4) hx = bx, hy = by - 11 * up;  // head down
    const int dx = (hx - bx) * 16 - place_x, dy = (hy - by) * 16 - place_y;
    // a nod or a step of his: with him; further: she slides there
    const bool near = dx * dx + dy * dy <= 48 * 48;
    place_x += near || at_once ? dx : dx / 6, place_y += near || at_once ? dy : dy / 6;
}

// Where the body is, so many pixels behind the head
static void behind(int far, int* px, int* py) {
    const Point a = trail[(now - (unsigned)far) % TRAIL], b = trail[(now - (unsigned)far + 1) % TRAIL];
    const int   w = far > 0 ? (int)(way * 16) : 0;
    *px = (a.x * 16 + (b.x - a.x) * w) >> 8, *py = (a.y * 16 + (b.y - a.y) * w) >> 8;
}

// ---- what she is made of

static int shown(void) {  // characters on the skin: she grows with the first ones that she eats
    const int n = YOUNG + (count - 24) / 4;
    return n > SHOWN ? SHOWN : n;
}
static int wrap(int i) {
    return (i % count + count) % count;
}
static Char on_skin(int i, int as) {  // the i-th behind the head
    return tape[wrap(as > 0 ? from + i : from + shown() - 1 - i)];
}
// New ones come before those that are on the skin, seen from the head
static void insert(const char* s, int n, int col) {
    if (n > MOST - count) n = MOST - count;
    if (n <= 0) return;
    const int before = shown();
    int       at     = 0;
    if (count > 0) at = reads > 0 ? wrap(from - fresh) : wrap(from + before + fresh);
    memmove(tape + at + n, tape + at, (size_t)(count - at) * sizeof(Char));
    for (int i = 0; i < n; i++) tape[at + i] = (Char){s[i], (uint8_t)col};
    if (count > 0 && (at <= from)) from += n;
    count += n;
    from = wrap(from);
    if (reads < 0) from = wrap(from - (shown() - before));  // longer at the tail
    fresh += n;
}
static void insert_text(const char* s, size_t len) {
    static char t[MOST + 1];
    int         n = 0;
    for (size_t i = 0; i < len && n < MOST; i++) {
        if (s[i] < 32 || s[i] >= 127 || (s[i] == ' ' && n > 0 && t[n - 1] == ' ')) continue;
        t[n++] = s[i];
    }
    insert(t, n, PLAIN);
}
// Before something new: the rest of the word at her head comes out first, or the new
// one would stand in the middle of it. And a space between them
static void space(void) {
    const int was = fresh;
    for (;;) {
        const int at = reads > 0 ? from - fresh : from + shown() - 1 + fresh;
        if (!letter(tape[wrap(at)].c) || !letter(tape[wrap(at - reads)].c)) break;
        if (++fresh > was + 12 || fresh + SHOWN >= count) {  // not a word: ones and zeros
            fresh = was;
            break;
        }
    }
    if (tape[wrap(reads > 0 ? from - fresh : from + shown() - 1 + fresh)].c != ' ') insert(" ", 1, PLAIN);
}
// The other way round. What still had to come out of her head is there at once: the
// characters change anyway, and no word gets cut in two
static void turn_round(void) {
    from  = wrap(reads > 0 ? from - fresh : from + fresh);
    fresh = 0;
    reads = -reads, flip = 1, turning = 0;
    if (mood == EAT) space();
}
static void skin_step(void) {
    // Words are right from the left to the right: when she has turned, the
    // characters change, one after the other from the head on
    if (flip > 0) {
        if (++flip > SHOWN + 3) flip = 0;
        return;
    }
    const float rate = fresh > 0 ? 1.5f + (float)fresh * 0.02f : 0.07f;
    slide += rate > 3 ? 3 : rate;
    if (slide >= EACH) {
        slide -= EACH;
        from = wrap(from - reads);
        if (fresh > 0) fresh--;
    }
    int bx, by;
    behind(size * 2 / 3, &bx, &by);
    const int to = mood == EAT ? -side : (float)bx - x > 24 ? 1 : (float)bx - x < -24 ? -1 : reads;
    if (to == reads) turning = 0;
    else if (++turning > 20 || mood == EAT) turn_round();
}
static void bulge(void) {
    for (int i = 0; i < GULPS; i++)
        if (gulp[i] == 0) {
            gulp[i] = 1;
            return;
        }
}

// ---- how long each line of the screen is there: every fourth frame

static void watch(void) {
    const unsigned went = term_scrolled() - watched;
    watched += went;
    for (int r = 0; r < TERM_H && went > 0; r++) {
        const unsigned of = (unsigned)r + went;
        if (of < TERM_H) memcpy(text[r], text[of], TERM_W), age[r] = age[of], passed[r] = passed[of];
        else memset(text[r], ' ', TERM_W), age[r] = 0, passed[r] = false;
    }
    const int typed = term_typed();
    for (int r = 0; r < TERM_H; r++) {
        bool same = r < typed;
        for (int c = 0; c < TERM_W; c++) {
            const char k = term_at(c, r);
            if (k != text[r][c]) text[r][c] = k, same = false;
        }
        if (same) age[r] += 4;
        else age[r] = 0, passed[r] = false;
    }
}

// ---- she comes and goes

// Below the screen, on her way up; near the badger, in front of him
static void enter(int camera) {
    int bx, by;
    x = 120 + (float)(rnd() % 160), y = (float)(camera + SCREEN_H + 12);
    if (badger_where(&bx, &by)) {
        int hx, hy, dir;
        if (!badger_head(&hx, &hy, &dir)) dir = 1;
        if (bx + dir * 80 < 8 || bx + dir * 80 > WORLD_W - 8) dir = -dir;
        x = (float)(bx + dir * 66);
        if (!met && mood == IDLE) mood = MEET;
    }
    for (int i = 0; i < TRAIL; i++) {
        const int deep = i < 64 ? i : 64;
        trail[(now - (unsigned)i) % TRAIL] = (Point){(int16_t)(x * 16), (int16_t)((y + (float)deep) * 16)};
    }
    memset(dug, 0, TRAIL);
    memset(gulp, 0, sizeof(gulp));
    size = EACH, coming = true;  // the rest comes out of the ground behind her: the camera may go down there
    aim = heading = look = gaze = -PI / 2;
    phase = way = speed = 0;
    timer = letters = raise = 0;
    stopped = behind_him = nest = false;
    leaving = duck = 0;
}
static void start(void) {
    if (trail == NULL) {
        trail = plat_alloc(TRAIL * sizeof(Point)), dug = plat_alloc(TRAIL);
        tape = plat_alloc(MOST * sizeof(Char)), spill = plat_alloc(2 * MOST * sizeof(Char));
    }
    state = TREMBLE, mood = IDLE, timer = 0, quake = 110;
    hunger = heart = flip = turning = count = from = 0;
    met = stay = nest = false;
    leaving = duck = away = burping = peck = 0, still = 0;
    reads = 1, facing = 1, slide = 0;
    // Nothing eaten yet: ones and zeros. These say "snk"
    insert("011100110110111001101011", 24, PLAIN);
    fresh = 0;
    for (int r = 0; r < TERM_H; r++) age[r] = 0, passed[r] = false;
    sound_event(SOUND_SNAKE);
}
static void tumble(Letter* l);
static void fall_apart(void) {
    // what still lies there of the one before turns to grains now
    for (int i = 0; i <= FALLEN; i++)
        if (fallen[i].rest >= 0) fallen[i].rest = 1, tumble(&fallen[i]);
    for (int c = 0; c < WORLD_W; c++) heap[c] = INT16_MAX;
    const int n = mood == RIDE ? 0 : size / EACH < shown() ? size / EACH : shown();
    spots = 0;
    for (int i = 0; i < n; i++) {
        int px, py;
        behind(NECK + FIRST + i * EACH, &px, &py);
        if (py >= WORLD_H) continue;
        spot[spots++] = (Point){(int16_t)px, (int16_t)py};
        const Char k = on_skin(i, reads);
        if (k.c != ' ') fallen[i] = (Letter){(float)(px - 4), (float)(py - 4), some() * 0.7f, -0.6f - 0.9f * (float)(rnd() % 100) / 100, k.c, k.colour, 0, 0};
    }
    if (spots == 0) spot[spots++] = (Point){(int16_t)x, (int16_t)(y < WORLD_H - 8 ? y : WORLD_H - 8)};
    // the others wait for their turn
    memmove(spill, spill + spilt, (size_t)(spills - spilt) * sizeof(Char));
    spills -= spilt, spilt = 0;
    for (int i = n; i < count && spills < 2 * MOST; i++) {
        const Char k = on_skin(i, reads);
        if (k.c != ' ') spill[spills++] = k;
    }
    if (y < WORLD_H) fallen[FALLEN] = (Letter){x - 4, y - 4, some(), -1.8f, '\0', 0, 0, 0};
    sound_event(SOUND_LAND);
}
static void spill_step(void) {
    if (spilt == spills) {
        spilt = spills = 0;
        return;
    }
    int i = 0;
    for (int n = 0; n < 3 && spilt < spills; n++) {
        while (i < FALLEN && fallen[i].rest >= 0) i++;
        if (i == FALLEN) return;  // wait until some have turned to grains
        const Point p = spot[rnd() % (unsigned)spots];
        const Char  k = spill[spilt++];
        fallen[i] = (Letter){(float)(p.x - 4), (float)(p.y - 4), some() * 1.1f, -0.8f - 1.6f * (float)(rnd() % 100) / 100, k.c, k.colour, 0, 0};
    }
}

void snake_reset(void) {
    state = NONE, quake = 0, wanted = nest = false;
    burping = 0;
    heart = spills = spilt = 0;
    for (int i = 0; i <= FALLEN; i++) fallen[i].rest = -1;
}
void snake_imported(bool is) {
    wanted = is;
    if (is && state == NONE) start();
    if (!is && (state == TREMBLE || state == ALIVE)) {
        repl_heal();
        // not seen yet: nothing to fall apart
        state = state == ALIVE ? SHAKE : NONE, timer = 0;
        mouth = quake = heart = burping = 0;
        sound_event(SOUND_SNAKE);
    }
}
int snake_tremble(void) {
    return quake > 0 ? (int)(rnd() % 3) : 0;
}
// From his head, or half small already: she is herself again, and hunts
static void come_down(int to) {
    if (mood == RIDE) {
        int hx, hy, dir = facing, up;
        nest = hers(&hx, &hy, &dir, &up);
        if (nest) x = (float)hx, y = (float)(hy - 8 * up), nest_x = hx, nest_y = hy, leaving = LEAVE;
        for (int i = 0; i < TRAIL; i++) trail[i] = (Point){(int16_t)(x * 16), (int16_t)(y * 16)};
        memset(dug, 0, TRAIL);
        memset(gulp, 0, sizeof(gulp));
        size = EACH, way = speed = phase = 0;
        // over his back, not past his face
        facing = -dir;
        aim = heading = look = gaze = dir > 0 ? -PI * 0.75f : -PI * 0.25f;
        if (y < 20) aim = heading = look = gaze = dir > 0 ? PI : 0;
    }
    if (mood == COIL) nest = false, duck = 0;
    if (mood == RIDE || mood == COIL || mood == FRIEND) {
        coming = stopped = behind_him = stay = false;
        raise = 0;
    }
    mood = to, timer = 0;
}
static void swallow(bool gap);
static void love(float hx, float hy);
void snake_feed(const char* s, size_t len) {
    if (len == 0 || state == SHAKE) return;
    if (state == NONE) start();
    space();
    insert_text(s, len < MOST ? len : MOST);
    hunger = 0;
    if (state == ALIVE && mood >= FRIEND) come_down(IDLE);
    if (state == ALIVE) bulge(), mouth = 12;
    sound_event(SOUND_BITE);
}
// The game takes her, and gives her back
bool snake_lend(int* px, int* py) {
    *px = *py = -1;
    if (state == ALIVE) {
        if (mood == RIDE) come_down(IDLE);
        swallow(false);
        mood = IDLE, timer = 0, raise = 0, burping = heart = leaving = duck = 0;
        stopped = nest = stay = coming = false;
        size -= 12;
        if (size > EACH) return false;
        *px = (int)x, *py = (int)y;
    }
    state = LENT, quake = 0;
    if (spilt == spills)
        for (int c = 0; c < WORLD_W; c++) heap[c] = INT16_MAX;
    return true;
}
void snake_back(void) {
    if (state != LENT) return;
    state = NONE;
    if (wanted) start();
}
void snake_drop(char c, bool pink, int px, int py) {
    int i = c == '\0' ? FALLEN : 0;
    while (c != '\0' && i < FALLEN && fallen[i].rest >= 0) i++;
    if (c == ' ' || (c != '\0' && i == FALLEN)) return;
    fallen[i] = (Letter){(float)(px - 4), (float)(py - 4), some(), -0.5f - 1.6f * (float)(rnd() % 100) / 100, c, pink ? STOLEN : PLAIN, 0, 0};
}
bool snake_rides(void) {
    return state == ALIVE && mood == RIDE;
}
int snake_length(void) {
    return state == NONE || state == SHAKE ? 0 : count;
}
void snake_go(int to_x, int to_y) {
    if (state == SHAKE) return;
    if (state == NONE) start();
    lure_x = to_x < 8 ? 8 : to_x > SCREEN_W - 8 ? SCREEN_W - 8 : to_x;
    lure_y = to_y < 8 ? 8 : to_y > SCREEN_H - 8 ? SCREEN_H - 8 : to_y;
    if (state == ALIVE) swallow(false), come_down(LURED);
    else mood = LURED;  // she goes there when she has come up
}
void snake_friend(void) {
    int bx, by;
    if (state == SHAKE || !badger_where(&bx, &by)) return;
    if (state == NONE) start();
    watch();
    for (int r = 0; r < TERM_H; r++) passed[r] = true;
    stay = true;
    if (state == ALIVE) swallow(false);
    if (mood >= FRIEND) return;
    mood = FRIEND, timer = raise = 0;
    stopped = behind_him = false;
}

bool snake_prompt(void) {
    if (state != ALIVE || burping > 0) return false;
    if (mood != TYPE) {
        swallow(false);
        come_down(TYPE);
        raise = 0, stopped = false;
    }
    return stopped;
}
void snake_peck(void) {
    peck = 8;
    if (mood == TYPE) timer = 0;
}
// She waits for what comes, and eats that: not what stood there before
void snake_wait(void) {
    int c, r;
    term_cursor(&c, &r);
    watch();
    for (int i = 0; i < TERM_H; i++) passed[i] = i < r - 1;
    stay = true;
    if (state == ALIVE && mood == TYPE) mood = REST, timer = 0;
}

// ---- a word comes back

#define SWELL  56  // frames, from her belly to her head
#define APART  14  // from letter to letter
#define FLIGHT 28
#define HANG   36  // the word can be read, and he does not know yet
#define DROP   12
#define WIDE   17  // pixels: twice as big as what is typed
#define SPOKEN 1000  // the word is back
void snake_burp(void) {
    if (state == TREMBLE && repl_missed() != NULL) repl_mend(repl_missed());
    if (state != ALIVE || burping > 0 || mood == BURP) return;
    if (mood == RIDE) {
        burping = 1;
        return;
    }
    swallow(false);
    come_down(BURP);
    raise = 0, stopped = false;
}
// Its letters on her skin are only letters again
static void disown(void) {
    const int n = (int)strlen(out);
    for (int i = 0; i + n <= count; i++) {
        int k = 0;
        while (k < n && tape[i + k].c == out[k] && tape[i + k].colour == STOLEN) k++;
        for (int j = 0; k == n && j < n; j++) tape[i + j].colour = PLAIN;
    }
}
// Where the n-th letter is: out of her mouth, up, and in its place over his head;
// when the whole word hangs there, one after the other falls on him. False: not in the air
static int falls_at(int n) {
    return SWELL + ((int)strlen(out) - 1) * APART + FLIGHT + HANG + n * APART;
}
static bool flies(int n, float* px, float* py) {
    const int t = burping - SWELL - n * APART, down = burping - falls_at(n), all = (int)strlen(out);
    if (n < flown || t < 0 || n >= all || down > DROP) return false;
    int hx, hy, dir, up = 1;
    const float mx = x + (float)facing * 8, my = y;
    float       tx = mx + (float)facing * 30, ty = my + 20;
    if (hers(&hx, &hy, &dir, &up)) tx = (float)hx, ty = (float)(hy - (mood == RIDE ? 26 : 8) * up);
    const float half = (float)(all * WIDE) / 2, left = tx < half + 4 ? half + 4 : tx > WORLD_W - half - 4 ? WORLD_W - half - 4 : tx;
    const float wx = left - half + ((float)n + 0.5f) * WIDE, wy = ty - 34 * (float)up + 1.5f * sinf((float)(burping + n * 9) * 0.15f);
    if (down >= 0) {
        const float at = (float)(down * down) / (DROP * DROP);
        *px = wx + (tx - wx) * at, *py = wy + (ty - wy) * at;
        return true;
    }
    const float at = t < FLIGHT ? (float)t / FLIGHT : 1, soft = at * (2 - at);
    *px = mx + (wx - mx) * soft, *py = my + (wy - my) * soft - 40 * (float)up * at * (1 - at);
    return true;
}
static void burp_step(void) {
    if (burping == 0) return;
    burping++;
    if (burping == SWELL) {
        const char* missed = repl_missed();
        out[0] = '\0', flown = 0;
        if (missed != NULL) strncpy(out, missed, sizeof(out) - 1);
        sound_event(SOUND_BURP);
    }
    if (burping < SWELL) return;
    const int n = (int)strlen(out);
    if (burping < SWELL + n * APART + 12) mouth = 2;
    float px, py;
    if (flown < n && burping == falls_at(flown) + DROP) {
        int bx, by;
        if (badger_where(&bx, &by)) {
            badger_bonk(172);
        } else if (flies(flown, &px, &py)) {  // nobody there: sand
            const uint8_t* bits = term_bits(out[flown]);
            for (int i = 0; i < 256; i++) {
                const int gx = (int)px - 8 + i / 16, gy = (int)py - 8 + i % 16;
                if (bits[i / 32] >> (i % 16 / 2) & 1 && grains_at(gx, gy) == G_AIR) grains_fill(G_LETTER, gx, gy, 1, 1);
            }
        }
        flown++;
        sound_event(SOUND_LAND);
    }
    if (flown < n || burping < SWELL + 40) return;
    if (n > 0 && burping < SPOKEN) {
        repl_mend(out), disown();
        burping = SPOKEN;
        return;
    }
    // and she listens what he does with it
    if (n > 0 && burping == SPOKEN + 70) love(x - (float)facing * 18, y - 8);
    if (n > 0 && burping < SPOKEN + 190) return;
    burping = 0;
    if (mood == BURP) mood = IDLE, timer = 0, stopped = false;
}

// ---- eating

// The line to eat: the nearest, but one with a function in it that still works
// is worth a long way. From the end that is nearer
static bool choose(int camera) {
    int best = 1 << 30, best_row = 0, best_side = 1;
    for (int r = 0; r < term_typed(); r++) {
        if (age[r] < READ || (stay && passed[r])) continue;  // somebody may still read it
        int  a = -1, b = -1, n = 0;
        bool whole = false;
        char w[TERM_W + 1];
        for (int c = 0; c <= TERM_W; c++) {
            const char k = c < TERM_W ? term_at(c, r) : ' ';
            if (k != ' ') b = c, a = a < 0 ? c : a;
            if (letter(k)) {
                w[n++] = k;
            } else {
                w[n] = '\0', n = 0;
                whole |= repl_whole(w);
            }
        }
        if (a < 0) continue;
        for (int s = -1; s <= 1; s += 2) {
            const int dx = (s > 0 ? a : b) * 8 + 4 - (int)x, dy = r * 8 + 4 + camera - (int)y;
            // what lies behind her costs a turn
            const int back = (float)dx * cosf(aim) + (float)dy * sinf(aim) < 0 ? 60 : 0;
            const int cost = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) + back - (whole ? 500 : 0);
            if (cost < best) best = cost, best_row = r, best_side = s;
        }
    }
    if (best == 1 << 30) return false;
    if (mood >= FRIEND) come_down(REACH);
    row = best_row, side = best_side;
    mood = REACH, timer = 0, letters = 0, raise = 0, stopped = false;
    return true;
}
static void swallow(bool gap) {
    if (letters == 0) return;
    word[letters] = '\0';
    const bool ours = repl_whole(word);
    if (ours) repl_break(word);
    insert(word, letters, ours ? STOLEN : PLAIN);
    if (gap) insert(" ", 1, PLAIN);
    letters = 0;
    bulge();
}
static void bite(int camera) {
    const float mx = x + cosf(heading) * 5, my = y + sinf(heading) * 5, dy = (float)(row * 8 + 4 + camera) - my;
    if (dy > 9 || dy < -9) return;
    // in the order of the line, one in a frame; also what she just slipped past, or a word loses its end
    for (int c = side > 0 ? 0 : TERM_W - 1; c >= 0 && c < TERM_W; c += side) {
        const float ahead = ((float)(c * 8 + 4) - mx) * (float)side;
        if (ahead > 6) return;
        if (ahead < -36) continue;
        const char k = term_take(c, row);
        if (k == ' ') continue;
        text[row][c] = ' ';
        mouth  = 5;
        hunger = 0;
        sound_event(SOUND_BITE);
        const char next = term_at(c + side, row);
        if (!letter(k)) {
            swallow(false);
            insert(&k, 1, PLAIN);
            if (next == ' ') insert(" ", 1, PLAIN);
            return;
        }
        if (letters < TERM_W) {
            if (side < 0) memmove(word + 1, word, (size_t)letters);
            word[side < 0 ? 0 : letters] = k;
            letters++;
        }
        if (!letter(next)) swallow(next == ' ');
        return;
    }
}
static bool more_ahead(void) {
    for (int c = 0; c < TERM_W; c++)
        if (term_at(c, row) != ' ' && (float)(c * 8 + 4 - (int)x) * (float)side > -4) return true;
    return false;
}

// ---- moving

// The head takes the grains away, some fly; where the tail has left, loose earth
// stays. Not at the badger: the ground he stands on is his
static bool his(int px, int py) {
    int bx, by;
    return badger_where(&bx, &by) && px > bx - 22 && px < bx + 22 && py > by - 22 && py < by + 18;
}
// Above the last cave the earth closes behind her: there the film ends, and all her
// lines are eaten at the same height. The badger's shaft stays open
static bool closes(int py) {
    return py > CAVE_TOP - 100 && py < CAVE_TOP + 14 && cave_whole();
}
static void dig(void) {
    const int cx = (int)x, cy = (int)y;
    int       n = 0;
    dug[now % TRAIL] = 0;
    if (his(cx, cy)) return;
    for (int j = -THICK; j <= THICK; j++)
        for (int i = -THICK; i <= THICK; i++) {
            if (i * i + j * j > THICK * THICK + 4) continue;
            const int k = grains_at(cx + i, cy + j);
            if (k == G_AIR || k == G_WATER || k == G_STONE || k == G_BONE || k == G_CRYSTAL) continue;  // what is old stays whole
            grains_fill(G_AIR, cx + i, cy + j, 1, 1);
            n++;
        }
    for (int i = 0; i < 2 && n > 1 && !closes(cy); i++) {
        const int fx = cx + (int)(rnd() % 27) - 13, fy = cy - (int)(rnd() % 16);
        if (grains_at(fx, fy) == G_AIR) grains_fill(G_SAND, fx, fy, 1, 1), n--;
    }
    dug[now % TRAIL] = (uint8_t)n;
}
static void leave(unsigned where) {
    const Point p = trail[where % TRAIL];
    if (dug[where % TRAIL] > 0 && closes(p.y / 16)) {
        dug[where % TRAIL] = 0;
        for (int j = -THICK - 2; j <= THICK + 2; j++)
            for (int i = -THICK - 2; i <= THICK + 2; i++) {
                const int px = p.x / 16 + i, py = p.y / 16 + j, rough = py * 5 / 3 % 4;
                if ((px > 182 + rough && px < 214 + rough) || (py >= CAVE_TOP && px > 50 && px < 354) || grains_at(px, py) != G_AIR) continue;
                grains_fill(G_DIRT, px, py, 1, 1);
            }
        return;
    }
    for (int n = dug[where % TRAIL] * 3 / 4; n > 0; n--) {
        const int px = p.x / 16 + (int)(rnd() % 11) - 5, py = p.y / 16 + (int)(rnd() % 11) - 5;
        if (grains_at(px, py) == G_AIR) grains_fill(G_SAND, px, py, 1, 1);
    }
    dug[where % TRAIL] = 0;
}
static void step(void) {  // one pixel on
    x += cosf(heading), y += sinf(heading);
    now++;
    trail[now % TRAIL] = (Point){(int16_t)(x * 16), (int16_t)(y * 16)};
}
// The same, winding round the way she wants to go
static void walk(float wide, float turn) {
    const float off = turned(aim - look);
    look = turned(look + (off > turn ? turn : off < -turn ? -turn : off));
    phase += 2 * PI / WAVE;
    if (phase > 2 * PI) phase -= 2 * PI;
    heading = turned(look + wide * cosf(phase));
    step();
    dig();
    if (size < shown() * EACH) size++;  // she grows: the tail waits
    else coming = false;
    leave(now - (unsigned)(size + NECK + 6));
}
static bool on_text(int camera) {  // some of her lies on the line that is typed
    int cc, cr;
    term_cursor(&cc, &cr);
    const int top = term_typed() * 8 + camera - 8, low = cr * 8 + 16 + camera;
    for (int d = 0; d < size + NECK; d += 6) {
        int px, py;
        behind(d, &px, &py);
        if (py > top && py < low && px < (cr > term_typed() ? SCREEN_W : cc * 8 + 24)) return true;
    }
    return false;
}
static void love(float hx, float hy) {
    heart = 100, heart_x = (int)hx, heart_y = (int)hy;
}

// On the way to his head, and there
static void to_friend(void) {
    float hx, hy;
    int   ix, iy, dir, up;
    place_step(mood == FRIEND);
    if (!hers(&ix, &iy, &dir, &up)) {
        come_down(IDLE);
        return;
    }
    hx = (float)ix, hy = (float)(iy - 15 * up);
    if (mood == FRIEND) {
        const float gx = behind_him ? hx : hx - (float)dir * 26, gy = behind_him ? hy : hy - 8 * (float)up;
        const float dx = gx - x, dy = gy - y, d = sqrtf(dx * dx + dy * dy);
        if (!behind_him && (d < 12 || (timer > 8 * 60 && d < 60))) behind_him = true;
        if (behind_him && d < 8) {
            mood = COIL, timer = 0, way = 0;
            love(hx, hy - 10);
            return;
        }
        if (behind_him && d > 70) behind_him = false;
        aim = atan2f(dy, dx);
        const float want = (d > 60 ? 2.4f : 1.7f);
        speed += (want - speed) * 0.08f, way += speed;
        while (way >= 1) walk(d > 70 ? 0.9f : d * 0.9f / 70, d > 60 ? 0.09f : 0.2f), way -= 1;
        return;
    }
    // she holds on to him and pulls the rest of her in
    for (int n = 0; n < 6; n++) {
        const float dx = hx - x, dy = hy - y;
        if (dx * dx + dy * dy < 1.5f) break;
        heading = atan2f(dy, dx);
        step();
        dug[now % TRAIL] = 0;
        size++;
    }
    for (int n = 0; n < 5 && size > 0; n++) size--, leave(now - (unsigned)(size + NECK + 6));
    coming = false;
    gaze = dir > 0 ? 0 : PI, facing = dir;
    if (size < 90) nest = true;
    // she dives into her coil with a big head, and comes out of it with a small one
    if (size < 14 && ++duck > DUCK) mood = RIDE, ride = duck = 0, peek = peek_to = 1, timer = 0;
}
// While she comes out of the coil on his head he may walk: the end of her goes with him
static bool hold_on(void) {
    int hx, hy, dir, up;
    place_step(false);
    if (!hers(&hx, &hy, &dir, &up)) {
        nest = false, leaving = 0;
        return false;
    }
    const int dx = (hx - nest_x) * 16, dy = (hy - nest_y) * 16, all = size + NECK;
    nest_x = hx, nest_y = hy;
    if (dx > 512 || dx < -512 || dy > 512 || dy < -512) {  // he is suddenly somewhere else: without her
        nest = false, leaving = 0;
        return false;
    }
    if (dx != 0 || dy != 0)
        for (int i = leaving > 0 ? 0 : 1; i < TRAIL; i++) {
            Point*    p = &trail[(now - (unsigned)i) % TRAIL];
            const int w = leaving > 0 || i > all ? all : i;
            p->x = (int16_t)(p->x + dx * w / all), p->y = (int16_t)(p->y + dy * w / all);
        }
    if (leaving == 0) {
        if (size >= shown() * EACH) nest = false;
        return false;
    }
    x += (float)dx / 16, y += (float)dy / 16;
    leaving--;
    return true;
}

static void live(int camera) {
    const int went = (int)(term_scrolled() - scrolled);
    scrolled += (unsigned)went;
    row -= went;
    timer++, hunger++;
    static int was;  // the camera, a frame ago
    if (mouth > 0) mouth--;
    if (heart > 0) heart--;
    for (int i = 0; i < GULPS; i++)
        if (gulp[i] > 0 && (gulp[i] += 3) > size) gulp[i] = 0;
    if (count > 0) skin_step();
    if (peck > 0) peck--;
    burp_step();

    if (mood == RIDE) {
        int hx, hy, dir, up;
        place_step(false);
        if (!hers(&hx, &hy, &dir, &up)) {
            come_down(IDLE);
            return;
        }
        x = (float)hx, y = (float)(hy - 9 * up), facing = dir * (peek < 0 ? -1 : 1), gaze = facing > 0 ? 0 : PI;
        if (++ride % 90 == 0) peek_to = (int)(rnd() % 5) - 2, peek_to = peek_to > 1 ? 1 : peek_to < -1 ? -1 : peek_to;
        if (ride % 7 == 0) peek += peek_to > peek ? 1 : peek_to < peek ? -1 : 0;  // past us to the other side
        // the camera went elsewhere, without him: after it
        away = hy < camera || hy >= camera + SCREEN_H ? away + 1 : 0;
        if (away > 3 * 60) away = 0, come_down(IDLE);
        else if (ride % 12 == 0 && burping == 0) choose(camera);
        was = camera;
        return;
    }
    still += ((stopped ? 1.0f : 0.0f) - still) * 0.12f;
    if (nest && mood != COIL && hold_on()) {
        was = camera;
        return;
    }
    // Left behind by the camera: after it, and when nothing is to be seen, again from below
    const float out = y < (float)camera ? (float)camera - y : y - (float)(camera + SCREEN_H);
    if (out > 120) {
        bool seen = false;
        for (int d = 0; d < size && !seen; d += EACH) {
            int px, py;
            behind(d, &px, &py);
            seen = py > camera - 8 && py < camera + SCREEN_H + 8;
        }
        if (!seen && camera == was) enter(camera);
    }
    was = camera;
    if (mood == FRIEND || mood == COIL) {
        if (timer % 12 == 0 && choose(camera)) return;
        if (mood >= FRIEND) to_friend();
        gaze = mood == FRIEND ? turned(gaze + turned(heading - gaze) * 0.3f) : gaze;
        return;
    }

    if ((mood == REACH || mood == EAT) && (row < 0 || row >= term_typed())) swallow(false), mood = IDLE, timer = 0;
    if ((mood == IDLE || mood == REST) && frame % 12 == 0) choose(camera);

    float goal_x, goal_y, wide = 1.1f, want = 1.45f + 0.35f * (float)(hunger > HUNGRY ? HUNGRY : hunger) / HUNGRY;
    float turn = 0.08f, room = 40;  // room: so far she stays from the badger
    int   cc, cr, bx = 0, by = 0;
    const bool friend = badger_where(&bx, &by);
    term_cursor(&cc, &cr);
    int       sx, sy, sd;
    if (mood == IDLE && timer > BORED && badger_head(&sx, &sy, &sd) && sy > camera && sy < camera + SCREEN_H) {
        mood = FRIEND, timer = 0, behind_him = false;
        return;
    }
    switch (mood) {
        case REACH: {
            int c = side > 0 ? 0 : TERM_W - 1;
            while (c >= 0 && c < TERM_W && term_at(c, row) == ' ') c += side;
            if (c < 0 || c >= TERM_W || timer > 12 * 60) {
                mood = IDLE, timer = 0;
            }
            goal_x = (float)(c * 8 + 4 - side * 14), goal_y = (float)(row * 8 + 4);
            const float dx = goal_x - x, dy = goal_y + (float)camera - y, d = dx * dx + dy * dy;
            if (d < 60 * 60) wide = 1.1f * d / 3600, turn = 0.12f, room = 0;
            if (d < 12 * 12) mood = EAT, timer = 0, space();
            break;
        }
        case EAT:
            goal_x = x + (float)side * 18, goal_y = (float)(row * 8 + 4);
            wide = 0.22f, turn = 0.12f, room = 0;
            bite(camera);
            if (!more_ahead()) {
                swallow(false);
                mood = IDLE, timer = 0;
                choose(camera);
            }
            break;
        case LURED:
            // round it
            goal_x = (float)lure_x + 30 * cosf((float)timer * 0.05f), goal_y = (float)lure_y + 30 * sinf((float)timer * 0.05f);
            if ((x - lure_x) * (x - lure_x) + (y - lure_y - camera) * (y - lure_y - camera) < 50 * 50) wide = 0.3f;
            want = 1.7f;
            if (timer > 5 * 60) mood = IDLE, timer = 0;
            break;
        case MEET:
            // straight up out of the earth, next to him
            goal_x = x < (float)bx ? (float)bx - 42 : (float)bx + 42, goal_y = (float)(by - 4 - camera);
            room = 22, wide = 0.5f, turn = 0.16f;
            if (y > (float)by + 12) goal_x = x;  // out of the water first, when there is some beside him
            if (y > (float)by + 30) goal_y += 30;
            else wide = 0.1f;
            if (!stopped && (y < (float)by - 2 || timer > 7 * 60)) stopped = true, timer = 0;
            if (stopped && timer == 25) love(x, y - 12);
            if (stopped && timer > 130) {
                met = true, mood = IDLE, timer = 0, stopped = false;
                phase = x > (float)bx ? PI / 2 : PI * 1.5f;  // the first winding: the way she looks
                choose(camera);
            }
            break;
        case TYPE:  // up to it from below, beside where her line will end
            goal_x = (float)(cc * 8 < 200 ? (cc < 5 ? 5 : cc) * 8 + 110 - (int)strlen(term_line()) * 8 : cc * 8 - 90), goal_y = (float)(cr * 8 + (y > (float)(cr * 8 + 30 + camera) ? 46 : 12));
            room = 0, turn = 0.12f;
            if (stopped && timer > 5 * 60) mood = IDLE, timer = 0, stopped = false;
            break;
        case BURP:  // as MEET, but she may come from above
            if (!badger_head(&sx, &sy, &sd)) sd = x < (float)bx ? 1 : -1;  // the side where she is
            goal_x = (float)(bx - sd * 48), goal_y = (float)(by + (grains_gravity_now() < 0 ? 20 : -20) - camera);  // behind his back: his words come on the other side
            room = 22, turn = 0.12f;
            if (!friend || timer > 7 * 60) goal_x = x, goal_y = y - (float)camera;
            if (!stopped && (goal_x - x) * (goal_x - x) + (goal_y + (float)camera - y) * (goal_y + (float)camera - y) < 30 * 30) wide = 0.3f;
            if (!stopped && (goal_x - x) * (goal_x - x) + (goal_y + (float)camera - y) * (goal_y + (float)camera - y) < 100) stopped = true, burping = 1;
            break;
        default:  // round and round under the prompt, then she waits next to it
            goal_y = (float)(cr * 8 + 76 < 180 ? cr * 8 + 76 : 180);
            if (timer < CIRCLE) {
                const float a = 2 * PI * (float)timer / CIRCLE;
                goal_x = 200 + 150 * cosf(a), goal_y += 28 * sinf(a);
            } else {
                goal_x = (float)(cc * 8 + (cc * 8 < 250 ? 90 : -90));
            }
            break;
    }
    if (mood == REACH || mood == EAT) term_wake();  // she sees it, so we do
    const float dx = goal_x - x, dy = goal_y + (float)camera - y;
    if (mood == IDLE && timer >= CIRCLE && dx * dx + dy * dy < 400 && raise == 0) raise = 24;
    if (mood == TYPE && !stopped && raise == 0 && dx * dx + dy * dy < 200) raise = y > (float)(cr * 8 + 30 + camera) ? 30 : 1;
    if (mood == TYPE && raise == 1) raise = 0, stopped = true, timer = 0;
    if (mood == IDLE && raise == 1) {  // she holds her head up and stands still; but not on what is typed
        raise = 0;
        mood  = on_text(camera) ? IDLE : REST;
        timer = mood == REST ? 0 : CIRCLE / 2;
    }
    if (mood == REST && (timer > 12 * 60 || (timer % 12 == 0 && on_text(camera)))) mood = IDLE, timer = 0;
    stopped = mood == REST || ((mood == MEET || mood == TYPE || mood == BURP) && stopped);
    float to = heading;
    if (stopped) {
        want = 0;
        if (mood == REST || mood == TYPE) to = atan2f((float)(cr * 8 + 4 + camera) - y, (float)(cc * 8 + 4) - x);
        else to = atan2f((float)by - 12 - y, (float)bx - x);
    } else {
        aim = raise > 0 ? -PI / 2 : atan2f(dy, dx);
        if (raise > 0) wide = 0, turn = 0.16f;
        const float ox = x - (float)bx, oy = y - (float)by, d = sqrtf(ox * ox + oy * oy);
        if (friend && d < room && d > 1) {  // round him, not through him
            const float part = (room - d) / 16;
            aim = atan2f(sinf(aim) + oy / d * part * 2, cosf(aim) + ox / d * part * 2);
            turn = 0.16f, wide = 0.2f;
        }
    }
    gaze = turned(gaze + turned(to - gaze) * (stopped ? 0.1f : 0.35f));
    if (out > 20) want += 1.5f;
    speed += (want - speed) * (stopped ? 0.25f : 0.08f);
    way += speed;
    if (stopped && speed < 0.1f) way = 0;
    while (way >= 1) {
        walk(wide, turn), way -= 1;
        if (raise > 1) raise--;
    }
}

static bool solid(int px, int py) {
    const int k = grains_at(px, py);
    return k != G_AIR && k != G_WATER;
}
static bool lies(float fx, float fy) {
    const int px = (int)fx, py = (int)fy + 8;
    if (solid(px + 1, py) || solid(px + 5, py)) return true;
    for (int i = 1; i < 7; i += 2)
        if (px + i >= 0 && px + i < WORLD_W && py >= heap[px + i] && py < heap[px + i] + 12) return true;
    return false;
}
// It lies there no more
static void rise(const Letter* l) {
    for (int i = (int)l->x; i < (int)l->x + 8; i++)
        if (i >= 0 && i < WORLD_W && heap[i] == (int)l->y) heap[i] = (int16_t)(heap[i] + 8);
}
static void tumble(Letter* l) {
    if (++l->age > 6 * 60 && l->rest == 0) l->rest = 1;
    if (l->rest > 0) {
        const int px = (int)l->x, py = (int)l->y;
        if (--l->rest > 1) {
            if (l->rest % 8 == 0 && !lies(l->x, l->y)) rise(l), l->rest = 0;  // what it lay on is gone
            return;
        }
        l->rest = -1;
        rise(l);
        // It turns to grains
        const uint8_t* bits = term_bits(l->c);
        for (int i = 0; i < 64; i++)
            if ((l->c == '\0' ? rnd() & 1 : bits[i / 8] >> (i % 8) & 1) && grains_at(px + i / 8, py + i % 8) == G_AIR)
                grains_fill(G_LETTER, px + i / 8, py + i % 8, 1, 1);
        return;
    }
    l->vy += 0.13f;
    if (l->vy > 4) l->vy = 4;
    l->x += l->vx;
    if (l->x < 0 || l->x > WORLD_W - 8) l->vx = -l->vx, l->x += 2 * l->vx;
    if (l->vy < 0) {
        l->y += l->vy;
        return;
    }
    for (float left = l->vy; left > 0; left -= 1) {
        if (!lies(l->x, l->y)) {
            l->y += left < 1 ? left : 1;
            continue;
        }
        if (l->vy > 0.9f) {
            l->vy *= -0.42f, l->vx = l->vx * 0.7f + some() * 0.5f;
            return;
        }
        // another came to lie here: it pushes itself up, on top
        for (int i = 1; i < 7; i++) {
            const int c = (int)l->x + i, over = c >= 0 && c < WORLD_W ? (int)l->y + 8 - heap[c] : 0;
            if (over < 1 || over > 12) continue;
            l->y -= 1, l->vy = l->vx = 0;
            return;
        }
        // down the side of the heap, when there is room
        const int s = l->vx < 0 ? -1 : 1;
        for (int i = s; i == s || i == -s; i -= 2 * s) {
            if (!lies(l->x + (float)(5 * i), l->y + 4) && !solid((int)l->x + 3 + 5 * i, (int)l->y + 4)) {
                l->vx = 0.6f * (float)i, l->vy = -0.4f;
                return;
            }
            if (i == -s) break;
        }
        for (int i = 0; i < 8; i++) {
            const int c = (int)l->x + i;
            if (c >= 0 && c < WORLD_W && l->y < heap[c]) heap[c] = (int16_t)l->y;
        }
        l->rest = (int16_t)(110 + rnd() % 80);
        return;
    }
}

void snake_step(void) {
    frame++;
    const int camera = demo_camera();
    if ((state == TREMBLE || state == ALIVE) && frame % 4 == 0) watch();
    if (state == TREMBLE) {
        // what hangs loose comes down
        for (int i = 0; i < 40; i++) {
            const int px = (int)(rnd() % WORLD_W), py = camera + (int)(rnd() % SCREEN_H);
            if (grains_at(px, py) == G_DIRT && (grains_at(px, py + 1) == G_AIR || grains_at(px, py - 1) == G_AIR)) grains_fill(G_SAND, px, py, 1, 1);
        }
        if (++timer == 70) state = ALIVE, scrolled = term_scrolled(), enter(camera);
    } else if (state == ALIVE) {
        live(camera);
    } else if (state == SHAKE) {
        int hx, hy, dir, up;
        if (mood == RIDE) place_step(false);
        if (mood == RIDE && hers(&hx, &hy, &dir, &up)) x = (float)hx, y = (float)(hy - 9 * up);
        if (++timer == 45) {
            state = NONE;
            fall_apart();
            if (wanted) start();  // imported again while she shook
        }
    }
    if (quake > 0) quake--;
    if (tongue > 0) tongue--;
    else if (rnd() % 80 == 0) tongue = 26;
    if (glint > 0) glint--;
    else if (rnd() % 240 == 0) glint = 10;
    if (spills > 0) spill_step();
    for (int i = 0; i <= FALLEN; i++)
        if (fallen[i].rest >= 0) tumble(&fallen[i]);
}

// ---- drawing

static void span(uint16_t* to, int a, int b, uint16_t c) {
    if (a < 0) a = 0;
    if (b >= SCREEN_W) b = SCREEN_W - 1;
    for (int i = a; i <= b; i++) to[i] = c;
}
// A disc without the part that a disc of radius "in" at the same place covers later; -1: all of it
static void disc(uint16_t* screen, int cx, int cy, int r, int in, uint16_t c) {
    static const uint8_t half[11][11] = {{0}, {1, 1}, {2, 2, 1}, {3, 3, 2, 1}, {4, 4, 3, 3, 1}, {5, 5, 4, 4, 3, 1}, {6, 6, 6, 5, 4, 3, 1}, {7, 7, 7, 6, 5, 5, 3, 1}, {8, 8, 7, 7, 7, 6, 5, 4, 2}, {9, 9, 9, 8, 8, 7, 6, 5, 4, 2}, {10, 10, 9, 9, 9, 8, 8, 7, 6, 4, 2}};
    for (int j = -r; j <= r; j++) {
        if (cy + j < 0 || cy + j >= SCREEN_H) continue;
        const int h = half[r][j < 0 ? -j : j];
        uint16_t* to = screen + (cy + j) * SCREEN_W;
        if (j > in || -j > in) {
            span(to, cx - h, cx + h, c);
            continue;
        }
        const int hole = half[in][j < 0 ? -j : j];
        span(to, cx - h, cx - hole - 1, c);
        span(to, cx + hole + 1, cx + h, c);
    }
}
static int  cut_top = 0, cut_low = SCREEN_H;  // only these rows: what goes into her coil is hidden there
static void dot(uint16_t* screen, int px, int py, uint16_t c) {
    if (px >= 0 && px < SCREEN_W && py >= cut_top && py < cut_low) screen[py * SCREEN_W + px] = c;
}
static uint16_t colour_of(char k) {
    switch (k) {
        case 'y': return YELLOW;
        case 's': return SHADE;
        case 'w': return glint > 0 ? PURPLE : WHITE;
        case 'g': return PURPLE;
        case 't': return WHITE;
        case 'p': return PINK;
        case 'h': return WHITE;
        case 'd': return DARK;
        default: return PURPLE;
    }
}
// joined: the neck comes in at the back, so there is no outline; below: it comes from under her jaw
static void draw_head(uint16_t* screen, int cx, int cy, float to, int right, bool open, bool joined, bool below) {
    // Sixteen ways, as seen from the side: from -4, down, to 4, up
    int d = (int)lrintf(atan2f(-sinf(to), (float)right * cosf(to)) * 8 / PI);
    d     = d < -4 ? -4 : d > 4 ? 4 : d;
    if (tongue > 0 && !open) {
        const float a = (float)d * PI / 8, c = cosf(a), s = sinf(a);
        const int   out = tongue > 20 ? 26 - tongue : tongue < 5 ? tongue : 5, fork = tongue / 4 & 1;
        for (int i = 0; i < out + (out > 3 ? 4 : 0); i++) {
            // from under her snout, a little down; then it parts
            const float u = (float)(9 + i), v = -3 - (float)i * 0.3f;
            const int   n = i < out ? 0 : (i - out + 1 + fork) / 2;
            for (int f = n > 0 ? -1 : 1; f <= 1; f += 2) {
                const float w = v + (float)(f * n);
                dot(screen, cx + right * (int)lrintf(c * u - s * w), cy - (int)lrintf(s * u + c * w), PINK);
            }
        }
    }
    const int which = d == 4 ? 0 : d < 0 ? (d + 4) & 3 : d, quarter = d == 4 ? 1 : d < 0 ? -1 : 0;
    const char(*pixels)[HEAD + 1] = head_pixels[open][which];
    for (int j = 0; j < HEAD; j++)
        for (int i = 0; i < HEAD; i++) {
            char k = pixels[j][i];
            if (k == '.') continue;
            if (below && quarter == 0 && which < 2 && j > 13 && i < (which == 0 ? 12 : 8)) {
                if (k == 's') k = 'y';
                if (k != 'y') continue;
            }
            if (k == 'b') k = joined ? 'y' : 'o';
            int u = i - HEAD / 2, v = HEAD / 2 - j;  // v: up
            if (quarter != 0) {
                const int t = u;
                u = -quarter * v, v = quarter * t;
            }
            dot(screen, cx + right * u, cy - v, colour_of(k));
        }
}
// On his head. low: the world is upside down, and so are they
static void sprite(uint16_t* screen, const char* pixels, int w, int h, int cx, int top, int right, int low) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const char k = pixels[j * (w + 1) + i];
            if (k != '.') dot(screen, cx + right * (i - w / 2), low * (top + j), colour_of(k));
        }
}
// The coil on his head, and what looks out of it: her small head, the big one for a
// moment, or nothing. front: only the rows that her neck goes behind
static void draw_coil(uint16_t* screen, int hx, int top, int dir, int low, bool small, bool front) {
    const int from = front ? COIL_FRONT : 0, up = frame / 20 % 9 == 0;  // her tail flicks
    sprite(screen, coil_pixels[small ? 2 : up][from], COIL_W, COIL_H - from, hx, top + from, dir, low);
}
static void draw_small(uint16_t* screen, int camera) {
    int hx, hy, dir, low;
    if (!hers(&hx, &hy, &dir, &low)) return;
    if (state == SHAKE) hx += (int)(rnd() % 3) - 1, hy += (int)(rnd() % 3) - 1;
    const int top = low * (hy - camera) + 2 - COIL_H, edge = top + COIL_FRONT + 1;
    const bool body = mood != RIDE && leaving == 0 && !(mood == COIL && size < 14);
    draw_coil(screen, hx, top, dir, low, body && size > 60, false);
    if (body) return;  // most of her is not in it
    if (low > 0) cut_low = edge < 0 ? 0 : edge > SCREEN_H ? SCREEN_H : edge;
    else cut_top = 1 - edge < 0 ? 0 : 1 - edge > SCREEN_H ? SCREEN_H : 1 - edge;
    const bool big = mood == COIL || (burping > SWELL / 3 && leaving == 0) || (leaving > 0 && leaving <= LEAVE / 2);
    if (big) {
        // down into it, or up out of it, over its edge
        const int deep = burping > SWELL / 3 ? (burping < SWELL ? (int)(rnd() % 2) : 0) : mood == COIL ? duck * 17 / DUCK : leaving * 17 / (LEAVE / 2);
        draw_head(screen, hx, low * (top - 5 + deep), mood == COIL ? gaze : facing > 0 ? 0 : PI, facing, mouth > 0, false, false);
    } else {
        const int out  = badger_dances() && sound_beat() >= 0 ? sound_beat() < 110 : ride / 36 & 1;  // she nods, or breathes
        const int deep = leaving > 0 ? (LEAVE - leaving) * SMALL_H / (LEAVE / 2) : ride < DUCK ? (DUCK - ride) * SMALL_H / DUCK : 0;
        const int right = peek < 0 ? -dir : dir, at = top - SMALL_H + COIL_FRONT - out + deep;
        if (tongue > 4 && peek != 0 && deep == 0) {
            static const char lick[2][3][6] = {{"...p.", "ppp..", "...p."}, {".....", "pppp.", "....."}};
            sprite(screen, lick[tongue / 4 & 1][0], 5, 3, hx + right * 10, at + 7, right, low);
        }
        sprite(screen, small_pixels[peek == 0][0], SMALL_W, SMALL_H, hx, at, right, low);
    }
    cut_top = 0, cut_low = SCREEN_H;
    draw_coil(screen, hx, top, dir, low, false, true);
}
// Standing still she holds her neck in a bend and her head in front of it, as in the
// logo, and sways a little; the heart makes her hop
static void bend(int far, int* px, int* py) {
    if (still < 0.05f || far > 56) return;
    const float less = still * (1 - (float)far / 56), t = (float)(frame % 157) * 2 * PI / 157;
    *px += (int)lrintf(less * ((float)facing * 5 * cosf((float)far * PI / 30) + 1.6f * sinf(t - (float)far * 0.06f)));
    const int hit = peck > 4 ? 8 - peck : peck;  // the snout on the key
    *px += (int)lrintf(less * (float)(facing * hit * 2)), *py += (int)lrintf(less * (float)hit);
    if (heart > 50) *py -= (int)lrintf(less * 3 * fabsf(sinf((float)heart * 0.19f)));
}
// From the tail to the head, so that she lies over herself the right way. Each
// piece: the outline, then the skin of the piece before, shade below and yellow
// above, then the characters that no later outline can reach
#define STEP 2
static int thick(int far) {
    const int left = ((coming ? shown() * EACH : size) - far) / 6;
    int       r    = left > THICK ? THICK : left < 1 ? 1 : left;
    if (burping > 0 && burping < SWELL + 6 && r > 3) {  // on its way up
        const int off = far - (size * 2 / 3) * (SWELL - burping) / SWELL, d = off < 0 ? -off : off;
        if (d < 18) return r + (d < 11 ? 3 : d < 15 ? 2 : 1);
    }
    if (far < 6 && r > 5) r = 5;
    for (int i = 0; i < GULPS; i++)
        if (gulp[i] > 0 && r > 3 && far - gulp[i] < 9 && far - gulp[i] > -9) return r + (far - gulp[i] < 5 && far - gulp[i] > -5 ? 3 : 1);
    return r;
}
static void draw_body(uint16_t* screen, int camera) {
    struct {
        int x, y, r;
    } p[5] = {{0, -99, 0}, {0, -99, 0}, {0, -99, 0}, {0, -99, 0}, {0, -99, 0}};
    const int last = size / STEP;
    int       next = shown();  // the character to draw; one more than fits slides in and out
    for (int k = last; k >= -9; k--) {
        memmove(p + 1, p, 4 * sizeof(p[0]));
        if (k >= 0) {
            behind(NECK + k * STEP, &p[0].x, &p[0].y), bend(NECK + k * STEP, &p[0].x, &p[0].y);
            p[0].y -= camera;
            if (state == SHAKE) p[0].x += (int)(rnd() % 3) - 1, p[0].y += (int)(rnd() % 3) - 1;
            p[0].r = thick(k * STEP);
            // pulled along by him the points lie further apart: thick enough to have no gaps
            const int ax = p[0].x - p[1].x, ay = p[0].y - p[1].y;
            while (k < last && p[0].r < 3 && ax * ax + ay * ay > 4 * p[0].r * p[0].r) p[0].r++;
        }
#define SEEN(I) (p[I].y > -10 && p[I].y < SCREEN_H + 10 && p[I].x > -10 && p[I].x < SCREEN_W + 10)
        if (k >= 0 && SEEN(0)) disc(screen, p[0].x, p[0].y, p[0].r + 1, p[0].r, PURPLE);
        if (k + 2 >= 0 && k + 2 <= last && SEEN(2)) disc(screen, p[2].x, p[2].y, p[2].r, -1, p[2].r > 2 ? SHADE : YELLOW);
        if (k + 4 >= 0 && k + 4 <= last && SEEN(4) && p[4].r > 2) disc(screen, p[4].x - 1, p[4].y - 1, p[4].r - 1, -1, YELLOW);
        for (; next >= 0; next--) {
            const int far = FIRST + next * EACH + (int)slide - EACH;
            if (far < (k + 9) * STEP) break;
            if (next == 0 && far < 2) break;  // under her head
            if (thick(far) < 5 || far > size) continue;
            const int i = next - 1;
            Char      c = on_skin(i, flip > 0 && i >= flip - 2 ? -reads : reads);
            if (flip > 0 && i >= flip - 2 && i <= flip) c = (Char){(char)('0' + (rnd() & 1)), PLAIN};
            int px, py;
            behind(NECK + far, &px, &py), bend(NECK + far, &px, &py);
            if (state == SHAKE) px += (int)(rnd() % 3) - 1, py += (int)(rnd() % 3) - 1;
            term_glyph(screen, c.c, px - 4, py - 4 - camera, PURPLE);
        }
    }
}
static void big(uint16_t* screen, char c, int px, int py) {
    const uint8_t* bits = term_bits(c);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < 64; i++) {
            if (!(bits[i / 8] >> (i % 8) & 1)) continue;
            for (int k = pass ? 0 : -1; k < (pass ? 2 : 3); k++)
                for (int j = pass ? 0 : -1; j < (pass ? 2 : 3); j++) dot(screen, px + i / 8 * 2 + k, py + i % 8 * 2 + j, pass ? PINK : WHITE);
        }
}
void snake_head(uint16_t* screen, int px, int py, float to, int right, bool open, bool joined) {
    draw_head(screen, px, py, to, right, open, joined, false);
}
void snake_disc(uint16_t* screen, int px, int py, int r, uint16_t colour) {
    disc(screen, px, py, r, -1, colour);
}
void snake_draw(uint16_t* screen, int camera) {
    if (state == ALIVE || state == SHAKE) {
        if (mood == RIDE || leaving > 0 || (nest && mood == COIL && size < 14)) {
            draw_small(screen, camera);
        } else {
            if (nest) draw_small(screen, camera);
            draw_body(screen, camera);
            int px, py, ax, ay, bx, by;
            behind(0, &px, &py), behind(5, &ax, &ay), behind(13, &bx, &by);
            if (way > 0 && state == ALIVE) px = (int)floorf(x + cosf(heading) * way), py = (int)floorf(y + sinf(heading) * way);
            if (state == SHAKE) px += (int)(rnd() % 3) - 1, py += (int)(rnd() % 3) - 1;
            bend(0, &px, &py);
            const bool joined = (float)(ax - bx) * cosf(gaze) + (float)(ay - by) * sinf(gaze) > 5;
            if (cosf(gaze) > 0.2f) facing = 1;
            if (cosf(gaze) < -0.2f) facing = -1;
            draw_head(screen, px, py - camera, gaze, facing, mouth > 0, joined, !joined && still > 0.5f);
        }
        if (heart > 0 && (heart > 20 || heart & 4)) {
            const int up = (100 - heart) / 8, beat = heart / 12 & 1;
            sprite(screen, heart_pixels[0], HEART_W, HEART_H, heart_x, heart_y - camera - HEART_H - up - beat, 1, 1);
        }
        term_draw_typed(screen);
    }
    for (int i = 0; burping >= SWELL && out[i] != '\0'; i++) {
        float px, py;
        if (!flies(i, &px, &py)) continue;
        big(screen, out[i], (int)px - 8, (int)py - 8 - camera);
    }
    for (int i = 0; i < FALLEN; i++) {
        const Letter* l = &fallen[i];
        if (l->rest < 0) continue;
        term_glyph(screen, l->c, (int)l->x + 1, (int)l->y + 1 - camera, PURPLE);
        term_glyph(screen, l->c, (int)l->x, (int)l->y - camera, l->colour == STOLEN ? PINK : YELLOW);
    }
    const Letter* h = &fallen[FALLEN];
    if (h->rest >= 0) draw_head(screen, (int)h->x + 4, (int)h->y + 1 - camera, h->x * 0.15f, 1, true, false, false);
}
