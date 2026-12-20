#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The package for a graphic artist: tools/kit.py [DIR] (default: artist-kit)

Needs PIL, ffmpeg, SDL2 and a built desktop/badger. All pictures come from the
program as it is now: make it again after a change. README.md in DIR is written by
hand and stays. ref/ is not in git: without it the folder ref of the package is left out.
"""
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

import art

ROOT = Path(__file__).resolve().parent.parent
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "artist-kit").resolve()
TMP = tempfile.TemporaryDirectory()
WORK = Path(TMP.name)
W, H = 72, 62  # of poses.c
DARK, FUR, GOLD, WHITE = (44, 40, 52), (214, 204, 197), (255, 198, 74), (255, 255, 255)

# What he does, as poses.c names it. Then which of them the overview shows, if not all
MOVES = [
    ("dig", "He digs", "One stroke of his right arm. The left arm: the same, mirrored", None),
    ("begin", "He begins", "Looks down, stands up, rubs his paws, dives", (0, 1, 2, 3, 7, 8, 9, 11)),
    ("toss", "He shakes the earth off his head", "", (0, 1, 3, 5)),
    ("stop", "He stops, and looks round at us", "", (0, 2, 3, 6)),
    ("climb", "He climbs", "The digging upside down, with the back of his head", (0, 2, 4, 6)),
    ("walk", "He walks", "", None),
    ("tunnel", "He digs to the side", "", (0, 2, 3, 5)),
    ("stand", "He stands; he looks at you; he is happy", "", (0,)),
    ("look", "", "", (0,)),
    ("happy", "", "", (0, 2)),
    ("sniff", "He sniffs; he scratches behind his ear", "", (0, 2)),
    ("scratch", "", "", None),
    ("tired", "He wipes his brow", "", (0, 1, 2, 4)),
    ("sit", "He rests, with television and home computer", "", (0, 2, 4, 6)),
    ("sleep", "He sleeps, and wakes up", "", None),
    ("wake", "", "", None),
    ("hat", "With his hat", "", None),
    ("hat-walk", "", "", None),
    ("hat-dig", "", "", None),
]
TOP = "import world\nworld.years()\n"
CUP = ("import world\nworld.fill(world.dirt, 0, 80, 400, 700)\nworld.fill(world.stone, 150, 175, 100, 14)\n"
       "world.fill(world.stone, 150, 120, 12, 60)\nworld.fill(world.stone, 238, 120, 12, 60)\n")
SNAKE = TOP + "b = Badger(200)\n#wait 4\nimport snake\n"
# name, what is typed, from and to second after that, the piece of the screen: x, y, w, h
GIFS = [
    ("walk", TOP + "b = Badger(60)\n#wait 2.5\nb.right(240)\n", 0.4, 3.6, (50, 60, 200, 56)),
    ("dig-begins", TOP + "b = Badger(200)\n#wait 4\nb.dig()\n", 0, 2.5, (152, 50, 96, 112)),
    ("dig", TOP + "b = Badger(200)\n#wait 4\nb.dig()\n", 3, 6.6, (152, 60, 96, 100)),
    ("dig-stops", TOP + "b = Badger(200)\n#wait 4\nb.dig()\n#wait 4\nb.stop()\n", 0, 2.8, (152, 80, 96, 90)),
    ("sniff", TOP + "b = Badger(200)\n#wait 3\nb.jump()\n#wait 2\nb.jump()\n#wait 2\n", 4.2, 6.2, (152, 56, 96, 56)),
    ("scratch", TOP + "b = Badger(200)\n", 5.1, 6.7, (152, 56, 96, 56)),
    ("sit-with-tv", TOP + "b = Badger(200)\n", 7.4, 12.4, (152, 56, 96, 56)),
    ("sleep", TOP + "b = Badger(200)\n#wait 60\nimport beat\n#wait 32\nimport beat\n", 8, 12, (152, 56, 96, 56)),
    ("climb", CUP + "b = Badger(200)\n#wait 3\nb.dig()\n", 3.5, 6.5, (162, 60, 136, 110)),
    ("she-comes", SNAKE, 1.5, 6, (150, 40, 180, 140)),
    ("she-travels", SNAKE, 15, 20.5, (40, 20, 230, 110)),
    ("she-rides", SNAKE, 22, 27, (152, 46, 96, 66)),
    ("hoverboard", "import world\nworld.dimensions(3)\n", 5, 7.2, (100, 70, 206, 166)),
]
FILM = [(14, 30), (33, 70), (72, 83), (90, 103), (119, 129), (139, 166)]  # without the drawing of the hotel, at the beginning and at the end: that is not ours


def run(*a, **k):
    return subprocess.run([str(x) for x in a], check=True, **k)


def build(name, without):
    cc = ["cc", "-O1", "-Idesktop", "-Isrc", "-Isrc/py", "-Idesktop/micropython_embed", "-Idesktop/micropython_embed/port", "-Imicropython"]
    flags = run("sdl2-config", "--cflags", "--libs", capture_output=True, text=True).stdout.split()
    files = [p for p in sorted((ROOT / "src").glob("*.c")) + sorted((ROOT / "src/py").glob("*.c")) if p.name != without]
    run(*cc, "-o", WORK / name, f"tools/{name}.c", *files, "desktop/mp.a", *flags, "-lm", cwd=ROOT)
    (WORK / f"{name}-out").mkdir()
    run(WORK / name, WORK / f"{name}-out")
    return WORK / f"{name}-out"


def poses():  # for the folder whole; and as the badge shows them, for the overview
    d = build("poses", "badger.c")
    letters = {name: [f.read_text().split() for f in sorted(d.glob(f"{name}-[0-9][0-9].txt"))] for name, *_ in MOVES}
    art.write_whole(OUT, letters)
    seen = {k: art.rgb(shown if shown is not None else c) for k, (c, shown, _) in art.BADGER_COLOURS.items()}
    sheets = {}
    for name, pictures in letters.items():
        sheets[name] = []
        for p in pictures:
            im = Image.new("RGBA", (W, H))
            for y, r in enumerate(p):
                for x, k in enumerate(r):
                    if k != ".":
                        im.putpixel((x, y), (*seen[k], 255))
            sheets[name].append(im)
    return sheets


def team():
    """The two on the hoverboard: five pictures, 176 x 144 each."""
    d, out = build("team", "space.c"), []
    line = (*art.rgb(0x682684), 255)
    for n in range(5):
        a, b = (Image.open(d / f"team-{n:02}-{i}.ppm").convert("RGB").crop((118, 58, 118 + 176, 58 + 144)) for i in (0, 1))
        im = Image.new("RGBA", a.size)
        for y in range(a.height):
            for x in range(a.width):
                p, q = a.getpixel((x, y)), b.getpixel((x, y))
                if p == q:
                    im.putpixel((x, y), (*p, 255))
                elif p != (0, 255, 0) and q != (0, 0, 255):  # a soft edge of a line
                    im.putpixel((x, y), line)
        out.append(im)
    sheet = Image.new("RGBA", (176 * 5, 144))
    for i, im in enumerate(out):
        sheet.paste(im, (i * 176, 0))
    sheet.save(OUT / "wishes" / "2-hoverboard.png", optimize=True)
    return out


def slam():
    """Only to say what is meant: three pictures of 200 x 120, no example of how to draw."""
    out = []
    for n in range(3):
        im = Image.new("RGB", (200, 120), (0, 0, 0))
        d = ImageDraw.Draw(im)
        if n == 0:
            for x, (a, b) in enumerate(((0, 4), (-3, 1), (2, 6), (-1, 3))):  # four letters of bars, each a bit askew
                x = 22 + x * 41
                for bar in (((0, 0, 32, 10), (0, 0, 10, 34), (0, 26, 32, 36), (22, 26, 32, 60), (0, 52, 32, 62)), ((0, 0, 10, 62), (0, 52, 32, 62)),
                            ((0, 0, 10, 62), (22, 0, 32, 62), (0, 0, 32, 10), (0, 28, 32, 38)), ((0, 0, 8, 62), (24, 0, 32, 62), (9, 6, 13, 20), (19, 6, 23, 20), (13, 16, 19, 32)))[(x - 22) // 41]:
                    d.rectangle((x + bar[0], 28 + a + bar[1], x + bar[2], 28 + a + bar[3]), WHITE)
        else:
            for cx, cy, rx in ((62, 74, 11), (92, 74, 11), (136, 62, 6), (151, 62, 6)):  # his, and hers: smaller
                d.ellipse((cx - rx, cy - rx, cx + rx, cy + rx), WHITE)
                look = 3 if n == 1 else (4 if cx < 120 else -2)
                d.ellipse((cx + look - rx // 3, cy - rx // 3, cx + look + rx // 3, cy + rx // 3), (0, 0, 0))
                if n == 2 and cx < 120:
                    d.rectangle((cx - rx, cy - rx, cx + rx, cy - 2), (0, 0, 0))
        out.append(im)
    sheet = Image.new("RGB", (600, 120))
    for i, im in enumerate(out):
        sheet.paste(im, (i * 200, 0))
    sheet.save(OUT / "wishes" / "5-slam-scribble.png", optimize=True)
    return out


def shots(name, lines, times):
    d = WORK / name
    d.mkdir()
    (d / "lines.txt").write_text(lines)
    files = [d / f"{i:04}.ppm" for i in range(len(times))]
    run(ROOT / "desktop/badger", *(["--run", d / "lines.txt"] if lines else ["--shot"]), *[x for t, f in zip(times, files) for x in (f"{t:.3f}", f)], stdout=subprocess.DEVNULL)
    return [Image.open(f).convert("RGB") for f in files]


def gif(job):
    name, lines, a, b, (x, y, w, h) = job
    frames = [im.crop((x, y, x + w, y + h)) for im in shots(name, lines, [a + i / 20 for i in range(int((b - a) * 20))])]
    every = Image.new("RGB", (w, h * len(frames)))
    for i, im in enumerate(frames):
        every.paste(im, (0, i * h))
    colours = every.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    out = [im.quantize(palette=colours, dither=Image.Dither.NONE).resize((w * 4, h * 4), Image.NEAREST) for im in frames]
    out[0].save(OUT / "moving" / f"{name}.gif", save_all=True, append_images=out[1:], duration=50, loop=0, optimize=False)
    return name, frames


def overview(sheets, frames, riders, scribble, screens):
    """One tall picture for a phone: the story, what is wanted, and all that there is."""
    left, right = 4, 64  # the columns of a picture that are used
    big, mid, small = ImageFont.load_default(44), ImageFont.load_default(34), ImageFont.load_default(27)
    bits, y = [], 0

    def put(what, height):
        nonlocal y
        bits.append((y, what))
        y += height

    def text(t, font=mid, colour=WHITE, height=50):
        put(lambda d, im, at: d.text((24, at + 4), t, colour, font), height)

    def wish(n, t, *more):
        put(lambda d, im, at: d.line((24, at + 22, 1056, at + 22), (90, 84, 104), 2), 40)
        put(lambda d, im, at: (d.ellipse((24, at, 76, at + 52), GOLD), d.text((50, at + 26), str(n), DARK, mid, anchor="mm"), d.text((92, at + 2), t, WHITE, big)), 64)
        for m in more:
            text(m, small, FUR, 38)

    def pictures(ims, per, z):  # so many in a row, z times as big
        wide = 1080 // per
        for i in range(0, len(ims), per):
            row = ims[i:i + per]
            boxes = [im.getbbox() for im in row]
            if any(b[0] < left or b[2] > right for b in boxes):
                sys.exit(f"overview: a picture is wider than {right - left}: {boxes}")
            top, low = min(b[1] for b in boxes), max(b[3] for b in boxes)

            def draw(d, im, at, row=row, top=top, low=low):
                for j, p in enumerate(row):
                    p = p.crop((left, top, right, low)).resize(((right - left) * z, (low - top) * z), Image.NEAREST)
                    im.paste(p, (j * wide + (wide - p.width) // 2, at), p)
            put(draw, (low - top) * z + 18)

    def beside(ims, height, names=()):  # next to each other, with a gap of 8
        ims = [im.convert("RGBA") for im in ims]

        def draw(d, im, at):
            x = (1080 - sum(p.width for p in ims) - 8 * (len(ims) - 1)) // 2
            for i, p in enumerate(ims):
                im.paste(p, (x, at + (height - p.height) // 2), p)
                if i < len(names):
                    d.text((x + 4, at + height + 4), names[i], FUR, small)
                x += p.width + 8
        put(draw, height + (46 if names else 12))

    def part_of(im, w, h, z):  # of its middle
        x, y0 = (im.width - w) // 2, (im.height - h) // 2
        return im.crop((x, y0, x + w, y0 + h)).resize((w * z, h * z), Image.NEAREST)

    def some(name, n):
        f = frames[name]
        return [f[i * (len(f) - 1) // (n - 1)] for i in range(n)]

    text(">>> badger", big, GOLD, 62)
    text("A demo for ten years of badge.team. This is how it looks today,", small, FUR, 38)
    text("typed pixel by pixel by an AI. Wanted: somebody who can draw.", small, FUR, 52)
    for a, b in ((0, 1), (2, 3)):
        beside([screens[k][1].resize((532, 319), Image.NEAREST) for k in (a, b)], 319, [screens[k][0] for k in (a, b)])
    wish(1, "He digs, seen from behind", "He does this longest. We want to see weight and effort.")
    for i, (name, title, more, which) in enumerate(MOVES):
        if name == "walk":
            break
        if i:
            text(title, mid, WHITE, 48)
        text(more, small, FUR, 42) if more else None
        pictures([sheets[name][k] for k in which or range(len(sheets[name]))], 4, 4)
    wish(2, "The two on a hoverboard, from behind", "The program turns and shrinks them: one drawing goes a long way.")
    beside([riders[1].resize((528, 432), Image.NEAREST), riders[3].resize((528, 432), Image.NEAREST)], 432)
    ref = ROOT / "ref"
    if ref.is_dir():
        wish(3, "The logo, as the last picture", "400 x 240 pixels, the whole screen")
        logo = Image.open(ref / "badgeteam-logo.png").convert("RGBA")
        paper = Image.new("RGBA", logo.size, "white")
        paper.alpha_composite(logo)
        beside([paper.resize((paper.width * 480 // paper.height, 480))], 480)
        wish(4, "The kite of MCH2022", "400 x 240: yellow lines on purple, after the drawing on that badge")
        kite = Image.open(ref / "mch2022-badge.png").convert("RGBA")
        paper = Image.new("RGBA", kite.size, DARK)
        paper.alpha_composite(kite)
        beside([paper.crop((690, 380, 1080, 710)).resize((532, 450)), paper.crop((130, 20, 520, 350)).resize((532, 450))], 450)
    wish(5, "SLAM", "A door shuts. Black. Only their eyes are left. (Our scribble!)")
    beside([im.resize((354, 212), Image.NEAREST) for im in scribble], 212)
    wish(6, "The rest", "If you like it here.")
    i = [m[0] for m in MOVES].index("walk")
    while i < len(MOVES):
        row, title = [], MOVES[i][1]
        while not row or (i < len(MOVES) and not MOVES[i][1]):
            name, _, _, which = MOVES[i]
            row += [sheets[name][k] for k in which or range(len(sheets[name]))]
            i += 1
        text(title)
        pictures(row, 6 if len(row) == 6 else 4, 3 if len(row) == 6 else 4)
    text("She comes up, and says hello")
    beside([part_of(im, 177, 140, 2) for im in some("she-comes", 3)], 280)
    text("She travels, through air and earth")
    for row in (some("she-travels", 4)[:2], some("she-travels", 4)[2:]):
        beside([part_of(im, 230, 110, 2) for im in row], 220)
    text("She rides on his head")
    beside([part_of(im, 88, 66, 4) for im in some("she-rides", 3)], 264)
    im = Image.new("RGB", (1080, y + 24), DARK)
    d = ImageDraw.Draw(im)
    for at, what in bits:
        what(d, im, at)
    im.save(OUT / "overview.png", optimize=True)
    print("overview.png", im.size)


def film():
    run(ROOT / "desktop/badger", "--video", int(FILM[-1][1] + 1), WORK / "v", WORK / "a", stdout=subprocess.DEVNULL)
    cut = ""
    for i, (a, b) in enumerate(FILM):
        cut += f"[0:v]trim={a}:{b},setpts=PTS-STARTPTS[v{i}];[1:a]atrim={a}:{b},asetpts=PTS-STARTPTS,afade=d=0.4,afade=t=out:st={b - a - 0.4}:d=0.4[a{i}];"
    cut += "".join(f"[v{i}][a{i}]" for i in range(len(FILM))) + f"concat=n={len(FILM)}:v=1:a=1[v][a];[v]scale=800:480:flags=neighbor[w]"
    run("ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb565le", "-s", "400x240", "-r", "30", "-i", WORK / "v", "-f", "s16le", "-ar", "48000", "-ac", "2", "-i", WORK / "a",
        "-filter_complex", cut, "-map", "[w]", "-map", "[a]", "-c:v", "libx264", "-preset", "medium", "-crf", "33", "-pix_fmt", "yuv420p", "-threads", "4", "-c:a", "aac", "-b:a", "112k",
        "-movflags", "+faststart", OUT / "film.mp4")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for d in ("moving", "screens", "wishes"):
        (OUT / d).mkdir(exist_ok=True)
    run(sys.executable, ROOT / "tools/art.py", "export", OUT)
    run(sys.executable, ROOT / "tools/art.py", "look", OUT)
    sheets = poses()
    with ThreadPoolExecutor(3) as pool:
        frames = dict(pool.map(gif, GIFS))
    riders, scribble = team(), slam()
    names = ("surface", "digging", "snek", "cave", "flight", "tunnel")
    screens = dict(zip(names, shots("film", "", [19, 45, 102, 126, 148, 163])))
    for name, im in screens.items():
        im.save(OUT / "screens" / f"{name}.png", optimize=True)
    overview(sheets, frames, riders, scribble, [(t, screens[n]) for n, t in (("digging", "He digs for treasure"), ("snek", "She comes along"), ("cave", "The first badge wakes up"), ("flight", "They fly off"))])
    film()
    if (ROOT / "ref").is_dir():
        (OUT / "ref").mkdir(exist_ok=True)
        for name in ("badgeteam-logo", "mascot-sketch", "mch2022-badge"):  # badge.team's own, and no others
            im = Image.open(ROOT / "ref" / f"{name}.png")
            im.info = {}
            im.save(OUT / "ref" / f"{name}.png", optimize=True)
    target = OUT.with_suffix(".zip")
    target.unlink(missing_ok=True)
    files = sorted(p for p in OUT.rglob("*") if p.is_file())
    files.sort(key=lambda p: p.name != "README.md")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as z:
        for p in files:
            z.write(p, Path(OUT.name) / p.relative_to(OUT))
    print(f"{target}: {len(files)} files, {target.stat().st_size / 1e6:.1f} MB")
    if target.stat().st_size > 20e6:
        sys.exit("more than 20 MB: too big to send. Cut the film (FILM) or a GIF (GIFS)")


if __name__ == "__main__":
    main()
