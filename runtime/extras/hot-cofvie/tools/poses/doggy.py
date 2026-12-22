"""The doggy position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, vadd, vmul, vsub
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PARTNER_ROCK, Scene, Z, build, contact


# Doggy: his wrists HIP_OUT m from her hip joints, HIP_WRAP degrees round from her side toward her back, his palms
# turned with it onto her hips (Order 61, 2026-12-15: on their sides, 17 degrees round, his hands stopped 3.3 to 3.9 cm
# short of them at the top of the stroke and his fingers went 20 mm into them; at 36 his arms reach with 3 degrees more
# lean and his fingers stay out)
HIP_OUT, HIP_WRAP = 0.136, 36.0


@register("doggy")
class Doggy(Scene):
    """She is on all fours (knees and hands planted, back about level, head up); he kneels upright behind her,
    knees between hers, hands on her hips, and thrusts: his hips swing forward and back on the arc his planted
    knees allow, his pelvis tucking as he goes in; she is rocked forward a little with each thrust."""
    looks = {"his": ("bottom", "pelvis")}
    # lean: his chest forward (degrees; Order 61, 2026-12-15: 12 left his hands 3.3 cm short of her hips at the top of
    # the stroke once she was moved 4 cm on, her_a)
    extra = {"stroke": 0.08, "arch": 12.0, "chest": -18.0, "lean": 15.0}

    def prepare(self):
        rb = self.rig_b
        self.rock = PARTNER_ROCK / (1.0 - PARTNER_ROCK) * self.p["stroke"]   # her travel with each thrust
        self.her_knees = {"L": self.P(0.0, -0.22, 0.05), "R": self.P(0.0, 0.22, 0.05)}   # her left: -hl
        # her chest a little raised; her hands planted where her nearly straight arms reach the surface ahead of her
        # shoulders (mid stroke): her shoulders are lower than her arms are long (raising her chest far enough for
        # straight, upright arms sways her back: VI's spine keeps its curve)
        self.her_chest, self.her_hands = self.p["chest"], None
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        pos = build(rb, self.her(t_mid))[2]
        self.her_hands = {}
        reach = 0.95 * self.arm_reach(rb)
        for s in "LR":
            sh = vsub(pos[rb.index["SKEL_%s_UpperArm" % s]], self.base)
            side = -0.18 if s == "L" else 0.18
            down, lat = sh[2] - 0.04, abs(side) - abs(dot(sh, self.hl))
            ahead = math.sqrt(max(0.0, reach * reach - down * down - lat * lat))
            self.her_hands[s] = self.P(dot(sh, self.hd) + ahead, side, 0.04)
        # his knees and the deepest point: moved until his shaft's base is on her vulva there
        self.knee_along, self.along_in = -0.35, -0.12
        for _ in range(40):
            her = self.her(0.0)
            him = self.his(0.0)
            err = vsub(contact(her, FEMALE_VULVA), contact(him, MALE_BASE))
            self.along_in += dot(err, self.hd)
            dx = max(0.05, self.along_in - self.knee_along)
            rise = dot(vsub(him["hips"], self.base), Z) - 0.05
            self.knee_along += 0.7 * err[2] * rise / dx

    def her(self, t):
        ph, inn = self.phase(t), self.inn(t)
        pelvis = self.bend(self.on_front, self.p["arch"] + 2.0 * inn)    # tipped: her bottom up
        hips = self.knee_hips(self.rig_b, pelvis, self.her_knees["L"],
                              along=0.03 + self.rock * inn + 0.008 * self.jolt(t, 4.0))
        chest = self.bend(self.on_front, self.her_chest + 3.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 2.5 * self.jolt(t, 8.0))
        # head up, forward; rocked after his thrust and bobbing (measured: 0.2 of his travel, 107 degrees early)
        head = self.look(self.bend(self.on_front, self.her_chest - 28.0 + 4.0 * (self.wave(t, 18.0) - 0.5)
                                   - 8.0 * (self.wave(t, -107.0) - 0.5) - 6.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 120.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_b, self.her_knees, inward=-0.05)}   # shins a little out
        if self.her_hands:
            spec["arms"] = {}
            for s, at in self.her_hands.items():
                out = self.outward(at)
                spec["arms"][s] = {"target": at, "pole": vadd(vmul(self.hd, -1.0), vmul(out, 0.5)),
                                   "hand": (vadd(self.hd, vmul(out, 0.15)), vmul(Z, -1.0)), "grip": FLAT}
        return spec

    def his(self, t):
        ph, inn = self.phase(t), self.inn(t)
        pelvis = self.bend(self.upright, 8.0 - 10.0 * inn)                   # tucks as he goes in
        knees = {"L": self.P(self.knee_along, -0.11, 0.05), "R": self.P(self.knee_along, 0.11, 0.05)}   # his left: -hl
        # his hips travel the stroke plus her rock (she moves with him); his chest and head lead (measured)
        hips = self.knee_hips(self.rig_a, pelvis, knees["L"],
                              along=self.along_in - (self.p["stroke"] + self.rock) * (1.0 - inn))
        lean = self.p["lean"]
        chest = self.bend(self.upright, lean + 6.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.upright, lean + 20.0 + 6.0 * (self.wave(t, -50.0) - 0.5) + 3.0 * self.jolt(t, 10.0)),
                         -4.0 * self.slow(t, 1, 150.0))   # looking down at her
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_a, knees)}

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        """His hands on her hips, high on their sides (HIP_WRAP round from her side toward her back), the palms on
        them and the fingers forward and down around them."""
        _iw, _roots, pos = her
        rb = self.rig_b
        arms = {}
        a = math.radians(HIP_WRAP)
        for s in "LR":   # his left hand on her left hip (both face hd)
            hip = pos[rb.index["SKEL_%s_Thigh" % s]]
            out = self.outward(hip)
            on = vadd(vmul(out, math.cos(a)), vmul(Z, math.sin(a)))     # out of her hip, where the hand is
            down = vsub(vmul(out, math.sin(a)), vmul(Z, math.cos(a)))   # down her side from there
            # outside her hips (their radius and the palm's): at 8 cm his forearms went 4 cm into them
            arms[s] = {"target": vadd(hip, vmul(on, HIP_OUT)),
                       "pole": vadd(vadd(out, vmul(self.hd, -0.5)), vmul(Z, -0.3)),
                       "hand": (vadd(vmul(self.hd, 0.6), vmul(down, 0.4)), vmul(on, -1.0)), "grip": 35.0}
        return arms, None

    def summary(self):
        return "his knees %.2f m along, deepest at %.2f; her chest %.0f degrees" % (self.knee_along, self.along_in,
                                                                                     self.her_chest)
