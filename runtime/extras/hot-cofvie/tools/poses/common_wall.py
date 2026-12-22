"""The wall scenes of the pose builder: positions against a wall (packs/wall_positions). Shared base: WallScene.

The wall is the plane y = WALL_Y of the scene's frame (-0.45 m: the origin stands that far out from it), facing +y: the
pair stands on its +y side. The core finds a real wall near the player and puts the scene's origin WALL_STAND (0.45) m
out from its surface, with the heading that makes +y the wall's outward normal (plugin/core_wall.inl), so in the game
the plane y = WALL_Y is the wall's face. Why not y = 0: both are held (frozen) at the origin while the scene plays and
let go there; a ped let go with its capsule in the wall would be pushed out through it, so the origin stands clear.

WallScene adds to a position the wall check of the builder's report (wall_check): both bodies' capsules (body_clip's)
and a bottom each, every frame, against that plane, and what the position says must touch it (`wall_touch`):
  * nothing may sink into the wall: a part's surface (its capsule's nearest point less its radius) is on the +y side
    of the plane by at least WALL_SINK (a rounding's worth), every skeleton joint (the fingers and toes apart) too;
  * what should touch it (hands, back, bottom) is within WALL_NEAR of it in every frame.
A position that breaks either does not build: wall_check raises ValueError (the builder's report, then the build
stops), so a wall scene never reaches the game with a body through the wall.
"""
import body_clip
import gtav_retarget as R
from bvh_retarget import vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from .common import Scene, Z, build, frame_of
from .common_car import CarScene

WALL_STAND = 0.45          # the origin's distance from the wall (plugin/core_wall.inl kWallStand: the same number)
WALL_Y = -WALL_STAND      # the wall plane
WALL_SINK = -0.002    # a part may be this far behind the plane (rounding), no more
WALL_NEAR = 0.010     # a part that should touch is within this of the plane, in every frame
# the buttocks reach further back than the hips capsule: a sphere behind the hip joints' middle (in the pelvis's
# frame: m forward, m up) of this radius, each body
BOTTOM = {"his": ((0.0, -0.06, -0.02), 0.08), "her": ((0.0, -0.06, -0.02), 0.085)}


def hips_middle(pose, f):
    pos = pose.positions(f)
    a, b = pos[pose.index["SKEL_L_Thigh"]], pos[pose.index["SKEL_R_Thigh"]]
    return tuple((x + y) / 2 for x, y in zip(a, b))


def wall_parts(pose, f, who, turn_of):
    """[(name, a, b, radius)]: the body's capsules (body_clip) and its bottom, this frame of `pose`."""
    parts = body_clip.capsules(pose, f, who == "her", turn_of)
    off, r = BOTTOM[who]
    c = vadd(hips_middle(pose, f), qrot(turn_of(pose, f, "SKEL_Pelvis"), off))
    return parts + [("bottom", c, c, r)]


def one_pose(rig, built):
    """(a one-frame Pose of a built body, its turn function): what wall_parts takes."""
    pose = R.Pose(rig.I, 1, [frame_of(rig, built)])

    def turn_of(p, f, bone):
        i = rig.index[bone]
        return qmul(p.frames[f]["rot"][i], R.qinv(rig.rot[i]))
    return pose, turn_of


