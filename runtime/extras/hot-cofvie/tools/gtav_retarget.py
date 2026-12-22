"""Retargets GTA V clips (ycd2json output) onto a GTA VI skeleton, as per-bone tracks anim_patch.py can put in a
VI template clip.

The GTA V part is LEGACY: the default scenes are built (pose_builder.py), and GTA V's are kept for development and
testing only (README.md, "Making the scene data by hand", Legacy). Every scene still uses this module's quaternion helpers, its Pose (a
clip's frames on a VI skeleton) and its reading of the VI skeleton files.

GTA V side: ycd2json JSON (clips with parts {animation, start, end, rate}; animations with tracks {bone tag,
format, track type} and per-frame values) and a skeleton exported by OpenRAGE (`.skel` text: Bone NAME TAG,
RotationQuaternion, LocalOffset). VI side: a skeleton JSON (name, hash, parent, local rotation, translation),
read from the game's body fragments (data/vi_skeleton_{male,female}.json).

Rotations move by world orientation: per frame, GTA V's pose is composed down its hierarchy; each VI bone takes the
world rotation of the GTA V bone it maps to, times a fixed per-bone correction measured between the two rest poses
(both rigs are RAGE rigs: Z up, the root turned 180 degrees about Z, the pelvis 90 degrees about Y, x along each
bone). VI's seven spine bones share GTA V's four (interpolated), its three neck bones GTA V's one. Each VI local
rotation is then its parent's world rotation inverted times its own. Bones GTA V lacks keep VI's rest rotation.
Placement: VI's scripted-anim task does not place a ped by the clip's mover, so each ped's GTA V mover is baked
into its root (relative to one origin mover shared by both clips of a pair), so two clips authored together stay
together.

Quaternions are (x, y, z, w), Hamilton product; q * v rotates v.
"""
import json
import math
import re

import vi_anim

V_TRACK_TRANSLATION, V_TRACK_ROTATION = 0, 1
FPS = 30.0


# ---- quaternions
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qnorm(q):
    n = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / n for c in q)


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return p[:3]


def qslerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b, d = tuple(-x for x in b), -d
    if d > 0.9995:
        return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))
    th = math.acos(d)
    s = math.sin(th)
    wa, wb = math.sin((1 - t) * th) / s, math.sin(t * th) / s
    return tuple(wa * x + wb * y for x, y in zip(a, b))


def qangle(a, b):
    return math.degrees(2 * math.acos(min(1.0, abs(sum(x * y for x, y in zip(qnorm(a), qnorm(b)))))))


# ---- skeletons
def read_skel(path):
    """OpenRAGE .skel -> [{name, tag, parent, rotation, translation}] in file (parent-first) order."""
    bones, stack, pending = [], [], None
    for line in open(path, encoding="utf-8", errors="replace"):
        t = line.strip()
        m = re.match(r"Bone (\S+) (\d+)$", t)
        if m:
            pending = {"name": m.group(1), "tag": int(m.group(2)), "parent": stack[-1] if stack else None,
                       "rotation": (0.0, 0.0, 0.0, 1.0), "translation": (0.0, 0.0, 0.0)}
            bones.append(pending)
            continue
        if t == "{" and pending is not None:
            stack.append(len(bones) - 1)
            pending = None
        elif t == "{":
            stack.append(stack[-1] if stack else None)   # a Children block: same owner
        elif t == "}":
            stack.pop()
        elif t.startswith("RotationQuaternion") and stack and stack[-1] is not None:
            bones[stack[-1]]["rotation"] = tuple(float(x) for x in t.split()[1:5])
        elif t.startswith("LocalOffset") and stack and stack[-1] is not None:
            bones[stack[-1]]["translation"] = tuple(float(x) for x in t.split()[1:4])
    return bones


def read_vi_skeleton(path):
    return [{"name": j["name"], "parent": j["parent"], "rotation": tuple(j["rotation"]),
             "translation": tuple(j["translation"])} for j in json.load(open(path, encoding="utf-8"))]


