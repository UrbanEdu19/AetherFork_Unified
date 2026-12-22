"""The ".hcm" file ("HCM1"): Hot CofVIe's binary intermediate for a paired animation (two actors, fixed frame rate).

TOOLING ONLY: nothing in the game reads these files yet. Authoring (tools/hcs.py, tools/hcm_from_pose.py) writes
them; a later encoder (.hcm -> .viap) and runtime player read them.

Layout, all little-endian, in this order (the reader refuses a file that is shorter or longer than it says):

  header, 20 bytes   "<4sHHIBBHf": magic b"HCM1", version (1), fps (30), frame count, actor count (2), flags (bit 0:
                     the animation loops, its last frame equals its first), reserved (0), seconds (f32)
  per actor          u32 skeleton id (the caller's: joaat of "vi_skeleton_male" / "vi_skeleton_female"), u16 bone
                     count, u16 reserved (0), then the bone list: u32 x count, joaat of the lower-case bone name.
                     Bone 0 carries the actor's position (the root bone, SKEL_ROOT: the pelvis hangs on it at zero
                     offset); its rotation is its own, like every other bone's: a bone's rotation is its LOCAL
                     rotation (as GTA VI's clips carry it).
  marker table       u32 count, then per marker 12 bytes "<BBHII": kind, actor (0, 1 or 255 for both), reserved (0),
                     frame, argument (a joaat for a contact, else 0). Kinds: see KINDS (beat; contact on / off; the
                     begin and end of the enter / loop / ending / exit stages).
  meta block         u32 byte length, then UTF-8 "key=value" lines ("\\n" between): label, author, licence,
                     performer (a, b or both), aim, surface, edge, and any key a tool adds.
  frames             frame-major, then actor-major; per actor per frame:
                       per bone  3 x int16   the smallest three: the unit quaternion (x y z w) with its LARGEST
                                             component dropped and its sign flipped so that component is positive;
                                             each kept component c is stored as round(c * QSCALE), QSCALE = 32767 *
                                             sqrt(2) (a kept component never exceeds 1 / sqrt(2)), so the
                                             rebuilt dropped one is sqrt(1 - sum of squares)
                       then      ceil(bones / 4) bytes: the dropped component's index (0..3 = x y z w), 2 bits per
                                             bone, bone 0 in the lowest bits of the first byte
                       then      3 x float32 the actor's position (bone 0's translation, metres)

Precision: a rebuilt quaternion differs from the written one (up to its sign: q and -q are the same turn) by at most
QUANT_ERROR = 3e-5 in every component. Rotations are renormalised on writing; the writer refuses a quaternion
whose length is off by more than UNIT_TOLERANCE (1e-3), the reader one whose three kept components already exceed
a unit's by more than that. Positions are exact (float32).

In memory (plain Python, no third-party code): Anim(fps, loop, seconds, actors=[Actor(skeleton, bones, rot, pos)],
markers=[Marker], meta={}); Actor.rot[frame][bone] is an (x, y, z, w) tuple, Actor.pos[frame] an (x, y, z) tuple.
write(path, anim) and read(path) -> anim; both validate and raise HcmError with a message that says what is wrong.
"""
import math
import os
import struct
from dataclasses import dataclass, field

MAGIC = b"HCM1"
VERSION = 1
FPS = 30
HEADER = struct.Struct("<4sHHIBBHf")
MARKER = struct.Struct("<BBHII")
QSCALE = 32767.0 * math.sqrt(2.0)
QUANT_ERROR = 3e-5
UNIT_TOLERANCE = 1e-3
MAX_BONES = 4096
BOTH = 255
KINDS = ["beat", "contact_on", "contact_off", "enter_begin", "enter_end", "loop_begin", "loop_end", "ending_begin",
         "ending_end", "exit_begin", "exit_end"]
PERFORMERS = ("a", "b", "both")


class HcmError(ValueError):
    pass


@dataclass
class Marker:
    kind: str            # one of KINDS
    frame: int
    actor: int = BOTH    # 0, 1 or BOTH (255)
    arg: int = 0         # a joaat for a contact (what touches), else 0


@dataclass
class Actor:
    skeleton: int                                   # the caller's id of the skeleton (a u32)
    bones: list = field(default_factory=list)       # joaat of each lower-case bone name; bone 0 carries the position
    rot: list = field(default_factory=list)         # [frame][bone] -> (x, y, z, w), local
    pos: list = field(default_factory=list)         # [frame] -> (x, y, z)


@dataclass
class Anim:
    fps: int = FPS
    loop: bool = True
    seconds: float = 0.0
    actors: list = field(default_factory=list)
    markers: list = field(default_factory=list)
    meta: dict = field(default_factory=dict)

    @property
    def frames(self):
        return len(self.actors[0].pos) if self.actors else 0


