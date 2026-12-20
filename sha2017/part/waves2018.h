// SPDX-FileCopyrightText: 2017-2018 the SHA2017 badge firmware's authors (badge.team)
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer (the form)
// SPDX-License-Identifier: Apache-2.0
//
// The waveforms of the badge's first firmware, number for number:
// github.com/SHA2017-badge/Firmware, components/badge/badge_eink_lut.c (e9c4b2a).
// Changed: the type, the names, and one line each.

#pragma once

#include "wave.h"

// White, black, white and black again before the picture stands: 78 frames
static const wave_t WAVE_FULL[] = {{23, 0x02}, {4, 0x01}, {11, 0x11}, {4, 0x12}, {6, 0x22}, {5, 0x66}, {4, 0x69}, {5, 0x59}, {1, 0x58}, {14, 0x99}, {1, 0x88}, {0, 0}};
// No flash: 19 frames
static const wave_t WAVE_NORMAL[] = {{3, 0x10}, {5, 0x18}, {1, 0x08}, {8, 0x18}, {2, 0x08}, {0, 0}};
// 10 frames; two of these make a full black
static const wave_t WAVE_FASTER[] = {{1, 0x10}, {8, 0x18}, {1, 0x08}, {0, 0}};
// 7 frames; four of these make a full black. Once: a pencil
static const wave_t WAVE_FASTEST[] = {{1, 0x10}, {5, 0x18}, {1, 0x08}, {0, 0}};
