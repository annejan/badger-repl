// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The whole thing without a badge: the same story, and the model in place of the FPGA.
//   film FRAMES [--raw out.raw] [--wire out.bin] [--quiet] [--from N]
// raw: RGB565 pictures of 320 x 240. wire: all transactions, with their length in 4 bytes
// before each, and a length of 0 after each picture: for sim/bench.cpp.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../common/story.h"
#include "grains.h"
#include "fpga.h"
#include "plat.h"

static model_t model;
static FILE*   wire;
static long    bytes, most, of_picture;
void* plat_alloc(size_t size) {
    return calloc(1, size);
}
static void out(const uint8_t* b, size_t n) {
    const uint32_t k = (uint32_t)n;
    if (wire) fwrite(&k, 4, 1, wire), fwrite(b, 1, n, wire);
    model_get(&model, b, n), of_picture += (long)n;
}
int main(int argc, char** argv) {
    const long frames = argc > 1 ? atol(argv[1]) : 600;
    long       from = 0;
    bool       music = true;
    FILE*      raw   = NULL;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--quiet")) music = false;
        if (!strcmp(argv[i], "--raw") && i + 1 < argc) raw = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--wire") && i + 1 < argc) wire = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--from") && i + 1 < argc) from = atol(argv[++i]);
    }
    model_init(&model);
    story_init(), send_init(out), story_start(), send_all(0);
    static uint8_t window[WINDOW * WINDOW / 2];
    for (long f = 0; f < frames; f++) {
        picture_t p;
        uint8_t   strip[15];
        model_window(&model, window);
        if (f > 0) send_window(window);
        if (!story_step(music ? fmod(f / 69. * 124 / 60, 4) : -1, &p, strip)) {
            printf("it is over after %ld pictures\n", f);
            break;
        }
        send_picture(&p);
        if (f > 0) bytes += of_picture, most = of_picture > most ? of_picture : most;
        of_picture = 0;
        const uint32_t end = 0;
        if (wire) fwrite(&end, 4, 1, wire);
        model_move(&model);
        if (raw && f >= from)
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 320; x++) {
                    const uint16_t c = model_pixel(&model, x, y);
                    fwrite(&c, 2, 1, raw);
                }
    }
    printf("%ld bytes for a picture, %ld at most\n", bytes / (frames > 1 ? frames - 1 : 1), most);
    if (raw) fclose(raw);
    if (wire) fclose(wire);
    return 0;
}
