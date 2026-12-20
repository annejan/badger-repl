# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The module "world": MicroPython's build reads its names from here
SRC_USERMOD += $(USERMOD_DIR)/modworld.c
CFLAGS_USERMOD += -I$(USERMOD_DIR) -I$(USERMOD_DIR)/..
