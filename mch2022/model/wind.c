// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The kite of the MCH2022 badge in golden wind, on the PC.
//   wind SECONDS > raw rgb565 320x240, 60 a second
//   wind --tables tables.bin wave.hex: the files for the app and for the FPGA
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pixel.h"

static int write_tables(const char* bin, const char* hex) {
    FILE* f = fopen(bin, "wb");
    if (!f || fwrite(tables, sizeof(tables), 1, f) != 1 || fclose(f)) return 1;
    if (!(f = fopen(hex, "w"))) return 1;
    fprintf(f, "// made by model/wind.c: for wind.v, the bend down and sideways\n");
    for (int i = 0; i < 256; i++) fprintf(f, "%02x%02x\n", (uint8_t)wave[1][i], (uint8_t)wave[0][i]);
    return fclose(f);
}
int main(int argc, char** argv) {
    make_tables();
    if (argc == 4 && !strcmp(argv[1], "--tables")) return write_tables(argv[2], argv[3]);
    static uint16_t line[KITE_W];
    static uint8_t  packet[KITE_PACKET];
    kite_t          k = {0};
    for (int n = 0; n < atof(argc > 1 ? argv[1] : "10") * 60; n++) {
        k.beat = n / 60. * 124 / 60;
        kite_picture(&k, n / 60., 1 / 60., packet);
        for (int y = 0; y < KITE_H; y++) {
            for (int x = 0; x < KITE_W; x++) line[x] = pixel(packet, x, y);
            fwrite(line, sizeof(line), 1, stdout);
        }
    }
    return 0;
}
