// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The size of the ground on this badge, for ../../src/grains.h: what the demo of the
// Tanmatsu has in that file is another size.
#pragma once

#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 240
#define WORLD_W  SCREEN_W
#define WORLD_H  1060
#define GROUND   168      // the first row below the sky
#define LAYERS   4
#define CAVE_TOP WORLD_H  // no last cave here

void ground_changed(int y, int lo, int hi);  // these grains of a row
void body_dot(int x, int y);                      // in the world: here he is, and no grain can go through him
void overlay_dot(int x, int y, uint16_t colour);  // on the screen, in front of the ground
