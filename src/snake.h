// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The snek: badge.team's, in yellow. The characters that were typed are on her
// skin. She lives in the world, so she stays in her tunnel when the camera moves;
// what she eats is on the screen, so then she has to come after it. The badger is
// her friend: when there is nothing to eat she sits on his head.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// All with plat_lock()
void snake_reset(void);                              // there is none, and nothing is eaten
void snake_imported(bool is);                        // "snake" is a name in Python, or not any more; after each line
void snake_step(void);
void snake_draw(uint16_t* screen, int camera);
int  snake_tremble(void);                            // rows that the ground is shaken by, 0 to 2
bool snake_rides(void);                              // she sits on his head
// For Python
void snake_feed(const char* text, size_t len);       // she grows
int  snake_length(void);                             // characters; 0: no snake
void snake_go(int x, int y);                         // she comes to that place of the screen, for some seconds
void snake_burp(void);                               // she gives back a word: repl_missed()
bool snake_prompt(void);                             // she goes to the prompt; true: she is there. Each frame
void snake_peck(void);                               // there she hits a key
void snake_wait(void);                               // and stays to see what comes of it
void snake_friend(void);                             // to the badger's head, at once; without a badger nothing happens
