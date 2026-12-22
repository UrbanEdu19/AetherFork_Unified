"""Builds an animation patch: a template clip's animations (its layers) re-encoded with the motion of a source clip,
on the template's own track lists (so each animation's track-list signature at +0x2C stays right). The game's
copy of the template is then patched in memory (the Hot CofVIe core, `animpatch`): only each layer animation's
sequence blocks (+0x50) and frames per block (+0x26) change. Blocks are kept no larger than the template's largest
(+0x48), which stays, as do frames, duration and tracks.

Source motion is matched by (bone hash, track type hash) and stretched to the template's length. A track the source
does not have keeps the template's value if it holds still there; if it moves, it gets the rest value instead (the
skeleton's local pose for a known bone, else identity / zero / scale 1 / 0), as it would stay when the source
plays. (First test: Capsule_Offset kept the pushups' rise and tilt and the arms-crossed body pulsed with it.) Source and template are clip dictionaries as anim_extract.py writes
them (system pages), both GTA VI; tools for other games produce the same per-track frames.

Patch file (little-endian): b"VIAP", u32 version 1, u32 dictionary hash, u32 clip hash, u32 layer count; per layer:
u32 layer index, u32 track count, u32 crc32 of its track list (12-byte entries), u16 frames, u16 frames per block,
f32 duration, u32 largest block, u32 block count, then per block u32 size and the block (header + data).

Usage: python -I anim_patch.py <template.bin> <template clip> <source.bin> <source clip> <out.viap> [--check]
       [--layers 0,1]  (only those layers; the patch may hold any subset, the core patches what it lists)
"""
import argparse
import json
import math
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vi_anim  # noqa: E402

SYSTEM = 0x50000000
# quantising precision steps (see build), tried at the template's own frames per block before smaller blocks: the
# game's block layout is worth more than precision (2e-3 is about 0.2 degrees; VI's own data is about 1e-3 on fingers)
TOLS = (1e-5, 3e-5, 1e-4, 3e-4, 5e-4, 1e-3, 2e-3)
CHECK_DEGREES = 0.5   # --check passes below this (2e-3 per quaternion component is at most about 0.4 degrees)
# Precision comes before the template's block layout: at 2e-3 a hand at the end of a five-bone chain jitters about
# 5 mm from frame to frame, 12 mm at worst (2026-12-10: the user saw "little pulses" on planted hands and feet in the
# built scenes; measured on the cowgirl patch). The game takes any frames per block of its own set (patches have
# changed the template's 1 block to 2-4 since the start), so blocks get fewer frames until this precision fits.
PRECISION = 1e-4


def load(path, mandy):
    sys.path.insert(0, os.path.join(mandy, "tools"))
    import anim_clips
    data = open(path, "rb").read()
    s = anim_clips.System(data)
    return anim_clips, s, anim_clips.parse_dictionary(s)


def clip_by_name(d, name):
    h = vi_anim.joaat(name)
    for c in d["clips"]:
        if c.get("hash") == h or (c.get("name") or "").lower().replace("pack:/", "").replace(".clip", "") == name.lower():
            return c
    raise SystemExit("clip %s not in dictionary %s" % (name, d["name"]))


def nlerp(a, b, t):
    if sum(x * y for x, y in zip(a, b)) < 0:
        b = tuple(-x for x in b)
    q = tuple(x + (y - x) * t for x, y in zip(a, b))
    n = math.sqrt(sum(x * x for x in q)) or 1.0
    return tuple(x / n for x in q)


def resample(frames, n_out):
    """frames spread over the same time span as n_out frames (stretched)."""
    n_in = len(frames)
    if n_in == n_out:
        return list(frames)
    out = []
    for i in range(n_out):
        f = i * (n_in - 1) / max(1, n_out - 1)
        f0 = int(math.floor(f))
        f1 = min(n_in - 1, f0 + 1)
        t = f - f0
        a, b = frames[f0], frames[f1]
        out.append(nlerp(a, b, t) if len(a) == 4 else tuple(x + (y - x) * t for x, y in zip(a, b)))
    return out


