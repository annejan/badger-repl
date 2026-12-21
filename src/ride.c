// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Things are placed with each beat of the music, six beats ahead: so what one
// catches is in time. They follow a line that swings from side to side, and what is
// in the way stands beside that line, where those are who do not steer.
//
// It must be cheap: the tunnel needs nearly all of the badge's time. A thing is two
// or three shapes, and there are few of them.

#include "ride.h"

#include <math.h>
#include <string.h>

#include "demo.h"
#include "grains.h"
#include "repl.h"
#include "sound.h"
#include "space.h"
#include "term.h"

#define PI 3.14159265f

enum { VALLEY, TUNNEL, HOTEL };
enum { NOTHING, CAP, ROOT, STONE, SPOUT };  // a cap is the top of a key, with its letter

// ---- The two rooms that one flies through. All sizes in their own units

static const struct {
    float ahead, size;       // of the two
    float wide, top, end;    // how far they can go: to the side, up and down
    float fast;              // and how fast to the side
    float reach;             // of her tongue
    float half_w, half_h;    // what can be hit; less than what one sees
    float slow, quick;       // forward: at the start, and at the end
    float cap;               // half a key
    float tongue, lift;      // how far before her she takes it, and how much higher
} rooms[2] = {
    {2.9f, 0.62f, 2.3f, -1.75f, -0.42f, 0.085f, 0.88f, 0.36f, 0.24f, 0.066f, 0.112f, 0.25f, 1.0f, 0.62f},
    {1.9f, 0.52f, 0.58f, -0.58f, 0.58f, 0.024f, 0.30f, 0.19f, 0.13f, 0.044f, 0.080f, 0.11f, 0.5f, 0.27f},
};
#define ROOM (&rooms[room])

// ---- What they spell

static const char* const in_valley[] = {"BADGER", "SNEK", "SOLDER", "FLUX", "LANYARD", "FIRMWARE"};
static const struct {  // the years go by; who is slow goes on with the one that is there
    const char* text;
    int         layer;  // of history.c
} in_tunnel[] = {{"SHA2017", 7}, {"ETH0", 6}, {"CAMPZONE", 6}, {"DISOBEY", 5}, {"MCH2022", 4}, {"WICCON", 3}, {"HH2024", 3}, {"TANMATSU", 2}, {"BORNHACK", 1}, {"HOTEL", 0}};
#define LONGEST 8
#define VALLEYS (sizeof(in_valley) / sizeof(in_valley[0]))
#define TUNNELS (sizeof(in_tunnel) / sizeof(in_tunnel[0]))
typedef struct {
    const char* text;
    uint16_t    got, sent;  // a bit for each letter; sent: it hangs there, or she has it
    bool        clean;      // none was missed
    uint8_t     robbed;     // how often a bump took some of it
} word_t;
static word_t   words[4];            // those on the way: from `head`, before `newest`
static unsigned head, newest, listed;
#define WORD(N) (&words[(N) & 3])
#define KEPT 24
static const char* kept[KEPT];       // those that are whole
static int         keeps;

static float flown, until;            // how far they are, and where this room ends
static void word_next(int room, float z) {  // its first letter hangs there
    if (room == TUNNEL) {
        const int layer = space_layer(z + 7);
        while (listed < TUNNELS - 1 && in_tunnel[listed].layer > layer) listed++;
        if (until - z < 17) listed = TUNNELS - 1;  // it ends at the hotel
    }
    *WORD(newest) = (word_t){room == VALLEY ? in_valley[listed % VALLEYS] : in_tunnel[listed % TUNNELS].text, 0, 0, true, 0};
    listed++, newest++;
}
static uint16_t all_of(const word_t* w) {
    return (uint16_t)((1u << strlen(w->text)) - 1);
}

// ---- The state

typedef struct {
    uint8_t  kind, slot;   // slot: which letter of its word
    uint8_t  age, eaten;   // eaten: pictures since her tongue had it, or since it broke
    bool     past;
    unsigned word;
    float    x, y, z;
    float    a, r;         // a root's direction; how big
} thing_t;
#define THINGS 24
static thing_t things[THINGS];

typedef struct {
    char     text[14];
    float    x, y;
    int      left;
    uint32_t colour;
    int      big;
} pop_t;
#define POPS 4
static pop_t pops[POPS];
static struct {  // letters that they lose
    float x, y, go_x, go_y;
    char  c;
} lost[4];

static bool   on, over, ours, says;   // ours: the music is
static bool   by_hand;                // the score is
static int    room, score, best, shown, run, most_run, letters, bumps;
static bool   record;
static ride_t me;
static float  go_x, go_y, go_tilt;
static int    held[4], tapped[4];     // left, right, up, down; tapped: it lasts at least so long
static bool   steered;
static int    hurt, typing, flash;    // flash: of the letter that just came in
static int    flash_slot, more;       // more: a letter counts for more since so short
static float  fast;                   // 0 to 1
static unsigned frames, pulses, level;
static int    beat_was, since, length; // of a beat, in pictures
static float  way;                    // of the line that the letters follow, in beats
static uint32_t seed = 2017;