def world_pose(bones, local_rot, local_trans=None):
    """Compose down the hierarchy -> (world rotations, world positions) lists. local_* override by index."""
    wr, wp = [None] * len(bones), [None] * len(bones)
    for i, b in enumerate(bones):
        r = local_rot.get(i, b["rotation"])
        t = (local_trans or {}).get(i, b["translation"])
        p = b["parent"]
        if p is None:
            wr[i], wp[i] = qnorm(r), t
        else:
            wr[i] = qnorm(qmul(wr[p], r))
            wp[i] = tuple(a + c for a, c in zip(wp[p], qrot(wr[p], t)))
    return wr, wp


# ---- GTA V clips
def _sample(frames, f, quat):
    f = max(0.0, min(len(frames) - 1.0, f))
    i = int(math.floor(f))
    j = min(len(frames) - 1, i + 1)
    a, b, t = frames[i], frames[j], f - i
    if quat:
        return qslerp(tuple(a), tuple(b), t)
    return tuple(x + (y - x) * t for x, y in zip(a[:3], b[:3]))   # vectors come padded to 4 (w = 1)


def v_clip(data, clip_name, fps=FPS, start=0.0, end=None):
    """-> (duration, frame count, {(tag, track type): [per-frame value]}) at fps over the clip (its parts: each an
    animation window [start, end] at its rate; where parts share a track the higher frame rate wins), or over
    [start, end] seconds of it."""
    clip = next(c for c in data["clips"] if c["name"] == clip_name)
    full = min((p["end"] - p["start"]) / (p["rate"] or 1.0) for p in clip["parts"])
    end = full if end is None else min(full, end)
    dur = end - start
    n = int(round(dur * fps)) + 1
    tracks, rate_of = {}, {}
    for part in clip["parts"]:
        an = data["animations"][part["animation"]]
        afps = (an["frames"] - 1) / an["duration"] if an["duration"] else fps
        for k, tr in enumerate(an["tracks"]):
            key = (tr["bone"], tr["track"])
            if key in tracks and rate_of[key] >= afps:
                continue
            vals = an["values"][k]
            out = []
            for i in range(n):
                tsec = part["start"] + (start + i * dur / (n - 1)) * (part["rate"] or 1.0)
                out.append(_sample(vals, tsec * afps, tr["format"] == 1))
            tracks[key], rate_of[key] = out, afps
    return dur, n, tracks


# ---- retargeting
SPINE_V = ["SKEL_Spine0", "SKEL_Spine1", "SKEL_Spine2", "SKEL_Spine3"]


def default_map(vi_names, v_names):
    """VI bone -> (V bone a, V bone b, t): its world rotation is V's a slerped toward b by t."""
    m = {}
    for n in vi_names:
        if n.startswith("SKEL_") and n in v_names and n not in ("SKEL_Spine1", "SKEL_Spine2", "SKEL_Spine3"):
            m[n] = (n, n, 0.0)
    for k in range(7):   # VI Spine0..6 over V Spine0..3
        x = k * 3.0 / 6.0
        a = int(math.floor(x))
        b = min(3, a + 1)
        m["SKEL_Spine%d" % k] = (SPINE_V[a], SPINE_V[b], x - a)
    for k, t in enumerate((0.0, 1.0 / 3.0, 2.0 / 3.0)):
        m["SKEL_Neck%d" % k] = ("SKEL_Neck_1", "SKEL_Head", t)
    return {k: v for k, v in m.items() if k in vi_names and v[0] in v_names and v[1] in v_names}


def _twist_x(q):
    """The part of q that turns about the x axis (bone axis): q = swing * twist."""
    t = (q[0], 0.0, 0.0, q[3])
    n = math.sqrt(t[0] * t[0] + t[3] * t[3])
    return (t[0] / n, 0.0, 0.0, t[3] / n) if n > 1e-6 else (0.0, 0.0, 0.0, 1.0)


def clip_mover(data, clip_name, start=0.0):
    """The first frame (at `start` seconds) of a GTA V clip's mover: ((x, y, z), (x, y, z, w)) or None."""
    _d, _n, tr = v_clip(data, clip_name, FPS, start, start + 0.1)
    if (0, 5) not in tr or (0, 6) not in tr:
        return None
    return tuple(tr[(0, 5)][0][:3]), tuple(tr[(0, 6)][0])


