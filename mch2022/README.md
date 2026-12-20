# The MCH2022 badge: what lies under the camp

Our badger comes down in the camp of MCH2022 at night. The sign comes down as rain, and
he digs where it is dry: through what was lost there in 2022, the clay of the polder (dry since 1968), the bottom of the
sea that it was before, to a ship that went down in it. She is full of gold. There the lights of the badge
wake up, he dances, and then everything falls up. 50 seconds.

**It waits.** Nothing begins by itself: he sleeps beside the fire until somebody presses a button, or
until something slams at the Tanmatsu. While there is music there, he dances at his fire. Then the
story goes, and after it he comes down in the camp again and waits. Later buttons let more fall.

**It has sound**: the Tanmatsu's synthesizer (`../src/sound.c`), with rain, fire and gold of its own
(`common/noise.c`). When the Tanmatsu conducts, the music is the Tanmatsu's, and from here come only the
digging and the weather. The joystick up and down: louder, softer; it starts at 40 percent. The
speaker has a switch on the board.

The badger is the one of the Tanmatsu, the same `../src/badger.c`. **The ground is in the FPGA**:
320 x 256 grains, and all of them may move 5 times for each picture, 78 pictures a second: sand, water,
gold and fire. It also makes the picture from it, with the light of the badger's lamp for every pixel,
and drives the big RGB light, which only it can reach. The ESP32 sends what changed, about 750
bytes for a picture with the badger's outline in it (so the rain runs off his back), and reads back the 64 x 64 grains around the badger, so that he knows what he
stands on.

**State, 2026-12-20: it runs on a real badge**, one with its factory firmware 1.0: 78.6 to 78.8 pictures
a second. The ESP32 needs 2.0 to 2.5 ms to read, 4 to 6.5 to think and 1.2 to 1.9 to send; a
picture lasts 12.7. The kite that was here before is in git, at abf2cf9: the badge's own intro has one too.

**It listens to the Tanmatsu.** One wire from the middle row of the Tanmatsu's CATT, through 1 kilohm,
to any signal pin of the PMOD here (the upper four rows), and ground to ground (the fifth row; the sixth
is 3.3 V: not that one). Then the beat is the demo's, and what slams or drops there shakes the
ground here. Without the Tanmatsu it plays its own music. `fpga/ear.v` hears the bytes, `../src/line.c`
understands them. With a wire: not tried yet.

How a small FPGA moves 82 thousand grains: they are looked at in blocks of 2 x 2, and where the blocks
begin changes each time (a Margolus neighbourhood). The four big memories each hold one corner
of any such block, wherever it begins: so a block is read in one clock and written in one. A grain of a block
moves by what else is in there: `rule()` in `model/fpga.c`, `fpga/rule.v`.

| Folder | What |
|---|---|
| `common/` | For the app and the PC: `story.c` (the ground and what happens), `send.c` (what changed goes to the FPGA), `noise.c` (all that one hears), `fpga_wire.h` (what they say to each other). |
| `model/` | `fpga.c` is the FPGA in C: the hardware must do the same, bit for bit. `film.c` shows the story on a PC. |
| `fpga/` | The hardware: `top.v` (pins, clock), `ground.v` (memories, picture, light), `rule.v` (how grains move), `lcd.v` with `lcd.hex` (the panel), `spi.v`, `ear.v` (the wire), `led.v`. |
| `sim/` | The test: it plays the panel and the ESP32. |
| `app/` | The app for the ESP32, with the bitstream in it. |

## Build and test

You need oss-cad-suite in `~/.local/opt/oss-cad-suite` (or `make OSS=/path/to/bin`), and for the app ESP-IDF 6.0.2.

    make -j8 test     # lint, then 20 pictures at each of 10 places in the film against the model
    make test-gates   # the same on the netlist from yosys
    make -j4 bitstream # yosys and nextpnr, 4 seeds; copies the best one into app/main/
    make -C app build # the app
    make card         # all of it, as files for an SD card: build/card/

