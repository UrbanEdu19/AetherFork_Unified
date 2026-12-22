"""The prone position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import body_clip
import math
from bvh_retarget import dot, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import FEMALE_VULVA, FLAT, MALE_BASE, PARTNER_ROCK, Scene, Z, bisect, build, contact, frame_of


def trunk_low(rig, spec, female, names=("hips", "belly", "chest", "breasts")):
    """The lowest point (z) of a body's named capsules (body_clip's: their surface, not the joints) in a pose without
    its limbs."""
    spec = dict(spec)
    spec.pop("legs", None)
    spec.pop("arms", None)
    pose = R.Pose(rig.I, 1, [frame_of(rig, build(rig, spec))])

    def turn_of(p_, f, bone):
        i = rig.index[bone]
        return qmul(p_.frames[f]["rot"][i], R.qinv(rig.rot[i]))
    return min(min(a[2], b[2]) - r for n, a, b, r in body_clip.capsules(pose, 0, female, turn_of) if n in names)


# Order 62: more for it
@register("prone")
class Prone(Scene):
    """Prone (Order 62, 2026-12-15): she lies flat on her front, her trunk resting on the surface, legs straight back
    and apart (`spread` m), her bottom tipped up a little (`arch`), her forearms forward on the surface by her head,
    her head turned to its side; he is over her from behind on straight arms, hands planted beside her chest (`side`
    m out), legs straight back between hers on his toes (`feet` m apart), and thrusts down and forward into her along
    `into` (`dive` degrees below level), her vulva `depth` m up his shaft at the deepest; she is rocked a little."""
    looks = {"his": ("bottom", "face")}
    # tilt: his pelvis (on top of his share of his chest's rise; negative: his hips tucked under toward her); reach:
    # her legs' stretch (of their length)
    extra = {"stroke": 0.07, "arch": 10.0, "spread": 0.17, "dive": 55.0, "depth": 0.056, "strokes": 5.0, "punch": 0.6,
             "chest": -8.0, "side": 0.30, "feet": 0.07, "tilt": -24.0, "reach": 0.8}
    ANKLE = 0.19   # his ankles' height on the balls of his feet (Missionary's)

    def prepare(self):
        ra, rb = self.rig_a, self.rig_b
        a = math.radians(self.p["dive"])
        self.into = unit(vadd(vmul(self.hd, math.cos(a)), vmul(Z, -math.sin(a))))
        self.her_h, self.her_hands = 0.30, None
        self.her_h += self.surf - trunk_low(rb, self.her(0.0), True)   # her trunk resting on the surface
        # his chest raised until his straight arms reach the surface beside her chest (Missionary's way)
        self.his_chest, self.hands, self.ankle_along = 30.0, None, None
        self.ankle_along = self._ankles()
        t_mid = self.p["seconds"] / (4 * self.p["strokes"])
        side = self.p["side"]
        sh = [ra.index["SKEL_%s_UpperArm" % s] for s in "LR"]

        def shoulder_h(angle):
            self.his_chest = angle
            pos = build(ra, self.his(t_mid, self.her(t_mid)))[2]
            return min(pos[i][2] for i in sh) - self.surf
        lat = side - abs(dot(vsub(build(ra, self.his(t_mid, self.her(t_mid)))[2][sh[0]], self.base), self.hl))
        want = 0.055 + math.sqrt(max(0.0, (0.94 * self.arm_reach(ra)) ** 2 - lat * lat))
        self.his_chest = bisect(shoulder_h, 0.0, 70.0, want)
        self.ankle_along = self._ankles()
        pos = build(ra, self.his(t_mid, self.her(t_mid)))[2]
        self.hands = {}
        for s, i in zip("LR", sh):
            along = dot(vsub(pos[i], self.base), self.hd) + 0.04
            self.hands[s] = self.P(along, -side if s == "L" else side, 0.055)   # his left is -hl; fingertips on it
        # her hands: on the surface 30 cm ahead of her shoulders, 14 cm out, laid once
        her = build(rb, self.her(t_mid))[2]
        self.her_hands = {}
        for s in "LR":
            at = her[rb.index["SKEL_%s_UpperArm" % s]]
            self.her_hands[s] = vadd(self.P(dot(vsub(at, self.base), self.hd) + 0.30, 0.0, 0.04), vmul(self.outward(at), 0.14))

    def _ankles(self):
        """Where his tiptoes go: his hip joint 97 % of his leg's length from its ankle at the deepest (Missionary's)."""
        ra = self.rig_a
        self.ankle_along = None
        spec = self.his(0.0, self.her(0.0))
        hip = self.hip_joint(ra, spec, "L")
        leg = ra.length[ra.chains["legL"][1]] + ra.length[ra.chains["legL"][2]]
        rel = vsub(hip, self.P(0.0, -self.p["feet"], self.ANKLE))
        across, up = dot(rel, self.hl), rel[2]
        return dot(vsub(hip, self.base), self.hd) - math.sqrt(max(0.0, (0.97 * leg) ** 2 - across ** 2 - up ** 2))

    def her(self, t):
        inn, hd = self.inn(t), self.hd
        rock = 0.5 * PARTNER_ROCK / (1.0 - 0.5 * PARTNER_ROCK) * self.p["stroke"]
        pelvis = self.bend(self.on_front, self.p["arch"] + 2.0 * inn)
        c = self.p["chest"]
        chest = self.bend(self.on_front, c + 2.0 * (self.wave(t, 10.0) - 0.5) + 1.0 * self.slow(t) + 1.5 * self.jolt(t, 8.0))
        head = self.look(self.bend(self.on_front, c - 35.0 + 3.0 * self.jolt(t, 20.0)), 50.0 + 3.0 * self.slow(t, 1, 120.0))
        spec = {"hips": self.P(rock * inn + 0.006 * self.jolt(t, 4.0), 0.0, self.her_h), "pelvis": pelvis,
                "chest": chest, "head": head}
        leg = self.rig_b.length[self.rig_b.chains["legL"][1]] + self.rig_b.length[self.rig_b.chains["legL"][2]]
        legs = {}
        for s, side in (("L", -self.p["spread"]), ("R", self.p["spread"])):   # her left is -hl (face down)
            out = self.outward(self.P(0.0, side, 0.0))
            legs[s] = {"target": self.P(-0.12 - self.p["reach"] * leg, side, 0.06), "pole": vadd(vmul(Z, -1.0), vmul(out, 0.2)),
                       "foot": (vadd(vmul(hd, -1.0), vmul(Z, -0.4)), vmul(Z, -1.0))}   # the tops of her feet down
        spec["legs"] = legs
        if self.her_hands:
            spec["arms"] = {s: {"target": at, "pole": vadd(self.outward(at), vmul(Z, -0.3)),
                                "hand": (vadd(hd, vmul(self.outward(at), -0.3)), vmul(Z, -1.0)), "grip": FLAT}
                            for s, at in self.her_hands.items()}
        return spec

    def his(self, t, her):
        inn, hd = self.inn(t), self.hd
        base = vsub(contact(her, FEMALE_VULVA), vmul(self.into, self.p["depth"] + self.p["stroke"] * (1.0 - inn)))
        pelvis = self.bend(self.on_front, -0.45 * self.his_chest + self.p["tilt"] - 10.0 * inn)   # tucking as he goes in
        hips = vsub(base, qrot(pelvis, MALE_BASE))
        chest = self.bend(self.on_front, -self.his_chest + 5.0 * (self.wave(t, -26.0) - 0.5) + 1.0 * self.slow(t, 1, 45.0))
        head = self.look(self.bend(self.on_front, -self.his_chest + 30.0 + 4.0 * (self.wave(t, -50.0) - 0.5)
                                   + 3.0 * self.jolt(t, 10.0)), -4.0 * self.slow(t, 1, 150.0))
        spec = {"hips": hips, "pelvis": pelvis, "chest": chest, "head": head}
        if self.ankle_along is not None:   # on the balls of his feet (Missionary's)
            a = math.radians(25.0)
            toes = vadd(vmul(Z, -math.cos(a)), vmul(hd, math.sin(a)))
            top = vadd(vmul(hd, math.cos(a)), vmul(Z, math.sin(a)))
            b = math.radians(55.0)
            toe = (vadd(vmul(Z, -math.cos(b)), vmul(hd, math.sin(b))), vadd(vmul(hd, math.cos(b)), vmul(Z, math.sin(b))))
            f = self.p["feet"]
            spec["legs"] = {s: {"target": self.P(self.ankle_along, side, self.ANKLE),
                                "pole": vadd(vmul(Z, -1.0), vmul(self.hl, 0.1 if side > 0 else -0.1)),
                                "foot": (toes, top), "toe": toe} for s, side in (("L", -f), ("R", f))}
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
        return None, None   # both planted on the surface (in the bodies)

    def summary(self):
        return "his chest raised %.0f degrees, her hips %.2f m up" % (self.his_chest, self.her_h)
