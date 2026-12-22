"""The shared base of the built positions: the rig, the pose builder, the contact and gaze helpers, the Scene base class and the
constants more than one position uses. A position goes in its own file (see __init__.py); pose_builder.py re-exports all of it."""
import bvh_retarget as B
import gtav_retarget as R
import math
from bvh_retarget import cross, dot, frame_quat, length, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qnorm, qrot, qslerp


FPS = R.FPS
ID = (0.0, 0.0, 0.0, 1.0)
X, Y, Z = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)
REST_AXES = ((-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), (0.0, 1.0, 0.0))   # a ped at rest: left -x, up +z, facing +y


# ---- turns
def turn(axis, degrees):
    a = unit(axis)
    h = math.radians(degrees) / 2
    s = math.sin(h)
    return (a[0] * s, a[1] * s, a[2] * s, math.cos(h))


def orient(fwd, up):
    """The turn taking a ped's rest pose (facing +y, up +z) to face `fwd` with its up `up` (fwd is made square to
    up). Its left is then up x fwd."""
    up = unit(up)
    fwd = unit(vsub(fwd, vmul(up, dot(fwd, up))))
    return frame_quat(REST_AXES, (cross(up, fwd), up, fwd))


def square(primary, secondary):
    """(primary, secondary made square to it), both unit."""
    p = unit(primary)
    return p, unit(vsub(secondary, vmul(p, dot(secondary, p))))


# ---- a VI skeleton to pose
class Rig(B.ViRig):
    """A VI skeleton's rest pose facing +y, with each limb's rest bend (its hinge) and the rest frames of hands and
    feet, at the character's size in the game: `scale` times the skeleton file's (I_file keeps the file's own, which
    the patches carry; the game scales them itself)."""

    def __init__(self, path, scale=1.0):
        super().__init__(path)
        self.scale = scale
        self.I_file = [dict(b) for b in self.I]
        for b in self.I:
            b["translation"] = tuple(x * scale for x in b["translation"])
        self.pos = [vmul(p, scale) for p in self.pos]
        self.hip_off = vmul(self.hip_off, scale)
        ix = self.index
        self.chains = {}
        for s in "LR":
            self.chains["leg" + s] = tuple(ix["SKEL_%s_%s" % (s, n)] for n in ("Thigh", "Calf", "Foot"))
            self.chains["arm" + s] = tuple(ix["SKEL_%s_%s" % (s, n)] for n in ("UpperArm", "Forearm", "Hand"))
        self.hinge = {}
        for chain in self.chains.values():
            a, b, c = chain
            pa, pb, pc = self.pos[a], self.pos[b], self.pos[c]
            line = unit(vsub(pc, pa))
            off = vsub(pb, pa)
            k0 = unit(vsub(off, vmul(line, dot(off, line))))   # the way the knee / elbow points at rest
            self.hinge[chain] = (unit(cross(line, k0)), unit(vsub(pb, pa)), unit(vsub(pc, pb)))
        self.length = {i: length(self.I[i]["translation"]) for i in range(len(self.I))}
        self.hand_rest, self.foot_rest, self.toe_rest = {}, {}, {}
        for s in "LR":
            h = ix["SKEL_%s_Hand" % s]
            f0 = vsub(self.pos[ix["SKEL_%s_Finger21" % s]], self.pos[h])
            curl = vsub(self.pos[ix["SKEL_%s_Finger23" % s]], self.pos[ix["SKEL_%s_Finger21" % s]])
            self.hand_rest[s] = square(f0, curl)   # fingers, palm (the fingers curl toward it)
            toe = vsub(self.pos[ix["SKEL_%s_Toe0" % s]], self.pos[ix["SKEL_%s_Foot" % s]])
            self.foot_rest[s] = square((toe[0], toe[1], 0.0), Z)   # toes (level), top of the foot
            tips = vmul(vadd(self.pos[ix["SKEL_%s_Toe10" % s]], self.pos[ix["SKEL_%s_Toe20" % s]]), 0.5)
            t = vsub(tips, self.pos[ix["SKEL_%s_Toe0" % s]])
            self.toe_rest[s] = square((t[0], t[1], 0.0), Z)

    def hand_turn(self, s, fingers, palm):
        f0, n0 = self.hand_rest[s]
        f, n = square(fingers, palm)
        return frame_quat((f0, n0, cross(f0, n0)), (f, n, cross(f, n)))

    def foot_turn(self, s, toes, top, rest=None):
        f0, u0 = (rest or self.foot_rest)[s]
        f, u = square(toes, top)
        return frame_quat((f0, u0, cross(f0, u0)), (f, u, cross(f, u)))


def _fk(rig, ex, hips, heading):
    """World rotations (explicit `ex`, the rest local under the parent elsewhere), the parentless bones' places and
    every bone's position, with the hip joints' middle at `hips`."""
    I = rig.I
    iw = [None] * len(I)
    for i, b in enumerate(I):
        p = b["parent"]
        if i in ex:
            iw[i] = ex[i]
        elif p is None:
            iw[i] = qnorm(qmul(heading, b["rotation"]))
        else:
            iw[i] = qnorm(qmul(iw[p], b["rotation"]))
    pel = rig.pelvis
    root = rig.index["SKEL_ROOT"]
    pel_pt = vsub(hips, qrot(iw[pel], rig.hip_off))
    roots = {i: qrot(heading, b["translation"]) for i, b in enumerate(I) if b["parent"] is None}
    roots[root] = vsub(pel_pt, qrot(iw[root], I[pel]["translation"]))
    pos = [None] * len(I)
    for i, b in enumerate(I):
        p = b["parent"]
        pos[i] = roots[i] if p is None else vadd(pos[p], qrot(iw[p], b["translation"]))
    return iw, roots, pos


