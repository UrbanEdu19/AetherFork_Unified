"""The edgeblowjob position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import LAP_AT, LAP_BACK, LAP_FORE, LAP_GRIP, LAP_TILT, LAP_UP, MALE_BASE, PALM_AT, SEAT_SLOPE, Scene, Z, build, contact, elbow_at, mouth, orient


SIDE_UP, SIDE_BACK, SIDE_OUT, SIDE_IN = 0.09, 0.05, 0.11, 0.6   # Edge blowjob: his palms on the sides of her head


@register("edgeblowjob")
class EdgeBlowjob(Scene):
    """On the edge of a bed, sofa or bench (`surface` its height): he sits on the edge, knees apart, feet on the floor,
    leaning back a little, his hands on her head, watching; she kneels on the floor between his knees facing him,
    bent over his lap, her hands on his thighs, and takes him in her mouth, bobbing as in blowjob."""
    looks = {"his": ("face", None)}   # watching her (her head is solved)
    extra = {"bob": 0.06, "strokes": 5.0, "deep": 0.07, "punch": 0.35, "surface": 0.45, "at": 0.80, "head": "front",
             "angle": 30.0, "lean": 26.0}   # the shaft's angle up from his pelvis's forward (35: her head 27 mm into his belly); his lean back
    touch_label = "her mouth from his shaft's line"
    game_touch = "mouth"
    EDGE = 0.30          # the edge from his hip joints, toward his knees
    FEET = 0.36          # his feet apart from the middle (her knees between them)

    def prepare(self):
        rb = self.rig_b
        self.set_edge(self.EDGE - SEAT_SLOPE * max(0.0, self.p["surface"] - 0.45))
        self.facing = vmul(self.hd, -1.0)                 # she faces him
        self.her_up = orient(self.facing, Z)
        him = self.his(0.0)
        base = contact(him, MALE_BASE)
        a = math.radians(self.p["angle"])
        self.shaft = qrot(him["pelvis"], (0.0, math.cos(a), math.sin(a)))   # seated: up and forward, off his belly
        self.ks = 0.11
        mid = vadd(base, vmul(self.shaft, self.p["deep"] + self.p["bob"] / 2))
        self.kA, self.hf, self.c = 0.60, 0.04, 75.0

        def mouth_at(kA, c, hf=None):
            spec = self.her_spec(0.0, kA, self.hf if hf is None else hf, c)
            spec.pop("arms", None)
            return mouth(rb, build(rb, spec))
        self.kA, self.c, miss = self.solve2(lambda x, y: mouth_at(x, y), self.kA, self.c, mid)
        self.misses = [miss]
        self.ends = {}
        for key, d in (("deep", self.p["deep"]), ("top", self.p["deep"] + self.p["bob"])):
            hf, c, miss = self.solve2(lambda x, y: mouth_at(self.kA, y, x), self.hf, self.c,
                                      vadd(base, vmul(self.shaft, d)))
            self.ends[key] = (hf, c)
            self.misses.append(miss)

    def his(self, t, push=0.0):
        hd = self.hd
        pelvis = self.bend(self.upright, -14.0)                      # sitting, leaning back a little
        chest = self.bend(self.upright, -self.p["lean"] + 1.0 * self.slow(t) - 1.5 * push)
        head = self.look(self.bend(self.upright, 30.0 + 2.0 * self.jolt(t, 20.0)), 3.0 * self.slow(t, 1, 80.0))
        thigh = self.rig_a.length[self.rig_a.chains["legL"][1]]
        legs = {}
        for s, side in (("L", -self.FEET), ("R", self.FEET)):          # his left is -hl
            out = vmul(self.hl, 1.0 if side > 0 else -1.0)
            legs[s] = {"target": self.P(0.92 * thigh + 0.04, side, -self.p["surface"] + 0.09),
                       "pole": unit(vadd(vadd(hd, vmul(Z, 0.5)), vmul(out, 0.5))),
                       "foot": (unit(vadd(hd, vmul(out, 0.3))), Z)}
        return {"hips": self.P(0.0, 0.0, 0.10), "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def her_spec(self, t, kA, hf, c, nod=0.0):
        knees = {"L": self.P(kA, self.ks, -self.p["surface"] + 0.05),     # her left is hl (she faces -hd)
                 "R": self.P(kA, -self.ks, -self.p["surface"] + 0.05)}
        pelvis = self.bend(self.her_up, 50.0)
        hips = self.knee_hips(self.rig_b, pelvis, knees["L"], along=kA - hf)
        chest = self.bend(self.her_up, c + 0.8 * self.slow(t, 1, 70.0))
        face = vmul(self.shaft, -1.0)                                 # looking down his shaft, crown tipped up
        self.crown = unit(vsub(Z, vmul(face, dot(Z, face))))
        head = self.bend(orient(face, self.crown), nod)
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_b, knees, inward=0.03, facing=self.facing),
                "shoulders": (12.0, 4.0)}

    def bodies(self, t):
        w = 1.0 - self.inn(t)                                   # 0 all the way down (on the beat), 1 at the top
        (h0, c0), (h1, c1) = self.ends["deep"], self.ends["top"]
        her = self.her_spec(t, self.kA, h0 + (h1 - h0) * w, c0 + (c1 - c0) * w, nod=4.0 * (self.wave(t, 30.0) - 0.5))
        return self.his(t, push=self.inn(t)), her

    def arms(self, t, him, her):
        """Her hands on his thighs toward his knees, fingers toward his hips; his on the back of her head, either
        side, fingers on along his arms' line (riding her bob)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        his_arms = {}
        hb = pb[rb.index["SKEL_Head"]]
        back = self.shaft                                           # the back of her head (she looks down his shaft)
        for s, side in (("L", -1.0), ("R", 1.0)):                   # his left is -hl
            out = vmul(self.hl, side)
            # on the sides of her head, palms in, fingers back round it (body_clip's head: 12 cm up from SKEL_Head,
            # 9 cm round). The owner, 2026-12-12: his hands came over the top of her head (on the back of her
            # skull, 4.5 cm either side): they should come round the sides
            on = vadd(vadd(vadd(hb, vmul(self.crown, SIDE_UP)), vmul(back, SIDE_BACK)), vmul(out, SIDE_OUT))
            palm = unit(vadd(vmul(out, -SIDE_IN), vmul(back, -(1.0 - SIDE_IN))))   # in onto her head's side, and forward
            sh = ph[ra.index["SKEL_%s_UpperArm" % s]]
            pole = unit(vadd(vmul(Z, -1.0), vmul(out, 1.2)))
            way = vsub(on, sh)                       # the fingers on along his forearm's line, flat on her head's
            for _ in range(3):                       # side: the wrist stays nearly straight (the elbow moves with
                fingers = unit(vsub(way, vmul(palm, dot(way, palm))))                    # the hand's target)
                target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
                way = vsub(target, elbow_at(ra, s, sh, target, pole))
            his_arms[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 18.0}
        her_arms = {}
        for s, hs in (("L", "R"), ("R", "L")):   # facing him: her left hand on his right thigh
            hip, knee = ph[ra.index["SKEL_%s_Thigh" % hs]], ph[ra.index["SKEL_%s_Calf" % hs]]
            on = vadd(hip, vmul(vsub(knee, hip), LAP_AT))
            out = self.outward(on)
            pole = vadd(vadd(vmul(self.facing, -0.8), vmul(out, 0.45)), vmul(Z, -0.1))
            sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
            # her fingers on along her forearm (she reaches in from between his knees, so they cross his thigh), the
            # wrist back LAP_BACK from the top of it so the palm lies on it and the fingers curl over its side
            along = unit(vsub(hip, knee))
            top = unit(vsub(Z, vmul(along, dot(Z, along))))      # his thigh's top (it slopes up to his hip)
            fingers, target = along, vadd(on, vmul(top, LAP_UP))
            for _ in range(3):
                fore = vsub(target, elbow_at(rb, s, sh, target, pole))
                fore = unit(vsub(fore, vmul(top, dot(fore, top))))
                fingers = unit(vadd(vmul(fore, LAP_FORE), vmul(unit(vadd(along, vmul(out, 0.3))), 1.0 - LAP_FORE)))
                target = vadd(vsub(on, vmul(fingers, LAP_BACK)), vmul(top, LAP_UP))
            fingers = unit(vadd(fingers, vmul(top, LAP_TILT)))    # tipped up a little: the curled tips clear it
            her_arms[s] = {"target": target, "pole": pole, "hand": (fingers, vmul(top, -1.0)), "grip": LAP_GRIP}
        return his_arms, her_arms

    def touch_distance(self, sa, sb, him, her):
        d = vsub(mouth(self.rig_b, her), contact(sa, MALE_BASE))
        return length(vsub(d, vmul(self.shaft, dot(d, self.shaft))))   # off the shaft's line

    def summary(self):
        return "her knees %.2f m along; the mouth's solve missed by %s mm" % (
            self.kA, ", ".join("%.1f" % (1000 * m) for m in self.misses))
