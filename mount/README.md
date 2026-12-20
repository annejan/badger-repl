# The ground, to hold the badges

The demo's world as a thing on the table: three layers of earth. The Tanmatsu sits
at the surface, the MCH2022 badge lies under it, the SHA2017 badge at the bottom,
and the starfish hangs in front. 214 × 378 × 14 mm, and it leans back 12 degrees.

Nothing here was printed yet. Print the two `try-` rims first.

| Print | How many | What |
|---|---|---|
| `try-mch2022`, `try-sha2017` | 1 each | only the rim of a seat: does the bare board fit? |
| `2027`, `2022`, `2017` | 1 each | the layers, flat on their backs, no supports, each up to 214 × 162 mm |
| `foot` | 2 | on its side, as it is |
| `strap` | 4 | on the back, over the joints |
| `star-holder` | 1 | apart, so that another one can come |

Screws: 10 × M3 × 12 (straps and star holder), 1 × M2.5 × 8 (the star),
2 × M2 × 8 (MCH2022), up to 7 × M3 × 8 (SHA2017). They cut their own thread.

The layers go into each other from the front. Then come the straps, the feet, the
boards. The Tanmatsu, in its case, only stands in its hole: take it out to play, or
push it out from behind. Its USB, card, buttons and sound stay open.
The old badges get their power in the hollow between them, and the cables leave
through the round hole. There is 22 mm for a plug: short or angled ones.

## Build

    tools: shapely, and solidcraft-cli (https://github.com/tangency-labs/solidcraft)
    python3 mount/ground.py --out DIR            # .3mf, .stl, .sc, and plan.svg
    python3 mount/ground.py --only foot --out DIR

The measures that one may want to change are at the top of `ground.py`. It checks
that every part is one closed body with the volume that it should have.

`boards.json` comes from the real boards' design files, with `boards.py`:
badgeteam/mch2022-badge-hardware (CERN-OHL-P), SHA2017-badge/PCB, and the
KiCad files of the Tanmatsu and the starfish. The Tanmatsu's case is 120 × 135 × 17.5 mm
(Nicolai-Electronics/tanmatsu-mechanical, release 6).

The outline of the starfish is in `boards.json`: ask before this becomes public.