TRACK_ROTATION, TRACK_TRANSLATION, TRACK_SCALE = (vi_anim.joaat(n) for n in ("bonerotation", "bonetranslation", "bonescale"))


def rest_values(skeleton):
    """{(bone hash, track type): frame value} of a skeleton JSON (name, rotation, translation per joint)."""
    rest = {}
    if skeleton and os.path.exists(skeleton):
        for j in json.load(open(skeleton, encoding="utf-8")):
            h = vi_anim.joaat(j["name"].lower())
            rest[(h, TRACK_ROTATION)] = tuple(j["rotation"])
            rest[(h, TRACK_TRANSLATION)] = tuple(j["translation"])
    return rest


def neutral(bone, ttype, frame, rest):
    if (bone, ttype) in rest:
        return rest[(bone, ttype)]
    if ttype == TRACK_SCALE:
        return (1.0,) * len(frame)
    if len(frame) == 4:
        return (0.0, 0.0, 0.0, 1.0)
    return (0.0,) * len(frame)


def still(frames):
    return all(max(abs(a - b) for a, b in zip(f, frames[0])) < 1e-5 for f in frames)


def layer_animations(ac, s, clip):
    """[(layer index, animation dict)] of a clip, by animation offset."""
    anims = {}
    return [(i, ref["animation"]) for i, ref in enumerate(clip["animations"])]


def find_animation(d, offset):
    for pk in d["packs"]:
        for an in pk["animations"]:
            if an["offset"] == offset:
                return an
    raise SystemExit("layer animation at 0x%x is not in a local pack" % offset)


def vi_source(source, sclip, mandy):
    """Every track of a GTA VI clip: {(bone, type): frames} (the longest layer wins if a track is in several)."""
    ac, ss, sd = load(source, mandy)
    sc = clip_by_name(sd, sclip)
    src = {}
    for _i, off in layer_animations(ac, ss, sc):
        an = find_animation(sd, off)
        frames, total = ac.decode_animation(ss, an)
        for k, (bone, ttype, _fmt) in enumerate(an["tracks"]):
            if k in frames and (len(src.get((bone, ttype), [])) < total):
                src[(bone, ttype)] = frames[k]
    return src


def at_fraction(frames, x):
    """A track's value at fraction x (0..1) of its span (nlerp for quaternions)."""
    f = max(0.0, min(1.0, x)) * (len(frames) - 1)
    i = int(math.floor(f))
    j = min(len(frames) - 1, i + 1)
    a, b = frames[i], frames[j]
    return nlerp(a, b, f - i) if len(a) == 4 else tuple(p + (q - p) * (f - i) for p, q in zip(a, b))


