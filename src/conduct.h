// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the Tanmatsu tells the other badges. See line.h.

#pragma once

#include <stdint.h>

#include "line.h"

#define CONDUCT_MOST (5 * LINE_SIZE)
int conduct(uint8_t to[CONDUCT_MOST]);  // once a frame, on the main thread, no lock held: so many bytes to send
