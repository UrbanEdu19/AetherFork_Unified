"""The phone tiles' icons (scripts/hotcofvie/icons/*.png), made from nothing: a round tile (the game's home grid draws its
icons as circles; the lead's look, 2026-12-16) with a soft inner shade and a bold letter mark. setup.py writes them into
the runner's scripts\\hotcofvie\\icons at install (they are listed in its install manifest).
  python -I tools/make_phone_icons.py [folder]        writes hotcofvie.png, palmline.png, market.png (128 x 128 RGBA)
The default folder is scripts/hotcofvie/icons next to this repository's scripts; give the runner's scripts\\hotcofvie\\icons
to put them where the game reads them. No game art, no photo, nothing explicit; they are not in git (check_repo allows
no PNG; .gitignore names the folder). VISE loads a tile's icon with picture_load: a PNG up to 2048 px a side, and 128 x 128
is the size a phone icon was run at in the game (VISE's docs/ui/pictures.md).
"""
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZE = 128

# 5 x 7 letter shapes
GLYPHS = {
    "H": ["X...X", "X...X", "X...X", "XXXXX", "X...X", "X...X", "X...X"],
    "P": ["XXXX.", "X...X", "X...X", "XXXX.", "X....", "X....", "X...."],
    "A": [".XXX.", "X...X", "X...X", "XXXXX", "X...X", "X...X", "X...X"],
}
# name -> (top colour, bottom colour, letter)
ICONS = {
    "hotcofvie.png": ((232, 150, 40), (196, 88, 24), "H"),
    "palmline.png": ((240, 96, 120), (186, 40, 96), "P"),
    "market.png": ((112, 64, 176), (44, 22, 88), "A"),
}


RADIUS = 62.0                      # the circle's radius in px (128 px across: a pixel of room at the edge)
CENTRE = (SIZE - 1) / 2.0


def coverage(x, y):
    """How much of pixel (x, y) the circle covers, 0..1 (a soft 1.5 px edge, no jagged rim)."""
    d = ((x - CENTRE) ** 2 + (y - CENTRE) ** 2) ** 0.5
    return max(0.0, min(1.0, (RADIUS + 0.75 - d) / 1.5))


def pixels(top, bottom, letter):
    """RGBA rows: a round tile, a vertical gradient darkened softly toward its rim (the inner shade), the letter bold
    in near white with a thin darker edge, centred."""
    glyph = GLYPHS[letter]
    cell = 11                      # one letter dot: 11 px, so the letter is 55 x 77 (bolder than the first cut's 10)
    left, up = (SIZE - 5 * cell) // 2, (SIZE - 7 * cell) // 2

    def dot(x, y):
        gx, gy = (x - left) // cell, (y - up) // cell
        return 0 <= gx < 5 and 0 <= gy < 7 and x >= left and y >= up and glyph[gy][gx] == "X"
    rows = []
    for y in range(SIZE):
        t = y / (SIZE - 1)
        base = [top[i] + (bottom[i] - top[i]) * t for i in range(3)]
        row = bytearray()
        for x in range(SIZE):
            a = coverage(x, y)
            if a <= 0.0:
                row += bytes((0, 0, 0, 0))
                continue
            r = ((x - CENTRE) ** 2 + (y - CENTRE) ** 2) ** 0.5 / RADIUS
            shade = 1.0 - 0.28 * r ** 2      # the inner shade: full colour in the middle, a quarter darker at the rim
            if dot(x, y):
                rgb = (250, 246, 240)
            elif any(dot(x + dx, y + dy) for dx, dy in ((-2, 0), (2, 0), (0, -2), (0, 2))):
                rgb = tuple(round(c * shade * 0.62) for c in base)   # the letter's thin darker edge
            else:
                rgb = tuple(round(c * shade) for c in base)
            row += bytes(rgb + (round(255 * a),))
        rows.append(bytes(row))
    return rows


def png(rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + r for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def make(name):
    top, bottom, letter = ICONS[name]
    return png(pixels(top, bottom, letter))


def main(argv):
    folder = argv[1] if len(argv) > 1 else os.path.join(ROOT, "scripts", "hotcofvie", "icons")
    os.makedirs(folder, exist_ok=True)
    for name in ICONS:
        with open(os.path.join(folder, name), "wb") as f:
            f.write(make(name))
        print("wrote", os.path.join(folder, name))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