class Pose:
    """One ped's retargeted clip: the VI skeleton, and per frame its world rotations (`rot`), the positions of its
    parentless bones (`roots`: SKEL_ROOT and Capsule_Offset, in the origin's frame: the first ped of the pair stands at 0, ground at z = -1) and GTA V's own joint
    positions in the same frame (`v_pos`, by bone name), for contact targets."""

    def __init__(self, skeleton, duration, frames):
        self.I, self.duration, self.frames = skeleton, duration, frames
        self.index = {b["name"]: i for i, b in enumerate(skeleton)}

    def positions(self, f):
        fr, I = self.frames[f], self.I
        pos = [None] * len(I)
        for i, b in enumerate(I):
            p = b["parent"]
            pos[i] = fr["roots"][i] if p is None else tuple(
                a + c for a, c in zip(pos[p], qrot(fr["rot"][p], b["translation"])))
        return pos

    def tracks(self):
        """-> {(VI bone hash, track type hash): [per-frame value]}: local rotation and translation of every bone,
        the root's translation its placement, and the mover a standing ped's (0, 0, 1) / identity."""
        out = {}
        rot_t, trans_t = vi_anim.joaat("bonerotation"), vi_anim.joaat("bonetranslation")
        hashes = [vi_anim.joaat(b["name"].lower()) for b in self.I]
        for fr in self.frames:
            for i, b in enumerate(self.I):
                p = b["parent"]
                w = fr["rot"][i]
                local = w if p is None else qnorm(qmul(qinv(fr["rot"][p]), w))
                if local[3] < 0:
                    local = tuple(-c for c in local)
                out.setdefault((hashes[i], rot_t), []).append(local)
                out.setdefault((hashes[i], trans_t), []).append(tuple(fr["roots"][i] if p is None else b["translation"]))
            out.setdefault((0, vi_anim.MOVER_TRANSLATION), []).append((0.0, 0.0, 1.0))
            out.setdefault((0, vi_anim.MOVER_ROTATION), []).append((0.0, 0.0, 0.0, 1.0))
        return out


def _rotation_between(a, b):
    """The shortest rotation turning direction a onto direction b."""
    na = math.sqrt(sum(x * x for x in a)) or 1.0
    nb = math.sqrt(sum(x * x for x in b)) or 1.0
    a, b = [x / na for x in a], [x / nb for x in b]
    d = sum(x * y for x, y in zip(a, b))
    if d > 0.999999:
        return (0.0, 0.0, 0.0, 1.0)
    c = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    if d < -0.999999:
        axis = (1.0, 0.0, 0.0) if abs(a[0]) < 0.9 else (0.0, 1.0, 0.0)
        c = (a[1] * axis[2] - a[2] * axis[1], a[2] * axis[0] - a[0] * axis[2], a[0] * axis[1] - a[1] * axis[0])
        n = math.sqrt(sum(x * x for x in c))
        return (c[0] / n, c[1] / n, c[2] / n, 0.0)
    return qnorm((c[0], c[1], c[2], 1.0 + d))


