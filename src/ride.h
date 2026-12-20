// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> world.ride(): the flight of space.c as a game. The arrows steer the board, her
// tongue catches the letters that fell off a keyboard, and they spell things. What is in
// the way costs letters, and that is all: it always ends at the hotel.

#pragma once

#include <stdbool.h>
#include <stdint.h>

// All with plat_lock()
bool        ride_key(int key);     // an arrow during a ride: true, and nobody else gets it
const char* ride_line(void);       // a ride is over: this must be typed at the prompt, once. Or NULL
void        ride_typed(void);      // it is, or somebody else types
int         ride_score(void);
int         ride_best(void);       // since the badge is on; only what was earned
const char* ride_cheat(int score); // somebody typed a score: what the two think of that

// For space.c
typedef struct {
    float x, y, ahead;        // where they are, as for space_spot()
    float size, tilt, duck;   // how they are drawn
    float look_x, look_y;     // the camera goes along, a bit
    float lean, pace;         // into the curve; and forward, in a frame
} ride_t;
const ride_t* ride_now(void);
void          ride_start(void);
void          ride_stop(void);                              // they left, or it is over
void          ride_scene(int scene);                        // 0: the valley, 1: the tunnel, 2: the hotel
void          ride_step(int scene, float along, float end);  // 60 times a second
void          ride_draw(bool before_us);                    // what is behind the two, or before them
void          ride_signs(int scene, int t);                 // over all of it
