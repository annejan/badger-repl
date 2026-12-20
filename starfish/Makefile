# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The starfish's app, with the firmware's own build files (its apps/README.md). Nothing is
# written there. `make`: the app; `make sim`: on the PC; `make test`: in its RISC-V emulator
FIRMWARE ?= $(HOME)/Projects/Patrick/badgeteam-firmware
B        ?= $(CURDIR)/build
PREFIX   ?= riscv64-elf
CFLAGS   := -march=rv32imac -mabi=ilp32 -Os -g -ffreestanding -fno-builtin -nostdlib -ffunction-sections -fdata-sections \
            -msmall-data-limit=0 -Wall -Wextra -I$(FIRMWARE)/apps

$(B)/badger.hhapp: badger.c $(FIRMWARE)/apps/hhapp.h
	mkdir -p $(B)
	$(PREFIX)-gcc $(CFLAGS) -o $(B)/badger.elf badger.c $(FIRMWARE)/apps/sdk.c -T $(FIRMWARE)/apps/app.ld -Wl,--gc-sections -Wl,--no-relax -Wl,--no-warn-rwx-segments -nostartfiles
	$(PREFIX)-objcopy -O binary -j .image $(B)/badger.elf $@
sim: $(B)/sim
$(B)/sim: sim.c badger.c
	mkdir -p $(B)
	$(CC) -O2 -Wall -Wno-unused-function -I$(FIRMWARE)/tools/app_test -I$(FIRMWARE)/apps -I$(FIRMWARE) -o $@ sim.c $(FIRMWARE)/layout.c
test: $(B)/badger.hhapp
	cp -r $(FIRMWARE)/tools/emu $(B)/ 2>/dev/null; test -x $(B)/emu/build/hh27-emu
	python3 $(FIRMWARE)/tools/app_test/emu_smoke.py $(B)/emu/build/hh27-emu $<
	python3 wire_test.py $(FIRMWARE) $<
clean:
	rm -rf $(B)
.PHONY: sim test clean
