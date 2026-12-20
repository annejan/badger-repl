# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# make -C desktop, then ./desktop/badger

CC     ?= cc
CFLAGS ?= -O2 -g -Wall
E      := micropython_embed
INC    := -I. -I../src -I../src/py -I$(E) -I$(E)/port $(shell sdl2-config --cflags)
INC    += -I../micropython
OWN    := main.c $(wildcard ../src/*.c ../src/py/*.c)

badger: $(OWN) $(wildcard ../src/*.h ../src/py/*.h) mp.a
	$(CC) $(CFLAGS) $(INC) -o $@ $(OWN) mp.a $(shell sdl2-config --libs) -lm

# MicroPython's sources with our names in them; main/CMakeLists.txt makes it too
$(E)/made: $(wildcard ../src/py/*) micropython_embed.mk mpconfigport.h
	rm -rf $(E) build-embed
	$(MAKE) -f micropython_embed.mk
	touch $@

mp.a: $(E)/made
	rm -rf obj && mkdir obj
	cd obj && for f in ../$(E)/py/*.c ../$(E)/shared/runtime/*.c; do echo $$f; done | xargs -P 8 -n 8 $(CC) -O2 -I.. -I../../src/py -I../$(E) -I../$(E)/port -c
	rm -f $@ && ar rcs $@ obj/*.o

clean:
	rm -rf badger mp.a obj $(E) build-embed
.PHONY: clean
