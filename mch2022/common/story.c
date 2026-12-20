// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The camp at night, and our badger. Then down: what was lost there in 2022, the polder's
// clay, the bottom of the sea that it was before, and a ship that went down in it.
#include "story.h"

#include "line.h"

#define SHAFT_L 138
#define SHAFT_R 182
#pragma GCC diagnostic ignored "-Wunused-function"  // most badges are not here
#include "../../src/history.c"

#include "badger.h"
#include "demo.h"
#include "noise.h"
#include "sound.h"
#include "term.h"

#define MIDDLE   160
#define HOLD_TOP 884   // the ship's hold
#define HOLD_LOW 968
#define CAMERA_END (WORLD_H - SCREEN_H - 10)

// One more than there are: the end of the world
const layer_t layers[LAYERS + 1] = {
    {2022, GROUND, {0x281838, 0x6C4488}, 0xB088D0, {0x2C2838, 0xB0ACC8}, {0x140C1C, 0xECE6EC}, {0x8828A8, 0xF0C050}},
    {1968, 350, {0x1C2430, 0x566878}, 0x8498A4, {0x20262C, 0x98A8B0}, {0x0C1014, 0xE4ECEC}, {0x3C78A0, 0xD08030}},
    {1800, 540, {0x4A3A1C, 0xB09858}, 0xE4D090, {0x3A3630, 0xC8C0A8}, {0x241C10, 0xFAF0DC}, {0xD06858, 0x58A0A8}},
    {1600, 740, {0x081C20, 0x285058}, 0x58888C, {0x182828, 0x7C9C98}, {0x060E10, 0xDCE8E0}, {0xB03020, 0xD8A030}},
    {0, WORLD_H, {0, 0}, 0, {0, 0}, {0, 0}, {0, 0}},
};

// ---- What the badger's code asks of the demo. Here are no prompt and no cave, and the beat may be the conductor's

static int    camera, goal, camera16;
static double beat_now;
int demo_camera(void) {
    return camera;
}
void demo_look(int y) {
    goal = y;
}
int sound_beat(void) {
    return beat_now < 0 ? -1 : (int)(beat_now * 256) & 255;
}
int sound_step(void) {
    return beat_now < 0 ? -1 : (int)(beat_now * 4) & 15;
}
int sound_bar(void) {
    return beat_now < 0 ? -1 : 0;
}
char term_at(int col, int row) {
    (void)col, (void)row;
    return ' ';
}
bool cave_ledge(int x, int y) {
    (void)x, (void)y;
    return false;
}
void term_glyph(uint16_t* screen, char c, int x, int y, uint16_t colour) {
    (void)screen;
    for (int k = 0; k < 64; k++)
        if (ink(c, k & 7, k >> 3)) overlay_dot(x + (k & 7), y + (k >> 3), colour);
}

static int rand_of(int n) {  // not dice(): the ground must be the same each time
    static uint32_t s = 2022;
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    return (int)(s % (unsigned)n);
}
static int size_of(int v) {
    return v < 0 ? -v : v;
}

// ---- The camp

