# `>>> badger`

The brief, for whoever works on this next. Written 2026-12-20 by the session
that made NURD AND NEW 2026 (`~/Projects/nurds-and-new`), from its talk with
the human.

## The human's words

- "something totally different ... something random ... possibly badger and
  micropython (snake) related ... the whole badge.team thing ... but new ...
  fresh"
- On the idea below, before it had the birthday and the other badges: "not
  entirely seeing it yet ... but yes ... why not ... do the setup".
- "badge.team is again sort of 10 years old next year ... august 2017 was our
  first badge (SHA2017)"
- "so it could be a multi badge (via USB or WiFi) fest ... with SHA, MCH etc
  badges with firmware or apps ... participating", "like the actual physical
  things"
- "so Tanmatsu ... and other badges there"
- "let's do a selection of badges ... but SHA and MCH must be in the selection"
- "also HackerHotel2027", "we can release the demo there", "gives us a nice
  deadline of Februari"
- "I can glue a Tanmatsu, MCH, SHA and HH 2027 to a board ;-) or 3D print a
  nice holder for the lot"

## When and where

**Hacker Hotel 2027: 19 to 21 February 2027**, Hotel Zuiderduin, Egmond aan Zee
(hackerhotel.nl, read 2026-12-20). The release is there: not in August.

**The call for participation closes on 31 December 2026 at 23:59**, "no late
submissions will be accepted": https://pretalx.hackerhotel.nl/2027/ . A slot
for the demo (a talk, a show, a table with badges) has to be asked for before
that. The human submits it; write them a proposal early.

The birthday itself is in August 2027: the same demo can play again then.

## The idea

A demo for ten years of badge.team. Real badges lie on a table, next to each
other. The Tanmatsu leads.

1. A black screen and a prompt. MicroPython lines get typed, and they really
   run: `>>> world.fill(world.dirt)`, `>>> b = Badger()`, `>>> b.dig()`. The
   ground is a cross-section in which every pixel is a grain: sand pours,
   water runs, things burn.
2. A badger digs down. The ground is ten years of badge.team: each layer a
   badge. At the bottom of the Tanmatsu's screen he digs through, and **falls
   into the badge that lies next to it**, in its own resolution, colours and
   bad manners. From badge to badge, back in time.
3. `>>> import snake`. A python lives down there since 2017. It is made of the
   lines that were typed, and it eats lines: what it eats stops working. It
   crosses from screen to screen too, its head on one badge and its tail on
   another.
4. At the very bottom: the SHA2017 badge. Its e-ink is slow, so it is the
   fossil: it keeps what happened, also when its power is off.
5. All of them together: the beat goes round the table. Then a prompt on the
   Tanmatsu, and it is yours: you type, and every badge on the table obeys.

Proposed, not yet agreed with the human: everything but the quotes above.

## The badges

From the badge.team website (`~/Projects/website-badgeteam`, 183606b,
`content/en/docs/Badges`) unless marked. "Check" means: from memory, or not
said there.

| Badge | What it is good for here | Speaks | In? |
|---|---|---|---|
| Tanmatsu | leads: 800x480, keyboard, sound, six LEDs, USB host, Wi-Fi by its ESP32-C6 | C, MicroPython built in | yes |
| MCH2022 | a colour screen (check: 320x240), sound, an FPGA; ESP32-WROVER-E, 8 MB PSRAM, RP2040 | MicroPython, C | yes: the human |
| SHA2017 | e-ink (check: 296x128, grey), ESP32 | MicroPython (check which firmware it runs today) | yes: the human |
| CampZone 2019 "I-Pane" | a matrix of bright RGB LEDs (check: 32x8), ESP32 | MicroPython | proposed |
| Bornhack 2026 | 152x152 black, red and white e-paper, buzzer, nRF52840: no Wi-Fi, but USB and BLE | CircuitPython | proposed |
| **Hackerhotel 2027** | a starfish with 314 LEDs, four buttons, an infrared LED and receiver, USB; a CH643Q, no Wi-Fi (`~/Projects/hackerhotel2027-hardware`, d4e221e, prototype 1) | firmware in C | yes: the human |
| Hackerhotel 2024 | 296x128 e-paper with red, a row of telegraph LEDs, ESP32-C6 | C | maybe |

The starfish is the guest of honour: everybody at the release has one round the
neck. So: what does it do when a badger comes near? It has infrared, which
needs no pairing. Is it still a surprise for the visitors? Its design is
public on GitHub, but ask the human before anything about it is shown.

Five or six is enough: each must do something no other can. The human decides, and
mostly by which ones still work and are within reach.

**The four, since the human's last word on it: Tanmatsu, MCH2022, SHA2017 and
Hacker Hotel 2027, on one board or in a printed holder.** The human has them.
The others in the table are for later, if at all.

## The holder (proposed, not yet agreed)