def joaat(text):
    h = 0
    for c in text.lower().encode("latin-1"):
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def pack_quat(q):
    """(x, y, z, w) -> (three int16, dropped index): the smallest-three packing (see the module notes)."""
    n = math.sqrt(sum(c * c for c in q))
    if not n or abs(n - 1.0) > UNIT_TOLERANCE or n != n:
        raise HcmError("quaternion %s is not a unit quaternion (length %.6g, allowed 1 +- %g)" % (
            tuple(round(c, 5) for c in q), n, UNIT_TOLERANCE))
    q = [c / n for c in q]
    drop = max(range(4), key=lambda i: abs(q[i]))
    sign = -1.0 if q[drop] < 0 else 1.0
    kept = [int(round(sign * q[i] * QSCALE)) for i in range(4) if i != drop]
    return [max(-32767, min(32767, v)) for v in kept], drop


def unpack_quat(three, drop):
    c = [v / QSCALE for v in three]
    s = sum(v * v for v in c)
    if s > 1.0 + UNIT_TOLERANCE:
        raise HcmError("a packed quaternion's three components have squares summing to %.6g: not a unit quaternion" % s)
    d = math.sqrt(max(0.0, 1.0 - s))
    out = c[:drop] + [d] + c[drop:]
    return tuple(out)


def _check(anim):
    if not isinstance(anim, Anim):
        raise HcmError("not an Anim")
    if anim.fps != FPS:
        raise HcmError("fps %r: this format holds %d" % (anim.fps, FPS))
    if len(anim.actors) != 2:
        raise HcmError("%d actors: this format holds 2" % len(anim.actors))
    n = len(anim.actors[0].pos)
    if n < 1:
        raise HcmError("no frames")
    if not (anim.seconds >= 0 and anim.seconds < 1e6):
        raise HcmError("seconds %r out of range" % anim.seconds)
    for i, a in enumerate(anim.actors):
        if not 1 <= len(a.bones) <= MAX_BONES:
            raise HcmError("actor %d: %d bones (1 to %d)" % (i, len(a.bones), MAX_BONES))
        if not 0 <= a.skeleton <= 0xFFFFFFFF or any(not 0 <= b <= 0xFFFFFFFF for b in a.bones):
            raise HcmError("actor %d: a skeleton id or bone hash is not a u32" % i)
        if len(a.pos) != n or len(a.rot) != n:
            raise HcmError("actor %d has %d position frames and %d rotation frames, actor 0 has %d" % (
                i, len(a.pos), len(a.rot), n))
        for f, row in enumerate(a.rot):
            if len(row) != len(a.bones):
                raise HcmError("actor %d frame %d: %d rotations for %d bones (bone count mismatch)" % (
                    i, f, len(row), len(a.bones)))
        for f, p in enumerate(a.pos):
            if len(p) != 3 or any(v != v or abs(v) == math.inf for v in p):
                raise HcmError("actor %d frame %d: the position %r is not three finite numbers" % (i, f, p))
    for m in anim.markers:
        if m.kind not in KINDS:
            raise HcmError("marker kind %r: one of %s" % (m.kind, ", ".join(KINDS)))
        if not 0 <= m.frame < n:
            raise HcmError("marker %s at frame %d: the animation has %d frames" % (m.kind, m.frame, n))
        if m.actor not in (0, 1, BOTH):
            raise HcmError("marker %s: actor %r (0, 1 or %d for both)" % (m.kind, m.actor, BOTH))
        if not 0 <= m.arg <= 0xFFFFFFFF:
            raise HcmError("marker %s: argument %r is not a u32" % (m.kind, m.arg))
    for k, v in anim.meta.items():
        if not k or "=" in k or "\n" in k or "\n" in str(v) or k != k.strip():
            raise HcmError("meta key %r / value %r: a key has no '=' or line break, a value no line break" % (k, v))
    p = anim.meta.get("performer")
    if p is not None and p not in PERFORMERS:
        raise HcmError("meta performer %r: one of %s" % (p, ", ".join(PERFORMERS)))


