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
- "This 2D stuff is fun . . for a start .. but when we go further . . I would
  love to see some other spectacular things <3"
- "snake and badger are friends"

- On the mascots and the plan so far: "I agree with . . everything sofar . .
  except for the new digging animation . . the original (seen from the top/back
  .. however you would call it) is better than the 90 degree turned walking
  version we have now .. needs more bespoke animation .. also . .what is this
  thing it has in its mouth . . a cellphone?" (his nose, when he sniffs)

- "don't forget to put in just a Weeble referential mushroom somewhere"
  (Weebl's badgers: badger, badger, ... mushroom, ... a snake). **To do**, after the
  digging, the ending and the 3D are merged: one fly agaric, drawn by us, small,
  in the grass at the top; he notices it. Just one, and nobody explains it.
  Not his drawing, not his tune. badge.rs has one too.

- On the first video of the film (the old digging, no 3D yet): "cool ... needs
  more fun .. also when done with Tanmatsu stuff you van do some MCH (FPGA
  enhanced) and SHA code :-)"

## When and where

**Hacker Hotel 2027: 19 to 21 February 2027**, Hotel Zuiderduin, Egmond aan Zee
(hackerhotel.nl, read 2026-12-20). The release is there: not in August.

**The talk is submitted** (the human, 2026-12-20; the call closes on 31
December). Not known here: the text as it was sent, and whether it is accepted.
`PROPOSAL.md` was the draft.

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

## The hotel

The human, 2026-12-20, about the header picture of hackerhotel.nl: "use this
image in some way". It is a drawing of the hotel in yellow lines.
`tools/hotel.py` makes `src/hotel.h` of it: 384 x 235, one grain a pixel. The
plan: `world.hotel()` builds it, the next line lets go of it, and it pours down
as yellow sand and is the first ground. The picture is Hacker Hotel's: ask them
before the release, and it is not under our licence.

## The two are badge.team's mascots

The human, 2026-12-20: "see our logos . .", with the logo (`ref/badgeteam-logo.png`,
not in git; the vector: `konsool_mascots.svg` in website-badgeteam). Ours must be
these two, not a badger and a python of our own:

- **The badger**: pale warm grey all over, purple outlines, pointed ears, a
  bushy tail, purple sunglasses. No black and white stripes. A home computer on his
  shoulder like a boombox, his arm on a TV with a sunset over a purple grid.
- **The snake**: yellow, purple outlines, sunglasses, **ones and zeros on the
  skin**, a cassette player with the tape in her tail, a pink hoverboard.
- Pink, blue, green and yellow confetti.

The human also gave a cartoon of them (`ref/cartoon-hackerhotel.png`, not in git;
on badge.team's page of the **Hacker Hotel 2020** badge, `Comic140x120_big.png`,
6614x5669). Its story: the snek hears of hidden treasure,
the badger stomps his paw on the map, "the two friends" go to a pyramid in
Egypt, she finds an amulet, the door slams: "Welcome to Hackerhotel. Please
check in at the sacrifice altar. Keep in mind that check-out is at... NEVER!",
and then only eyes in the dark. From it:

- **The snek is "she", the badger is "he".** She is small, curious, excited and
  finds things; he is bigger, a bit worried, and wears a hat on adventures.
- They go down for treasure: a reason to dig. She heard of it, he digs.

