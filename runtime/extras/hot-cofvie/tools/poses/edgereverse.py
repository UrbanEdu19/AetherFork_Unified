"""The edgereverse position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, HIP_HOLD, HOLD_GRIP, MALE_BASE, SEAT_SLOPE, Scene, Z, contact
from .common_car import CarScene
from .lotus import EdgeLotus


# Order 62: more for it
@register("edgereverse")
class EdgeReverse(EdgeLotus):
    """On his lap, facing away (Order 62, 2026-12-15): he sits on the edge of a sofa or bench (`surface` the seat's
    height), his feet flat on the floor and his knees near together (`his_fs` m out), leaning back a little; she sits
    on his lap facing away from him (the way he faces), astride his thighs, her feet on the floor wide outside his
    (`fs` m out, `feet` m ahead of her hips), leaning forward (`lean`) with her hands on his knees, and rides: up and
    down on her planted feet (`ride` m), her vulva `up` m up his shaft's line (`shaft` degrees from his front toward
    his up) at the bottom; his hands on the sides of her hips. Sitting on his lap is contact by design (her hips on his
    thighs and belly)."""
    looks = {"his": ("bottom", None)}
    # pin: her palms on his knees turned in toward his legs (0: flat down; then her wrists went 54-59 degrees sideways)
    extra = dict(EdgeLotus.extra, ride=0.04, lean=40.0, up=0.05, shaft=30.0, fs=0.40, feet=0.20, his_fs=0.08,
                 strokes=5.0, punch=0.5, kout=0.9, eout=0.5, pin=-0.6)
    contacts = Scene.STRADDLE | frozenset({("belly", "hips"), ("L knee", "L thigh"), ("R knee", "R thigh")})

    def prepare(self):
        self.face = self.hd
        self.feet = None
        mid = self.her(self.p["seconds"] / (4 * self.p["strokes"]))   # her feet laid at mid stroke, then planted
        hips_a = dot(vsub(mid["hips"], self.base), self.hd)
        self.feet = {s: self.P(hips_a + self.p["feet"], self.p["fs"] * (-1.0 if s == "L" else 1.0),
                               -self.p["surface"] + 0.09) for s in "LR"}
        self.set_edge(self.EDGE - SEAT_SLOPE * max(0.0, self.p["surface"] - 0.45))

    def his(self, t):
        spec = EdgeLotus.his(self, t)
        spec["pelvis"] = self.bend(self.upright, -10.0 - 1.5 * self.inn(t))   # still, tucking a little into her
        thigh = self.rig_a.length[self.rig_a.chains["legL"][1]]
        w = self.p["his_fs"]
        legs = {}
        for s, side in (("L", -w), ("R", w)):   # his left is -hl; his knees near together, hers outside them
            out = vmul(self.hl, 1.0 if side > 0 else -1.0)
            legs[s] = {"target": self.P(0.92 * thigh + 0.06, side, -self.p["surface"] + 0.09),
                       "pole": unit(vadd(vadd(self.hd, vmul(Z, 0.6)), vmul(out, 0.1))),
                       "foot": (unit(vadd(self.hd, vmul(out, 0.15))), Z)}
        spec["legs"] = legs
        return spec

    def her(self, t, him=None):
        him = him or self.his(t)
        lift = 1.0 - self.inn(t)
        rise = 2.0 * lift - 1.0
        lean = self.p["lean"]
        pelvis = self.bend(self.upright, 0.6 * lean + 2.5 * rise)
        a = math.radians(self.p["shaft"])
        want = vadd(contact(him, MALE_BASE), vmul(qrot(him["pelvis"], (0.0, math.cos(a), math.sin(a))), self.p["up"]))
        hips = vadd(vsub(want, qrot(pelvis, FEMALE_VULVA)), vmul(Z, self.p["ride"] * lift))
        chest = self.bend(self.upright, lean + 1.0 * rise + 1.0 * self.slow(t, 1, 90.0) + 2.0 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.upright, 0.35 * lean + 1.5 * rise + 3.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 200.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        legs = {}
        for s in "LR":
            out = vmul(self.hl, -1.0 if s == "L" else 1.0)   # her left is -hl (facing hd)
            at = self.feet[s] if self.feet else self.P(dot(vsub(hips, self.base), self.hd) + self.p["feet"],
                                                       dot(out, self.hl) * self.p["fs"], -self.p["surface"] + 0.09)
            legs[s] = {"target": at, "pole": unit(vadd(vadd(self.hd, vmul(Z, 0.4)), vmul(out, self.p["kout"]))),
                       "foot": (unit(vadd(self.hd, vmul(out, 0.1))), Z)}   # flat on the floor
        spec["legs"] = legs
        return spec

    def arms(self, t, him, her):
        """Her hands on his knees, palms turned in onto them; his on the sides of her hips (standing doggy's hold),
        the fingers on along the forearms."""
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
            pole = unit(vadd(vadd(vmul(out, self.p["eout"]), vmul(Z, -0.8)), vmul(self.hd, -0.3)))
            palm = unit(vadd(vmul(Z, -1.0), vmul(out, self.p["pin"])))
            on = vadd(ph[ra.index["SKEL_%s_Calf" % s]], vmul(palm, -0.075))
            target, fingers = CarScene.grip_on(self, rb, s, sh, on, palm, pole)
            hers[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 20.0}
            x, y, z = HIP_HOLD
            on = vadd(mid, qrot(turn_p, (x * (-1.0 if s == "L" else 1.0), y, z)))
            sh = ph[ra.index["SKEL_%s_UpperArm" % s]]
            pole = unit(vadd(vadd(vmul(out, 0.4), vmul(self.hd, -0.6)), vmul(Z, -0.8)))
            target, fingers = CarScene.grip_on(self, ra, s, sh, on, vmul(out, -1.0), pole)
            his[s] = {"target": target, "pole": pole, "hand": (fingers, vmul(out, -1.0)), "grip": HOLD_GRIP}
        return his, hers

    def summary(self):
        return "her feet %.2f m ahead of her hips, %.2f m apart; her vulva %.3f m up his shaft at the bottom" % (
            self.p["feet"], 2 * self.p["fs"], self.p["up"])
