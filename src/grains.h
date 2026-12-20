// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ground: a cross-section in which every pixel is a grain. The same code
// on the desktop and on the badge.

#pragma once

#include <stdint.h>

#define WORLD_W 400
#define WORLD_H 240

enum { G_AIR, G_DIRT, G_SAND, G_WATER, G_STONE, G_KINDS };

void grains_clear(void);
void grains_fill(int kind, int x, int y, int w, int h);  // cut to the world
void grains_blob(int kind, int x, int y, int r);
int  grains_at(int x, int y);       // outside: G_STONE
void grains_gravity(int g);         // 1 down, 0 none, -1 up
void grains_step(void);             // one step of all of them
void grains_draw(uint16_t* rgb565);  // WORLD_W x WORLD_H