static uint32_t dice(uint32_t n) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return (seed >> 8) % n;
}
static float clampf(float a, float lo, float hi) {
    return a < lo ? lo : a > hi ? hi : a;
}
static int times(void) {  // what a letter counts
    return run >= 48 ? 5 : 1 + run / 12;
}
static void pop(const char* text, float x, float y, uint32_t colour, int big) {
    pop_t* p = &pops[0];  // the last place is for what a letter counts
    for (int i = 1; i < POPS - 1; i++)
        if (pops[i].left < p->left) p = &pops[i];
    if (text[0] == '+' && big == 1) p = &pops[POPS - 1];
    strncpy(p->text, text, sizeof(p->text) - 1);
    p->x = x, p->y = y, p->left = big > 1 ? 56 : 40, p->colour = colour, p->big = big;
}
static const char* number(int n, char to[12]) {
    unsigned u  = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    char*    at = to + 11;
    *at         = '\0';
    do *--at = (char)('0' + u % 10), u /= 10;
    while (u > 0);
    if (n < 0) *--at = '-';
    return at;
}
static void earn(int n) {
    score = score > 1 << 29 ? score : score + n;
}

// ---- What hangs there

static thing_t* thing_new(int kind, float x, float y, float z) {
    thing_t* t = &things[0];
    for (int i = 1; i < THINGS && t->kind != NOTHING; i++)
        if (things[i].kind == NOTHING || things[i].z < t->z) t = &things[i];
    *t = (thing_t){.kind = (uint8_t)kind, .x = x, .y = y, .z = z};
    return t;
}
static void line_at(float beat, float* x, float* y) {  // where one must be; the letters hang a bit higher
    const float big = clampf(0.35f + beat / 40, 0, 1);
    if (room == VALLEY) {
        *x = big * (1.5f * sinf(beat * 0.52f) + 0.55f * sinf(beat * 0.23f + 1));
        *y = -0.72f - (beat > 14 ? 0.48f * (1 - cosf((beat - 14) * 0.4f)) : 0);
        return;
    }
    const int   part = (int)(beat / 14) & 3;
    const float a = beat * (PI / 7), r = 0.26f + 0.24f * big;
    if (part == 0) *x = r * 1.1f * sinf(a * 1.0f), *y = 0.16f + 0.1f * cosf(a * 2);  // from side to side
    else if (part == 1) *x = r * sinf(a), *y = r * cosf(a) * 0.95f;                  // around
    else if (part == 2) *x = r * sinf(a), *y = r * 0.8f * sinf(a * 2);               // an eight
    else *x = -r * sinf(a), *y = r * cosf(a * 1.0f) * 0.95f;                         // around, the other way
}
static void letter_new(float z) {
    for (unsigned n = head; n < head + 3; n++) {
        while (n >= newest) word_next(room, z);
        word_t* w = WORD(n);
        for (int i = 0; w->text[i] != '\0'; i++) {
            if (w->sent >> i & 1) continue;
            float x, y;
            line_at(way, &x, &y);
            thing_t* t = thing_new(CAP, x, y - ROOM->lift, z);
            t->word = n, t->slot = (uint8_t)i;
            w->sent |= (uint16_t)(1u << i);
            return;
        }
    }
}
static void trouble_new(float z, float beat) {
    float x, y;
    if (room == TUNNEL && until - z < 11) return;  // the last word is a present
    line_at(beat, &x, &y);
    if (room == VALLEY) {
        // beside the line, on the side of the middle
        const float side = fabsf(x) < 0.35f ? (dice(2) ? 1 : -1) : x > 0 ? -1 : 1, off = 1.35f + (float)dice(50) / 100;
        const bool  wet = level > 1 && dice(5) < 2;
        thing_t*    t = thing_new(wet ? SPOUT : STONE, x + side * off, 0, z);
        t->r = wet ? 0.22f : 0.5f + (float)dice(20) / 100, t->y = wet ? -2.1f : -t->r * 0.55f;
        t->a = (float)dice(628) / 100;
        return;
    }
    const float d = sqrtf(x * x + y * y), nx = d > 0.05f ? x / d : 1, ny = d > 0.05f ? y / d : 0;
    const uint32_t what = dice(8);
    if (what < 4) {  // a root, through the middle or near it
        thing_t* t = thing_new(ROOT, 0, 0, z);
        const float gap = 0.34f + (float)dice(12) / 100, turn = ((float)dice(80) - 40) / 100, c = cosf(turn), n = sinf(turn);
        const float rx = nx * c - ny * n, ry = nx * n + ny * c, q = x * rx + y * ry - gap;
        t->x = rx * q, t->y = ry * q, t->a = atan2f(rx, -ry), t->r = 0.045f + (float)dice(20) / 1000;
    } else if (what < 6 || fabsf(x) < 0.12f) {
        thing_t* t = thing_new(STONE, x - nx * 0.52f, y - ny * 0.52f, z);
        t->r = 0.15f + (float)dice(5) / 100, t->a = (float)dice(628) / 100;
    } else {  // water: out of the ground, not where the letters are
        const float at = x > 0 ? x - 0.5f : x + 0.5f;
        thing_t*    t = thing_new(SPOUT, at, -0.35f - (float)dice(30) / 100, z);
        t->r = 0.07f;
    }
}
static void pulse(void) {  // with each beat
    static const uint8_t when[5] = {0x5, 0x7, 0xD, 0xF, 0xF};  // the beats of a bar that have a letter
    level = pulses / 16;
    const float off = me.pace * (float)length;
    const float z = flown + ROOM->ahead + ROOM->tongue + 6 * off;
    const int   beat = (int)(pulses & 3);
    way += 1;
    if (z < until && frames > 60) {
        const unsigned l = room == VALLEY ? (level > 1 ? 1 + level / 3 : 0) : way < 8 ? 1 : 1 + level / 3;
        if (when[l > 4 ? 4 : l] >> beat & 1) letter_new(z);
        else if (way > (room == VALLEY ? 9 : 3)) trouble_new(z, way);
        // and between the beats, when it goes well
        if (way > (room == VALLEY ? 16 : 14) && z + off < until && dice(16) < (beat & 1 ? 6 + level / 2 : 2)) trouble_new(z + off * 0.5f, way + 0.5f);
    }
    pulses++;
}
static void beats(void) {
    const int b = sound_beat();
    since++;
    if (b < 0) {
        length = 31;
        if (since >= length) since = 0, pulse();
        beat_was = -1;
        return;
    }
    const bool full = b < beat_was, half = length > 46 && b >= 128 && beat_was < 128 && beat_was >= 0;
    if (full && since > 20) {
        if (since < 100) length = since;
        since = 0, pulse();
    } else if (half) {
        pulse();
    }
    beat_was = b;
}