def write(path, anim):
    _check(anim)
    n = anim.frames
    out = [HEADER.pack(MAGIC, VERSION, anim.fps, n, 2, 1 if anim.loop else 0, 0, anim.seconds)]
    for a in anim.actors:
        out.append(struct.pack("<IHH", a.skeleton, len(a.bones), 0))
        out.append(struct.pack("<%dI" % len(a.bones), *a.bones))
    out.append(struct.pack("<I", len(anim.markers)))
    for m in anim.markers:
        out.append(MARKER.pack(KINDS.index(m.kind), m.actor, 0, m.frame, m.arg))
    meta = "\n".join("%s=%s" % (k, v) for k, v in anim.meta.items()).encode("utf-8")
    out.append(struct.pack("<I", len(meta)) + meta)
    for f in range(n):
        for a in anim.actors:
            nb = len(a.bones)
            vals, idx = [], bytearray((nb + 3) // 4)
            for b, q in enumerate(a.rot[f]):
                try:
                    three, drop = pack_quat(q)
                except HcmError as e:
                    raise HcmError("actor frame %d bone %d: %s" % (f, b, e))
                vals += three
                idx[b >> 2] |= drop << ((b & 3) * 2)
            out.append(struct.pack("<%dh" % len(vals), *vals))
            out.append(bytes(idx))
            out.append(struct.pack("<3f", *a.pos[f]))
    data = b"".join(out)
    tmp = path + ".tmp"
    with open(tmp, "wb") as fh:
        fh.write(data)
    os.replace(tmp, path)


class _Reader:
    def __init__(self, data):
        self.d, self.at = data, 0

    def take(self, n, what):
        if n < 0 or self.at + n > len(self.d):
            raise HcmError("truncated file: %s needs %d bytes at offset %d, the file has %d" % (
                what, n, self.at, len(self.d)))
        b = self.d[self.at:self.at + n]
        self.at += n
        return b

    def unpack(self, st, what):
        return struct.unpack(st, self.take(struct.calcsize(st), what))


def read(path):
    with open(path, "rb") as fh:
        data = fh.read()
    r = _Reader(data)
    if len(data) < 4 or data[:4] != MAGIC:
        raise HcmError("not an .hcm file: the magic is %r, not %r" % (data[:4], MAGIC))
    magic, version, fps, n, nactors, flags, reserved, seconds = r.unpack(HEADER.format, "the header")
    if version != VERSION:
        raise HcmError("version %d: this reader knows %d" % (version, VERSION))
    if fps != FPS:
        raise HcmError("fps %d: this format holds %d" % (fps, FPS))
    if nactors != 2:
        raise HcmError("%d actors: this format holds 2" % nactors)
    if flags & ~1:
        raise HcmError("unknown flags 0x%X" % flags)
    if n < 1:
        raise HcmError("no frames")
    actors = []
    for i in range(nactors):
        skel, nb, _res = r.unpack("<IHH", "actor %d's skeleton" % i)
        if not 1 <= nb <= MAX_BONES:
            raise HcmError("actor %d: %d bones (1 to %d)" % (i, nb, MAX_BONES))
        bones = list(r.unpack("<%dI" % nb, "actor %d's bone list" % i))
        actors.append(Actor(skel, bones))
    (nm,) = r.unpack("<I", "the marker count")
    if nm * MARKER.size > len(data) - r.at:
        raise HcmError("truncated file: %d markers do not fit" % nm)
    markers = []
    for _ in range(nm):
        kind, actor, _res, frame, arg = r.unpack(MARKER.format, "a marker")
        if kind >= len(KINDS):
            raise HcmError("marker kind %d: unknown" % kind)
        markers.append(Marker(KINDS[kind], frame, actor, arg))
    (ml,) = r.unpack("<I", "the meta length")
    try:
        text = r.take(ml, "the meta block").decode("utf-8")
    except UnicodeDecodeError as e:
        raise HcmError("the meta block is not UTF-8: %s" % e)
    meta = {}
    for line in text.split("\n") if text else []:
        k, eq, v = line.partition("=")
        if not eq or not k:
            raise HcmError("meta line %r is not key=value" % line)
        meta[k] = v
    for f in range(n):
        for i, a in enumerate(actors):
            nb = len(a.bones)
            vals = r.unpack("<%dh" % (3 * nb), "frame %d actor %d's rotations" % (f, i))
            idx = r.take((nb + 3) // 4, "frame %d actor %d's indices" % (f, i))
            row = []
            for b in range(nb):
                drop = (idx[b >> 2] >> ((b & 3) * 2)) & 3
                try:
                    row.append(unpack_quat(vals[3 * b:3 * b + 3], drop))
                except HcmError as e:
                    raise HcmError("frame %d actor %d bone %d: %s" % (f, i, b, e))
            a.rot.append(row)
            a.pos.append(r.unpack("<3f", "frame %d actor %d's position" % (f, i)))
    if r.at != len(data):
        raise HcmError("%d bytes after the last frame" % (len(data) - r.at))
    anim = Anim(fps, bool(flags & 1), seconds, actors, markers, meta)
    _check(anim)
    return anim


def quat_error(a, b):
    """The largest component difference of two quaternions as turns (q and -q are the same turn)."""
    d = sum(x * y for x, y in zip(a, b))
    s = 1.0 if d >= 0 else -1.0
    return max(abs(x - s * y) for x, y in zip(a, b))
