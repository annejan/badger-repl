// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ground: a cross-section in which every pixel is a grain. The same code
// on the desktop and on the badge.

#pragma once

#include <stdint.h>

#ifdef OWN_GROUND  // another badge: a ground of its own size, and an FPGA that moves the grains
#include "own_ground.h"
#else
#define SCREEN_W 400
#define SCREEN_H 240
#define WORLD_W  SCREEN_W
#define WORLD_H  (SCREEN_H * 5)  // deep: the camera goes down with the badger
#endif

// Fire burns wood and letters, rises and goes out. Wood (roots, grass) and bone
// (fossils) stay. Letters fall like sand. Neon stays: the hotel. Crystal stays too:
// shades 0 to 7 are blue, 8 to 15 pink
enum { G_AIR, G_DIRT, G_SAND, G_WATER, G_STONE, G_FIRE, G_WOOD, G_BONE, G_LETTER, G_NEON, G_CRYSTAL, G_KINDS };

void grains_init(void);
void grains_clear(void);
void grains_fill(int kind, int x, int y, int w, int h);  // cut to the world
void grains_blob(int kind, int x, int y, int r);
void grains_put(int kind, int shade, int x, int y);  // one grain in a shade of our choice, 0 to 15
void grains_light(int light, int x, int y);          // the cave's air: 0 dark to 7, whatever falls through it
void grains_hotel(void);            // Hacker Hotel on the first screen, on the ground below that
void grains_let_go(void);           // all neon is letters now, and falls
int  grains_at(int x, int y);       // outside: G_STONE
const uint8_t* grains_row(int y);   // a whole row of the world to read: the kind is in the low half of each byte
void grains_gravity(int g);         // 1 down, 0 none, -1 up
int  grains_gravity_now(void);
void grains_lean(int l);              // the badge is tilted: -8 all to the left, 0 level, 8 all to the right
void grains_step(int top);          // one step of the rows on the screen and some around it
const uint16_t* grains_look(int y);  // the colours of those, all 256
int  grains_table(int y);            // which set of colours a row has
void grains_draw(uint16_t* rgb565, int top);  // SCREEN_W x SCREEN_H from that row; starts at a multiple of 4 bytes
