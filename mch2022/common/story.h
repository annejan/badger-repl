// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What happens on this badge: the camp at night, and what lies under it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "send.h"

void story_init(void);              // the ground: takes a while
void story_start(void);             // again from the start; then send_all()
enum { HEARD_LAND = 1, HEARD_SLAM, HEARD_DROP, HEARD_FOUND, HEARD_BURP, HEARD_TURN = 32 };  // as in ../../src/line.h
int  story_state(void);              // LINE_WAITS, LINE_PLAYS or LINE_DONE, of its turn
void story_event(int event);        // the Tanmatsu says that this happened there
int  story_song(void);              // 0 to 3: what music it wants now, when nobody conducts
void story_conductor(bool there);   // whether there is one: then it is the conductor who says when
void story_key(void);               // somebody presses a button: he goes; later: more treasure
// One picture. beat: 0 up to 4 and a little, where the music is in its bar; below 0: no music
bool story_step(double beat, picture_t* p, uint8_t strip[15]);  // strip: red, green, blue of the five lights. False: it is over
