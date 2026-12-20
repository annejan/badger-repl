// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once

#include "sound.h"

#define SECTIONS 8  // of eight bars each
typedef struct {
    struct {
        const char* text;
        uint8_t     every;
    } part[TRACKS];
    uint8_t from, to;  // the filters, in percent: at the start, at the end
    bool    crash, rise;
} section_t;
extern const section_t song[3][SECTIONS];
