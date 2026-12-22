"""The cunnilingus position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FEMALE_VULVA, Scene, VULVA_OUT, Z, build, contact, mouth


@register("cunnilingus")
class Cunnilingus(Scene):
    """She lies on her back, knees up and wide apart, feet on the surface, hands gripping the surface by her hips;
    he lies on his front between her legs, up on his elbows, his mouth at her vulva, his hands on her thighs; his
    head nods and sways as he licks, her hips roll a little with it and her head turns."""
    looks = {"her": ("face", None)}   # watching him (his head is solved)
    extra = {"strokes": 6.0, "spread": 0.44, "punch": 0.35}
    touch_label = "his mouth from her vulva"
    game_touch = None   # his mouth on her: the chain not in it

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        self.her_chest = 0.0
        self.her_chest = self.rest_on_back(rb, lambda a: dict(self.her(0.0), chest=self.bend(self.on_back, a)))
        her = self.her(0.0)
        self.target = vadd(contact(her, FEMALE_VULVA), vmul(qrot(her["pelvis"], unit(VULVA_OUT)), 0.012))
        self.hA, self.c, self.elbows, self.her_hands = -0.55, 30.0, None, None

        def mouth_at(hA, c):
            spec = self.his(0.0, hA, c)
            spec.pop("arms", None)
            spec.pop("legs", None)
            return mouth(ra, build(ra, spec))
        self.hA, self.c, self.miss = self.solve2(mouth_at, self.hA, self.c, self.target)
        # her hands on the surface by her hips (planted)
        hp = her["hips"]
        self.her_hands = {"L": vadd(self.P(dot(vsub(hp, self.base), self.hd) + 0.12, 0.33, 0.045), (0, 0, 0)),
                          "R": self.P(dot(vsub(hp, self.base), self.hd) + 0.12, -0.33, 0.045)}

    def her(self, t):
        hd = self.hd
        roll = 3.0 * (self.wave(t, 40.0) - 0.5)
        pelvis = self.bend(self.on_back, -20.0 - roll)                 # tucked: her vulva up toward him
        chest = self.bend(self.on_back, self.her_chest + 1.0 * self.slow(t))
        head = self.look(self.bend(self.on_back, self.her_chest + 12.0), 12.0 * self.slow(t, 1, 30.0))
        legs = {}
        for s, side in (("L", self.p["spread"]), ("R", -self.p["spread"])):   # her left is hl
            out = self.outward(self.P(0.0, side, 0.0))
            legs[s] = {"target": self.P(-0.55, side, 0.075), "pole": vadd(Z, vmul(out, 1.2)),
                       "foot": (vadd(vmul(hd, -1.0), vmul(out, 0.4)), Z)}
        spec = {"hips": self.P(-0.10, 0.0, 0.13), "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}
        if self.__dict__.get("her_hands"):
            # fingers on toward her feet, as her forearms point (toward her head, the wrists folded back on
            # themselves: seen in the game)
            spec["arms"] = {s: {"target": at, "pole": vadd(vmul(self.outward(at), 1.0), vmul(Z, 0.5)),
                                "hand": (vadd(vmul(hd, -1.0), vmul(self.outward(at), -0.3)), vmul(Z, -1.0)),
                                "grip": 12.0} for s, at in self.her_hands.items()}
        return spec

    def his(self, t, hA=None, c=None):
        hA = self.hA if hA is None else hA
        c = self.c if c is None else c
        hd = self.hd
        pelvis = self.on_front                                          # lying on his front, head along hd
        chest = self.bend(self.on_front, -c + 0.6 * self.slow(t, 1, 45.0))   # up on his elbows
        nod = 5.0 * (self.wave(t, 0.0) - 0.5)
        head = self.look(self.bend(self.on_front, -58.0 + nod), 3.0 * math.sin(self.phase(t) * 0.5))
        spec = {"hips": self.P(hA, 0.0, 0.11), "pelvis": pelvis, "chest": chest, "head": head}
        # legs straight back along the surface (near straight, solved legs sag at the knee into it), feet relaxed
        toes = vadd(vmul(hd, -math.cos(math.radians(30))), vmul(Z, -math.sin(math.radians(30))))
        spec["legs"] = {}
        for s, side in (("L", -1.0), ("R", 1.0)):                          # his left is -hl
            way = unit(vadd(vadd(vmul(hd, -1.0), vmul(self.hl, 0.06 * side)), vmul(Z, -0.05)))
            leg = self.leg(self.rig_a, spec, s, way, way, pole=vmul(Z, -1.0))
            leg["foot"] = (toes, vmul(Z, -1.0))
            spec["legs"][s] = leg
        return spec

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        """His hands on the outsides of her thighs near her hips (from below, his forearms went through her raised
        thighs), elbows down and out."""
        _b, _q, pb = her
        rb = self.rig_b
        his_arms = {}
        for s, hs in (("L", "R"), ("R", "L")):   # his left (-hl) on her right thigh (-hl)
            hip, knee = pb[rb.index["SKEL_%s_Thigh" % hs]], pb[rb.index["SKEL_%s_Calf" % hs]]
            along = unit(vsub(knee, hip))
            on = vadd(hip, vmul(vsub(knee, hip), 0.30))
            out = self.outward(on)
            side = unit(vsub(out, vmul(along, dot(out, along))))
            # fingers toward her hip, as his forearms point (toward her knee, his wrists bent back 120 degrees),
            # the palm over the top of her thigh (palm in, the wrist twisted 105 and the fingers into her hips)
            his_arms[s] = {"target": vadd(on, vmul(side, 0.125)), "pole": vadd(vmul(Z, -0.7), out),
                           "hand": (vmul(along, -1.0), vadd(vmul(side, -1.0), vmul(Z, -1.0))), "grip": 10.0}
        return his_arms, None

    def touch_distance(self, sa, sb, him, her):
        return length(vsub(mouth(self.rig_a, him), vadd(contact(sb, FEMALE_VULVA),
                                                         vmul(qrot(sb["pelvis"], unit(VULVA_OUT)), 0.012))))

    def summary(self):
        return "his hips %.2f m along, his chest raised %.0f degrees; the mouth's solve missed by %.1f mm" % (
            self.hA, self.c, 1000 * self.miss)