To look at the story without a badge:

    make film
    build/film 5000 --sound film.s16 --raw film.raw && ffplay -f rawvideo -pixel_format rgb565le -video_size 320x240 -framerate 78 film.raw

Measured on 2026-12-20:

- 200 of 200 pictures and 200 of 200 windows equal to the model, at 10 places in the film, after as many
  pictures in which grains moved; on the gates 6 of 6.
- nextpnr: 3499 of 5280 logic cells (66 %), 19 of 30 block RAMs, all 4 SPRAMs. The clock may be 34.8 MHz
  and is 30; the SPI clock 88 MHz, and the app uses 26.7 to write and 13.3 to read.
- The bitstream is 104,090 bytes, the app 489,648.
- The sound, on the second core of the badge: 0.5 to 2.2 ms for 5.8 ms of it, 3.4 at most. The pictures stay at 78.9.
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

3. In the same Tools, File browser (SD card), choose `badger-app.bin`, A to install. It goes into the AppFS, as
   any app does. Start it from the launcher. (`badger-fpga.bin` alone shows nothing: it waits for the app.)
4. HOME goes back to the launcher. If not: switch the badge off and on.

**The new launcher (tanmatsu-launcher):** it cannot run a bitstream by itself. `apps/com.annejan.badger/` on the
card must appear in its list of apps. Not tried.

If it does not start, the five small lights say why, and HOME goes back:

| What you see | What it is |
|---|---|
| 1 red light | The RP2040 does not answer. |
| 2 red lights | The FPGA does not answer: the bitstream did not load. |
| A black screen | The FPGA runs, but nothing comes in: the SPI. The console says whether the window was right. |

Remove it: in the launcher's list of apps, as any app.

**With USB, only if the card is no option:** unplug the Tanmatsu and look first:
`lsusb -d 16d0:0f9a` must show **one** line, and it must say "MCH2022 badge". If it says "Tanmatsu", stop.
Then, with badgeteam/mch2022-tools:

- Factory firmware 1.0: `cd fsoverbus; python3 webusb_push.py badger PATH/badger.bin --run`, and
  `webusb_rm.py` takes it off again. The tools one folder up ask for a newer launcher: it says
  "Invalid mode 0x03", which does no harm; reset it.
- A newer launcher (not tried): `python3 app_push.py build/card/badger-app.bin badger Badger 1 --run`.

The first was done on 2026-12-20. It is the quickest way.
Never `idf.py flash`: that writes over the launcher.

## Test without hands

On the console (115200 baud, the first of its two serial ports) the letter `k` is a button, `+` and `-` are the volume.
Every 5 seconds it says how fast it goes. `film` has `--wait`, `--press N`, `--conductor` and `--slam N` for the same.

## Open

- The big light: the badge's own pin file says RGB0 is green and RGB2 blue, the RISCV-Playground of the same
  repository says the opposite. `fpga/led.v` follows the first; nobody looked yet whether the gold is gold.
- The tents are in the overlay, with the badger: as grains they were dams (the human: "the tents are now water dams"). Water
  runs before them, and the FPGA lets them show through it.
- He himself stands on anything that 3 of the 13 pixels under his feet touch, as on the Tanmatsu.

## Whose it is

Our files are MIT. The panel's setup in `fpga/lcd.hex` has the numbers of badgeteam/esp32-component-spi-ili9341
(Nicolai Electronics) and badgeteam/mch2022-firmware-ice40 (Sylvain Munaut), the way to load the FPGA in
`app/main/fpga.c` is that of badgeteam/esp32-component-spi-ice40 (Nicolai Electronics): all MIT. The badger is
the mascot of badge.team, CC BY 4.0, Stichting Badge.Team.
The app links badgeteam/badge-bsp and the components that it needs: see `app/dependencies.lock`.
