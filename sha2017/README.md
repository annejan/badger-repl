<!--
SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
SPDX-License-Identifier: MIT
-->
# The first badge

The part of `>>> badger` for the SHA2017 badge: an ESP32, black and white e-ink of
296 x 128, six lights, eight places to touch, a motor, no sound. It lies at the
bottom of the journey, and it is the fossil.

**State, 2026-12-20: it runs in a simulator and it builds for the badge. It never ran
on a badge.**

![The story in twelve pictures](pictures/story.png)

## The story

| Scene | What the e-ink does there |
|---|---|
| A snakestone in the rock, "Please do not dig." | stands there without power, in four greys |
| He scratches above: the lights are the ceiling, the motor is his paws | short pushes that are never wiped; the cracks go through the sign. She opens one eye |
| He breaks through | the flash is an **X-ray**: two pictures in one refresh, first his bones, then he |
| He falls, past 2019, 2018, 2017 | four frames a picture: too short to wipe him out, so his whole fall stays |
| Black. Two eyes. Two more | |
| Somebody has a light, and a pen | one weak push is a pencil; one more over all of it is ink |
| `b.energy` is `0`. She comes with a smartie. `1` | his grey comes up like a Polaroid |
| Lines that people type | each is a layer and presses the older ones flat, the two as well. The ghosts stay |
| The photographer: six lamps, look this way | what the panel still owed itself comes up: everything that stood on it. Then the flash |
| "10", "2017-2027", `>>> your turn`, "Please do dig." | pull the cable: it stays |

After it, or on a badge where nothing has begun, the four arrows send him around:

![His way through the ground](pictures/burrow.png)

It is the badger and the sand of the Tanmatsu, the same C (`../src/badger.c`, `grains.c`)
in a ground of 296 x 128 grains. Up turns the whole glass over: the sand pours up and he
falls after it. His way stays behind him as a ghost. Four seconds without a finger and all
of it stands, without power.

The panel flashes for a reason only: the rock, the X-ray, the light that goes on, the
photograph. While people type, every ninth line is an earthquake that cleans the glass.

## Look at it

```
make                 # gcc and python3
sim/sim              # says what happens; --shots FOLDER 500 saves pictures
make video           # ffmpeg: sha2017.mp4 and burrow.mp4, for a phone
sim/sim --script sim/burrow.txt   # he digs; also type.txt and card.txt
sim/sim --script sim/table.txt   # with lines from the "Tanmatsu"
make test            # hostile lines, the whole story, the drivers; AddressSanitizer
```

The simulator gets the same 70 bytes of waveform as the panel and plays them, a frame
of 20 ms at a time. **How fast a pixel follows is a guess** (the lines with "guess" in
`sim/sim.c`), until there is a photo of a test picture on the real panel.

`make test` also runs the badge's own drivers against chips that only know their
datasheets. The tables and the bits in the memory are the same as those of the
firmware of 2018 (compared byte for byte with its code, once, not in `make test`).

## Ink that does not wait

A pixel of this panel needs some ten frames of 20 ms to turn over, and no trick changes
that. Until now a picture also waited until the last one stood: 2.5 to 12 a second. In the
burrow and while a line is typed the panel gets **one frame at a time**, and the ESP32
keeps how far each pixel is (`part/flow.c`). Each goes its own way, so a new picture can
come with every frame: 37 a second with the badge's own driver and a panel that keeps to
its datasheet (`make test`). That leaves out the time that the ESP32 needs to draw; it does
that while the panel works. Never measured on a badge.

- A thing that moves is grey, because it is gone before its pixels are black. What falls
  by is pushed for 3 frames at least, or nobody would see it.
- Each pixel keeps a ledger: frames to black minus frames to white, not more than 30 here.
  What white got too much of it gets back where the pixel is black and nobody sees it.
- With ink twice as slow as we think it still works, only paler: `sim/sim --ink-is 2`.
- Not done, because it was not needed: 100 frames a second (registers 0x3A and 0x3B), and
  frames for a part of the columns only (0x01 and 0x0F, from 16 lines up).

**The first thing to do with a real badge**: send `card`, take a photo of it without flash,
and let `tools/card.py` read the two numbers for `part/flow.h` from it. The badge also
says how long a step really took. With a picture of the simulator it finds 5.2 and 5.7
where 5.0 and 5.6 are true.

## The cable

115200 baud, a line of text each, see `part/words.h`. Nothing is needed: a touch, or
the button beside the USB plug, plays all of it alone.