// ---- What happens to them

static void caught(thing_t* t) {
    word_t* w = WORD(t->word);
    char    text[14] = "+", digits[12];
    float   x, y;
    t->eaten = 1;
    w->got |= (uint16_t)(1u << t->slot);
    run++, letters++;
    if (run > most_run) most_run = run;
    earn(10 * times());
    space_mouth(&x, &y);
    strcpy(text + 1, number(10 * times(), digits));
    
    pop(text, x + 30, y - 10, 0xFFF0A0, 1);
    flash = 14, flash_slot = t->word == head ? t->slot : -1;
    sound_event(SOUND_DROP), sound_event(SOUND_KEY);
    if (run % 12 == 0 && run <= 48) more = 40;
}
static void words_step(void) {
    while (head >= newest) word_next(room, flown + 5);
    const word_t* w = WORD(head);
    if (w->got != all_of(w)) return;
    if (flash > 4) return;  // first one sees the last letter
    const int n = (int)strlen(w->text) * (w->clean ? 20 : 10);
    char      text[14] = "+", digits[12];
    earn(n);
    strcpy(text + 1, number(n, digits));
    pop(w->text, 200, 38, w->clean ? 0xFFFFFF : 0xFCC549, 3), pop(text, 200, 66, 0x6CC08C, 2);
    sound_found(0x5A4416);
    space_confetti(200, 44, 14);
    if (keeps < KEPT) kept[keeps++] = w->text;
    head++;
}
static void bump(thing_t* t) {
    t->eaten = t->kind != SPOUT;  // or it would hide them
    word_t* w = WORD(head);
    hurt = 90, run = 0, bumps++;
    w->clean = false;
    int       n = 0;
    const int most = w->robbed < 2 ? 2 - w->robbed : 0;  // one must be able to end it
    w->robbed++;
    for (int i = LONGEST; i >= 0 && n < most; i--) {
        if (!(w->got >> i & 1)) continue;
        w->got &= (uint16_t)~(1u << i), w->sent &= (uint16_t)~(1u << i);
        lost[n].x = 200 + ((float)i - (float)strlen(w->text) / 2) * 18 + 9, lost[n].y = 16, lost[n].go_x = (float)dice(40) / 10 - 2, lost[n].go_y = -1.5f, lost[n].c = w->text[i];
        n++;
    }
    if (letters >= n) letters -= n;
    sound_event(SOUND_LAND), sound_event(SOUND_ERROR);
    spot3_t s;
    if (space_spot(me.x, me.y, me.ahead, &s)) {
        space_confetti(s.x, s.y, 12);
        pop(n > 0 ? "OUCH" : "OOPS", s.x, s.y - 40, 0xFF5030, 2);
    }
}
static float far_from(const thing_t* t) {  // 1: they touch
    const float w = ROOM->half_w, h = ROOM->half_h * (me.duck > 6 ? 0.8f : 1);
    float       dx = me.x - t->x, dy = me.y - t->y;
    if (t->kind == ROOT) {
        const float c = cosf(t->a), n = sinf(t->a), away = fabsf(dx * n - dy * c), thick = fabsf(n) * w + fabsf(c) * h;
        return away / (t->r + thick * 0.9f);
    }
    if (t->kind == SPOUT) {
        if (me.y + h < t->y) return 3;
        dy = 0;
    }
    dx /= w + t->r * 0.85f, dy /= h + t->r * 0.85f;
    return sqrtf(dx * dx + dy * dy);
}
static void things_step(void) {
    float duck = 0;
    for (thing_t* t = things; t < things + THINGS; t++) {
        if (t->kind == NOTHING) continue;
        if (t->age < 200) t->age++;
        const float ahead = t->z - flown, gone = ahead - me.ahead, near = ROOM->wide / 2.3f;
        if (t->kind == CAP) {
            if (t->eaten > 0) {
                if (++t->eaten > 14) t->kind = NOTHING;
                continue;
            }
            const float dx = t->x - me.x, dy = t->y - me.y + ROOM->lift;
            if (!t->past && gone < ROOM->tongue && dx * dx + dy * dy < ROOM->reach * ROOM->reach) {
                caught(t);
                continue;
            }
            if (!t->past && gone < -0.25f * near) {  // it must come again
                t->past = true, run = 0;
                WORD(t->word)->sent &= (uint16_t)~(1u << t->slot);
                WORD(t->word)->clean = false;
            }
        } else if (t->eaten > 0) {
            if (++t->eaten > 22) t->kind = NOTHING;
            t->z += me.pace * 0.8f;  // it goes along
            continue;
        } else {
            float over = me.y - t->y;  // how much higher it is
            if (t->kind == ROOT) over -= (me.x - t->x) * sinf(t->a) / (fabsf(cosf(t->a)) < 0.3f ? 0.3f : cosf(t->a));
            if (t->kind != SPOUT && gone > -0.1f && gone < 2.5f * near + 0.6f && over > 0.05f && over < 0.55f && (t->kind == ROOT || fabsf(me.x - t->x) < 0.35f)) duck = 18;
            if (!t->past && gone < 0.06f) {
                const float far = far_from(t);
                t->past         = true;
                if (far < 1 && hurt == 0) {
                    bump(t);
                } else if (far < 1.65f && hurt == 0) {  // that was close
                    spot3_t s;
                    earn(5 * times());
                    sound_event(SOUND_DIG);
                    if (space_spot(me.x, me.y, me.ahead, &s)) pop("close!", s.x, s.y + 34, 0x50D8FF, 1);
                }
            }
        }
        if (ahead < (t->kind == CAP ? 0.35f : 0.5f) * me.ahead) t->kind = NOTHING;
    }
    me.duck += (duck - me.duck) * 0.2f;
}
static void steer(void) {
    float want[2];
    for (int i = 0; i < 4; i++)
        if (tapped[i] > 0) tapped[i]--;
#define IS(I) (held[I] || tapped[I] > 0)
    want[0] = (float)(IS(1) - IS(0)), want[1] = (float)(IS(3) - IS(2));
#undef IS
    const float high = room == VALLEY ? 0.6f : 0.9f;
    go_x += (want[0] * ROOM->fast - go_x) * 0.16f, go_y += (want[1] * ROOM->fast * high - go_y) * 0.16f;
    me.x += go_x, me.y += go_y;
    if (room == VALLEY) {
        me.x = clampf(me.x, -ROOM->wide, ROOM->wide), me.y = clampf(me.y, ROOM->top, ROOM->end);
    } else {
        const float r = sqrtf(me.x * me.x + me.y * me.y);
        if (r > ROOM->wide) me.x *= ROOM->wide / r, me.y *= ROOM->wide / r;
    }
    const float lean = go_x / ROOM->fast;
    me.lean = lean * 0.4f;
    go_tilt += (lean * 0.5f - me.tilt) * 0.06f - go_tilt * 0.26f;
    me.tilt += go_tilt;
    if (hurt > 60) me.tilt += 0.11f * sinf((float)hurt * 0.7f);
}

