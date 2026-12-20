// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Ink that does not wait. A pixel needs some ten frames to turn over, and no trick
// changes that. But the panel is asked for one frame at a time, and here is written down
// how far every pixel is: so each goes its own way, and a new picture can come with
// every frame. What moves is grey in front and leaves a trail.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "plat.h"

// Frames of 20 ms to 63 percent of the way. GUESSES, until somebody photographs the
// test card on a real panel: tools/card.py reads them from that
#define INK_TAU_BLACK 5.0f
#define INK_TAU_WHITE 5.6f

// One frame: to black where A is 0 and B is 1, to white where A is 1 and B is 0
static const wave_t WAVE_FLOW[] = {{1, 0x24}, {0, 0}};

void flow_start(const uint8_t was[INK_BYTES]);  // this stands there now; 0 is black
// The next frame on the way to the sheet (3 is black), in A and B. How many pixels it
// moves; 0: all of it stands. owed: frames to black minus to white that each pixel has
// had; nobody gets further than FLOW_MOST to one side
#define FLOW_MOST 30
int flow_plan(uint8_t a[INK_BYTES], uint8_t b[INK_BYTES], int8_t owed[INK_H][INK_W]);
