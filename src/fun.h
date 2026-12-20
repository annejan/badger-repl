// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The gags around the two: the text that falls into his hole, the silence, the
// word that he misses, the mushroom. All with plat_lock().

#pragma once

#include <stdbool.h>
#include <stddef.h>

void fun_reset(void);
void fun_step(int camera);                     // after the badger and the snake
void fun_named(void);                          // Python printed him once more
void fun_mute(const char* text, size_t len);   // he wants to say this, but she ate the word
// For the film: the gag is over, or it does not come
bool fun_noticed(void);                        // the mushroom
bool fun_waited(void);                         // the silence
bool fun_spoke(void);                          // he got his word back, and said it
