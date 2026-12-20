// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badger goes round: from the Tanmatsu into the other badges, one after the other, and home
// again. Nobody says which are there: who answers on the wire is, and who is pulled out is not.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "line.h"

// With plat_lock()
bool round_there(int who);    // LINE_MCH2022 and so on: it answered a moment ago
int  round_visit(int who);    // to this one too; LINE_ALL: to all that are there. How many that are. Without a badger: 0
bool round_back(void);        // he is home
void round_reset(void);       // the film begins: nobody is anywhere
void round_byte(uint8_t in);  // what the others answer
void round_step(void);        // 60 times a second while the world moves
int  round_tell(uint8_t to[LINE_SIZE]);  // once a frame: bytes to send, or 0
