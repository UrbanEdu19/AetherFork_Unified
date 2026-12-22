"""The wallback position of the pose builder (see poses/__init__.py): standing, her back to the wall."""
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FEMALE_VULVA, MALE_BASE, PARTNER_ROCK, SH_DROOP, Z, bisect, contact, orient
from .common_car import CarScene
from .common_wall import WALL_STAND, WALL_Y, WallScene
from .standingface import StandingFace


# the wall scenes (Order 71, 2026-12-16): the wall is the plane y = -0.45 of the scene's frame (poses/common_wall.py WALL_Y)
@register("wallback")
class WallBack(StandingFace, WallScene):
    """Wall, her back to it: she stands with her back and bottom against the wall (the plane y = WALL_Y), on the ball of her right foot
    (`toe` m up), her left leg lifted round his hip (the calf hanging behind his hip); he stands facing her, pelvis to
    pelvis, feet wide (`fw` m out), his right hand under her raised thigh, his left palm flat on the wall beside her head
    (`beside` m out from her head, `above` m over it); her arms are round his neck, her hands clasped at the back of it
    (`nape` m behind his neck joint, `span` m apart). He thrusts along his shaft's line (`shaft` degrees from his front
    toward his up), her vulva `depth` m up it at the deepest. She is held still against the wall (her back and bottom
    stay within 1 cm of it). The pair stand `at` m from the wall; head=front: he faces the wall (-y)."""
    looks = {"his": ("face", None), "her": ("face", None)}
    extra = dict(StandingFace.extra, head="front", strokes=6.0, at=0.30 + WALL_STAND, stroke=0.05, depth=0.04, herlean=-6.0, her_along=0.20,
                 beside=0.40, above=0.06, nape=0.075, span=0.12, tilt=-14.0, lean=12.0, touch=0.003, hup=0.2, hnod=2.0, eup=-0.6, efw=0.0, hfw=0.0, nod=16.0, hy=0.014, htilt=8.0, hgrip=-20.0, hi=0.3, shy=0.10, shz=0.0)
    wall_touch = (("her", ("bottom",), "her bottom"), ("her", ("chest", "belly", "shoulders", "neck"), "her back"),
                  ("his", ("L hand", "L fingers"), "his left hand"))

    def her(self, t):
        inn = self.inn(t)
        pelvis = self.bend(self.facing, self.p["tilt"] + 0.6 * inn)           # tipped back: her vulva toward him
        chest = self.bend(self.facing, self.p["herlean"] + 0.3 * (self.wave(t, 15.0) - 0.5) + 0.2 * self.slow(t, 1, 90.0)
                          + 0.15 * self.jolt(t, 10.0))
        head = self.look(self.bend(self.facing, self.p["herlean"] + self.p["nod"] + 2.0 * self.jolt(t, 20.0)), 4.0 * self.slow(t, 1, 200.0))
        hips = self.P(self.p["her_along"], 0.0, self.her_h)                    # held against the wall: no rock
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        out_l = self.hl                                   # her left is hl
        thigh = vadd(vadd(vmul(out_l, 0.55), vmul(self.face, 0.80)), vmul(Z, self.p["lift"]))
        shin = vadd(vadd(vmul(self.face, self.p["sback"]), vmul(out_l, -self.p["sin"])), vmul(Z, -0.9))
        legs = {"L": self.leg(self.rig_b, spec, "L", thigh, shin, pole=vadd(out_l, Z))}
        a = math.radians(35.0 if self.tiptoe > 0.03 else 0.0)   # on the ball of her foot: it points down
        legs["R"] = {"target": self.her_foot or self.P(self.p["her_along"], -0.05, 0.085 + self.tiptoe),
                     "pole": vadd(self.face, vmul(out_l, -0.2)),
                     "foot": (vadd(vmul(self.face, math.cos(a)), vmul(Z, -math.sin(a))),
                              vadd(vmul(Z, math.cos(a)), vmul(self.face, math.sin(a))))}
        spec["legs"] = legs
        return spec

    def his(self, t, her):
        inn = self.inn(t)
        p = self.p
        pelvis = self.bend(self.upright, 0.5 * p["tilt"] - p["tuck"] * inn)   # tucking up into her
        base = vsub(contact(her, FEMALE_VULVA), vmul(self.shaft_line(pelvis), p["depth"] + p["stroke"] * (1.0 - inn)))
        hips = vsub(base, qrot(pelvis, MALE_BASE))
        chest = self.bend(self.upright, p["lean"] + 2.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t))
        head = self.look(self.bend(self.upright, p["lean"] + p["hnod"] + 3.0 * (self.wave(t, -50.0) - 0.5) + 2.0 * self.jolt(t, 12.0)),
                         3.0 * self.slow(t, 1, 150.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        if self.his_feet:
            spec["legs"] = {}
            for s, at in self.his_feet.items():
                out = vmul(self.hl, -1.0 if s == "L" else 1.0)   # his left is -hl
                spec["legs"][s] = {"target": at, "pole": vadd(vadd(self.hd, vmul(Z, 0.2)), vmul(out, p["kout"])),
                                   "foot": (unit(vadd(self.hd, vmul(out, 0.3))), Z)}
        return spec

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        self.face = vmul(self.hd, -1.0)                  # her way: away from the wall, toward him
        self.facing = orient(self.face, Z)               # her left is hl
        self.his_feet = self.her_foot = None
        self.tiptoe = p["toe"]
        la = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        lb = rb.length[rb.chains["legL"][1]] + rb.length[rb.chains["legL"][2]]
        t_mid = p["seconds"] / (4 * p["strokes"])
        self.her_h = 0.9

        def her_reach(h):
            self.her_h = h
            hb = self.hip_joint(rb, self.her(t_mid), "R")
            return (hb[2] - (self.surf + 0.085 + self.tiptoe)) / lb
        self.her_h = bisect(her_reach, 0.5, 1.2, p["reach"])
        # the wall: her back and bottom against it. The lean first (her back's gap the bottom's), then her distance
        times = self.sample_times()
        back = ("chest", "belly", "shoulders", "neck")

        def lean_gap(lean):
            p["herlean"] = lean
            return self.trunk_gap("her", back, times) - self.trunk_gap("her", ("bottom",), times)
        p["herlean"] = bisect(lean_gap, -30.0, 20.0, 0.0, 24)
        along = p["her_along"]
        p["her_along"] = along + self.trunk_gap("her", ("bottom",), times) - p["touch"]   # y = at - along: along down, y up
        hb = self.hip_joint(rb, self.her(t_mid), "R")
        self.her_foot = vadd(self.P(dot(vsub(hb, self.base), self.hd), dot(vsub(hb, self.base), self.hl) + p["fin"],
                                    0.085 + self.tiptoe), vmul(self.face, -0.02))
        him = self.his(t_mid, self.her(t_mid))   # his feet planted under his hips at mid stroke, his knees giving
        hip_a = dot(vsub(self.hip_joint(ra, him, "L"), self.base), self.hd)
        fw = p["fw"]
        self.his_feet = {"L": self.P(hip_a - 0.02, -fw, 0.085), "R": self.P(hip_a - 0.02, fw, 0.085)}
        self.his_use = length_of(self, ra, him, la)

    def arms(self, t, him, her):
        """His right hand under her raised thigh (as standing face to face), his left palm flat on the wall beside her
        head, fingers up; her hands clasped round the back of his neck (the palms toward it, the fingers across)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        his = {}
        hers = self.neck_arms(ph, pb)
        # his right hand under her lifted left thigh (the same grip as StandingFace)
        hip, knee = pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_L_Calf"]]
        along = unit(vsub(knee, hip))
        under = unit(vsub(vmul(Z, -1.0), vmul(along, -along[2])))
        side_out = unit(vsub(self.hl, vmul(along, dot(self.hl, along))))
        palm = unit(vadd(vmul(under, -1.0), vmul(side_out, -p["ptw"])))
        on = vsub(vadd(hip, vmul(vsub(knee, hip), p["under_at"])), vmul(palm, 0.085))
        pole = unit(vadd(vmul(self.hl, p["epo"]), vmul(Z, -p["epd"])))   # his right is hl
        target, fingers = CarScene.grip_on(self, ra, "R", ph[ra.index["SKEL_R_UpperArm"]], on, palm, pole)
        his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 30.0}
        # his left palm flat on the wall beside her head (on the side away from her raised leg)
        head = pb[rb.index["SKEL_Head"]]
        out = vmul(self.hl, -1.0)                                  # his left is -hl
        on = (head[0] + out[0] * p["beside"], WALL_Y + p["hy"], head[2] + p["above"])
        t = math.radians(p["htilt"])
        fingers = vadd(vmul(Z, math.cos(t)), vmul(self.hd, math.sin(t)))     # up, the tips toward the wall
        palm = vsub(vmul(self.hd, math.cos(t)), vmul(Z, math.sin(t)))        # toward the wall (the heel a little off it)
        pole = vadd(vadd(out, vmul(Z, p["eup"])), vmul(self.face, p["efw"]))
        target, fingers = CarScene.grip_on(self, ra, "L", ph[ra.index["SKEL_L_UpperArm"]], on, palm, pole, fingers)
        his["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": p["hgrip"]}
        return his, hers

    def summary(self):
        return "her hips %.2f m up and %.2f m from the wall, on her toes %.3f m; his legs %.0f %% of their length; her " \
               "vulva %.3f m up his shaft at the deepest" % (self.her_h, self.p["at"] - self.p["her_along"] - WALL_Y, self.tiptoe,
                                                              100 * self.his_use, self.p["depth"])


def length_of(scene, ra, him, la):
    from bvh_retarget import length
    return length(vsub(scene.hip_joint(ra, him, "L"), scene.his_feet["L"])) / la