// The tents are no grains: water could not get past them. They stand in the overlay, as he
// does, so what flows there flows before them, and they show through it. In his colours
static const struct {
    int16_t x, y, w, h;  // y: the ground
    bool    gold;
} tents[] = {{38, GROUND + 6, 30, 44, false}, {272, GROUND + 6, 36, 54, true}, {100, GROUND + 6, 16, 24, true}, {224, GROUND + 6, 14, 20, false}};
static uint8_t half_of[COUNT(tents)][54];
static void    draw_tents(void) {
    if (camera > GROUND + 8) return;
    for (int n = 0; n < COUNT(tents); n++) {
        const int      x = tents[n].x, y = tents[n].y - camera, w = tents[n].w, h = tents[n].h;
        const uint16_t light = tents[n].gold ? 0xE54A : 0xA2D2, dark = tents[n].gold ? 0x8B09 : 0x6930, flag = tents[n].gold ? 0xA2D2 : 0xE54A;
        for (int j = 0; j < h; j++) {
            const int half = half_of[n][j], door = j < h / 2 ? -1 : (j - h / 2) * w / h / 2;
            for (int i = -half; i <= half; i++) {
                const int stripe = (i + half) * 5 / (2 * half + 1);
                overlay_dot(x + i, y - h + j, size_of(i) == half ? 0x30C5 : size_of(i) <= door ? ((i ^ j) & 3 ? 0xFE29 : 0xE54A) : stripe & 1 ? light : dark);  // somebody is still awake in there
            }
        }
        for (int j = 0; j < 8; j++) overlay_dot(x, y - h - j, 0xBD53);
        for (int j = 0; j < 4; j++)
            for (int i = 1; i < 7 - j; i++) overlay_dot(x + i, y - h - 8 + j, flag);
    }
}
static int ground_at(int x) {
    int y = GROUND;
    while (grains_at(x, y) == G_AIR || grains_at(x, y) == G_WOOD) y++;
    return y;
}
static void sign(const char* t, int x, int y, int size) {  // of light
    for (; *t; t++, x += 8 * size)
        for (int k = 0; k < 64; k++)
            if (ink(*t, k & 7, k >> 3))
                for (int i = 0; i < size * size; i++) grains_put(G_NEON, 8 + dice(8), x + (k & 7) * size + i % size, y + (k >> 3) * size + i / size);
}
static void camp(void) {
    for (int y = 0; y < GROUND; y++)
        for (int x = 0; x < WORLD_W; x++)
            if (dice(340) == 0 && y < GROUND - 30) grains_put(G_AIR, 8 + dice(8), x, y);
    for (int x = 0; x < WORLD_W; x++) {  // a string of lights over it all
        const float u = (float)(x % 80 - 40) / 40;
        const int   y = 92 - (int)(12 * u * u);
        if (x % 10 == 5 && (x < MIDDLE - 30 || x > MIDDLE + 30))
            for (int i = 0; i < 4; i++) grains_put(G_CRYSTAL, x / 10 % 2 ? 6 : 14, x + (i & 1), y + 1 + i / 2);
    }
    sign("MCH", 22, 30, 4), sign("2022", 178, 30, 4);  // he comes down between them
}
#define FIRE_X 196
static int hearth;
static void fireplace(void) {
    const int y = hearth = ground_at(FIRE_X);
    grains_fill(G_AIR, FIRE_X - 14, GROUND - 6, 28, y - GROUND + 6);
    for (int i = -9; i <= 9; i++) grains_put(G_STONE, 6 + dice(6), FIRE_X + i, y), grains_put(G_STONE, 4 + dice(6), FIRE_X + i, y + 1);
    for (int i = 0; i < 4; i++) grains_put(G_STONE, 12, FIRE_X - 9, y - 1 - i / 2), grains_put(G_STONE, 12, FIRE_X + 9, y - 1 - i / 2);
}

// ---- Under it

