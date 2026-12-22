"""The walllift position of the pose builder (see poses/__init__.py): standing, he holds her up against the wall."""
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qrot
from . import register
from .common import FEMALE_VULVA, MALE_BASE, Z, bisect, contact
from .common_car import CarScene
from .common_wall import WALL_STAND, WALL_Y, WallScene
from .standingcarry import StandingCarry


@register("walllift")
class WallLift(StandingCarry, WallScene):
    """Wall, lifted (Order 71, 2026-12-16): he stands facing the wall (y = 0, poses/common_wall.py), feet apart, knees a
    little bent, leaning in; he holds her up with her back and bottom on the wall (within 1 cm of it), both her legs round
    his waist (knees beside it, shins crossed behind him), his hands under her thighs (`under_at` of the way from her hip
    joint to her knee); her arms are round his neck, her hands flat on the tops of his shoulders behind it. He lifts and
    lowers her along his shaft's line (`stroke` m, `shaft` degrees from his front toward his up), his hips tucking up into
    her. head=front: he faces the wall (-y); she faces him."""
    looks = {"his": ("face", None), "her": ("face", None)}
    extra = dict(StandingCarry.extra, **dict(WallScene.neck_extra, hup=0.6, span=0.14), head="front", strokes=6.0, at=0.30 + WALL_STAND, lean=-3.0, herlean=-8.0,
                 touch=0.003, under_at=0.50, tz=0.5, sz=-0.6, ptilt=-12.0, nod=6.0, ud=0.11, hin=1.0, ptw=-1.0, epo=0.3, epd=0.9, shaft=50.0, shift=0.0, hfs=0.17)
    contacts = StandingCarry.contacts | frozenset({("head", "head")})
    wall_touch = (("her", ("bottom",), "her bottom"), ("her", ("chest", "belly", "shoulders", "neck"), "her back"))

    def prepare(self):
        ra = self.rig_a
        p = self.p
        self.face = vmul(self.hd, -1.0)                  # her way: away from the wall, toward him
        self.facing = self.orient_face()
        leg = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        self.his_h = 0.085 + math.sqrt((0.93 * leg) ** 2 - 0.07 ** 2 - 0.08 ** 2)
        p["shift"] = 0.0
        self.fix_y = False
        self.feet = {"L": self.P(-0.07, -p["hfs"], 0.085), "R": self.P(-0.07, p["hfs"], 0.085)}   # his left is -hl
        times0 = self.sample_times()
        ys = [self.her(t, self.his(t))["hips"][1] for t in times0]
        self.her_y = sum(ys) / len(ys)
        self.fix_y = True
        self.feet = {"L": self.P(-0.07, -p["hfs"], 0.085), "R": self.P(-0.07, p["hfs"], 0.085)}   # his left is -hl
        # the wall: her back and bottom against it. The lean first (her back's gap the bottom's), then his distance
        times = self.sample_times()
        back = ("chest", "belly", "shoulders", "neck")

        def lean_gap(lean):
            p["herlean"] = lean
            return self.trunk_gap("her", back, times) - self.trunk_gap("her", ("bottom",), times)
        p["herlean"] = bisect(lean_gap, -30.0, 25.0, 0.0, 24)
        shift = self.trunk_gap("her", ("bottom",), times) - p["touch"]    # + : her bottom is too far off: toward the wall
        p["shift"] = shift
        self.her_y = self.her_y - shift         # her line out from the wall moves with him (along hd = -y)
        self.feet = {"L": self.P(-0.07 + shift, -p["hfs"], 0.085), "R": self.P(-0.07 + shift, p["hfs"], 0.085)}

    def orient_face(self):
        from .common import orient, Z as up
        return orient(self.face, up)

    fix_y = False
    her_y = 0.0

    def her(self, t, him):
        """Her body: StandingCarry's, but held against the wall: her hips stay on one line out from it (she slides up and
        down the wall as he lifts and lowers her: the hips' height follows the stroke, their distance is `her_y`, set in
        prepare) and her trunk hardly moves (her pelvis `ptilt` degrees back, 1.5 more at the top of the stroke)."""
        p = self.p
        inn = self.inn(t)
        lift = 1.0 - inn
        target = vadd(contact(him, MALE_BASE), vmul(self.shaft_line(him), p["depth"] + p["stroke"] * lift))
        pelvis = self.bend(self.facing, p["ptilt"] + 0.8 * lift)         # tipped back, her vulva toward him
        chest = self.bend(self.facing, p["herlean"] + 0.4 * (self.wave(t, 15.0) - 0.5) + 0.2 * self.slow(t, 1, 90.0)
                          + 0.15 * self.jolt(t, 10.0))
        head = self.look(self.bend(self.facing, p["herlean"] + p["nod"] + 2.0 * self.jolt(t, 20.0)), 3.0 * self.slow(t, 1, 200.0))
        h = vsub(target, qrot(pelvis, FEMALE_VULVA))
        spec = {"hips": (h[0], self.her_y if self.fix_y else h[1], h[2]), "pelvis": pelvis, "chest": chest, "head": head}
        legs = {}
        for s, side in (("L", 1.0), ("R", -1.0)):                         # her left is hl
            out = vmul(self.hl, side)
            thigh = vadd(vadd(vmul(out, 0.62), vmul(self.face, 0.75)), vmul(Z, p["tz"]))
            shin = vadd(vadd(vmul(self.face, 0.70), vmul(out, -0.62)), vmul(Z, p["sz"]))
            legs[s] = self.leg(self.rig_b, spec, s, thigh, shin, pole=vadd(out, Z))
        spec["legs"] = legs
        return spec

    def his(self, t):
        spec = StandingCarry.his(self, t)
        s = self.p["shift"]
        spec["hips"] = vadd(spec["hips"], vmul(self.hd, s))
        return spec

    def arms(self, t, him, her):
        """Her hands on the tops of his shoulders behind his neck; his hands under her thighs, the palms up and the
        fingers on toward her hip."""
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb, p = self.rig_a, self.rig_b, self.p
        hers = self.neck_arms(ph, pb)
        his = {}
        for s in "LR":                                                   # his hand s goes under her thigh s' (his left: her right)
            her_s = "R" if s == "L" else "L"
            hip, knee = pb[rb.index["SKEL_%s_Thigh" % her_s]], pb[rb.index["SKEL_%s_Calf" % her_s]]
            along = unit(vsub(knee, hip))
            side = vmul(self.hl, -1.0 if s == "L" else 1.0)              # his left is -hl
            palm = unit(vsub(Z, vmul(along, dot(Z, along))))             # up, square to the thigh: toward it from below
            on = vsub(vadd(hip, vmul(vsub(knee, hip), p["under_at"])), vmul(palm, p["ud"]))
            palm = unit(vadd(palm, vmul(side, p["ptw"])))                # the palm turned out (+) or in (-)
            pole = unit(vadd(vmul(side, p["epo"]), vmul(Z, -p["epd"])))
            way = unit(vadd(self.hd, vmul(side, -p["hin"])))             # the fingers on toward the wall, a little in
            target, fingers = CarScene.grip_on(self, ra, s, ph[ra.index["SKEL_%s_UpperArm" % s]], on, palm, pole, way)
            his[s] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 30.0}
        return his, hers

    def summary(self):
        return "his hips %.2f m up; her vulva %.3f m up his shaft at the deepest, %.3f at the top; her back %.0f mm from the " \
               "wall" % (self.his_h, self.p["depth"], self.p["depth"] + self.p["stroke"], 1000 * self.p["touch"])
