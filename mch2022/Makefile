# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The FPGA's side: `make test`, `make bitstream`. The app: app/Makefile.
OSS      ?= $(HOME)/.local/opt/oss-cad-suite/bin
B        ?= $(CURDIR)/build
SEEDS    := $(or $(SEEDS),1 2 3 4)
V        := fpga/top.v fpga/spi.v fpga/ear.v fpga/mouth.v fpga/ground.v fpga/rule.v fpga/lcd.v fpga/led.v
CFLAGS   ?= -O2 -Wall -Wextra
SHELL    := /bin/bash -o pipefail
OURS     := model/film.c model/fpga.c common/story.c common/send.c common/noise.c ../src/grains.c ../src/badger.c ../src/line.c ../src/sound.c ../src/song.c
# story.c has the beat that all follow; the synthesizer's own has another name here
MUSIC    := -Dsound_beat=music_beat -Dsound_step=music_step -Dsound_bar=music_bar
# Where in the film the test looks, and how many pictures it compares there
PLACES   ?= 0 255 700 1000 1400 2000 2350 3290 3440 3600
PICTURES ?= 20

.PHONY: all film lint test test-gates bitstream card pins clean
all: test bitstream

film: $(B)/film
$(B)/film: $(OURS) ../src/history.c $(wildcard common/*.h model/*.h ../src/*.h)
	mkdir -p $(B)
	$(CC) $(CFLAGS) $(MUSIC) -c -o $(B)/sound.o ../src/sound.c
	$(CC) $(CFLAGS) -DOWN_GROUND -Icommon -I../src -I../micropython -o $@ $(filter-out ../src/sound.c,$(OURS)) $(B)/sound.o -lm
$(B)/wire.bin: $(B)/film
	$(B)/film 5000 --wire $@
$(B)/lcd.hex: fpga/lcd.hex
	mkdir -p $(B) && cp $< $@

# ---- Simulation: verilator must run where the hex file is
lint: $(B)/lcd.hex
	cd $(B) && $(OSS)/verilator --lint-only --quiet -Wall --top-module board $(addprefix $(CURDIR)/,sim/board.v sim/cells.v $(V))
$(B)/fpga.o: model/fpga.c model/fpga.h common/fpga_wire.h
	mkdir -p $(B) && $(CC) $(CFLAGS) -c -o $@ $<
$(B)/bench: sim/bench.cpp sim/board.v sim/cells.v $(V) $(B)/fpga.o $(B)/lcd.hex
	$(OSS)/verilator -Wall --cc --exe --build -j 4 -O3 --x-initial unique --top-module board --Mdir $(B)/sim -CFLAGS "-O2 -std=c++17" -o ../bench \
		$(addprefix $(CURDIR)/,sim/board.v sim/cells.v $(V) sim/bench.cpp) $(B)/fpga.o > $(B)/verilator.log || { cat $(B)/verilator.log; exit 1; }
test: lint $(B)/mouth.ok
	$(MAKE) -j 8 $(PLACES:%=$(B)/place%.ok)
$(B)/mouth.ok: sim/mouth.v fpga/mouth.v fpga/ear.v
	mkdir -p $(B) && $(OSS)/iverilog -g2012 -o $(B)/mouth $^ && $(OSS)/vvp $(B)/mouth
	touch $@
$(B)/place%.ok: $(B)/bench $(B)/wire.bin
	cd $(B) && ./bench wire.bin $* $(PICTURES) --ppm 10 place$*.ppm && touch $@

# The same bench on the netlist that yosys made: gates and block RAMs in place of our Verilog
$(B)/gates.v: $(B)/ground.json
	cd $(B) && $(OSS)/yosys -q -p "read_json ground.json; write_verilog -noattr gates.v" && sed -i "/CLOCK_ENABLE(1'h1),/d" gates.v
	python3 tools/only_cells.py $(OSS)/../share/yosys/ice40/cells_sim.v sim/cells.v > $(B)/ice40.v
$(B)/gates: $(B)/gates.v $(B)/bench
	$(OSS)/verilator -Wno-fatal -Wno-lint -Wno-style -Wno-TIMESCALEMOD --no-timing -DNO_ICE40_DEFAULT_ASSIGNMENTS --cc --exe --build -j 4 -O3 --top-module board --Mdir $(B)/gsim -CFLAGS "-O2 -std=c++17 -I$(CURDIR)/sim" -o ../gates \
		$(CURDIR)/sim/board.v $(CURDIR)/sim/cells.v $(B)/ice40.v $(B)/gates.v $(CURDIR)/sim/bench.cpp $(B)/fpga.o > $(B)/gates.log 2>&1 || { tail -40 $(B)/gates.log; exit 1; }
test-gates: $(B)/gates $(B)/wire.bin
	cd $(B) && ./gates wire.bin 700 4

# ---- The bitstream. Several seeds at the same time; the fastest one wins, and tools/report.py refuses a slow one.
$(B)/ground.json: $(V) $(B)/lcd.hex
	cd $(B) && $(OSS)/yosys -ql yosys.log -p "read_verilog $(addprefix $(CURDIR)/,$(V)); synth_ice40 -device u -top top -json ground.json; tee -o stat.txt stat"
$(B)/seed%.asc: $(B)/ground.json fpga/mch2022.pcf
	$(OSS)/nextpnr-ice40 -q --up5k --package sg48 --json $< --pcf fpga/mch2022.pcf --freq 30 --timing-allow-fail --seed $* --asc $@ --report $(B)/seed$*.json -l $(B)/seed$*.log
$(B)/ground.bin: $(SEEDS:%=$(B)/seed%.asc) tools/report.py
	best=$$(python3 tools/report.py $(SEEDS:%=$(B)/seed%.json)) && $(OSS)/icepack $(B)/$$best.asc $@ && ls -l $@
bitstream: $(B)/ground.bin
	cp $(B)/ground.bin app/main/

# ---- For an SD card, without any USB: see README.md. It writes in the build folder only.
card: bitstream
	$(MAKE) -C app build
	rm -rf $(B)/card && mkdir -p $(B)/card/apps/com.annejan.badger
	cp $(B)/ground.bin $(B)/card/badger-fpga.bin
	cp app/build/mch2022/badger.bin $(B)/card/badger-app.bin
	cp app/build/mch2022/badger.bin app/metadata.json $(B)/card/apps/com.annejan.badger/
	find $(B)/card -type f | xargs ls -l

# ---- Our pins against the badge's own file
pins:
	sed 's/-nowarn //; s/#.*//; s/  */ /g; s/ *$$//' $(PCF) | grep -vxFf - <(grep ^set_io fpga/mch2022.pcf) && exit 1 || echo "all our pins are in $(PCF)"
clean:
	rm -rf $(B)