def _limb(rig, ex, pos, chain, target, pole=None, mid=None):
    """Bends a limb: upper bone from its joint toward the mid joint (`mid`, or where the two-bone solution toward
    `target` puts it with the bend toward `pole`), lower bone toward the target; the hinge is the bend plane's
    normal, each bone turned about its own axis as at rest."""
    a, b, c = chain
    pa = pos[a]
    l1, l2 = rig.length[b], rig.length[c]
    to = vsub(target, pa)
    u = unit(to)
    if mid is None:
        dist = max(abs(l1 - l2) + 1e-4, min(l1 + l2 - 1e-4, length(to)))
        k = unit(vsub(pole, vmul(u, dot(pole, u))))
        cos_a = max(-1.0, min(1.0, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)))
        sin_a = math.sqrt(1.0 - cos_a * cos_a)
        mid = vadd(pa, vmul(vadd(vmul(u, cos_a), vmul(k, sin_a)), l1))
        end = vadd(pa, vmul(u, dist))
    else:
        mid = vadd(pa, vmul(unit(vsub(mid, pa)), l1))
        end = vadd(mid, vmul(unit(vsub(target, mid)), l2))
        u = unit(vsub(end, pa))
        off = vsub(mid, pa)
        k = vsub(off, vmul(u, dot(off, u)))
        if length(k) < 1e-6:
            k = vsub(pole, vmul(u, dot(pole, u)))
        k = unit(k)
    h = unit(cross(u, k))
    h0, d10, d20 = rig.hinge[chain]
    d1, d2 = unit(vsub(mid, pa)), unit(vsub(end, mid))
    ex[a] = qnorm(qmul(frame_quat((d10, cross(h0, d10), h0), (d1, cross(h, d1), h)), rig.rot[a]))
    ex[b] = qnorm(qmul(frame_quat((d20, cross(h0, d20), h0), (d2, cross(h, d2), h)), rig.rot[b]))


def elbow_at(rig, s, shoulder, target, pole):
    """Where _limb puts arm s's elbow reaching from `shoulder` toward `target`, bent toward `pole`."""
    _a, b, c = rig.chains["arm" + s]
    l1, l2 = rig.length[b], rig.length[c]
    to = vsub(target, shoulder)
    u = unit(to)
    dist = max(abs(l1 - l2) + 1e-4, min(l1 + l2 - 1e-4, length(to)))
    k = unit(vsub(pole, vmul(u, dot(pole, u))))
    cos_a = max(-1.0, min(1.0, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)))
    return vadd(shoulder, vmul(vadd(vmul(u, cos_a), vmul(k, math.sqrt(1.0 - cos_a * cos_a))), l1))


def build(rig, spec):
    """One pose -> (world rotations, roots, positions). spec: hips (point), pelvis, chest, head (turns of the rest
    pose), heading (the root's turn; default none), shoulders ((forward, down) degrees of both collarbones),
    legs / arms: {side: {target, pole, mid (a knee or elbow to go through), foot (toes, top) and toe (the toes'
    own (way, top)) / hand (fingers, palm)}}."""
    ix = rig.index
    heading = spec.get("heading", ID)
    dp, dc, dh = spec["pelvis"], spec["chest"], spec["head"]
    ex = {ix["SKEL_ROOT"]: heading}
    for n in ("SKEL_Pelvis", "SKEL_Spine_Root"):
        ex[ix[n]] = qnorm(qmul(dp, rig.rot[ix[n]]))
    for k in range(7):
        i = ix["SKEL_Spine%d" % k]
        ex[i] = qnorm(qmul(qslerp(dp, dc, rig.spine_frac[k]), rig.rot[i]))
    for k in range(3):
        i = ix["SKEL_Neck%d" % k]
        ex[i] = qnorm(qmul(qslerp(dc, dh, k / 3.0), rig.rot[i]))
    ex[ix["SKEL_Head"]] = qnorm(qmul(dh, rig.rot[ix["SKEL_Head"]]))
    fwd_deg, down_deg = spec.get("shoulders", (0.0, 0.0))
    up_w, fwd_w = qrot(dc, Z), qrot(dc, Y)
    for s, sign in (("L", -1.0), ("R", 1.0)):
        # forward: the collarbone's outer end turned about the body's up toward its front; down: about its front
        i = ix["SKEL_%s_Clavicle" % s]
        extra = qmul(turn(up_w, sign * fwd_deg), turn(fwd_w, sign * down_deg))
        ex[i] = qnorm(qmul(qmul(extra, dc), rig.rot[i]))
    _iw, _roots, pos = _fk(rig, ex, spec["hips"], heading)
    for kind, end_name in (("leg", "Foot"), ("arm", "Hand")):
        for s, limb in spec.get(kind + "s", {}).items():
            chain = rig.chains[kind + s]
            _limb(rig, ex, pos, chain, limb["target"], limb.get("pole"), limb.get("mid"))
            end = ix["SKEL_%s_%s" % (s, end_name)]
            if "foot" in limb:
                ex[end] = qnorm(qmul(rig.foot_turn(s, *limb["foot"]), rig.rot[end]))
            if "toe" in limb:
                toe = ix["SKEL_%s_Toe0" % s]
                ex[toe] = qnorm(qmul(rig.foot_turn(s, *limb["toe"], rest=rig.toe_rest), rig.rot[toe]))
            elif "hand" in limb:
                ex[end] = qnorm(qmul(rig.hand_turn(s, *limb["hand"]), rig.rot[end]))
                _fingers(rig, ex, s, limb.get("grip", GRIP), limb.get("close", CLOSE))
    return _fk(rig, ex, spec["hips"], heading)


