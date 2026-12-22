"""Writes GTA VI animation data: the tracks and sequence blocks of a clip dictionary's animation (`crAnimation`).

The layout is the one mandy's tools/anim_clips.py and OpenRAGE's rage-formats clip6.rs read (VI descends from RDR2).
This writer uses only channel kinds and combinations that real VI data uses:
  * a constant track: kind 0 (static quaternion, x y z; w rebuilt), kind 1 (static vector: a constant 3-vector is
    always kind 1 in VI's data, 7,259 of 7,259 sampled; three kind-2 floats on one vector never occur) or kind 2
    (a float);
  * an animated track: per component, kind 2 when that component stays constant, else kind 4 (quantised: a
    definition {u32 bits, f32 quantum, f32 offset}, then `bits` per frame in the frame row, value = index *
    quantum + offset; the widths are chosen per channel for a maximum error of `tol`). A rotation stores three
    components plus a kind-7 marker that rebuilds the fourth (the one that stays largest; each quaternion's sign
    keeps it positive), or, when every component passes near 0 (a full turn), all four plus a kind-8 marker
    (normalise; at comp 0, as always in VI's data).
Kind 3 (raw f32 per frame) is NEVER written: VI's own data has none (0 of 1,992 sampled sequences), and the
2026-12-08 in-game test showed raw channels misread.
Frames per block: VI's own animations always use fpb with (fpb + 1) a multiple of 16 (all 1,857 sampled);
`FPB_CHOICES` lists them and callers should pick from it.

Sequence block = 0x20-byte header, then (from the header's end):
  channel definitions | frame rows (frame_bytes each, fields LSB first) | u16 counts[11] |
  for each kind: u16 (track << 2 | component) entries, padded to a multiple of 4 entries with (track count << 2)
  (the game reads the padding too: never 0) | mover table.
Header `<5I5H2B`: signature (a cache key in RAGE: unique per block; made from the block's own bytes, the patch's name
(`SALT`) and a count, so two builds of the same inputs are byte for byte the same: random before 2026-12-15), data
length (mover table included), 0,
frame data offset, mover table offset from the header (0x20 + data length - 6 * entries), 2, frames, frame bytes
(the row's bits rounded up to whole u32s), 0 (nonzero only with kind-5 channels, which this writer does not use),
quantised bits (the sum of the kind-4 widths), 11, mover entries (A << 4 | B).

Mover table (read by the game's mover evaluator at image+0x507c300, called twice from +0x507c294/+0x507c2be with
the header's last byte >> 4 and & 15 as counts; a wrong count made it read past the block and crash, 2026-12-08
12:54): on a full-body animation (+0x20 = 0x150), table A lists the channels of the mover translation track (type
7e58c0a0, a vector) and table B those of the mover rotation track (103ca38a, a quaternion), each in channel order,
6 bytes an entry: u8 kind, u8 component, u16 definition offset in u32 words, u16 frame-row bit offset (for kinds
without a definition or a row field: where the walk over the channels stands). A constant mover is one kind-1 and
one kind-0 entry (0x11); a moving one lists its components (0x31, 0x34, 0x35). Other animations (+0x20 = 0x140):
no table, 0. Every re-encode before 2026-12-08 evening had no table (0) on the pushups' full-body layer, so the
game never set the mover (the head turned backwards); `mover_table` builds it, checked against the game's own.
An animation's blocks share their edge frames: block i covers frames [i*fpb, i*fpb + fpb] (fpb + 1 frames).

Track list entries are 12 bytes: joaat(lower-case bone name), joaat(track type: "bonerotation",
"bonetranslation", ...), format (0 quaternion, 2 vector, 4 float).
"""
import hashlib
import math
import struct

KIND_STATIC_QUAT, KIND_STATIC_VEC3, KIND_STATIC_FLOAT, KIND_RAW, KIND_QUANT, KIND_REBUILD_W, KIND_NORMALISE = \
    0, 1, 2, 3, 4, 7, 8
FMT_QUAT, FMT_VEC3, FMT_FLOAT = 0, 2, 4
MOVER_TRANSLATION, MOVER_ROTATION = 0x7E58C0A0, 0x103CA38A   # track types of the mover tables A and B
DEF_BYTES = {0: 12, 1: 12, 2: 4, 4: 12}                       # the fixed-size definitions this writer uses
# (2026-12-15) The block signature: 4 bytes of BLAKE2b over SALT (the caller names the patch it writes), the count of
# blocks encoded so far in this process, the header without its signature and the block's data, odd (never 0, as the
# random one it replaces). Unique per block and per place in practice, as before; it changes whenever the block's
# bytes do (a running game's cache cannot serve an old block after a rebuild); the same inputs give the same bytes.
SALT = b""
_blocks = 0


def block_signature(rest):
    """The signature for a block whose header after the signature and data are `rest` (bytes)."""
    global _blocks
    _blocks += 1
    h = hashlib.blake2b(SALT + b"|" + str(_blocks).encode() + b"|" + rest, digest_size=4).digest()
    return int.from_bytes(h, "little") | 1
