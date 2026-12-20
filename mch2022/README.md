# The MCH2022 badge: the kite in golden wind

The badge has a drawing of the badger and the snek with a kite. Here the sky between
them comes alive: the curls of the engraving are wind. The FPGA computes every
pixel while it is sent, without a picture memory, 70 times a second with the panel.
The ESP32 sends 1317 bytes for each picture: the wind, the line, the tail and the beat.

**State, 2026-12-20: it works on a real badge**, one with its factory firmware 1.0 (ESP-IDF 4.4.1).
The test card was right the first time, then the app: 79 pictures a second sent, 1.13 ms each,
0 without an answer after the first seconds. Its old bootloader starts our app of ESP-IDF 6.0.2.
HOME goes back to the launcher. The sky is purple to the eye; a photo makes it blue. The human asked
for a darker one, to match the board: done the same day in `common/kite.c`.

**It listens to the Tanmatsu.** One wire from the middle row of the Tanmatsu's CATT, through 1 kilohm,
to any signal pin of the PMOD here (the upper four rows), and ground to ground (the fifth row; the sixth
is 3.3 V: not that one). Then the beat and the gusts are the demo's. Without the Tanmatsu it keeps its
own beat. `fpga/ear.v` hears the bytes, the app asks for them before each picture, `../src/line.c`
understands them. On the badge it runs and the open pins are quiet; with a wire: not tried yet.

| Folder | What |
|---|---|
| `common/kite.c` | What the ESP32 sends for each picture. The app, the model and the test all use this code. |
| `model/` | The picture on the PC. `pixel()` uses integers only: the FPGA must do the same, bit for bit. |
| `fpga/` | The hardware: `top.v` (pins, clock), `lcd.v` with `lcd.hex` (the panel), `spi.v`, `store.v` (two copies of the packet), `wind.v` (the picture). |
| `sim/` | The test: it plays the panel and the ESP32. |
| `app/` | The app for the ESP32, with the bitstream and the tables in it. |

## Build and test

You need oss-cad-suite in `~/.local/opt/oss-cad-suite` (or `make OSS=/path/to/bin`), and for the app ESP-IDF 6.0.2.

    make test         # lint, then 200 pictures against the model (PICTURES=1000 for more)
    make test-gates   # the same on the netlist from yosys, 20 pictures, half a minute
    make bitstream    # yosys and nextpnr, 4 seeds; copies the best one into app/main/
    make -C app build # the app
    make card         # all of it, as files for an SD card: build/card/

To look at the model:

    make wind
    build/wind 10 | ffplay -f rawvideo -pixel_format rgb565le -video_size 320x240 -framerate 60 -

Measured on 2026-12-20:

- 1000 of 1000 pictures equal to the model. The test also sends half a packet, a packet that
  comes while a picture begins, and a command of the old launcher.
- nextpnr: 1509 of 5280 logic cells (28 %), 10 of 30 block RAMs, 2 of 4 SPRAMs. The clock may be
  48.8 MHz and is 30; the SPI clock 115 MHz, and the app uses 26.7.
- The bitstream is 104,090 bytes, the app 380,144.
- A byte to the panel takes 66.7 ns, and its datasheet wants 66 or more. A picture takes 10.2 ms of the
  panel's 14.2, and stays at least 0.14 ms ahead of what the panel shows: so no tearing.

## The first time on the badge

**The trap: this badge and the Tanmatsu have the same USB id, 16d0:0f9a.** The MCH2022 tools
take the first one that they find. So do it with an SD card, and no USB cable to the PC at all.
The app does not write to the flash. Nothing here replaces the launcher.

1. Unplug the Tanmatsu. Start the MCH2022 badge on its battery or a charger. Which launcher
   does it have? White with a purple bar that says "Main menu", and in it "Apps", "Hatchery" and
   "Tools", is the old one (2.0.9 or so).
2. `make card`. Copy all that is in `build/card/` to the root of an SD card (FAT32), and put it in the
   badge while it is off.

**The old launcher:**

3. Tools, File browser (SD card). Choose `kite-fpga.bin`, A to run.
   This only loads the FPGA. After a quarter of a second you must see the **test card**: redder to the
   right (it begins again near the right edge), greener down, a white square in the **top left**
   corner. The old launcher has no way back from here: switch the badge off and on.
   - Good: the panel, its colours and the direction are right. Go on.
   - Black or noise: stop here; the mistake is in `fpga/lcd.hex` or in the timing. Take a photo.
   - Mirrored or red and blue changed: `036 108` in `fpga/lcd.hex`. Take a photo.
4. In the same list choose `kite-app.bin`, A to install. It goes into the AppFS, as any app does.
   Start it from the launcher: the kite in the wind, and the five lights of the real kite on the beat.
5. HOME goes back to the launcher. If not: switch the badge off and on.

**The new launcher (tanmatsu-launcher):** it cannot run a bitstream by itself. `apps/com.annejan.kite/` on the
card must appear in its list of apps. Not tried.

If it does not start, the lights of the kite say why, and HOME goes back:

| What you see | What it is |
|---|---|
| 1 red light | The RP2040 does not answer. |
| 2 red lights | The FPGA does not answer: the bitstream did not load. |
| The test card stays | The FPGA runs, but no packets come in: the SPI. |
| The badge starts again and again, or the launcher comes back at once | The old launcher's bootloader is of ESP-IDF 4.4 and this app of 6.0.2: nobody tried that. |

Remove it: in the launcher's list of apps, as any app.

**With USB, only if the card is no option:** unplug the Tanmatsu and look first:
`lsusb -d 16d0:0f9a` must show **one** line, and it must say "MCH2022 badge". If it says "Tanmatsu", stop.
Then, with badgeteam/mch2022-tools:

- Only the FPGA, the test card, nothing is written: `python3 fpga.py app/main/kite.bin`.
- Factory firmware 1.0: `cd fsoverbus; python3 webusb_push.py kite PATH/kite.bin --run`, and
  `webusb_rm.py` takes it off again. The tools one folder up ask for a newer launcher: it says
  "Invalid mode 0x03", which does no harm; reset it.
- A newer launcher (not tried): `python3 app_push.py build/card/kite-app.bin kite Kite 1 --run`.

All of this was done on 2026-12-20 with the first two. It is the quickest way.
Never `idf.py flash`: that writes over the launcher.

## Whose it is

Our files are MIT. The panel's setup in `fpga/lcd.hex` has the numbers of badgeteam/esp32-component-spi-ili9341
(Nicolai Electronics) and badgeteam/mch2022-firmware-ice40 (Sylvain Munaut), the way to load the FPGA in
`app/main/fpga.c` is that of badgeteam/esp32-component-spi-ice40 (Nicolai Electronics): all MIT. The kite is
drawn after the one on the badge, by Stichting Badge.Team, CC BY 4.0.
The app links badgeteam/badge-bsp and the components that it needs: see `app/dependencies.lock`.
