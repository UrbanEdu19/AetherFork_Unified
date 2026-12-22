"""Finds the beats of a GTA VI pair loop, for hot coffee scenes made of the game's own animations: the moments the
two people's pelvises come closest (thrusts, grinds), as phases 0..1 of the loop, ready for hotcoffee.ini.

The pelvis of each part is placed with its root (SKEL_ROOT, and the mover when the clip has one): pair clips that
play on one shared spot carry their offsets there, so the two are in the same space.

Usage: python -I vi_beats.py <dictionary.bin> <clip A> <clip B> [--min-gap 0.25] [--depth 0.2] [--mandy <dir>]
    dictionary.bin: written by anim_extract.py (from <game>/anim.rpf)
Prints the loop's length, the pelvis distance (closest, farthest) and the beats.
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import anim_patch as P  # noqa: E402
import vi_anim  # noqa: E402

ROOT, PELVIS = vi_anim.joaat("skel_root"), vi_anim.joaat("skel_pelvis")
MOVER_T, MOVER_R = vi_anim.MOVER_TRANSLATION, vi_anim.MOVER_ROTATION
FPS = 30.0


def qrot(q, v):
    x, y, z, w = q
    vx, vy, vz = v
    # t = 2 * cross(q.xyz, v); v' = v + w * t + cross(q.xyz, t)
    tx, ty, tz = 2 * (y * vz - z * vy), 2 * (z * vx - x * vz), 2 * (x * vy - y * vx)
    return (vx + w * tx + (y * tz - z * ty), vy + w * ty + (z * tx - x * tz), vz + w * tz + (x * ty - y * tx))


def track(src, bone, ttype, n, default):
    frames = src.get((bone, ttype))
    if not frames:
        return [default] * n
    if len(frames) == n:
        return list(frames)
    return [P.at_fraction(frames, i / max(1, n - 1)) for i in range(n)]


def pelvis_path(src, n):
    """The pelvis in clip space, frame by frame."""
    rt = track(src, ROOT, P.TRACK_TRANSLATION, n, (0.0, 0.0, 0.0))
    rq = track(src, ROOT, P.TRACK_ROTATION, n, (0.0, 0.0, 0.0, 1.0))
    pt = track(src, PELVIS, P.TRACK_TRANSLATION, n, (0.0, 0.0, 0.0))
    mt = track(src, 0, MOVER_T, n, (0.0, 0.0, 0.0)) if any(k[1] == MOVER_T for k in src) else None
    mq = track(src, 0, MOVER_R, n, (0.0, 0.0, 0.0, 1.0)) if any(k[1] == MOVER_R for k in src) else None
    if mt is not None:  # the mover track's bone id is whatever the clip uses
        key = next(k for k in src if k[1] == MOVER_T)
        mt = track(src, key[0], MOVER_T, n, (0.0, 0.0, 0.0))
    if mq is not None:
        key = next(k for k in src if k[1] == MOVER_R)
        mq = track(src, key[0], MOVER_R, n, (0.0, 0.0, 0.0, 1.0))
    out = []
    for i in range(n):
        p = qrot(rq[i], pt[i])
        p = (p[0] + rt[i][0], p[1] + rt[i][1], p[2] + rt[i][2])
        if mq is not None:
            p = qrot(mq[i], p)
        if mt is not None:
            p = (p[0] + mt[i][0], p[1] + mt[i][1], p[2] + mt[i][2])
        out.append(p)
    return out


def clip_tracks(path, clip, mandy):
    """{(bone, type): values} of a clip's own window (each layer's [start, end] of its animation), sampled at 30 a
    second over the clip's duration; and the number of samples."""
    ac, s, d = P.load(path, mandy)
    c = P.clip_by_name(d, clip)
    n = max(2, int(round(c["duration"] * FPS)) + 1)
    out = {}
    for ref in c["animations"]:
        an = P.find_animation(d, ref["animation"])
        frames, _total = ac.decode_animation(s, an)
        dur = an.get("duration") or (an["frames"] - 1) / FPS
        st, en = ref.get("start", 0.0), ref.get("end", dur)
        for k, (bone, ttype, _fmt) in enumerate(an["tracks"]):
            if k not in frames or (bone, ttype) in out:
                continue
            fr = frames[k]
            out[(bone, ttype)] = [fr[0]] * n if len(fr) == 1 else [
                P.at_fraction(fr, (st + (en - st) * i / (n - 1)) / dur) for i in range(n)]
    return out, n