void ride_scene(int scene) {
    memset(things, 0, sizeof(things));
    for (unsigned n = head; n < newest; n++) WORD(n)->sent = WORD(n)->got;
    if (scene == HOTEL) {
        if (!on) return;
        over = true, shown = 0;
        record = !by_hand && score > best;
        if (record) best = score;
        if (ours) sound_song(1);
        return;
    }
    if (scene == TUNNEL && on) {
        listed = 0, newest = head + 1;  // the word that they are at, and then the years
        if (ours) sound_song(3);
    }
    room     = scene;
    way      = 0, flown = 0;
    go_x     = go_y = 0;
    me.ahead = ROOM->ahead, me.size = ROOM->size, me.pace = ROOM->slow;
    me.x     = 0, me.y = room == VALLEY ? -0.62f : 0.2f;
    me.look_x = 0, me.look_y = room == VALLEY ? 0 : me.y * 0.5f - 0.16f;
    if (head >= newest) word_next(room, 0);
}
void ride_start(void) {
    on = true, over = says = by_hand = record = false;
    score = shown = run = most_run = letters = bumps = keeps = 0;
    head = newest = listed = 0;
    hurt = typing = flash = more = 0, steered = false;
    frames = pulses = level = 0, since = 0, length = 31, beat_was = -1, fast = 0;
    memset(held, 0, sizeof(held)), memset(tapped, 0, sizeof(tapped));
    memset(pops, 0, sizeof(pops)), memset(lost, 0, sizeof(lost));
    memset(&me, 0, sizeof(me));
    go_tilt = 0;
}
void ride_stop(void) {
    if (on && over) says = true;
    if (!on) return;
    on = false;
    term_hush(false);
}
const ride_t* ride_now(void) {
    return &me;
}
void ride_step(int scene, float along, float end) {
    if (!on) return;
    if (frames++ == 0) {  // here, and not in ride_start(): the music is this thread's
        ours = sound_bar() < 0;
        if (ours) sound_song(2);
    }
    if (typing > 0) typing--;
    if (typing == 0) term_hush(true);
    if (flash > 0) flash--;
    if (more > 0) more--;
    if (hurt > 0) hurt--;
    for (int i = 0; i < POPS; i++)
        if (pops[i].left > 0) pops[i].left--, pops[i].y -= pops[i].big > 1 ? 0.15f : 0.6f;
    for (int i = 0; i < 4; i++)
        if (lost[i].c != 0) {
            lost[i].x += lost[i].go_x, lost[i].y += lost[i].go_y, lost[i].go_y += 0.2f;
            if (lost[i].y > SCREEN_H) lost[i].c = 0;
        }
    if (scene == HOTEL) return;
    flown = along, until = end + (room == VALLEY ? ROOM->ahead - 0.5f : -5);
    // faster with every four bars; a drum pushes; and after a bump they are slow
    const float want = clampf((float)level / 7, 0, 1);
    fast += (want - fast) * 0.01f;
    float pace = (ROOM->slow + (ROOM->quick - ROOM->slow) * fast) * (0.94f + 0.12f * space_kick());
    if (hurt > 40) pace *= 0.5f;
    if (room == VALLEY) pace *= clampf((end - along) / 9, 0.3f, 1);  // the edge comes
    me.pace += (pace - me.pace) * 0.1f;
    beats();
    steer();
    things_step();
    words_step();
    const float shake = hurt > 70 ? 0.03f * (float)(hurt - 70) / 20 * (hurt & 2 ? 1 : -1) : 0;
    if (room == VALLEY) me.look_x = me.x * 0.55f + shake * 3, me.look_y = (me.y + 0.62f) * 0.45f;
    else me.look_x = me.x * 0.5f + shake, me.look_y = me.y * 0.5f - 0.16f;
    if (room == VALLEY && along >= end && me.lean != 0) pop("HOLD ON!", 200, 40, 0xFFFFFF, 3);
    if (room == VALLEY && along >= end) me.look_x *= 0.97f, me.look_y *= 0.97f, me.x *= 0.97f, me.lean = 0;
}

