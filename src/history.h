// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Ten years of badge.team as layers in the ground, the youngest on top.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef OWN_GROUND
#include "own_ground.h"
#else
#define GROUND 96  // the first row below the sky
#define LAYERS 9
#endif

typedef struct {
    int      year, top;              // and the row where it starts, more or less
    uint32_t dirt[2], speck;         // 0xRRGGBB: dark and light, and the odd grain
    uint32_t stone[2], bone[2];
    uint32_t stain[2];               // what is left of the badges' own colours
} layer_t;

extern const layer_t layers[LAYERS + 1];  // the last one is the end of the world

// The layers of so many years before 2027, with all that is in them. In parts,
// from 0 on, until it says false: each takes a while, with the lock
#define MUSHROOM 248  // the column in the grass where it stands
bool history_fill(int back, int part);
