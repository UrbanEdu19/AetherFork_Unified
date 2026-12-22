"""The standinghand position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import cross, dot, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import MALE_BASE, PALM_AT, Scene, Z, contact, elbow_at, orient
from .common_car import CarScene


# Order 70 (street services): for a scene pack (packs/street_services)
@register("standinghand")
class StandingHand(Scene):
    """Standing, a hand job: he stands upright, feet a little apart (`fw` m out); she stands at his right side, a
    little in front (`side` m out, `ahead` m forward of his hips), turned toward him (`turn` degrees from facing his way), her left
    hand round his shaft stroking along its line (`stroke` m; the shaft leaves his pelvis `angle` degrees above his
    front), her right hand flat on the front of his chest, her head near his shoulder looking up at him; his right hand
    rests on her left shoulder, his left hangs at his side."""
    looks = {"his": ("face", "pelvis"), "her": ("face", "pelvis")}
    # gat: her palm's lowest place up his shaft; lean: her chest forward; rh: her right hand on his chest (1: the front
    # of it, 2: the front of his right shoulder), sh_z (its height from his spine joint), sh_in (its place across
    # from his middle), sh_up (how far in front of his spine joint); ls: his hand on her shoulder (m up from the joint,
    # m back along her shoulder line)
    extra = {"stroke": 0.05, "at": 0.30, "strokes": 6.0, "punch": 0.3, "angle": 25.0, "fw": 0.15, "ahead": 0.30,
             "side": 0.42, "turn": 80.0, "gat": 0.05, "lean": 8.0, "rh": 1.0, "sh_z": -0.05, "sh_in": 0.09,
             "sh_up": 0.20, "ls": 0.08, "lz": 0.10, "lb": 0.08}
    touch_label = "the hand from its place on the other body"
    game_touch = "hand"
    contacts = frozenset({("belly", "L hand"), ("belly", "L fingers"), ("hips", "L hand"), ("hips", "L fingers"),
                          ("L forearm", "hips"), ("L forearm", "L thigh"), ("L forearm", "belly"),
                          ("R hand", "shoulders"), ("R fingers", "shoulders"), ("R hand", "chest"),
                          ("R fingers", "chest"), ("R hand", "belly"), ("R fingers", "belly"),
                          ("L hand", "belly"), ("L hand", "hips"), ("L fingers", "hips"), ("L fingers", "belly"),
                          ("L fingers", "L thigh"), ("L hand", "L thigh"), ("L hand", "R thigh"), ("L fingers", "R thigh")})

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        # she stands at his right (+hl) facing his way, turned `turn` degrees toward him: her left side is toward him
        a = math.radians(p["turn"])
        self.face = unit(vadd(vmul(self.hd, math.cos(a)), vmul(self.hl, -math.sin(a))))
        self.facing = orient(self.face, Z)               # her left is Z x face
        self.herleft = cross(Z, self.face)
        la = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        lb = rb.length[rb.chains["legL"][1]] + rb.length[rb.chains["legL"][2]]
        self.his_h = 0.085 + math.sqrt((0.985 * la) ** 2 - 0.07 ** 2 - 0.02 ** 2)
        self.her_hy = 0.085 + math.sqrt((0.97 * lb) ** 2 - 0.10 ** 2 - 0.02 ** 2)
        a = math.radians(p["angle"])
        self.shaft_way = (0.0, math.cos(a), math.sin(a))
        self.feet = {"L": self.P(-0.02, -p["fw"], 0.085), "R": self.P(-0.02, p["fw"], 0.085)}   # his left is -hl
        c = self.P(p["ahead"], p["side"], 0.0)
        self.her_feet = {"L": vadd(vadd(c, vmul(self.herleft, 0.10)), vadd(vmul(self.face, 0.05), vmul(Z, 0.085))),
                         "R": vadd(vadd(c, vmul(self.herleft, -0.10)), vadd(vmul(self.face, -0.04), vmul(Z, 0.085)))}

    def his(self, t):
        w = self.inn(t)
        pelvis = self.bend(self.upright, 1.0 - 1.5 * w)
        chest = self.bend(self.upright, 2.0 + 1.0 * self.wave(t, -26.0) + 1.0 * self.slow(t))
        head = self.look(self.bend(self.upright, 12.0 + 2.0 * self.jolt(t, 12.0)), 3.0 * self.slow(t, 1, 150.0))
        hips = self.P(0.0, 0.0, self.his_h)
        legs = {s: {"target": at, "pole": vadd(self.hd, vmul(Z, 0.2)), "foot": (unit(vadd(self.hd, vmul(vmul(self.hl, -1.0 if s == "L" else 1.0), 0.25))), Z)}
                for s, at in self.feet.items()}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def her(self, t):
        w = self.inn(t)
        p = self.p
        pelvis = self.bend(self.facing, 2.0)
        chest = self.bend(self.facing, p["lean"] + 2.0 * (self.wave(t, 30.0) - 0.5) + 1.0 * self.slow(t, 1, 90.0))
        head = self.look(self.bend(self.facing, p["lean"] - 14.0 + 1.5 * self.slow(t, 1, 200.0)), 0.0)
        hips = vadd(self.P(p["ahead"], p["side"], self.her_hy), vmul(self.hd, 0.004 * (w - 0.5)))
        legs = {}
        for s, at in self.her_feet.items():
            legs[s] = {"target": at, "pole": vadd(self.face, vmul(Z, 0.3)), "foot": (self.face, Z)}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs, "shoulders": (8.0, 4.0)}

    def bodies(self, t):
        return self.his(t), self.her(t)

    def shaft_point(self, sa, d):
        return vadd(contact(sa, MALE_BASE), vmul(qrot(sa["pelvis"], self.shaft_way), d))

    def arms(self, t, him, her):
        """Her left hand round his shaft (a handshake's grip, fingers across it on along her forearm's line), sliding
        up and down it; her right on the front of his left shoulder; his left on her waist, the right at his side."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        his, hers = {}, {}
        w = self.inn(t)
        sa = self.his(t)
        shaft = qrot(sa["pelvis"], self.shaft_way)
        point = self.shaft_point(sa, p["gat"] + p["stroke"] * (1.0 - w))
        sh = pb[rb.index["SKEL_L_UpperArm"]]
        pole = unit(vadd(vmul(Z, -1.0), vmul(self.herleft, 0.6)))
        fore = vsub(point, sh)
        for _ in range(3):
            fingers = unit(vsub(fore, vmul(shaft, dot(fore, shaft))))
            palm = unit(cross(fingers, shaft))
            if palm[2] > 0.0:
                palm = vmul(palm, -1.0)                   # over the top of it, palm down
            on = vsub(point, vmul(palm, 0.025))
            target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
            fore = vsub(target, elbow_at(rb, "L", sh, target, pole))
        hers["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 55.0}
        self.hand_at = (on, point)
        # her right hand flat on his chest (her right arm reaches across in front of her)
        sp3 = ph[ra.index["SKEL_Spine3"]]
        if p["rh"] < 1.5:      # on the front of his chest, right of its middle
            on = vadd(vadd(sp3, vmul(self.hl, p["sh_in"])), vadd(vmul(self.hd, p["sh_up"]), vmul(Z, p["sh_z"])))
            palm = vmul(self.hd, -1.0)
        else:                  # on the front of his right shoulder
            ua = ph[ra.index["SKEL_R_UpperArm"]]
            on = vadd(vadd(ua, vmul(Z, 0.075)), vmul(self.hd, 0.05))
            palm = unit(vadd(vmul(Z, -1.0), vmul(self.hd, -0.2)))
        pole = unit(vadd(vmul(Z, -1.0), vmul(self.herleft, -0.8)))
        sh = pb[rb.index["SKEL_R_UpperArm"]]
        target, fingers = CarScene.grip_on(self, rb, "R", sh, on, palm, pole)
        hers["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 12.0}
        # his right hand resting on her left shoulder (the one toward him), over its top
        sh_l = pb[rb.index["SKEL_L_UpperArm"]]
        on = vadd(vadd(sh_l, vmul(Z, p["lz"])), vadd(vmul(self.herleft, -p["ls"]), vmul(self.face, -p["lb"])))
        palm = vmul(Z, -1.0)
        pole = unit(vadd(vmul(self.hl, 1.0), vmul(Z, -0.6)))
        sh = ph[ra.index["SKEL_R_UpperArm"]]
        target, fingers = CarScene.grip_on(self, ra, "R", sh, on, palm, pole)
        his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 20.0}
        # his left hand at his side, relaxed, against his thigh
        hip, knee = ph[ra.index["SKEL_L_Thigh"]], ph[ra.index["SKEL_L_Calf"]]
        on = vadd(vadd(hip, vmul(vsub(knee, hip), 0.2)), vmul(self.hl, -0.13))
        palm = vmul(self.hl, 1.0)
        pole = unit(vadd(vmul(self.hl, -0.6), vmul(Z, -0.3)))
        sh = ph[ra.index["SKEL_L_UpperArm"]]
        target, fingers = CarScene.grip_on(self, ra, "L", sh, on, palm, pole)
        his["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 12.0}
        return his, hers

    def touch_distance(self, sa, sb, him, her):
        """Her left palm's middle from where it should be (round his shaft)."""
        import gtav_retarget as R
        from gtav_retarget import qmul
        from bvh_retarget import length
        iw, _r, pos = her
        rig = self.rig_b
        h = rig.index["SKEL_L_Hand"]
        tq = qmul(iw[h], R.qinv(rig.rot[h]))
        f0, n0 = rig.hand_rest["L"]
        palm_mid = vadd(vadd(pos[h], vmul(qrot(tq, f0), PALM_AT[0])), vmul(qrot(tq, n0), PALM_AT[1]))
        return length(vsub(palm_mid, self.hand_at[0]))

    def summary(self):
        return "his hips %.2f m up, her hips %.2f m up; her hand %.2f m up his shaft at the lowest, stroke %.2f m" % (
            self.his_h, self.her_hy, self.p["gat"], self.p["stroke"])
