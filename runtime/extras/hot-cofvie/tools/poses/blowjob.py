"""The blowjob position(s) of the pose builder (see poses/__init__.py)."""
import math
from bvh_retarget import dot, vadd, vmul, vsub
from . import register
from .common import LyingHim, MALE_BASE, Scene, Z, build, contact, hands_behind_head, mouth, orient


@register("blowjob")
class Blowjob(Scene, LyingHim):
    """He lies on his back, legs apart, head raised watching her, hands behind his head; she kneels between his legs
    facing him, bent down over his lap, her hands on his thighs, and takes him in her mouth: her head bobs up and
    down over his lap (her chest bending and her hips moving over her planted knees with it)."""
    looks = {"his": ("face", None)}   # watching her (her head is solved)
    extra = {"bob": 0.06, "strokes": 5.0, "deep": 0.04, "punch": 0.35}
    touch_label = "her mouth from his shaft (held up over its base)"
    game_touch = "mouth"

    def prepare(self):
        rb = self.rig_b
        self.chest_base = self.lying_chest(apart=0.40, lift=28.0)
        base = contact(self.lying_him(0.0, 0.40, 28.0), MALE_BASE)
        self.shaft_base = base
        self.ks = 0.11
        # the middle of the bob: her knees (along) and her chest bend put her mouth over his lap
        mid = vadd(base, vmul(Z, self.p["deep"] + self.p["bob"] / 2))
        self.kA, self.hf, self.c = -0.62, 0.04, 80.0

        def mouth_at(kA, c, hf=None):
            spec = self.her_spec(0.0, kA, self.hf if hf is None else hf, c)
            spec.pop("arms", None)
            return mouth(rb, build(rb, spec))
        self.kA, self.c, miss = self.solve2(lambda x, y: mouth_at(x, y), self.kA, self.c, mid)
        self.misses = [miss]
        # the top and the bottom of the bob: her hips forward and back over the planted knees, and her chest
        self.ends = {}
        for key, d in (("deep", self.p["deep"]), ("top", self.p["deep"] + self.p["bob"])):
            hf, c, miss = self.solve2(lambda x, y: mouth_at(self.kA, y, x), self.hf, self.c, vadd(base, vmul(Z, d)))
            self.ends[key] = (hf, c)
            self.misses.append(miss)

    def her_spec(self, t, kA, hf, c, nod=0.0):
        up = self.upright                                       # facing his head; her left is -hl
        knees = {"L": self.P(kA, -self.ks, 0.05), "R": self.P(kA, self.ks, 0.05)}
        pelvis = self.bend(up, 50.0)
        hips = self.knee_hips(self.rig_b, pelvis, knees["L"], along=kA + hf)
        chest = self.bend(up, c + 0.8 * self.slow(t, 1, 70.0))
        head = self.bend(orient(vmul(Z, -1.0), self.hd), nod)   # face down, crown toward his head
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_b, knees, inward=0.03), "shoulders": (12.0, 4.0)}

    def bodies(self, t):
        w = 1.0 - self.inn(t)                                   # 0 all the way down (on the beat), 1 at the top
        (h0, c0), (h1, c1) = self.ends["deep"], self.ends["top"]
        her = self.her_spec(t, self.kA, h0 + (h1 - h0) * w, c0 + (c1 - c0) * w,
                            nod=4.0 * (self.wave(t, 30.0) - 0.5))
        him = self.lying_him(t, 0.40, 28.0, push=0.3 * self.inn(t))
        return him, her

    def arms(self, t, him, her):
        """Her hands on his thighs near his hips; his hands behind his head, watching (her head is beyond his
        reach)."""
        _a, _r, ph = him
        iw_b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        her_arms = {}
        for s, hs in (("L", "R"), ("R", "L")):   # her left (-hl) on his right thigh
            hip, knee = ph[ra.index["SKEL_%s_Thigh" % hs]], ph[ra.index["SKEL_%s_Calf" % hs]]
            on = vadd(hip, vmul(vsub(knee, hip), 0.35))
            out = self.outward(on)
            # elbows back toward her knees, a little out: her forearms along his thighs (out and up, they flared)
            her_arms[s] = {"target": vadd(on, vmul(Z, 0.095)),
                           "pole": vadd(vadd(vmul(self.hd, -0.8), vmul(out, 0.45)), vmul(Z, -0.1)),
                           "hand": (vadd(self.hd, vmul(out, 0.3)), vmul(Z, -1.0)), "grip": 12.0}
        return hands_behind_head(self, him), her_arms

    def touch_distance(self, sa, sb, him, her):
        m = mouth(self.rig_b, her)
        base = contact(sa, MALE_BASE)
        d = vsub(m, base)
        return math.hypot(dot(d, self.hd), dot(d, self.hl))   # off the line held up over the base

    def summary(self):
        return "her knees %.2f m along; the mouth's solve missed by %s mm" % (
            self.kA, ", ".join("%.1f" % (1000 * m) for m in self.misses))
