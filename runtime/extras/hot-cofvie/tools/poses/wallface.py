"""The wallface position of the pose builder (see poses/__init__.py): standing, she faces the wall."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PARTNER_ROCK, Scene, Z, bisect, build, contact
from .common_car import CarScene
from .common_wall import WALL_STAND, WALL_Y, WallScene
from .standingdoggy import StandingDoggy


@register("wallface")
class WallFace(StandingDoggy, WallScene):
    """Wall, facing it (Order 71, 2026-12-16): she stands facing the wall (y = 0, poses/common_wall.py), leaning in with
    her palms flat on it at chest height (her elbows `edz` m under her shoulder joints), her elbows bent, her back arched (her pelvis
    `arch` degrees forward, her chest `lean`: the spine extended between), her feet apart (`fs` m out from the middle,
    `fb` m back from her hips); he stands behind her, feet wider than hers, knees bent to her height, his hands on her
    hips, and thrusts (her bottom keeps him `gap` short of full depth). She is rocked toward the wall a little with each
    thrust (`give`: her hands stay planted; they never go through it). head=front: both face the wall (-y)."""
    looks = {"his": ("bottom", "pelvis")}
    extra = dict(StandingDoggy.extra, head="front", strokes=6.0, at=0.45 + WALL_STAND, arch=34.0, lean=30.0, edz=-0.06, eout=0.02, ey=0.044, ftilt=0.0, fs=0.14, fb=0.02,
                  gap=0.06, stroke=0.06, give=0.0, htilt=9.0, hin=0.0, hgrip=-16.0, nod=-8.0, hfs=0.36)
    wall_touch = (("her", ("L hand", "L fingers"), "her left hand"), ("her", ("R hand", "R fingers"), "her right hand"))

    elbow_pts = None

    def elbow_on_wall(self, s, shoulder):
        """Where her elbow s rests on the wall (from her shoulder joint): `eout` m out from it, `edz` m up (-: below), `ey`
        m off the wall (the forearm's radius and a hair)."""
        p = self.p
        out = 1.0 if dot(vsub(shoulder, self.base), self.hl) > 0 else -1.0
        return (shoulder[0] + out * self.hl[0] * p["eout"], WALL_Y + p["ey"], shoulder[2] + p["edz"])

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        self.rock = PARTNER_ROCK / (1.0 - PARTNER_ROCK) * p["stroke"]
        la = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        lb = rb.length[rb.chains["legL"][1]] + rb.length[rb.chains["legL"][2]]
        self.her_h = 0.085 + math.sqrt((0.95 * lb) ** 2 - 0.11 ** 2 - p["fb"] ** 2)
        self.his_feet = None
        self.her_feet = None
        t_mid = p["seconds"] / (4 * p["strokes"])
        arm = self.arm_reach(rb)

        l1 = rb.length[rb.chains["armL"][1]]

        def reach_of(dist):
            p["her_along"] = p["at"] - WALL_Y - dist       # her hips `dist` m from the wall
            built = build(rb, self.her(t_mid))
            sh = built[2][rb.index["SKEL_L_UpperArm"]]
            e = self.elbow_on_wall("L", sh)
            return math.hypot(e[0] - sh[0], e[1] - sh[1]) / math.sqrt(l1 * l1 - p["edz"] ** 2)
        # her distance from the wall: her upper arm just reaches the elbow's place on the wall
        p["her_along"] = p["at"] - WALL_Y - bisect(reach_of, 0.0, 0.8, 1.0, 40)
        hb = build(rb, self.her(t_mid))[2]
        self.his_use = 0.0
        self.her_feet = {}
        for s in "LR":
            hip = hb[rb.index["SKEL_%s_Thigh" % s]]
            side = 1.0 if dot(vsub(hip, self.base), self.hl) > 0 else -1.0
            at = self.P(dot(vsub(hip, self.base), self.hd) - p["fb"], side * p["fs"], 0.085)
            self.her_feet[s] = at
        him = self.his(t_mid, self.her(t_mid))
        hip_along = dot(vsub(him["hips"], self.base), self.hd)
        self.his_feet = {"L": self.P(hip_along - 0.06, -p["hfs"], 0.085), "R": self.P(hip_along - 0.06, p["hfs"], 0.085)}
        self.his_use = length(vsub(self.hip_joint(ra, him, "L"), self.his_feet["L"])) / la

    def her(self, t):
        p = self.p
        inn = self.inn(t)
        pelvis = self.bend(self.upright, p["arch"] + 1.0 * inn)       # leaning in, the bottom out and back
        chest = self.bend(self.upright, p["lean"] + 0.8 * (self.wave(t, 10.0) - 0.5) + 0.3 * self.slow(t)
                          + 0.6 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.upright, p["lean"] + p["nod"] + 3.0 * (self.wave(t, 18.0) - 0.5)
                                   - 3.0 * self.jolt(t, 20.0)), 5.0 * self.slow(t, 1, 120.0))
        # her thrust-borne rock toward the wall, her hands staying planted (her elbows give)
        hips = self.P(p["her_along"] + p["give"] * (1.0 + 0.0 * inn) * inn + 0.008 * self.jolt(t, 4.0) * 0.0, 0.0, self.her_h)
        legs = {}
        feet = self.her_feet or {"L": self.P(0.0, -p["fs"], 0.085), "R": self.P(0.0, p["fs"], 0.085)}
        for s, at in feet.items():
            legs[s] = {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)), "foot": (self.hd, Z)}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs, "shoulders": (10.0, 3.0)}

    def arms(self, t, him, her):
        """His hands on the sides of her hips (as standing doggy); her palms flat on the wall at chest height, the
        fingers up (the tips a little toward the wall), her elbows out and down."""
        his, _hers = StandingDoggy.arms(self, t, him, her)
        _b, _q, pb = her
        rb, p = self.rig_b, self.p
        hers = {}
        tl, tf, ti = math.radians(p["htilt"]), math.radians(p["ftilt"]), math.radians(p["hin"])
        l1, l2 = rb.length[rb.chains["armL"][1]], rb.length[rb.chains["armL"][2]]
        for s in "LR":
            sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
            e = self.elbow_on_wall(s, sh)
            # the elbow on the wall, a whole upper arm from her shoulder joint (it slides a little as she sways)
            dz = -math.sqrt(max(0.0, l1 * l1 - (e[0] - sh[0]) ** 2 - (e[1] - sh[1]) ** 2))
            elbow = (e[0], e[1], sh[2] + dz)
            wrist = vadd(elbow, vmul(vadd(vmul(Z, math.cos(tf)), vmul(self.hd, math.sin(tf))), l2))
            out = vmul(self.hl, 1.0 if elbow[0] * self.hl[0] > 0 else -1.0)
            fingers = unit(vadd(vadd(vmul(Z, math.cos(tl)), vmul(self.hd, math.sin(tl))), vmul(out, -math.sin(ti))))
            palm = self.hd if False else unit(vsub(vmul(self.hd, math.cos(tl)), vmul(Z, math.sin(tl))))
            hers[s] = {"target": wrist, "mid": elbow, "pole": vadd(out, Z), "hand": (fingers, palm), "grip": p["hgrip"]}
        return his, hers

    def summary(self):
        return "her hips %.2f m up and %.2f m from the wall, her forearms up the wall from her elbows; his legs %.0f %% of " \
               "their length" % (self.her_h, self.p["at"] - self.p["her_along"] - WALL_Y, 100 * self.his_use)