def encode_layer(L, precision=None):
    """Encodes a planned layer (build with encode=False): sets its blocks ("seqs"), frames per block and a report.
    Blocks are no larger than the template's own largest (the game may size a decompression buffer from it), with
    frames per block from the game's own set ((fpb + 1) a multiple of 16). First choice: the finest precision down
    to `precision` (default PRECISION) at the template's own frames per block; then `precision` at the most frames
    per block that hold it; only if even 15 frames a block cannot, the coarser steps of TOLS (VI's own data is about
    1e-3 on fingers) at the template's frames per block and fewer."""
    spec, total, limit = L["spec"], L["frames"], L["limit"]
    fpb0 = L["fpb0"] or 127
    precision = PRECISION if precision is None else precision
    cache = {}

    def enc(use, tol):
        if (use, tol) not in cache:
            seqs = vi_anim.encode_animation(spec, total, use, tol, L["mover"], L["rebuild"])
            cache[(use, tol)] = (seqs, max(len(q) for q in seqs) <= limit)
        return cache[(use, tol)]

    choice = None
    for tol in [t for t in TOLS if t <= precision]:
        if enc(fpb0, tol)[1]:
            choice = (fpb0, tol)
            break
    if choice is None:
        tol = max(t for t in TOLS if t <= precision)
        options = [c for c in vi_anim.FPB_CHOICES if c < fpb0]   # descending
        lo, hi = 0, len(options) - 1                             # find the first (largest) that fits
        if options and enc(options[hi], tol)[1]:
            while lo < hi:
                mid = (lo + hi) // 2
                if enc(options[mid], tol)[1]:
                    hi = mid
                else:
                    lo = mid + 1
            choice = (options[lo], tol)
    if choice is None:
        for use in [fpb0] + [c for c in vi_anim.FPB_CHOICES if c < fpb0]:
            for tol in [t for t in TOLS if t > precision]:
                if enc(use, tol)[1]:
                    choice = (use, tol)
                    break
            if choice:
                break
    if choice is None:
        raise SystemExit("layer %d: blocks of 16 frames are still larger than the template's blocks" % L["index"])
    use, tol = choice
    seqs = enc(use, tol)[0]
    L["seqs"], L["fpb"] = seqs, use
    L["report"] = L["report"] % (len(seqs), use, tol, " ".join("%02x" % q[0x1F] for q in seqs))
    return L


