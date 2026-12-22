"""The ".hcs" text format: a paired animation written by hand as key poses at phases of a loop, compiled to the
in-memory animation of tools/hcm.py (and from there to an .hcm file).

TOOLING ONLY: nothing in the game reads .hcs or .hcm files yet.

Usage:  python -I tools/hcs.py <file.hcs> [out.hcm] [--data <folder with vi_skeleton_male.json / _female.json>]
Without an output file it prints what it compiled. The skeletons (bone names, rest pose) come from the repository's
data/ folder (setup.py writes it from your own game); nothing of the game is in git.

One directive per line; "#" starts a comment (not in label, author, licence, which take the rest of the line).

  header (before the first "actor" line)
    label <text>          the scene's name
    author <text>         licence <text>
    seconds <s>           the loop's length (frames = round(seconds * 30) + 1; the last frame is the first when a loop)
    beats <n>             n beats, evenly spaced from phase 0 (markers; default 0)
    loop yes|no           default yes: phase 1 is phase 0, and interpolation wraps round it
    performer a|b|both    who acts (default both; a label for tools, both actors are always in the file)
    aim <number>   surface <number>   edge <number>     the scene's settings, as in the mod's scenes (metres)
    stage loop|enter|ending|exit      which stage the file is (default loop; a marker pair over the whole file)

  actors: "actor a <male|female>" then "actor b <male|female>" start each actor's key lines (an actor with no keys
  holds the skeleton's rest pose); at most once each
    key <phase> pelvis <x> <y> <z>               phase 0..1; the root bone's translation in metres, in the pair's
                                                 frame (ground at z = -1; the pelvis hangs on the root at zero
                                                 offset). Without keys: the skeleton's rest translation.
    key <phase> turn <yaw> [<pitch> [<roll>]]    degrees: the whole body's turn about the world's up (z), then x, then
                                                 y, applied to the root bone's rest rotation
    key <phase> bone <NAME> <x> <y> <z>          degrees: the bone's own turn from its rest rotation (the bone's local
                                                 axes: rest * Rz * Ry * Rx, x applied first). NAME is the skeleton's
                                                 bone name (SKEL_Spine0, SKEL_L_Hand, ...); an unknown one is an
                                                 error that lists the nearest names.

  Every channel (the pelvis, the turn, each bone) has its own keys and its own timeline: a channel without keys stays
  at rest; with one key it is held; between keys, rotations take the shortest-path slerp, positions a Catmull-Rom
  curve (smooth through the keys, and across the wrap when looping). A loop's key at phase 1 is the key at phase 0
  (give one; if both are given they must agree).

  Not yet (a first version): hand, foot and look targets (tools/pose_builder.py has the inverse kinematics but it is
  not exposed as reusable functions); a bone's translation; finger / facial presets; curve choices per key.

Example:
    label Sample rock
    seconds 4.2333
    beats 6
    actor a male
    key 0 pelvis 0 0 -0.05
    key 0.5 pelvis 0 0.1 -0.05
    key 0 bone SKEL_Spine0 0 0 0
    key 0.5 bone SKEL_Spine0 10 0 0
    actor b female
    key 0 turn 180
Every error names its line ("line 7: ...").
"""
import argparse
import difflib
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hcm  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXT_KEYS = ("label", "author", "licence")
STAGES = ("loop", "enter", "ending", "exit")
HEADER_KEYS = TEXT_KEYS + ("seconds", "beats", "loop", "performer", "aim", "surface", "edge", "stage")
SKELETONS = ("male", "female")


class HcsError(ValueError):
    pass


# ---- quaternions (x, y, z, w)
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def qnorm(q):
    n = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / n for c in q)


def axis_turn(axis, degrees):
    h = math.radians(degrees) / 2.0
    s = math.sin(h)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(h))


def euler(x, y, z):
    """Degrees about x, then y, then z (each about the fixed axes): the quaternion Rz * Ry * Rx."""
    return qmul(axis_turn((0, 0, 1), z), qmul(axis_turn((0, 1, 0), y), axis_turn((1, 0, 0), x)))


def turn_quat(yaw, pitch, roll):
    """The whole-body turn: yaw about z, then pitch about x, then roll about y (world axes): Ry * Rx * Rz."""
    return qmul(axis_turn((0, 1, 0), roll), qmul(axis_turn((1, 0, 0), pitch), axis_turn((0, 0, 1), yaw)))


def slerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b, d = tuple(-c for c in b), -d
    if d > 0.9995:
        return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))
    th = math.acos(min(1.0, d))
    sa, sb = math.sin((1 - t) * th), math.sin(t * th)
    s = math.sin(th)
    return tuple((x * sa + y * sb) / s for x, y in zip(a, b))


# ---- channels
def _segment(keys, t, loop):
    """keys: [(phase, value)] sorted, at least one. -> (t0, v0, t1, v1) of the segment holding t; or None, v when held."""
    if len(keys) == 1:
        return None, keys[0][1]
    if loop:
        if t < keys[0][0]:
            return keys[-1][0] - 1.0, keys[-1][1], keys[0][0], keys[0][1]
        if t >= keys[-1][0]:
            return keys[-1][0], keys[-1][1], keys[0][0] + 1.0, keys[0][1]
    else:
        if t <= keys[0][0]:
            return None, keys[0][1]
        if t >= keys[-1][0]:
            return None, keys[-1][1]
    for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
        if t0 <= t < t1:
            return t0, v0, t1, v1
    return None, keys[-1][1]


def eval_rot(keys, t, loop):
    seg = _segment(keys, t, loop)
    if seg[0] is None:
        return seg[1]
    t0, v0, t1, v1 = seg
    return slerp(v0, v1, (t - t0) / (t1 - t0))


def _extended(keys, loop):
    if not loop:
        return list(keys)
    return [(t - 1.0, v) for t, v in keys] + list(keys) + [(t + 1.0, v) for t, v in keys]


def eval_pos(keys, t, loop):
    """Catmull-Rom (a cardinal Hermite spline with tangents from the neighbouring keys, uneven spacing allowed; the
    end keys of a non-loop use one-sided slopes). When looping the keys are repeated a turn before and after."""
    if len(keys) == 1:
        return keys[0][1]
    ext = _extended(keys, loop)
    if t <= ext[0][0]:
        return ext[0][1]
    if t >= ext[-1][0]:
        return ext[-1][1]
    i = max(k for k in range(len(ext) - 1) if ext[k][0] <= t)

    def tangent(k):
        a, b = max(k - 1, 0), min(k + 1, len(ext) - 1)
        return tuple((ext[b][1][c] - ext[a][1][c]) / (ext[b][0] - ext[a][0]) for c in range(3))

    (t0, v0), (t1, v1) = ext[i], ext[i + 1]
    m0, m1 = tangent(i), tangent(i + 1)
    h = t1 - t0
    s = (t - t0) / h
    h00, h10, h01, h11 = 2 * s ** 3 - 3 * s ** 2 + 1, s ** 3 - 2 * s ** 2 + s, -2 * s ** 3 + 3 * s ** 2, s ** 3 - s ** 2
    return tuple(h00 * v0[c] + h10 * h * m0[c] + h01 * v1[c] + h11 * h * m1[c] for c in range(3))


# ---- skeletons
def load_skeleton(kind, data_dir=None):
    """vi_skeleton_<kind>.json (setup.py writes it into data/) -> its list of bone dicts."""
    path = os.path.join(data_dir or os.path.join(ROOT, "data"), "vi_skeleton_%s.json" % kind)
    if not os.path.isfile(path):
        raise HcsError("no skeleton for '%s': %s is missing (run setup.py's data step, or give --data)" % (kind, path))
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# ---- parsing
def _num(tok, line, what):
    try:
        v = float(tok)
    except ValueError:
        raise HcsError("line %d: %s '%s' is not a number" % (line, what, tok))
    if v != v or abs(v) == math.inf:
        raise HcsError("line %d: %s '%s' is not finite" % (line, what, tok))
    return v


class _Actor:
    def __init__(self, who, kind, skeleton, line):
        self.who, self.kind, self.sk, self.line = who, kind, skeleton, line
        self.names = {b["name"].lower(): i for i, b in enumerate(skeleton)}
        self.chan = {}   # ("pos",) | ("turn",) | ("bone", index) -> [(phase, value, line)]


