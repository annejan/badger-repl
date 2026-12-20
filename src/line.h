// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The Tanmatsu conducts the other badges over one wire: 115200 baud, 8N1, from the
// middle row of CATT. Messages of six bytes: LINE_START, what, three bytes, a CRC-8. Nobody
// has to answer. Here is the side that listens too: mch2022/ uses this same file.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LINE_BAUD  115200
#define LINE_START 0xB5
#define LINE_SIZE  6

enum { LINE_BEAT = 1,   // which of the bar's 16 steps; where in the beat, 0 to 255; beats a minute
       LINE_QUIET,      // no music, but the conductor is there
       LINE_EVENT };    // one of these:
enum { LINE_LAND = 1, LINE_SLAM, LINE_DROP, LINE_FOUND, LINE_BURP };

void line_message(uint8_t to[LINE_SIZE], int what, int a, int b, int c);

// ---- The badge that listens
typedef struct {
    uint8_t  got[LINE_SIZE];
    int      n;
    bool     heard, music;
    double   at, beat, bpm;  // at that second it was this beat
    unsigned good, bad;      // messages, and bytes that were none
} line_t;
enum { LINE_ALONE, LINE_REST, LINE_MUSIC };

int line_byte(line_t* l, uint8_t byte, double now);        // an event, or 0
int line_now(const line_t* l, double now, double* beat);  // LINE_MUSIC: beat is 0 up to about 5, 4 is the next bar's first
