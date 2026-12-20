# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# Makes desktop/micropython_embed/ from the submodule and src/py
MICROPYTHON_TOP = ../micropython
USER_C_MODULES = ../src
CFLAGS += -I../src/py
include $(MICROPYTHON_TOP)/ports/embed/embed.mk
