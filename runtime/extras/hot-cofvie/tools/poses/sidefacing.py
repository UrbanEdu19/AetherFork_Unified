"""The sidefacing position(s) of the pose builder (see poses/__init__.py)."""
import math
from gtav_retarget import qrot
from bvh_retarget import unit, vadd, vmul, vsub
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PARTNER_ROCK, Scene, Z, bisect, build, contact, orient


# Order 50: for a scene pack (packs/more_positions)
@register("sidefacing")
class SideFacing(Scene):
    """Side by side, face to face: both lie on their sides along hd, heads to the player's left; he on his right side
    on the far side, facing her and the player; she on her left side facing him, her top leg over his hip, her top
    hand on his upper arm; his top hand on her hip; each lower arm forward, the hand on the surface by the head; the
    hips together, the chests leaned apart (`apart` degrees). He
    thrusts along his shaft's line (`stroke` m), she is rocked a little; each one's chest tilted until the lower
    shoulder rests on the surface."""
    looks = {"his": ("face", None), "her": ("face", None)}
    # apart: each chest leaned back from the other (degrees): the hips together, the chests apart
    extra = {"stroke": 0.06, "depth": 0.04, "strokes": 5.0, "punch": 0.5, "shaft": 30.0, "tuck": 8.0, "apart": 40.0}
    contacts = Scene.STRADDLE

    def prepare(self):
        self.front_a = vmul(self.hl, -1.0)               # his front: toward her (and the player)
        self.front_b = self.hl                           # hers: toward him
        self.rock = 0.4 * PARTNER_ROCK / (1.0 - 0.4 * PARTNER_ROCK) * self.p["stroke"]
        self.ankles, self.lower = {}, {}
        self.his_tilt = self.her_tilt = 10.0
        self.his_tilt = bisect(lambda b: self._shoulder(self.rig_a, self._tilted("his", b), "R"), -10.0, 45.0, 0.07)
        him0 = self.his(0.0)                             # the deepest: her vulva placed from it
        self.base0 = contact(him0, MALE_BASE)
        a = math.radians(self.p["shaft"])
        self.shaft0 = qrot(him0["pelvis"], (0.0, math.cos(a), math.sin(a)))
        self.her_tilt = bisect(lambda b: self._shoulder(self.rig_b, self._tilted("her", b), "L"), -10.0, 45.0, 0.07)
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        him, her = self.his(t_mid), self.her(t_mid)
        self.ankles = {(w, s): sp["legs"][s]["target"] for w, sp in (("his", him), ("her", her)) for s in "LR"}
        arms_a, arms_b = self.arms(t_mid, build(self.rig_a, him), build(self.rig_b, her))
        self.lower = {"his": arms_a["R"]["target"], "her": arms_b["L"]["target"]}

    def _tilted(self, who, b):
        if who == "his":
            self.his_tilt = b
            return self.his(0.0)
        self.her_tilt = b
        return self.her(0.0)

    def _shoulder(self, rig, spec, s):
        spec = dict(spec)
        spec.pop("legs", None)
        return build(rig, spec)[2][rig.index["SKEL_%s_UpperArm" % s]][2] - self.surf

    def lying(self, front, tilt):
        """Lying on a side facing `front`, the head end (hd) raised `tilt` degrees."""
        a = math.radians(tilt)
        return orient(front, vadd(vmul(self.hd, math.cos(a)), vmul(Z, math.sin(a))))

    def planted(self, who, s, leg):
        at = self.ankles.get((who, s))
        return leg if at is None else {"target": at, "pole": leg.get("pole", Z)}

    def his(self, t):
        inn, hd, fr = self.inn(t), self.hd, self.front_a
        pelvis = self.bend(self.lying(fr, 3.0), 12.0 - self.p["tuck"] * inn)   # hips bent; tucking as he goes in
        chest = self.bend(self.lying(fr, self.his_tilt), -self.p["apart"] + 3.0 * (self.wave(t, -26.0) - 0.5)
                          + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.lying(fr, self.his_tilt + 6.0), 10.0 - self.p["apart"] + 3.0 * (self.wave(t, -50.0) - 0.5)),
                         -3.0 * self.slow(t, 1, 150.0))
        hips = vsub(self.P(0.0, 0.12, 0.19), vmul(fr, self.p["stroke"] * (1.0 - inn)))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        spec["legs"] = {
            # his legs back along the surface, the lower one a little behind (bent toward her, the knees met)
            "R": self.planted("his", "R", self.leg(self.rig_a, spec, "R", vadd(vmul(fr, -0.05), vmul(hd, -1.0)),
                                                   vadd(vmul(hd, -0.9), vmul(fr, -0.35)), pole=vadd(fr, vmul(Z, 0.3)))),
            "L": self.planted("his", "L", self.leg(self.rig_a, spec, "L",
                                                   vadd(vadd(vmul(fr, 0.10), vmul(hd, -1.0)), vmul(Z, 0.05)),
                                                   vadd(vadd(vmul(hd, -0.9), vmul(fr, -0.25)), vmul(Z, -0.05)),
                                                   pole=vadd(fr, vmul(Z, 0.3))))}
        return spec

    def her(self, t):
        inn, hd, fr = self.inn(t), self.hd, self.front_b
        pelvis = self.bend(self.lying(fr, 3.0), -14.0 + 4.0 * inn)        # tipped back: her vulva toward him
        target = vadd(vadd(self.base0, vmul(self.shaft0, self.p["depth"])), vmul(fr, -self.rock * inn))
        chest = self.bend(self.lying(fr, self.her_tilt), -self.p["apart"] + 2.0 * (self.wave(t, 10.0) - 0.5)
                          + 1.0 * self.slow(t) + 1.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.lying(fr, self.her_tilt + 8.0), 10.0 - self.p["apart"] + 3.0 * self.jolt(t, 20.0)),
                         4.0 * self.slow(t, 1, 120.0))
        spec = {"hips": vsub(target, qrot(pelvis, FEMALE_VULVA)), "pelvis": pelvis, "chest": chest, "head": head}
        spec["legs"] = {
            # her lower leg on the surface, the knee a little forward
            "L": self.planted("her", "L", self.leg(self.rig_b, spec, "L", vadd(vmul(fr, -0.05), vmul(hd, -1.0)),
                                                   vadd(vmul(hd, -0.9), vmul(fr, -0.35)), pole=vadd(fr, vmul(Z, 0.3)))),
            # her top leg over his top thigh, the shin down behind it (lower, over his hip, her thigh went 87 mm
            # into his hips and 67 into his thigh)
            "R": self.leg(self.rig_b, spec, "R", vadd(vadd(vmul(fr, 0.62), vmul(hd, -0.48)), vmul(Z, 0.80)),
                          vadd(vadd(vmul(hd, -0.60), vmul(fr, 0.40)), vmul(Z, -0.60)), pole=vadd(fr, Z))}
        return spec

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        """Each lower arm forward, the hand on the surface beyond the head, fingers forward and in (straight forward,
        the wrists bent 40-55 degrees sideways); his top hand on top of her hip, fingers round toward her back; her top
        hand on top of his upper arm (on his chest or over his shoulder, her forearm went 60-80 mm through him)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb, hd = self.rig_a, self.rig_b, self.hd

        def on_surface(p, along, side, fr):
            return vadd(p, vadd(vadd(vmul(hd, along), vmul(fr, side)), vmul(Z, self.surf + 0.05 - p[2])))
        low = self.lower
        his = {"R": {"target": low.get("his") or vadd(on_surface(ph[ra.index["SKEL_R_UpperArm"]], 0.40, -0.02, self.front_a),
                                                      vmul(Z, 0.015)),
                     "pole": vmul(self.front_a, -1.0), "hand": (unit(vadd(hd, vmul(self.front_a, 0.6))), vmul(Z, -1.0)),
                     "grip": FLAT},
               "L": {"target": vadd(pb[rb.index["SKEL_R_Thigh"]], vadd(vmul(Z, 0.13), vmul(self.front_b, -0.04))),
                     "pole": vadd(vmul(hd, -0.6), Z), "hand": (unit(vadd(vmul(self.front_b, -1.0), vmul(hd, -0.3))), vmul(Z, -1.0)),
                     "grip": 25.0}}
        hers = {"L": {"target": low.get("her") or on_surface(pb[rb.index["SKEL_L_UpperArm"]], 0.40, -0.02, self.front_b),
                      "pole": vmul(self.front_b, -1.0), "hand": (unit(vadd(hd, vmul(self.front_b, 0.6))), vmul(Z, -1.0)),
                      "grip": FLAT},
                "R": {"target": vadd(vmul(vadd(ph[ra.index["SKEL_L_UpperArm"]], ph[ra.index["SKEL_L_Forearm"]]), 0.5),
                                     vmul(Z, 0.085)),
                      "pole": vadd(vmul(Z, 0.5), vmul(self.front_b, -0.5)),
                      "hand": (unit(vadd(self.front_b, vmul(hd, -0.2))), vmul(Z, -1.0)), "grip": 25.0}}
        return his, hers

    def summary(self):
        return "chests tilted: his %.0f, hers %.0f degrees; her vulva %.3f m up his shaft at the deepest" % (
            self.his_tilt, self.her_tilt, self.p["depth"])