# Frames per block as VI's own animations use them: (fpb + 1) a multiple of 16.
FPB_CHOICES = tuple(16 * k - 1 for k in range(64, 0, -1))
TOL = 1e-5   # largest error of a quantised component (quaternion units or metres): rotations within 0.01 degrees
MAX_BITS = 23  # the widest kind-4 channel seen in VI's own data


def _f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def _quantise(values, tol):
    """values -> (bits, quantum, offset, [index per frame]) for a kind-4 channel, the error at most about tol."""
    lo, hi = min(values), max(values)
    offset = _f32(lo)
    span = hi - offset
    bits = 1
    while bits < MAX_BITS and span / ((1 << bits) - 1) / 2 > tol:
        bits += 1
    top = (1 << bits) - 1
    quantum = _f32(span / top) if span > 0 else _f32(1.0)
    idx = [min(top, max(0, int(round((v - offset) / quantum)))) for v in values]
    return bits, quantum, offset, idx


def joaat(text):
    h = 0
    for c in text.lower().encode("latin-1"):
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def _positive_w(q):
    x, y, z, w = q
    n = math.sqrt(x * x + y * y + z * z + w * w) or 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    return (x, y, z, w) if w >= 0 else (-x, -y, -z, -w)


def _constant(frames, tol=1e-7):
    first = frames[0]
    return all(max(abs(a - b) for a, b in zip(first, f)) <= tol for f in frames[1:])