# The rest pose's hand reads as open and spread in the game (its fingers bent 15-35 degrees at each joint, fanned
# out): a posed hand's fingers curl GRIP degrees more at the knuckles unless its spec says (`grip`: about 0 for a palm
# flat on a surface, 30-45 holding a thigh or a hip), and close CLOSE of their fan toward the middle finger.
GRIP = 20.0
CLOSE = 0.4
FLAT = 4.0     # a palm on a surface: the fingers relaxed on it


def _fingers(rig, ex, s, grip, close):
    """Curls a posed hand's fingers toward the palm (grip degrees at the knuckles, 1.2 times that more at the middle
    joints, 0.7 times at the last; the thumb half as much across the palm) and closes `close` of their spread."""
    ix, pos = rig.index, rig.pos
    h = ix["SKEL_%s_Hand" % s]
    hand = qmul(ex[h], R.qinv(rig.rot[h]))      # the hand's turn from its rest pose
    _f0, n0 = rig.hand_rest[s]                   # the palm's way at rest (the fingers curl toward it)

    def flat(a, b):   # a finger's first phalanx, in the palm's plane
        d = vsub(pos[ix["SKEL_%s_Finger%s" % (s, b)]], pos[ix["SKEL_%s_Finger%s" % (s, a)]])
        return unit(vsub(d, vmul(n0, dot(d, n0))))
    mid = flat("21", "22")
    for f in range(5):
        if f == 0:
            joints, share, fan = ("01", "02"), (0.5, 0.4), ID
        else:
            joints, share = ("%d1" % f, "%d2" % f, "%d3" % f), (1.0, 1.2, 0.7)
            d = flat(joints[0], joints[1])
            fan = turn(n0, close * math.degrees(math.atan2(dot(cross(d, mid), n0), dot(d, mid))))
        a, b = (pos[ix["SKEL_%s_Finger%s" % (s, j)]] for j in joints[:2])
        axis = unit(cross(vsub(b, a), n0))       # turning about it takes the finger toward the palm
        c = 0.0
        for j, k in zip(joints, share):
            c += k * grip
            i = ix["SKEL_%s_Finger%s" % (s, j)]
            ex[i] = qnorm(qmul(qmul(qmul(hand, fan), turn(axis, c)), rig.rot[i]))


V_NAMES = [("SKEL_Pelvis", "SKEL_Pelvis"), ("SKEL_Head", "SKEL_Head"), ("SKEL_Spine2", "SKEL_Spine4"),
           ("SKEL_Spine3", "SKEL_Spine6"), ("SKEL_Neck_1", "SKEL_Neck0")] + [
    ("SKEL_%s_%s" % (s, n), "SKEL_%s_%s" % (s, n)) for s in "LR"
    for n in ("Thigh", "Calf", "Foot", "Toe0", "Clavicle", "UpperArm", "Forearm", "Hand")]


def to_clip(rig, fr):
    """A frame built at the character's game size, in the pair's frame (ground at z = -1 under the player), as the
    clip must carry it. The game scales each character's whole clip (the root's place and every bone) by the
    character's scale, about the ped's own place, which stands that scale above the ground (measured 2026-12-10 with
    pairbones: Jason 1.0272, Lucia 0.9418, residual 1 mm): so the clip's roots are (p + up) / scale - up. Rotations
    do not change."""
    s = rig.scale
    roots = {i: (r[0] / s, r[1] / s, (r[2] + 1.0) / s - 1.0) for i, r in fr["roots"].items()}
    return dict(fr, roots=roots)


def frame_of(rig, built, heading=ID):
    """A built pose as a Pose frame; `v_pos` (GTA V's names, used by gtav_pair's reports and beats) holds the built
    joints themselves."""
    iw, roots, pos = built
    return {"rot": iw, "roots": roots, "v_pos": {v: pos[rig.index[i]] for v, i in V_NAMES},
            "v_rot": {"SKEL_ROOT": heading}}


# ---- scenes
# Contact points, from the hip joints' middle in the rest pose (facing +y, up +z), metres. Estimates: the skeletons
# carry no genital bones (his are the genitals drawable's own chain, which the game's physics moves).
MALE_BASE = (0.0, 0.10, -0.03)      # the shaft's base: in front of the pubic bone
FEMALE_VULVA = (0.0, 0.04, -0.09)   # between the legs, under the pubic bone
MONS = (0.0, 0.125, -0.035)         # the front of her pelvis over the pubic bone, a palm's half thickness out
# The same two places as the game has them (Order 46, 2026-12-15, read in the game on Jason and Lucia): (m below the
# pelvis bone along its rest up, pelvis -> spine2; m to its front), riding the pelvis bone. His chain hangs CHAIN m and
# reaches CHAIN_REACH; a scene puts her opening WINDOW m from its base (deepest .. top of the stroke).
GAME_BASE = (0.151, 0.091)          # mh_c_penisbase (the builder's MALE_BASE is 14.1 / 10.3)
GAME_OPENING = (0.14, 0.04)         # her opening (the builder's FEMALE_VULVA is 14.6 / 5.0)
CHAIN, CHAIN_REACH, WINDOW = 0.106, 0.17, (0.06, 0.14)


def contact(spec, offset):
    """A contact point of a built spec: the hips' middle plus the pelvis's turn of `offset`."""
    return vadd(spec["hips"], qrot(spec["pelvis"], offset))


def mouth(rig, built):
    """The mouth of a built pose: between the lower front teeth (the skeleton's FB_Teeth bones), a centimetre out
    for the lips."""
    iw, _roots, pos = built
    hi = rig.index["SKEL_Head"]
    front = qrot(qmul(iw[hi], R.qinv(rig.rot[hi])), Y)
    m = vmul(vadd(pos[rig.index["FB_Teeth_L_Incisor00_Bot"]], pos[rig.index["FB_Teeth_R_Incisor00_Bot"]]), 0.5)
    return vadd(m, vmul(front, 0.012))


