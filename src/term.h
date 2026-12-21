// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The prompt: text over the world, 50 x 12 characters of 8 x 8 pixels, and the
// line that is being typed. Everything here: with plat_lock().

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TERM_W 50
#define TERM_H 12

void term_clear(void);
void term_write(const char* text, size_t len);  // what Python prints
void term_prompt(bool more);                    // ">>> " or "... "
// What Python printed while somebody types (badger.think, a critter): above the
// line being typed, which comes again under it
void term_aside(const char* text, size_t len);
void term_key(int key);                         // edits the line; Enter hands it to repl_run()
bool term_ready(void);                          // a prompt is there
const char* term_line(void);                    // what is typed so far
// The text as things in the world. Cell (col, row) is at the pixels
// (col * 8, row * 8) of the screen, not of the world.
char term_at(int col, int row);                 // ' ' where nothing is
char term_take(int col, int row);               // the same, and it is gone; never from the line being typed
int  term_typed(void);                          // the first row of the line being typed: from there on nothing is taken; TERM_H: none
void term_cursor(int* col, int* row);           // also when it blinks; the row can be above the screen
bool term_up(void);                             // all of it a row up, when the first row is empty and a prompt is there
unsigned term_scrolled(void);                   // how many rows went out at the top until now
const uint8_t* term_bits(char c);               // 8 columns from the left, bit 0 at the top; only for what is printed
// Nothing typed or printed for a while: the text fades, but it is still there for
// term_at() and the snake. The next key brings it back, and so does term_wake()
void term_wake(void);
void term_hush(bool soon);                      // the film: after some seconds, not half a minute
int  term_bright(void);                         // 0 to 16: how much of it is there now
void term_draw(uint16_t* screen);                // NULL: only its time goes on
void term_draw_typed(uint16_t* screen);         // the line being typed once more, over what lies on it
void term_glyph(uint16_t* screen, char c, int x, int y, uint16_t colour);  // cut to the screen
