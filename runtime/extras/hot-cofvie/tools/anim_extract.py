"""Extracts clip dictionaries by name from GTA VI's anim.rpf (or a story pack): their joined system pages, as the
game holds them before pointer fix-up (pointers are 0x5000_0000 + page offset). Uses mandy's readers.

Usage: python -I anim_extract.py <archive.rpf> <out dir> <dictionary name>... [--jobs N] [--mandy <checkout>]
                                  [--at <name>=<offset>:<stored>:<raw 0|1>[,...]]...
--at: where a dictionary's streams are (as anim_clips.segment gives them) when that is known for the build. They are
read directly and checked (the dictionary's name hash, and that it parses); only what is not found so is walked for.
Runs at below-normal priority, so it can run while the game is played. The archive is walked by rpf_walk.py (in
parts, N processes at once; a walk the catalogue already made is reused).
"""
import argparse
import ctypes
import mmap
import os
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # rpf_walk (-I leaves the script's folder out)
import rpf_walk  # noqa: E402


def below_normal():
    try:  # BELOW_NORMAL_PRIORITY_CLASS: the game's threads come first (the workers inherit it)
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)
    except Exception:
        pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("archive")
    ap.add_argument("out")
    ap.add_argument("names", nargs="+")
    ap.add_argument("--jobs", type=int, default=max(1, min(16, (os.cpu_count() or 4) - 2)))
    ap.add_argument("--at", action="append", default=[])
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    a = ap.parse_args()
    below_normal()
    sys.path.insert(0, os.path.join(a.mandy, "tools"))
    import anim_clips
    import anim_index
    wanted = {anim_index.joaat32(n): n for n in a.names}
    os.makedirs(a.out, exist_ok=True)
    found = {}

    def keep(name, segments, data, d):
        path = os.path.join(a.out, name.replace("@", "_") + ".bin")
        with open(path, "wb") as f:
            f.write(data)
        found[name] = (segments[0][0], len(data))
        print("%s: offset 0x%X, %d bytes, %d clips -> %s" % (name, segments[0][0], len(data), len(d["clips"]), path))

    # where the build keeps them (--at): read directly, checked
    with open(a.archive, "rb") as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as m:
        for spec in a.at:
            name, _eq, where = spec.partition("=")
            try:
                segments = [(int(o, 0), int(st, 0), r == "1") for o, st, r in (x.split(":") for x in where.split(","))]
                data = b""
                for off, stored, raw in segments:
                    data += m[off:off + stored] if raw else zlib.decompressobj().decompress(m[off:off + stored])
                ok = len(data) >= 0x6C and int.from_bytes(data[0x68:0x6C], "little") == anim_index.joaat32(name)
                d = anim_clips.parse_dictionary(anim_clips.System(data)) if ok else None
            except Exception:  # not there in this archive: found by walking instead
                d = None
            if d is not None and d["hash"] == anim_index.joaat32(name) and name in a.names:
                keep(name, segments, data, d)
            else:
                print("%s: not where this build keeps it; walking the archive for it" % name)
    if len(found) == len(wanted):
        return 0
    rows = rpf_walk.walk(a.archive, a.jobs, mandy=a.mandy)
    with open(a.archive, "rb") as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as m:
        groups, _u, _g = anim_clips.group(m, rows)
        for _i, parts in groups:
            first = anim_clips.segment(rows, parts[0])
            head = zlib.decompressobj().decompress(m[first[0]:first[0] + first[1]])
            if len(head) < 0x6C or int.from_bytes(head[0x68:0x6C], "little") not in wanted:
                continue
            if wanted[int.from_bytes(head[0x68:0x6C], "little")] in found:
                continue
            data = b""
            for off, stored, raw in (anim_clips.segment(rows, k) for k in parts):
                data += m[off:off + stored] if raw else zlib.decompressobj().decompress(m[off:off + stored])
            d = anim_clips.parse_dictionary(anim_clips.System(data))
            keep(wanted[d["hash"]], [first], data, d)
            if len(found) == len(wanted):
                break
    for n in a.names:
        if n not in found:
            print("not found: " + n)
    return 0 if len(found) == len(wanted) else 1


if __name__ == "__main__":
    sys.exit(main())
