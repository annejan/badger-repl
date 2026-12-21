// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The last cave, 2017: where the journey ends. A hall in the rock with a dry
// ledge under the shaft, and still water beside it. All with plat_lock().

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef OWN_GROUND
#include "own_ground.h"
#else
#define CAVE_TOP  1052  // from here down the ground has the cave's colours
#endif
#define LEDGE_L   150
#define LEDGE_R   246
#define LEDGE     1168  // its first row of stone
#define POOL_TOP  1174  // the first row of water

#define CAVE_PARTS 27
void cave_make(int part);                       // each takes a while
void cave_step(int camera);                     // sand and water that came down with him go away
void cave_draw(uint16_t* screen, int camera);   // what the water mirrors, drops and glints; after all the others. NULL: its time only
void cave_badge(uint16_t* screen, int camera);  // the badge is awake; right after the ground, under the others
void cave_wake(bool together);                  // both are there: after a moment the badge wakes up
bool cave_whole(void);                          // it is there, and nobody filled it with something else
bool cave_ledge(int x, int y);                  // one stands there on the ledge, and the cave is whole
