// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// All with plat_lock()
void badger_reset(void);                             // there is none
void badger_step(void);                              // 60 times a second, after the grains
void badger_draw(uint16_t* screen, int camera);
bool badger_where(int* x, int* y);                   // his middle, in the world; false: no badger

// On top of his head, between his ears, or on his hat: the first free pixel there,
// in the world, as he is drawn now. dir: where he looks, -1 or 1. False: no badger, or
// he is upside down
bool badger_head(int* x, int* y, int* dir);
// The picture of his television, as it is on our screen now: its middle and how big.
// False: he does not sit next to it, or it is not on the screen
bool badger_screen(float* x, float* y, float* w, float* h);
bool badger_resting(void);                           // he stands still, sits or sleeps

bool badger_cosy(void);                              // he sits with his television, and all of it is there

// What one can tell him. He starts at once and forgets what he was doing.
// px < 0: without end. Without a badger nothing happens
void badger_drop(int x);                             // he falls in from the top
void badger_enter(int x, int y);                     // or in from there
void badger_leap(int dir);                           // off the edge where he stands, far
void badger_walk(int dir, int px);                   // dir: -1 left, 1 right
void badger_dig(int dir, int px);                    // and 0: down
void badger_jump(void);
void badger_stop(void);
void badger_say(const char* text, size_t len);
void badger_hat(bool on);
void badger_hold(int frames);                        // since when he waits, his paws in the earth; 0: he goes on. Each frame, or he stays so
void badger_glance(int to, int frames);              // he stands still: -1 left, 1 right, 0 at us
void badger_dance(int bpm);                          // there is music for him: he gets up and dances, when he has nothing to do; 0: he sits down again
void badger_cheer(void);                             // both paws up. Each frame, as long as it lasts
bool badger_dances(void);
void badger_bonk(int high);                          // something hits him (below 256), or he starts (above)

// A brain from Python, badger.think: he asks it now and then what to do
void badger_minded(bool on);                         // there is one, or no more
bool badger_asks(void);                              // he wants to know it now
bool badger_wonders(void);                           // the same, and now he waits for the answer
bool badger_doing(bool dig, int dir);                // he does that already: walk or dig, -1 left, 1 right, 0 down
void badger_puzzled(void);                           // it went wrong: "?" and a shrug
