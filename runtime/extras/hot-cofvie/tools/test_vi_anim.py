"""Round trip for vi_anim.py: real GTA VI animations (anim.rpf) decoded with mandy's reader, re-encoded with
vi_anim, decoded again with mandy's reader, and compared track by track, frame by frame.

Usage: python -I test_vi_anim.py <anim.rpf> [--mandy <checkout>] [--dicts N]
Reads the archive only; writes nothing.
"""
# selftest: no (it needs the game's anim.rpf)
import argparse
import math
import mmap
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vi_anim  # noqa: E402


def angle_between(a, b):
    """Angle between two rotations; both are normalised first (the game stores some quaternions slightly off
    unit length, and this writer stores them normalised)."""
    na = math.sqrt(sum(x * x for x in a)) or 1.0
    nb = math.sqrt(sum(x * x for x in b)) or 1.0
    dot = abs(sum(x * y for x, y in zip(a, b))) / (na * nb)
    return math.degrees(2 * math.acos(min(1.0, dot)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("archive")
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    ap.add_argument("--dicts", type=int, default=120)
    a = ap.parse_args()
    sys.path.insert(0, os.path.join(a.mandy, "tools"))
    import anim_clips
    import anim_index
    rows, _ = anim_index.scan_rpf(a.archive, 1 << 30, 96 << 20)
    worst_deg, worst_val, n_anims, n_tracks, n_frames, failures = 0.0, 0.0, 0, 0, 0, []
    size_real = size_ours = 0
    with open(a.archive, "rb") as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as m:
        groups, _u, _g = anim_clips.group(m, rows)
        for _i, parts in groups[:a.dicts]:
            data = b""
            for off, stored, raw in (anim_clips.segment(rows, k) for k in parts):
                data += m[off:off + stored] if raw else zlib.decompressobj().decompress(m[off:off + stored])
            try:
                s = anim_clips.System(data)
                d = anim_clips.parse_dictionary(s)
            except Exception:
                continue
            for pk in d["packs"]:
                for an in pk["animations"]:
                    try:
                        real, total = anim_clips.decode_animation(s, an)
                    except anim_clips.DecodeError:
                        continue  # kinds this reader does not decode
                    fpb = s.u16(an["offset"] + 0x26) or 127
                    spec = []
                    for k, (_bone, _ttype, fmt) in enumerate(an["tracks"]):
                        frames = real.get(k)
                        if not frames:
                            frames = [(0.0, 0.0, 0.0, 1.0) if fmt == 0 else (0.0, 0.0, 0.0)] * total
                        spec.append((vi_anim.FMT_QUAT if fmt == 0 and len(frames[0]) == 4 else fmt, frames))
                    seqs = vi_anim.encode_animation(spec, total, fpb)
                    blob, offsets = b"", []
                    for q in seqs:
                        blob += bytes((-len(blob)) % 16)
                        offsets.append(len(blob))
                        blob += q
                    ours_s = anim_clips.System(blob)
                    mine = {"sequences": offsets, "tracks": an["tracks"], "frames": total}
                    try:
                        back, total2 = anim_clips.decode_animation(ours_s, mine)
                    except Exception as e:
                        failures.append("%s: %s" % (d["name"], e))
                        continue
                    if total2 != total:
                        failures.append("%s: %d frames back, %d in" % (d["name"], total2, total))
                        continue
                    n_anims += 1
                    size_real += sum(struct.unpack_from("<I", s.d, at + 4)[0] + 0x20 for at in an["sequences"])
                    size_ours += sum(len(q) for q in seqs)
                    for k, frames in real.items():
                        n_tracks += 1
                        for f, (x, y) in enumerate(zip(frames, back[k])):
                            n_frames += 1
                            if len(x) == 4:
                                worst_deg = max(worst_deg, angle_between(x, y))
                            else:
                                worst_val = max(worst_val, max(abs(p - q) for p, q in zip(x, y)))
    print("animations %d, tracks %d, track-frames %d" % (n_anims, n_tracks, n_frames))
    print("worst rotation error %.6f degrees, worst value error %.3g" % (worst_deg, worst_val))
    print("size: game's %d bytes, ours %d bytes (%.1fx; ours quantises to vi_anim.TOL)" % (size_real, size_ours,
                                                                                    size_ours / max(1, size_real)))
    print("failures %d" % len(failures))
    for f in failures[:10]:
        print("  " + f)
    return 1 if failures or worst_deg > 0.01 or worst_val > 1.5 * vi_anim.TOL else 0


if __name__ == "__main__":
    sys.exit(main())