def eyes(rig, built):
    """Between the eyes of a built pose, estimated (the body skeleton has no eye bones): 6.5 cm up the face from
    the mouth."""
    iw, _roots, _pos = built
    hi = rig.index["SKEL_Head"]
    return vadd(mouth(rig, built), vmul(qrot(qmul(iw[hi], R.qinv(rig.rot[hi])), Z), 0.065))


def look_point(kind, rig, built, spec, female):
    """What a head looks at on the other body: its face, its pelvis (where they join), its bottom or its chest."""
    if kind == "face":
        return eyes(rig, built)
    if kind == "pelvis":
        return contact(spec, FEMALE_VULVA if female else MALE_BASE)
    if kind == "bottom":
        return contact(spec, (0.0, -0.10, 0.02))
    iw, _roots, pos = built
    sp = rig.index["SKEL_Spine3"]
    return vadd(pos[sp], vmul(qrot(qmul(iw[sp], R.qinv(rig.rot[sp])), Y), 0.12))


def gaze_turn(rig, built, target, share, most):
    """The turn taking a built head `share` of the way (at most `most` degrees) toward looking at `target`."""
    iw, _roots, _pos = built
    hi = rig.index["SKEL_Head"]
    front = qrot(qmul(iw[hi], R.qinv(rig.rot[hi])), Y)
    d = unit(vsub(target, eyes(rig, built)))
    axis = cross(front, d)
    if length(axis) < 1e-9:
        return ID
    return turn(axis, min(most, share * math.degrees(math.atan2(length(axis), dot(front, d)))))


# His shaft for the oral scenes: held up over its base (the game's physics owns the real one, so a mouth meets a
# line where it would be). VULVA_OUT: the way her vulva faces, in her pelvis's rest frame (down, a little forward).
VULVA_OUT = (0.0, 0.31, -0.95)


def bisect(f, lo, hi, want, steps=32):
    """x in [lo, hi] where the monotonic f(x) = want (the nearer end if it never does)."""
    up = f(hi) > f(lo)
    for _ in range(steps):
        mid = (lo + hi) / 2
        if (f(mid) < want) == up:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


# The stages round a scene's loop (each its own clip in the template dictionary; the core plays them in order):
#   enter  (a_to_am, 2.53 s): all the way out and still for ENTER_WAIT of it, then one slow stroke in, arriving at
#          the loop's first beat (phase 0) with the loop's breathing;
#   ending (b_ending_01, 9.9 s): the strokes speed up for ENDING_BUILD s (from the loop's tempo to about 1.6 times),
#          the last ends deep and holds ENDING_HOLD s while the climax's PULSES run through both bodies (and fade
#          into the afterglow), then it settles a little back (AFTER radians of the stroke) over ENDING_SETTLE s;
#   exit   (am_to_a, 4.7 s): from there all the way out over EXIT_OUT of it, then still (the core fades to black
#          and puts the pair back near its end).
# The loop's beats are the stroke's in-points, so the enter arrives on one and the ending starts from one (the
# finish is pressed on a beat).
STAGE_MODES = ("loop", "enter", "ending", "exit")
# head=: the way the bodies' line points (a lying body's head, a standing one's front) from the player (at the origin,
# facing +y): left / right along the player's left-right; front: toward the player (edge scenes: the furniture behind
# the pair, the player in front of it); back: away from the player.
HEADS = {"left": (-1.0, 0.0, 0.0), "right": (1.0, 0.0, 0.0), "front": (0.0, -1.0, 0.0), "back": (0.0, 1.0, 0.0)}
STAGES = {"enter": ("a_to_am", 2.5333), "ending": ("b_ending_01", 9.9), "exit": ("am_to_a", 4.7)}
ENTER_WAIT = 0.25
ENDING_SECONDS, ENDING_BUILD, ENDING_HOLD, ENDING_SETTLE = 9.9, 4.0, 2.4, 2.6
AFTER = 0.7
EXIT_OUT = 0.55
PULSES = ((0.0, 1.0), (0.42, 0.8), (0.9, 0.62), (1.45, 0.45), (2.1, 0.3), (3.2, 0.15), (4.4, 0.08))  # (s, size)


def smooth(x):
    """0 below 0, 1 above 1, an S between (zero speed at both ends)."""
    x = min(1.0, max(0.0, x))
    return x * x * (3.0 - 2.0 * x)