static void fish(int x, int y, int n, int dir) {  // what is left of one
    for (int i = 0; i < n; i++) {
        const int rib = i < 4 ? 0 : 1 + 5 * (n - i) / n;
        grains_put(G_BONE, 6, x + dir * i, y);
        if (i % 3 == 0)
            for (int j = 1; j <= rib; j++) grains_put(G_BONE, 6 - j / 2, x + dir * (i + j / 2), y + j), grains_put(G_BONE, 6 - j / 2, x + dir * (i + j / 2), y - j);
    }
    for (int j = -4; j <= 4; j++)
        for (int i = 0; i <= 6 - size_of(j); i++) grains_put(G_BONE, i == 3 && j == -1 ? 0 : 5 + (j < 0), x - dir * i, y + j);
    for (int j = -5; j <= 5; j++) grains_put(G_BONE, 5, x + dir * (n + size_of(j) / 2), y + j), grains_put(G_BONE, 4, x + dir * (n + 1 + size_of(j) / 2), y + j);
}
static void anchor(int x, int y, float turn) {
    ring(ROCK(13), 30, 8, 6, 2), line(ROCK(11), 30, 14, 30, 62, 4), line(ROCK(12), 16, 20, 44, 20, 4);
    curl(ROCK(11), 30, 40, 24, 3.0f, -0.48f, 4);
    for (int j = 0; j < 12; j++) line(ROCK(12), 2 + (float)j / 2, 34 + (float)j, 12 - (float)j / 2, 38 + (float)j / 2, 1), line(ROCK(12), 58 - (float)j / 2, 34 + (float)j, 48 + (float)j / 2, 38 + (float)j / 2, 1);
    lay(62, 68, x, y, turn, 10);
}
// The hull: a section along the ship. In the hold is what she carried
static void ship(void) {
    for (int y = HOLD_TOP - 34; y < HOLD_LOW + 22; y++) {
        const float v = (float)(y - HOLD_TOP) / (float)(HOLD_LOW - HOLD_TOP);
        const float bow = 142 - 60 * powf(v < 0 ? 0 : v, 2.2f) + (v < 0 ? -v * 18 : 0), stern = 136 - 34 * powf(v < 0 ? 0 : v, 3.f) + (v < 0 ? -v * 10 : 0);
        const int   l = MIDDLE - (int)stern, r = MIDDLE + (int)bow;
        for (int x = l; x <= r; x++) {
            const bool wall = x < l + 7 || x > r - 7 || y >= HOLD_LOW, deck = y >= HOLD_TOP - 7 && y < HOLD_TOP;
            if (y < HOLD_TOP - 7 && !wall) continue;  // the mud lies on her deck
            if (wall || deck) {
                const int plank = deck ? x / 26 : y / 7, seam = deck ? x % 26 == 0 : y % 7 == 0;
                grains_put(G_WOOD, seam ? 1 : 4 + (plank * 5 + x / 9) % 4 + dice(2), x, y);
            } else grains_put(G_AIR, 0, x, y);
        }
        if ((y & 3) == 0) grains_put(G_STONE, 13, l + 3, y), grains_put(G_STONE, 13, r - 3, y);
    }
    for (int k = 0; k < 5; k++) {  // her ribs
        const int x = 52 + k * 54;
        if (shaft(x, 6)) continue;
        for (int y = HOLD_TOP; y < HOLD_LOW; y++)
            for (int i = 0; i < 5; i++) grains_put(G_WOOD, i == 0 ? 10 : i == 4 ? 2 : 6, x + i, y);
    }
    // gold: it is loose, and it shines by itself
    for (int x = 30; x < 292; x++) {
        const float a = (float)(x - 214) / 52, b = (float)(x - 88) / 34;
        const int   far  = size_of(x - MIDDLE) - 34, most = 12 + (far > 0 ? far * 3 / 4 : 0);  // flat where he comes down
        int         high = 5 + (int)(40 * expf(-a * a) + 26 * expf(-b * b)) + dice(3);
        if (high > most || far <= 0) high = most;
        for (int y = HOLD_LOW - high; y < HOLD_LOW; y++)
            if (grains_at(x, y) == G_AIR) grains_put(G_LETTER, dice(16), x, y);
    }
    // and stones from a far place
    static const int16_t gem[][2] = {{206, 12}, {232, 8}, {84, 7}, {110, 5}, {254, 6}, {66, 5}};
    for (int g = 0; g < COUNT(gem); g++) {
        int y = HOLD_TOP;
        while (grains_at(gem[g][0], y) == G_AIR) y++;
        for (int j = -gem[g][1]; j <= gem[g][1]; j++)
            for (int i = -(gem[g][1] - size_of(j)); i <= gem[g][1] - size_of(j); i++) {
                const int s = 4 - (i + j) * 4 / gem[g][1] + (i == 0);
                grains_put(G_CRYSTAL, (g & 1) * 8 + (s < 0 ? 0 : s > 7 ? 7 : s), gem[g][0] + i, y + j - 2);
            }
    }
}
static void ground(void) {
    luck = 20220722;
    grains_clear();
    grains_fill(G_DIRT, 0, GROUND, WORLD_W, WORLD_H - GROUND);
    for (int i = 0; i < 420; i++) {
        const int y = GROUND + 20 + dice(WORLD_H - GROUND - 20), r = dice(12) == 0 ? 4 + dice(5) : 1 + dice(3), x = dice(WORLD_W);
        if (!shaft(x, r + 1) && dice(WORLD_H) < y + 250) boulder(x, y, r + dice(r + 1), r);
    }
    // 2022
    grass();
    for (int i = 0; i < 11; i++) {  // the dice one by one: in the arguments of a call each compiler has its own order
        const int a = dice(14), b = dice(100), c = dice(20), d = dice(50);
        root((float)(8 + i * 30 + a), GROUND + 7, (float)(b - 50) / 90, 1.4f + (float)c / 10, 250 + d);
    }
    camp();
    fireplace();
    name("2022", 22, 194, 3, G_STONE), name("ZEEWOLDE", 190, 190, 1, G_BONE);
    mch(252, 262, -0.08f);
    pocket(G_SAND, 118, 262, 40, 13, 92, 0.3f);
    name("MAY CONTAIN", 14, 302, 1, G_BONE), name("HACKERS", 14, 312, 1, G_BONE);
    // 1968: the sea is gone
    name("1968", 212, 368, 3, G_STONE);
    pocket(G_WATER, 216, 436, 82, 22, 70, -0.1f);
    name("IT IS DRY NOW", 24, 384, 1, G_BONE), name("MOSTLY", 24, 396, 1, G_BONE);
    for (int i = 0; i < 9; i++) ring(ROCK(9), 12, 12, 9, 2.5f), lay(26, 26, 20 + i * 35, 506 + (i & 1), 0, 14);  // the drain pipes
    // and before
    name("1800", 20, 560, 3, G_STONE);
    pocket(G_SAND, 226, 592, 66, 24, 96, -0.35f);
    for (int i = 0; i < 34; i++) {
        const int x = dice(300) + 10, r = 4 + dice(5);
        if (shaft(x, r + 4)) continue;
        const int y = 556 + dice(170), turn = dice(6);
        shell(x, y, (float)r, (float)turn);
    }
    fish(40, 636, 46, 1), fish(292, 664, 58, -1), fish(44, 704, 30, 1);
    anchor(64, 800, 0.5f);
    pocket(G_SAND, 130, 676, 46, 15, 94, 0.3f);
    name("1600", 212, 762, 3, G_STONE);
    pocket(G_WATER, 232, 826, 50, 11, 60, 0);
    ship();
}

