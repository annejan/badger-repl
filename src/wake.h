// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The ten years wake up when the badger digs past them: each badge does once
// what it was famous for, and its light falls on the earth. And once a film the
// door of Hacker Hotel 2020 falls shut. All with plat_lock().

#pragma once

#include <stdbool.h>
#include <stdint.h>

void wake_reset(void);                         // all sleep, the light is on
void wake_step(int camera);                    // after the badger
bool wake_dark(void);                          // the door is shut: nothing moves, wake_night() is the picture
void wake_draw(uint16_t* screen, int camera);  // right after the ground, under the two
void wake_after(uint16_t* screen, int camera); // after all the others
void wake_night(uint16_t* screen);             // instead of all the others
