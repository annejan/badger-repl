// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The whole thing without a badge: the same story, and the model in place of the FPGA.
//   film FRAMES [--raw out.raw] [--wire out.bin] [--sound out.s16] [--volume N] [--quiet] [--from N] [--luck N] [--rounds N] [--keys N] [--wait] [--press N] [--conductor] [--slam N]
// wait: nobody presses a button at the start, or only in picture N. conductor: the Tanmatsu is there, and plays. slam: in picture N something slams at the Tanmatsu
// bus TO FROM LIGHTS: two pipes, from and to desktop/badger --bus, and the 6 lights; raw is 30 pictures a second then. See ../../tools/all.sh
// raw: RGB565 pictures of 320 x 240. wire: all transactions, with their length in 4 bytes
// before each, and a length of 0 after each picture: for sim/bench.cpp.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../common/noise.h"
#include "../common/story.h"
#include "badger.h"
#include "grains.h"
#include "line.h"
#include "fpga.h"
#include "plat.h"

static model_t model;
static FILE*   wire;
static long    bytes, most, of_picture;
void* plat_alloc(size_t size) {
    return calloc(1, size);
}
void plat_lock(void) {}
void plat_unlock(void) {}
static void out(const uint8_t* b, size_t n) {
    const uint32_t k = (uint32_t)n;
    if (wire) fwrite(&k, 4, 1, wire), fwrite(b, 1, n, wire);
    model_get(&model, b, n), of_picture += (long)n;
}
// ---- With the others: their time goes 60 times a second, ours 78.75
static FILE *  bus_in, *bus_out, *lights;
static uint8_t seen[320 * 240 * 2], lit[18];
static double  bus(FILE* raw, long f, bool* there) {  // the beat, or -1
    static line_t line;
    static long   ticks;
    double        beat = -1;
    const double  now  = f / 78.75;
    for (; *there && ticks * 78.75 / 60 <= f; ticks++) {
        int     n = fgetc(bus_in), back = 0;
        uint8_t reply[LINE_SIZE];
        if (n < 0) *there = false;
        for (; n > 0; n--) {
            const int event = line_byte(&line, (uint8_t)fgetc(bus_in), now);
            if (event > 0 && (event < LINE_TURN_OF || line.known >> LINE_MCH2022 & 1)) story_event(event);
            line.state = (uint8_t)story_state();
            const int k = line_reply(&line, LINE_MCH2022, reply);
            if (k > 0) back = k;
        }
        fputc(back, bus_out), fwrite(reply, 1, (size_t)back, bus_out), fflush(bus_out);
        if (ticks % 2 == 0) fwrite(seen, sizeof(seen), 1, raw), fwrite(lit, sizeof(lit), 1, lights);
    }
    const int state = line_now(&line, now, &beat);
    story_conductor(state != LINE_ALONE);
    return state == LINE_MUSIC ? beat : -1;
}
int main(int argc, char** argv) {
    const long frames = argc > 1 ? atol(argv[1]) : 600;
    long       from = 0, rounds = 1, keys = 0, luck = 1, hangs = 0, hung = 0, rest_x = 0, rest_y = 0, at_x = 0, at_y = 0;
    long       slam = -1, press = -1;
    bool       conductor = false;
    bool       music = true, wait = false;
    FILE *     raw = NULL, *heard = NULL;
    int        volume = 100;
    static int16_t stereo[2 * (NOISE_HZ * 10 / 787)];  // a picture's
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--wait")) wait = true;
        if (!strcmp(argv[i], "--bus") && i + 3 < argc) bus_in = fopen(argv[i + 1], "rb"), bus_out = fopen(argv[i + 2], "wb"), lights = fopen(argv[i + 3], "wb"), i += 3, wait = true;
        if (!strcmp(argv[i], "--conductor")) conductor = true;
        if (!strcmp(argv[i], "--press") && i + 1 < argc) press = atol(argv[++i]), wait = true;
        if (!strcmp(argv[i], "--slam") && i + 1 < argc) slam = atol(argv[++i]);
        if (!strcmp(argv[i], "--quiet")) music = false;
        if (!strcmp(argv[i], "--raw") && i + 1 < argc) raw = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--sound") && i + 1 < argc) heard = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--volume") && i + 1 < argc) volume = atoi(argv[++i]);
        if (!strcmp(argv[i], "--wire") && i + 1 < argc) wire = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--keys") && i + 1 < argc) keys = atol(argv[++i]);
        if (!strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = atol(argv[++i]);
        if (!strcmp(argv[i], "--luck") && i + 1 < argc) luck = atol(argv[++i]);
        if (!strcmp(argv[i], "--from") && i + 1 < argc) from = atol(argv[++i]);
    }
    srand((unsigned)luck);
    model_init(&model), model.luck = (uint16_t)luck;  // other luck: the grains fall in another way
    story_init(), send_init(out), story_start(), send_all(0);
    if (!wait) story_key();
    static uint8_t answer[ANSWER];
    for (long f = 0; f < frames; f++) {
        picture_t p;
        if (keys && rand() % keys == 0) story_key();  // somebody plays with the buttons: once in so many pictures
        if (f == press) story_key();
        bool         on   = true;
        const double told = bus_in ? bus(raw, f, &on) : -1;
        if (!on) break;
        if (!bus_in) story_conductor(conductor);
        if (f == slam) story_event(HEARD_SLAM);
        uint8_t   strip[15];
        if (f > 0) send_window(answer);
        if (!story_step(bus_in ? told : conductor ? fmod(f / 78.75 * 116 / 60, 4) : music ? noise_beat() : -1, &p, strip)) {
            printf("it is over after %ld pictures; he rested last at %ld, %ld\n", f, rest_x, rest_y);
            if (--rounds <= 0 && !bus_in) break;
            story_start(), send_all(0);
            if (!wait) story_key();
            continue;
        }
        noise_song(music && !conductor && !bus_in ? story_song() : 0);
        noise_mix(stereo, (int)(sizeof(stereo) / 4), volume);
        if (heard && f >= from) fwrite(stereo, 1, sizeof(stereo), heard);
        send_picture(&p);
        if (f > 0) bytes += of_picture, most = of_picture > most ? of_picture : most;
        of_picture = 0;
        const uint32_t end = 0;
        if (wire) fwrite(&end, 4, 1, wire);
        const uint8_t passes = model.reg[R_PASSES], early = passes ? 1 : 0;  // the badge reads while they still move
        model.reg[R_PASSES] = early, model_move(&model), model_window(&model, answer + 2 + HEARD);
        model.reg[R_PASSES] = (uint8_t)(passes - early), model_move(&model), model.reg[R_PASSES] = passes;
        // Does he stand on nothing? What he hides does not count: 4 to 9 rows under his feet
        int x, y, n = 0;
        if (badger_where(&x, &y) && badger_resting() && grains_gravity_now() > 0) {
            for (int j = 4; j < 10; j++)
                for (int i = -10; i <= 10; i++) n += (model.grain[(y + j) & 255][x + i] & 15) != G_AIR;
            hangs = n < 12 ? hangs + 1 : 0, rest_x = x, rest_y = y;
            if (hangs == 31) printf("he hangs at %d, %d in picture %ld\n", x, y, f);
            if (hangs > hung) hung = hangs, at_x = x, at_y = y;
        } else hangs = 0;
        memcpy(lit, strip, 15), lit[15] = (uint8_t)p.led[0], lit[16] = (uint8_t)p.led[1], lit[17] = (uint8_t)p.led[2];
        if (bus_in)
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 320; x++) {
                    const uint16_t c = model_pixel(&model, x, y);
                    memcpy(seen + (y * 320 + x) * 2, &c, 2);
                }
        else if (raw && f >= from)
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 320; x++) {
                    const uint16_t c = model_pixel(&model, x, y);
                    fwrite(&c, 2, 1, raw);
                }
    }
    if (hung > 30) printf("HE HANGS IN THE AIR for %ld pictures, at %ld, %ld\n", hung, at_x, at_y);
    printf("%ld bytes for a picture, %ld at most\n", bytes / (frames > 1 ? frames - 1 : 1), most);
    if (raw) fclose(raw);
    if (wire) fclose(wire);
    if (heard) fclose(heard);
    return 0;
}