class Scene:
    """A position. Parameters: `defaults` (every scene's) and `extra` (its own), overridden by key=value. A scene
    sets itself up (prepare: calibrations), then per time gives both bodies' specs (bodies(t)) and, once both
    trunks are built, the hands that go on the partner (arms(t, him, her)).

    The scene's frame: `hd` the way the lying or kneeling bodies' heads point (the player's left, or right with
    head=right), `hl` = hd x up; P(along hd, side along hl, height above the surface) from the scene's middle, which
    is `at` m in front of the player. A body's own turns: bend(q, degrees) turns it about its own left axis, + bending
    forward (flexion), - back (extension)."""
    defaults = {"surface": 0.0, "at": 0.75, "head": "left", "strokes": 6.0, "seconds": 4.2333, "punch": 0.7,
                "scale_a": 1.0272, "scale_b": 0.9418,   # Jason's and Lucia's size in the game (see to_clip)
                "mode": "loop", "loop": 4.2333,         # the clip (loop, enter, ending, exit) and the loop's length
                "her_a": 0.0, "her_s": 0.0, "her_h": 0.0}   # her whole body moved (posed): m along hd, hl, up
    extra = {}

    def __init__(self, params):
        self.p = dict(self.defaults, **self.extra)
        for k, v in params.items():
            if k not in self.p:
                raise ValueError("%s: no parameter '%s' (has: %s)" % (type(self).__name__.lower(), k,
                                                                      ", ".join(sorted(self.p))))
            self.p[k] = v if isinstance(self.p[k], str) else float(v)

    def setup(self, rig_a, rig_b):
        p = self.p
        if p["head"] not in HEADS:
            raise ValueError("head=%s: %s" % (p["head"], ", ".join(HEADS)))
        self.hd = HEADS[p["head"]]
        self.hl = cross(self.hd, Z)
        self.base = (0.0, p["at"], -1.0 + p["surface"])
        self.surf = -1.0 + p["surface"]
        self.rig_a, self.rig_b = rig_a, rig_b
        self.on_back = orient(Z, self.hd)                  # lying face up, head along hd (left: hl)
        self.on_front = orient(vmul(Z, -1.0), self.hd)     # lying or on all fours face down (left: -hl)
        self.upright = orient(self.hd, Z)                  # upright facing hd (left: -hl)
        self.log, self.touch = {}, []
        # the calibrations are the loop's whatever the clip (an enter, ending or exit starts from the loop's own pose:
        # the same planted hands and knees)
        mode, seconds = p["mode"], p["seconds"]
        if mode not in STAGE_MODES:
            raise ValueError("mode %s: loop, enter, ending or exit" % mode)
        p["mode"], p["seconds"] = "loop", p["loop"]
        self.prepare()
        p["mode"], p["seconds"] = mode, seconds

    def prepare(self):
        pass

    def P(self, along, side, h):
        return vadd(vadd(self.base, vmul(self.hd, along)), vadd(vmul(self.hl, side), vmul(Z, h)))

    def phase(self, t):
        """The stroke's phase at t (0, 2 pi, ...: all the way in). The loop: even strokes. The stages (STAGES) warp
        it: the enter's one slow first stroke from all the way out, the ending's strokes speeding up into a deep
        hold, the exit's slow pull back."""
        mode, p = self.p["mode"], self.p
        if mode == "loop":
            return 2 * math.pi * p["strokes"] * t / p["seconds"]
        if mode == "enter":   # out (-pi) and still for a moment, then in, arriving at the loop's first beat
            return -math.pi + math.pi * smooth((t / p["seconds"] - ENTER_WAIT) / (1.0 - ENTER_WAIT))
        if mode == "ending":
            f0, n = self.ending_plan()
            if t <= ENDING_BUILD:   # n strokes, from the loop's tempo, faster to the last (about 1.6 times)
                u, a = t / ENDING_BUILD, f0 * ENDING_BUILD / n
                return 2 * math.pi * n * (a * u + (1.0 - a) * u * u)
            settle = t - ENDING_BUILD - ENDING_HOLD
            return 2 * math.pi * n + (AFTER * smooth(settle / ENDING_SETTLE) if settle > 0 else 0.0)
        # exit: from where the ending settled to all the way out, then still
        return AFTER + (math.pi - AFTER) * smooth(t / (EXIT_OUT * p["seconds"]))

    def loop_rate(self):
        """The loop's strokes a second."""
        return self.p["strokes"] / self.p["loop"]

    def ending_plan(self):
        """(the loop's strokes a second, the ending's strokes before the hold)."""
        f0 = self.loop_rate()
        return f0, max(2, int(round(1.3 * f0 * ENDING_BUILD)))

    def stroke(self, ph):
        """The stroke's shape at phase ph (0: all the way in): 1 in .. 0 out. punch 0 is a cosine; with punch the
        pull back is slower and the drive in faster, stopping hard at the bottom (the same tempo: punch 0.7 drives
        in over 39 % of the stroke at 1.3 times the cosine's top speed, and stops 3.3 times as sharply)."""
        k = self.p["punch"]
        ph %= 2 * math.pi
        psi = ph + k * (0.35 * math.sin(ph) - 0.45 * (1.0 - math.cos(ph)))
        return 1.0 - (0.5 - 0.5 * math.cos(psi)) ** (1.0 - 0.3 * k)

    def inn(self, t):
        """1 all the way in (on the beat), 0 all the way out."""
        return self.stroke(self.phase(t))

    def wave(self, t, lag=0.0):
        """The stroke, `lag` degrees of it later (a follow-through; negative: leading it)."""
        return self.stroke(self.phase(t) - math.radians(lag))

    def jolt(self, t, lag=0.0):
        """The shock of each stroke's impact, felt `lag` degrees of the stroke later: 0 until then, then a damped
        bounce (up to 1 about 50 ms on, back to -0.26, gone within the stroke), times punch. The ending: the strokes'
        impacts, then from the deep hold on the climax's pulses (PULSES, at least half strength whatever punch);
        the enter and exit have none."""
        mode = self.p["mode"]
        if mode in ("enter", "exit"):
            return 0.0
        if mode == "ending":
            f0 = self.loop_rate()
            s = t - math.radians(lag) / (2 * math.pi * f0) - ENDING_BUILD   # seconds since the deep hold, felt late
            if s >= 0.0:
                return max(self.p["punch"], 0.5) * sum(a * self.pulse(s - at, f0) for at, a in PULSES)
        tau = ((self.phase(t) - math.radians(lag)) % (2 * math.pi)) / (2 * math.pi)
        return self.p["punch"] * math.exp(-tau / 0.15) * math.sin(2 * math.pi * tau / 0.4) / 0.56

    @staticmethod
    def pulse(s, f0):
        """One impact's bounce, s seconds after it, as jolt's (its time constants a stroke's at the loop's tempo)."""
        if s < 0.0:
            return 0.0
        tau = s * f0
        return math.exp(-tau / 0.15) * math.sin(2 * math.pi * tau / 0.4) / 0.56

    def top_time(self):
        """The time of the first stroke's top (all the way out)."""
        n = 400
        dt = self.p["seconds"] / self.p["strokes"] / n
        return min((self.inn(k * dt), k * dt) for k in range(n))[1]

    def slow(self, t, cycles=1, lag=0.0):
        """A slow cycle, whole cycles a loop (breathing, a sway): -1..1. The stages keep the loop's pace: the enter
        ends where the loop begins, the exit goes on from the ending's end."""
        mode = self.p["mode"]
        if mode == "loop":
            return math.cos(2 * math.pi * cycles * t / self.p["seconds"] - math.radians(lag))
        t0 = t - self.p["seconds"] if mode == "enter" else t + ENDING_SECONDS if mode == "exit" else t
        return math.cos(2 * math.pi * cycles * t0 / self.p["loop"] - math.radians(lag))

    @staticmethod
    def left(q):
        return qrot(q, (-1.0, 0.0, 0.0))

    def look(self, q, degrees):
        """q turned about its own up axis (a head looking to its left: +)."""
        return qmul(turn(qrot(q, Z), degrees), q)

    def bend(self, q, degrees):
        return qmul(turn(self.left(q), degrees), q)

    def outward(self, point):
        """hl or -hl: away from the scene's middle line, on the point's side."""
        return vmul(self.hl, 1.0 if dot(vsub(point, self.base), self.hl) >= 0 else -1.0)

    def knee_hips(self, rig, pelvis, knee_l, along=None, h=None, behind=True):
        """The hips' middle P(along, 0, h), the one not given solved so that the left hip joint is exactly a thigh
        from the planted left knee (the right side mirrors it): h given -> along (behind: the root toward -hd);
        along given -> h (the root above the knee)."""
        a, r = rig.chains["legL"][0], rig.chains["legR"][0]
        off = qrot(pelvis, vsub(rig.pos[a], vmul(vadd(rig.pos[a], rig.pos[r]), 0.5)))
        l1 = rig.length[rig.chains["legL"][1]]
        axis = self.hd if along is None else Z
        d = vsub(vadd(self.P(0.0 if along is None else along, 0.0, 0.0 if h is None else h), off), knee_l)
        b = dot(d, axis)
        root = math.sqrt(max(0.0, b * b - (dot(d, d) - l1 * l1)))
        if along is None:
            return self.P(-b - root if behind else -b + root, 0.0, h)
        return self.P(along, 0.0, -b + root)

    def kneeling_legs(self, rig, knees, inward=0.08, toes_down=36.0, facing=None):
        """Legs on planted knees (for a body facing `facing`, default hd): shins back along the surface, a little
        inward, the tops of the feet on it (toes lower than the ankles)."""
        face = facing or self.hd
        l2 = rig.length[rig.chains["legL"][2]]
        down = math.radians(toes_down)
        toes = vadd(vmul(face, -math.cos(down)), vmul(Z, -math.sin(down)))
        legs = {}
        for s, knee in knees.items():
            back = vadd(vadd(vmul(face, -0.40), vmul(self.outward(knee), -inward)), vmul(Z, 0.01))
            legs[s] = {"target": vadd(knee, vmul(unit(back), l2)), "mid": knee, "pole": vadd(face, Z),
                       "foot": (toes, vmul(Z, -1.0))}
        return legs

    def leg(self, rig, spec, s, thigh, shin, pole=None):
        """A leg laid by its thigh's and shin's directions from the hip joint (exact lengths)."""
        a, r = rig.chains["leg" + s][0], rig.chains["legR" if s == "L" else "legL"][0]
        mid_rest = vmul(vadd(rig.pos[a], rig.pos[r]), 0.5)
        hip = vadd(spec["hips"], qrot(spec["pelvis"], vsub(rig.pos[a], mid_rest)))
        knee = vadd(hip, vmul(unit(thigh), rig.length[rig.chains["leg" + s][1]]))
        ankle = vadd(knee, vmul(unit(shin), rig.length[rig.chains["leg" + s][2]]))
        return {"target": ankle, "mid": knee, "pole": pole or getattr(self, "front", Z)}

    def hip_joint(self, rig, spec, s):
        a, r = rig.chains["leg" + s][0], rig.chains["legR" if s == "L" else "legL"][0]
        return vadd(spec["hips"], qrot(spec["pelvis"], vsub(rig.pos[a], vmul(vadd(rig.pos[a], rig.pos[r]), 0.5))))

    def solve2(self, f, x, y, target, dx=0.01, dy=1.0, steps=40, axis=None):
        """(x, y) that put the point f(x, y) on target in the scene's upright plane (along hd, or `axis`, and up):
        Newton with a numeric Jacobian, damped. -> (x, y, miss in metres)."""
        way = axis or self.hd

        def plane(p):
            d = vsub(target, p)
            return dot(d, way), d[2]
        miss = None
        for _ in range(steps):
            e = plane(f(x, y))
            miss = math.hypot(*e)
            if miss < 2e-4:
                break
            ex, ey = plane(f(x + dx, y)), plane(f(x, y + dy))
            j = [[(e[0] - ex[0]) / dx, (e[0] - ey[0]) / dy], [(e[1] - ex[1]) / dx, (e[1] - ey[1]) / dy]]
            det = j[0][0] * j[1][1] - j[0][1] * j[1][0]
            if abs(det) < 1e-12:
                break
            ux = (e[0] * j[1][1] - e[1] * j[0][1]) / det
            uy = (j[0][0] * e[1] - j[1][0] * e[0]) / det
            k = min(1.0, 0.08 / max(1e-9, abs(ux)), 20.0 / max(1e-9, abs(uy)))   # at most 8 cm, 20 degrees a step
            x, y = x + 0.7 * k * ux, y + 0.7 * k * uy
        return x, y, miss

    def rest_on_back(self, rig, make, clearance=0.035, bones=("SKEL_L_Scapula", "SKEL_R_Scapula")):
        """The chest bend (degrees) at which make(angle) -> spec puts the shoulder blades `clearance` above the
        surface (VI's spine keeps its curve: lying flat with the pelvis's turn alone, the upper back sinks in)."""
        idx = [rig.index[b] for b in bones]

        def height(angle):
            spec = make(angle)
            spec.pop("legs", None)
            spec.pop("arms", None)
            return min(build(rig, spec)[2][i][2] for i in idx) - self.surf
        return bisect(height, -10.0, 45.0, clearance, 30)

    def arm_reach(self, rig):
        return rig.length[rig.chains["armL"][1]] + rig.length[rig.chains["armL"][2]]

    # where each head looks: {"his" / "her": (target, a second target glanced at once a loop, or None)}, targets on
    # the other body: "face", "pelvis", "bottom" or "chest". A head whose own place is solved (a mouth on its
    # target) has none.
    looks = {}
    LOOK = 0.7          # how much of the way to its target a head turns
    LOOK_MAX = 35.0     # and at most (degrees)

    def glance(self, t, who):
        """How far a head has turned from its first target to its second: 0 most of the loop, 1 for about a third
        of it (his and her glances at different times)."""
        w = 0.5 - 0.5 * self.slow(t, 1, 40.0 if who == "his" else 220.0)
        x = min(1.0, max(0.0, (w - 0.55) / 0.3))
        return x * x * (3.0 - 2.0 * x)

    touch_label = "her vulva from his shaft's base"
    game_touch = "opening"   # the report's game line: her opening, "mouth", "hand" (her left palm) or None
    window = WINDOW          # and its window (m)
    contacts = frozenset()   # capsule pairs (his, hers) that touch by design: reported as contact, not clipping
    # Edge scenes (on the edge of a bed, sofa or bench): the furniture's front edge runs along x at y = edge_y (set in
    # prepare); its surface (`surface` m up) is behind the edge (y >= edge_y), the floor in front. The core puts the
    # edge on the furniture's front edge (hotcoffee.ini: edge = <surface> <edge_y>).
    edge_y = None
    edge_top = None     # the furniture's top (scene z) behind the edge: the surface the bodies are on, or (bodies
    edge_floor = -1.0   # standing on the floor in front of it) a top of its own; the floor in front of the edge

    def set_edge(self, along, top=None, floor=None):
        """An edge scene's edge `along` m along hd from the scene's middle (hd must point along y: head=front or back);
        the furniture's top `top` (scene z; default the surface), the floor in front `floor` (default the ground)."""
        if abs(self.hd[0]) > 1e-6:
            raise ValueError("%s: an edge scene's bodies face along y (head=front or back)" % type(self).__name__.lower())
        self.edge_y = self.P(along, 0.0, 0.0)[1]
        self.edge_top = self.surf if top is None else top
        self.edge_floor = -1.0 if floor is None else floor

    def surface_at(self, p):
        """The height of what is under point p: the surface, or for an edge scene the furniture's top behind its edge
        and the floor in front."""
        if self.edge_y is None:
            return self.surf
        return self.edge_top if p[1] >= self.edge_y else self.edge_floor

    def edge_note(self):
        return "" if self.edge_y is None else "; edge = %.2f %.2f (the furniture's front edge %.2f m in front of the " \
            "origin, its top %.2f m up)" % (self.edge_top + 1.0, self.edge_y, self.edge_y, self.edge_top + 1.0)
    STRADDLE = frozenset({("L thigh", "L thigh"), ("R thigh", "R thigh"), ("L thigh", "R thigh"), ("R thigh", "L thigh")})

    def touch_distance(self, sa, sb, him, her):
        return length(vsub(contact(sb, FEMALE_VULVA), contact(sa, MALE_BASE)))

    def note(self, f, sa, sb, him=None, her=None):
        for who, spec in (("his", sa), ("her", sb)):
            for kind, end, mid in (("arms", "Hand", ("elbow", "Forearm")), ("legs", "Foot", ("knee", "Calf"))):
                for s, limb in (spec.get(kind) or {}).items():
                    label = "%s %s" % (s, "hand" if kind == "arms" else "foot")
                    self.log.setdefault((who, label, "SKEL_%s_%s" % (s, end)), {})[f] = limb["target"]
                    if "mid" in limb:
                        self.log.setdefault((who, "%s %s" % (s, mid[0]), "SKEL_%s_%s" % (s, mid[1])), {})[f] = limb["mid"]
        self.touch.append(self.touch_distance(sa, sb, him, her))

    def summary(self):
        return ""

    def posed(self, t):
        """bodies(t) with her whole body moved by her_a / her_s / her_h (m along hd, hl and up; Order 46, 2026-12-15:
        her opening brought to where his chain reaches, the pose kept): her hips and her legs' targets and knees (a
        planted knee or foot slides with her: keep the move along the surface). Her hands come from arms() after: on
        him they stay on him, on her own body they follow her, on the surface they stay planted. The scene's own
        calibrations (prepare) are made before the move, him and his furniture never moved."""
        sa, sb = self.bodies(t)
        p = self.p
        if not (p["her_a"] or p["her_s"] or p["her_h"]):
            return sa, sb
        d = vadd(vadd(vmul(self.hd, p["her_a"]), vmul(self.hl, p["her_s"])), vmul(Z, p["her_h"]))
        sb = dict(sb, hips=vadd(sb["hips"], d))
        if sb.get("legs"):
            legs = {}
            for s, limb in sb["legs"].items():
                limb = dict(limb, target=vadd(limb["target"], d))
                if "mid" in limb:
                    limb["mid"] = vadd(limb["mid"], d)
                legs[s] = limb
            sb["legs"] = legs
        return sa, sb