// ---- The picture

static void glyph(char c, float x, float y, float cell, uint32_t colour) {  // from the top left corner
    const uint8_t* bits = term_bits(c);
    for (int r = 0; r < 8; r++)
        for (int a = 0; a < 8; a++) {
            if (!(bits[a] >> r & 1)) continue;
            int b = a + 1;
            while (b < 8 && bits[b] >> r & 1) b++;
            space_box((int)(x + (float)a * cell + 0.5f), (int)(y + (float)r * cell + 0.5f), (int)(x + (float)b * cell + 0.5f), (int)(y + (float)(r + 1) * cell + 0.5f), colour);
            a = b;
        }
}
static void text(const char* s, float x, float y, float cell, uint32_t colour) {  // its middle; with a shadow
    const float w = (float)strlen(s) * 8 * cell, edge = cell < 2 ? 1 : cell * 0.6f;
    x -= w / 2;
    for (int i = 0; s[i] != '\0'; i++) glyph(s[i], x + (float)i * 8 * cell + edge, y + edge, cell, 0x180820);
    for (int i = 0; s[i] != '\0'; i++) glyph(s[i], x + (float)i * 8 * cell, y, cell, colour);
}
static void cap(char c, float x, float y, float half, uint32_t face, uint32_t ink, uint32_t edge) {  // the top of a key
    const int x0 = (int)(x - half), x1 = (int)(x + half + 0.5f), y0 = (int)(y - half), y1 = (int)(y + half + 0.5f), deep = (int)(half * 0.35f + 0.5f), rim = half > 7 ? 2 : 1;
    space_box(x0 - rim, y0 - rim, x1 + rim, y1 + deep + rim, edge);
    space_box(x0, y0, x1, y1 + deep, space_mix(face, 0x34182F, 0.55f));
    space_box(x0, y0, x1, y1, face);
    if (half < 4) return;
    const float cell = half * 2 / 10;
    glyph(c, x - cell * 3.6f, y - cell * 3.7f, cell, ink);
}
static void stick(const spot3_t* s, float x0, float y0, float x1, float y1, float w0, float w1, uint32_t colour) {  // in its own room
    const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy) + 1e-6f, nx = -dy / len, ny = dx / len;
    const float px[4] = {x0 + nx * w0, x1 + nx * w1, x1 - nx * w1, x0 - nx * w0}, py[4] = {y0 + ny * w0, y1 + ny * w1, y1 - ny * w1, y0 - ny * w0};
    float       xy[8];
    for (int i = 0; i < 4; i++) xy[2 * i] = s->x + (px[i] * s->c - py[i] * s->n) * s->s, xy[2 * i + 1] = s->y + (py[i] * s->c + px[i] * s->n) * s->s;
    space_quad(xy, colour);
}
static void draw_thing(const thing_t* t, float ahead, float broken) {
    spot3_t     s;
    const float leaves = t->kind == CAP || ahead > me.ahead ? 1 : clampf((ahead / me.ahead - 0.5f) / 0.25f, 0, 1);  // or it would hide the two
    const float new = clampf((float)t->age / 24, 0, 1) * leaves, fog = clampf((ahead - 2.5f) / (room == VALLEY ? 17 : 9), 0, 0.8f);
    const uint32_t dark = room == VALLEY ? 0x3A1650 : 0x08030E;
    if (t->kind == CAP) {
        if (!space_spot(t->x, t->y + 0.03f * sinf((float)(frames + t->slot * 9) * 0.1f), ahead, &s)) return;
        float half = ROOM->cap * s.s * new;
        if (t->eaten > 0) {  // on her tongue
            float       mx, my;
            const float out = clampf((float)t->eaten / 4, 0, 1), a = clampf((float)(t->eaten - 4) / 10, 0, 1);
            space_mouth(&mx, &my);
            half *= 1 - 0.6f * a;
            s.x += (mx - s.x) * a * a, s.y += (my - s.y) * a * a;
            const float tx = mx + (s.x - mx) * out, ty = my + (s.y - my) * out, dx = tx - mx, dy = ty - my, len = sqrtf(dx * dx + dy * dy) + 0.1f, nx = -dy / len, ny = dx / len;
            const float xy[8] = {mx + nx * 2, my + ny * 2, tx + nx * 2.5f, ty + ny * 2.5f, tx - nx * 2.5f, ty - ny * 2.5f, mx - nx * 2, my - ny * 2};
            space_quad(xy, 0xE8246E), space_disc(tx, ty, 5, 0xFF6CA4);
        }
        const uint32_t face = t->word == head ? 0xFCC549 : 0x50D8FF;
        cap(WORD(t->word)->text[t->slot], s.x, s.y, half, space_mix(face, dark, fog * 0.6f), 0x34182F, space_mix(0xFFFFFF, dark, fog * 0.6f));
        return;
    }
    if (!space_spot(t->x, t->kind == SPOUT ? 0 : t->y, ahead, &s)) return;
    const uint32_t rim = space_mix(0xFF4828, dark, fog);
    if (broken > 0 && t->kind == STONE) {  // in three
        thing_t part = *t;
        part.eaten = 0, part.r *= 0.5f * (1 - broken);
        for (int i = 0; i < 3; i++) {
            const float a = t->a + (float)i * 2.1f, off = t->r * (0.4f + 2.2f * broken);
            part.x = t->x + cosf(a) * off, part.y = t->y + sinf(a) * off + t->r * 2 * broken * broken, part.a = a + broken * 5;
            draw_thing(&part, ahead, 0);
        }
        return;
    }
    if (t->kind == STONE) {
        // eight corners around one that is nearer: each side has its own light
        const float r = t->r * s.s * new, mx = s.x - r * 0.15f, my = s.y - r * 0.2f;
        float       x[9], y[9];
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < 9; i++) {
                const float a = t->a + (float)(i & 7) * (PI / 4), far = r * (0.97f + 0.11f * sinf(t->a * 9 + (float)(i & 7) * 2.4f)) + (pass ? 0 : 2.5f);
                x[i] = s.x + cosf(a) * far, y[i] = s.y + sinf(a) * far;
            }
            for (int i = 0; i < 8; i += 2) {
                const float    up = (s.y - y[i + 1]) / (r + 1) * 0.5f + (s.x - x[i + 1]) / (r + 1) * 0.25f + 0.5f;
                const float    xy[8] = {pass ? mx : s.x, pass ? my : s.y, x[i], y[i], x[i + 1], y[i + 1], x[i + 2], y[i + 2]};
                space_quad(xy, pass ? space_mix(space_mix(0x40345C, 0xB4A8C0, up), dark, fog) : rim);
            }
        }
    } else if (t->kind == ROOT) {
        const float l = sqrtf(clampf(1 - t->x * t->x - t->y * t->y, 0.04f, 1)) * 1.04f, dx = cosf(t->a), dy = sinf(t->a), edge = 2.2f / s.s;
        float       px[5], py[5], w[5];
        for (int i = 0; i < 5; i++) {
            const float a = (float)(i - 2) / 2, off = i == 0 || i == 4 ? 0 : 0.05f * sinf(t->a * 7 + (float)i * 2.1f);
            px[i] = (dx * a * l - dy * off) * new, py[i] = (dy * a * l + dx * off) * new, w[i] = t->r * (1.5f - 0.28f * (float)i);
        }
        for (int pass = 0; pass < 3; pass++) {
            const uint32_t c = pass == 0 ? rim : pass == 1 ? space_mix(0x6A4020, dark, fog) : space_mix(0xC08850, dark, fog);
            const float    more = pass == 0 ? edge : 0, up = pass == 2 ? 0.45f : 0;
            for (int i = 0; i < 4; i++) {
                if (broken > 0 && (i == 1 || i == 2 || broken > 0.6f)) continue;  // it snapped
                stick(&s, px[i] + dy * w[i] * up, py[i] - dx * w[i] * up, px[i + 1] + dy * w[i + 1] * up, py[i + 1] - dx * w[i + 1] * up, (pass == 2 ? 0.3f : 1) * w[i] + more, (pass == 2 ? 0.3f : 1) * w[i + 1] + more, c);
            }
            if (pass == 2) break;
            if (broken > 0) continue;
            for (int i = 1; i < 4; i += 2) {  // two small ones grow out of it
                const float side = i == 1 ? 0.2f : -0.17f;
                stick(&s, px[i], py[i], px[i] - dy * side + dx * 0.12f, py[i] + dx * side + dy * 0.12f, w[i] * 0.6f + more, more, c);
            }
        }
    } else {
        const float from = room == VALLEY ? 0.05f : sqrtf(1 - t->x * t->x), jump = 0.12f * space_kick(), top = from + (t->y - jump - from) * new, w = t->r;
        const float wave = 0.25f * w * sinf((float)frames * 0.5f), edge = 2 / s.s, mid = (from + top) / 2;
        const uint32_t blue = space_mix(0x2080E0, dark, fog), light = space_mix(0xA0E8FF, dark, fog);
        const spot3_t  o = s;
        stick(&o, 0, from, wave, mid, w * 1.3f + edge, w * 0.9f + edge, rim), stick(&o, wave, mid, 0, top, w * 0.9f + edge, w * 1.5f + edge, rim);
        stick(&o, 0, from, wave, mid, w * 1.3f, w * 0.9f, blue), stick(&o, wave, mid, 0, top, w * 0.9f, w * 1.5f, blue);
        stick(&o, -w * 0.3f, from, wave - w * 0.2f, top, w * 0.25f, w * 0.35f, light);
        for (int i = -1; i <= 1; i++) {
            const float px = (float)i * w * 1.5f, py = top + (i == 0 ? -w * 0.6f : w * 0.4f) + 0.2f * w * sinf((float)frames * 0.4f + (float)i * 2);
            space_disc(o.x + (px * o.c - py * o.n) * o.s, o.y + (py * o.c + px * o.n) * o.s, w * o.s * (i == 0 ? 1.1f : 0.8f), light);
        }
    }
}
void ride_draw(bool before_us) {
    if (!on || room > TUNNEL) return;
    float last = 1e9f;
    if (!before_us) space_papers();
    for (;;) {  // the far ones first; there are few
        const thing_t* t = NULL;
        float          far = -1;
        for (int i = 0; i < THINGS; i++) {
            const float ahead = things[i].z - flown;
            const bool  is = ahead < me.ahead || things[i].eaten > 0;
            if (things[i].kind == NOTHING || is != before_us || things[i].z >= last || ahead < far) continue;
            far = ahead, t = &things[i];
        }
        if (t == NULL) return;
        last = t->z;
        draw_thing(t, t->z - flown, t->kind == CAP ? 0 : (float)t->eaten / 24);
    }
}

