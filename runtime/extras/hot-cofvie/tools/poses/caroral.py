"""The caroral position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FLAT, LAP_UP, MALE_BASE, Y, Z, build, contact, mouth, orient
from .common_car import CarScene


# a car scene (not built by setup.py yet: an offline mock-up, the cabin's numbers assumed)
@register("caroral")
class CarOral(CarScene):
    """He sits in the driver's seat (slid back a little), his left hand on his thigh, his right on the back of her
    head, watching her; she kneels on the passenger's seat facing him, her knees on its inner side, bent over the
    console with her head over his lap, her left hand on the console's armrest and her right on her own seat's front,
    and takes him in her mouth, bobbing (as edge blowjob: her mouth on his shaft's line, held up `angle` degrees from
    his pelvis's forward; her hips move over her planted knees and her chest bends with the bob). GTA V's own car
    scene (bj_loop) has her kneel on the passenger's seat the same way."""
    looks = {"his": ("face", None)}   # watching her (her head is solved)
    # kin: her knees in from her seat's middle line toward him; ks: her knees apart (along the car); kh: over the
    # cushion (on the seat's inner bolster); fold: her hips' bend (kneeling upright, 50 as edge blowjob, her mouth
    # stayed 0.4 m above his lap); deep: as edge blowjob 0.07, kh 0.05: her chest went 59 mm into his right thigh,
    # at 0.10 and 0.10: 24 mm
    extra = dict(CarScene.extra, bob=0.05, strokes=5.0, deep=0.10, punch=0.35, angle=35.0, kin=0.19, ks=0.11,
                 kh=0.10, fold=95.0, shins=0.5, tip=40.0, slide=0.12, recline=6.0, spread=0.22, rhand=3.0, rhold=1.0, rclock=90.0)
    # rhold: his right hand: 1 on the back of her head (the default); 0 on his right thigh; 2 on the wheel at `rclock`
    # (degrees round from 12 o'clock as he sees it: 90 is 3 o'clock)
    # (2026-12-14, the measured sedan: with his seat where the game has it, on her head his forearm went 64-75 mm
    # through her neck and chest)
    # angle: as edge blowjob's (at 60 her head went 50 mm into his belly); shins: her shins turned toward her
    # cushion's front (straight back, her feet went 39 mm into her door); tip: her crown turned up from level (level,
    # her head lay 80 mm into his left thigh); slide, recline: his seat back a little (at its usual place her chest
    # and arm went 41-62 mm into the wheel's lower rim); spread: his feet from his middle line (knees apart: at 0.13
    # her chest and head went 74 and 41 mm into his right thigh)
    touch_label = "her mouth from his shaft's line"
    game_touch = "mouth"

    def car_prepare(self):
        rb = self.rig_b
        self.facing = vmul(self.hl, -1.0)               # she faces him; her left is -hd (the car's back)
        self.her_up = orient(self.facing, Z)
        self.his_chest = 20.0
        self.his_chest = self.lean_back(self.rig_a, lambda c: self.his(0.0, c=c), "driver")
        him = self.his(0.0)
        base = contact(him, MALE_BASE)
        a = math.radians(self.p["angle"])
        self.shaft = qrot(him["pelvis"], (0.0, math.cos(a), math.sin(a)))
        self.kA = dot(vsub(base, self.base), self.hd)   # her body's plane: across the car (moved onto the shaft below)
        self.kS, self.hf, self.c = self.p["apart"] - self.p["kin"], 0.10, 115.0
        mid = vadd(base, vmul(self.shaft, self.p["deep"] + self.p["bob"] / 2))

        def mouth_at(kS, c, hf=None):
            spec = self.her_spec(0.0, kS, self.hf if hf is None else hf, c)
            spec.pop("arms", None)
            return mouth(rb, build(rb, spec))
        # her knees where her seat is (kin), her chest's bend and how far her hips lean toward him put her mouth on
        # the shaft's line: the middle of the bob first (hips and chest; her body moved along the car until the mouth
        # is level with the shaft there too), then its two ends (the same knees)
        for _ in range(4):
            self.hf, self.c, miss = self.solve2(lambda x, y: mouth_at(self.kS, y, x), self.hf, self.c, mid,
                                                axis=self.hl)
            self.kA += dot(vsub(mid, mouth_at(self.kS, self.c)), self.hd)
        self.misses = [length(vsub(mid, mouth_at(self.kS, self.c)))]
        self.ends = {}
        for key, d in (("deep", self.p["deep"]), ("top", self.p["deep"] + self.p["bob"])):
            hf, c, miss = self.solve2(lambda x, y: mouth_at(self.kS, y, x), self.hf, self.c,
                                      vadd(base, vmul(self.shaft, d)), axis=self.hl)
            self.ends[key] = (hf, c)
            self.misses.append(miss)

    def his(self, t, push=0.0, c=None):
        c = self.his_chest if c is None else c
        spec = self.seated(self.rig_a, "driver", c + 1.0 * self.slow(t) - 1.5 * push,
                           head=8.0 + 2.0 * self.jolt(t, 20.0), feet=0.70, spread=self.p["spread"])
        return spec

    def her_spec(self, t, kS, hf, c, nod=0.0):
        p = self.p
        kh = p["kh"] + self.seat_lift("passenger")   # on her own seat's bolster
        knees = {"L": self.P(self.kA - p["ks"], kS, kh),   # her left is -hd
                 "R": self.P(self.kA + p["ks"], kS, kh)}
        pelvis = self.bend(self.her_up, p["fold"])
        hips = self.hips_over(self.rig_b, pelvis, knees["L"], self.kA, kS - hf)
        chest = self.bend(self.her_up, c + 0.8 * self.slow(t, 1, 70.0))
        face = vmul(self.shaft, -1.0)                       # looking down his shaft, the crown toward him and up
        tip = math.radians(p["tip"])
        head = self.bend(orient(face, vadd(vmul(self.facing, math.cos(tip)), vmul(Z, math.sin(tip)))), nod)
        shin_way = unit(vadd(self.facing, vmul(self.hd, -p["shins"])))   # the shins back toward the door and the front
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_b, knees, inward=0.0, facing=shin_way),
                "shoulders": (12.0, 4.0)}

    def bodies(self, t):
        w = 1.0 - self.inn(t)                                   # 0 all the way down (on the beat), 1 at the top
        (h0, c0), (h1, c1) = self.ends["deep"], self.ends["top"]
        her = self.her_spec(t, self.kS, h0 + (h1 - h0) * w, c0 + (c1 - c0) * w, nod=4.0 * (self.wave(t, 30.0) - 0.5))
        return self.his(t, push=self.inn(t)), her

    def arms(self, t, him, her):
        """His left hand on his left thigh (the wheel is out of his reach with his seat slid back), his right on the
        back of her head; her left hand on the console's armrest (her elbow forward and in: out, her wrist twisted
        150 degrees), her right (rhand) on her own seat's front."""
        _a, _r, ph = him
        ib, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        his, hers = {}, {}
        hip, knee = ph[ra.index["SKEL_L_Thigh"]], ph[ra.index["SKEL_L_Calf"]]
        along = unit(vsub(knee, hip))
        top = unit(vsub(Z, vmul(along, dot(Z, along))))
        on = vadd(vadd(hip, vmul(vsub(knee, hip), 0.6)), vmul(top, LAP_UP))
        sh = ph[ra.index["SKEL_L_UpperArm"]]
        pole = unit(vadd(vmul(self.hl, -0.5), vmul(Z, -1.0)))
        target, fingers = self.grip_on(ra, "L", sh, on, vmul(top, -1.0), pole)
        his["L"] = {"target": target, "pole": pole, "hand": (fingers, vmul(top, -1.0)), "grip": 15.0}
        sh = ph[ra.index["SKEL_R_UpperArm"]]
        if self.p["rhold"] < 0.5:   # 0: on his right thigh (as his left)
            hip, knee = ph[ra.index["SKEL_R_Thigh"]], ph[ra.index["SKEL_R_Calf"]]
            along = unit(vsub(knee, hip))
            top = unit(vsub(Z, vmul(along, dot(Z, along))))
            on = vadd(vadd(hip, vmul(vsub(knee, hip), 0.6)), vmul(top, LAP_UP))
            pole = unit(vadd(vmul(self.hl, 0.5), vmul(Z, -1.0)))
            target, fingers = self.grip_on(ra, "R", sh, on, vmul(top, -1.0), pole)
            his["R"] = {"target": target, "pole": pole, "hand": (fingers, vmul(top, -1.0)), "grip": 15.0}
        elif self.p["rhold"] >= 1.5:   # 2: on the wheel at rclock
            on, palm = self.wheel_grip(self.p["rclock"])
            pole = unit(vadd(vmul(self.hl, 0.4), vmul(Z, -1.0)))
            target, fingers = self.grip_on(ra, "R", sh, on, palm, pole)
            his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 30.0}
        else:
            # his right hand on the back of her head (her crown is up toward him), fingers on along his forearm (on her
            # upper back his arm went 81 mm through her left one)
            hi = rb.index["SKEL_Head"]
            th = qmul(ib[hi], R.qinv(rb.rot[hi]))
            up_h, back_h = qrot(th, Z), qrot(th, vmul(Y, -1.0))
            on = vadd(vadd(pb[hi], vmul(up_h, 0.07)), vmul(back_h, 0.11))
            palm = vmul(back_h, -1.0)
            pole = unit(vadd(vadd(vmul(self.hd, -0.6), vmul(Z, -1.0)), vmul(self.hl, 0.2)))   # elbow down by his side
            target, fingers = self.grip_on(ra, "R", sh, on, palm, pole)
            his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 18.0}
        # her left hand flat on the armrest, fingers toward him
        p = self.p
        mid = p["apart"] / 2.0
        on = self.W(self.car(-0.05, mid + 0.02, p["console"] + 0.022))
        sh = pb[rb.index["SKEL_L_UpperArm"]]
        pole = unit(vadd(self.hd, vmul(self.hl, -0.4)))
        target, fingers = self.grip_on(rb, "L", sh, on, vmul(Z, -1.0), pole)
        hers["L"] = {"target": target, "pole": pole, "hand": (fingers, vmul(Z, -1.0)), "grip": FLAT}
        # her right hand (rhand): 3, flat on her own seat's front inner corner, holding her up (the default); 0: flat
        # on the console's front by the gear lever (her arm went 69 mm into his right thigh, or with her elbow out 35
        # mm into the armrest); 1: on his right knee (her wrist twisted 112 degrees); 2: on the console's front, her
        # elbow forward (twisted 155); 4: on the armrest's front end (her forearm 75 mm through her chest); on his
        # thigh her forearm went 68 mm through her own head (offline, 2026-12-14)
        sh = pb[rb.index["SKEL_R_UpperArm"]]
        if 1.5 <= p["rhand"] < 2.5:
            on, palm = self.W(self.car(0.42, mid, p["console"] / 2 + 0.022)), vmul(Z, -1.0)
            pole = unit(vadd(vadd(self.hd, vmul(Z, 0.5)), vmul(self.hl, -0.3)))
            grip = FLAT
        elif 2.5 <= p["rhand"] < 3.5:
            on, palm = self.W((p["slide"] + p["depth"] - 0.08, p["apart"] - p["width"] / 2 + 0.07,
                               0.022 + self.seat_lift("passenger"))), vmul(Z, -1.0)   # on her own (lifted) cushion
            pole = vmul(self.hd, -1.0)
            grip = FLAT
        elif p["rhand"] >= 3.5:   # 4: on the armrest's front end
            on, palm = self.W(self.car(0.24, mid, p["console"] + 0.022)), vmul(Z, -1.0)
            pole = vmul(self.hd, -1.0)
            grip = FLAT
        elif p["rhand"] >= 0.5:
            hip, knee = ph[ra.index["SKEL_R_Thigh"]], ph[ra.index["SKEL_R_Calf"]]
            along = unit(vsub(knee, hip))
            top = unit(vsub(Z, vmul(along, dot(Z, along))))
            on, palm = vadd(vadd(hip, vmul(vsub(knee, hip), 0.88)), vmul(top, 0.075)), vmul(top, -1.0)
            pole = unit(vadd(vmul(self.hl, 0.6), vmul(Z, 0.5)))
            grip = 25.0
        else:   # the elbow back and in toward him (at -0.4 toward him her forearm went 35 mm into the armrest)
            on, palm = self.W(self.car(0.42, mid, p["console"] / 2 + 0.022)), vmul(Z, -1.0)
            pole = unit(vadd(vmul(self.hd, -1.0), vmul(self.hl, -1.0)))
            grip = FLAT
        target, fingers = self.grip_on(rb, "R", sh, on, palm, pole)
        hers["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": grip}
        return his, hers

    def touch_distance(self, sa, sb, him, her):
        d = vsub(mouth(self.rig_b, her), contact(sa, MALE_BASE))
        return length(vsub(d, vmul(self.shaft, dot(d, self.shaft))))   # off the shaft's line

    def summary(self):
        return "her knees %.2f m from his seat's middle line, %.2f m from his bight; her chest %.0f..%.0f degrees; the " \
               "mouth's solve missed by %s mm; his chest %.0f degrees back; %s" % (
                   self.kS, self.kA, self.ends["deep"][1], self.ends["top"][1],
                   ", ".join("%.1f" % (1000 * m) for m in self.misses), self.his_chest, self.car_note())