# Follow-through, measured on GTA V's standing loop (rcmpaparazzo_2 shag_loop_a / _poppy, 5 strokes; 2026-12-10):
# per unit of his pelvis's travel, his chest moves 1.34 leading by 26 degrees and his head 1.44 leading by 50; her
# pelvis 0.34 with him, her chest 0.42 and her head 0.41 following by 10 and 18 degrees, her head bobbing up and down
# 0.20, 107 degrees early. The stroke itself is nearly a sine (its second harmonic 9 % of the first).
PARTNER_ROCK = 0.34


SEAT_SLOPE = 1.2   # Edge lotus, edge blowjob (him seated): the seat's edge this much nearer his hips per metre of seat
#   above 0.45 m (a higher seat drops his knees, and his thighs went into it: 51-56 mm on a 0.55 m sofa)


# Edge blowjob: her hand on his thigh LAP_AT from his hip to his knee, its fingers LAP_FORE along her forearm's line
# (the rest up his thigh; up it alone, her wrists bent 60 degrees sideways), tipped up LAP_TILT (their curl went into
# it); her wrist LAP_BACK back from there and LAP_UP over the bone; the fingers' curl
LAP_AT, LAP_FORE, LAP_TILT, LAP_BACK, LAP_UP, LAP_GRIP = 0.50, 1.0, 0.12, 0.06, 0.095, 4.0
SH_UP, SH_FRONT, SH_ELBOW_DOWN = 0.09, 0.02, 0.4   # Lotus: her hand over his shoulder joint (m up, m toward her), her elbow pole down
SH_DROOP, SH_IN, SH_GRIP = 0.1, 0.35, 6.0           # her fingers: down over his shoulder, turned toward his neck; curl


