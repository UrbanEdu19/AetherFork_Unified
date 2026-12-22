"""The sixtynine position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from . import register
from .common import FEMALE_VULVA, FLAT, LyingHim, MALE_BASE, Scene, Z, build, contact, elbow_at, mouth, orient


@register("sixtynine")
class SixtyNine(Scene, LyingHim):
    """He lies on his back, head a little raised, his hands on the surface by his hips; she is over him the
    other way round, her knees wide beside his head, her vulva over his mouth, her back arched so her trunk stays
    off his chest, her hands on the surface outside his thighs, her head down at his lap, bobbing; his head nods as
    he licks. Her pelvis and thighs rest on his upper chest (the position's own contact: a few cm by the capsules,
    whose chest ends round off over his collarbones). (Side by side, head to toe, the two chests meet: both bodies
    would have to curl round each other.)"""
    extra = {"strokes": 5.0, "bob": 0.05, "deep": 0.04, "lift": 12.0, "ks": 0.36, "punch": 0.35}
    touch_label = "her mouth from his shaft (held up over its base)"
    game_touch = "mouth"
    contacts = frozenset({("chest", "hips"), ("chest", "L thigh"), ("chest", "R thigh"), ("chest", "belly")})

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        self.face = vmul(self.hd, -1.0)
        self.down_rev = orient(vmul(Z, -1.0), self.face)    # her: face down, head toward his feet; her left is hl
        lift = self.p["lift"]
        self.chest_base = self.lying_chest(apart=0.12, lift=lift)
        him = self.lying_him(0.0, 0.12, lift)
        his_mouth = mouth(ra, build(ra, him))
        self.shaft_base = contact(him, MALE_BASE)
        self.c, self.hb, self.hands = 15.0, -20.0, None   # the reachable region: chest down a little, chin up
        # her knees (along) and how far her hips lean past them toward his feet: her vulva just over his mouth
        self.kA, self.hf, miss_v = self.solve2(
            lambda kA, hf: contact(self.her_spec(0.0, kA, hf, self.c, self.hb), FEMALE_VULVA),
            0.60, 0.15, vadd(his_mouth, vmul(Z, 0.02)), dx=0.01, dy=0.01)
        self.misses = [miss_v]
        # her chest and head together put her mouth over his lap; the bob is her head nodding
        sh = [rb.index["SKEL_%s_UpperArm" % s_] for s_ in "LR"]

        def her_mouth(c, hb):
            spec = self.her_spec(0.0, self.kA, self.hf, c, hb)
            spec.pop("arms", None)
            return mouth(rb, build(rb, spec))
        self.ends = {}
        for key, d in (("deep", self.p["deep"]), ("top", self.p["deep"] + self.p["bob"])):
            c, hb, miss = self.solve2(her_mouth, self.c, self.hb, vadd(self.shaft_base, vmul(Z, d)), dx=1.0, dy=1.0)
            self.ends[key] = (c, hb)
            self.misses.append(miss)
        self.c = self.ends["deep"][0]
        m = mouth(rb, build(rb, self.her_spec(0.0, self.kA, self.hf, self.c, self.ends["deep"][1])))
        self.mouth_off = dot(vsub(m, self.shaft_base), self.hd)
        # her hands planted on the surface outside his thighs, a little ahead of her shoulders, elbows bent
        pos = build(rb, self.her_spec(0.0, self.kA, self.hf, self.c, self.ends["deep"][1]))[2]
        self.hands = {}
        for s_, i in zip("LR", sh):
            out = self.outward(pos[i])
            at = vadd(pos[i], vmul(Z, self.surf + 0.045 - pos[i][2]))
            self.hands[s_] = vadd(vadd(at, vmul(self.hl, dot(out, self.hl) * 0.30 - dot(vsub(at, self.base), self.hl))),
                                  vmul(self.face, 0.12))

    def her_spec(self, t, kA, hf, c, hb):
        knees = {"L": self.P(kA, self.p["ks"], 0.05), "R": self.P(kA, -self.p["ks"], 0.05)}
        pelvis = self.bend(self.down_rev, -25.0)   # arched back: her spine rises over him from her low hips
        hips = self.knee_hips(self.rig_b, pelvis, knees["L"], along=kA - hf)
        spec = {"hips": hips, "pelvis": pelvis, "chest": self.bend(self.down_rev, c + 0.8 * self.slow(t)),
                "head": self.bend(self.down_rev, c + hb),
                "legs": self.kneeling_legs(self.rig_b, knees, inward=0.0, facing=self.face)}
        if self.hands:
            spec["arms"] = {s: {"target": at, "pole": vadd(vadd(vmul(self.face, -0.5), self.outward(at)), Z),
                                "hand": (vadd(self.face, vmul(self.outward(at), 0.2)), vmul(Z, -1.0)), "grip": FLAT}
                            for s, at in self.hands.items()}
        return spec

    def bodies(self, t):
        w = 1.0 - self.inn(t)
        (c0, h0), (c1, h1) = self.ends["deep"], self.ends["top"]
        her = self.her_spec(t, self.kA, self.hf, c0 + (c1 - c0) * w, h0 + (h1 - h0) * w)
        him = self.lying_him(t, 0.12, self.p["lift"], nod=4.0 * (self.wave(t, 90.0) - 0.5))
        return him, her

    def arms(self, t, him, her):
        """His arms down along his sides, hands on the surface by his hips, inside hers (her knees are beside his
        shoulders: up to her hips or out to the side, his arms went through her thighs)."""
        his = {}
        ra, pa = self.rig_a, him[2]
        for s in "LR":   # lying on his back with his head along hd, his left is hl
            out = self.outward(self.P(0.0, 1.0 if s == "L" else -1.0, 0.0))
            target, pole = vadd(self.P(0.05, 0.0, 0.06), vmul(out, 0.24)), vadd(out, vmul(Z, 0.5))
            # fingers on along his forearm, flat (toward his feet, the forearm coming in from his elbow turned the
            # wrist 57 degrees sideways)
            fore = vsub(target, elbow_at(ra, s, pa[ra.index["SKEL_%s_UpperArm" % s]], target, pole))
            fore = unit(vsub(fore, vmul(Z, dot(fore, Z))))
            his[s] = {"target": target, "pole": pole, "hand": (fore, vmul(Z, -1.0)), "grip": FLAT}
        return his, None

    def touch_distance(self, sa, sb, him, her):
        m = mouth(self.rig_b, her)
        d = vsub(m, contact(sa, MALE_BASE))
        return math.hypot(dot(d, self.hd), dot(d, self.hl))

    def summary(self):
        his_m = mouth(self.rig_a, build(self.rig_a, self.lying_him(0.0, 0.12, self.p["lift"])))
        v = contact(self.her_spec(0.0, self.kA, self.hf, self.c, self.ends["deep"][1]), FEMALE_VULVA)
        return ("her knees %.2f m along, hips %.2f past them, chest %.0f degrees; solves missed by %s mm; her mouth "
                "%+.2f m along from over his shaft's base; her vulva %.0f mm from his mouth" % (
                    self.kA, self.hf, self.c, ", ".join("%.1f" % (1000 * m) for m in self.misses), self.mouth_off,
                    1000 * length(vsub(v, his_m))))
