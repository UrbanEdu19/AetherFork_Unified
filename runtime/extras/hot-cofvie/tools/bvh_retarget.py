"""Imports BVH motion capture onto a GTA VI skeleton, as the same Pose gtav_retarget.py makes from GTA V clips, so
gtav_pair.py's contacts, seating, beats and patch writing work on it unchanged.

What a BVH needs:
  * a humanoid skeleton: hips, a spine (one joint or more), a head, and on each side a thigh, knee, ankle, upper arm,
    elbow and wrist; a neck, collarbones and toes are used when there, fingers are not (VI's hands keep their rest
    pose). Joint names of Mixamo, MotionBuilder / HumanIK, CMU (cgspeed), 3ds Max Biped, Unreal, Unity, Rokoko,
    Rigify, Character Creator, Advanced Skeleton, Second Life (classic and Avastar) and Daz Genesis are recognised;
    others can be named by hand (--map, see below).
  * a rest pose (every rotation zero) standing upright, facing anywhere: T-pose, A-pose, arms down. Limbs are
    matched by direction, so the rest pose's arm angle does not matter.
  * any units (m, cm, mm, inches, CMU's), any up axis (the rest pose's), any frame rate (resampled to 30 fps).
  * a pair: two files of one scene (the same world: as one capture session or one scene exports them), or one file
    with both skeletons. Second Life couples' files are not in one world (each is placed by its furniture's
    notecard): place the second ped by hand (pair_poses' b_offset, b_turn).

How: per frame, each mapped VI bone's world rotation is the BVH joint's rotation since its rest pose, applied to
VI's rest pose turned the same way (both rest poses upright, facing +y). Limbs (collarbone, upper arm, forearm,
thigh, calf) are matched by direction first (VI's rest arms hang 40 degrees, a T-pose's are level: the turn between
the two rest directions), and every frame put exactly along the BVH's bone; hands follow their forearm's match,
feet and the head their own rest. VI's seven spine bones share the BVH's spine joints (interpolated), its three
neck bones the neck and head. The root goes where VI's hip joints sit on the BVH's (VI's pelvis joint is 9 cm above
them; a BVH's hips joint anywhere near). Unmapped VI bones keep their rest pose under their parent.

Frame (as gtav_retarget's): the first ped's hip joints' middle at x = y = 0, facing +y at the start, ground at z = -1.
`v_pos` holds the BVH's joints under GTA V's bone names (SKEL_Pelvis is VI's pelvis point, SKEL_Spine0..3 points
along the BVH's spine where VI's Spine0/2/4/6 are), `v_rot` SKEL_ROOT the ped's heading.

--map FILE: JSON {"joint name": "class"}, class one of pelvis, spine, neck, head, L_clavicle, L_upperarm, L_forearm,
L_hand, L_thigh, L_calf, L_foot, L_toe (R_ the same), twist (a roll bone: skipped), none (ignored).

Usage (reads only): python -I bvh_retarget.py <file.bvh>[#N] [<file2.bvh>[#N]] [--map FILE] [--scale M]
                                              [--up AXIS] [--ground zero|auto|M] [--start S]
  -> what each file holds (skeletons, joints used, units, up axis, frames) and where the second ped stands.
  #N: the Nth skeleton of a file (from 1). Pairs are built with gtav_pair.py (a .bvh in place of a GTA V clip).
"""
import argparse
import json
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gtav_retarget as R  # noqa: E402
from gtav_retarget import qinv, qmul, qnorm, qrot, qslerp  # noqa: E402

FPS = R.FPS
ID = (0.0, 0.0, 0.0, 1.0)
TURN = (0.0, 0.0, 1.0, 0.0)   # 180 degrees about z: VI's rest skeleton faces -y, a ped in a clip +y
ANKLE_HEIGHT = 0.08           # --ground auto with no toe joints: the lowest ankle this far above the ground


