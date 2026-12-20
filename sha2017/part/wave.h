// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the panel does to a pixel, frame by frame. The panel has two memories, A
// (0x26, "old") and B (0x24, "new"): their two bits choose one of four rows in a
// table of voltages, 1 is white and 0 is black in both.

#pragma once

#include <stdint.h>

// frames long, and two bits for each row: bits 0-1 for A=0 B=0, 2-3 for A=0 B=1,
// 4-5 for A=1 B=0, 6-7 for A=1 B=1. 0 nothing, 1 to black, 2 to white. A list
// ends with 0 frames; at most 14 entries fit.
typedef struct {
    uint8_t frames, volts;
} wave_t;

#define WAVE_LUT 70

enum {
    WAVE_FIRST = 1,    // what is there is not known: only B counts
    WAVE_PARTIAL = 2,  // leave the pixels alone that stay the same
};

// The 70 bytes for the SSD1675's register 0x32; the frames it takes, or -1 if it
// does not fit
int wave_lut(const wave_t* w, int flags, uint8_t lut[WAVE_LUT]);
// What it leaves in a pixel of each row: frames to black minus frames to white
void wave_charge(const wave_t* w, int flags, int charge[4]);
