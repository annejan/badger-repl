# The MCH2022 badge: the kite in golden wind

The badge has a drawing of the badger and the snek with a kite. Here the sky between
them comes alive: the curls of the engraving are wind. The FPGA computes every
pixel while it is sent, without a picture memory.

- `model/wind.c`: the model on the PC. `pixel()` uses integers only and is what the
  FPGA must do: one table of 128 x 128 bytes holds the turn of the spirals, so
  turning all curls is one addition. `esp32()` is what the ESP32 sends for each picture.

      gcc -O2 -o /tmp/wind model/wind.c -lm
      /tmp/wind 10 | ffplay -f rawvideo -pixel_format rgb565le -video_size 320x240 -framerate 60 -

**State, 2026-12-20:** only the model exists. Not yet: Verilog, a bitstream, the app.
The tools for that (oss-cad-suite, about 690 MB) are not installed: the human decides.
How to go on: `ref/scout/MCH2022-SCOUT.md` (not in git).

**Trap:** this badge and the Tanmatsu have the same USB id, 16d0:0f9a. Unplug the
Tanmatsu before you use the MCH2022 tools, or they may write to the wrong badge.
