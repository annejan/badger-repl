// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The demo. Two threads: the main one calls demo_frame() and demo_sound(), the
// other runs MicroPython (repl.c). demo_frame() holds plat_lock() while the
// world moves; whatever Python calls takes it too.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "grains.h"

#define FPS 60

// Keys are characters, and these
enum { KEY_ENTER = '\n', KEY_BACKSPACE = 8, KEY_TAB = 9, KEY_BREAK = 3, KEY_LEFT = 256, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_FILM };
#define KEY_LET_GO 512  // added to an arrow: it is not held any more. Who does not ask for it never sees it

void demo_init(bool headless);             // headless: every line is done before the next frame
void demo_headless(bool headless);         // so from now on; the badge's test of a scene skips that way
void demo_frame(uint16_t* rgb565);         // 60 times a second; SCREEN_W x SCREEN_H, or NULL: nothing is drawn
void demo_key(int key);                    // from the main thread, between frames
void demo_tilt(bool follow);               // the sand follows how the badge is held, or not any more; with the lock
bool demo_ready(void);                     // the prompt waits for a line
void demo_look(int y);                     // the camera's goal: the world's row at the top of the screen; with the lock
bool demo_film(void);                      // the film types; with the lock
bool demo_hers(void);                      // the snake typed the last line; with the lock
int  demo_camera(void);                    // that row now; with the lock

// A test of one stretch of the film (the badge: /sd/badger/scene.txt; the desktop: --scene). The text:
// "hotel", or a name and FROM TO LOOPS, or FROM TO LOOPS: seconds of the film, and how often (0: until a
// key; 3 when not given). False when it is not understood
bool demo_stretch(const char* text, float* from, float* to, int* loops, const char** name);
