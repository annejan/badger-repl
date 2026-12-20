// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> snake.play(): the arrow keys steer her, through the ground as it is now, on
// the screen as it is now. She goes from cell to cell, 25 by 15 of them, and only
// turns at their borders: so she comes straight at a line of code, and always on
// the beat. But she walks as smoothly as ever: each turn is a bend, and in a
// straight piece she winds a little. Two rows of the prompt are one row of cells.
// All with plat_lock(), but for play_on().

#pragma once

#include <stdbool.h>
#include <stdint.h>

void play_init(void);                         // once
void play_reset(void);                        // there is no game, and none has been
bool play_bare(void);                         // there is nothing on the screen to dig in
void play_start(void);
void play_quit(void);                         // Ctrl-C: the snake is the old one again
int  play_score(void);                        // of this game, or the last one
int  play_best(void);                         // since the badge was switched on
bool play_on(void);                           // from either thread; Python waits as long as it is true
bool play_still(void);                        // the camera stands where it is
bool play_key(int key);                       // true: it was for the game
void play_step(int camera);                   // after the badger and the snake
void play_draw(uint16_t* screen, int camera);  // after the text and the snake
