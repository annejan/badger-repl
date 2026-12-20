// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the ESP32 tells the FPGA, and what that answers. Each transaction begins with one
// of these bytes; then as many runs as there are.
#pragma once

#include <stdint.h>

#define FPGA_ID 0xB2
enum {
    TO_READ,     // nothing: for the answer
    TO_GRAINS,   // x (2 bytes, the high one first), row of the ring, n (0: 256), n grains to the right
    TO_OVERLAY,  // x (2), y / 4, n, n words of 4 pixels, going down; the first pixel is the highest 4 bits
    TO_COLOURS,  // address (2), n, n words: see below
    TO_SHAPE,    // SHAPE bytes: where in the window the badger is, 1 bit for each grain, placed as
                 // the window is; the left one is the highest bit. What is there does not move
    TO_REGISTERS,// REGISTERS bytes: from now on this is the picture. The FPGA is hungry until it comes
    TO_MOUTH     // 6 bytes: they go out on the wire back to the Tanmatsu
};
// The ring: the world's row y is at row y & 255. 256 rows from `base` on are there, the
// screen's 240 and 8 above and below it.
// A grain: its kind in the low half, its shade in the high half. See ../../src/grains.h.
#define AT_LOOK    0       // + set (0 to 7) * 256 + kind * 16 + shade: RGB565
#define AT_ROWS    2048    // + row of the ring: light of that row (0 to 31) * 8 + its set. Light 0: there all is dark but for the lamps
#define AT_PALETTE 2304    // + 1 to 15: the overlay's colours; 0 is nothing there

enum {
    R_TOP,               // the ring's row at the top of the screen
    R_BASE,              // even: where the 256 rows begin
    R_PASSES,            // so often for each picture all grains may move one pixel
    R_FLAGS,             // 1, 2: where they fall: 0 down, 1 up, 2 right, 3 left
    R_WINDOW_X,          // 2 bytes, even: the 64 x 64 grains that can be read
    R_WINDOW_Y = 6,      // even
    R_LED,               // red, green, blue
    R_LAMP = 10,         // two lamps of 10 bytes: x (2), y (2), how strong (3), x * x + y * y (3); all signed
    REGISTERS = 30
};
#define LAMP_SIZE 10
// A lamp gives (strong - distance * distance) / 64, if that is more than 0; 255 is full light.
// No corner of the screen may be further than 700 pixels from it: the FPGA has 20 bits

// The answer: the id, how many bytes the wire told modulo 256, the last 16 of them, and the
// window: 2 grains in a byte, only their kinds, the left one high; from the left and the top
// of the 64 x 64 places in the memory: the window's x and y are taken modulo 64
#define WINDOW      64
#define SHAPE       (WINDOW * WINDOW / 8)
#define HEARD       16
#define ANSWER      (2 + HEARD + WINDOW * WINDOW / 2)