class LyingHim:
    """He lies on his back (head along hd), his shoulder blades on the surface, his head raised `lift` degrees to
    watch; legs out and apart (`apart`: his ankles from the middle line), knees a little up."""

    def lying_him(self, t, apart=0.14, lift=22.0, push=0.0, nod=0.0):
        hd, hl = self.hd, self.hl
        ph = self.phase(t)
        pelvis = self.bend(self.on_back, -2.0 * push)
        chest = self.bend(self.on_back, self.chest_base + 0.5 * math.cos(ph - 0.9) + 1.0 * self.slow(t))
        head = self.look(self.bend(self.on_back, self.chest_base + lift + nod), 4.0 * self.slow(t, 1, 60.0))
        legs = {}
        for s, side in (("L", apart), ("R", -apart)):
            out = 0.25 if s == "L" else -0.25
            toes = vadd(vadd(vmul(Z, math.cos(math.radians(35))), vmul(hd, -math.sin(math.radians(35)))),
                        vmul(hl, out))
            top = vadd(vmul(hd, math.cos(math.radians(35))), vmul(Z, math.sin(math.radians(35))))
            legs[s] = {"target": self.P(-0.10 - 0.84, side, 0.07), "pole": vadd(Z, vmul(hl, out * 2)),
                       "foot": (toes, top)}
        return {"hips": self.P(-0.10, 0.0, 0.13 + 0.005 * push), "pelvis": pelvis, "chest": chest, "head": head,
                "legs": legs}

    def lying_chest(self, apart=0.14, lift=22.0):
        def make(angle):
            self.chest_base = angle
            return self.lying_him(0.0, apart, lift)
        self.chest_base = 0.0
        return self.rest_on_back(self.rig_a, make)


