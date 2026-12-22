"""The standingface position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import CARRY_HOLD, FEMALE_VULVA, MALE_BASE, PARTNER_ROCK, SH_DROOP, SH_ELBOW_DOWN, SH_FRONT, SH_GRIP, SH_IN, SH_UP, Scene, Z, bisect, contact, orient
from .common_car import CarScene


# Order 62: more for it
@register("standingface")
class StandingFace(Scene):
    """Standing face to face (Order 62, 2026-12-15): both stand facing each other; she stands on the ball of her right
    foot (`toe` m up), her left leg lifted round his hip (the thigh forward and out toward him, `lift` up, the calf
    hanging behind his hip), her hands on the fronts of his shoulders (the carry's); he stands wide (`fw` m out, his
    knees out and bent to her height), his right hand under her lifted thigh near the knee (`under_at` of it from her
    hip), his left on her lower back (the carry's), and thrusts along his shaft's line (`shaft` degrees from his front
    toward his up), her vulva `depth` m up it at the deepest; she is rocked a little."""
    looks = {"his": ("face", None), "her": ("face", None)}
    # her height: her standing leg `reach` of its length from hip joint to ankle; fin: her standing foot in under her
    # (his knees out of her leg); sback, sin: her hanging calf back toward him and in behind him; ptw, epo, epd: his
    # palm under her thigh turned out, his elbow out and down (under it, flat, his wrist twisted 125 degrees)
    extra = {"stroke": 0.06, "at": 0.30, "depth": 0.04, "strokes": 5.0, "punch": 0.5, "shaft": 35.0, "tilt": -18.0,
             "lean": 4.0, "herlean": -4.0, "her_along": 0.24, "tuck": 8.0, "lift": 0.2, "under_at": 0.85, "toe": 0.08,
             "reach": 0.97, "sback": 0.5, "sin": 0.15, "fw": 0.30, "kout": 0.8, "ptw": 0.8, "epo": 1.5, "epd": 0.8,
             "fin": 0.08}

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        self.face = vmul(self.hd, -1.0)                  # her way: toward him
        self.facing = orient(self.face, Z)               # her left is hl
        self.his_feet = self.her_foot = None
        self.tiptoe = self.p["toe"]
        la = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        lb = rb.length[rb.chains["legL"][1]] + rb.length[rb.chains["legL"][2]]
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        self.her_h = 0.9

        def her_reach(h):
            self.her_h = h
            hb = self.hip_joint(rb, self.her(t_mid), "R")
            return (hb[2] - (self.surf + 0.085 + self.tiptoe)) / lb
        self.her_h = bisect(her_reach, 0.5, 1.2, self.p["reach"])
        hb = self.hip_joint(rb, self.her(t_mid), "R")
        self.her_foot = vadd(self.P(dot(vsub(hb, self.base), self.hd), dot(vsub(hb, self.base), self.hl) + self.p["fin"],
                                    0.085 + self.tiptoe), vmul(self.face, -0.02))
        him = self.his(t_mid, self.her(t_mid))   # his feet planted under his hips at mid stroke, his knees giving
        hip_a = dot(vsub(self.hip_joint(ra, him, "L"), self.base), self.hd)
        fw = self.p["fw"]
        self.his_feet = {"L": self.P(hip_a - 0.02, -fw, 0.085), "R": self.P(hip_a - 0.02, fw, 0.085)}
        self.his_use = length(vsub(self.hip_joint(ra, him, "L"), self.his_feet["L"])) / la

    def shaft_line(self, pelvis):
        a = math.radians(self.p["shaft"])
        return qrot(pelvis, (0.0, math.cos(a), math.sin(a)))

    def her(self, t):
        inn = self.inn(t)
        rock = 0.4 * PARTNER_ROCK / (1.0 - 0.4 * PARTNER_ROCK) * self.p["stroke"]
        pelvis = self.bend(self.facing, self.p["tilt"] + 3.0 * inn)          # tipped back: her vulva toward him
        chest = self.bend(self.facing, self.p["herlean"] + 2.0 * (self.wave(t, 15.0) - 0.5) + 1.0 * self.slow(t, 1, 90.0)
                          + 1.5 * self.jolt(t, 10.0))
        head = self.look(self.bend(self.facing, self.p["herlean"] - 6.0 + 3.0 * self.jolt(t, 20.0)), 4.0 * self.slow(t, 1, 200.0))
        hips = vadd(self.P(self.p["her_along"], 0.0, self.her_h), vmul(self.face, -rock * inn))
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
        pelvis = self.bend(self.upright, 0.5 * self.p["tilt"] - self.p["tuck"] * inn)   # tucking up into her
        base = vsub(contact(her, FEMALE_VULVA), vmul(self.shaft_line(pelvis), self.p["depth"] + self.p["stroke"] * (1.0 - inn)))
        hips = vsub(base, qrot(pelvis, MALE_BASE))
        chest = self.bend(self.upright, self.p["lean"] + 2.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t))
        head = self.look(self.bend(self.upright, 14.0 + 3.0 * (self.wave(t, -50.0) - 0.5) + 2.0 * self.jolt(t, 12.0)),
                         3.0 * self.slow(t, 1, 150.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        if self.his_feet:
            spec["legs"] = {}
            for s, at in self.his_feet.items():
                out = vmul(self.hl, -1.0 if s == "L" else 1.0)   # his left is -hl
                spec["legs"][s] = {"target": at, "pole": vadd(vadd(self.hd, vmul(Z, 0.2)), vmul(out, self.p["kout"])),
                                   "foot": (unit(vadd(self.hd, vmul(out, 0.3))), Z)}
        return spec

    def bodies(self, t):
        her = self.her(t)
        return self.his(t, her), her

    def arms(self, t, him, her):
        """Her hands on the fronts of his shoulders (the carry's); his right hand under her lifted thigh near the knee,
        the palm up and turned out, the fingers on along his forearm; his left on her lower back (the carry's)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        hers, his = {}, {}
        for s in "LR":
            her_side = vmul(self.hl, 1.0 if s == "L" else -1.0)
            sh = ph[ra.index["SKEL_%s_UpperArm" % ("R" if s == "L" else "L")]]
            hers[s] = {"target": vadd(sh, vadd(vmul(Z, SH_UP), vmul(self.face, -SH_FRONT))),
                       "pole": vadd(vadd(her_side, vmul(Z, -SH_ELBOW_DOWN)), vmul(self.face, -0.3)),
                       "hand": (unit(vadd(vadd(self.face, vmul(Z, -SH_DROOP)), vmul(her_side, -SH_IN))), vmul(Z, -1.0)),
                       "grip": SH_GRIP}
        hip, knee = pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_L_Calf"]]
        along = unit(vsub(knee, hip))
        under = unit(vsub(vmul(Z, -1.0), vmul(along, -along[2])))
        side_out = unit(vsub(self.hl, vmul(along, dot(self.hl, along))))
        palm = unit(vadd(vmul(under, -1.0), vmul(side_out, -self.p["ptw"])))
        on = vsub(vadd(hip, vmul(vsub(knee, hip), self.p["under_at"])), vmul(palm, 0.085))
        pole = unit(vadd(vmul(self.hl, self.p["epo"]), vmul(Z, -self.p["epd"])))   # his right is hl
        target, fingers = CarScene.grip_on(self, ra, "R", ph[ra.index["SKEL_R_UpperArm"]], on, palm, pole)
        his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 30.0}
        his_side = vmul(self.hl, -1.0)
        at = vadd(vadd(pb[rb.index["SKEL_Spine0"]], vmul(his_side, CARRY_HOLD[0])), vmul(self.face, CARRY_HOLD[1]))
        his["L"] = {"target": at, "pole": vadd(his_side, vmul(Z, -0.6)),
                    "hand": (vadd(vmul(self.face, -1.0), vmul(Z, 0.2)), vmul(his_side, -1.0)), "grip": 30.0}
        return his, hers

    def summary(self):
        return "her hips %.2f m up, on her toes %.3f m; his legs %.0f %% of their length; her vulva %.3f m up his shaft " \
               "at the deepest" % (self.her_h, self.tiptoe, 100 * self.his_use, self.p["depth"])