And the older drawing of the two (`mascot.png` on badge.team's site): the badger a
grey ink sketch with hatching, a lanyard with a purple R, and a purple badge.team
badge in his hand; the snek small, dark gold, ones and zeros on her back. The
human: "in this picture .. the badger is tired of building things and the snake
is there to do some software smarties". So **he is the hardware, she is the
software**: he digs and builds, she is the code. (On the site since November 2019;
older than that: ask.)

And on the **MCH2022** badge itself (the human: "they were flying kites on MCH";
`mch2022.svg` on badge.team's site): line art in yellow on purple, the badger sits
in the grass and looks up, the snek on his head, and they fly a kite whose five
corners are the badge's LEDs. Golden curls of wind all around.

So there are four styles, and that can be the journey (proposed): **the deeper
they dig, the older they are drawn.** The logo's colours at the top, black and
white ink in the layer of Hacker Hotel 2020, yellow lines on purple with the
kite at MCH2022, the sketch with the lanyard at the bottom.

They are by Stichting Badge.Team, CC BY 4.0: name them in the README and in the
app. So our sprites of them are CC BY 4.0 too, not MIT.

Proposed with them, not yet agreed: the lines that get typed are
hers, the digging is his; the snake's scales are what she ate, and her cassette plays the music; the
way to 3D is **into the TV**: its sunset and grid fill the screen, and there they
ride the hoverboard together. The last picture is the logo.

## After the 2D (proposed, not yet agreed; nothing measured)

- `world.dimensions = 3`: the flat picture tips over and was one slice of a 3D
  world. Then down the badger's own tunnel, the snake as a tube of typed code,
  the fossils that come loose and turn, and the hotel in 3D as the finale.
- First a rough tunnel on the badge, for the real frame rate.
- **The snake and the badger are friends** (the human). So nobody chases anybody:
  she eats lines because she is hungry, not because she is bad. They ride through
  the tunnel, and they end together.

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
(2026-12-21: no secret any more. It is the official Hacker Hotel 2027 badge, and the
human, who is also an admin of Hacker Hotel's website, cleared the starfish and the
hotel drawing. This repository is public from that day.)

Five or six is enough: each must do something no other can. The human decides, and
mostly by which ones still work and are within reach.

**The four, since the human's last word on it: Tanmatsu, MCH2022, SHA2017 and
Hacker Hotel 2027, on one board or in a printed holder.** The human has them.
The others in the table are for later, if at all.

## The holder

**Asked for by the human on 2026-12-20**: a "substrate" made in SolidCraft, for the
bare SHA2017 and MCH2022 boards and the starfish, "and stick the tanmatsu in". It
is in `mount/` (README there): three printed layers, 214 x 378 x 14 mm, two feet.
Built and checked as solids; **not printed, and no real board was tried in it**.
The plan's places are at the top of `mount/ground.py` (`TANMATSU`, `MCH`, `SHA`,
`STAR`), in mm: from them comes the way from screen to screen.

The starfish hangs on a small part of its own, because the human may mount it in
another way: Meneerhenk makes a case for it. That case was not found online; the
human can ask for it. (nullislandspace/hackerhotel2027-stand is another thing.)

The thoughts before that:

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

## What the human answered (2026-12-20)

1. The other badges stay where they are for now: "too lazy to fetch other
   badges . . let's do the Tanmatsu work first". The firmware on the MCH2022
   and the SHA2017 may be replaced later. Not answered: do all four still
   start, and what do the starfishes run?
2. At Hacker Hotel: both. A short show on a stage, then a table where people
   type. Not answered: does everybody's own starfish take part?
3. Yes: it must be complete on one Tanmatsu. The others only make it better.

So on the Tanmatsu alone the ground is five screens deep, and the badger digs
through all ten years there. With other badges he can leave the screen instead.

## The Tanmatsu conducts (the human, 2026-12-20)

"in the final thing we want the tanmatso to "conduct" the demo . . might want to do that with
some GPIO from CATT to the 3 other badges". Proposed, not built, nothing measured:

- **One wire to all, plus ground.** A UART line, 115200 baud, only outwards. Who is not there
  is not missed, and the Tanmatsu alone stays complete.
  **Built for the Tanmatsu and the MCH2022 (2026-12-20): `src/line.c` (the messages, and who
  listens), `src/conduct.c` (what is told), `mch2022/fpga/ear.v`. Each of the two runs or builds, but
  the wire between them was never tried.** The human connects them on Tuesday 2026-12-22: two wires and
  1 kilohm. First install the new build on the Tanmatsu (version 14 there does not conduct yet).
  No complete SHA2017 badge was found so far; the human looks for one that week. The beat is told 4 times a beat with where in it and
  the tempo; "no music" 4 times a second; and what lands, slams, drops, is found, and the burp.
  Against the recorded film the listener is 0.02 beats off; with 1 byte in 10 broken too
  (`mch2022/sim/line.c`). `desktop/badger --wire SECONDS out.txt` records what is told.
- CATT, the badge upright and seen from the front, counts from below: row 1 is 3.3 V and ground, row 4
  (the middle one) is our line, **on both its pins**, row 6 is ground on both, row 7 is 3.3 V.
  Pins from the boards' design files:

| Badge | Where the line goes in | Reads it |
|---|---|---|
| Tanmatsu | CATT pin 7 and 8 = D6 and D2 = GPIO 4 and 5; ground: pin 11 or 12 | sends |
| MCH2022 | PMOD (J4), any of pin 1 to 8: the upper four rows; ground: pin 9 or 10, the fifth row. The lowest is 3.3 V | the FPGA listens on all eight and hands it to the ESP32 over SPI |
| SHA2017 | expansion port X3 pin 3 = EXTIO-0 = GPIO 33; ground pin 1 or 11 | the ESP32. Not pin 10 (GPIO 12: it decides at the start how the flash is fed) |
| Starfish | debug header J3 pin 1 = UART_RX = PB17, ground pin 6 (1.27 mm) | the CH643; its firmware has no UART now. Or no wire: it has an infrared receiver |

- 1 kilohm in the line to each badge: one that is off would else be fed through its pin.
- Never connect the 3.3 V pins of two badges: no straight plug from CATT to the PMOD.
- The starfish: look at its supply first. It may be above 3.3 V on USB, and then
  its pull-up and what it reads as "high" need a look.
- Not CATT D1 (GPIO 34, read by the chip at its start). D2, D3, D6 and D7 can be the chip's
  JTAG pins, but the Tanmatsu's JTAG goes over USB.
- **The starfish is the ear, and talks back** (the human: "the IR can also be used to influence
  the demo (so 2 way coms from starfish?)"). It is the only one of the four that receives
  infrared, and the visitors of Hacker Hotel 2027 wear one. Their badges send a packet, the
  starfish in the ground hears it and passes it on: J3 pin 2 (UART_TX, PB16) to a CATT pin, for
  which D4 (GPIO 12, pin 3) is free. That line is at the starfish's own voltage: it needs a
  divider or a level shifter, or the P4 is harmed.
  Its firmware has packets of up to 32 bytes with a CRC (type, length, data) at 38 kHz, TV
  remotes (NEC, Samsung) and the shots of the Hacker Hotel 2025 banana and the Fri3d Camp 2022
  blaster, all decoded. A packet with one byte of data takes 42 to 77 ms: for events, not for the
  beat. One talks at a time, and the range is a few metres. So the wire carries the beat, and
  infrared carries the people.
- What people send is only an event that the demo knows. Never text that is typed or run.
- The wire back is built now: see "He goes round".

## He goes round (2026-12-20)

The human: "The demo should probably have a nice handover flow"; "interaction of any of the badges can
go back to Tanmatsu .. right ?"; "we wire them up"; "The IR of both should just be for interacting with
people"; "The installation should be easy to setup at later events too"; "Probably with just the
Tanmatsu taken out .. And put back in .. And some connectors etc"; "Could also communicate between badges
over USB possibly .. Many options"; the star "can (should) have own firmware for this too .. Or at-least own app".

- `b.visit()` (`src/round.c`): after "treasure!" he leaps into the badge on the cave's wall, falls into
  the camp of the MCH2022, digs into the SHA2017, wakes the star, and comes home. It says who is there:
  `[2022, 2017, 2027]`. Each part is as long as that badge needs; it says itself when it is done.
  About 125 seconds more, with all three. At the flight and the end all play at once.
- **Nothing to set up.** The Tanmatsu asks each badge 3 times a second, and only who is asked answers:
  one wire back for all. Who does not answer for 2 seconds is not there, and he skips it. Nobody there:
  the film is as it was. Pull the Tanmatsu out and the others wait; put it back and it goes on.
- A button, a finger or a visitor's star on any badge rains a little gold on the Tanmatsu.
- With only the wire outwards, as planned for Tuesday, all is as before: a slam starts the MCH2022.
- `tools/all.sh SECONDS FOLDER` runs all four programs together, joined by pipes with the real bytes.
  Tested so: all; nobody; only the SHA2017; the MCH2022 pulled out. On the MCH2022 alone (2026-12-20, with
  the FPGA's mouth, no wires): 66 to 79 pictures a second, sound on time, a button by the console goes on.
  Not yet with a Tanmatsu on the wire.

The wires, with the way back:

| | hears on | answers on |
|---|---|---|
| Tanmatsu, CATT from below | row 2, left pin (pin 3, D4, GPIO 12) | row 4, both pins |
| MCH2022, PMOD from above | rows 1 to 3, any pin (**row 4 is no longer for that**) | row 4, either pin |
| SHA2017, X3 | pin 3 (GPIO 33) | pin 4 (GPIO 16) |
| Starfish, J3 | pin 1 (PB17) | pin 2 (PB16); needs app API 10, pull request #96 of its firmware (draft, 2026-12-20) |

Everybody only pulls the wire back low, so badges with other voltages can share it. 4.7 kilohm to the
Tanmatsu's 3.3 V (CATT row 1 or 7) pulls it up. 1 kilohm in each line to a badge, both ways.

Proposal for the stand: a little board behind the Tanmatsu's hole with one plug for CATT (out, back,
ground, and 3.3 V only for the resistor), and for each badge a 3-pin plug that fits one way only. One USB
charger with a lead to each badge. So at an event: plug in the power, put the Tanmatsu in. To measure
first: how CATT sits behind the case, and whether a plug can find its way blind.
Or over USB: one cable from the Tanmatsu's USB-A to a hub in the stand, no soldering at all. The messages
can stay the same. Not tried: the Tanmatsu's host with the serial chips of the MCH2022 and SHA2017; the
star needs its firmware to pass them on.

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

**On the badge, 2026-12-20** (badge-bsp 2.0.3, 400 x 240, everything in it): the
whole film at 60 pictures a second. Moving and drawing 4 to 7.4 ms, the sound 0.9
to 3.5 ms, of 16.7. `world.years()` costs one late picture (52 ms).
The animals are the mascots now, and friends: `b.hat(True)`, `snake.friend()`. MicroPython
runs in a task on the other core: `while True: pass` does not slow the picture,
and Ctrl-C stops it. 165 KB of internal memory is left.

Now here too: `src/demo.c` (the film, the camera), `term.c` (the prompt),
`repl.c` (Python's thread), `history.c` (ten years of layers), `badger.c`, `snake.c`,
`sound.c` and `song.c`, `src/py/mod*.c`. The film with its sound as an mp4 for a phone: `tools/video.sh SECONDS out.mp4`.
Test without hands: `desktop/badger --run
lines.txt`, or a line with `!` before it on the badge's USB console.

## State, 2026-12-20, in the night

- He digs seen from behind, head down, 16 pictures a cycle (`badger_art.h`). The
  "cellphone" was his nose in `head_up`: redrawn.
- The journey ends in `src/cave.c`: a dry ledge beside the first badge, which
  wakes up when she sits on his head. Its words ("10", a heart, "your turn") are
  Claude's: ask the human.
- The film waits for events (`until` in `src/demo.c`), no longer for luck.
- Badge, version 6, one film: 60 fps. Frame 3.6 to 6.9 ms on the way, 8.0 to 8.6
  (worst 10.8) in the cave with her, sound 0.9 to 4.0; `world.years()` 48 ms once.
- `world.dimensions(3)` (`src/space.c`) is the last line of the film. Badge, version
  7: 60 fps all the way, frame 8.9 to 12.9 ms, worst 14.9 (tunnel), sound 2.2 to
  3.1; 123 KB internal free. No room for more per picture in the tunnel.
- `src/fun.c` (gags), `src/wake.c` (the fossils wake up, SLAM), `src/py/modeggs.c`
  (`help()`, `import this`, `import antigravity`), one mushroom in `history.c`. Places
  of the fossils stand in `history.c` AND `wake.c`; the lake of 2022 also in `demo.c`
  and `fun.c`. Badge, version 8, the whole film: 60 fps; frame 3.3 to 12.1 ms, worst
  15.1 (tunnel); a loop without end stops at Ctrl-C.
- `src/show.c`: `world.sign('name')` (neon, falls down after 10 s), `world.fireworks(n)`.
  `world.tilt()`: the ground follows the badge's motion sensor (its Y, -9.8 when the left
  side hangs down, from graceloader's notes); `world.tilt(n)` -8 to 8 by hand. Version 9 on
  the badge: 60 fps, frame 4.1 to 6.6 ms. To see by a human: is left really left?
- `src/finale.c`, `finale_art.h` (made by `tools/finale_art.py`): `world.the_end()`, the
  film's last line; the credits are one table at its top. `src/ride.c`: `world.ride()`,
  `world.score`, `world.best`. `src/play.c`: `snake.play()`, `snake.best`. `src/score.c`:
  the pattern of `beat.play()` on the screen; he dances to it.
- Version 13 on the badge, 60 fps: the end 6.7 to 9.8 ms a picture (worst 18.4, once, in
  the last zoom), the ride 7.5 to 12.3 (worst 14.5), the game 5.7 to 7.2, the panel with
  song 3 8.2. 110 KB internal RAM free; 4 pages of AppFS left on this badge.
- The profiler writes only when `/sd/badger/profile.txt` is there: it made gaps in the sound.
  The file may hold the second to start at; it runs 5 s (`main/main.c`).
- `world.years()` was 13 parts of up to 51 ms under the lock: up to three pictures lost. Now
  91 steps of 0 to 9 ms on the badge (2026-12-21); the world is the same to the byte (a hash
  of it on the badge, `7ae84c3d` before and after). The end's last zoom (part IN of
  `src/finale.c`) was about 100 pictures of 14 to 20.7 ms; now 24 of 14.0 to 16.2.

### Questions about the new parts

1. The credits name nobody: the human, 2026-12-20: "I don't want to take credits, I want to
   celebrate all the volunteers of badge.team". Do the volunteers want their names in it?
2. `world.tilt()`: does the water run to the side that really hangs down?
3. `world.ride()`: good with the real keys, or too easy? (no key 318, a bot that begins 1582)
4. `print('x'*600)` before `snake.play()` gives an easy high score: a fun cheat?
5. Keep the best scores when the badge goes off?

- `sha2017/`: the first badge's own part, in a simulator of its e-ink; it builds, and
  has never run on a badge. Its README has the safe first try. Since 2026-12-20 its ink does not wait
  (the human: "look at speeding up the screen (like we did for BornHack)"): 37 pictures a second on paper, our
  badger digs there with the arrows, and lines come up while they are typed (`type TEXT`; the Tanmatsu does not
  send that yet). First thing with a real badge: `card` and a photo, see `sha2017/tools/card.py`.
- **All badges wait** (the human, 2026-12-20: "Both MCH and SHA should smoothly wait for the conductor and or
  interactions"): nothing loops. A button, a finger, or LINE_SLAM / LINE_DROP on the wire starts a badge's
  part; after it, it waits again. What comes during its part is only light, shaking or rain. The MCH2022 has
  sound now (the human: "The MCH also has a speaker"): alone its own music, with the conductor only effects.
  Run on the MCH2022 with no wire; the wire itself and the SHA2017's ear for it (GPIO 33) never yet.
- `mch2022/`: the badger digs under the camp of MCH2022, and the FPGA moves the grains. It
  replaced the kite on 2026-12-20, the human: "this kite animation . . is a bit . . meh . . it needs a digging
  badger and all those things", "the grains are prime FPGA material ;-)", and the badge's own intro has
  a kite. Rain, not sand, comes from the sign: the human's idea. So is his real outline for the grains
  ("his hitbox is . . a box"). A band of light that ran down on each beat is out again: it looked like a
  fault. It builds `src/badger.c`, `grains.c` and `history.c` with `-DOWN_GROUND`. See `mch2022/README.md`.
- `tools/kit.py` makes the package for a graphic artist (`artist-kit.zip`, under 20 MB;
  only its README is in git); `tools/art.py import` takes their drawings. After a
  change of the film: correct the times in `kit.py`, and look that Hacker Hotel's
  drawing is not in it.
- `world.the_end()` (`src/finale.c`) is the last line of the film: the logo, alive
  (`tools/finale_art.py` has the shapes, the credits are one table at the top of
  `finale.c`), 58 s, then the film again. So in an untouched film she does not come to
  type any more: she eats the credits. She still comes 24 s after a human left.
  Never ran on a badge. `test/end.sh`, then `test/end bench | keys | again | film | flight`.
- `world.hotel()` and the end of the 3D flight are made after Hacker Hotel's drawing:
  ask them before the release.

### Questions for the human

1. The words by Claude: "10", a heart, "your turn" (first badge); "treasure!"; the text
   of `import this`; on the SHA2017 "Snakestone", "Please do not dig.", `b.energy`.
2. `[badger, badger, badger]` and one mushroom: clear enough, or too much?
3. "Check-out is never" is out, everywhere (the human, 2026-12-20: "lame"). The word SLAM and
   the eyes in the dark are still after the Hacker Hotel 2020 comic; that badge's fault sign
   (red eyes, red diamond) as a joke: fine with its makers?
4. Disobey 2020: where is its RIGHT button?
5. The artist: who, paid or a gift? Are the dates (15 and 31 January) and CC BY 4.0
   right? May "An AI typed all its animals, pixel by pixel" stay?
6. The SHA2017 badge: does it start, are its lights and motor soldered on, which panel,
   is the battery flat and healthy? May a visitor's last line stay on its screen?

- Scouts' reports for later: `ref/scout/` (not in git): MCH2022 with its FPGA,
  SHA2017, and 32 ideas for more fun. **Trap**: the MCH2022 and the Tanmatsu have
  the same USB id 16d0:0f9a; unplug the Tanmatsu before using the MCH tools.

## Rules from the other projects

- The human often looks from a phone (Claude remote): send pictures and mp4s as
  files, never a path on the laptop.
- **Sound at night**: the human sleeps next to the badge: "keep the badge runs at
  50% audio volume or less". `VOLUME` in `main/main.c` is 40. The film starts again
  by itself, with music: after a test, send `!^D` and leave the badge in the
  launcher.

- The badge is shared with other sessions: `badge_claim` first, `appfs_install`
  and `fs_upload` only, never flash. Release it after. The `tanmatsu` skill
  has the rest.
- The human wants: a first thing to look at early, to choose by eye and ear,
  and no commit trailers with a session link.
- The app is MIT (the human, 2026-12-20: "why not make the app MIT ?"). The port kit
  must be 2dd8dd4 or newer: before that, its `tpk_audio_ring`, `tpk_profiler` and
  `tpk_crashlog` were GPL-3.0-or-later, and with them the app as a whole.
- No characters, songs or pictures of somebody else's, but for the two the human
  gave: badge.team's mascots and Hacker Hotel's drawing of the hotel.

## Lessons for the skill

One bullet each: what, the source, "Badge: yes/no", "Belongs: <file>".

- MicroPython in an app through `ports/embed`: one's own modules come in with
  `USER_C_MODULES` in the `.mk` that includes `embed.mk`; their C files are
  compiled by one's own build, only their names are taken there.
  `mpconfigport.h` must be in the folder where make runs. At the core feature
  level it also needs `MICROPY_PY_SYS_PLATFORM`, and
  `MICROPY_ENABLE_EXTERNAL_IMPORT` and `MICROPY_PY_IO` at 0 as long as there
  are no files. Source: `desktop/`. Badge: no. Belongs: toolchain.md.
- Builders that run at the same time each need a scratch folder with their own
  name, for test binaries too: one checker overwrote the sanitizer build of
  another in a shared folder. Source: this project, 2026-12-20. Badge: no.
  Belongs: port-game, delegating to sub-agents.
- `badge_recover` with `rom_reset` trips the running app's stack guard: the next
  app that reads the crash record reports a "Stack protection fault" with an
  MEPC in the ROM, and goes back to the launcher. It is not a crash of that app:
  start it again. Badge: yes. Belongs: serial.md.
- A prompt on the USB console must not take every line: a tty on the host that
  still echoes sends the app's own log back. Ours takes only lines with `!`
  before them. Badge: yes. Belongs: unattended.md.
- Sanitizers and MicroPython: AddressSanitizer needs all of it built with
  `-DMICROPY_NLR_SETJMP=1` (or a raised error gives a false stack overflow) and
  `ASAN_OPTIONS=detect_stack_use_after_return=0` (or it hangs). ThreadSanitizer
  needs the opposite: the normal jump, or it stops with "can't find longjmp buf".
  Source: this project. Badge: no. Belongs: toolchain.md.
- Names that only C outside the scanned module files uses (`MP_QSTR_x`) must
  stand in real code of a scanned file: comments are stripped before the search.
  `mp_repl_continue_with_input()` wants the source without a newline at the end.
  Source: `src/py/modtime.c`, `src/repl.c`. Badge: yes. Belongs: toolchain.md.
- A module `__getattr__` in C must return `MP_OBJ_NULL` for a name that it does
  not know, and not raise: `import` itself asks the module for `__init__`.
  Source: `src/py/modsnake.c`. Badge: no. Belongs: toolchain.md.
- To compare a film before and after a change, hash every picture and the sound,
  and wait until Python is ready before each step: two runs of the same program
  differ when the sound and Python race. Source: `test/play.c film`. Badge: no.
  Belongs: toolchain.md.
- The Tanmatsu in its case (Nicolai-Electronics/tanmatsu-mechanical, release 6) is
  120 x 135 x 17.5 mm. Source: the measures of `case.amf`; the points in the STEP
  file give more, do not use those. Badge: no. Belongs: `references/conventions.md`.
- E-ink (SSD1675, SHA2017): drive one frame at a time with a table of 70 bytes that has one frame, and keep in
  RAM how far each pixel is. Then pictures come as fast as frames, whatever the ink needs to turn over.
  Keep a ledger of the charge for each pixel. Source: `sha2017/part/flow.c`. Badge: no (a simulator with
  guessed ink). Belongs: `references/conventions.md`.
- A classic ESP32 without PSRAM: 180 KB for fixed variables, and the heap is in pieces: some 50 KB and 110 KB.
  It links, and then fails at the first big `calloc`. Look at `.dram0.bss` and `.dram0.heap_start` after each
  build. Source: `sha2017/part/flow.c`. Badge: no (from the ELF). Belongs: `references/conventions.md`.
- The Tanmatsu's synthesizer in float runs on a classic ESP32 too (240 MHz, 44.1 kHz): 8 to 39 % of the second
  core; echo buffers of 32 KB in PSRAM. The MCH2022's converter has no volume: scale the samples. Source:
  `mch2022/app/main/speaker.c`. Badge: yes (MCH2022). Belongs: `references/conventions.md`.
- Pictures from ffmpeg: rows that alternate lose their colour in 4:2:0. Scale up with `flags=neighbor` first.
  Source: the fire in `mch2022/model/film.c`, blue in each second picture. Badge: no. Belongs: `references/unattended.md`.
- An FPGA beside the CPU (MCH2022, iCE40UP5K): write what it does in C first, let the app and a PC
  program use it, and compare pictures and memory bit for bit in verilator. The story was finished on the
  PC, and the hardware was right on the badge at the first start. Source: `mch2022/model/`,
  `mch2022/sim/bench.cpp`. Badge: yes (MCH2022). Belongs: `references/conventions.md`.
- A desktop model only proves what it shares with the badge. On the MCH2022 the app gave the FPGA's
  answer to the story with its first 18 bytes still on it; the film handed over the bare window. The film was
  right, and on the badge the badger felt the world 36 pixels beside him: he stood on the letters and floated
  over the gold. Now one function takes the whole answer in both. What found it: the same trace line (place,
  and the grains under his feet) printed by both programs. Source: `mch2022/common/send.c`, `send_window`.
  Badge: yes (MCH2022). Belongs: `references/unattended.md`.
- `f(dice(6), dice(9))`: the order is the compiler's own, so the same seed gave another world on the badge
  than on the PC. One dice for each statement, and `-ffp-contract=off`; then a checksum of the world is equal.
  Source: `mch2022/common/story.c`, `src/history.c`. Badge: yes (MCH2022). Belongs: `references/conventions.md`.
- An MCH2022 badge with its factory firmware 1.0 knows only the older WebUSB protocol:
  badgeteam/mch2022-tools `fsoverbus/` (and `fpga.py`), not `app_push.py` ("Invalid mode
  0x03"). Its bootloader of ESP-IDF 4.4.1 starts an app of 6.0.2. Source: `mch2022/README.md`.
  Badge: yes (MCH2022). Belongs: `references/conventions.md`.
- The MCH2022's big RGB light (the iCE40's `SB_RGBA_DRV`): RGB0 is green, RGB1 red, RGB2 blue, as the
  badge's own pin file says (its RISCV-Playground says otherwise). At the same current the green looks
  much brighter: the camp's dim orange (red twice green) came out green. Red at 6 mA, green at 2, blue at
  4 (`CURRENT_MODE` half: 2 mA a bit) gives orange. At the start the app shows red, green and blue for half
  a second each, so the order can be seen. Source: `mch2022/fpga/led.v`, `mch2022/app/main/main.c`.
  Badge: yes (MCH2022, 2026-12-21). Belongs: `references/conventions.md`.
- newlib's `sinf` and `cosf` take their slow reduction (`__kernel_rem_pio2f`) once the
  angle is past about 200, and a clock-driven angle gets there within minutes: about 5%
  of the tunnel scene's samples. Wrap it into one turn first (`turned()` in
  `src/space.c`): the tunnel from 11.7 to 10.9 ms a picture (150 to 180 s, 2026-12-21).
  Source: `port-kit/tools/profile_report.py` on the badge. Badge: yes.
  Belongs: `port-game` `references/symptoms/6-slow.md`.
- PIE (the P4's vectors) cannot load from a table per lane: it has no gather. A texture
  map or a palette lookup per pixel (`blocks()` and `put()` in `src/space.c`, 42% of
  the heaviest scene) gains nothing from it; arithmetic on runs of neighbouring pixels
  does. Source: the tunnel's profile, 2026-12-21. Badge: yes (profile). Belongs:
  `references/conventions.md`.
- To find a hitch, log every frame over 14 ms and the time of each piece of work done under
  the shared lock: the profiler (100 samples a second) does not see one late picture. Here
  the hitch "at the start of the film" was the end's last zoom, and the resets cost 3 ms.
  Source: this project, 2026-12-21. Badge: yes. Belongs: `port-game` `references/symptoms/6-slow.md`.
- Work split into steps under a lock must keep the order of the dice: then the world stays the
  same. Prove it with a hash of the world on the badge before and after, not only on the PC:
  newlib and the RV32 FMA give another world there (desktop d237d8cd, badge 7ae84c3d).
  Source: `src/history.c` `history_fill`, 2026-12-21. Badge: yes. Belongs: `references/unattended.md`.
- The P4's PPA fades a picture: `ppa_do_blend` with the picture as background and an A4
  foreground with one fixed alpha and a fixed black (`fg_fix_rgb_val`); its bytes do not count,
  but the buffer must be there. 400 x 240 RGB565: PPA 2.8 ms, the CPU 5.5 ms, at most one step
  apart in each colour. Buffers on 128 bytes; the driver syncs the caches itself. Source:
  `plat_fade` in `main/main.c`, its test at the start. Badge: yes. Belongs: `references/conventions.md`.

