// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The speaker, and the headphones: they are on the same converter. On the second core.
#pragma once
#include "esp_err.h"

esp_err_t speaker_start(void);
void      speaker_stop(void);
void      speaker_louder(int by);  // in percent; it starts at 40
void      speaker_report(void);    // how hard it works, on the console