def two_bone_ik(pose, f, upper, lower, end, target, weight=1.0, pole=None):
    """Bends the chain upper -> lower -> end of frame f so that `end` reaches `target` (clamped to the chain's
    reach), keeping the bend plane (the elbow or knee stays on its side) and the end bone's world rotation.
    pole: the bend direction the frame before (a list, updated in place): an almost straight limb's own bend
    direction is noise, and one that turns over between two frames is a pop (2026-12-08: Jason's forearm flipped
    72 degrees in one frame of the finish), so then the frame before's is kept."""
    fr = pose.frames[f]
    a, b, c = (pose.index[n] for n in (upper, lower, end))
    pos = pose.positions(f)
    pa, pb, pc = pos[a], pos[b], pos[c]
    if weight < 1.0:
        target = tuple(x + (y - x) * weight for x, y in zip(pc, target))
    l1 = math.dist(pa, pb)
    l2 = math.dist(pb, pc)
    to = [t - s for t, s in zip(target, pa)]
    d = math.sqrt(sum(x * x for x in to)) or 1e-6
    d = max(abs(l1 - l2) + 1e-4, min(l1 + l2 - 1e-4, d))
    dirn = [x / (math.sqrt(sum(y * y for y in to)) or 1e-6) for x in to]
    # pole: the current mid joint's offset off the reach line
    ab = [x - y for x, y in zip(pb, pa)]
    along = sum(x * y for x, y in zip(ab, dirn))
    perp = [x - along * y for x, y in zip(ab, dirn)]
    pn = math.sqrt(sum(x * x for x in perp))
    hint = None
    if pole is not None and len(pole) == 3:
        hp = sum(x * y for x, y in zip(pole, dirn))
        hint = [x - hp * y for x, y in zip(pole, dirn)]
        hn = math.sqrt(sum(x * x for x in hint))
        hint = [x / hn for x in hint] if hn > 1e-6 else None
    if pn < 1e-6 and hint is None:
        return
    perp = [x / pn for x in perp] if pn >= 1e-6 else hint
    if hint is not None and (pn < 0.04 * l1 or sum(x * y for x, y in zip(perp, hint)) < 0.5):
        perp = hint
    if pole is not None:
        pole[:] = perp
    cos_a = max(-1.0, min(1.0, (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)))
    sin_a = math.sqrt(1 - cos_a * cos_a)
    mid = tuple(s + l1 * (cos_a * u + sin_a * v) for s, u, v in zip(pa, dirn, perp))
    endp = tuple(s + d * u for s, u in zip(pa, dirn))
    keep_end = fr["rot"][c]
    ra = _rotation_between(ab, [x - y for x, y in zip(mid, pa)])
    fr["rot"][a] = qnorm(qmul(ra, fr["rot"][a]))
    # the lower bone after the upper turned: its direction now ra * (pc - pb); turn it onto endp - mid
    bc = qrot(ra, [x - y for x, y in zip(pc, pb)])
    rb = _rotation_between(bc, [x - y for x, y in zip(endp, mid)])
    fr["rot"][b] = qnorm(qmul(rb, qmul(ra, fr["rot"][b])))
    fr["rot"][c] = keep_end
    # bones between the chain's ends and the end bone's children follow their parents (rotations are world, so
    # children of upper/lower that are not on the chain keep their world rotations: re-derive them from locals)
    _refollow(pose, fr, {a, b}, {b, c})


def _refollow(pose, fr, moved, chain):
    """Children of moved bones (not on the chain) keep their rest-relative local: recompute their world rotation."""
    I = pose.I
    local = {}
    for i, b in enumerate(I):
        p = b["parent"]
        if p in moved and i not in chain:
            local[i] = True
    if not local:
        return
    # their locals as they were before the move are unknown here; use the rest local (VI-only helper bones)
    for i in sorted(local):
        b = I[i]
        stack = [i]
        while stack:
            k = stack.pop()
            p = I[k]["parent"]
            fr["rot"][k] = qnorm(qmul(fr["rot"][p], I[k]["rotation"]))
            stack.extend(j for j, bb in enumerate(I) if bb["parent"] == k)


def retarget(data, clip_name, v_skel, vi_skel, origin=None, fps=FPS):
    """GTA V clip -> (duration, VI tracks) (see retarget_pose and Pose.tracks)."""
    pose = retarget_pose(data, clip_name, v_skel, vi_skel, origin, fps)
    return pose.duration, pose.tracks()


