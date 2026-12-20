# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The PC side: make, make test, make video. The badge side is idf.py, see README.md

CFLAGS := -O2 -g -Wall -Wextra -Ipart -I../src -DOWN_GROUND
PART   := part/part.c part/pen.c part/wave.c part/words.c part/flow.c part/burrow.c ../src/badger.c ../src/grains.c ../src/line.c
HEADS  := $(wildcard part/*.h ../src/*.h) part/art.h

sim/sim: sim/sim.c $(PART) $(HEADS)
	$(CC) $(CFLAGS) -o $@ sim/sim.c $(PART) -lm

part/art.h: art/strokes.txt tools/strokes.py
	python3 tools/strokes.py art/strokes.txt part/art.h part/drawings.h

# With the sanitizers: hostile lines, the waves, the whole story in a hurry
sim/test: sim/test.c $(PART) $(HEADS)
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ sim/test.c $(PART) -lm
sim/sim-asan: sim/sim.c $(PART) $(HEADS)
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ sim/sim.c $(PART) -lm
# main/'s own drivers with chips that only know their datasheets
sim/drivers: sim/drivers.c main/ink.c main/lamps.c main/touch.c main/badge.h sim/fake/esp.h $(PART) $(HEADS)
	$(CC) $(CFLAGS) -Imain -Isim/fake -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ sim/drivers.c main/ink.c main/lamps.c main/touch.c $(PART) -lm

# The badge: builds only, nothing here flashes. ESP-IDF v6.0.2 with its esp32 tools
IDF_PATH       ?= $(HOME)/Projects/tanmatsu-template/esp-idf
IDF_TOOLS_PATH ?= $(HOME)/.espressif/tools
badge: part/art.h
	bash -c 'export IDF_PATH="$(IDF_PATH)" IDF_TOOLS_PATH="$(IDF_TOOLS_PATH)"; . "$$IDF_PATH/export.sh" > /dev/null && idf.py build'

.PHONY: badge test video clean
test: sim/test sim/sim-asan sim/drivers
	sim/test
	sim/drivers
	sim/sim-asan --quiet --ledger
	sim/sim-asan --script sim/burrow.txt --quiet --ledger
	sim/sim-asan --script sim/type.txt --quiet --ledger

video: sim/sim
	tools/video.sh sha2017.mp4
	tools/video.sh burrow.mp4 --script sim/burrow.txt

clean:
	rm -f sim/sim sim/drivers sim/test sim/sim-asan
