# `>>> badger`

[![CI](https://github.com/annejan/badger-repl/actions/workflows/ci.yml/badge.svg)](https://github.com/annejan/badger-repl/actions/workflows/ci.yml)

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
hotel in `src/hotel.h` is made from a drawing that is Hacker Hotel's own, CC BY-SA 4.0
as all of hackerhotel.nl. Its depth in 3D (`src/hotel_depth.h`) comes from the real
building: © 3DBAG by tudelft3d and 3DGI, CC BY 4.0 (3dbag.nl). The
rest, and so the badge app, is MIT; some small files are CC0. Other people's parts
in it keep their own licence: MicroPython and badge-bsp (MIT), tanmatsu-port-kit
(MIT and BSD-2-Clause), ESP-IDF and Espressif's components (mostly Apache-2.0).
