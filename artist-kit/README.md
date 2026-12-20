# >>> badger: pictures wanted

Hello! **`>>> badger`** is a demo: a little film made of code and music, for the fun of it. It runs on the Tanmatsu, an electronic badge with a screen and a keyboard, and celebrates ten years of [badge.team](https://badge.team), who make electronic badges for hacker camps. An AI typed all its animals, pixel by pixel. They move well, but they deserve a real artist.

Look first at `overview.png` (all there is, and what we wish for) and `film.mp4` (under two minutes, with sound).

## The story

Ten years lie under the grass, a layer for each year, with the badges of that year as fossils. She has heard of a treasure. He digs. Deep down, in a dry cave, lies the very first badge, from 2017. She sits down on his head, and the old badge wakes up. Then they fly off together, into the sunset on his television.

- **He is the badger**: hardware. Big, pale warm grey, purple lines, pointed ears, bushy tail, purple sunglasses. He builds things, digs, worries a bit, and rests with a television under his arm and a home computer on his shoulder. No black and white stripes.
- **She is the snek**: software. Small, yellow, purple lines, sunglasses, curious, always hungry: she eats the lines of code that are typed, and they appear on her skin.
- **They are friends.** Nobody chases anybody.

They are badge.team's mascots: see `ref/`. Please keep them recognisable; how they move and what their faces do is yours. There is also a black and white comic of them, from the badge of Hacker Hotel 2020. It is not in this package: ask whoever sent you this.

## What is wanted, in this order

Number 1 alone would already be wonderful.

1. **He digs, seen from behind** (`whole/dig.png`, `moving/dig.gif`). He does this longest. His head is down, we look at his back, and the earth flies up behind him. One stroke of his right arm is 8 pictures; the program mirrors them for the left arm. We want to see weight and effort. After that, what belongs to it: `begin`, `toss` (he shakes the earth off), `stop`.
2. **The two on a hoverboard, from behind** (`wishes/2-hoverboard.png`, `moving/hoverboard.gif`). They fly away from us. The program leans, turns and shrinks the drawing, so one good picture goes a long way: about 160 x 110 pixels, both level and looking ahead. A second one, where they look at each other, would be lovely.
3. **The last picture: the two as in the logo** (`ref/badgeteam-logo.png`), in pixels, 400 x 240, the whole screen.
4. **The kite of MCH2022** (`ref/mch2022-badge.png`): he sits in the grass, she on his head, they fly a kite. Yellow lines on purple, as on that badge. 400 x 240.
5. **SLAM** (our scribble: `wishes/5-slam-scribble.png`). A door shuts, all is black, only their eyes are left. They look at each other. The word, drawn by hand, about 200 x 80, and the eyes: open, half, shut.
6. **The rest**: walking, sitting, sleeping, sniffing, her head, her coil on his head.

## How to draw it

- **Pixel art.** The screen is 400 x 240, and each pixel is shown as 2 x 2. A pixel is there or not: no anti-aliasing, no half transparent pixels, no blur. Save at 1x (one pixel is one pixel) as PNG with a transparent background.
- **Colours**: `sheets/badger.gpl` and `sheets/snek.gpl` (for Aseprite, GIMP, Krita). Need another one? Ask: it is one line of code. For 2 to 5: at most 64 colours of your own choice.
- **Time**: the screen shows 60 pictures a second; a drawing stays for 2 to 6 of them.

**Draw over our PNGs, and keep their size and their names.** Send back only the files you changed. A script checks them and names every pixel that is wrong. There are two ways into the demo:

**A. Whole pictures, in `whole/`: start here.** All of him in one cell of 72 x 62, the cells next to each other. In Aseprite: *Import Sprite Sheet*, 72 x 62. These come into the film at once, as you drew them: `dig` (8 pictures), `begin` (12), `toss` (8), `stop` (8), `climb` (8) and `walk` (6). Keep the number of pictures, and keep his nose (digging) or his feet (walking) in the same place. In `dig` and `climb` leave the last 3 columns of a cell empty. For the other files in `whole/` the program still needs work from us: ask first.

**B. Parts, in `sheets/`**, if you would rather change only an ear. In the program he is a paper doll: back, arms, ears, tail. `look/` shows the parts 6 times as big, with their names.

- Each part stays in its own cell of 32 x 32. A part of *him* may become bigger, up to the edge of its cell. *Hers* have a fixed size: the lighter box in `look/snek.png`.
- The number of parts is fixed, except for the leg that walks: 6, or all 12 cells of that row.
- Do not draw the outline around his parts: the program does. Lines inside a part are yours. Where a part goes on under another one there must be no outline: put the bright green "NO LINE HERE" there. It is never seen.

**His glasses** are a darker purple than the lines, with three light blues. On the badge they are all the same purple, and a white light runs over them: first blue 3, then 2, then 1.

The program itself makes her body (so that she can wind, with the letters on it), her tongue, the picture on the television, the earth that flies, and all letters.

## Licence and credit

The mascots are by Stichting Badge.Team, under **CC BY 4.0**: everybody may use and change them, with the name of the maker. Your pictures of them would be under the same licence. Your name, or the name you like to be called by, comes in the demo, in its README and in the app. Tell us how to write it.

## When

The release is at Hacker Hotel, on **19 February 2027**. That date is fixed. The others are only a **proposal**:

- **mid January** (15 January): a first sketch of 1, one or two pictures, to see if we mean the same;
- **end of January** (31 January): 1 and 2 done, and whatever else you enjoyed doing.

What is not ready stays as it is now, so nothing can go wrong. Too much, too little, a better idea? Say so. Send a sketch or a question to whoever gave you this.

## In this package

| | |
|---|---|
| `overview.png`, `film.mp4` | all there is and what we wish for; the film |
| `moving/` | each movement as it runs now, 4 times as big |
| `whole/` | way A: all of him, 1x |
| `sheets/`, `look/` | way B: the parts, 1x, with palettes; and big, with names |
| `wishes/` | the hoverboard as it is now, 1x; our scribble of SLAM |
| `screens/` | six pictures of the screen, 1x |
| `ref/` | badge.team's own: the logo, an older sketch, the MCH2022 badge |
