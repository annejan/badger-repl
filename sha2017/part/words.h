// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The lines that come over the cable. A line ends with \n or \r; what is not one of
// these is thrown away without an answer (an echo of our own answers must not start
// a conversation).
//
//   hello        who are you?
//   sleep        the fossil, as before the show
//   dig X        he scratches above column X, 0 to 295
//   fall X T     he breaks through there, T ms from now
//   land         he is down
//   snek X       she comes in
//   line TEXT    somebody typed this
//   type TEXT    the line so far, at each key; `line` ends it
//   burrow       he is loose; after it `dig X` sends him there
//   card         the test card, for a camera; see tools/card.py
//   beat N       the music; on every fourth the motor goes too
//   keep         the last picture
//   play         all of it, without anybody else
// Numbers can be left out.

#pragma once

#include <stdbool.h>
#include <stddef.h>

#define WORDS_TEXT 37  // characters of a typed line that fit on the screen

typedef enum { W_NONE, W_HELLO, W_SLEEP, W_DIG, W_FALL, W_LAND, W_SNEK, W_LINE, W_BEAT, W_KEEP, W_PLAY, W_TYPE, W_BURROW, W_CARD } word_t;

typedef struct {
    word_t word;
    int    x, t;  // dig, fall, snek: x in 0..295; fall: t in 0..9999 ms; beat: x >= 0; -1: not said
    char   text[WORDS_TEXT + 1];  // only printable ASCII
} event_t;

typedef struct {
    char   line[96];
    size_t length;
    bool   spoilt;  // too long, or with a zero in it: nothing until the next line
} words_t;

// One byte more; true when *e is a new event
bool words_byte(words_t* w, char c, event_t* e);
bool words_line(const char* line, event_t* e);
