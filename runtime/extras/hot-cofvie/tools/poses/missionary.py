"""The missionary position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PALM_AT, PARTNER_ROCK, Scene, Y, Z, bisect, build, contact, elbow_at


@register("missionary")
class Missionary(Scene):
    """She lies on her back, knees up and apart, feet flat on the surface; he is over her on straight arms, hands
    planted beside her shoulders, legs out behind him on his toes, and thrusts: his hips go in and out along her
    (a little down into her), his pelvis tucking as he goes in, his chest following late; she is pushed toward her
    head a little with each thrust; her hands hold his upper arms."""
    looks = {"his": ("face", "pelvis"), "her": ("face", None)}
    extra = {"stroke": 0.09, "spread": 0.36}
    ANKLE = 0.19   # his ankles' height on the balls of his feet (the ball 3.5 cm up, under the ankle)

    def prepare(self):
        ra = self.rig_a
        self.her_chest = self.rest_on_back(self.rig_b, self._her_at)
        self.into = unit(vadd(vmul(self.hd, math.cos(math.radians(20))), vmul(Z, -math.sin(math.radians(20)))))
        self.his_chest, self.hands, self.ankle_along = 30.0, None, None
        self.ankle_along = self._ankles()
        # his chest raised until his straight arms reach the surface beside her shoulders (mid stroke)
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        side = 0.27
        sh = [ra.index["SKEL_%s_UpperArm" % s] for s in "LR"]

        def shoulder_h(angle):
            self.his_chest = angle
            pos = build(ra, self.his(t_mid, self.her(t_mid)))[2]
            return min(pos[i][2] for i in sh) - self.surf
        lat = side - abs(dot(vsub(build(ra, self.his(t_mid, self.her(t_mid)))[2][sh[0]], self.base), self.hl))
        want = 0.055 + math.sqrt(max(0.0, (0.94 * self.arm_reach(ra)) ** 2 - lat * lat))
        self.his_chest = bisect(shoulder_h, 0.0, 60.0, want)
        self.ankle_along = self._ankles()
        pos = build(ra, self.his(t_mid, self.her(t_mid)))[2]
        self.hands = {}
        for s, i in zip("LR", sh):
            along = dot(vsub(pos[i], self.base), self.hd) + 0.04
            self.hands[s] = self.P(along, -side if s == "L" else side, 0.055)   # his left is -hl; fingertips on it

    def _ankles(self):
        """Where his tiptoes go: his left hip joint 97 % of his leg's length from its ankle at the deepest point (at 99 %
        his knees jumped 33 mm a frame; bent much more, they sag into the surface)."""
        ra = self.rig_a
        self.ankle_along = None
        spec = self.his(0.0, self.her(0.0))
        a, r = ra.chains["legL"][0], ra.chains["legR"][0]
        hip = vadd(spec["hips"], qrot(spec["pelvis"], vsub(ra.pos[a], vmul(vadd(ra.pos[a], ra.pos[r]), 0.5))))
        leg = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        rel = vsub(hip, self.P(0.0, -0.13, self.ANKLE))
        across, up = dot(rel, self.hl), rel[2]
        return dot(vsub(hip, self.base), self.hd) - math.sqrt(max(0.0, (0.97 * leg) ** 2 - across ** 2 - up ** 2))

    def _her_at(self, angle):
        self.her_chest = angle
        return self.her(0.0)

    def her(self, t):
        ph, inn = self.phase(t), self.inn(t)
        hd = self.hd
        pelvis = self.bend(self.on_back, -14.0 - 3.0 * inn)        # tucked, a little more as he goes in
        chest = self.bend(self.on_back, self.her_chest + 2.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 2.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.on_back, self.her_chest + 16.0 + 6.0 * (self.wave(t, 18.0) - 0.5)
                                   + 5.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 120.0))   # looking up at him, rocked a little after his thrust
        legs = {}
        for s, side in (("L", self.p["spread"]), ("R", -self.p["spread"])):   # her left is hl
            out = self.outward(self.P(0.0, side, 0.0))
            legs[s] = {"target": self.P(-0.58, side, 0.075), "pole": vadd(Z, vmul(out, 0.9)),
                       "foot": (vadd(vmul(hd, -1.0), vmul(out, 0.35)), Z)}
        # pushed toward her head by each thrust (lying, about two thirds of standing's partner rock)
        rock = 0.66 * PARTNER_ROCK / (1.0 - 0.66 * PARTNER_ROCK) * self.p["stroke"]
        return {"hips": self.P(-0.10 + rock * inn + 0.008 * self.jolt(t, 4.0), 0.0, 0.13), "pelvis": pelvis,
                "chest": chest, "head": head,
                "legs": legs}

    def his(self, t, her):
        ph, inn = self.phase(t), self.inn(t)
        hd = self.hd
        base = vsub(contact(her, FEMALE_VULVA), vmul(self.into, self.p["stroke"] * (1.0 - inn)))
        # his body tilts up as one, from his toes to his raised chest: the pelvis takes part of the chest's rise
        # (all in the chest bends his lower back into a sway); it tucks as he goes in
        pelvis = self.bend(self.on_front, -0.45 * self.his_chest + 6.0 - 10.0 * inn)
        hips = vsub(base, qrot(pelvis, MALE_BASE))
        chest = self.bend(self.on_front, -self.his_chest + 5.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.on_front, -self.his_chest + 30.0 + 4.0 * (self.wave(t, -50.0) - 0.5)
                                   + 3.0 * self.jolt(t, 10.0)),
                         -4.0 * self.slow(t, 1, 150.0))   # looking down at her, leading the thrust
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        if self.ankle_along is not None:
            # on the balls of his feet: each foot points down (25 degrees toward his head), its ball under the ankle,
            # the shoe's toes bent 30 degrees more onto the surface (2026-12-10: toes aimed at his head and laid flat
            # crushed the shoes)
            a = math.radians(25.0)
            toes = vadd(vmul(Z, -math.cos(a)), vmul(hd, math.sin(a)))
            top = vadd(vmul(hd, math.cos(a)), vmul(Z, math.sin(a)))
            b = math.radians(55.0)
            toe = (vadd(vmul(Z, -math.cos(b)), vmul(hd, math.sin(b))), vadd(vmul(hd, math.cos(b)), vmul(Z, math.sin(b))))
            # nearly straight legs (97 % at the deepest point), knees bending down and a little out: bent more, a
            # nearly level leg sags into the surface; out more, the legs splay like a frog's
            spec["legs"] = {s: {"target": self.P(self.ankle_along, side, self.ANKLE),
                                "pole": vadd(vmul(Z, -1.0), vmul(self.hl, 0.35 if side > 0 else -0.35)),
                                "foot": (toes, top), "toe": toe} for s, side in (("L", -0.13), ("R", 0.13))}
        if self.hands:
            spec["arms"] = {}
            for s, at in self.hands.items():
                out = self.outward(at)
                spec["arms"][s] = {"target": at, "pole": vadd(vmul(hd, -1.0), out),
                                   "hand": (vadd(hd, vmul(out, 0.2)), vmul(Z, -1.0)), "grip": FLAT}
        return spec

    def bodies(self, t):
        her = self.her(t)
        return self.his(t, her), her

    def arms(self, t, him, her):
        """Her hands on his flanks, below his ribs, palms on them, fingers up round his sides (on his upper arms
        her fingers went through them)."""
        iw, _roots, pos = him
        ra = self.rig_a
        sp = ra.index["SKEL_Spine3"]
        turn_ = qmul(iw[sp], R.qinv(ra.rot[sp]))
        his_left, front = qrot(turn_, (-1.0, 0.0, 0.0)), qrot(turn_, Y)
        arms = {}
        for s in "LR":
            side = self.outward(self.P(0.0, 1.0 if s == "L" else -1.0, 0.0))   # her left is hl
            sign = 1.0 if dot(his_left, side) > 0 else -1.0
            flank = vadd(vadd(pos[sp], vmul(his_left, sign * 0.20)), vmul(front, 0.04))   # his ribs' side, the palm
            # elbows down: out to the side, her upper arms crossed his planted forearms
            arms[s] = {"target": flank, "pole": vadd(vmul(Z, -1.0), vmul(side, 0.15)),
                       "hand": (vadd(Z, vmul(self.hd, -0.2)), vmul(side, -1.0)), "grip": 35.0}
        return None, arms

    def summary(self):
        return "his chest raised %.0f degrees, her chest %.0f" % (self.his_chest, self.her_chest)


@register("edgemissionary")
class EdgeMissionary(Scene):
    """On the edge of a bed (or sofa, bench; `surface` its height): she lies on her back across it, her hips at its
    front edge, her legs straight up and apart in a V; he stands on the floor between them, facing her, feet wide and
    knees bent out to her height, holding the outsides of her thighs, and thrusts (level, a little down into her; his
    pelvis tucking as he goes in); she is pushed up the bed a little with each thrust; her hands grip the cover beside
    her hips."""
    looks = {"his": ("face", "pelvis"), "her": ("face", None)}
    extra = {"stroke": 0.08, "surface": 0.55, "at": 1.05, "head": "back", "spread": 0.58, "raise": 0.62}
    contacts = Scene.STRADDLE   # his thighs against the backs of hers
    EDGE = -0.10          # the edge from her hip joints, toward her feet (her bottom on it)
    FEET = (0.40, 0.38)   # his feet: back from the edge, apart from the middle (wide: his knees out, not into it)

    def prepare(self):
        self.rock = 0.5 * PARTNER_ROCK / (1.0 - 0.5 * PARTNER_ROCK) * self.p["stroke"]
        self.her_chest = 20.0
        self.her_chest = self.rest_on_back(self.rig_b, self._her_at)
        self.into = unit(vadd(vmul(self.hd, math.cos(math.radians(10))), vmul(Z, -math.sin(math.radians(10)))))
        self.set_edge(self.EDGE)

    def _her_at(self, angle):
        self.her_chest = angle
        return self.her(0.0)

    def her(self, t):
        inn = self.inn(t)
        hd = self.hd
        pelvis = self.bend(self.on_back, -22.0 - 3.0 * inn)        # tucked: her legs are up
        chest = self.bend(self.on_back, self.her_chest + 2.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 2.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.on_back, self.her_chest + 22.0 + 6.0 * (self.wave(t, 18.0) - 0.5)
                                   + 5.0 * self.jolt(t, 20.0)),
                         5.0 * self.slow(t, 1, 120.0))   # her head raised a little, looking at him
        legs = {}
        for s, side in (("L", self.p["spread"]), ("R", -self.p["spread"])):   # her left is hl
            out = self.outward(self.P(0.0, side, 0.0))
            # up and wide apart, a little toward him, knees out: her shins stand outside his arms; toes up, the tops
            # of the feet toward her
            legs[s] = {"target": self.P(-0.10, side, self.p["raise"]),
                       "pole": unit(vadd(vadd(vmul(Z, 0.4), vmul(out, 1.0)), vmul(hd, -0.3))),
                       "foot": (unit(vadd(Z, vmul(out, 0.15))), hd)}
        return {"hips": self.P(self.rock * inn + 0.006 * self.jolt(t, 4.0), 0.0, 0.13), "pelvis": pelvis,
                "chest": chest, "head": head, "legs": legs}

    def his(self, t, her):
        inn = self.inn(t)
        pelvis = self.bend(self.upright, 4.0 - 10.0 * inn)    # facing her (hd); tucking as he goes in
        hips = vsub(vsub(contact(her, FEMALE_VULVA), qrot(pelvis, MALE_BASE)),
                    vmul(self.into, self.p["stroke"] * (1.0 - inn)))
        chest = self.bend(self.upright, 28.0 + 6.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.upright, 42.0 + 5.0 * (self.wave(t, -50.0) - 0.5) + 3.0 * self.jolt(t, 10.0)),
                         -4.0 * self.slow(t, 1, 150.0))   # leaning in over her, looking down at her
        along, side = self.FEET
        legs = {}
        for s, sd in (("L", -side), ("R", side)):   # his left is -hl (he faces hd)
            out = vmul(self.hl, 1.0 if sd > 0 else -1.0)
            legs[s] = {"target": self.P(self.EDGE - along, sd, -self.p["surface"] + 0.085),
                       "pole": unit(vadd(vmul(self.hd, 0.45), vmul(out, 0.9))),     # knees out over the feet
                       "foot": (unit(vadd(self.hd, vmul(out, 0.5))), Z)}
        return {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head, "legs": legs}

    def bodies(self, t):
        her = self.her(t)
        return self.his(t, her), her

    def arms(self, t, him, her):
        """His hands on her thighs halfway to the knees, on the side that faces his shoulder (palms on them,
        fingers on along his arm's line); hers gripping the cover beside her hips, fingers toward her feet."""
        _b, _q, pb = her
        _a, _r, pa = him
        rb, ra = self.rig_b, self.rig_a
        his, hers = {}, {}
        for s in "LR":
            her_side = "L" if s == "R" else "R"    # facing each other: his left hand takes her right thigh
            hip, knee = pb[rb.index["SKEL_%s_Thigh" % her_side]], pb[rb.index["SKEL_%s_Calf" % her_side]]
            out = self.outward(knee)
            up = unit(vsub(knee, hip))
            mid = vadd(hip, vmul(vsub(knee, hip), 0.5))
            sh = pa[ra.index["SKEL_%s_UpperArm" % s]]
            to = vsub(sh, mid)
            n = unit(vsub(to, vmul(up, dot(to, up))))          # from the thigh's axis toward his shoulder
            on = vadd(mid, vmul(n, THIGH_HOLD))
            palm = vmul(n, -1.0)
            pole = vadd(vmul(Z, -1.0), vmul(out, 0.8))
            way = vsub(on, sh)                                  # fingers on along his forearm's line (wrist straight)
            for _ in range(3):
                fingers = unit(vsub(way, vmul(palm, dot(way, palm))))
                target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
                way = vsub(target, elbow_at(ra, s, sh, target, pole))
            his[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": EM_GRIP}
            side = 0.30 if s == "L" else -0.30   # her left is hl
            sout = self.outward(self.P(0.0, side, 0.0))
            hers[s] = {"target": self.P(0.06, side, 0.06), "pole": vadd(sout, vmul(Z, 0.4)),
                       "hand": (unit(vadd(vmul(self.hd, -1.0), vmul(sout, 0.3))), vmul(Z, -1.0)), "grip": 40.0}
        return his, hers

    def summary(self):
        return "her chest %.0f degrees" % self.her_chest


THIGH_HOLD = 0.09                 # edge missionary: his palm on her thigh, from its axis
EM_GRIP = -6.0                    # edge missionary: his fingers straightened a little, flat on her thigh (at 18 their
#   curl went 43 mm into it; 2026-12-12)