static void arrow(float x, float y, int dx, int dy, uint32_t colour) {
    const float a = 13, b = 10, fx = (float)dx, fy = (float)dy;
    for (int i = 0; i < 2; i++) {
        const float m = i ? 0 : 3, p = a + m * 1.6f, q = b + m, s = i ? 0 : m;
        const float xy[8] = {x + fx * p, y + fy * p, x - fx * s + fy * q, y - fy * s + fx * q, x - fx * s - fy * q, y - fy * s - fx * q, x + fx * p, y + fy * p};
        space_quad(xy, i ? colour : 0x180820);
    }
}
static const char* verdict(void) {
    if (by_hand) return "typed, not earned. She approves.";
    if (bumps == 0 && run > 20) return "not one bump! He wants this framed.";
    if (score < 500) return "he says: the view was lovely";
    if (score < 1300) return "she says: again! faster!";
    if (score < 2400) return "the snek is full of letters";
    return "badge.team wants its keyboard back";
}
static void draw_result(int t) {
    char digits[12];
    if (t < 30) return;
    const float in = clampf((float)(t - 30) / 20, 0, 1);
    if (shown != score && t > 40) {
        const int left = score - shown;
        shown          = t > 170 ? score : shown + left / 12 + (left > 0) - (left < 0);
        if (t % 5 == 0) sound_event(SOUND_KEY);
    }
    const float y = -60 * (1 - in) * (1 - in);
    text(">>> world.score", 200, y + 8, 2, 0xFD9020);
    text(number(shown, digits), 200, y + 30, 5, shown == score ? 0xFCC549 : 0xFFFFFF);
    if (t < 100) return;
    char under[40];
    if (record) {
        strcpy(under, "the best so far!");
    } else {
        strcpy(under, "best: "), strcat(under, number(best, digits));
    }
    text(under, 200, 74, 2, record && (t / 8 & 1) ? 0xFFFFFF : 0xFF6CA4);
    // the words that they brought home
    int at = 0;
    for (float row = 96; at < keeps && row < 150; row += 15) {
        int n = at, wide = 0;
        while (n < keeps && wide + (int)strlen(kept[n]) * 12 + 10 <= 380) wide += (int)strlen(kept[n]) * 12 + 10, n++;
        float x = 200 - (float)(wide - 10) / 2 + 6;
        for (; at < n; at++, x += 10) {
            if (t < 110 + at * 12) return;
            for (const char* c = kept[at]; *c != '\0'; c++, x += 12) cap(*c, x, row + 5, 5, at & 1 ? 0x50D8FF : 0xFCC549, 0x34182F, 0x180820);
        }
    }
    if (t > 170) text(verdict(), 200, 226, 1, 0xFFFFFF);
}
void ride_signs(int scene, int t) {
    if (!on) return;
    if (scene == HOTEL) {
        draw_result(t);
        return;
    }
    for (int i = 0; i < 4; i++)
        if (lost[i].c != 0) cap(lost[i].c, lost[i].x, lost[i].y, 8, 0xB05030, 0x34182F, 0x180820);
    // the word, under the prompt when somebody types
    const word_t* w = WORD(head);
    const int     n = (int)strlen(w->text);
    static float  down;
    int           c = 0, r = 0;
    if (typing > 0) term_cursor(&c, &r);
    down += ((typing > 0 ? (float)(r + 1) * 8 + 2 : 0) - down) * 0.15f;
    bool next = true;
    for (int i = 0; i < n; i++) {
        const bool  got = w->got >> i & 1, new = flash > 0 && i == flash_slot;
        const float x = 200 + ((float)i - (float)(n - 1) / 2) * 18, y = 14 + down;
        if (got) cap(w->text[i], x, y - (new ? (float)flash * 0.4f : 0), 8, new ? 0xFFFFFF : 0xFCC549, 0x34182F, 0x180820);
        else cap(w->text[i], x, y, 8, 0x34204C, next && (frames >> 4 & 1) ? 0xFFFFFF : 0x9068B0, next ? 0xFF6CA4 : 0x180820);
        if (!got) next = false;
    }
    char        digits[12];
    const char* s = number(score, digits);
    text(s, 392 - (float)strlen(s) * 8, 6 + down, 2, by_hand ? 0xFF6CA4 : 0xFFFFFF);
    if (times() > 1) {
        char much[14] = "x";
        strcpy(much + 1, number(times(), digits));
        text(much, more > 0 ? 40 : 24, 6 + down, more > 30 ? 5 : more > 0 ? 4 : 2, more > 0 && (more >> 2 & 1) ? 0xFFFFFF : 0xFF6CA4);
    }
    for (int i = 0; i < POPS; i++)
        if (pops[i].left > 0) text(pops[i].text, pops[i].x, pops[i].y, pops[i].big > 2 && pops[i].left > 74 ? (float)pops[i].big + 1 : (float)pops[i].big, pops[i].left < 8 ? 0xA060A0 : pops[i].colour);
    spot3_t p;
    if (!steered && frames > 100 && (frames >> 4) % 3 != 0 && space_spot(me.x, me.y, me.ahead, &p)) {
        arrow(p.x - 62, p.y, -1, 0, 0xFFFFFF), arrow(p.x + 62, p.y, 1, 0, 0xFFFFFF);
        arrow(p.x, p.y - 50, 0, -1, 0xFFFFFF), arrow(p.x, p.y + 42, 0, 1, 0xFFFFFF);
    }
}