def smooth(v, k=2):
    n = len(v)
    return [sum(v[(i + j) % n] for j in range(-k, k + 1)) / (2 * k + 1) for i in range(n)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dictionary")
    ap.add_argument("clip_a")
    ap.add_argument("clip_b")
    ap.add_argument("--min-gap", type=float, default=0.25, help="seconds between beats at least")
    ap.add_argument("--depth", type=float, default=0.2, help="how deep a closest moment must be (share of the range)")
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"))
    a = ap.parse_args()
    sa, n = clip_tracks(a.dictionary, a.clip_a, a.mandy)
    sb, nb = clip_tracks(a.dictionary, a.clip_b, a.mandy)
    if nb != n:
        sb = {k: [P.at_fraction(v, i / (n - 1)) for i in range(n)] for k, v in sb.items()}
    pa, pb = pelvis_path(sa, n), pelvis_path(sb, n)
    secs = (n - 1) / FPS
    gap = max(1, int(a.min_gap * FPS))
    # the rhythm: the pelvis that moves more, along the axis it moves most on (its first principal axis), counted
    # positive toward the other pelvis; a beat is a peak of that (a thrust, a grind, a bounce)
    best = None
    for name, path, other in (("A", pa, pb), ("B", pb, pa)):
        axis, amp, sig = principal(path)
        to_other = [m - p for m, p in zip(mean(other), mean(path))]
        if sum(x * y for x, y in zip(axis, to_other)) < 0:
            sig = [-v for v in sig]
        if best is None or amp > best[1]:
            best = (name, amp, smooth(sig))
    who, amp, sig = best
    lo, hi = min(sig), max(sig)
    beats = []
    for i in range(n):
        window = [sig[(i + j) % n] for j in range(-gap, gap + 1)]
        if sig[i] == max(window) and (sig[i] - lo) >= (1 - a.depth) * (hi - lo) * 0.5 + 0.5 * a.depth * (hi - lo) and                 (not beats or i - beats[-1] >= gap):
            beats.append(i)
    if len(beats) > 1 and beats[-1] - beats[0] > n - gap:
        beats.pop()  # the same moment across the loop's seam
    d = [math.dist(x, y) for x, y in zip(pa, pb)]
    print("loop %.3f s (%d frames); %s's pelvis moves %.1f cm on its axis; pelvises %.2f..%.2f m apart" %
          (secs, n, who, 2 * amp * 100, min(d), max(d)))
    print("beats = " + " ".join("%.3f" % (i / max(1, n - 1)) for i in beats))
    print("seconds = %.4f" % secs)


def mean(path):
    n = len(path)
    return [sum(p[k] for p in path) / n for k in range(3)]


def principal(path):
    """(unit axis, half the spread along it (a standard deviation x sqrt 2), the signal along it) of a path."""
    m = mean(path)
    c = [[0.0] * 3 for _ in range(3)]
    for p in path:
        d = [p[k] - m[k] for k in range(3)]
        for i in range(3):
            for j in range(3):
                c[i][j] += d[i] * d[j] / len(path)
    v = [1.0, 0.3, 0.1]
    for _ in range(60):
        w = [sum(c[i][j] * v[j] for j in range(3)) for i in range(3)]
        norm = math.sqrt(sum(x * x for x in w)) or 1.0
        v = [x / norm for x in w]
    sig = [sum((p[k] - m[k]) * v[k] for k in range(3)) for p in path]
    var = sum(x * x for x in sig) / len(sig)
    return v, math.sqrt(2 * var), sig


if __name__ == "__main__":
    main()
