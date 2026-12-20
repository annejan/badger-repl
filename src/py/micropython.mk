# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# Our modules: MicroPython's build reads their names from here
SRC_USERMOD += $(wildcard $(USERMOD_DIR)/mod*.c)
CFLAGS_USERMOD += -I$(USERMOD_DIR) -I$(USERMOD_DIR)/..
