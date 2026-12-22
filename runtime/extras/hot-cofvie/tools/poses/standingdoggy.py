"""The standingdoggy position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, FLAT, HIP_HOLD, HOLD_GRIP, HOLD_WAY, MALE_BASE, PALM_AT, PARTNER_ROCK, Scene, Z, build, contact


@register("standingdoggy")
class StandingDoggy(Scene):
    """Standing from behind: she stands bent over at the hips, back arched, her hands on her lower thighs, head up;
    he stands behind her, feet wider than hers, knees bent to her height, his hands on her hips, and thrusts (her
    bottom keeps him `gap` short of full depth); she is rocked forward a little with each thrust (her feet stay, her
    knees give)."""
    looks = {"his": ("bottom", "pelvis")}
    extra = {"stroke": 0.08, "at": 0.30, "bend": 70.0, "gap": 0.04}

    def prepare(self):
        rb = self.rig_b
        self.rock = PARTNER_ROCK / (1.0 - PARTNER_ROCK) * self.p["stroke"]
        # her feet inside his: his knees bend forward past her legs, not into her calves
        self.her_feet = {"L": self.P(0.12, -0.12, 0.085), "R": self.P(0.12, 0.12, 0.085)}   # her left is -hl
        leg = rb.length[rb.chains["legL"][1]] + rb.length[rb.chains["legL"][2]]
        self.her_h = 0.085 + math.sqrt((0.95 * leg) ** 2 - 0.10 ** 2 - 0.07 ** 2)
        self.his_feet = None
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        him = self.his(t_mid, self.her(t_mid))
        hip_along = dot(vsub(him["hips"], self.base), self.hd)
        self.his_feet = {"L": self.P(hip_along - 0.06, -0.30, 0.085), "R": self.P(hip_along - 0.06, 0.30, 0.085)}

    def her(self, t):
        ph, inn = self.phase(t), self.inn(t)
        pelvis = self.bend(self.upright, 45.0 + 2.0 * inn)    # arched: her bottom up and back, her vulva toward him
        chest = self.bend(self.upright, self.p["bend"] + 3.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 2.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.upright, self.p["bend"] - 55.0 + 4.0 * (self.wave(t, 18.0) - 0.5)
                                   - 6.0 * (self.wave(t, -107.0) - 0.5) - 6.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 120.0))
        hips = self.P(0.02 + self.rock * inn + 0.008 * self.jolt(t, 4.0), 0.0, self.her_h)
        legs = {s: {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)), "foot": (self.hd, Z)}
                for s, at in self.her_feet.items()}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs,
                "shoulders": (18.0, 4.0)}   # reaching down to her thighs (without, her hands stopped 3 cm short)

    def his(self, t, her):
        ph, inn = self.phase(t), self.inn(t)
        pelvis = self.bend(self.upright, 6.0 - 9.0 * inn)
        # from behind her bottom keeps him `gap` short of the deepest point (at full depth his belly went 7.5 cm
        # into it)
        hips = vsub(vsub(contact(her, FEMALE_VULVA), qrot(pelvis, MALE_BASE)),
                    vmul(self.hd, self.p["gap"] + self.p["stroke"] * (1.0 - inn)))
        chest = self.bend(self.upright, 10.0 + 6.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.upright, 32.0 + 6.0 * (self.wave(t, -50.0) - 0.5) + 3.0 * self.jolt(t, 10.0)),
                         -4.0 * self.slow(t, 1, 150.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        if self.his_feet:
            spec["legs"] = {s: {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)), "foot": (self.hd, Z)}
                            for s, at in self.his_feet.items()}
        return spec

    def bodies(self, t):
        her = self.her(t)
        return self.his(t, her), her

    def arms(self, t, him, her):
        """Her hands on her lower thighs (her knees are beyond her reach bent over), his on the sides of her hips."""
        _b, _q, pb = her
        rb = self.rig_b
        his, hers = {}, {}
        ib, _rb, _pb = her
        pv = rb.index["SKEL_Pelvis"]
        turn_p = qmul(ib[pv], R.qinv(rb.rot[pv]))                     # her pelvis's turn
        mid = vmul(vadd(pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_R_Thigh"]]), 0.5)
        for s in "LR":   # both face hd: his left and hers are both -hl
            hip = pb[rb.index["SKEL_%s_Thigh" % s]]
            out = self.outward(hip)
            # his palm on the side of her pelvis over the hip bone (HIP_HOLD in her pelvis's frame), fingers round
            # it toward her front; the wrist a palm's length back from there (aimed at the wrist, beside her hip
            # joint, the hand hung in the air in front of her hip, fingers clawed: seen in the game)
            x, y, z = HIP_HOLD
            on = vadd(mid, qrot(turn_p, (x * (-1.0 if s == "L" else 1.0), y, z)))
            fingers = unit(vadd(vmul(self.hd, HOLD_WAY[0]), vmul(Z, -HOLD_WAY[1])))
            palm = vmul(out, -1.0)
            his[s] = {"target": vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1])),
                      "pole": vadd(vadd(vmul(out, 0.6), vmul(self.hd, -0.6)), vmul(Z, -0.6)),
                      "hand": (fingers, palm), "grip": HOLD_GRIP}
            # her palm flat on the front of her lower thigh (THIGH_REST: along the thigh, out from its axis), fingers
            # down along it and a little in, barely curled; the wrist a palm's length up from there (the wrist aimed
            # by her knee with a 30-degree grip clawed at the inside of the knee: the user's screenshot)
            knee, hj = pb[rb.index["SKEL_%s_Calf" % s]], pb[rb.index["SKEL_%s_Thigh" % s]]
            along, off = THIGH_REST
            front = unit(vsub(self.hd, vmul(unit(vsub(knee, hj)), dot(self.hd, unit(vsub(knee, hj))))))
            on = vadd(vadd(hj, vmul(vsub(knee, hj), along)), vmul(front, off))
            fingers = unit(vadd(unit(vsub(knee, hj)), vmul(out, -THIGH_IN)))
            palm = vmul(front, -1.0)
            hers[s] = {"target": vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1])),
                       "pole": vadd(vadd(out, vmul(self.hd, -0.4)), vmul(Z, 0.3)),
                       "hand": (fingers, palm), "grip": THIGH_GRIP}
        return his, hers

    def summary(self):
        return "her hips %.2f m up" % self.her_h


@register("bentover")
class BentOver(StandingDoggy):
    """Bent over a bed (or sofa, bench; `top` its height): she stands at it facing it, bent forward at the hips, her
    hands planted on it; he stands behind her, his hands on her hips, and thrusts, as standing doggy."""
    extra = dict(StandingDoggy.extra, head="back", at=0.45, bend=88.0, top=0.55)
    EDGE = 0.32   # the furniture's front edge from her hip joints, ahead of her toes

    def prepare(self):
        StandingDoggy.prepare(self)
        self.set_edge(self.EDGE, top=-1.0 + self.p["top"], floor=self.surf)
        # her hands: on the top ahead of her shoulders, where her nearly straight arms reach it (mid stroke)
        rb = self.rig_b
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        pos = build(rb, self.her(t_mid))[2]
        reach = BO_REACH * self.arm_reach(rb)
        self.her_hands = {}
        for s in "LR":
            sh = pos[rb.index["SKEL_%s_UpperArm" % s]]
            drop = sh[2] - (self.edge_top + 0.05)
            ahead = math.sqrt(max(0.0, reach * reach - min(drop, reach) ** 2))
            at = vadd(sh, vmul(self.hd, ahead))
            self.her_hands[s] = (at[0], at[1], self.edge_top + 0.05)
            self.elbows_back = BO_BACK * min(1.0, ahead / (0.5 * reach))   # straight down to a low top: out, up

    def arms(self, t, him, her):
        his, _hers = StandingDoggy.arms(self, t, him, her)
        hers = {}
        for s, at in self.her_hands.items():
            out = self.outward(at)
            e = self.elbows_back
            hers[s] = {"target": at, "pole": vadd(vadd(vmul(out, 0.6), vmul(Z, 0.3 - 0.6 * e)), vmul(self.hd, -e)),
                       "hand": (unit(vadd(self.hd, vmul(out, 0.25))), vmul(Z, -1.0)), "grip": FLAT}
        return his, hers

    def summary(self):
        return "her hips %.2f m up, her hands on the top %.2f m up" % (self.her_h, self.p["top"])


BO_REACH, BO_BACK = 0.97, 0.5   # bent over: her arms' reach to the top; her elbows back toward her hips, the more the
#   further ahead her hands are (at 0.92 with her elbows out and up her wrists bent back 74-85 degrees; on a low top,
#   0.45 m, her straight arms only just reach it, straight down)


THIGH_REST, THIGH_IN, THIGH_GRIP = (0.62, 0.075), 0.3, 10.0   # standing doggy: her palm on her thigh, fingers in
