// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Between the world, as the ESP32 knows it, and the FPGA: only what changed goes there,
// and what moves there comes back for the place around the badger.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fpga_wire.h"

#define SEND_MOST 4092  // bytes in a transaction

void send_init(void (*out)(const uint8_t* bytes, size_t n));  // after grains_init()
void send_all(int camera);                                    // the whole screen again: 120 KB
void send_window(const uint8_t* answer);                      // all ANSWER bytes of the FPGA, after the last picture
void send_light(int y, int light);                            // of a row of the world, 0 to 31; before send_picture()
void send_fade(int l);  // of the overlay: 0 is black, 32 all of it

typedef struct {
    int     camera, passes, way;  // way: where the grains fall, see R_FLAGS
    int     window_x, window_y;   // the middle of it, in the world
    uint8_t led[3];
    struct {
        int x, y, strong;         // in the world; strong: 64 is the weakest light there is
    } lamp[2];
} picture_t;
void send_picture(const picture_t* p);
