// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The starfish's app on a PC, with the firmware's own layout, font and helpers (its
// tools/app_test/mock_hh.h). sim TO FROM LIGHTS [SECOND HUE]...: two pipes, from and to
// desktop/badger --bus; 30 times a second all 384 levels. And somebody's star says hello then.
// sim SECONDS LIGHTS: alone.
#define main app_main
#define WIRE
#include "mock_hh.h"
#include "badger.c"
#undef main

static uint8_t heard[256], reply[64];
static int     heard_n, heard_at_n, reply_n;
bool wire_read(uint8_t* byte) { return heard_at_n < heard_n ? *byte = heard[heard_at_n++], true : false; }
void wire_write(const uint8_t* b, int n) {
    if (reply_n + n <= (int)sizeof(reply)) memcpy(reply + reply_n, b, (size_t)n), reply_n += n;
}
int main(int argc, char** argv) {
    const bool bus = argc > 3;
    if (argc < 3) return 2;
    FILE *in = bus ? fopen(argv[1], "rb") : NULL, *back = bus ? fopen(argv[2], "wb") : NULL, *lights = fopen(argv[bus ? 3 : 2], "wb");
    if ((bus && (!in || !back)) || !lights) return 1;
    init(&mock_api);
    for (long n = 0; bus || n < atof(argv[1]) * 60; n++) {
        if (bus) {
            const int k = fgetc(in);
            if (k < 0) break;
            heard_at_n = 0, heard_n = (int)fread(heard, 1, (size_t)k, in), reply_n = 0;
            for (int i = 4; i + 1 < argc; i += 2)
                if (n == (long)(atof(argv[i]) * 60)) {
                    const uint8_t hue = (uint8_t)atoi(argv[i + 1]);
                    mock_packet(HELLO, &hue, 1);
                }
        }
        while (mock_ms < (uint32_t)((n + 1) * 1000 / 60)) mock_ms += 5, tick(5);
        if (bus) fputc(reply_n, back), fwrite(reply, 1, (size_t)reply_n, back), fflush(back);
        if (n % 2 == 0) fwrite(mock_leds, sizeof(mock_leds), 1, lights);
    }
    return fclose(lights);
}
