"""The cowgirl position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, MALE_BASE, Scene, WINDOW, Y, Z, build, contact, hands_behind_head, orient


# Cowgirl rest 1 (the upright ride): her palms on her thighs REST_ALONG from hip to knee, REST_UP off the bone, fingers
# turned REST_IN toward the middle and tipped up REST_TILT (their curl went 21 mm into her thighs); his hands on the
# outsides of her thighs REST_HIS along. Her knees are wide, so her thighs' tops face out: at 0.38 / 0.40 his forearms
# went 47 mm through her hands (2026-12-12), so hers are up by her hips and his toward her knees.
REST_ALONG, REST_UP, REST_IN, REST_TILT, REST_HIS = 0.2, 0.15, 0.4, 0.15, 0.55


# Riding, measured on GTA V's car loop (mini@prostitutes@sexnorm_veh sex_loop_prostitute / _male, 6 strokes in
# 4.77 s; 2026-12-10): her body rides nearly rigid (chest and head move 0.95-0.98 of her pelvis, in phase), her pelvis
# tilts only 2.2 degrees (forward at the top), her hands stay put (0.06), he lies still (0.05). Built rides with more
# wobble than that looked pulsing in game (the user, 2026-12-10).
@register("cowgirl")
class Cowgirl(Scene):
    """He lies on his back; she kneels astride his hips, facing him, leaning onto her hands on his chest, and
    rides: her knees stay planted, so her hips move on the arc her thighs allow (up and toward his head together),
    her body nearly rigid over them (as GTA V's ride); he lies almost still. Her hands are planted on his chest
    where her arms stay a little bent through the whole stroke; his hands are on her thighs."""
    looks = {"his": ("face", "pelvis"), "her": ("face", None)}
    # rest 1: her hands on her own thighs (the upright ride); gap: at the bottom her vulva this far out of his front
    # from his shaft's base (Order 46, 2026-12-15: 0 put the whole chain into her and out of her back in the game)
    # tilt: her pelvis tipped that much more forward than her lean gives (Order 61, 2026-12-15: her thighs go out
    # wider from her hips, off his; with 0 his hips went 18 mm (Cowgirl1) and 25 mm (Cowgirl2) into her knees, which
    # stopped 14-19 mm short of where they were planted)
    extra = {"ride": 0.05, "lean": 45.0, "rest": 0.0, "gap": 0.0, "tilt": 0.0}
    window = (WINDOW[0], 0.15)   # the top of her ride (the owner's lead, Order 46: the chain reaches 17 cm)
    contacts = Scene.STRADDLE   # her inner thighs on his, round his hips

    def prepare(self):
        # her knees, planted beside his waist; her hips on the arc they allow
        self.knee_along, self.knee_side, self.knee_h = 0.11, 0.28, 0.05
        self.z_low = 0.29
        self.hand_shift = 0.0
        self.chest_base = self.rest_on_back(self.rig_a, self._his_at)
        # at the bottom of her stroke she is all the way down on him: her knees and her low height are moved until
        # her vulva is on the base of his shaft (or `gap` out of his front from it)
        for _ in range(8):
            sa, sb = self.bodies(0.0)
            err = vsub(vadd(contact(sa, MALE_BASE), vmul(qrot(sa["pelvis"], Y), self.p["gap"])), contact(sb, FEMALE_VULVA))
            self.knee_along += dot(err, self.hd)
            self.z_low += err[2]
        # her hands: on his chest, moved along it (toward his head or his feet) the least that leaves her arms a
        # little bent at the top of the stroke, where her shoulders are furthest; then planted (never sliding)
        t_top = self.top_time()
        him, her = build(self.rig_a, self.his(t_top)), build(self.rig_b, self.her(t_top))
        reach = 0.95 * self.arm_reach(self.rig_b)
        for s, (target, _pole, _hand) in self._hand_places(him).items():
            d = vsub(target, her[2][self.rig_b.chains["arm" + s][0]])
            if length(d) > reach:   # |d - u * hd| = reach: the root nearest 0 (the least move)
                b = dot(d, self.hd)
                disc = b * b - (dot(d, d) - reach * reach)
                u = b if disc < 0 else (b - math.sqrt(disc) if b >= 0 else b + math.sqrt(disc))
                if abs(u) > abs(self.hand_shift):
                    self.hand_shift = u

    def _his_at(self, angle):
        self.chest_base = angle
        return self.his(0.0)

    def his(self, t):
        down = self.inn(t)          # 1 when she is all the way down
        hd, hl = self.hd, self.hl
        pelvis = self.bend(self.on_back, -2.0 * down)                       # a little up toward her
        chest = self.bend(self.on_back, self.chest_base + 0.5 * (self.wave(t, 50.0) - 0.5) + 1.0 * self.slow(t)
                          - 1.5 * self.jolt(t, 10.0))   # her landing
        head = self.look(self.bend(self.on_back, self.chest_base + 22.0 + 0.8 * (self.wave(t, 60.0) - 0.5)
                                   + 3.0 * self.jolt(t, 25.0)),
                         4.0 * self.slow(t, 1, 60.0))   # looking at her
        legs = {}
        for s, side in (("L", 0.14), ("R", -0.14)):
            out = 0.25 if s == "L" else -0.25
            toes = vadd(vadd(vmul(Z, math.cos(math.radians(35))), vmul(hd, -math.sin(math.radians(35)))),
                        vmul(hl, out))
            top = vadd(vmul(hd, math.cos(math.radians(35))), vmul(Z, math.sin(math.radians(35))))
            legs[s] = {"target": self.P(-0.10 - 0.85, side, 0.07), "pole": vadd(Z, vmul(hl, out)),
                       "foot": (toes, top)}
        return {"hips": self.P(-0.10, 0.0, 0.13 + 0.005 * down), "pelvis": pelvis, "chest": chest, "head": head,
                "legs": legs}

    def her(self, t):
        lift = 1.0 - self.inn(t)    # 0 all the way down, 1 at the top
        rise = 2.0 * lift - 1.0
        zm = self.z_low + self.p["ride"] * lift
        lean = self.p["lean"]
        # leaning over him, her pelvis tips forward with her (2 degrees more at the top, as GTA V's ride); her chest
        # and head ride with it nearly rigid
        pelvis = self.bend(self.upright, 0.8 * lean + self.p["tilt"] + 2.2 * rise)
        # landing on him, her chest and head bounce
        chest = self.bend(self.upright, lean + 0.8 * rise + 1.0 * self.slow(t, 1, 90.0) + 2.0 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.upright, lean + 5.0 + 1.0 * rise + 4.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 200.0))
        knees = {"L": self.P(self.knee_along, -self.knee_side, self.knee_h),
                 "R": self.P(self.knee_along, self.knee_side, self.knee_h)}
        return {"hips": self.knee_hips(self.rig_b, pelvis, knees["L"], h=zm), "pelvis": pelvis, "chest": chest,
                "head": head, "legs": self.kneeling_legs(self.rig_b, knees),
                "shoulders": (15.0, 6.0)}   # leaning on her hands

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        return self.his_arms(t, her), self.her_arms(t, him, her)

    def _hand_places(self, him):
        """Her hands' places on his chest (either side of the breastbone, moved toward his feet by hand_shift):
        {side: (target, pole, (fingers, palm))}.
        2026-12-12 the owner: her hand placement was off. In the game they were at his lower ribs, 25 cm out from his
        top spine bone (pairmeasure), above his chest there: only the curled fingertips met it, the far hand looked
        to float; and with the fingers out across his chest her wrists bent back 110-114 degrees. Now 17 cm out (the
        palms on him), the fingers toward his head, so the palms lie on his pecs: the wrists bend back 77-88 degrees.
        The wrists stay where they were: 10 cm and 20 cm up his chest put her fingertips on his chin as he looked
        at her (in the game; the hand reaches 18 cm past the wrist). Her middle fingertips stay 23 cm from his head
        and neck joints."""
        iw, _roots, pos = him
        ra = self.rig_a
        sp = ra.index["SKEL_Spine3"]
        front = qrot(qmul(iw[sp], R.qinv(ra.rot[sp])), Y)   # his chest's front: rest forward, turned as it is
        chest = vadd(pos[sp], vmul(front, 0.17))   # his chest's front and the hand's half thickness
        out_ = {}
        for s, side in (("L", -0.13), ("R", 0.13)):   # on his pecs
            out = vmul(self.hl, -1.0 if side < 0 else 1.0)
            target = vsub(vadd(vadd(chest, vmul(self.hl, side)), vmul(self.hd, 0.02)), vmul(self.hd, self.hand_shift))
            out_[s] = (target, vadd(vadd(vmul(out, 0.7), vmul(self.hd, -0.3)), vmul(Z, 0.7)),   # elbows out and up
                       (self.hd, vmul(Z, -1.0)))   # fingers toward his head
        return out_

    def her_arms(self, t, him, her):
        """Her hands planted on his chest (see prepare): they move only as his chest does. rest 1 (the upright ride):
        on her own thighs instead, palms down, fingers toward her knees, riding with them. 2026-12-12 the owner: on his
        chest they sat too high; the upright body reaches his chest only high up (at the top of the stroke the reach
        put them 7 cm toward his head) with the wrists bent back past their range."""
        if self.p.get("rest", 0.0) >= 0.5:
            _iw, _roots, pos = her
            rb = self.rig_b
            arms = {}
            for s in ("L", "R"):
                hip, knee = pos[rb.index["SKEL_%s_Thigh" % s]], pos[rb.index["SKEL_%s_Calf" % s]]
                along = unit(vsub(knee, hip))
                on = vadd(hip, vmul(vsub(knee, hip), REST_ALONG))
                out = self.outward(on)
                up = unit(vsub(Z, vmul(along, dot(Z, along))))   # the thigh's own top (it slopes as she kneels)
                target = vadd(on, vmul(up, REST_UP))                     # the thigh's radius and the palm's
                arms[s] = {"target": target, "pole": vadd(vmul(out, 1.4), vmul(up, 0.3)),
                           "hand": (unit(vadd(vadd(along, vmul(out, -REST_IN)), vmul(up, REST_TILT))), vmul(up, -1.0)),
                           "grip": 4.0}
            return arms
        return {s: {"target": tg, "pole": pole, "hand": hand, "grip": 10.0}
                for s, (tg, pole, hand) in self._hand_places(him).items()}

    def his_arms(self, t, her):
        """His hands on the outsides of her thighs, near her hips, palms on them and fingers up: from outside, his
        forearms stay out of her thighs (on top of them, reached from below, they went 6 cm through)."""
        _iw, _roots, pos = her
        rb = self.rig_b
        arms = {}
        for s, hs in (("L", "R"), ("R", "L")):   # his left hand on her right thigh (both on his left)
            out = vmul(self.hl, 1.0 if s == "L" else -1.0)
            hip, knee = pos[rb.index["SKEL_%s_Thigh" % hs]], pos[rb.index["SKEL_%s_Calf" % hs]]
            on = vadd(hip, vmul(vsub(knee, hip), REST_HIS if self.p.get("rest", 0.0) >= 0.5 else 0.40))
            target = vadd(on, vadd(vmul(out, 0.105), vmul(Z, 0.03)))   # the thigh's radius and the palm's (0.115 hovered)
            arms[s] = {"target": target, "pole": vadd(out, vmul(Z, -0.8)),
                       "hand": (vadd(Z, vmul(self.hd, -0.4)), vmul(out, -1.0)), "grip": 35.0}
        return arms

    def summary(self):
        return ("knees %.2f m toward his head from the middle, her hips %.2f m above the surface at the bottom, her "
                "hands moved %+.2f m toward his feet" % (self.knee_along, self.z_low, self.hand_shift))


@register("reversecowgirl")
class ReverseCowgirl(Cowgirl):
    """Cowgirl the other way round: she kneels astride his hips facing his feet, leaning forward, her hands on his
    knees, and rides as in Cowgirl (her knees planted outside his thighs, her hips on the arc they allow, her body
    nearly rigid over them); he lies almost still, legs together, his hands behind his head (her hips are beyond his
    reach)."""

    def his(self, t):
        """Lying still, legs together and nearly straight (bent, his knees rose into her thighs)."""
        spec = Cowgirl.his(self, t)
        leg = self.rig_a.length[self.rig_a.chains["legL"][1]] + self.rig_a.length[self.rig_a.chains["legL"][2]]
        for s, side in (("L", 0.08), ("R", -0.08)):
            spec["legs"][s]["target"] = self.P(-0.10 - 0.975 * leg, side, 0.07)
        return spec
    looks = {"his": ("bottom", "pelvis")}   # she faces away
    extra = {"ride": 0.03, "lean": 30.0, "gap": 0.0}   # gap: as Cowgirl's
    contacts = Scene.STRADDLE

    def prepare(self):
        self.face = vmul(self.hd, -1.0)                 # her way: toward his feet
        self.facing = orient(self.face, Z)              # her left is hl
        self.knee_along, self.knee_side, self.knee_h = -0.30, 0.31, 0.05   # outside his thighs
        self.z_low = 0.29
        self.chest_base = self.rest_on_back(self.rig_a, self._his_at)
        for _ in range(10):
            sa, sb = self.bodies(0.0)
            err = vsub(vadd(contact(sa, MALE_BASE), vmul(qrot(sa["pelvis"], Y), self.p["gap"])), contact(sb, FEMALE_VULVA))
            self.knee_along += dot(err, self.hd)
            self.z_low += err[2]

    def her(self, t):
        lift = 1.0 - self.inn(t)
        rise = 2.0 * lift - 1.0
        zm = self.z_low + self.p["ride"] * lift
        lean = self.p["lean"]
        pelvis = self.bend(self.facing, 0.8 * lean + 2.2 * rise)
        chest = self.bend(self.facing, lean + 0.8 * rise + 1.0 * self.slow(t, 1, 90.0) + 2.0 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.facing, lean - 5.0 + 1.0 * rise + 4.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 200.0))
        knees = {"L": self.P(self.knee_along, self.knee_side, self.knee_h),
                 "R": self.P(self.knee_along, -self.knee_side, self.knee_h)}
        return {"hips": self.knee_hips(self.rig_b, pelvis, knees["L"], h=zm, behind=False), "pelvis": pelvis,
                "chest": chest, "head": head, "legs": self.kneeling_legs(self.rig_b, knees, facing=self.face),
                "shoulders": (10.0, 4.0)}

    def arms(self, t, him, her):
        """Her hands on his knees, his behind his head."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        her_arms, his_arms = {}, {}
        for s in "LR":   # her left and his left are both on hl
            hip, knee = ph[ra.index["SKEL_%s_Thigh" % s]], ph[ra.index["SKEL_%s_Calf" % s]]
            on = vadd(hip, vmul(vsub(knee, hip), 0.90))   # on his knees: ahead of her own thighs
            out = self.outward(on)
            her_arms[s] = {"target": vadd(on, vmul(Z, 0.08)),
                           "pole": vadd(vadd(vmul(out, 0.6), vmul(self.hd, 0.4)), vmul(Z, 0.3)),
                           "hand": (vadd(self.face, vmul(out, 0.2)), vmul(Z, -1.0)), "grip": 20.0}
        return hands_behind_head(self, him), her_arms

    def summary(self):
        return "her knees %.2f m along, her hips %.2f m above the surface at the bottom" % (self.knee_along, self.z_low)