def retarget_pose(data, clip_name, v_skel, vi_skel, origin=None, fps=FPS, start=0.0, end=None, match_pelvis=True):
    """GTA V clip -> Pose: every VI skeleton bone (mapped bones follow GTA V, the others keep VI's rest pose).
    origin: a GTA V mover ((x, y, z), quaternion), normally clip_mover() of the pair's first ped; each ped's own
    mover is baked into its root relative to it (see below). match_pelvis: the root is placed so that VI's pelvis is
    where GTA V's is (contact between two peds is at the pelvis)."""
    V, I = read_skel(v_skel), read_vi_skeleton(vi_skel)
    pel = next((i for i, b in enumerate(I) if b["name"] == "SKEL_Pelvis"), None)
    vix = {b["name"]: i for i, b in enumerate(V)}
    tag2v = {b["tag"]: i for i, b in enumerate(V)}
    dur, n, tr = v_clip(data, clip_name, fps, start, end)
    mp = default_map({b["name"] for b in I}, set(vix))
    vbind_r, _ = world_pose(V, {})
    ibind_r, _ = world_pose(I, {})

    def vsrc(world, a, b, t):
        qa, qb = world[vix[a]], world[vix[b]]
        return qa if t == 0.0 or a == b else qslerp(qa, qb, t)

    # fixed per-bone correction: only the twist about the bone axis between the two rest frames (the rest poses
    # differ a little in arm and spine bend, which is pose, not convention)
    corr = {n_: _twist_x(qmul(qinv(vsrc(vbind_r, *mp[n_])), ibind_r[i])) for i, b in enumerate(I)
            for n_ in [b["name"]] if n_ in mp}
    frames = []
    root = vix.get("SKEL_ROOT")
    # The scripted-anim task does not place a ped by the clip's mover (2026-12-08: with GTA V's movers copied, the
    # pair stood on one spot and a 180-degree turn of the mover changed nothing), so each ped's mover is baked into
    # its root, in the frame of `origin` (a mover: translation, rotation; the pair's first ped's), and the mover
    # tracks get a standing ped's values (0, 0, 1) / identity as VI's own standing clips have.
    o_t, o_r = origin if origin else ((0.0, 0.0, 1.0), (0.0, 0.0, 0.0, 1.0))
    o_inv = qinv(qnorm(tuple(o_r)))
    for f in range(n):
        lr, lt = {}, {}
        for (tag, ttype), vals in tr.items():
            i = tag2v.get(tag)
            if i is None:
                continue
            if ttype == V_TRACK_ROTATION:
                lr[i] = vals[f]
            elif ttype == V_TRACK_TRANSLATION:
                lt[i] = vals[f]
        mt = tr[(0, 5)][f] if (0, 5) in tr else o_t
        mr = tr[(0, 6)][f] if (0, 6) in tr else o_r
        g = qnorm(qmul(o_inv, tuple(mr)))   # this ped's mover in the origin's frame: turns its whole pose
        vw, vp = world_pose(V, lr, lt)
        iw = [None] * len(I)
        roots = {}
        for i, b in enumerate(I):
            p = b["parent"]
            if b["name"] in mp:
                iw[i] = qnorm(qmul(g, qmul(vsrc(vw, *mp[b["name"]]), corr[b["name"]])))
            else:
                iw[i] = qnorm(qmul(g, b["rotation"])) if p is None else qnorm(qmul(iw[p], b["rotation"]))
            if p is None:
                # root position: (mover - origin) + mover rotation * root offset, in the origin's frame
                rt = lt.get(root, b["translation"]) if b["name"] == "SKEL_ROOT" else b["translation"]
                roots[i] = qrot(o_inv, tuple(a - c + d for a, c, d in zip(mt[:3], o_t, qrot(tuple(mr), rt))))
        # GTA V's joints in the origin's frame (contact targets)
        v_pos = {V[i]["name"]: qrot(o_inv, tuple(a - c + d for a, c, d in zip(mt[:3], o_t, qrot(tuple(mr), vp[i]))))
                 for i in range(len(V))}
        # the pelvis where GTA V's is (2026-12-08: from the root alone Lucia's pelvis stood 6.5 cm above Poppy's,
        # so the pair met at the wrong height): the root moves by what puts VI's pelvis on GTA V's
        if match_pelvis and "SKEL_Pelvis" in v_pos and pel is not None and I[pel]["parent"] in roots:
            r = I[pel]["parent"]
            want = tuple(p - q for p, q in zip(v_pos["SKEL_Pelvis"], qrot(iw[r], I[pel]["translation"])))
            roots[r] = want
        v_rot = {V[i]["name"]: qnorm(qmul(g, vw[i])) for i in range(len(V))}
        frames.append({"rot": iw, "roots": roots, "v_pos": v_pos, "v_rot": v_rot})
    return Pose(I, dur, frames)