def parse(text, skeletons=None, data_dir=None):
    """The .hcs text -> (header dict, [_Actor]); HcsError names the line of anything it cannot read."""
    head, actors = {}, []
    skeletons = dict(skeletons or {})
    cur = None
    for n, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        word, _, rest = line.partition(" ")
        word = word.lower()
        rest = rest.strip()
        if word in TEXT_KEYS:
            if cur:
                raise HcsError("line %d: '%s' belongs before the first actor line" % (n, word))
            if word in head:
                raise HcsError("line %d: '%s' twice" % (n, word))
            if not rest:
                raise HcsError("line %d: '%s' needs a text" % (n, word))
            head[word] = rest
            continue
        toks = rest.partition(" #")[0].split() if word != "key" else line.partition(" #")[0].split()[1:]
        if word in HEADER_KEYS:
            if cur:
                raise HcsError("line %d: '%s' belongs before the first actor line" % (n, word))
            if word in head:
                raise HcsError("line %d: '%s' twice" % (n, word))
            if len(toks) != 1:
                raise HcsError("line %d: '%s' takes one value, not %d" % (n, word, len(toks)))
            t = toks[0]
            if word in ("seconds", "aim", "surface", "edge"):
                v = _num(t, n, word)
                if word == "seconds" and not 0.1 <= v <= 600:
                    raise HcsError("line %d: seconds %g: between 0.1 and 600" % (n, v))
                head[word] = v
            elif word == "beats":
                if not t.isdigit() or not 0 <= int(t) <= 64:
                    raise HcsError("line %d: beats '%s': a whole number from 0 to 64" % (n, t))
                head[word] = int(t)
            elif word == "loop":
                if t.lower() not in ("yes", "no"):
                    raise HcsError("line %d: loop '%s': yes or no" % (n, t))
                head[word] = t.lower() == "yes"
            elif word == "performer":
                if t.lower() not in hcm.PERFORMERS:
                    raise HcsError("line %d: performer '%s': a, b or both" % (n, t))
                head[word] = t.lower()
            else:   # stage
                if t.lower() not in STAGES:
                    raise HcsError("line %d: stage '%s': one of %s" % (n, t, ", ".join(STAGES)))
                head[word] = t.lower()
        elif word == "actor":
            if len(toks) != 2 or toks[0].lower() not in ("a", "b") or toks[1].lower() not in SKELETONS:
                raise HcsError("line %d: 'actor a|b male|female'" % n)
            who, kind = toks[0].lower(), toks[1].lower()
            if any(a.who == who for a in actors):
                raise HcsError("line %d: actor %s twice" % (n, who))
            if kind not in skeletons:
                try:
                    skeletons[kind] = load_skeleton(kind, data_dir)
                except HcsError as e:
                    raise HcsError("line %d: %s" % (n, e))
            sk = skeletons[kind]
            if not sk or sk[0]["name"] != "SKEL_ROOT":
                raise HcsError("line %d: the %s skeleton does not start with SKEL_ROOT" % (n, kind))
            cur = _Actor(who, kind, sk, n)
            actors.append(cur)
        elif word == "key":
            if cur is None:
                raise HcsError("line %d: a key line before any 'actor' line" % n)
            if len(toks) < 2:
                raise HcsError("line %d: 'key <phase> pelvis|turn|bone ...'" % n)
            ph = _num(toks[0], n, "phase")
            if not 0.0 <= ph <= 1.0:
                raise HcsError("line %d: phase %g is outside 0..1" % (n, ph))
            what, args = toks[1].lower(), toks[2:]
            if what == "pelvis":
                if len(args) != 3:
                    raise HcsError("line %d: 'key <phase> pelvis <x> <y> <z>' (3 numbers, %d given)" % (n, len(args)))
                chan, val = ("pos",), tuple(_num(a, n, "pelvis value") for a in args)
            elif what == "turn":
                if not 1 <= len(args) <= 3:
                    raise HcsError("line %d: 'key <phase> turn <yaw> [<pitch> [<roll>]]' (%d given)" % (n, len(args)))
                d = [_num(a, n, "turn value") for a in args] + [0.0, 0.0]
                chan, val = ("turn",), turn_quat(d[0], d[1], d[2])
            elif what == "bone":
                if len(args) != 4:
                    raise HcsError("line %d: 'key <phase> bone <NAME> <x> <y> <z>' (a name and 3 angles, %d words "
                                   "given)" % (n, len(args)))
                idx = cur.names.get(args[0].lower())
                if idx is None:
                    near = difflib.get_close_matches(args[0].lower(), list(cur.names), n=5, cutoff=0.5)
                    names = [cur.sk[cur.names[k]]["name"] for k in near]
                    raise HcsError("line %d: unknown bone '%s' in the %s skeleton%s" % (
                        n, args[0], cur.kind, "; nearest: " + ", ".join(names) if names else " (no similar name)"))
                a = [_num(x, n, "angle") for x in args[1:]]
                chan, val = ("bone", idx), euler(*a)
            else:
                raise HcsError("line %d: 'key <phase> %s': pelvis, turn or bone (hand, foot and look targets: not "
                               "yet)" % (n, what))
            cur.chan.setdefault(chan, []).append((ph, val, n))
        else:
            raise HcsError("line %d: unknown directive '%s'" % (n, word))
    if "seconds" not in head:
        raise HcsError("line 1: no 'seconds' line (the loop's length)")
    if not actors:
        raise HcsError("line 1: no 'actor a ...' / 'actor b ...' line")
    return head, actors


