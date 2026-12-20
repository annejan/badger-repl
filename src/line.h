// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The Tanmatsu conducts the other badges over one wire: 115200 baud, 8N1, from the
// middle row of CATT. Messages of six bytes: LINE_START, what, three bytes, a CRC-8. Nobody
// has to answer. On a second wire, one for all, a badge answers only when it is asked: so two
// never talk at once. Here is the side that listens too: mch2022/ and sha2017/ use this same file.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LINE_BAUD  115200
#define LINE_START 0xB5
#define LINE_SIZE  6

enum { LINE_BEAT = 1,   // which of the bar's 16 steps; where in the beat, 0 to 255; beats a minute
       LINE_QUIET,      // no music, but the conductor is there
       LINE_EVENT,      // one of these:
       LINE_TURN,       // whose the story is, and from bit 4 who is asked; a number, other for each turn; a bit for each badge that answers
       LINE_ANSWER };   // who, and from bit 4 its state; the kind of what happened last, and from bit 4 a count of those; a value
enum { LINE_LAND = 1, LINE_SLAM, LINE_DROP, LINE_FOUND, LINE_BURP };
enum { LINE_ALL, LINE_TANMATSU, LINE_MCH2022, LINE_SHA2017, LINE_STAR };
#define LINE_TURN_OF 32  // line_byte() gives a turn as an event: this, and whose it is
#define LINE_ANSWERED 64
enum { LINE_WAITS, LINE_PLAYS, LINE_DONE };  // a badge's state. DONE: its turn is over
enum { LINE_TOUCHED = 1, LINE_FRIEND };      // what happens there: a button or a finger; another star said hello, and the value is its colour

void line_message(uint8_t to[LINE_SIZE], int what, int a, int b, int c);

// ---- The badge that listens
typedef struct {
    uint8_t  got[LINE_SIZE];
    int      n;
    bool     heard, music;
    double   at, beat, bpm;  // at that second it was this beat
    unsigned good, bad;      // messages, and bytes that were none
    uint8_t  turn, number, known, asked;  // as told last
    bool     turned;
    uint8_t  state, kind, count, value;   // of this badge, for line_reply()
} line_t;
enum { LINE_ALONE, LINE_REST, LINE_MUSIC };

int line_byte(line_t* l, uint8_t byte, double now);        // an event, or 0
void line_report(line_t* l, int kind, int value);          // something happened here
int  line_reply(line_t* l, int me, uint8_t to[LINE_SIZE]);  // after line_byte(): was this badge asked? LINE_SIZE bytes for the second wire, or 0
int line_now(const line_t* l, double now, double* beat);  // LINE_MUSIC: beat is 0 up to about 5, 4 is the next bar's first
