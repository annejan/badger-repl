// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The size of the world for ../../src/badger.c and grains.c, which are the same C as on
// the Tanmatsu: here it is as big as the sheet of paper, and nothing scrolls.
#pragma once

#include <stdint.h>

#define SCREEN_W 296
#define SCREEN_H 128
#define WORLD_W  SCREEN_W
#define WORLD_H  SCREEN_H
#define GROUND   34       // the first row below the sky
#define LAYERS   2
#define CAVE_TOP WORLD_H  // no cave here
#define NO_FIRE           // and no memory for its wind

static inline void ground_changed(int y, int lo, int hi) { (void)y, (void)lo, (void)hi; }  // all of it is looked at each time
static inline void body_dot(int x, int y) { (void)x, (void)y; }
void overlay_dot(int x, int y, uint16_t colour);  // in front of the ground
