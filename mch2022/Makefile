# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The FPGA's side of the kite: `make test`, `make bitstream`. The app: app/Makefile.
OSS      ?= $(HOME)/.local/opt/oss-cad-suite/bin
B        ?= $(CURDIR)/build
PICTURES ?= 200
SEEDS    ?= 1 2 3 4
V        := fpga/top.v fpga/spi.v fpga/ear.v fpga/store.v fpga/wind.v fpga/table16k.v fpga/lcd.v
HEX      := $(B)/wave.hex $(B)/lcd.hex
MODEL    := model/pixel.c common/kite.c
CFLAGS   ?= -O2 -Wall -Wextra
SHELL    := /bin/bash -o pipefail

.PHONY: all wind lint test test-gates bitstream card pins clean
all: test bitstream

wind: $(B)/wind
$(B)/wind: model/wind.c $(MODEL) model/pixel.h common/kite.h
	mkdir -p $(B)
	$(CC) $(CFLAGS) -o $@ model/wind.c $(MODEL) -lm
$(B)/wave.hex: $(B)/wind
	$(B)/wind --tables $(B)/tables.bin $@
$(B)/lcd.hex: fpga/lcd.hex
	mkdir -p $(B) && cp $< $@

# ---- Simulation: verilator must run where the hex files are
lint: $(HEX)
	cd $(B) && $(OSS)/verilator --lint-only --quiet -Wall --top-module board $(addprefix $(CURDIR)/,sim/board.v sim/cells.v $(V))
$(B)/bench: sim/bench.cpp sim/board.v sim/cells.v $(V) $(MODEL) model/pixel.h common/kite.h $(HEX)
	for f in $(MODEL); do $(CC) $(CFLAGS) -c -o $(B)/$$(basename $$f .c).o $$f || exit 1; done
	$(OSS)/verilator -Wall --cc --exe --build -j 4 -O3 --x-initial unique --top-module board --Mdir $(B)/sim -CFLAGS "-O2 -std=c++17" -o ../bench \
		$(addprefix $(CURDIR)/,sim/board.v sim/cells.v $(V) sim/bench.cpp) $(B)/pixel.o $(B)/kite.o > $(B)/verilator.log || { cat $(B)/verilator.log; exit 1; }
test: lint $(B)/bench
	cd $(B) && ./bench $(PICTURES) --ppm 1 card.ppm --ppm 63 a.ppm --ppm 130 b.ppm

# The same bench on the netlist that yosys made: gates and block RAMs in place of our Verilog
$(B)/gates.v: $(B)/kite.json
	cd $(B) && $(OSS)/yosys -q -p "read_json kite.json; write_verilog -noattr gates.v" && sed -i "/CLOCK_ENABLE(1'h1),/d" gates.v
	python3 tools/only_cells.py $(OSS)/../share/yosys/ice40/cells_sim.v sim/cells.v > $(B)/ice40.v
$(B)/gates: $(B)/gates.v $(B)/bench
	$(OSS)/verilator -Wno-fatal -Wno-lint -Wno-style -Wno-TIMESCALEMOD --no-timing -DNO_ICE40_DEFAULT_ASSIGNMENTS --cc --exe --build -j 4 -O3 --top-module board --Mdir $(B)/gsim -CFLAGS "-O2 -std=c++17 -I$(CURDIR)/sim" -o ../gates \
		$(CURDIR)/sim/board.v $(CURDIR)/sim/cells.v $(B)/ice40.v $(B)/gates.v $(CURDIR)/sim/bench.cpp $(B)/pixel.o $(B)/kite.o > $(B)/gates.log 2>&1 || { tail -40 $(B)/gates.log; exit 1; }
test-gates: $(B)/gates
	cd $(B) && ./gates 20

# ---- The bitstream. Several seeds at the same time; the fastest one wins, and tools/report.py refuses a slow one.
$(B)/kite.json: $(V) $(HEX)
	cd $(B) && $(OSS)/yosys -ql yosys.log -p "read_verilog $(addprefix $(CURDIR)/,$(V)); synth_ice40 -device u -top top -json kite.json; tee -o stat.txt stat"
$(B)/seed%.asc: $(B)/kite.json fpga/mch2022.pcf
	$(OSS)/nextpnr-ice40 -q --up5k --package sg48 --json $< --pcf fpga/mch2022.pcf --freq 30 --timing-allow-fail --seed $* --asc $@ --report $(B)/seed$*.json -l $(B)/seed$*.log
$(B)/kite.bin: $(SEEDS:%=$(B)/seed%.asc) tools/report.py
	best=$$(python3 tools/report.py $(SEEDS:%=$(B)/seed%.json)) && $(OSS)/icepack $(B)/$$best.asc $@ && ls -l $@
bitstream: $(B)/kite.bin
	cp $(B)/kite.bin $(B)/tables.bin app/main/

# ---- For an SD card, without any USB: see README.md. It writes in the build folder only.
card: bitstream
	$(MAKE) -C app build
	rm -rf $(B)/card && mkdir -p $(B)/card/apps/com.annejan.kite
	cp $(B)/kite.bin $(B)/card/kite-fpga.bin
	cp app/build/mch2022/kite.bin $(B)/card/kite-app.bin
	cp app/build/mch2022/kite.bin app/metadata.json $(B)/card/apps/com.annejan.kite/
	find $(B)/card -type f | xargs ls -l

# ---- Our pins against the badge's own file
pins:
	sed 's/-nowarn //; s/#.*//; s/  */ /g; s/ *$$//' $(PCF) | grep -vxFf - <(grep ^set_io fpga/mch2022.pcf) && exit 1 || echo "all our pins are in $(PCF)"
clean:
	rm -rf $(B)
