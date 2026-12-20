// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The two on their hoverboard, as space.c puts them together, on nothing: team DIR
// writes DIR/team-NN-B.ppm, on green (B 0) and on blue (1). What differs between
// the two is no whole pixel. tools/kit.py builds it, for the package for an artist

#define main desktop_main
#include "../desktop/main.c"
#undef main
#include "../src/space.c"

int main(int argc, char** argv) {
    static const float    lean[5] = {-0.45f, 0, 0.45f, 0, 0};
    static const unsigned when[5] = {100, 100, 100, 270, 345};  // the last two: they look at each other
    static uint16_t       px[SCREEN_W * SCREEN_H];
    if (argc != 2) return 1;
    for (int n = 0; n < 10; n++) {
        const uint16_t behind = n & 1 ? 0x001F : 0x07E0;
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) px[i] = behind;
        for (int i = 0; i < 64; i++) old_bank[i] = lean[n / 2];
        tick = when[n / 2], hazy = 0;
        whole(px);
        inks(0, 0);
        draw_team(SCREEN_W / 2, 150, 1, lean[n / 2]);
        char file[300];
        snprintf(file, sizeof(file), "%s/team-%02d-%d.ppm", argv[1], n / 2, n & 1);
        FILE* f = fopen(file, "wb");
        if (f == NULL) return 1;
        fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fputc((px[i] >> 11) * 255 / 31, f), fputc((px[i] >> 5 & 63) * 255 / 63, f), fputc((px[i] & 31) * 255 / 31, f);
        fclose(f);
    }
    return 0;
}