| To the badge | | From the badge |
|---|---|---|
| `hello` | who are you? | `sha2017 1` |
| `sleep` | the snakestone, before the show. Takes 4 s | `ready` |
| `dig X` | he scratches above column X, 0 to 295 | |
| `fall X T` | he breaks through, T ms from now. X-ray 2.5 s, then he falls until `land`, 20 s at most | |
| `land` | he leaves the screen first (at most 1.5 s); then black, eyes, the pen: 17 s | `ready` |
| `snek X` | she comes, 10 s | `ready` |
| `line TEXT` | typed by somebody; 37 characters. 1 to 2 s each, six can wait | `ready` |
| `type TEXT` | the line so far, at each key; it comes up while one types. `line` ends it, an empty one takes it back | |
| `burrow` | he is loose, and thinks of something himself; `dig X` sends him there | `ready` when he stands |
| `card` | the test card | `card: 25.0 ms for a step` |
| `beat N` | lights; on every fourth the motor | |
| `keep` | the photograph, 10 s | `kept` |
| `play` | alone | |

**The Tanmatsu's wire** is another one: X3 pin 3 (GPIO 33) through 1 kilohm, and ground on pin 1 or 11. It
carries `../src/line.h`, the same as for the MCH2022. While the badge waits, the beat is a little
light and the ink stands still. What slams or drops there wakes her, and she plays her part; what comes while
she plays is only light and motor. A finger starts it too, but not while the cable leads (until 15 to 40 s after its last
line). When all is quiet, one light at a time glows now and then. Tested without a badge only (`make test`).

What is not one of these gets no answer, so an echo cannot start a conversation.
The badge starts again when the port is opened with the wrong DTR and RTS: then it
says `ready` and draws nothing. The old picture stays.

## On the badge

```
make badge           # ESP-IDF v6.0.2 for the esp32; builds, does not flash
```

### The first time

1. **The battery first.** It is a LiPo of 2017. Is it swollen, soft, or does it smell?
   Do not charge it and do not press on it: take it off the badge (pull the plug, not
   the wires) and bring it to a collection point. In doubt, take it off too. The badge
   runs on USB without it. Stay with it the first time it charges.
2. Plug the badge, and **only the badge**, into a PC. Find its port with
   `ls -l /dev/serial/by-id/`: it has "CP2102" in its name. The Tanmatsu and the
   MCH2022 are `ttyACM`, not `ttyUSB`. PORT below is that one; check it each time.
3. Does its old firmware start? Are the lights and the motor soldered on? Write down
   what works now.
4. **The backup, before anything else.** 16 MB, some 6 minutes:
   ```
   . ~/Projects/tanmatsu-template/esp-idf/export.sh
   mkdir -p ~/badge-backups && chmod 700 ~/badge-backups
   esptool --port PORT --baud 460800 read-flash 0 0x1000000 ~/badge-backups/sha2017.bin
   esptool --port PORT --baud 460800 verify-flash 0 ~/badge-backups/sha2017.bin
   ```
   The second line must say that it is the same. The file holds the owner's
   **Wi-Fi password**: it never goes into git, a chat or a cloud.
5. Only then:
   ```
   idf.py -p PORT flash
   ```
   This writes the bootloader, the table of partitions and the program. The old
   settings at 0x9000 are not written. No `erase-flash`.
6. The picture does not change: that is right. Touch A. He digs.
7. Back to how it was:
   `esptool --port PORT --baud 460800 write-flash 0 ~/badge-backups/sha2017.bin`

### When it is not right

- **The e-ink stays still or is a mess**: `idf.py menuconfig`, "SHA2017 badge",
  "Switch the panel's voltages off after every picture". That is how the firmware of
  2018 did it.
- **"the panel is a GDEH029A1"**: a part of the badges has another panel, with another
  controller. Not supported yet.
- **The colours run from lamp to lamp**: yours are WS2812, without white. The same
  menu.
- **"no mpr121"**: no touch, motor and lights; the cable and the button still work.
- It starts again and again: some CP2102s take too much current (trmm.net/Gamebadge).
  Try another USB port or a hub with its own supply.

Do not leave it playing in a loop for days: the maker promises a million updates or
five years, and the show takes about 260.

## Files

- `part/`: the part itself, the same C on both sides. `part.c` the scenes, `pen.c` the
  paper and the pen, `wave.c` the 70 bytes, `words.c` the lines, `flow.c` the ink that does not
  wait, `burrow.c` the ground that he digs in.
- `art/strokes.txt`: the drawings, as strokes in the order in which one draws them;
  `tools/strokes.py` makes `part/art.h` of it.
- `sim/`: the PC. `main/`: the badge.

## Licences

Our code is MIT. The two are badge.team's mascots, after their old grey sketch: the
drawings and the pictures here are CC BY 4.0, Stichting Badge.Team (the mascots) and
Anne Jan Brouwer (these pixels). `part/waves2018.h` is Apache-2.0: the waveforms of the
[SHA2017 badge's first firmware](https://github.com/SHA2017-badge/Firmware).
The font is MicroPython's (MIT, Damien P. George).