// ---- The keys, and Python

bool ride_key(int key) {
    const bool gone = key >= KEY_LET_GO;
    const int  k = (gone ? key - KEY_LET_GO : key) - KEY_LEFT;
    if (k < 0 || k > 3) {
        if (on) typing = 5 * FPS, term_hush(false);
        return gone;
    }
    if (gone) {
        held[k] = 0;
        return true;
    }
    if (!on || over) return false;
    held[k ^ 1] = tapped[k ^ 1] = 0;  // also when nobody told that it was let go
    held[k] = 1, tapped[k] = 8;
    steered = true;
    return true;
}
const char* ride_line(void) {
    return says ? "world.score" : NULL;
}
void ride_typed(void) {
    says = false;
}
int ride_score(void) {
    return score;
}
int ride_best(void) {
    return best;
}
const char* ride_cheat(int n) {
    const int was = score;
    score = n, by_hand = true;
    if (on && over) shown = n, record = false;
    if (n == was) return "that is what it was. Honest!";
    if (n < 0) return "she looks under the board. No, less than nothing.";
    if (n == 0) return "modest. He likes that.";
    if (n == 42) return "and what was the question?";
    if (n == 1337) return "31337 was taken?";
    if (n == 2017) return "a good year. It smelled of solder.";
    if (n > 1 << 28) return "that does not fit on the badge. He tried.";
    if (n < was) return "you can cheat DOWN? She never thought of that.";
    static const char* const is[] = {"she saw that. She does it too.", "he counts them again. Slowly.", "the letters know what you did.", "software! says he. Feature! says she."};
    static unsigned at;
    return is[at++ & 3];
}
