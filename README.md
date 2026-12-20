# `>>> badger`

A demo that types itself, for ten years of badge.team. Every line is
MicroPython and really runs; the ground is made of grains; and one day more than
one badge takes part. Just begun, for Hacker Hotel 2027
(19 to 21 February): see `NOTES.md`.

    git submodule update --init
    make -C desktop && ./desktop/badger
    make build DEVICE=tanmatsu

The badger and the snake are badge.team's mascots, by Stichting Badge.Team,
CC BY 4.0; so are our pixels of them (`src/badger_art.h`, `src/snake_head.h`,
`src/finale_art.h`). The
hotel in `src/hotel.h` is made from a drawing that is Hacker Hotel's own. The
rest is MIT or CC0; the badge app as a whole is GPL-3.0-or-later.
