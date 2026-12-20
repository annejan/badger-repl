# The starfish's part

An app for the Hacker Hotel 2027 badge's own firmware (`apps/hhapp.h` there, API 9), so the badge
stays what it is. 3 KB. Nothing about this badge becomes public before the human says so.

- Waits: slow water, and now and then two eyes.
- Music: a ring on each beat, and two of the arms in colour.
- A slam at the Tanmatsu: a flash to the tips, and big eyes.
- Its turn: arm after arm wakes up, then "10", and by infrared a hello to every star in sight.
- All together: the badger with his sunglasses, the arms a rainbow.
- People: their star says hello by infrared (packet type `B`, one byte: the colour), or they press a
  button. It swims in along an arm, the badger looks, and the Tanmatsu hears it over the wire.

`make`, `make sim`, `make test` (the firmware's RISC-V emulator). FIRMWARE= is its checkout.

It never ran on a badge. **The app API has no UART yet** (`WIRE` in `badger.c`): on today's firmware
it plays alone, with infrared and buttons. It needs two calls from the firmware, read a byte and
write some, with the sending pin open drain.
