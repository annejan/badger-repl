// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// MicroPython in a thread of its own, one line at a time.

#pragma once

#include <stdbool.h>

void repl_start(void);
void repl_run(const char* source);  // with the lock; only when not busy
bool repl_busy(void);
void repl_interrupt(void);          // Ctrl-C
void repl_reset(void);              // a new Python; everything that was made is gone
void repl_pending(void);            // in a loop of C that waits: throws at Ctrl-C
void repl_vm_hook(void);
bool repl_owes(void);               // the world asked badger.think or a critter, and waits for it; without the lock

// For badger.think and the critters, from Python's thread
bool repl_thinks(void);             // one of them runs now
void repl_think(void);              // one starts: the clock for "too long"
// It raised, or ran too long: print it. exc is an mp_obj_t
void repl_fumble(void* exc, const char* who);

// What the snake ate does not work any more, until the snake is gone. With the lock
void repl_break(const char* word);  // a word that is no function of ours: nothing happens
bool repl_whole(const char* word);  // a function of ours that still works
void repl_heal(void);
const char* repl_missed(void);      // the one that somebody asked for in vain, or the last one eaten; NULL: none
void repl_mend(const char* word);   // this one works again
// At the start of each function that Python can call, without the lock:
// raises NameError when the snake ate that word
void repl_guard(const char* word);