class WallScene(Scene):
    """A position against the wall y = 0 (see this file's docstring). `wall_touch`: ((who, (capsule names), label),
    ...): what must be within WALL_NEAR of the wall (the nearest of the named capsules, in every frame)."""
    wall_touch = ()
    wall_label = ""
    # The preview's wall: a rectangle in the plane y = WALL_Y (x from -1.2 to 1.2, z from the ground to 1.4 over it)
    def outlines(self):
        pts = [(-1.2, WALL_Y, -1.0), (1.2, WALL_Y, -1.0), (1.2, WALL_Y, 1.4), (-1.2, WALL_Y, 1.4), (-1.2, WALL_Y, -1.0)]
        return [(pts, (150, 110, 60))]

    # ---- calibration helpers (positions use them in prepare)
    def trunk_gap(self, who, names, times):
        """The least gap (m) to the wall of the named capsules over `times`, from the body without its hands (what the
        calibrations need: bottom, back, head). who: "his" or "her"."""
        rig = self.rig_a if who == "his" else self.rig_b
        best = 1e9
        for t in times:
            sa, sb = self.posed(t)
            spec = sa if who == "his" else sb
            pose, turn_of = one_pose(rig, build(rig, spec))
            for name, a, b, r in wall_parts(pose, 0, who, turn_of):
                if name in names:
                    best = min(best, min(a[1], b[1]) - r - WALL_Y)
        return best

    def sample_times(self, n=8):
        d = self.p["seconds"] / n
        return [k * d for k in range(n)]

    # ---- the report's check
    def wall_check(self, wa, wb, turn_of, log, step=2):
        """Both bodies against the wall plane over the clip; raises ValueError when something sinks into it or what
        should touch it does not (after logging the lines)."""
        sink = {}                      # (who, name) -> (worst depth m, frames)
        touch = {}                     # label -> [worst gap, least gap]
        joints = {}                    # who -> the deepest joint (m behind the plane), bone
        nearest = {}
        frames = len(range(0, len(wa.frames), step))
        for f in range(0, len(wa.frames), step):
            for who, pose in (("his", wa), ("her", wb)):
                parts = wall_parts(pose, f, who, turn_of)
                for name, a, b, r in parts:
                    gap = min(a[1], b[1]) - r - WALL_Y
                    key = (who, name)
                    if gap < WALL_SINK:
                        w, n = sink.get(key, (0.0, 0))
                        sink[key] = (max(w, WALL_SINK - gap), n + 1)
                    if key not in nearest or gap < nearest[key]:
                        nearest[key] = gap
                pos = pose.positions(f)
                for i, p in enumerate(pose.I):
                    nm = p["name"]
                    if not nm.startswith("SKEL_") or "Finger" in nm or "Toe" in nm:
                        continue
                    d = WALL_Y - pos[i][1]
                    if d > 0.0 and (who not in joints or d > joints[who][0]):
                        joints[who] = (d, nm)
                for tw, names, label in self.wall_touch:
                    if tw != who:
                        continue
                    gaps = [min(a[1], b[1]) - r - WALL_Y for n_, a, b, r in parts if n_ in names]
                    if gaps:
                        g = touch.setdefault(label, [-1e9, 1e9])
                        g[0] = max(g[0], min(gaps))
                        g[1] = min(g[1], min(gaps))
        bad = []
        if not sink and not joints:
            log("wall: nothing through the wall (the plane y = %.2f), every part's surface on its +y side" % WALL_Y)
        for (who, name), (w, n) in sorted(sink.items(), key=lambda kv: -kv[1][0]):
            line = "  %s %s %.0f mm into the wall, in %d of %d frames" % (who, name, 1000 * w, n, frames)
            log(line)
            bad.append(line.strip())
        for who, (d, nm) in sorted(joints.items()):
            line = "  %s joint %s %.0f mm behind the wall plane" % (who, nm, 1000 * d)
            log(line)
            bad.append(line.strip())
        for label, (far, near) in sorted(touch.items()):
            ok = far <= WALL_NEAR
            log("wall touch: %s: %.1f .. %.1f mm from the wall%s" % (label, 1000 * near, 1000 * far,
                                                                    "" if ok else "  <- NOT TOUCHING (over %.0f mm)" % (1000 * WALL_NEAR)))
            if not ok:
                bad.append("%s %.1f mm from the wall (over %.0f mm)" % (label, 1000 * far, 1000 * WALL_NEAR))
        log("wall: nearest parts (gap to the wall over the clip): " + ", ".join(
            "%s %s %.0f mm" % (who, name, 1000 * g) for (who, name), g in sorted(nearest.items(), key=lambda kv: kv[1])[:6]))
        if bad:
            raise ValueError("%s: breaks the wall check: %s" % (type(self).__name__.lower(), "; ".join(bad)))

    neck_extra = {"shy": 0.10, "span": 0.12, "shz": 0.0, "hi": 0.3, "hup": 0.2, "hfw": 0.0}

    def neck_arms(self, ph, pb):
        """Her arms round his neck (self.face: the way she faces, toward him): the forearms over his shoulders, the hands flat
        on the tops of his shoulders behind the neck (palms down, the fingers back and in toward his midline): `shy` m
        behind his neck joint, `span` m out from his midline, `shz` m up; her elbows `hup` up, `hfw` forward."""
        ra, rb, p = self.rig_a, self.rig_b, self.p
        neck = ph[ra.index["SKEL_Neck0"]]
        back = self.face                                  # his back is toward her facing: he faces the wall
        hers = {}
        for s in "LR":
            her_side = vmul(self.hl, 1.0 if s == "L" else -1.0)   # her left is hl
            on = vadd(vadd(vadd(neck, vmul(back, p["shy"])), vmul(her_side, p["span"])), vmul(Z, p["shz"]))
            palm = vmul(Z, -1.0)
            way = vadd(back, vmul(her_side, -p["hi"]))        # the fingers back and in
            sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
            pole = vadd(vadd(her_side, vmul(Z, p["hup"])), vmul(self.face, p["hfw"]))
            target, fingers = CarScene.grip_on(self, rb, s, sh, on, palm, pole, way)
            hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 8.0}
        return hers
