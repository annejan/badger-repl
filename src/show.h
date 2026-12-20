// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Things for a visitor at the table: a name in neon, and fireworks that come
// down as grains. All with the lock.

#pragma once

#include <stdint.h>

#define SIGN_MOST 24  // letters

void show_init(void);
void show_sign(const char* text);  // goes on letter by letter, buzzes, and falls down after a while; "" lets it fall now
void show_fireworks(int rockets);
void show_reset(void);
void show_step(void);
void show_draw(uint16_t* screen, int top);
