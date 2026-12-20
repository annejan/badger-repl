// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// What the ESP32 sends to the FPGA for each picture. The badge, the model and
// the test bench all use this same code.
#pragma once
#include <stdint.h>
#define KITE_W       320
#define KITE_H       240
#define KITE_REGS    (KITE_W * 4)  // the columns come first: 4 bytes each
#define KITE_PACKET  (KITE_REGS + 36)
#define KITE_COMMAND 0x01  // then a packet; the FPGA shows it from its next picture on
#define KITE_TABLE   0x02  // then 2 bytes address, high one first, and data: 0x0000 the wind, 0x4000 the kite
#define KITE_ID      0x6b  // the FPGA answers this, all the time

typedef struct {
    double  gone;        // how far the wind has blown
    uint8_t light[5];    // 0 to 255: left, top, low right, low left, middle
    double  beat;        // give this before each picture: the beats since the start
    double  gust;        // 0 to 1, when something falls: it dies down by itself
} kite_t;

#define KITE_QUIET 1.99      // a beat to stay on when there is no music
// t: seconds since the start, dt: since the last picture
void kite_picture(kite_t* k, double t, double dt, uint8_t packet[KITE_PACKET]);
