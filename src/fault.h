// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Errors as physics: what goes wrong at the prompt does something in the world
// (repl.c). Not in the film. All with the lock.

#pragma once

#include <stddef.h>
#include <stdint.h>

void fault_reset(void);
void fault_hole(void);                             // 1/0: a black hole eats grains for a while
void fault_pit(void);                              // too deep: a pit, each level narrower, deeper each time
void fault_startle(void);                          // Ctrl-C: he jumps
void fault_letters(const char* text, size_t len);  // the rest: the traceback's last line falls down
void fault_step(void);                             // after the grains
void fault_draw(uint16_t* screen, int camera);