One object, so every badge has a fixed place. That makes things simple:

- The way from screen to screen is known to the millimetre. A tunnel that
  leaves one screen goes on in the next, and the badger takes as long as the
  gap between them asks.
- They can be wired. A USB hub behind the board gives power to all and a line
  to each from the Tanmatsu: no Wi-Fi in a full hotel, no pairing, no empty
  batteries. Check first: does the Tanmatsu's USB host work with a hub, and
  with the serial chips of the MCH2022 and the SHA2017? Can it feed them, or
  does the hub need its own power?
- The holder itself can be the ground: a cross-section with layers, roots and
  real tunnels between the screens. From the top: Tanmatsu, MCH2022, SHA2017
  at the bottom. The starfish: in the sky, or a fossil that lights up.
- It can stand on a table at the event and hang on a wall after.

Glue or print last. First a cardboard one with the real badges on it, until the
places, the cables and the buttons that must stay free are right. The sizes:
take them from the badges' own board files, then measure.

## Open questions for the human

1. Do all four still start? What firmware is on the MCH2022 and the SHA2017,
   and may it be replaced? (The starfish is
   here, more than one: "I have my starfishes".) Do the starfishes run
   firmware already, and whose?
2. At Hacker Hotel: a table where people walk by, a show on a stage, or both?
   And does everybody's own starfish take part?
3. Must it also be good with the Tanmatsu alone? (Proposed: yes. The other
   badges make it better, nothing needs them.)

## How they could talk (not decided, nothing measured)

- Wi-Fi: the Tanmatsu as the access point, small UDP packets: "a badger comes
  in at x, going down", "beat 17", "this line was typed". The badges run their
  own world; only events travel, never pictures. Check: can an app on the
  Tanmatsu be an access point through the C6's stock firmware?
- Infrared: the starfish sends and receives. Check: which other badge, or which
  small add-on, can speak it. Disobey 2019 has it, says its page.
- USB: the Tanmatsu is a host. The ESP32 badges are serial ports with a
  MicroPython prompt: one can type to them, without installing anything.
  Check: a driver for their USB serial chips, power for more than one, a hub.
- Most of the old ones can get a small MicroPython app from the hatchery.

Do first: one line typed on the Tanmatsu that does something on one other
real badge. Until that works, the rest is a plan.

## What is here

- `src/grains.c`: the ground, 400x240 grains, plain C, the same on both sides.
  Air, dirt, sand, water, stone; gravity down, none or up.
- `src/py/modworld.c`: `import world` for MicroPython: `fill`, `blob`,
  `gravity`, the kinds, `W`, `H`.
- `micropython/`: MicroPython 1.29.0, a submodule, through its `ports/embed`.
- `desktop/`: `make -C desktop`, then `./desktop/badger`. It types a first film
  of nine lines, and each line runs. `--shot SECONDS out.ppm`, `--bench`.
- `main/`: the badge app: the port kit's example with the grains in it.
  `make build DEVICE=tanmatsu` works. MicroPython is not in it yet.
- `port-kit/`: a submodule (`tanmatsu-port-kit`).

Checked 2026-12-20: the desktop film runs; a step and the drawing take 0.08 ms a
picture on the PC. The badge build compiles and was **not run**. It logs
"GRAINS step ... draw ..." every 5 s to `/sd/badger/log.txt`: run that first. The ratio of
the badge to the PC was 42 and 70 in two other projects, so it is measured,
not guessed. Every pixel is the same small sum, with no texture to fetch: the
P4's vector instructions (PIE) may help here, where they did not for PonyCamp.

Nothing in the film is final. There is no badger, no snake, no sound.

## Rules from the other projects

- The badge is shared with other sessions: `badge_claim` first, `appfs_install`
  and `fs_upload` only, never flash. Release it after. The `tanmatsu` skill
  has the rest.
- The human wants: a first thing to look at early, to choose by eye and ear,
  and no commit trailers with a session link.
- The example app links GPL components (`tpk_audio_ring`, `tpk_profiler`,
  `tpk_crashlog`): the badge app as a whole is GPL-3.0-or-later while it does.
  Our own files are MIT.
- A badger and a python of our own: not the characters, songs or pictures of
  somebody else's.

## Lessons for the skill

One bullet each: what, the source, "Badge: yes/no", "Belongs: <file>".

- MicroPython in an app through `ports/embed`: one's own modules come in with
  `USER_C_MODULES` in the `.mk` that includes `embed.mk`; their C files are
  compiled by one's own build, only their names are taken there.
  `mpconfigport.h` must be in the folder where make runs. At the core feature
  level it also needs `MICROPY_PY_SYS_PLATFORM`, and
  `MICROPY_ENABLE_EXTERNAL_IMPORT` and `MICROPY_PY_IO` at 0 as long as there
  are no files. Source: `desktop/`. Badge: no. Belongs: toolchain.md.
