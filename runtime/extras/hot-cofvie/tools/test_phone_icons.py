"""The phone tiles' icons (tools/make_phone_icons.py), without the game.
  python -I tools/test_phone_icons.py
Each is a valid 128 x 128 RGBA PNG (signature, IHDR, IDAT inflating to the right size, IEND, every chunk's CRC), ROUND
(clear corners, and clear where a rounded square would be drawn: (10, 10)), its rim soft (a pixel between clear and full
on the edge), a drawn centre, under 32 KiB (VISE takes up to 8 MiB); the three differ; and the script names the same files.
"""
# selftest: the phone tiles' icons (tools/make_phone_icons.py)
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_phone_icons as mk  # noqa: E402


def check(name, data, fails):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        fails.append(name + ": no PNG signature")
        return None
    pos, idat, ihdr, ended = 8, b"", None, False
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        crc = struct.unpack(">I", data[pos + 8 + n:pos + 12 + n])[0]
        if crc != zlib.crc32(kind + body) & 0xFFFFFFFF:
            fails.append("%s: bad CRC in %s" % (name, kind))
        if kind == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            ended = True
        pos += 12 + n
    if ihdr != (128, 128, 8, 6, 0, 0, 0):
        fails.append("%s: IHDR %s, 128 x 128 RGBA8 was asked for" % (name, ihdr))
    if not ended:
        fails.append(name + ": no IEND")
    raw = zlib.decompress(idat)
    if len(raw) != 128 * (1 + 128 * 4):
        fails.append("%s: %d bytes inflated" % (name, len(raw)))
        return None
    stride = 1 + 128 * 4
    px = lambda x, y: raw[y * stride + 1 + x * 4:y * stride + 5 + x * 4]
    if px(0, 0)[3] != 0 or px(127, 127)[3] != 0:
        fails.append(name + ": the corners are not clear")
    if px(10, 10)[3] != 0 or px(117, 117)[3] != 0:
        fails.append(name + ": not round ((10, 10) is drawn: a rounded square)")
    if not any(0 < px(x, 64)[3] < 255 for x in range(0, 4)):
        fails.append(name + ": the rim is not soft")
    if px(64, 64)[3] != 255:
        fails.append(name + ": the centre is not drawn")
    if len(data) > 32768:   # (the shaded round tiles: 9-13 KB; VISE takes up to 8 MiB)
        fails.append("%s: %d bytes (under 32768 was expected)" % (name, len(data)))
    return raw


def main():
    fails, raws = [], {}
    for name in mk.ICONS:
        raws[name] = check(name, mk.make(name), fails)
    if len(set(raws.values())) != len(raws):
        fails.append("two icons are the same picture")
    script = open(os.path.join(mk.ROOT, "scripts", "hotcofvie.luau"), encoding="utf-8").read()
    named = set(re.findall(r'icon = (?:if mode == "own" then )?"(\w+\.png)"', script))
    if named != set(mk.ICONS):
        fails.append("the script names %s, the tool makes %s" % (sorted(named), sorted(mk.ICONS)))
    for f in fails:
        print("FAIL", f)
    if not fails:
        print("phone icons test: passed (%d PNGs, 128 x 128, CRCs and sizes right, named by the script)" % len(mk.ICONS))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
