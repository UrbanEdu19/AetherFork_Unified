"""Clipping in built scenes: both bodies as capsules (segments between joints, with a radius each: the flesh round
the bones), checked every frame against each other, against their own arms, and against the surface. Reports each
pair that sinks into another more than a tolerance, how deep at worst and in how many frames.

The radii are estimates of a VI body's girth at game size (Jason's and Lucia's builds), not measured from the
meshes; they make the check useful for "is that hand inside his chest", not for millimetres.
"""
import math

# (name, joint a, joint b, radius male, radius female, toward the front, toward the left): a segment between two
# joints (or "a@t": t of the way from a joint to its child, the thigh's two parts; b None: a sphere at a), moved along
# the body's own front and left (VI's spine joints run near the back: a capsule round them would sink a lying body's
# back into the floor); "+up": the head's top, along the head's own up. Radius 0: not on that body.
CAPSULES = [
    ("hips", "SKEL_L_Thigh", "SKEL_R_Thigh", 0.095, 0.105, 0.0, 0.0),
    # the trunk wider than deep: a left and a right capsule each (Jason's chest is deep: lying flat, its front is
    # about 17 cm above his spine joints; 2026-12-10, Lucia's hands sank into it with a round 14 cm chest)
    ("belly", "SKEL_Spine0", "SKEL_Spine3", 0.095, 0.09, 0.04, 0.05),
    ("belly", "SKEL_Spine0", "SKEL_Spine3", 0.095, 0.09, 0.04, -0.05),
    ("chest", "SKEL_Spine3", "SKEL_Spine6", 0.11, 0.095, 0.065, 0.06),
    ("chest", "SKEL_Spine3", "SKEL_Spine6", 0.11, 0.095, 0.065, -0.06),
    ("breasts", "SKEL_Spine5", None, 0.0, 0.06, 0.13, 0.07),
    ("breasts", "SKEL_Spine5", None, 0.0, 0.06, 0.13, -0.07),
    ("shoulders", "SKEL_L_UpperArm", "SKEL_R_UpperArm", 0.05, 0.045, 0.0, 0.0),
    ("neck", "SKEL_Neck0", "SKEL_Head", 0.05, 0.045, 0.0, 0.0),
    ("head", "SKEL_Head", "SKEL_Head+up", 0.095, 0.09, 0.0, 0.0),
]
for _s in "LR":
    CAPSULES += [
        (_s + " thigh", "SKEL_%s_Thigh" % _s, "SKEL_%s_Thigh@0.6" % _s, 0.075, 0.075, 0.0, 0.0),
        (_s + " knee", "SKEL_%s_Thigh@0.6" % _s, "SKEL_%s_Calf" % _s, 0.055, 0.05, 0.0, 0.0),
        (_s + " shin", "SKEL_%s_Calf" % _s, "SKEL_%s_Foot" % _s, 0.045, 0.04, 0.0, 0.0),
        (_s + " foot", "SKEL_%s_Foot" % _s, "SKEL_%s_Toe0" % _s, 0.035, 0.032, 0.0, 0.0),
        (_s + " upper arm", "SKEL_%s_UpperArm" % _s, "SKEL_%s_Forearm" % _s, 0.05, 0.042, 0.0, 0.0),
        (_s + " forearm", "SKEL_%s_Forearm" % _s, "SKEL_%s_Hand" % _s, 0.038, 0.032, 0.0, 0.0),
        (_s + " hand", "SKEL_%s_Hand" % _s, "SKEL_%s_Finger21" % _s, 0.025, 0.022, 0.0, 0.0),
        (_s + " fingers", "SKEL_%s_Finger21" % _s, "SKEL_%s_Finger23" % _s, 0.011, 0.010, 0.0, 0.0),
    ]
CHILD = {"SKEL_L_Thigh": "SKEL_L_Calf", "SKEL_R_Thigh": "SKEL_R_Calf"}
ARMS = {s + " " + p for s in "LR" for p in ("forearm", "hand", "fingers")}
# contact the scenes are made of, reported apart from clipping: hips on hips, and a straddle (thighs round the hips
# and waist: her inner thighs on his sides)
CONTACT = {("hips", "hips"), ("hips", "L thigh"), ("hips", "R thigh"), ("L thigh", "hips"), ("R thigh", "hips"),
           ("belly", "L thigh"), ("belly", "R thigh"), ("L thigh", "belly"), ("R thigh", "belly")}


