"""The carbackseat position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PARTNER_ROCK, Scene, Z, build, contact
from .common_car import CarScene, _box_sdf
from .missionary import EdgeMissionary, Missionary


# A car's back seat (CarBackSeat), as the front's: ASSUMED numbers, each a scene parameter.
BENCH = {
    "surface": 0.30,    # the bench's cushion over the rear floor
    "bench": 1.30,      # the bench's length between the doors' inner trims
    "benchd": 0.48,     # its depth: from the foot of its back to its front edge
    "back": 26.0,       # its back's angle back from upright
    "backh": 0.62,      # its back's top, along the back
    "roof": 0.93,       # the headliner over the bench (lower than the front's)
    "knee": 0.22,       # the front seats' backs ahead of the bench's front edge
    "armrest": 0.20,    # the doors' armrests over the bench (each 0.08 deep, out from the door)
}


# a car scene (not built by setup.py yet: an offline mock-up, the cabin's numbers assumed)
@register("carbackseat")
class CarBackSeat(CarScene):
    """On the back seat, across the car: she lies on her back along the bench, her head toward the left door (hd),
    her knees up and apart, feet on the bench; he kneels on the bench between her knees, leaning over her on his hands
    (planted on the bench beside her chest), and thrusts: his hips on the arc his planted knees allow (as doggy), his
    pelvis tucking as he goes in; she is pushed toward the door a little with each thrust. The bench's length (`bench`,
    between the doors) is the limit: his shins go back and out over the bench's front edge (`shins` degrees toward the
    footwell; straight back, his feet would be in the right door). The frame: hd across the car (head=left: -x), hl
    the car's forward (+y), P(0, 0, 0) the bench's middle on its cushion, `at` m in front of the origin."""
    looks = {"his": ("face", "pelvis")}   # hers: along her body to him (turned to his face, her propped head tipped
    #   back 9 cm into the door)
    # prop: her chest raised against the left door (degrees; her hips placed for her head to clear it by `gap` m);
    # shins: his shins turned from straight back toward the footwell (degrees); lean: his chest forward
    extra = dict(BENCH, head="left", at=0.0, stroke=0.06, spread=0.20, lean=75.0, shins=65.0, ks=0.13, hands=0.26,
                 prop=40.0, gap=0.04, hold=1.0)
    contacts = Scene.STRADDLE

    def back_coords(self, q, seat=None):
        """q in the bench back's frame: (in front of its face, along the bench, up along it)."""
        g = math.radians(self.p["back"])
        a, s, h = q[1] + self.p["benchd"] / 2.0, q[0], q[2]   # forward from the back's foot; along the bench
        return a * math.cos(g) + h * math.sin(g), s, -a * math.sin(g) + h * math.cos(g)

    def from_back(self, w, s, u, seat=None):
        g = math.radians(self.p["back"])
        return s, w * math.cos(g) - u * math.sin(g) - self.p["benchd"] / 2.0, w * math.sin(g) + u * math.cos(g)

    def make_cabin(self):
        p = self.p
        L, D = p["bench"] / 2.0, p["benchd"] / 2.0
        front = D + p["knee"]
        sol = [("roof", "hard", lambda q: p["roof"] - q[2]),
               ("left door", "hard", lambda q: L - q[0]), ("right door", "hard", lambda q: L + q[0]),
               ("front seats' backs", "padded", lambda q: _box_sdf(q, (-L, front, -p["surface"]), (L, front + 0.3, 0.9))),
               ("bench back", "padded", lambda q: _box_sdf(self.back_coords(q), (-0.14, -L, -0.05), (0.0, L, p["backh"])))]
        for sign, name in ((1.0, "left armrest"), (-1.0, "right armrest")):
            lo, hi = (L - 0.08, -D, 0.0), (L, D, p["armrest"])
            if sign < 0:
                lo, hi = (-L, -D, 0.0), (-L + 0.08, D, p["armrest"])
            sol.append((name, "padded", lambda q, lo=lo, hi=hi: _box_sdf(q, lo, hi)))
        self.solids = sol

    def surface_at(self, pt):
        a, s, _h = self.loc(pt)
        if abs(a) <= self.p["bench"] / 2.0 and abs(s) <= self.p["benchd"] / 2.0 + 0.02:
            return self.surf
        return -1.0

    def outlines(self):
        p = self.p
        L, D = p["bench"] / 2.0, p["benchd"] / 2.0
        out = []
        seat_c, car_c, roof_c = (150, 150, 150), (170, 130, 80), (190, 190, 190)

        def box(corner, colour):
            for a in range(2):
                for b in range(2):
                    for ax in range(3):
                        ends = []
                        for e in range(2):
                            ijk = [a, b]
                            ijk.insert(ax, e)
                            ends.append(self.W(corner(*ijk)))
                        out.append((ends, colour))
        box(lambda i, j, k: ((-L, L)[i], (-D, D)[j], (-p["surface"], 0.0)[k]), seat_c)
        box(lambda i, j, k: self.from_back((-0.14, 0.0)[i], (-L, L)[j], (-0.05, p["backh"])[k]), seat_c)
        front = D + p["knee"]
        box(lambda i, j, k: ((-L, L)[i], (front, front + 0.3)[j], (-p["surface"], 0.9)[k]), car_c)
        for sx in (-L, L):
            out.append(([self.W((sx, -D - 0.4, -p["surface"])), self.W((sx, front, -p["surface"])),
                         self.W((sx, front, p["roof"])), self.W((sx, -D - 0.4, p["roof"])),
                         self.W((sx, -D - 0.4, -p["surface"]))], roof_c))
            inner = sx - 0.08 if sx > 0 else sx + 0.08
            out.append(([self.W((inner, -D, p["armrest"])), self.W((inner, D, p["armrest"]))], car_c))
        for s in (-D - 0.4, front):
            out.append(([self.W((-L, s, p["roof"])), self.W((L, s, p["roof"]))], roof_c))
        return out

    def car_note(self):
        p = self.p
        return "the bench: %.2f m long, %.2f m deep, %.2f m up; roof %.2f m over it" % (
            p["bench"], p["benchd"], p["surface"], p["roof"])

    def car_prepare(self):
        self.rock = 0.5 * PARTNER_ROCK / (1.0 - 0.5 * PARTNER_ROCK) * self.p["stroke"]
        self.her_chest, self.hips_at = 10.0, 0.0
        self.her_chest = self.rest_on_back(self.rig_b, lambda a: self._her_at(a))   # lying flat, then propped
        self.propped = True
        # her hips along the bench: her head's top `gap` short of the left door (her chest propped `prop` up)
        rb = self.rig_b
        hi = rb.index["SKEL_Head"]
        for _ in range(6):   # body_clip's head: 12 cm up the head from its joint, 9 cm round
            iw, _r, pos = build(rb, dict(self.her(0.0), legs={}))
            top = vadd(pos[hi], qrot(qmul(iw[hi], R.qinv(rb.rot[hi])), (0.0, 0.0, 0.12)))
            reach = max(dot(vsub(x, self.base), self.hd) for x in (pos[hi], top)) + 0.09
            self.hips_at += self.p["bench"] / 2.0 - self.p["gap"] - reach
        self.hands = None
        # his knees and the deepest point (doggy's): moved until his shaft's base is on her vulva there
        self.knee_along, self.along_in = self.hips_at - 0.38, self.hips_at - 0.12
        for _ in range(40):
            her, him = self.her(0.0), self.his(0.0)
            err = vsub(contact(her, FEMALE_VULVA), contact(him, MALE_BASE))
            self.along_in += dot(err, self.hd)
            dx = max(0.05, self.along_in - self.knee_along)
            rise = dot(vsub(him["hips"], self.base), Z) - 0.05
            self.knee_along += 0.7 * err[2] * rise / dx
        # his hands planted on the bench beside her chest, where his arms reach it (mid stroke)
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        pos = build(self.rig_a, self.his(t_mid))[2]
        self.hands = {}
        reach = 0.95 * self.arm_reach(self.rig_a)
        for s in "LR":
            sh = vsub(pos[self.rig_a.index["SKEL_%s_UpperArm" % s]], self.base)
            side = -self.p["hands"] if s == "L" else self.p["hands"]   # his left is -hl
            down, lat = sh[2] - 0.055, abs(side) - abs(dot(sh, self.hl))
            ahead = math.sqrt(max(0.0, reach * reach - down * down - lat * lat))
            self.hands[s] = self.P(dot(sh, self.hd) + ahead, side, 0.055)

    def _her_at(self, angle):
        self.her_chest = angle
        return self.her(0.0)

    def her(self, t):
        inn, hd = self.inn(t), self.hd
        pelvis = self.bend(self.on_back, -18.0 - 3.0 * inn)          # tucked: her knees up
        prop = self.p["prop"] if getattr(self, "hips_at", None) is not None and self.__dict__.get("propped") else 0.0
        chest = self.bend(self.on_back, self.her_chest + prop + 2.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t)
                          + 2.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.on_back, self.her_chest + prop + 18.0 + 5.0 * (self.wave(t, 18.0) - 0.5)
                                   + 4.0 * self.jolt(t, 20.0)), 5.0 * self.slow(t, 1, 120.0))
        h0 = self.hips_at
        legs = {}
        for s, side in (("L", self.p["spread"]), ("R", -self.p["spread"])):   # her left is hl
            out = self.outward(self.P(0.0, side, 0.0))
            legs[s] = {"target": self.P(h0 - 0.46, side, 0.075), "pole": vadd(Z, vmul(out, 0.6)),
                       "foot": (vadd(vmul(hd, -1.0), vmul(out, 0.2)), Z)}
        return {"hips": self.P(h0 + self.rock * inn + 0.006 * self.jolt(t, 4.0), 0.0, 0.13), "pelvis": pelvis,
                "chest": chest, "head": head, "legs": legs}

    def his(self, t):
        inn = self.inn(t)
        lean = self.p["lean"]
        pelvis = self.bend(self.upright, 20.0 - 10.0 * inn)               # leaning in; tucks as he goes in
        knees = {"L": self.P(self.knee_along, -self.p["ks"], 0.05), "R": self.P(self.knee_along, self.p["ks"], 0.05)}
        hips = self.knee_hips(self.rig_a, pelvis, knees["L"],
                              along=self.along_in - (self.p["stroke"] + self.rock) * (1.0 - inn))
        chest = self.bend(self.upright, lean + 5.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.upright, lean - 30.0 + 4.0 * (self.wave(t, -50.0) - 0.5)),
                         -4.0 * self.slow(t, 1, 150.0))
        b = math.radians(self.p["shins"])   # his shins back and out over the bench's front edge (hl)
        face = unit(vadd(vmul(self.hd, math.cos(b)), vmul(self.hl, -math.sin(b))))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head,
                "legs": self.kneeling_legs(self.rig_a, knees, inward=0.0, facing=face)}
        if self.hands and self.p["hold"] < 0.5:
            spec["arms"] = {}
            for s, at in self.hands.items():
                out = self.outward(at)
                spec["arms"][s] = {"target": at, "pole": vadd(vmul(self.hd, -1.0), out),
                                   "hand": (vadd(self.hd, vmul(out, 0.2)), vmul(Z, -1.0)), "grip": FLAT}
        return spec

    def bodies(self, t):
        return self.his(t), self.her(t)

    def arms(self, t, him, her):
        """hold 1 (the default): his hands on her raised thighs (edge missionary's), hers gripping the bench beside her
        hips; hold 0: his planted on the bench beside her chest, hers on his flanks (missionary's: kneeling, his
        straight arms stopped 16 cm short of the bench and her hands 21 cm short of his flanks)."""
        if self.p["hold"] < 0.5:
            return None, Missionary.arms(self, t, him, her)[1]
        his = EdgeMissionary.arms(self, t, him, her)[0]
        hers = {}
        for s in "LR":
            side = 0.22 if s == "L" else -0.22   # her left is hl
            sout = self.outward(self.P(0.0, side, 0.0))
            hers[s] = {"target": self.P(self.hips_at + 0.10, side, 0.06), "pole": vadd(sout, vmul(Z, 0.4)),
                       "hand": (unit(vadd(vmul(self.hd, -1.0), vmul(sout, 0.3))), vmul(Z, -1.0)), "grip": 40.0}
        return his, hers

    def summary(self):
        return "her hips %.2f m along (her head %.2f m from the left door), his knees %.2f m along, deepest at %.2f; her " \
               "chest %.0f+%.0f degrees; %s" % (self.hips_at, self.p["gap"], self.knee_along, self.along_in,
                                                self.her_chest, self.p["prop"], self.car_note())
