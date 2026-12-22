"""The carlap position(s) of the pose builder (see poses/__init__.py)."""
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FEMALE_VULVA, MALE_BASE, PALM_AT, SH_DROOP, SH_ELBOW_DOWN, SH_FRONT, SH_GRIP, SH_IN, SH_UP, Scene, Z, contact, elbow_at, orient
from .common_car import BACKREST, CarScene, HEADREST


# a car scene (not built by setup.py yet: an offline mock-up, the cabin's numbers assumed)
@register("carlap")
class CarLap(CarScene):
    """In the driver's seat, slid back and reclined: he sits back on it, his hands on her waist; she kneels astride his
    lap facing him, her knees on the cushion beside his hips and her shins along it beside his thighs, leaning onto
    him with her head beside his (`tilt`: toward the car's middle, where the roof is highest), her hands on the sides
    of his headrest (hold=1: on his shoulders), and rides: her hips on the arc her planted knees allow, as in cowgirl,
    a short ride under the roof."""
    looks = {"his": ("face", "chest"), "her": ("face", None)}
    # slouch: his hips forward along the cushion (her knees go beside them, in front of the seat back)
    # slouch: his hips forward along the cushion (her knees go beside them, in front of the seat back); ks, kh: her
    # knees from the seat's middle line and over the cushion (on the seat's side bolsters); hold 0: her hands on his
    # headrest (her forearms then went 26-37 mm into his chest); up: her vulva up his shaft at the bottom of her ride,
    # as lotus (on its base, up=0, her thighs went 71 mm into his hips; at 0.09 38 mm, her head 45 mm under the
    # roof: a roof 1.00 m over the cushion took it 14 mm into it); fup: his fingers' rise round her back (lotus 0.2:
    # his wrists bent 44 degrees sideways). Offline, 2026-12-14.
    extra = dict(CarScene.extra, slide=0.20, recline=14.0, ride=0.035, lean=36.0, tilt=18.0, ks=0.27, kh=0.08,
                 hold=1.0, slouch=0.10, up=0.09, fup=0.5)
    contacts = Scene.STRADDLE   # her inner thighs on his, round his hips

    def car_prepare(self):
        self.face = vmul(self.hd, -1.0)
        self.facing = orient(self.face, Z)              # her: facing him (her left is hl: the car's middle)
        self.his_chest = 30.0
        self.his_chest = self.lean_back(self.rig_a, lambda c: self.his(0.0, c), "driver")
        self.knee_along, self.knee_h, self.z_low = 0.06, self.p["kh"], 0.30
        for _ in range(12):   # at the bottom of her ride: her vulva on his shaft's base (or `up` along it)
            sa, sb = self.bodies(0.0)
            want = vadd(contact(sa, MALE_BASE), vmul(qrot(sa["pelvis"], unit((0.0, 0.7, 0.7))), self.p["up"]))
            err = vsub(want, contact(sb, FEMALE_VULVA))
            self.knee_along += dot(err, self.hd)
            self.z_low += err[2]

    def his(self, t, c=None):
        c = self.his_chest if c is None else c
        spec = self.seated(self.rig_a, "driver", c + 1.0 * self.slow(t) - 1.2 * self.jolt(t, 10.0),
                           head=-0.45 * c + 6.0 + 2.0 * self.jolt(t, 25.0), feet=0.72, spread=0.15,
                           slouch=self.p["slouch"], pelvis=-12.0)
        spec["pelvis"] = self.bend(spec["pelvis"], -1.5 * self.inn(t))   # a little up into her as she comes down
        return spec

    def her(self, t):
        lift = 1.0 - self.inn(t)    # 0 all the way down, 1 at the top
        rise = 2.0 * lift - 1.0
        zm = self.z_low + self.p["ride"] * lift
        lean, tilt = self.p["lean"], self.p["tilt"]
        pelvis = self.bend(self.facing, 0.6 * lean + 2.2 * rise)
        chest = self.roll(self.bend(self.facing, lean + 0.8 * rise + 1.0 * self.slow(t, 1, 90.0) + 2.0 * self.jolt(t, 8.0)),
                          -tilt)
        head = self.roll(self.look(self.bend(self.facing, lean - 20.0 + 1.0 * rise + 3.0 * self.jolt(t, 20.0)),
                                   4.0 * self.slow(t, 1, 200.0)), -1.5 * tilt)
        knees = {"L": self.P(self.knee_along, self.p["ks"], self.knee_h),
                 "R": self.P(self.knee_along, -self.p["ks"], self.knee_h)}
        return {"hips": self.knee_hips(self.rig_b, pelvis, knees["L"], h=zm, behind=False), "pelvis": pelvis,
                "chest": chest, "head": head, "legs": self.kneeling_legs(self.rig_b, knees, inward=0.0, facing=self.face),
                "shoulders": (10.0, 2.0)}

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        """Hers on the sides of his headrest (hold=1: on the fronts of his shoulders, as lotus), his on the sides of
        her waist (as lotus)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        hers, his = {}, {}
        hw, hb, hf = HEADREST
        for s in "LR":
            her_side = vmul(self.hl, 1.0 if s == "L" else -1.0)        # her left is hl
            sign = 1.0 if s == "L" else -1.0
            if self.p["hold"] >= 0.5:
                sh = ph[ra.index["SKEL_%s_UpperArm" % ("R" if s == "L" else "L")]]
                hers[s] = {"target": vadd(sh, vadd(vmul(Z, SH_UP), vmul(self.face, -SH_FRONT))),
                           "pole": vadd(vadd(her_side, vmul(Z, -SH_ELBOW_DOWN)), vmul(self.face, -0.3)),
                           "hand": (unit(vadd(vadd(self.face, vmul(Z, -SH_DROOP)), vmul(her_side, -SH_IN))),
                                    vmul(Z, -1.0)), "grip": SH_GRIP}
            else:   # palms on the headrest's sides, the fingers on along her forearms' line (round it to its back)
                on = self.W(self.from_back((hb + hf) / 2.0, sign * (hw + 0.015), BACKREST + 0.11, "driver"))
                palm = vmul(her_side, -1.0)
                pole = vadd(vadd(her_side, vmul(Z, -0.8)), vmul(self.face, -0.2))
                sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
                way = vsub(on, sh)
                for _ in range(3):
                    fingers = unit(vsub(way, vmul(palm, dot(way, palm))))
                    target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
                    way = vsub(target, elbow_at(rb, s, sh, target, pole))
                hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 10.0}
            his_side = vmul(self.hl, -1.0 if s == "L" else 1.0)        # his left is -hl
            waist = pb[rb.index["SKEL_Spine1"]]
            at = vadd(vadd(waist, vmul(his_side, 0.175)), vmul(self.face, -0.02))
            # elbows down and back by his sides (out, his left one went into the door); fingers on round her back and
            # up along her forearm's rise (at 0.2 up, as lotus, his wrists bent 44 degrees sideways)
            his[s] = {"target": at, "pole": vadd(vadd(vmul(his_side, 0.3), vmul(Z, -1.0)), vmul(self.hd, -0.5)),
                      "hand": (vadd(vmul(self.face, -1.0), vmul(Z, self.p["fup"])), vmul(his_side, -1.0)), "grip": 30.0}
        return his, hers

    def summary(self):
        return "her knees %.2f m from the bight, her hips %.2f m over the cushion at the bottom; his chest %.0f degrees " \
               "back; %s" % (self.knee_along, self.z_low, self.his_chest, self.car_note())