def mover_table(walk, mover):
    """walk: every channel in order, [(kind, track, comp, definition offset in bytes, row bit offset)];
    mover: (translation track, rotation track) or None. -> (table bytes, header's last byte)."""
    if mover is None:
        return b"", 0
    out, counts = b"", []
    for track in mover:
        entries = [w for w in walk if w[1] == track]
        if not entries or len(entries) > 15:
            raise ValueError("mover track %d has %d channels (1 to 15 fit)" % (track, len(entries)))
        for kind, _t, comp, at, bit in entries:
            out += struct.pack("<BBHH", kind, comp, at // 4, bit)
        counts.append(len(entries))
    return out, counts[0] << 4 | counts[1]


def encode_sequence(tracks, nframes, signature=None, tol=TOL, mover=None, rebuild=None):
    """tracks: [(track index, format, [per-frame tuple])], each list nframes long. -> bytes (header + data).
    mover: (translation track, rotation track) on a full-body animation (the mover table, see the module notes).
    rebuild: {track: component} to rebuild where a rotation is stored as three components (the template's own
    choice; used while that component stays away from 0), else the one that stays largest."""
    chans = {k: [] for k in range(11)}   # kind -> [(track, comp, payload)]

    def animated(index, comp, column):
        lo, hi = min(column), max(column)
        if hi - lo <= tol:
            # varies less than the error allowed (often just renormalising noise): one static value, as the
            # game's own data stores such components; a kind-4 channel costs a 12-byte definition per block
            chans[KIND_STATIC_FLOAT].append((index, comp, (lo + hi) / 2))
        else:
            chans[KIND_QUANT].append((index, comp, _quantise(column, tol)))

    for index, fmt, frames in tracks:
        if len(frames) != nframes:
            raise ValueError("track %d has %d frames, the block %d" % (index, len(frames), nframes))
        if fmt == FMT_QUAT:
            if _constant([_positive_w(q) for q in frames]):
                x, y, z, _w = _positive_w(frames[0])
                chans[KIND_STATIC_QUAT].append((index, 0, (x, y, z)))
            else:
                # Rebuild the component that stays largest (well conditioned: sqrt(1 - others^2) loses precision
                # near 0); each quaternion's sign is chosen to make it positive. The other three are stored in
                # order as components 0..2; the kind-7 entry's component says where the rebuilt one goes.
                unit = [_positive_w(q) for q in frames]
                r = max(range(4), key=lambda c: min(abs(q[c]) for q in unit))
                hint = (rebuild or {}).get(index)
                # the template's choice only where it is well conditioned: rebuilding a component as small as 0.1
                # multiplies the stored components' rounding about tenfold (2026-12-08: Lucia's standing leg and
                # head shook 2-5 cm from frame to frame in the face-to-face scene, poses far from the bed template's)
                if hint is not None and min(abs(q[hint]) for q in unit) >= 0.5:
                    r = hint
                if min(abs(q[r]) for q in unit) < 0.35:
                    # no component stays large (e.g. a full turn, or a patched window turned far from the
                    # template's frames in the same block): store all four and mark the track for normalising
                    # (kind 8), as the game's own data does. Rebuilding one that gets as small as 0.1 multiplies the
                    # rounding about tenfold (2026-12-08: Lucia's root wobbled 2 degrees from frame to frame, her
                    # head and feet shook 2-5 cm, in the face-to-face scene)
                    for c in range(4):
                        animated(index, c, [q[c] for q in unit])
                    chans[KIND_NORMALISE].append((index, 0, None))
                    continue
                unit = [q if q[r] >= 0 else tuple(-v for v in q) for q in unit]
                keep = [c for c in range(4) if c != r]
                for slot, c in enumerate(keep):
                    animated(index, slot, [q[c] for q in unit])
                chans[KIND_REBUILD_W].append((index, r, None))
        else:
            width = len(frames[0])
            if _constant(frames) and width == 3:
                chans[KIND_STATIC_VEC3].append((index, 0, tuple(frames[0])))
            elif _constant(frames):
                for c in range(width):
                    chans[KIND_STATIC_FLOAT].append((index, c, frames[0][c]))
            else:
                for c in range(width):
                    animated(index, c, [f[c] for f in frames])
    defs = b""
    for kind in range(11):
        for _t, _c, payload in chans[kind]:
            if kind in (KIND_STATIC_QUAT, KIND_STATIC_VEC3):
                defs += struct.pack("<3f", *payload)
            elif kind == KIND_STATIC_FLOAT:
                defs += struct.pack("<f", payload)
            elif kind == KIND_QUANT:
                bits, quantum, offset, _idx = payload
                defs += struct.pack("<Iff", bits, quantum, offset)
    quant = chans[KIND_QUANT]
    row_bits = sum(p[0] for _t, _c, p in quant)
    frame_bytes = 4 * ((row_bits + 31) // 32)
    rows = b""
    for f in range(nframes):
        row, shift = 0, 0
        for _t, _c, (bits, _q, _o, idx) in quant:      # fields LSB first, in the kind-4 list's order
            row |= idx[f] << shift
            shift += bits
        rows += row.to_bytes(frame_bytes, "little") if frame_bytes else b""
    counts = [len(chans[k]) for k in range(11)]
    lists = struct.pack("<11H", *counts)
    # Padding entries name the track one past the last (track count << 2), as in all of VI's data (10,573 of
    # 10,573 sampled): the game evaluates the lists four entries at a time, padding included, so a 0 there
    # writes into track 0 (kind 7 on it rebuilt SKEL_Neck0 with its axes swapped: the head turned backwards).
    pad = (max(t for t, _f, _fr in tracks) + 1) << 2 if tracks else 0
    for kind in range(11):
        entries = [(t << 2) | c for t, c, _p in chans[kind]]
        entries += [pad] * ((-len(entries)) % 4)
        lists += struct.pack("<%dH" % len(entries), *entries)
    walk, at, bit = [], 0, 0
    for kind in range(11):
        for t, c, payload in chans[kind]:
            walk.append((kind, t, c, at, bit))
            at += DEF_BYTES.get(kind, 0)
            if kind == KIND_QUANT:
                bit += payload[0]
    table, entries = mover_table(walk, mover)
    data = defs + rows + lists + table
    rest = struct.pack("<4I5H2B", len(data), 0, len(defs), 32 + len(data) - len(table), 2, nframes, frame_bytes, 0,
                       row_bits, 11, entries)
    if signature is None:
        signature = block_signature(rest + data)
    return struct.pack("<I", signature) + rest + data


def split_blocks(nframes, fpb):
    """[(first, count)]: block i starts at frame i * fpb and holds fpb + 1 frames (its last is the next block's
    first: the game interpolates up to it), the last block what is left; ceil((nframes - 1) / fpb) blocks. As VI's
    own animations: 170 frames at fpb 95 = 96 + 75, 314 at 159 = 160 + 155. (fpb frames per block, stride fpb - 1,
    made the game read one frame past every block: a wild pose every few frames, 2026-12-07 test.)"""
    if nframes <= fpb + 1:
        return [(0, nframes)]
    out, first = [], 0
    while first < nframes - 1:
        n = min(fpb + 1, nframes - first)
        out.append((first, n))
        first += fpb
    return out


def encode_animation(tracks, nframes, fpb=127, tol=TOL, mover=None, rebuild=None):
    """tracks: [(format, [per-frame tuple] * nframes)] in track order. -> [sequence bytes] (one per block).
    fpb should be one of FPB_CHOICES, as the game's own data; mover, rebuild: see encode_sequence."""
    seqs = []
    for first, n in split_blocks(nframes, fpb):
        part = [(i, fmt, frames[first:first + n]) for i, (fmt, frames) in enumerate(tracks)]
        seqs.append(encode_sequence(part, n, tol=tol, mover=mover, rebuild=rebuild))
    return seqs


def track_list(entries):
    """entries: [(bone name or hash, track type name or hash, format)] -> the 12-byte track list."""
    out = b""
    for bone, ttype, fmt in entries:
        b = bone if isinstance(bone, int) else joaat(bone)
        t = ttype if isinstance(ttype, int) else joaat(ttype)
        out += struct.pack("<3I", b, t, fmt)
    return out