def _closest(p1, q1, p2, q2):
    """Distance between segments p1-q1 and p2-q2."""
    d1 = [b - a for a, b in zip(p1, q1)]
    d2 = [b - a for a, b in zip(p2, q2)]
    r = [a - b for a, b in zip(p1, p2)]
    a = sum(x * x for x in d1)
    e = sum(x * x for x in d2)
    f = sum(x * y for x, y in zip(d2, r))
    if a < 1e-12 and e < 1e-12:
        s = t = 0.0
    elif a < 1e-12:
        s, t = 0.0, max(0.0, min(1.0, f / e))
    else:
        c = sum(x * y for x, y in zip(d1, r))
        if e < 1e-12:
            t, s = 0.0, max(0.0, min(1.0, -c / a))
        else:
            b = sum(x * y for x, y in zip(d1, d2))
            den = a * e - b * b
            s = max(0.0, min(1.0, (b * f - c * e) / den)) if den > 1e-12 else 0.0
            t = (b * s + f) / e
            if t < 0.0:
                t, s = 0.0, max(0.0, min(1.0, -c / a))
            elif t > 1.0:
                t, s = 1.0, max(0.0, min(1.0, (b - c) / a))
    c1 = [p + x * s for p, x in zip(p1, d1)]
    c2 = [p + x * t for p, x in zip(p2, d2)]
    return math.dist(c1, c2)


def capsules(pose, f, female, turn):
    """The body's capsules this frame: [(name, a, b, r)]; turn(pose, f, bone) -> the bone's turn from its rest pose
    (its up and front)."""
    pos = pose.positions(f)
    front_of = {}
    out = []
    for name, ja, jb, rm, rf, fwd, side in CAPSULES:
        r = rf if female else rm
        if r <= 0.0:
            continue

        def at(j):
            if "@" in j:
                b_, t = j.split("@")
                p, q = pos[pose.index[b_]], pos[pose.index[CHILD[b_]]]
                return tuple(x + (y - x) * float(t) for x, y in zip(p, q))
            return pos[pose.index[j]]
        a = at(ja)
        if jb == "SKEL_Head+up":
            u = _rot(turn(pose, f, "SKEL_Head"), (0.0, 0.0, 1.0))
            b = tuple(x + 0.12 * y for x, y in zip(a, u))
        else:
            b = a if jb is None else at(jb)
        if fwd or side:
            if ja not in front_of:
                q = turn(pose, f, ja)
                front_of[ja] = (_rot(q, (0.0, 1.0, 0.0)), _rot(q, (-1.0, 0.0, 0.0)))
            fr, lf = front_of[ja]
            off = tuple(fwd * x + side * y for x, y in zip(fr, lf))
            a = tuple(x + y for x, y in zip(a, off))
            b = tuple(x + y for x, y in zip(b, off))
        out.append((name, a, b, r))
    return out


def _rot(q, v):
    x, y, z, w = q
    # q * v * q^-1
    tx, ty, tz = 2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + y * tz - z * ty, v[1] + w * ty + z * tx - x * tz, v[2] + w * tz + x * ty - y * tx)


def check(pose_a, pose_b, surface, turn, tol=0.015, step=2, contact=frozenset()):
    # surface: a height, or a function of a point giving the height under it (an edge scene's surface and floor)
    """-> {(kind, name a, name b): (worst depth m, frames)}: kind 'pair' (his capsule into hers), 'contact' (hips on
    hips, and the scene's own `contact` pairs), 'his self' / 'her self' (an arm into the body's own trunk or legs),
    'his floor' / 'her floor'."""
    found, frames = {}, {}

    def note(key, depth):
        w, n = found.get(key, (0.0, 0))
        seen = frames.setdefault(key, set())
        found[key] = (max(w, depth), n + (f not in seen))   # a frame once, however many capsules share a name
        seen.add(f)
    for f in range(0, len(pose_a.frames), step):
        ca = capsules(pose_a, f, False, turn)
        cb = capsules(pose_b, f, True, turn)
        for na, a1, a2, ra in ca:
            for nb, b1, b2, rb in cb:
                depth = ra + rb - _closest(a1, a2, b1, b2)
                if depth > tol:
                    note(("contact" if (na, nb) in CONTACT or (na, nb) in contact else "pair", na, nb), depth)
        for who, cs in (("his", ca), ("her", cb)):
            for na, a1, a2, ra in cs:
                if na not in ARMS:
                    continue
                side = na[0]
                for nb, b1, b2, rb in cs:
                    if nb in ARMS or (nb.startswith(side) and "arm" in nb) or nb in ("shoulders", "neck", "chest"):
                        continue
                    depth = ra + rb - _closest(a1, a2, b1, b2)
                    if depth > tol:
                        note((who + " self", na, nb), depth)
            for na, a1, a2, ra in cs:
                low = a1 if a1[2] <= a2[2] else a2
                depth = (surface(low) if callable(surface) else surface) - (low[2] - ra)
                if depth > tol:
                    note((who + " floor", na, ""), depth)
    return found


def report(found, frames, log, tol=0.015):
    if not found:
        log("clipping: none deeper than %.0f mm" % (1000 * tol))
        return
    log("clipping deeper than %.0f mm (worst, share of frames):" % (1000 * tol))
    for (kind, na, nb), (w, n) in sorted(found.items(), key=lambda kv: -kv[1][0]):
        log("  %-10s %-12s %s %-12s %3.0f mm, %3.0f %%" % (kind, na, "into" if nb else "", nb, 1000 * w,
                                                        100.0 * n / frames))
