// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The end: what was on our screen is on his television, and around it sits
// badge.team's logo, alive. Then the credits, which she eats. While it is on, the
// world and its third dimension stand still.

#pragma once

#include <stdbool.h>
#include <stdint.h>

void finale_init(void);  // once

// All with plat_lock()
void finale_reset(void);                 // gone, at once; the music is somebody else's
void finale_start(void);
void finale_stop(void);                  // at once too, and the music is as it was
void finale_last(void);                  // after it comes the film, not the world: his television goes dark
bool finale_on(void);
bool finale_waits(void);                 // for finale_take(): the picture of the world
void finale_take(const uint16_t* screen);  // NULL: black
void finale_step(void);                  // 60 times a second while it is on and waits for nothing
void finale_draw(uint16_t* screen);