def hands_behind_head(scene, him):
    """His hands under the back of his head (lying, watching), elbows out: {side: arm spec}."""
    iw, _r, ph = him
    ra = scene.rig_a
    hi = ra.index["SKEL_Head"]
    turn_ = qmul(iw[hi], R.qinv(ra.rot[hi]))
    back, up = qrot(turn_, vmul(Y, -1.0)), qrot(turn_, Z)
    arms = {}
    for s in "LR":   # lying on his back with his head along hd, his left is hl
        out = scene.outward(scene.P(0.0, 1.0 if s == "L" else -1.0, 0.0))
        at = vadd(vadd(ph[hi], vmul(back, 0.135)), vadd(vmul(up, 0.06), vmul(out, 0.05)))
        arms[s] = {"target": at, "pole": vadd(vmul(out, 1.0), vmul(scene.hd, 0.5)),
                   "hand": (vmul(out, -1.0), vmul(back, -1.0)), "grip": 8.0}   # cupping his head
    return arms


def spec_front(spec):
    """The front of a spec's chest (its rest forward, turned)."""
    return qrot(spec["chest"], Y)


HIP_HOLD = (0.18, -0.03, 0.09)    # standing doggy: his palm on her side, from her hip joints' middle (left, front, up)
HOLD_WAY, HOLD_GRIP = (0.85, 0.3), 20.0


PALM_AT = (0.05, 0.02)            # a palm's middle from the wrist joint: along the fingers, toward the palm's side


# Order 50 (2026-12-15): two positions for a scene pack, lined up with the game's bodies from the start (GAME_BASE,
# GAME_OPENING: the report's "the game's" line inside its window). Her vulva rides his shaft's line (`shaft` degrees
# from his front toward his up), `depth` m from its base at the deepest, `stroke` m farther at the top.
CARRY_HOLD = (0.19, -0.02)    # standing carry: his wrist from her lowest spine joint, out to her side and toward him
#                               (0.175: his forearms 25 mm into her hips)
