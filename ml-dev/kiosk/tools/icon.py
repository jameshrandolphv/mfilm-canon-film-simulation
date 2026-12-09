#!/usr/bin/env python3
"""The kiosk's app icon: the film roll from its "Choose Rolls" button (gui.c, icon_roll), on a white
tile on the kiosk's yellow, drawn big. Writes icon.png (1024), mfilm.icns (macOS) and mfilm.ico
(Windows) beside this folder's parent; they are committed, so a build needs no Python.

    python3 ml-dev/kiosk/tools/icon.py        (Pillow)
"""
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "icon"

# gui.c's colours
BEZEL_LITE = (255, 214, 110)
BEZEL = (255, 184, 28)
BEZEL_DARK = (222, 150, 0)
TILE = (255, 248, 232)
ROLL = (120, 80, 20)
LABEL = (255, 214, 128)

S = 2048                    # drawn at twice the size, then halved: smooth edges


def rounded(d, box, r, fill):
    d.rounded_rectangle(box, radius=r, fill=fill)


def main():
    OUT.mkdir(exist_ok=True)
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    # the shape macOS gives its icons: 824 of 1024 across, corners of 185
    m = S * 100 // 1024
    body = (m, m, S - m, S - m)
    r = S * 185 // 1024
    # the yellow, lighter at the top as the kiosk's bezel is
    grad = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(grad)
    for y in range(S):
        t = y / S
        c = tuple(int(BEZEL_LITE[i] + (BEZEL[i] - BEZEL_LITE[i]) * min(1, t * 1.6)) for i in range(3))
        gd.line([(0, y), (S, y)], fill=c + (255,))
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle(body, radius=r, fill=255)
    im.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle(body, radius=r, outline=BEZEL_DARK, width=S // 128)

    # the white tile the button's picture sits on
    tm = S * 250 // 1024
    tile = (tm, tm, S - tm, S - tm)
    rounded(d, tile, S * 110 // 1024, TILE)

    # icon_roll, in its own units (a 42-unit square from gui.c), scaled to fill the tile
    side = tile[2] - tile[0]
    u = side * 0.80 / 34.0                  # the roll is 33 units wide, 32 tall
    ox = tile[0] + (side - 33 * u) / 2 - 6 * u
    oy = tile[1] + (side - 32 * u) / 2 - 4 * u

    def R(x, y, w, h):
        return (ox + x * u, oy + y * u, ox + (x + w) * u, oy + (y + h) * u)

    rounded(d, R(6, 8, 24, 28), 2.4 * u, ROLL)     # the canister
    d.rectangle(R(10, 4, 16, 5), fill=ROLL)        # its spool's end
    d.rectangle(R(29, 14, 10, 16), fill=ROLL)      # the leader
    d.rectangle(R(10, 16, 16, 12), fill=LABEL)     # the label

    big = im.resize((1024, 1024), Image.LANCZOS)
    big.save(OUT / "icon.png")
    big.save(OUT / "mfilm.icns")
    big.save(OUT / "mfilm.ico", sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)])
    print("icon: %s" % ", ".join(str(p.relative_to(HERE.parent)) for p in sorted(OUT.iterdir())))


if __name__ == "__main__":
    main()