def build(template, tclip, source, sclip, mandy, missing="auto", skeleton=None, only=None, verbatim=False,
          keep_r=False, src=None, keep_types=(), prior=None, encode=True):
    """src: {(bone, type): frames spread over the clip} instead of a GTA VI source clip; keep_types: track types
    that always keep the template's own values (e.g. genericcontrol). Each template layer animation gets the source
    inside the clip's window of it ([start, end] at its rate; the rest of the animation, which other clips may
    play, keeps the template's own motion).
    prior: {animation offset: spec} of animations an earlier build (of another clip) already changed: this one
    starts from those frames (clips can share an animation: e.g. a pair's finger layer; the core patches an
    animation once, so both windows must go into one encode). encode=False plans only (see encode_layer)."""
    rest = rest_values(skeleton)
    ac, ts, td = load(template, mandy)
    tc = clip_by_name(td, tclip)
    if src is None:
        src = vi_source(source, sclip, mandy)
    layers, report = [], []
    for li, off in layer_animations(ac, ts, tc):
        if only is not None and li not in only:
            continue
        an = find_animation(td, off)
        own, total = ac.decode_animation(ts, an)
        if prior and off in prior:
            own = {k: list(frames) for k, (_fmt, frames) in enumerate(prior[off])}
        fpb = ts.u16(off + 0x26)
        duration = ts.f32(off + 0x28)
        ref = tc["animations"][li]
        afps = (total - 1) / duration if duration else 30.0
        start, end, rate = ref.get("start", 0.0), ref.get("end", duration), ref.get("rate", 1.0) or 1.0
        f0 = max(0, int(round(start * afps)))
        f1 = min(total - 1, int(round(end * afps)))
        span = max(1e-6, end - start)
        # the mover table (see vi_anim): where the template's blocks have one, ours get one for the same two tracks
        mover = None
        if any(ts.d[at + 0x1F] for at in an["sequences"]):
            types = [t for _b, t, _f in an["tracks"]]
            if types.count(vi_anim.MOVER_TRANSLATION) != 1 or types.count(vi_anim.MOVER_ROTATION) != 1:
                raise SystemExit("layer %d has a mover table but not one mover translation and rotation track" % li)
            mover = (types.index(vi_anim.MOVER_TRANSLATION), types.index(vi_anim.MOVER_ROTATION))
        # the template's rebuilt quaternion component per track (kind 7), from its first block
        rebuild = {}
        if not keep_r:
            _nf, tchans = ac.decode_sequence(ts, an["sequences"][0])
            rebuild = {track: comp for kind, track, comp, _v in tchans if kind == 7}
        spec, taken, rested = [], 0, []
        window = range(f0, f1 + 1)
        for k, (bone, ttype, fmt) in enumerate(an["tracks"]):
            frames = list(own.get(k) or [(0.0, 0.0, 0.0, 1.0) if fmt == 0 else (0.0, 0.0, 0.0)] * total)
            if (bone, ttype) in src and ttype not in keep_types:
                s = src[(bone, ttype)]
                for f in window:
                    frames[f] = at_fraction(s, (f / afps - start) / span)
                taken += 1
            elif ttype not in keep_types:
                inside = frames[f0:f1 + 1]
                if missing == "neutral" or (missing == "auto" and not still(inside)):
                    v = neutral(bone, ttype, inside[0], rest)
                    for f in window:
                        frames[f] = v
                    rested.append("%08x/%s" % (bone, ac.TRACK_TYPES.get(ttype, "%08x" % ttype)))
            spec.append((vi_anim.FMT_QUAT if fmt == 0 and len(frames[0]) == 4 else fmt, frames))
        # Blocks no larger than the template's own largest (the game may size a decompression buffer from it).
        # Frames per block only from the game's own set ((fpb + 1) a multiple of 16), the template's first; at
        # each, the precision steps down from vi_anim.TOL to TOLS[-1] (the game's own data is coarser still,
        # about 1e-3 on fingers) before fewer frames go in each block.
        limit = ts.u32(off + 0x48)
        seqs = None
        tl, n = ts.array(off + 0x60)
        track_bytes = bytes(ts.d[tl:tl + 12 * n])
        if not verbatim:
            L = {"index": li, "tracks": n, "crc": zlib.crc32(track_bytes), "frames": total, "fpb0": fpb,
                 "duration": duration, "offset": off, "spec": spec, "limit": limit, "mover": mover, "rebuild": rebuild,
                 "report": "layer %d: %d tracks (%d from the source), %d frames (window %d..%d), %%d blocks (fpb %%d, "
                           "template %d), precision %%g, mover entries %%s%s"
                           % (li, n, taken, total, f0, f1, fpb,
                              ("; at rest: " + " ".join(rested)).replace("%", "%%") if rested else "")}
            if encode:
                encode_layer(L)
                report.append(L["report"])
            layers.append(L)
            continue
        if verbatim:
            # control test: the template's own blocks, byte for byte, through the same patch mechanism
            seqs = [bytes(ts.d[at:at + 0x20 + ts.u32(at + 4)]) for at in an["sequences"]]
            tl, n = ts.array(off + 0x60)
            layers.append({"index": li, "tracks": n, "crc": zlib.crc32(bytes(ts.d[tl:tl + 12 * n])), "frames": total,
                           "fpb": fpb, "duration": duration, "seqs": seqs, "offset": off, "spec": spec})
            report.append("layer %d: the template's own %d block(s), fpb %d (verbatim)" % (li, len(seqs), fpb))
            continue
    return td, tc, layers, report


def write(path, td, tc, layers):
    out = b"VIAP" + struct.pack("<4I", 1, td["hash"], tc["hash"], len(layers))
    for L in layers:
        out += struct.pack("<3I2HfII", L["index"], L["tracks"], L["crc"], L["frames"], L["fpb"], L["duration"],
                           max(len(q) for q in L["seqs"]), len(L["seqs"]))
        for q in L["seqs"]:
            out += struct.pack("<I", len(q)) + q
    with open(path, "wb") as f:
        f.write(out)
    return len(out)


