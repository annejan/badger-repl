// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The whole badger, the pictures of most of his movements, as badger.c puts him together:
// poses DIR writes DIR/movement-NN.txt, in the letters of badger_art.h.
// tools/kit.py builds it, for the package for an artist. Not in the demo

#define main desktop_main
#include "../desktop/main.c"
#undef main
#include "../src/badger.c"

static const char* folder;
static void        dump(const char* name, int n) {
    char file[300];
    pose();
    snprintf(file, sizeof(file), "%s/%s-%02d.txt", folder, name, n);
    FILE* f = fopen(file, "wb");
    if (f == NULL) exit(1);
    for (int y = 0; y < SHEET_H; y++) fprintf(f, "%.*s\n", SHEET_W, sheet[y]);
    fclose(f);
}
#define EACH(name, set, ...)                                       \
    do {                                                           \
        static const int of[] = {__VA_ARGS__};                     \
        for (int i = 0; i < (int)(sizeof(of) / sizeof(*of)); i++) { \
            const int v = of[i];                                   \
            set;                                                   \
            dump(name, i);                                         \
        }                                                          \
    } while (0)
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    folder = argv[1];
    g = s = 1, face = 1, turned = rolled = squash = 256, arm_side = 1, hat_up = 10, here = true, tick = 30;
    act = DOWN, beat_is = STROKE;
    EACH("dig", beat = v << 4, 0, 2, 5, 7, 9, 11, 13, 15);
    crumbs = 6, beat_is = TOSS;
    EACH("toss", beat = v << 4, 0, 6, 8, 10, 12, 14, 16, 18);
    crumbs = 0, act = PLUNGE;
    EACH("begin", t = v, 1, 9, 13, 17, 20, 23, 26, 35, 41, 44, 47, 51);
    act = ROUND, mood = HAPPY;
    EACH("stop", t = v, 2, 7, 12, 17, 24, 36, 42, 48);
    act = UP, beat_is = STROKE;
    EACH("climb", beat = v << 4, 0, 2, 5, 7, 9, 11, 13, 15);
    act = WALK;
    EACH("walk", steps_made = v, 0, 2, 4, 6, 8, 10);
    act = SIDE;
    EACH("tunnel", t = v, 0, 2, 3, 5, 6, 8);
    act = IDLE, mood = STILL;
    EACH("stand", tick = (unsigned)v, 60, 80);
    mood = SNIFF;
    EACH("sniff", mood_t = v, 89, 77, 70, 60);
    mood = LOOK, mood_t = 50;
    EACH("look", tick = (unsigned)v, 60, 80);
    mood = HAPPY;
    EACH("happy", mood_t = v, 200, 192, 184, 176);
    mood = SCRATCH, mood_t = 70;
    EACH("scratch", tick = (unsigned)v, 60, 63);
    mood = TIRED, tick = 60;
    EACH("tired", mood_t = v, 120, 8, 14, 20, 80);
    mood = SIT, tick = 80;
    EACH("sit", (shown = v, sat = v), 0, 20, 66, 120, 190, 350, 700);
    shown = sat = 0, mood = SLEEP;
    EACH("sleep", tick = (unsigned)v, 60);
    act = WAKE;
    EACH("wake", t = v, 8, 16, 24);
    act = IDLE, mood = STILL, hat_on = true, hat_up = 0;
    EACH("hat", tick = (unsigned)v, 60);
    act = WALK;
    EACH("hat-walk", steps_made = v, 2);
    act = DOWN;
    EACH("hat-dig", beat = v << 4, 0, 9);
    return 0;
}