// ---- What happens

enum { FALL, WAIT, LOOK_ROUND, TALK, GO_DOWN, IN_HOLD, FOUND, PARTY, AWAY, DARK };
static int      act, t, shake, flash, shower, idle, since;
static unsigned pictures;
static bool     found, wanted, conducted;  // wanted: somebody asked for it, and he had not landed yet
static bool     turns, handed, together, finished;  // he goes from badge to badge; he is here, or everywhere; he was here
static int      again;                    // how often the party went on, because the conductor did

static void next(int a) {
    act = a, t = 0;
}
static void say(const char* s) {
    badger_say(s, strlen(s));
}
void story_init(void) {
    plate = plat_alloc(PLATE * PLATE);
    grains_init();
    for (int n = 0; n < COUNT(tents); n++)
        for (int j = 0; j < tents[n].h; j++) half_of[n][j] = (uint8_t)((float)tents[n].w * (0.12f + 0.88f * powf((float)j / (float)tents[n].h, 1.4f)));
}
void story_start(void) {
    ground();
    badger_reset();
    camera = goal = camera16 = 0;
    act = FALL, t = shake = flash = shower = idle = since = again = 0, found = wanted = false;
}
void story_key(void) {
    if (act == FALL) wanted = true;
    else if (act == WAIT) next(LOOK_ROUND), t = 90, sound_event(SOUND_KEY);
    else shower += 50;
}
void story_conductor(bool there) {
    if (!there) turns = handed = together = finished = false;
    conducted = there;
}
void story_event(int event) {
    if (event >= HEARD_TURN) {  // there is one badger, and the conductor says where he is
        const int who = event - HEARD_TURN;
        turns = true, handed = who == LINE_MCH2022, together = who == LINE_ALL, finished = false;
        if (handed) {
            wanted = true;
            if (act == WAIT) badger_reset(), next(FALL);  // he falls in, out of the Tanmatsu's ground
            if (act == FALL) t = 60;
        } else if (act == WAIT && !together) badger_reset(), next(FALL), shake = 6;  // gone, to where he is
        return;
    }
    if (act <= WAIT) {  // what shakes the ground there wakes the camp here. Of the rest he only looks up: it may go on all evening
        if (event == HEARD_SLAM || event == HEARD_DROP) wanted |= !turns, flash = 40, shake = 24, sound_event(event == HEARD_SLAM ? SOUND_SLAM : SOUND_LAND);
        else if (event == HEARD_LAND) shake = 6;
        else if (act == WAIT && badger_resting()) badger_glance(rand_of(2) ? 1 : -1, 50);
        return;
    }
    if (event == HEARD_SLAM || event == HEARD_DROP) {
        flash = 40, shake = 24, shower += event == HEARD_SLAM ? 120 : 60;
        sound_event(event == HEARD_SLAM ? SOUND_SLAM : SOUND_LAND);
        if (act != AWAY) badger_bonk(200);
    } else if (event == HEARD_FOUND) flash = 30;
    else if (event == HEARD_LAND) shake = 10, shower += 16;
    else if (event == HEARD_BURP) shower += 80;
}
// The sign goes out, and comes down as rain: it is a camp in the Netherlands. Not all of
// it: else they would have to swim. left: pictures until all of it is gone
static void let_go(int left) {
    for (int y = 24; y < 66; y++)
        for (int x = 0; x < WORLD_W; x++)
            if (grains_at(x, y) == G_NEON && rand_of(left) == 0) {
                const int kind = rand_of(5) < 3 ? G_WATER : G_AIR;
                grains_put(kind, rand_of(8), x, y);
            }
}
static void play(void) {
    int        x, y;
    const bool there = badger_where(&x, &y);
    t++;
    switch (act) {
        case FALL:
            if (t == 60 && turns && !handed && !together && !wanted) t = 59;  // he is in another badge. The fire burns
            if (t == 70) badger_drop(MIDDLE);
            if (t > 100 && there && badger_resting()) shake = 12, next(WAIT);
            break;
        case WAIT:  // at the fire, as long as it takes
            badger_dance(conducted && beat_now >= 0 ? 124 : 0);
            if (wanted && t > 20) wanted = false, badger_dance(0), next(LOOK_ROUND);
            else if (!conducted && t % 1100 == 400) say("press a button!");
            break;
        case LOOK_ROUND:
            if (t == 20) badger_glance(1, 50);
            if (t == 70) badger_glance(-1, 50);
            if (t == 120) say("a camp!");
            if (t == 100 || t == 128 || t == 146) sound_event(SOUND_DROP);  // and then all of it
            if (t >= 150 && t < 390) let_go(390 - t);
            if (t == 230) say("of course...");
            if (t == 390) badger_glance(0, 60);
            if (t == 430) say("it is dry below");
            if (t == 570) badger_dig(0, -1), next(GO_DOWN);
            break;
        case GO_DOWN:
            idle = badger_resting() ? idle + 1 : 0;
            if (idle > 20) badger_dig(0, -1), idle = 0;  // something stopped him
            if (there && y > HOLD_TOP + 16) badger_stop(), next(IN_HOLD);
            break;
        case IN_HOLD:
            if ((t > 30 && badger_resting()) || t > 240) next(FOUND), found = true, flash = 50, sound_event(SOUND_FOUND);
            break;
        case FOUND:
            if (t == 30) say("TREASURE!");
            if (t > 30 && t < 200) badger_cheer();
            if (t == 260) next(PARTY);
            break;
        case PARTY:
            badger_dance(beat_now < 0 || t >= 900 ? 0 : 124);
            if (t % 130 == 1) shower += 60;
            if (handed && t == 420) t = 899;  // the others wait for it
            if (t == 840 && conducted && beat_now >= 0 && again < 6) t = 100, again++;  // as long as they play there
            if (t == 900) badger_dance(0), say("bye, sea!");
            if (t == 1010) grains_gravity(-1), flash = 60, sound_event(SOUND_SLAM), next(AWAY);  // and all of it falls up
            break;
        case AWAY:
            if (t == 50)  // she has been wet for long enough
                for (int i = 0; i < 9; i++) grains_put(G_FIRE, 15, 40 + i * 30, HOLD_LOW - 1), grains_put(G_FIRE, 15, 45 + i * 28, HOLD_TOP);
            if (t == 340 && handed) handed = false, finished = true;
            if (t == 420) next(DARK);
            break;
        default: break;
    }
}
int story_state(void) {
    return finished ? LINE_DONE : handed ? LINE_PLAYS : LINE_WAITS;
}
int story_song(void) {  // quiet in the camp and in the hold; then all of it
    return act == GO_DOWN ? 1 : (act == FOUND && t > 150) || (act == PARTY && t < 850) ? 3 : 0;
}
static void weather(void) {
    const bool camp = camera < GROUND - 40, falls = act == LOOK_ROUND && t >= 150 && t < 420;
    noise_air(!camp ? 0 : falls ? 100 : shower > 0 ? 60 : 0, act == AWAY ? (t > 50 ? 100 : 0) : camp && act != DARK ? (act == WAIT && t > 5000 ? 25 : 70) : 0, found && act != DARK ? (shower > 0 || act == AWAY ? 100 : 12) : 0);
}
bool story_step(double beat, picture_t* p, uint8_t strip[15]) {
    static const uint8_t place[5] = {3, 4, 0, 1, 2};  // where the strip's lights are in the kite on the board
    int x = MIDDLE, y = camera;
    pictures++, since++;
    beat_now = beat;
    play();
    weather();
    badger_step();
    // the camera only goes down: what left the top of the screen is not there any more
    if (act != AWAY && act != DARK) {
        int to = goal > CAMERA_END ? CAMERA_END : goal;
        if (act < GO_DOWN) to = 0;
        int way = to * 16 - camera16;
        if (act < GO_DOWN) way /= 2;
        way = way > 5 * 16 * 16 ? 5 * 16 * 16 : way;
        if (way > 0) camera16 += way / 16 > 0 ? way / 16 : 1;
        camera = camera16 / 16;
    }
    if (act < GO_DOWN)
        for (int i = -6; i <= 6; i++)
            for (int j = 1; j <= 3; j++)
                if (rand_of(2) == 0 && size_of(i) + j < 8) grains_put(G_FIRE, 12 - size_of(i) + rand_of(4), FIRE_X + i, hearth - j);
    while (shower > 0 && act != AWAY) {  // out of the sky, or through the roof
        const int sx = 8 + rand_of(WORLD_W - 16), sy = camera + rand_of(12);
        if (grains_at(sx, sy) == G_AIR) grains_put(found ? G_LETTER : camera < GROUND ? G_WATER : G_SAND, rand_of(16), sx, sy);
        else if (grains_at(sx, sy) == G_DIRT) grains_put(G_SAND, rand_of(16), sx, sy);
        if (--shower % 8 == 0) break;
    }
    if (shake > 0) shake--;
    if (flash > 0) flash--;

    // ---- Light: the night, then only his lamp and what shines by itself. The beat is in his lamp
    const bool   music = beat >= 0;
    const double in = music ? beat - floor(beat) : 1, pulse = music ? exp(-in * 4) : 0;
    const int    gone = act == DARK ? t : act == AWAY && t > 340 ? t - 340 : 0, comes = since < 60 ? (60 - since) / 2 : 0;
    for (int r = camera - 8; r < camera + 248; r++) {
        int l = r < GROUND ? 9 + r * 16 / GROUND : 15 - (r - GROUND) / 14;
        if (r >= GROUND && l < 5) l = 5;
        if (found) l += 5;
        l += flash / 3;
        send_light(r, l - gone / 2 - comes);
    }
    badger_where(&x, &y);
    const int shown = camera + (shake > 0 ? (shake & 2 ? 1 : 0) * (shake > 8 ? 2 : 1) : 0);
    memset(p, 0, sizeof(*p));
    p->camera = shown, p->passes = 5, p->way = grains_gravity_now() < 0;
    p->window_x = x, p->window_y = y;
    p->lamp[0].x = x, p->lamp[0].y = y - 12;
    p->lamp[0].strong = gone || act == FALL ? 0 : camera < 60 ? 3000 + camera * 130 : 10800 + (int)(1800 * pulse);
    if (act < GO_DOWN || camera < GROUND) p->lamp[1].x = FIRE_X, p->lamp[1].y = GROUND - 8, p->lamp[1].strong = 5200 + rand_of(900);
    else if (found && !gone) p->lamp[1].x = 214, p->lamp[1].y = HOLD_LOW - 30, p->lamp[1].strong = 12000 + (int)(5000 * pulse);

    // ---- The lights of the badge: the fire's, then nearly dark, and at the treasure all of them
    const double deep = camera / (double)CAMERA_END;
    for (int i = 0; i < 5; i++) {
        double    r, g, b;
        const int me = place[i];
        if (act < GO_DOWN) r = 20 + rand_of(14), g = 7 + rand_of(5), b = 1;
        else if (!found) {
            const double near = exp(-fmod(pictures / 60. + me * .2, 1.6) * 3) * (4 + 40 * deep);  // the deeper, the more it calls
            r = near, g = near * .62, b = 2;
        } else {
            const double run = music ? ((int)(beat * 4) % 5 == me ? 1 : .15 + .5 * pulse) : .5 + .5 * sin(pictures * .1 + me * 1.2);
            r = 90 * run, g = 55 * run, b = me & 1 ? 45 * run : 4;
        }
        const double all = (1 + flash / 12.) * (gone ? 0 : 1);
        strip[i * 3] = (uint8_t)fmin(160, r * all), strip[i * 3 + 1] = (uint8_t)fmin(160, g * all), strip[i * 3 + 2] = (uint8_t)fmin(160, b * all);
    }
    const double near = gone ? 0 : act < GO_DOWN ? .06 + .04 * rand_of(3) / 3. : found ? .35 + .65 * (music ? pulse : .5 + .5 * sin(pictures * .07)) : .04 + .25 * deep * deep * (music ? pulse : .5);
    const double hue = found ? pictures * .02 : 0;
    p->led[0] = (uint8_t)fmin(255, near * (170 + 60 * sin(hue)) + flash * 2);
    p->led[1] = (uint8_t)fmin(255, near * (80 + 60 * sin(hue + 2.1)) + flash);
    p->led[2] = (uint8_t)fmin(255, near * (found ? 90 + 80 * sin(hue + 4.2) : 60 * deep) + flash);
    send_fade(32 - comes - comes / 15);  // the light of a row is not for the overlay
    draw_tents();
    badger_draw(NULL, camera);
    return !(act == DARK && t > 50);
}