def check(template, layers, mandy):
    """Apply the patch to a copy of the template's pages, as the game will in memory, and decode it again."""
    ac, ts, _td = load(template, mandy)
    data = bytearray(ts.d)
    worst = 0.0
    for L in layers:
        ptrs = []
        for q in L["seqs"]:
            data += bytes((-len(data)) % 16)
            ptrs.append(SYSTEM + len(data))
            data += q
        data += bytes((-len(data)) % 16)
        arr = len(data)
        data += b"".join(struct.pack("<Q", p) for p in ptrs)
        struct.pack_into("<QHH", data, L["offset"] + 0x50, SYSTEM + arr, len(ptrs), len(ptrs))
        struct.pack_into("<I", data, L["offset"] + 0x48, max(len(q) for q in L["seqs"]))
        struct.pack_into("<H", data, L["offset"] + 0x26, L["fpb"])
    s2 = ac.System(bytes(data))
    d2 = ac.parse_dictionary(s2)
    for L in layers:
        an = next(a for pk in d2["packs"] for a in pk["animations"] if a["offset"] == L["offset"])
        back, total = ac.decode_animation(s2, an)
        for k, (_fmt, frames) in enumerate(L["spec"]):
            for x, y in zip(frames, back.get(k, frames)):
                if len(x) == 4:
                    dot = abs(sum(a * b for a, b in zip(x, y)))
                    worst = max(worst, math.degrees(2 * math.acos(min(1.0, dot))))
        worst = max(worst, game_sampling(ac, s2, an, L))
    return worst


def game_sampling(ac, s, an, L):
    """Every frame f and its interpolation partner f + 1 read as the game does (block f // fpb, frame f % fpb in it,
    the partner from the same block), against the frames the patch was made from; worst rotation error."""
    fpb, total = L["fpb"], L["frames"]
    blocks = []
    for at in an["sequences"]:
        nf, chans = ac.decode_sequence(s, at)
        blocks.append((nf, ac.assemble_tracks(nf, chans, len(an["tracks"]))))
    if len(blocks) != max(1, -(-(total - 1) // fpb)):
        raise SystemExit("layer %d: %d blocks, the game expects %d" % (L["index"], len(blocks), -(-(total - 1) // fpb)))
    worst = 0.0
    for f in range(total):
        b = min(f // fpb, len(blocks) - 1)
        nf, tracks = blocks[b]
        for g in ((f, f + 1) if f + 1 < total else (f,)):
            local = g - b * fpb
            if local >= nf:
                raise SystemExit("layer %d: frame %d is past block %d (%d frames)" % (L["index"], g, b, nf))
            for k, (_fmt, frames) in enumerate(L["spec"]):
                x, y = frames[g], tracks[k][local] if k in tracks else frames[g]
                if len(x) == 4:
                    dot = abs(sum(a * c for a, c in zip(x, y)))
                    worst = max(worst, math.degrees(2 * math.acos(min(1.0, dot))))
    return worst


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("template")
    ap.add_argument("template_clip")
    ap.add_argument("source")
    ap.add_argument("source_clip")
    ap.add_argument("out")
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--missing", choices=("auto", "template", "neutral"), default="auto",
                    help="tracks the source lacks: auto = template value if still, else rest; template = keep its "
                         "motion; neutral = rest always")
    ap.add_argument("--skeleton", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data",
                                                         "vi_skeleton_female.json"),
                    help="skeleton JSON for rest values (name, rotation, translation)")
    ap.add_argument("--layers", help="only these layers, e.g. 0 or 1,2 (the game keeps its own data on the others)")
    ap.add_argument("--verbatim", action="store_true",
                    help="control test: the template's own blocks byte for byte (the source is not used)")
    ap.add_argument("--own-rebuild", action="store_true",
                    help="test: rebuild the largest quaternion component, not the template's choice")
    a = ap.parse_args()
    only = None if not a.layers else {int(x) for x in a.layers.split(",")}
    td, tc, layers, report = build(a.template, a.template_clip, a.source, a.source_clip, a.mandy, a.missing, a.skeleton,
                                   only, a.verbatim, a.own_rebuild)
    for r in report:
        print(r)
    size = write(a.out, td, tc, layers)
    print("patch %s: %d bytes, dictionary %08X clip %08X" % (a.out, size, td["hash"], tc["hash"]))
    if a.check:
        worst = check(a.template, layers, a.mandy)
        print("check: patched copy decodes back with worst rotation error %.6f degrees" % worst)
        return 0 if worst < CHECK_DEGREES else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
