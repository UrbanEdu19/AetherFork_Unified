"""The kneelingoral position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import MALE_BASE, PALM_AT, Scene, Z, build, contact, mouth, orient
from .common_car import CarScene
from .edgeblowjob import SIDE_BACK, SIDE_OUT, SIDE_UP


# Order 70 (street services): for a scene pack (packs/street_services)
@register("kneelingoral")
class KneelingOral(Scene):
    """Standing oral: he stands upright, feet a little apart (`fw` m out), his right hand on the back of her head, his
    left at his side; she kneels in front of him on both knees facing him, her torso upright (her chest bent only as
    far as her mouth needs), her hands on the fronts of his thighs, and takes him in her mouth: her head moves forward
    and back along his shaft (`bob` m; the shaft leaves his pelvis `angle` degrees above his front, her mouth `deep`
    m from its base at the deepest), her hips going forward and back over her planted knees with it."""
    looks = {"his": ("face", None)}   # looking down at her (her head is solved)
    extra = {"bob": 0.055, "strokes": 6.0, "deep": 0.062, "punch": 0.35, "at": 0.30, "angle": 22.0, "fw": 0.16,
             "pel": 8.0, "hand_at": 0.22, "pt": -3.0, "hf": 0.03, "ho": 0.08, "head_up": 0.05, "head_back": 0.06}
    touch_label = "her mouth from his shaft's line"
    game_touch = "mouth"
    contacts = frozenset({(a, b) for a in ("L thigh", "R thigh", "hips", "belly") for b in ("L hand", "R hand", "L fingers", "R fingers")}
                         | {(b, a) for a in ("L thigh", "R thigh", "hips", "belly") for b in ("L hand", "R hand", "L fingers", "R fingers")})

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        self.facing = vmul(self.hd, -1.0)                 # she faces him
        self.her_up = orient(self.facing, Z)              # her left is hl
        la = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        self.his_h = 0.085 + math.sqrt((0.985 * la) ** 2 - 0.07 ** 2 - 0.02 ** 2)
        self.feet = {"L": self.P(-0.02, -p["fw"], 0.085), "R": self.P(-0.02, p["fw"], 0.085)}   # his left is -hl
        him = self.his(0.0)
        base = contact(him, MALE_BASE)
        a = math.radians(p["angle"])
        self.shaft = qrot(him["pelvis"], (0.0, math.cos(a), math.sin(a)))
        self.ks = 0.11
        mid = vadd(base, vmul(self.shaft, p["deep"] + p["bob"] / 2))
        self.kA, self.hf, self.c = 0.36, 0.04, 20.0

        def mouth_at(kA, c, hf=None):
            spec = self.her_spec(0.0, kA, self.hf if hf is None else hf, c)
            spec.pop("arms", None)
            return mouth(rb, build(rb, spec))
        self.kA, self.c, miss = self.solve2(lambda x, y: mouth_at(x, y), self.kA, self.c, mid)
        self.misses = [miss]
        self.ends = {}
        for key, d in (("deep", p["deep"]), ("top", p["deep"] + p["bob"])):
            hf, c, miss = self.solve2(lambda x, y: mouth_at(self.kA, y, x), self.hf, self.c, vadd(base, vmul(self.shaft, d)))
            self.ends[key] = (hf, c)
            self.misses.append(miss)

    def his(self, t, push=0.0):
        pelvis = self.bend(self.upright, 1.0 - 2.0 * push)
        chest = self.bend(self.upright, 3.0 + 1.0 * self.slow(t) - 1.5 * push)
        head = self.look(self.bend(self.upright, 22.0 + 2.0 * self.jolt(t, 20.0)), 3.0 * self.slow(t, 1, 80.0))
        legs = {s: {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)),
                    "foot": (unit(vadd(self.hd, vmul(vmul(self.hl, -1.0 if s == "L" else 1.0), 0.25))), Z)}
                for s, at in self.feet.items()}
        return {"hips": self.P(0.0, 0.0, self.his_h), "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def her_spec(self, t, kA, hf, c, nod=0.0):
        knees = {"L": self.P(kA, self.ks, 0.05),     # her left is hl (she faces -hd)
                 "R": self.P(kA, -self.ks, 0.05)}
        pelvis = self.bend(self.her_up, self.p["pel"])
        hips = self.knee_hips(self.rig_b, pelvis, knees["L"], along=kA - hf)
        chest = self.bend(self.her_up, c + 0.8 * self.slow(t, 1, 70.0))
        face = vmul(self.shaft, -1.0)                                 # looking along his shaft, toward its base
        self.crown = unit(vsub(Z, vmul(face, dot(Z, face))))
        head = self.bend(orient(face, self.crown), nod)
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_b, knees, inward=0.03, facing=self.facing), "shoulders": (8.0, 4.0)}

    def bodies(self, t):
        w = 1.0 - self.inn(t)                                   # 0 all the way down (on the beat), 1 at the top
        (h0, c0), (h1, c1) = self.ends["deep"], self.ends["top"]
        her = self.her_spec(t, self.kA, h0 + (h1 - h0) * w, c0 + (c1 - c0) * w, nod=4.0 * (self.wave(t, 30.0) - 0.5))
        return self.his(t, push=self.inn(t)), her

    def arms(self, t, him, her):
        """Her hands on the fronts of his thighs near his hips, fingers down; his right on the back of her head, the left
        hanging at his side."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        his, hers = {}, {}
        for s, hs in (("L", "R"), ("R", "L")):   # facing him: her left hand on his right thigh
            hip, knee = ph[ra.index["SKEL_%s_Thigh" % hs]], ph[ra.index["SKEL_%s_Calf" % hs]]
            out = self.outward(vadd(hip, vmul(vsub(knee, hip), p["hand_at"])))
            on = vadd(vadd(hip, vmul(vsub(knee, hip), p["hand_at"])), vadd(vmul(self.hd, p["hf"]), vmul(out, p["ho"])))
            pole = unit(vadd(vadd(vmul(self.hd, 0.8), vmul(out, 0.45)), vmul(Z, -0.3)))
            palm = unit(vadd(vmul(self.hd, -1.0), vmul(out, p["pt"])))
            sh = pb[rb.index["SKEL_%s_UpperArm" % s]]
            target, fingers = CarScene.grip_on(self, rb, s, sh, on, palm, pole)
            hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 12.0}
        # his right hand cupping the back of her head from its right side (his arm comes round the side of it)
        hb = pb[rb.index["SKEL_Head"]]
        back = self.shaft
        out = self.hl
        on = vadd(vadd(vadd(hb, vmul(self.crown, p["head_up"] + SIDE_UP - 0.04)), vmul(back, p["head_back"] + SIDE_BACK)),
                  vmul(out, SIDE_OUT - 0.02))
        palm = unit(vadd(vmul(out, -0.45), vmul(back, -0.9)))
        sh = ph[ra.index["SKEL_R_UpperArm"]]
        pole = unit(vadd(vmul(Z, -1.0), vmul(out, 1.2)))
        target, fingers = CarScene.grip_on(self, ra, "R", sh, on, palm, pole)
        his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 18.0}
        # his left hand at his side, against his thigh
        hip, knee = ph[ra.index["SKEL_L_Thigh"]], ph[ra.index["SKEL_L_Calf"]]
        on = vadd(vadd(hip, vmul(vsub(knee, hip), 0.2)), vmul(self.hl, -0.13))
        palm = vmul(self.hl, 1.0)
        pole = unit(vadd(vmul(self.hl, -0.6), vmul(Z, -0.3)))
        sh = ph[ra.index["SKEL_L_UpperArm"]]
        target, fingers = CarScene.grip_on(self, ra, "L", sh, on, palm, pole)
        his["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 12.0}
        return his, hers

    def touch_distance(self, sa, sb, him, her):
        d = vsub(mouth(self.rig_b, her), contact(sa, MALE_BASE))
        return length(vsub(d, vmul(self.shaft, dot(d, self.shaft))))   # off the shaft's line

    def summary(self):
        return "his hips %.2f m up; her knees %.2f m along; the mouth's solve missed by %s mm" % (
            self.his_h, self.kA, ", ".join("%.1f" % (1000 * m) for m in self.misses))
