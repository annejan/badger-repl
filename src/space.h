// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The third dimension: into the badger's television, over the grid, up through
// the ten years, and around the hotel. While it is on, the flat world stands still.

#pragma once

#include <stdbool.h>
#include <stdint.h>

void space_init(void);  // once

// All with plat_lock()
void space_reset(void);                          // flat, at once
void space_go(bool deep);                        // into the television, or out of it again
int  space_dimensions(void);                     // 2 or 3
bool space_rests(void);                          // the flight is over, and before it goes back
bool space_on(void);                             // the picture is ours; a bit longer than there are three
void space_step(void);                           // 60 times a second while it is on
void space_draw(uint16_t* screen, int camera);   // without the text; camera: where the flat world stands
