"""The spooning position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import cross, dot, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FLAT, PARTNER_ROCK, Scene, Z, bisect, build, orient, turn


@register("spooning")
class Spooning(Scene):
    """Both lie on their right sides, facing the player, heads to the player's left: she in front, her back arched
    (bottom out), her top knee drawn up, both her arms forward, hands on the surface; he behind her, his lower arm
    under her head, his top hand on her hip, and thrusts from behind (forward and up between her
    thighs). From behind, the bodies set where he is (her bottom against his belly: `behind` m between their hip
    joints, his `low` m toward her feet), not his shaft's base (that stays well short of her vulva); she is rocked
    a little with each thrust. Each one's chest is tilted until the lower shoulder rests on the surface."""
    looks = {"his": ("face", None)}
    # tuck: his pelvis's tuck each stroke (degrees); 0 with stroke 0 holds him still (the cuddle: setup.py cuddle1;
    # with the tuck alone he still went on slowly, the owner 2026-12-12). hips: his hips' bend, out of her (the
    # cuddle holds 10, nearer all the way in: at 22 with his hips in, his chest went 72 mm into her neck)
    # Order 61 (2026-12-15), to bring her opening to his chain (the defaults: the pose as it was, the cuddle's):
    # arch: her pelvis tipped forward (bottom out toward him); her_chest, his_chest: their chests' bend forward (+);
    # thrust: his stroke's way, degrees from straight ahead (the front) toward their heads; her_draw, his_draw: their
    # thighs drawn up toward the front (degrees); her_lift: her top leg lifted (degrees)
    extra = {"stroke": 0.07, "behind": 0.21, "low": 0.08, "tuck": 10.0, "hips": 22.0, "arch": 15.0,
             "her_chest": -6.0, "his_chest": -3.0, "thrust": math.degrees(math.atan2(0.69, 0.72)), "her_draw": 0.0,
             "his_draw": 0.0, "her_lift": 0.0}

    def prepare(self):
        self.front = vmul(self.hl, -1.0)                     # the way both face (toward the player)
        a = math.radians(self.p["thrust"])
        self.into = unit(vadd(vmul(self.front, math.cos(a)), vmul(self.hd, math.sin(a))))
        self.draw_axis = unit(cross(vmul(self.hd, -1.0), self.front))   # turns a leg from straight down toward the front
        self.rock = 0.5 * PARTNER_ROCK / (1.0 - 0.5 * PARTNER_ROCK) * self.p["stroke"]
        self.her_tilt = self.his_tilt = 10.0
        self.her_tilt = bisect(lambda b: self._lower_shoulder(self.rig_b, self._her_tilted(b)), -10.0, 45.0, 0.07)
        self.his_tilt = bisect(lambda b: self._lower_shoulder(self.rig_a, self._his_tilted(b)), -10.0, 45.0, 0.07)
        # feet and the lower hands: laid at mid stroke, then planted (laid from the moving hips, they slid 7 cm)
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        her = self.her(t_mid)
        him = self.his(t_mid, her)
        self.ankles = {("her", s): her["legs"][s]["target"] for s in "LR"}
        self.ankles.update({("his", s): him["legs"][s]["target"] for s in "LR"})
        built_a, built_b = build(self.rig_a, him), build(self.rig_b, her)
        arms_a, arms_b = self.arms(t_mid, built_a, built_b)
        self.lower_hands = {"his": arms_a["R"]["target"], "her": arms_b["R"]["target"], "her_top": arms_b["L"]["target"]}

    def _her_tilted(self, b):
        self.her_tilt = b
        return self.her(0.0)

    def _his_tilted(self, b):
        self.his_tilt = b
        return self.his(0.0, self.her(0.0))

    def _lower_shoulder(self, rig, spec):
        spec = dict(spec)
        spec.pop("legs", None)
        spec.pop("arms", None)
        return build(rig, spec)[2][rig.index["SKEL_R_UpperArm"]][2] - self.surf

    def side(self, tilt):
        """Lying on the right side facing the player, the body's head end raised `tilt` degrees."""
        a = math.radians(tilt)
        return orient(self.front, vadd(vmul(self.hd, math.cos(a)), vmul(Z, math.sin(a))))

    def planted(self, who, s, leg):
        """A leg's ankle as laid at mid stroke (prepare), kept there: the knee bends toward the front instead."""
        at = self.ankles.get((who, s)) if hasattr(self, "ankles") else None
        if at is None:
            return leg
        return {"target": at, "pole": vadd(self.front, vmul(Z, 0.3))}

    def drawn(self, thigh, shin, draw, lift=0.0):
        """A leg's thigh and shin directions drawn up `draw` degrees toward the front, then the thigh and shin lifted
        `lift` degrees off the surface."""
        if draw:
            thigh, shin = qrot(turn(self.draw_axis, draw), thigh), qrot(turn(self.draw_axis, draw), shin)
        if lift:
            up = turn(unit(cross(thigh, Z)), lift)
            thigh, shin = qrot(up, thigh), qrot(up, shin)
        return thigh, shin

    def her(self, t):
        inn, hd, fr = self.inn(t), self.hd, self.front
        pelvis = self.bend(self.side(3.0), self.p["arch"])        # back arched: bottom out toward him
        c = self.p["her_chest"]
        chest = self.bend(self.side(self.her_tilt), c + 2.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 1.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.side(self.her_tilt + 12.0), c + 14.0 + 4.0 * (self.wave(t, 18.0) - 0.5)
                                   + 3.0 * self.jolt(t, 20.0)),
                         4.0 * self.slow(t, 1, 120.0))
        spec = {"hips": vadd(self.P(0.0, 0.0, 0.19), vmul(self.into, self.rock * inn)), "pelvis": pelvis,
                "chest": chest, "head": head}
        d = self.p["her_draw"]
        spec["legs"] = {
            "R": self.planted("her", "R", self.leg(self.rig_b, spec, "R", *self.drawn(
                vadd(vmul(fr, 0.75), vmul(hd, -0.65)), vadd(vmul(hd, -0.8), vmul(fr, -0.55)), d))),   # lower leg on the surface
            "L": self.planted("her", "L", self.leg(self.rig_b, spec, "L", *self.drawn(
                vadd(vadd(vmul(fr, 0.9), vmul(hd, -0.25)), vmul(Z, 0.15)),
                vadd(vadd(vmul(hd, -0.8), vmul(fr, -0.35)), vmul(Z, -0.25)), d, self.p["her_lift"])))}
        return spec

    def his(self, t, her):
        inn, hd, fr = self.inn(t), self.hd, self.front
        pelvis = self.bend(self.side(3.0), self.p["hips"] - self.p["tuck"] * inn)   # hips bent; tucks as he goes in
        her_still = vsub(her["hips"], vmul(self.into, self.rock * inn))
        hips = vsub(vadd(vadd(her_still, vmul(self.hl, self.p["behind"])), vmul(self.hd, -self.p["low"])),
                    vmul(self.into, self.p["stroke"] * (1.0 - inn)))
        # his torso along hers at body spacing (curled 10 degrees toward her, his chest went 5 cm into her back)
        c = self.p["his_chest"]
        chest = self.bend(self.side(self.his_tilt), c + 3.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.side(self.his_tilt + 6.0), c + 7.0 + 3.0 * (self.wave(t, -50.0) - 0.5)),
                         -3.0 * self.slow(t, 1, 150.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        d = self.p["his_draw"]
        spec["legs"] = {
            "R": self.planted("his", "R", self.leg(self.rig_a, spec, "R", *self.drawn(
                vadd(vmul(fr, 0.6), vmul(hd, -0.8)), vadd(vmul(hd, -0.8), vmul(fr, -0.55)), d))),
            "L": self.planted("his", "L", self.leg(self.rig_a, spec, "L", *self.drawn(
                vadd(vadd(vmul(fr, 0.65), vmul(hd, -0.7)), vmul(Z, 0.1)),
                vadd(vadd(vmul(hd, -0.85), vmul(fr, -0.45)), vmul(Z, -0.1)), d)))}
        return spec

    def bodies(self, t):
        her = self.her(t)
        return self.his(t, her), her

    def arms(self, t, him, her):
        """Her arms forward, hands on the surface in front of her; his lower arm forward under her
        head, his top hand on her hip. Elbows on the surface bend sideways, not into it."""
        _a, _r, ph = him
        _b, _r2, pb = her
        ra, rb, fr, hd = self.rig_a, self.rig_b, self.front, self.hd

        def on_surface(p, along, side):
            return vadd(p, vadd(vadd(vmul(hd, along), vmul(fr, side)), vmul(Z, self.surf + 0.05 - p[2])))
        her_sh, his_sh = pb[rb.index["SKEL_R_UpperArm"]], ph[ra.index["SKEL_R_UpperArm"]]
        hip, knee = pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_L_Calf"]]
        low = getattr(self, "lower_hands", None) or {}
        along = unit(vsub(knee, hip))
        above = unit(vsub(Z, vmul(along, dot(Z, along))))   # the top of her raised thigh
        her_arms = {
            "R": {"target": low.get("her") or on_surface(her_sh, 0.42, 0.12), "pole": fr, "hand": (hd, vmul(Z, -1.0)),
                  "grip": FLAT},
            # her top arm forward too, the hand on the surface in front of her chest (down her side to her thigh, it
            # met his arm at her hip)
            "L": {"target": low.get("her_top") or on_surface(pb[rb.index["SKEL_Spine4"]], 0.05, 0.30),
                  "pole": vadd(Z, vmul(hd, -0.5)), "hand": (vadd(hd, vmul(fr, 0.4)), vmul(Z, -1.0)), "grip": FLAT}}
        his_arms = {
            # (his wrist 1.5 cm higher than hers: his bigger hand's fingertips stay above the surface)
            "R": {"target": low.get("his") or vadd(on_surface(his_sh, 0.45, 0.10), vmul(Z, 0.015)), "pole": fr,
                  "hand": (hd, vmul(Z, -1.0)), "grip": FLAT},
            # on top of her hip, fingers forward along her side toward her front (down her hip, they went into her
            # thigh)
            "L": {"target": vadd(pb[rb.index["SKEL_L_Thigh"]], vadd(vmul(Z, 0.135), vmul(vadd(fr, hd), 0.03))),
                  "pole": vadd(vmul(hd, -0.6), Z), "hand": (vadd(fr, vmul(hd, 0.35)), vmul(Z, -1.0)), "grip": 25.0}}
        return his_arms, her_arms

    def summary(self):
        return "chests tilted: hers %.0f, his %.0f degrees" % (self.her_tilt, self.his_tilt)
