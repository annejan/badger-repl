// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the part needs of a badge. main/ has the real one, sim/ the one on a PC.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wave.h"

#define INK_W     296
#define INK_H     128
#define INK_BYTES (INK_W * INK_H / 8)
#define LEDS      6

// A pixel in a memory of the panel. It hangs upside down, and its lines are our columns
static inline int ink_byte(int x, int y) { return (INK_W - 1 - x) * (INK_H / 8) + y / 8; }
static inline uint8_t ink_bit(int y) { return (uint8_t)(0x80 >> (y & 7)); }

bool ink_busy(void);
// Both memories and a wave. Returns at once; only when not ink_busy()
void ink_update(const uint8_t a[INK_BYTES], const uint8_t b[INK_BYTES], const wave_t* w, int flags);
void ink_rest(void);  // its voltages off; the next update switches them on

void* plat_alloc(size_t size);  // big and zeroed, for ever

void leds_set(const uint8_t rgbw[LEDS][4]);
void motor_set(bool on);
void say(const char* line);  // to the other side of the cable
