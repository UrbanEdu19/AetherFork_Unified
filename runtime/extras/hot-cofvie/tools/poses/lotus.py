"""The lotus position(s) of the pose builder (see poses/__init__.py)."""
import math
from gtav_retarget import qrot
from bvh_retarget import unit, vadd, vmul, vsub
from . import register
from .common import FEMALE_VULVA, MALE_BASE, SEAT_SLOPE, SH_DROOP, SH_ELBOW_DOWN, SH_FRONT, SH_GRIP, SH_IN, SH_UP, Scene, Z, contact, orient


@register("lotus")
class Lotus(Scene):
    """Seated face to face: he sits on the surface, legs out in front and apart, leaning back a little, his hands
    on her waist; she sits in his lap between his thighs facing him, her knees beside his waist and her feet down
    behind him, her hands on his shoulders, and rocks her hips along his lap (her pelvis tipping with it); he rocks
    with her."""
    looks = {"his": ("face", "chest"), "her": ("face", None)}
    # herlean: her chest back (degrees); up: her vulva up his shaft from its base (Order 46: nearer his base)
    extra = {"strokes": 5.0, "rock": 0.025, "at": 0.6, "herlean": 12.0, "up": 0.09}

    def prepare(self):
        self.face = vmul(self.hd, -1.0)
        self.facing = orient(self.face, Z)                # her; her left is hl
        self.feet = None
        her = self.her(self.p["seconds"] / (4 * self.p["strokes"]))
        self.feet = {s: her["legs"][s]["target"] for s in "LR"}

    def his(self, t):
        ph, inn = self.phase(t), self.inn(t)
        hd = self.hd
        rock = 2.0 * (self.wave(t, 20.0) - 0.5)
        pelvis = self.bend(self.upright, -10.0 - 2.0 * rock)
        chest = self.bend(self.upright, -16.0 + 1.5 * rock + 1.0 * self.slow(t))
        head = self.look(self.bend(self.upright, 2.0 + 2.0 * math.cos(ph - 1.0) + 2.0 * self.jolt(t, 15.0)),
                         3.0 * self.slow(t, 1, 80.0))
        a = math.radians(20.0)
        toes = vadd(vmul(Z, math.cos(a)), vmul(hd, math.sin(a)))
        top = vadd(vmul(hd, -math.cos(a)), vmul(Z, math.sin(a)))
        leg = self.rig_a.length[self.rig_a.chains["legL"][1]] + self.rig_a.length[self.rig_a.chains["legL"][2]]
        legs = {s: {"target": self.P(0.96 * leg, side, 0.07), "pole": vadd(Z, vmul(self.hl, 0.3 * (1 if side > 0 else -1))),
                    "foot": (toes, top)} for s, side in (("L", -0.42), ("R", 0.42))}   # his left is -hl; nearly flat,
        # spread: her hips settle between his thighs (with his legs together they sat on them, far above his base)
        return {"hips": self.P(0.0, 0.0, 0.10), "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def her(self, t, him=None):
        ph = self.phase(t)
        him = him or self.his(t)
        base = contact(him, MALE_BASE)
        shaft = qrot(him["pelvis"], unit((0.0, 0.7, 0.7)))
        g = 2.0 * (self.inn(t) - 0.5)                    # +1 pressed in (on the beat), -1 back
        pelvis = self.bend(self.facing, -8.0 - 7.0 * g)  # tipping her pelvis as she grinds
        # in his lap between his thighs, her vulva `up` (9 cm) up his shaft from its base
        target = vadd(vadd(base, vmul(shaft, self.p["up"])), vmul(self.face, -self.p["rock"] * (1.0 - self.inn(t))))
        hips = vsub(target, qrot(pelvis, FEMALE_VULVA))
        chest = self.bend(self.facing, -self.p["herlean"] + 3.0 * math.sin(ph - 0.8) + 1.0 * self.slow(t, 1, 90.0))
        head = self.look(self.bend(self.facing, 6.0 + 2.0 * math.sin(ph - 1.3) + 3.0 * self.jolt(t, 20.0)),
                         4.0 * self.slow(t, 1, 200.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        legs = {}
        for s, side in (("L", 1.0), ("R", -1.0)):        # her left is hl
            # her knees beside his waist (her legs round him; laid toward his back, they went through his hips),
            # her shins down behind him
            out = vmul(self.hl, side)
            hip = self.hip_joint(self.rig_b, spec, s)
            knee_at = self.P(-0.02, 0.33 * side, hip[2] - self.surf + 0.06)
            l1, l2 = (self.rig_b.length[self.rig_b.chains["leg" + s][k]] for k in (1, 2))
            knee = vadd(hip, vmul(unit(vsub(knee_at, hip)), l1))
            drop = min(l2 * 0.98, knee[2] - (self.surf + 0.07))   # the shin down to the surface behind him
            shin = vadd(vmul(Z, -drop), vmul(unit(vadd(self.face, vmul(out, 0.15))), math.sqrt(max(0.0, l2 * l2 - drop * drop))))
            leg = self.leg(self.rig_b, spec, s, vsub(knee_at, hip), shin, pole=vadd(out, Z))
            if self.feet:   # planted (laid at mid stroke): the knee gives as she rocks
                leg = {"target": self.feet[s], "pole": vadd(out, Z)}
            leg["foot"] = (vadd(self.face, vmul(out, 0.3)), Z)
            legs[s] = leg
        spec["legs"] = legs
        return spec

    def bodies(self, t):
        him = self.his(t)
        return him, self.her(t, him)

    def arms(self, t, him, her):
        """Her hands on his shoulders (holding on, arms bent), his on the sides of her waist (wrapped round each
        other's backs, the arms went through the bodies)."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        hers, his = {}, {}
        for s in "LR":
            her_side = vmul(self.hl, 1.0 if s == "L" else -1.0)        # her left is hl
            # her hands on the fronts of his shoulders, elbows out to the sides: on top of them, elbows down and
            # back, her hands and forearms sank into his shoulders and chest (the owner, 2026-12-12: "arms and legs
            # are clipping"; a hug over his shoulders put her forearms through them: two joints cannot drape)
            sh = ph[ra.index["SKEL_%s_UpperArm" % ("R" if s == "L" else "L")]]   # his shoulder on that side
            hers[s] = {"target": vadd(sh, vadd(vmul(Z, SH_UP), vmul(self.face, -SH_FRONT))),
                       "pole": vadd(vadd(her_side, vmul(Z, -SH_ELBOW_DOWN)), vmul(self.face, -0.3)),
                       "hand": (unit(vadd(vadd(self.face, vmul(Z, -SH_DROOP)), vmul(her_side, -SH_IN))), vmul(Z, -1.0)),
                       "grip": SH_GRIP}
            his_side = vmul(self.hl, -1.0 if s == "L" else 1.0)        # his left is -hl
            waist = pb[rb.index["SKEL_Spine1"]]
            at = vadd(vadd(waist, vmul(his_side, 0.175)), vmul(self.face, -0.02))
            his[s] = {"target": at, "pole": vadd(his_side, vmul(Z, -0.6)),     # fingers round toward her back
                      "hand": (vadd(vmul(self.face, -1.0), vmul(Z, 0.2)), vmul(his_side, -1.0)), "grip": 30.0}
        return his, hers

    def summary(self):
        return "rocking %.0f mm along his lap" % (1000 * self.p["rock"])


@register("edgelotus")
class EdgeLotus(Lotus):
    """Lotus on an edge (a bed, bench or sofa; `surface` is the seat's height over the floor): he sits on the edge,
    his thighs forward and apart, his feet flat on the floor; she sits in his lap facing him, her knees on the seat
    beside his hips and her shins on it behind him, her hands on his shoulders, and rocks as in lotus."""
    extra = dict(Lotus.extra, surface=0.45, at=0.80, head="front")
    EDGE = 0.30   # the seat's front edge from his hip joints, toward his knees

    def prepare(self):
        Lotus.prepare(self)
        # a higher seat (a bed) slopes his thighs down to his feet on the floor: the edge nearer his hips, or his
        # thighs went 5 cm into it (0.55 m: 51 mm)
        self.set_edge(self.EDGE - SEAT_SLOPE * max(0.0, self.p["surface"] - 0.45))

    def his(self, t):
        spec = Lotus.his(self, t)
        hd = self.hd
        thigh = self.rig_a.length[self.rig_a.chains["legL"][1]]
        legs = {}
        for s, side in (("L", -0.20), ("R", 0.20)):   # his left is -hl
            out = vmul(self.hl, 1.0 if side > 0 else -1.0)
            toes = unit(vadd(hd, vmul(out, 0.25)))
            legs[s] = {"target": self.P(0.92 * thigh + 0.06, side, -self.p["surface"] + 0.09),    # the ankle
                       "pole": unit(vadd(vadd(hd, vmul(Z, 0.6)), vmul(out, 0.3))),                # knee forward, out
                       "foot": (toes, Z)}                                                         # flat on the floor
        spec["legs"] = legs
        return spec