# ---- vectors
def vadd(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def vsub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def vmul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def length(a):
    return math.sqrt(dot(a, a))


def unit(a):
    n = length(a) or 1.0
    return (a[0] / n, a[1] / n, a[2] / n)


def axis_quat(axis, degrees):
    h = math.radians(degrees) / 2
    q = [0.0, 0.0, 0.0, math.cos(h)]
    q[axis] = math.sin(h)
    return tuple(q)


def yaw_quat(theta):
    return (0.0, 0.0, math.sin(theta / 2), math.cos(theta / 2))


def heading_of(fwd):
    """The turn about z (radians) that takes +y onto fwd's horizontal part."""
    return math.atan2(-fwd[0], fwd[1])


def mat_quat(m):
    """Rotation matrix (rows) -> quaternion."""
    tr = m[0][0] + m[1][1] + m[2][2]
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        q = ((m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, 0.25 * s)
    elif m[0][0] > m[1][1] and m[0][0] > m[2][2]:
        s = math.sqrt(1.0 + m[0][0] - m[1][1] - m[2][2]) * 2
        q = (0.25 * s, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s)
    elif m[1][1] > m[2][2]:
        s = math.sqrt(1.0 + m[1][1] - m[0][0] - m[2][2]) * 2
        q = ((m[0][1] + m[1][0]) / s, 0.25 * s, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s)
    else:
        s = math.sqrt(1.0 + m[2][2] - m[0][0] - m[1][1]) * 2
        q = ((m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, 0.25 * s, (m[1][0] - m[0][1]) / s)
    return qnorm(q)


def frame_quat(src, dst):
    """The rotation taking orthonormal axes src[k] onto dst[k] (k = 0, 1, 2)."""
    m = [[sum(dst[k][r] * src[k][c] for k in range(3)) for c in range(3)] for r in range(3)]
    return mat_quat(m)


def snap_axis(v, degrees=30.0):
    """v's nearest coordinate axis when within `degrees` of it, else v (unit)."""
    v = unit(v)
    k = max(range(3), key=lambda i: abs(v[i]))
    if abs(v[k]) >= math.cos(math.radians(degrees)):
        a = [0.0, 0.0, 0.0]
        a[k] = 1.0 if v[k] > 0 else -1.0
        return tuple(a)
    return v


def axis_name(v):
    k = max(range(3), key=lambda i: abs(v[i]))
    return ("+" if v[k] > 0 else "-") + "xyz"[k] + ("" if abs(v[k]) > 0.9999 else " (tilted)")


# ---- BVH files
class Bvh:
    """A BVH file: joints (parents first: {name, parent, offset, channels [(kind p/r, axis, column)], end}), and
    frames of channel values. A joint's local rotation is its rotation channels composed in their listed order;
    position channels (the root's, and on some exports every joint's) give the joint's whole offset from its
    parent, as Blender's importer reads them."""

    def __init__(self, path):
        self.path = path
        self.joints = []
        text = open(path, encoding="utf-8", errors="replace").read()
        m = re.search(r"^\s*MOTION\b", text, re.M)
        if not m or not re.search(r"^\s*HIERARCHY\b", text, re.M):
            raise ValueError("%s: not a BVH file (no HIERARCHY / MOTION)" % path)
        self._hierarchy(text[:m.start()])
        self._motion(text[m.end():])
        self.children = [[] for _ in self.joints]
        for j, jt in enumerate(self.joints):
            if jt["parent"] is not None:
                self.children[jt["parent"]].append(j)
        self.depth = [0] * len(self.joints)
        for j, jt in enumerate(self.joints):
            if jt["parent"] is not None:
                self.depth[j] = self.depth[jt["parent"]] + 1
        self._cache = {}
        self.rest = self.fk([ID] * len(self.joints), [jt["offset"] for jt in self.joints])[1]

    def _hierarchy(self, text):
        stack, pending, col = [], None, 0
        for raw in text.splitlines():
            t = raw.strip()
            opens = t.endswith("{") and t != "{"
            if opens:
                t = t[:-1].strip()
            if not t or t.upper() == "HIERARCHY":
                continue
            word, rest = (re.split(r"\s+", t, maxsplit=1) + [""])[:2]
            w = word.upper()
            if w in ("ROOT", "JOINT"):
                parent = stack[-1] if stack and isinstance(stack[-1], int) else None
                self.joints.append({"name": rest.strip(), "parent": parent, "offset": (0.0, 0.0, 0.0),
                                    "channels": [], "end": None})
                pending = len(self.joints) - 1
            elif w == "END":
                pending = ("end", stack[-1])
            elif t == "{":
                stack.append(pending)
                pending = None
            elif t == "}":
                if stack:
                    stack.pop()
            elif w == "OFFSET" and stack:
                v = tuple(float(x) for x in rest.split()[:3])
                top = stack[-1]
                if isinstance(top, tuple):
                    if self.joints[top[1]]["end"] is None:
                        self.joints[top[1]]["end"] = v
                elif top is not None:
                    self.joints[top]["offset"] = v
            elif w == "CHANNELS" and stack and isinstance(stack[-1], int):
                names = rest.split()[1:]
                chans = []
                for name in names:
                    n = name.lower()
                    kind = "p" if n.endswith("position") else "r"
                    chans.append((kind, "xyz".index(n[0]), col))
                    col += 1
                self.joints[stack[-1]]["channels"] = chans
            if opens:
                stack.append(pending)
                pending = None
        if not self.joints:
            raise ValueError("%s: no joints" % self.path)
        self.nc = col

    def _motion(self, text):
        tok = text.split()
        low = [t.lower() for t in tok]
        try:
            n = int(tok[low.index("frames:") + 1])
            k = low.index("time:")
            self.frame_time = float(tok[k + 1]) or 1.0 / 30
        except (ValueError, IndexError):
            raise ValueError("%s: no 'Frames:' / 'Frame Time:' lines" % self.path)
        vals = tok[k + 2:]
        self.frames = min(n, len(vals) // self.nc) if self.nc else n
        self.values = [float(x) for x in vals[:self.frames * self.nc]]
        if self.frames < 1:
            raise ValueError("%s: no frames" % self.path)

    @property
    def duration(self):
        return (self.frames - 1) * self.frame_time

    def local(self, k):
        """Frame k -> (local rotations, local translations) per joint."""
        if k in self._cache:
            return self._cache[k]
        row = self.values[k * self.nc:(k + 1) * self.nc]
        rots, trans = [], []
        for jt in self.joints:
            q, pos = ID, list(jt["offset"])
            for kind, axis, c in jt["channels"]:
                if kind == "r":
                    q = qmul(q, axis_quat(axis, row[c]))
                else:
                    pos[axis] = row[c]
            rots.append(qnorm(q))
            trans.append(tuple(pos))
        if len(self._cache) > 64:
            self._cache.clear()
        self._cache[k] = (rots, trans)
        return rots, trans

    def sample(self, t):
        """Local rotations and translations at t seconds (between frames: slerp / lerp)."""
        f = max(0.0, min(self.frames - 1.0, t / self.frame_time))
        i = int(math.floor(f))
        j = min(self.frames - 1, i + 1)
        u = f - i
        ra, ta = self.local(i)
        if u < 1e-6 or j == i:
            return ra, ta
        rb, tb = self.local(j)
        return ([qslerp(a, b, u) for a, b in zip(ra, rb)],
                [tuple(x + (y - x) * u for x, y in zip(a, b)) for a, b in zip(ta, tb)])

    def fk(self, rots, trans):
        """-> (world rotations, world positions) per joint (BVH world: rest rotations are identity)."""
        wr, wp = [None] * len(self.joints), [None] * len(self.joints)
        for j, jt in enumerate(self.joints):
            p = jt["parent"]
            if p is None:
                wr[j], wp[j] = rots[j], trans[j]
            else:
                wr[j] = qnorm(qmul(wr[p], rots[j]))
                wp[j] = vadd(wp[p], qrot(wr[p], trans[j]))
        return wr, wp

    def ancestors(self, j):
        out = []
        p = self.joints[j]["parent"]
        while p is not None:
            out.append(p)
            p = self.joints[p]["parent"]
        return out

    def subtree(self, j):
        out, stack = [], [j]
        while stack:
            k = stack.pop()
            out.append(k)
            stack.extend(self.children[k])
        return out


# ---- joint names
DROP = {"m", "bend", "def", "cc", "base", "jnt", "bone"}
SKIP = {"end", "nub", "top", "site", "tip", "finger", "thumb", "index", "middle", "ring", "pinky", "little", "jaw",
        "eye", "eyes", "ear", "tongue", "teeth", "brow", "lid", "nose", "lip", "cheek", "breast", "nipple", "butt",
        "penis", "genitals", "vagina", "hair", "tail", "wing", "prop", "weapon", "camera", "ik", "pole", "target",
        "helper", "dummy", "carpal"}
TWIST = {"twist", "roll", "share"}
SIDED = {"clavicle": "clavicle", "clav": "clavicle", "collar": "clavicle", "collarbone": "clavicle",
         "scapula": "clavicle", "shoulder": "shoulder",
         "upperarm": "upperarm", "arm": "upperarm", "shldr": "upperarm", "uparm": "upperarm", "humerus": "upperarm",
         "forearm": "forearm", "lowerarm": "forearm", "elbow": "forearm", "loarm": "forearm",
         "hand": "hand", "wrist": "hand",
         "thigh": "thigh", "upleg": "thigh", "upperleg": "thigh", "hip": "thigh", "femur": "thigh",
         "calf": "calf", "leg": "calf", "shin": "calf", "lowerleg": "calf", "knee": "calf", "loleg": "calf",
         "foot": "foot", "ankle": "foot",
         "toe": "toe", "toes": "toe", "toe0": "toe", "ball": "toe", "metatarsals": "toe"}
PELVIS = {"pelvis": 3, "hips": 2, "hip": 2, "root": 1}
SPINE = ("spine", "abdomen", "chest", "torso", "lowerback", "upperback", "back", "waist", "upperchest", "belly")
CLASSES = {"pelvis", "spine", "neck", "head", "twist", "none"} | {s + "_" + p for s in "LR" for p in
                                                                    ("clavicle", "upperarm", "forearm", "hand",
                                                                     "thigh", "calf", "foot", "toe")}


def name_tokens(name):
    n = re.split(r"[:|]", name)[-1]
    for pre in ("bip001", "bip01", "mixamorig", "character"):
        if n.lower().startswith(pre):
            n = re.sub(r"^\d*[\s_.-]*", "", n[len(pre):])
            break
    return [t.lower() for t in re.findall(r"[A-Z]+(?=[A-Z][a-z])|[A-Z]?[a-z]+|[A-Z]+|\d+", n)]


def classify(name, overrides=None):
    """A joint name -> (class, priority) or None. Classes: pelvis (priority: pelvis 3, hips 2, root 1), spine, neck,
    head, twist, and sided L_/R_ clavicle, shoulder (clavicle or upper arm: decided per skeleton), upperarm,
    forearm, hand, thigh, calf, foot, toe."""
    if overrides and name in overrides:
        c = overrides[name]
        return None if c == "none" else (c, 9)
    side, rest = None, []
    for t in name_tokens(name):
        if t in ("left", "l"):
            side = "L"
        elif t in ("right", "r"):
            side = "R"
        elif t not in DROP:
            rest.append(t)
    if not rest or any(t in SKIP for t in rest):
        return None
    if any(t in TWIST for t in rest):
        return ("twist", 0)
    key = "".join(rest)
    if side:
        part = SIDED.get(key)
        return (side + "_" + part, 1) if part else None
    if key in PELVIS:
        return ("pelvis", PELVIS[key])
    if key.startswith(SPINE):
        return ("spine", 1)
    if key.startswith("neck"):
        return ("neck", 1)
    if key == "head":
        return ("head", 1)
    return None


# ---- skeletons in a file
class Character:
    """One skeleton of a BVH file, its joints mapped: j[class] -> joint index (pelvis, head, sided limbs), spine and
    neck -> lists along the path to the head; its rest frame `rest_q` (rest pose -> upright facing +y), `up` (the
    rest pose's up, snapped to an axis: the world's up) and `scale` (metres per unit)."""

    LIMBS = ("thigh", "calf", "foot", "upperarm", "forearm", "hand")

    def __init__(self, bvh, head, hub, cls, scale=None, label=""):
        self.bvh, self.label, self.head_joint, self.hub = bvh, label, head, hub
        J = bvh.joints
        sub = set(bvh.subtree(hub))
        up_chain = []
        for a in bvh.ancestors(hub):
            if sum(1 for k in bvh.subtree(a) if cls[k] and cls[k][0] == "head") > 1:
                break
            up_chain.append(a)
        self.j = {}
        pel = [k for k in list(sub) + up_chain if cls[k] and cls[k][0] == "pelvis"]
        if pel:
            self.j["pelvis"] = max(pel, key=lambda k: (cls[k][1], -bvh.depth[k]))
        else:
            self.j["pelvis"] = hub
        self.j["head"] = head
        path = [head] + bvh.ancestors(head)
        path = list(reversed(path[:path.index(hub) + 1]))   # hub .. head
        self.spine = [k for k in path[:-1] if cls[k] and cls[k][0] == "spine"]
        self.neck = [k for k in path[:-1] if cls[k] and cls[k][0] == "neck"]
        for s in "LR":
            found = {}
            for k in sorted(sub, key=lambda k: bvh.depth[k]):
                c = cls[k]
                if c and c[0].startswith(s + "_"):
                    found.setdefault(c[0][2:], []).append(k)
            sh = found.pop("shoulder", [])
            if sh:
                if "clavicle" in found:
                    found.setdefault("upperarm", [])[0:0] = sh
                elif "upperarm" in found:
                    found["clavicle"] = sh
                else:
                    found["upperarm"] = sh
            feet = found.get("foot", [])
            if len(feet) > 1 and (not found.get("toe") or bvh.depth[found["toe"][0]] > bvh.depth[feet[1]]):
                found["toe"] = [feet[1]]   # Second Life: mAnkle (the ankle), mFoot (the ball), mToe
            for part, ks in found.items():
                self.j[s + "_" + part] = min(ks, key=lambda k: bvh.depth[k])
        missing = [s + "_" + p for s in "LR" for p in self.LIMBS if s + "_" + p not in self.j]
        if missing:
            raise ValueError("%s: skeleton '%s' lacks %s (name them with --map)" %
                             (bvh.path, J[hub]["name"], ", ".join(missing)))
        for s in "LR":
            chain = [self.j.get(s + "_clavicle")] + [self.j[s + "_" + p] for p in ("upperarm", "forearm", "hand")]
            legs = [self.j[s + "_" + p] for p in ("thigh", "calf", "foot")] + [self.j.get(s + "_toe")]
            for ch in (chain, legs):
                ks = [k for k in ch if k is not None]
                for a, b in zip(ks, ks[1:]):
                    if a not in bvh.ancestors(b):
                        raise ValueError("%s: '%s' is not above '%s' (name them with --map)" %
                                         (bvh.path, J[a]["name"], J[b]["name"]))
        rest = bvh.rest
        legs = [length(vsub(rest[self.j[s + "_calf"]], rest[self.j[s + "_thigh"]])) +
                length(vsub(rest[self.j[s + "_foot"]], rest[self.j[s + "_calf"]])) for s in "LR"]
        leg = sum(legs) / 2
        if scale:
            self.scale, self.units = scale, "given"
        else:
            self.scale, self.units = 0.85 / leg if leg else 1.0, "guessed from the legs"
            for name, s in (("cm", 0.01), ("m", 1.0), ("inches", 0.0254), ("mm", 0.001), ("CMU units", 0.056444),
                            ("dm", 0.1)):
                if 0.6 <= leg * s <= 1.15:
                    self.scale, self.units = s, name
                    break
        self.leg = leg * self.scale
        mid = vmul(vadd(rest[self.j["L_thigh"]], rest[self.j["R_thigh"]]), 0.5)
        self.up = snap_axis(vsub(rest[head], mid))
        left = vsub(rest[self.j["L_thigh"]], rest[self.j["R_thigh"]])
        left = unit(vsub(left, vmul(self.up, dot(left, self.up))))
        fwd = cross(left, self.up)
        self.rest_q = frame_quat((left, self.up, fwd), ((-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0)))
        self.rest_qi = qinv(self.rest_q)

    def name(self, k):
        return self.bvh.joints[k]["name"] if k is not None else "-"

    def rest_first(self):
        """Frame 0 is the rest pose (every joint unturned) and frame 1 is not: Second Life's files keep their
        reference pose there, not part of the motion."""
        b = self.bvh
        if b.frames < 2:
            return False
        sub = b.subtree(self.hub)
        r0, r1 = b.local(0)[0], b.local(1)[0]
        return (max(R.qangle(r0[k], ID) for k in sub) < 1.0 and
                max(R.qangle(r1[k], ID) for k in sub) > 5.0)

    def describe(self):
        b = self.bvh
        out = ["%s%s: %d joints, %d frames at %.1f fps (%.2f s), units %s (x%g: legs %.2f m), up %s" %
               (os.path.basename(b.path), self.label, len(b.subtree(self.hub)), b.frames, 1.0 / b.frame_time,
                b.duration, self.units, self.scale, self.leg, axis_name(self.up))]
        out.append("  pelvis %s; spine %s; neck %s; head %s" % (
            self.name(self.j["pelvis"]), ", ".join(self.name(k) for k in self.spine) or "-",
            ", ".join(self.name(k) for k in self.neck) or "-", self.name(self.j["head"])))
        for s in "LR":
            out.append("  %s: %s" % (s, ", ".join("%s %s" % (p, self.name(self.j.get(s + "_" + p))) for p in
                                                 ("clavicle", "upperarm", "forearm", "hand", "thigh", "calf",
                                                  "foot", "toe"))))
        if self.rest_first():
            out.append("  frame 0 is the rest pose (Second Life's reference frame?): start at frame 1 (start %.4f s)"
                       % b.frame_time)
        return "\n".join(out)


def characters(bvh, overrides=None, scale=None):
    """The skeletons of a BVH file: one per head joint, each from the nearest joint above its head that has both
    thighs below it."""
    cls = [classify(jt["name"], overrides) for jt in bvh.joints]
    heads = [k for k, c in enumerate(cls) if c and c[0] == "head"]
    heads = [h for h in heads if not any(a in heads for a in bvh.ancestors(h))]
    out = []
    for h in heads:
        hub = None
        for a in bvh.ancestors(h):
            below = [cls[k][0] for k in bvh.subtree(a) if cls[k]]
            if "L_thigh" in below and "R_thigh" in below:
                hub = a
                break
        if hub is None:
            continue
        out.append(Character(bvh, h, hub, cls, scale, "" if len(heads) == 1 else "#%d" % (len(out) + 1)))
    if not out:
        known = ["%s (%s)" % (jt["name"], cls[k][0]) for k, jt in enumerate(bvh.joints) if cls[k]]
        unknown = [jt["name"] for k, jt in enumerate(bvh.joints) if not cls[k]]
        found = {c[0] for c in cls if c}
        need = [c for c in ("head", "L_thigh", "R_thigh") if c not in found]
        raise ValueError("%s: no humanoid skeleton found (a head joint with a left and a right thigh near it)%s\n"
                         "  recognised: %s\n  not recognised: %s\n  name joints with --map (classes: %s)" %
                         (bvh.path, "; no " + ", ".join(need) if need else "", ", ".join(known) or "-",
                          ", ".join(unknown) or "-", ", ".join(sorted(CLASSES))))
    return out


_files = {}


def load(spec, overrides=None, scale=None):
    """'file.bvh' (its first skeleton) or 'file.bvh#N' (its Nth) -> Character."""
    path, _, n = spec.partition("#")
    key = (os.path.abspath(path), json.dumps(overrides, sort_keys=True), scale)
    if key not in _files:
        _files[key] = characters(Bvh(path), overrides, scale)
    chars = _files[key]
    i = int(n) - 1 if n else 0
    if not 0 <= i < len(chars):
        raise ValueError("%s: has %d skeleton(s)" % (path, len(chars)))
    return chars[i]


# ---- onto VI
class ViRig:
    """A VI skeleton's rest pose turned to face +y (`rot`, `pos`: world, per bone)."""

    def __init__(self, path):
        self.path = path
        self.I = R.read_vi_skeleton(path)
        self.index = {b["name"]: i for i, b in enumerate(self.I)}
        wr, wp = R.world_pose(self.I, {})
        self.rot = [qnorm(qmul(TURN, q)) for q in wr]
        self.pos = [qrot(TURN, p) for p in wp]
        pts = [self.pos[self.index["SKEL_Spine%d" % k]] for k in range(7)]
        arc = [0.0]
        for a, b in zip(pts, pts[1:]):
            arc.append(arc[-1] + length(vsub(b, a)))
        self.spine_frac = [x / arc[-1] for x in arc]   # where VI's Spine0..6 sit along its spine (0..1)
        pel = self.index["SKEL_Pelvis"]
        self.hip_off = vmul(vadd(self.I[self.index["SKEL_L_Thigh"]]["translation"],
                                 self.I[self.index["SKEL_R_Thigh"]]["translation"]), 0.5)
        self.pelvis = pel


def _interp_rules(chain, count):
    """VI's `count` bones spread over a BVH joint chain: (joint a, joint b, t) each, t from a toward b."""
    out = []
    for k in range(count):
        x = k * (len(chain) - 1) / float(count - 1)
        a = int(math.floor(x))
        out.append((chain[a], chain[min(len(chain) - 1, a + 1)], x - a))
    return out


def _along(line, frac):
    """The point `frac` (0..1) of the way along a polyline, by length."""
    arc = [0.0]
    for a, b in zip(line, line[1:]):
        arc.append(arc[-1] + length(vsub(b, a)))
    want = frac * arc[-1]
    for k in range(len(line) - 1):
        if arc[k + 1] >= want or k == len(line) - 2:
            seg = arc[k + 1] - arc[k]
            u = (want - arc[k]) / seg if seg > 1e-9 else 0.0
            return vadd(line[k], vmul(vsub(line[k + 1], line[k]), u))
    return line[0]


def _rules(ch, rig):
    """Per VI bone: how its world rotation follows the BVH."""
    b, I, ix, j = ch.bvh, rig.I, rig.index, ch.j
    rules = [None] * len(I)

    def rest_dir_bvh(a, c):
        return qrot(ch.rest_q, vsub(b.rest[c], b.rest[a]))

    def limb(vi_name, vi_child, a, c):
        i = ix[vi_name]
        d_vi = vsub(rig.pos[ix[vi_child]], rig.pos[i])
        d_b = rest_dir_bvh(a, c)
        src = b.joints[c]["parent"] if a in b.ancestors(c) else a
        rules[i] = ("limb", a, c, src, R._rotation_between(d_vi, d_b), d_b)
        return rules[i][4]

    rules[ix["SKEL_ROOT"]] = ("root",)
    for n in ("SKEL_Pelvis", "SKEL_Spine_Root"):
        if n in ix:
            rules[ix[n]] = ("delta", j["pelvis"])
    spine = ch.spine or [j["pelvis"], (ch.neck or [j["head"]])[0]]
    sp = _interp_rules(spine, 7)
    for k in range(7):
        n = "SKEL_Spine%d" % k
        if n in ix:
            rules[ix[n]] = ("interp",) + sp[k]
    neck = (ch.neck or [spine[-1]]) + [j["head"]]
    for k in range(3):
        n = "SKEL_Neck%d" % k
        if n in ix:
            x = k * (len(neck) - 1) / 3.0
            a = int(math.floor(x))
            rules[ix[n]] = ("interp", neck[a], neck[min(len(neck) - 1, a + 1)], x - a)
    rules[ix["SKEL_Head"]] = ("delta", j["head"])
    for s in "LR":
        p = "SKEL_%s_" % s
        if j.get(s + "_clavicle") is not None:
            limb(p + "Clavicle", p + "UpperArm", j[s + "_clavicle"], j[s + "_upperarm"])
        else:
            rules[ix[p + "Clavicle"]] = ("delta", b.joints[j[s + "_upperarm"]]["parent"])
        limb(p + "UpperArm", p + "Forearm", j[s + "_upperarm"], j[s + "_forearm"])
        c_fore = limb(p + "Forearm", p + "Hand", j[s + "_forearm"], j[s + "_hand"])
        rules[ix[p + "Hand"]] = ("hand", j[s + "_hand"], c_fore)
        limb(p + "Thigh", p + "Calf", j[s + "_thigh"], j[s + "_calf"])
        limb(p + "Calf", p + "Foot", j[s + "_calf"], j[s + "_foot"])
        rules[ix[p + "Foot"]] = ("delta", j[s + "_foot"])
        if j.get(s + "_toe") is not None and p + "Toe0" in ix:
            rules[ix[p + "Toe0"]] = ("delta", j[s + "_toe"])
    return rules


def _foot_points(ch, wr, wp):
    """The BVH's toe joints and their ends this frame (none without toes: lowest_foot then uses the ankles)."""
    pts = []
    for s in "LR":
        toe = ch.j.get(s + "_toe")
        if toe is not None:
            pts.append(wp[toe])
            end = ch.bvh.joints[toe]["end"]
            if end:
                pts.append(vadd(wp[toe], qrot(wr[toe], end)))
    return pts


class Placed:
    """A character's motion in the pair's frame: P(j) = turn * (scale * BVH position) + shift; a joint's rotation
    since its rest pose (rest pose turned upright facing +y) is turn * world * rest_q^-1."""

    def __init__(self, ch, times):
        self.ch = ch
        self.world = [ch.bvh.fk(*ch.bvh.sample(t)) for t in times]
        self.turn, self.shift = ID, (0.0, 0.0, 0.0)

    def P(self, f, k):
        return vadd(qrot(self.turn, vmul(self.world[f][1][k], self.ch.scale)), self.shift)

    def delta(self, f, k):
        return qnorm(qmul(self.turn, qmul(self.world[f][0][k], self.ch.rest_qi)))

    def hips_mid(self, f):
        return vmul(vadd(self.P(f, self.ch.j["L_thigh"]), self.P(f, self.ch.j["R_thigh"])), 0.5)

    def heading(self, f):
        """Where the ped faces (radians about z, 0 = +y): across its hip joints, or (lying on its side) its
        pelvis's forward."""
        left = vsub(self.P(f, self.ch.j["L_thigh"]), self.P(f, self.ch.j["R_thigh"]))
        if math.hypot(left[0], left[1]) >= 0.3 * length(left):
            return heading_of((left[1], -left[0], 0.0))
        return heading_of(qrot(self.delta(f, self.ch.j["pelvis"]), (0.0, 1.0, 0.0)))

    def lowest_foot(self):
        lo = None
        for f, (wr, wp) in enumerate(self.world):
            pts = _foot_points(self.ch, wr, wp)
            if pts:
                z = min(vadd(qrot(self.turn, vmul(p, self.ch.scale)), self.shift)[2] for p in pts)
            else:
                z = min(self.P(f, self.ch.j[s + "_foot"])[2] for s in "LR") - ANKLE_HEIGHT
            lo = z if lo is None else min(lo, z)
        return lo


def _pose(pl, rig, duration):
    ch, I, ix = pl.ch, rig.I, rig.index
    rules = _rules(ch, rig)
    g = yaw_quat(pl.heading(0))
    m0 = pl.hips_mid(0)
    mover = (m0[0], m0[1], 0.0)
    root, pel = ix["SKEL_ROOT"], rig.pelvis
    frames = []
    for f in range(len(pl.world)):
        D = {}

        def delta(k):
            if k not in D:
                D[k] = pl.delta(f, k)
            return D[k]

        iw = [None] * len(I)
        for i, bone in enumerate(I):
            r, p = rules[i], bone["parent"]
            if r is None:
                iw[i] = qnorm(qmul(g, bone["rotation"])) if p is None else qnorm(qmul(iw[p], bone["rotation"]))
            elif r[0] == "root":
                iw[i] = g
            elif r[0] == "delta":
                iw[i] = qnorm(qmul(delta(r[1]), rig.rot[i]))
            elif r[0] == "interp":
                q = delta(r[1]) if r[3] == 0.0 or r[1] == r[2] else qslerp(delta(r[1]), delta(r[2]), r[3])
                iw[i] = qnorm(qmul(q, rig.rot[i]))
            elif r[0] == "hand":
                iw[i] = qnorm(qmul(delta(r[1]), qmul(r[2], rig.rot[i])))
            else:   # limb: along the BVH's bone, turned (twist) as the joint below it is
                _l, a, c, src, corr, d_rest = r
                q = qmul(delta(src), corr)
                actual = vsub(pl.P(f, c), pl.P(f, a))
                fix = R._rotation_between(qrot(delta(src), d_rest), actual)
                iw[i] = qnorm(qmul(fix, qmul(q, rig.rot[i])))
        hips = pl.hips_mid(f)
        pel_pt = vsub(hips, qrot(iw[pel], rig.hip_off))
        roots = {}
        for i, bone in enumerate(I):
            if bone["parent"] is None:
                roots[i] = vadd(mover, qrot(g, bone["translation"]))
        roots[root] = vsub(pel_pt, qrot(iw[root], I[pel]["translation"]))
        j = ch.j
        v_pos = {"SKEL_Pelvis": pel_pt, "SKEL_Head": pl.P(f, j["head"])}
        for s in "LR":
            for vname, part in (("Thigh", "thigh"), ("Calf", "calf"), ("Foot", "foot"), ("Toe0", "toe"),
                                ("Clavicle", "clavicle"), ("UpperArm", "upperarm"), ("Forearm", "forearm"),
                                ("Hand", "hand")):
                if j.get(s + "_" + part) is not None:
                    v_pos["SKEL_%s_%s" % (s, vname)] = pl.P(f, j[s + "_" + part])
        # the spine's points where VI's Spine0/2/4/6 are along it (GTA V's Spine0..3 sit there), from its first
        # joint to the neck's base
        line = [pl.P(f, k) for k in (ch.spine or [j["pelvis"]])] + [pl.P(f, (ch.neck or [j["head"]])[0])]
        for n in range(4):
            v_pos["SKEL_Spine%d" % n] = _along(line, rig.spine_frac[2 * n])
        v_pos["SKEL_Neck_1"] = line[-1]
        frames.append({"rot": iw, "roots": roots, "v_pos": v_pos, "v_rot": {"SKEL_ROOT": g}})
    pose = R.Pose(I, duration, frames)
    pose.source = "%s%s" % (os.path.basename(ch.bvh.path), ch.label)
    return pose


UP_AXES = {"x": (1.0, 0.0, 0.0), "y": (0.0, 1.0, 0.0), "z": (0.0, 0.0, 1.0),
           "-x": (-1.0, 0.0, 0.0), "-y": (0.0, -1.0, 0.0), "-z": (0.0, 0.0, -1.0)}


def place(chars, start=0.0, end=None, ground="zero", b_offset=None, b_turn=0.0, fps=FPS, log=print, up=None):
    """Skeletons of one scene (the first is a) -> ([Placed], duration) sampled at fps over [start, end] seconds:
    the world's up (`up`, an UP_AXES key; default the first skeleton's rest pose's) onto +z, a's start heading onto
    +y, a's hip joints' middle over the origin, the ground at z = -1 (see pair_poses)."""
    ca = chars[0]
    for c in chars:
        log(c.describe())
    for c in chars[1:]:
        if c.up != ca.up:
            log("warning: the skeletons' rest poses stand on different axes (%s, %s): files from different exports?"
                % (axis_name(ca.up), axis_name(c.up)))
        if abs(c.scale - ca.scale) > 1e-9:
            log("warning: different units (%s, %s)" % (ca.units, c.units))
    dur = min(c.bvh.duration for c in chars)
    end = dur if end is None else min(end, dur)
    if end - start < 1.0 / fps:
        raise ValueError("nothing between %.3f and %.3f s (the clip is %.3f s)" % (start, end, dur))
    n = int(round((end - start) * fps)) + 1
    times = [start + k * (end - start) / (n - 1) for k in range(n)]
    placed = [Placed(c, times) for c in chars]
    pa = placed[0]
    world_up = UP_AXES[up] if up else ca.up
    up_q = R._rotation_between(world_up, (0.0, 0.0, 1.0))
    pa.turn = up_q
    turn = qnorm(qmul(yaw_quat(-pa.heading(0)), up_q))
    pa.turn = turn
    mid = pa.hips_mid(0)
    for p in placed:
        p.turn, p.shift = turn, (-mid[0], -mid[1], -1.0)
    if len(placed) > 1:
        pb = placed[1]
        if b_turn:
            y = yaw_quat(math.radians(b_turn))
            pb.turn, pb.shift = qnorm(qmul(y, pb.turn)), qrot(y, pb.shift)
        if b_offset:
            pb.shift = vadd(pb.shift, tuple(b_offset))
    lo = min(p.lowest_foot() for p in placed)
    if ground == "auto":
        for p in placed:
            p.shift = vadd(p.shift, (0.0, 0.0, -1.0 - lo))
        log("ground: at the lowest foot over the clip, %.3f m %s the BVH's floor" %
            (abs(lo + 1.0), "above" if lo > -1 else "below"))
    elif ground not in ("zero", None):
        for p in placed:
            p.shift = vadd(p.shift, (0.0, 0.0, -float(ground)))
    elif not -1.05 <= lo <= -0.85:
        log("warning: the lowest foot over the clip is %.2f m from the BVH's floor (expected near 0): if its floor "
            "is not at 0, use ground auto" % (lo + 1.0))
    lying = [p for p in placed if dot(unit(vsub(p.P(0, p.ch.j["head"]), p.hips_mid(0))), (0.0, 0.0, 1.0)) < 0.5]
    if len(lying) == len(placed):
        log("note: %s at the start (head less than 60 degrees above the hips, up %s): if %s stand, the world's up "
            "is another axis (up x / y / z / -x / -y / -z)" % ("every ped lies" if len(placed) > 1 else "it lies",
                                                                 axis_name(world_up),
                                                                 "they should" if len(placed) > 1 else "it should"))
    if len(placed) > 1:
        a0, b0 = placed[0].hips_mid(0), placed[1].hips_mid(0)
        turn_b = math.degrees(placed[1].heading(0) - placed[0].heading(0))
        log("b at the start: hips %.2f m from a's (x %+.2f, y %+.2f, z %+.2f; a faces +y), facing %+.0f degrees "
            "from a's way" % (length(vsub(b0, a0)), b0[0] - a0[0], b0[1] - a0[1], b0[2] - a0[2],
                              (turn_b + 180) % 360 - 180))
    return placed, end - start


def pair_poses(spec_a, spec_b, vi_a, vi_b, start=0.0, end=None, ground="zero", scale=None, b_offset=None,
               b_turn=0.0, overrides=None, fps=FPS, log=print, up=None):
    """Two BVH skeletons of one scene ('file.bvh' or 'file.bvh#N') -> (Pose a, Pose b) in the pair's frame (spec_b
    None: a alone, (pose, None)). ground: 'zero' (the BVH's floor is at 0 on its up axis), 'auto' (the lowest foot
    of either ped over the clip is on the ground) or a number (the floor's height in metres, BVH units scaled).
    b_offset (x, y, z metres) and b_turn (degrees about z, about a's start place) move b in the pair's frame (for
    files not in one world). up: the world's up axis (x, y, z, -x, -y, -z) when it is not the rest pose's."""
    chars = [load(spec_a, overrides, scale)] + ([load(spec_b, overrides, scale)] if spec_b else [])
    placed, duration = place(chars, start, end, ground, b_offset, b_turn, fps, log, up)
    rigs, poses = {}, []
    for p, vi in zip(placed, (vi_a, vi_b)):
        if vi not in rigs:
            rigs[vi] = ViRig(vi)
        poses.append(_pose(p, rigs[vi], duration))
    return poses[0], (poses[1] if spec_b else None)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="+", help="file.bvh or file.bvh#N (two: a pair, a first)")
    ap.add_argument("--map", help="JSON {joint name: class} for names not recognised")
    ap.add_argument("--scale", type=float, help="metres per BVH unit (default: guessed from the legs)")
    ap.add_argument("--ground", default="zero", help="zero (default), auto, or the floor's height in metres")
    ap.add_argument("--up", choices=sorted(UP_AXES), help="the world's up axis (default: the rest pose's)")
    ap.add_argument("--start", type=float, default=0.0, help="seconds into the files")
    a = ap.parse_args()
    ov = None
    if a.map:
        ov = json.load(open(a.map, encoding="utf-8"))
        bad = sorted(set(ov.values()) - CLASSES)
        if bad:
            print("--map: unknown classes %s (known: %s)" % (", ".join(bad), ", ".join(sorted(CLASSES))))
            return 2
    specs = list(a.files)
    try:
        if len(specs) == 1:
            path = specs[0].partition("#")[0]
            if "#" not in specs[0] and len(characters(Bvh(path), ov, a.scale)) > 1:
                specs = [path + "#1", path + "#2"]
        chars = [load(s, ov, a.scale) for s in specs[:2]]
        place(chars, start=a.start, ground=a.ground, up=a.up)
    except (ValueError, OSError) as e:
        print(e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