def _finish_keys(keys, loop, who):
    """-> sorted [(phase, value)]. Two keys of one channel at one phase are an error naming both lines; in a loop
    phase 1 is phase 0: such a pair may agree (the second is dropped) and must not differ."""
    out = {}
    for ph, val, n in keys:
        wrapped = loop and ph == 1.0
        if wrapped:
            ph = 0.0
        if ph in out:
            old, oldn, was_wrapped = out[ph]
            same = max(abs(a - b) for a, b in zip(old, val)) < 1e-9 or \
                (len(val) == 4 and max(abs(a + b) for a, b in zip(old, val)) < 1e-9)
            if (wrapped or was_wrapped) and same:
                continue
            raise HcsError("line %d: this channel of actor %s has a key at phase %g already (line %d)%s" % (
                n, who, ph, oldn, "; in a loop phase 1 is phase 0, so the two must agree" if wrapped or was_wrapped
                else ""))
        out[ph] = (val, n, wrapped)
    return sorted((ph, v) for ph, (v, _n, _w) in out.items())


def compile_text(text, skeletons=None, data_dir=None):
    """The .hcs text -> hcm.Anim. skeletons: {"male": [bone dicts], "female": [...]} (else data/'s files)."""
    head, actors = parse(text, skeletons, data_dir)
    loop = head.get("loop", True)
    seconds = head["seconds"]
    n = int(round(seconds * hcm.FPS)) + 1
    by = {a.who: a for a in actors}
    out_actors = []
    for who in ("a", "b"):
        a = by.get(who)
        if a is None:
            raise HcsError("line 1: no 'actor %s' line (both actors are in the file)" % who)
        sk = a.sk
        rest = [tuple(b["rotation"]) for b in sk]
        chans = {c: _finish_keys(k, loop, who) for c, k in a.chan.items()}
        root_t = tuple(sk[0]["translation"])
        rot, pos = [], []
        for f in range(n):
            t = f / (n - 1)
            row = list(rest)
            q0 = rest[0]
            if ("turn",) in chans:
                q0 = qmul(eval_rot(chans[("turn",)], t, loop), q0)
            row[0] = q0
            for c, keys in chans.items():
                if c[0] == "bone":
                    row[c[1]] = qmul(row[c[1]], eval_rot(keys, t, loop))
            rot.append([qnorm(q) for q in row])
            pos.append(eval_pos(chans[("pos",)], t, loop) if ("pos",) in chans else root_t)
        out_actors.append(hcm.Actor(hcm.joaat("vi_skeleton_" + a.kind), [hcm.joaat(b["name"]) for b in sk], rot, pos))
    markers = []
    beats = head.get("beats", 0)
    for i in range(beats):
        markers.append(hcm.Marker("beat", int(round(i / beats * (n - 1)))))
    stage = head.get("stage", "loop")
    markers += [hcm.Marker(stage + "_begin", 0), hcm.Marker(stage + "_end", n - 1)]
    meta = {k: str(head[k]) for k in TEXT_KEYS if k in head}
    meta["performer"] = head.get("performer", "both")
    for k in ("aim", "surface", "edge"):
        if k in head:
            meta[k] = repr(head[k])
    return hcm.Anim(hcm.FPS, loop, float(seconds), out_actors, markers, meta)


def compile_file(path, skeletons=None, data_dir=None):
    with open(path, encoding="utf-8") as f:
        try:
            text = f.read()
        except UnicodeDecodeError as e:
            raise HcsError("%s is not UTF-8 text: %s" % (path, e))
    return compile_text(text, skeletons, data_dir)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("hcs")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--data", help="the folder with vi_skeleton_male.json and vi_skeleton_female.json")
    a = ap.parse_args()
    try:
        anim = compile_file(a.hcs, data_dir=a.data)
        if a.out:
            hcm.write(a.out, anim)
    except (HcsError, hcm.HcmError) as e:
        sys.exit("%s: %s" % (a.hcs, e))
    print("%s: %d frames over %.4f s, %s, %d markers%s" % (a.hcs, anim.frames, anim.seconds,
                                                           "looping" if anim.loop else "not looping", len(anim.markers),
                                                           ", written to " + a.out if a.out else ""))


if __name__ == "__main__":
    main()
