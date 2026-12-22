"""The standingcarry position(s) of the pose builder (see poses/__init__.py)."""
import math
from gtav_retarget import qrot
from bvh_retarget import unit, vadd, vmul, vsub
from . import register
from .common import CARRY_HOLD, FEMALE_VULVA, MALE_BASE, SH_DROOP, SH_ELBOW_DOWN, SH_FRONT, SH_GRIP, SH_IN, SH_UP, Scene, Z, contact, orient


# Order 50: for a scene pack (packs/more_positions)
@register("standingcarry")
class StandingCarry(Scene):
    """Standing carry: he stands, feet apart, knees a little bent, leaning back to hold her up; she is held facing
    him, her legs round his waist (knees beside it, shins crossed behind him), her hands on his shoulders; he lifts and
    lowers her along his shaft's line (`stroke` m), his hands on her waist, and tucks his hips up into her."""
    looks = {"his": ("face", None), "her": ("face", None)}
    extra = {"stroke": 0.07, "at": 0.30, "depth": 0.04, "lean": 10.0, "strokes": 5.0, "punch": 0.5, "shaft": 50.0,
             "herlean": 8.0}
    contacts = Scene.STRADDLE

    def prepare(self):
        ra = self.rig_a
        self.face = vmul(self.hd, -1.0)                  # her way: toward him
        self.facing = orient(self.face, Z)               # her left is hl
        leg = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        self.feet = {"L": self.P(-0.07, -0.17, 0.085), "R": self.P(-0.07, 0.17, 0.085)}   # his left is -hl
        self.his_h = 0.085 + math.sqrt((0.93 * leg) ** 2 - 0.07 ** 2 - 0.08 ** 2)

    def his(self, t):
        inn = self.inn(t)
        pelvis = self.bend(self.upright, -6.0 - 6.0 * inn)          # tucking up into her
        chest = self.bend(self.upright, -self.p["lean"] + 2.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t))
        head = self.look(self.bend(self.upright, 14.0 + 3.0 * (self.wave(t, -50.0) - 0.5) + 2.0 * self.jolt(t, 12.0)),
                         3.0 * self.slow(t, 1, 150.0))
        hips = self.P(0.015 * inn, 0.0, self.his_h - 0.02 * (1.0 - inn))   # his knees give as he lowers her
        legs = {s: {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)), "foot": (self.hd, Z)} for s, at in self.feet.items()}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def shaft_line(self, him):
        a = math.radians(self.p["shaft"])
        return qrot(him["pelvis"], (0.0, math.cos(a), math.sin(a)))

    def her(self, t, him):
        inn = self.inn(t)
        lift = 1.0 - inn
        target = vadd(contact(him, MALE_BASE), vmul(self.shaft_line(him), self.p["depth"] + self.p["stroke"] * lift))
        pelvis = self.bend(self.facing, -22.0 + 6.0 * lift)     # tipped back, her vulva toward him
        chest = self.bend(self.facing, self.p["herlean"] + 2.0 * (self.wave(t, 15.0) - 0.5) + 1.0 * self.slow(t, 1, 90.0)
                          + 1.5 * self.jolt(t, 10.0))
        head = self.look(self.bend(self.facing, self.p["herlean"] - 6.0 + 3.0 * self.jolt(t, 20.0)), 4.0 * self.slow(t, 1, 200.0))
        spec = {"hips": vsub(target, qrot(pelvis, FEMALE_VULVA)), "pelvis": pelvis, "chest": chest, "head": head}
        legs = {}
        for s, side in (("L", 1.0), ("R", -1.0)):        # her left is hl
            out = vmul(self.hl, side)
            hip = self.hip_joint(self.rig_b, spec, s)
            # thighs round his waist (knees beside it), shins behind him, ankles crossing
            thigh = vadd(vadd(vmul(out, 0.62), vmul(self.face, 0.75)), vmul(Z, 0.12))
            shin = vadd(vadd(vmul(self.face, 0.70), vmul(out, -0.62)), vmul(Z, -0.38))
            legs[s] = self.leg(self.rig_b, spec, s, thigh, shin, pole=vadd(out, Z))
        spec["legs"] = legs
        return spec

    def bodies(self, t):
        him = self.his(t)
        return him, self.her(t, him)

    def arms(self, t, him, her):
        """Her hands on the fronts of his shoulders (as lotus); his on the sides of her waist, fingers round toward
        her back, holding her up (under her buttocks, his forearms went 85 mm through her thighs round his waist)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        hers, his = {}, {}
        for s in "LR":
            her_side = vmul(self.hl, 1.0 if s == "L" else -1.0)        # her left is hl
            sh = ph[ra.index["SKEL_%s_UpperArm" % ("R" if s == "L" else "L")]]
            hers[s] = {"target": vadd(sh, vadd(vmul(Z, SH_UP), vmul(self.face, -SH_FRONT))),
                       "pole": vadd(vadd(her_side, vmul(Z, -SH_ELBOW_DOWN)), vmul(self.face, -0.3)),
                       "hand": (unit(vadd(vadd(self.face, vmul(Z, -SH_DROOP)), vmul(her_side, -SH_IN))), vmul(Z, -1.0)),
                       "grip": SH_GRIP}
            his_side = vmul(self.hl, -1.0 if s == "L" else 1.0)        # his left is -hl
            at = vadd(vadd(pb[rb.index["SKEL_Spine0"]], vmul(his_side, CARRY_HOLD[0])), vmul(self.face, CARRY_HOLD[1]))
            his[s] = {"target": at, "pole": vadd(his_side, vmul(Z, -0.6)),
                      "hand": (vadd(vmul(self.face, -1.0), vmul(Z, 0.2)), vmul(his_side, -1.0)), "grip": 30.0}
        return his, hers

    def summary(self):
        return "his hips %.2f m up; her vulva %.3f m up his shaft at the deepest, %.3f at the top" % (
            self.his_h, self.p["depth"], self.p["depth"] + self.p["stroke"])
