// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The first badge's part in the demo. One thread calls all of this.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "words.h"

void part_start(void);                // draws nothing: the old picture stays
void part_event(const event_t* e);    // from the cable
void part_wire(uint8_t byte);         // from the Tanmatsu's one wire, see ../../src/line.h: its beat, and what slams there
int  part_answer(uint8_t to[6]);      // after that: bytes for the second wire, back to the Tanmatsu, or 0
void part_touch(void);                // a finger: it plays its part alone. While somebody leads: only a light
bool part_pad(int go);                // the four with an arrow, as in burrow.h, as long as they are held; 0: none. false: not now
void part_tick(unsigned ms);          // often, at least every 20 ms; ms counts up from the start
bool part_resting(void);              // a picture stands and nothing more comes of itself
const char* part_scene(void);         // for the simulator
const char* part_alone(void);         // the last line it told itself, or ""
