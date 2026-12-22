"""The carlapreverse position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, HIP_HOLD, HOLD_GRIP, MALE_BASE, Scene, Z, contact
from .common_car import CarScene


DASH_GRIP = -8.0     # carlapreverse hold=2: her fingers straightened a little, flat on the dashboard (at 4: 16 mm into it)


# a car scene (not built by setup.py yet: an offline mock-up, the cabin's numbers assumed)
@register("carlapreverse")
class CarLapReverse(CarScene):
    """In the driver's seat, slid back: he sits back on it, his hands on her hips; she sits in his lap facing forward,
    astride his thighs, her feet on the floor outside his, leaning forward with her hands on the steering wheel (at
    10 and 2; hold=1: on her own knees; hold=2: on the dashboard either side of the wheel), and rides: up and down on her feet (her feet planted, her knees giving), her
    vulva `up` m up his shaft at the bottom (as lotus)."""
    looks = {"his": ("bottom", None)}   # she faces away
    # fs: her ankles from the seat's middle line (his: 0.13); feet: how far ahead of her hip joints; kout, eout: her
    # knees' and elbows' way out (knees out 1.0: her right knee went 46 mm into the console; 0.5: 39 mm into his
    # thigh; elbows out 1.0: her left one at the door); lean: her chest forward (34: her head at the roof)
    # dashat, dashout: hold=2's palms on the dashboard's top, dashat m in from its edge and dashout m out from the
    # wheel's middle line (Order 61, 2026-12-15: on the Windsor's wheel at 10 and 2 her forearm went through its rim
    # in the game, the builder's rim 7 mm clear of it; on the dashboard her arms keep 41 mm and more off the rim,
    # elbows out 0.6)
    extra = dict(CarScene.extra, slide=0.22, recline=6.0, ride=0.035, lean=40.0, up=0.07, fs=0.23, feet=0.42,
                 hold=0.0, strokes=6.0, kout=0.6, eout=0.2, dashat=0.02, dashout=0.30)
    # her thighs along his (her lap on his, to his knees); her bottom on his lower belly
    contacts = Scene.STRADDLE | frozenset({("belly", "hips"), ("L knee", "L thigh"), ("R knee", "R thigh")})
    holds = frozenset({("her", s + " " + part, "wheel") for s in "LR" for part in ("fingers", "hand")})

    def car_prepare(self):
        self.his_chest = 30.0
        self.his_chest = self.lean_back(self.rig_a, lambda c: self.his(0.0, c), "driver")
        self.feet = None
        mid = self.her(self.p["seconds"] / (4 * self.p["strokes"]))
        hips_a = dot(vsub(mid["hips"], self.base), self.hd)
        self.feet = {s: self.P(hips_a + self.p["feet"], self.p["fs"] * (-1.0 if s == "L" else 1.0),
                               -self.p["surface"] + 0.09) for s in "LR"}   # planted (laid at mid stroke)

    def his(self, t, c=None):
        c = self.his_chest if c is None else c
        spec = self.seated(self.rig_a, "driver", c + 1.0 * self.slow(t) - 1.0 * self.jolt(t, 10.0),
                           head=-0.3 * c + 14.0 + 2.0 * self.jolt(t, 25.0), feet=0.70, spread=0.13)
        spec["pelvis"] = self.bend(spec["pelvis"], -1.5 * self.inn(t))
        return spec

    def her(self, t, him=None):
        him = him or self.his(t)
        lift = 1.0 - self.inn(t)
        rise = 2.0 * lift - 1.0
        lean = self.p["lean"]
        pelvis = self.bend(self.upright, 0.6 * lean + 2.5 * rise)
        want = vadd(contact(him, MALE_BASE), vmul(qrot(him["pelvis"], unit((0.0, 0.7, 0.7))), self.p["up"]))
        hips = vadd(vsub(want, qrot(pelvis, FEMALE_VULVA)), vmul(Z, self.p["ride"] * lift))
        chest = self.bend(self.upright, lean + 1.0 * rise + 1.0 * self.slow(t, 1, 90.0) + 2.0 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.upright, 0.35 * lean + 1.5 * rise + 3.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 200.0))   # looking ahead, out through the windscreen
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "shoulders": (14.0, 2.0)}
        legs = {}
        for s in "LR":
            out = vmul(self.hl, -1.0 if s == "L" else 1.0)   # her left is -hl
            at = self.feet[s] if self.feet else self.P(dot(vsub(hips, self.base), self.hd) + self.p["feet"],
                                                       dot(out, self.hl) * self.p["fs"], -self.p["surface"] + 0.09)
            legs[s] = {"target": at, "pole": unit(vadd(vadd(self.hd, vmul(Z, 0.4)), vmul(out, self.p["kout"]))),
                       # knees forward and out round his
                       "foot": (unit(vadd(self.hd, vmul(out, 0.1))), Z)}   # flat on the floor
        spec["legs"] = legs
        return spec

    def bodies(self, t):
        him = self.his(t)
        return him, self.her(t, him)

    def arms(self, t, him, her):
        """Her hands on the wheel's rim at 10 and 2, palms on its face, the fingers on round it along her forearms'
        line (hold=1: on her knees; hold=2: flat on the dashboard either side of the wheel, fingers forward and a
        little out); his on the sides of her hips (standing doggy's hold: both face hd)."""
        _a, _r, ph = him
        ib, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        hers, his = {}, {}
        pv = rb.index["SKEL_Pelvis"]
        turn_p = qmul(ib[pv], R.qinv(rb.rot[pv]))
        mid = vmul(vadd(pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_R_Thigh"]]), 0.5)
        for s in "LR":
            out = vmul(self.hl, -1.0 if s == "L" else 1.0)
            sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
            pole = unit(vadd(vadd(vmul(out, self.p["eout"]), vmul(Z, -0.8)), vmul(self.hd, -0.3)))   # elbows down
            if self.p["hold"] >= 1.5:
                p = self.p
                on = self.W(self.car(p["dashx"] + p["dashat"], dot(out, self.hl) * p["dashout"], p["dashtop"] + 0.012))
                palm = self.Wd((0.0, 0.0, -1.0))
                target, fingers = self.grip_on(rb, s, sh, on, palm, pole, way=unit(vadd(self.hd, vmul(out, 0.3))))
                hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": DASH_GRIP}
            elif self.p["hold"] >= 0.5:
                knee = pb[rb.index["SKEL_%s_Calf" % s]]
                on = vadd(knee, vmul(Z, 0.075))
                target, fingers = self.grip_on(rb, s, sh, on, vmul(Z, -1.0), pole)
                hers[s] = {"target": target, "pole": pole, "hand": (fingers, vmul(Z, -1.0)), "grip": 20.0}
            else:
                on, palm = self.wheel_grip(-60.0 if s == "L" else 60.0)
                target, fingers = self.grip_on(rb, s, sh, on, palm, pole)
                hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 40.0}
            # his palms on the sides of her hips (standing doggy's place on her pelvis), fingers on along his forearms
            # (standing doggy's fingers forward and down: his wrists bent 55-59 degrees sideways, his arms come up
            # from below here)
            x, y, z = HIP_HOLD
            on = vadd(mid, qrot(turn_p, (x * (-1.0 if s == "L" else 1.0), y, z)))
            sh = ph[ra.index["SKEL_%s_UpperArm" % s]]
            pole = unit(vadd(vadd(vmul(out, 0.4), vmul(self.hd, -0.6)), vmul(Z, -0.8)))
            target, fingers = self.grip_on(ra, s, sh, on, vmul(out, -1.0), pole)
            his[s] = {"target": target, "pole": pole, "hand": (fingers, vmul(out, -1.0)), "grip": HOLD_GRIP}
        return his, hers

    def summary(self):
        return "his chest %.0f degrees back; her feet %.2f m ahead of her hips, %.2f m apart; %s" % (
            self.his_chest, self.p["feet"], 2 * self.p["fs"], self.car_note())
