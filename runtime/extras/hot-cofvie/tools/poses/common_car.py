"""The cabin of the car scenes: the seat, wheel, dashboard and roof numbers (CAR), the solids and the CarScene base class."""
import body_clip
import math
from bvh_retarget import dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from .common import PALM_AT, Scene, Y, Z, bisect, build, elbow_at, turn


# ---- car scenes
# A car's front seats as simple solids. ASSUMED numbers: nothing of GTA VI's cars can be measured offline, so these are
# a mid-size car's usual ones, set against GTA V's own car scenes (mini@prostitutes@sexnorm_veh, read 2026-12-14: its
# two seats' places 0.89 m apart, the driver's hip joints about 0.11 m over the cushion, his ankles 0.60 m ahead of
# them and 0.11 m lower; in its riding loop her head goes toward the car's middle, under the highest part of the
# roof). Each is a scene parameter (key=value), to be replaced by the game's own once measured. Metres and degrees;
# "over the cushion": above a seat cushion's top as a sitter presses it down (the scene's surface); "from the bight":
# forward of where a seat's back meets its cushion, on the seat's centre line, the driver's seat at its usual place.
CAR = {
    "surface": 0.28,    # the cushion's top over the cabin floor at the heels
    "depth": 0.50,      # the cushion's depth: from the bight to its front edge
    "width": 0.50,      # the cushion's (and the seat back's) width
    "back": 24.0,       # the seat back's angle back from upright
    "backh": 0.80,      # the seat back's top (its headrest's) from the bight, along the back
    "apart": 0.80,      # the two front seats' centre lines apart (GTA V's car scenes 0.89, a real mid-size car 0.74)
    "roof": 1.05,       # the headliner over the cushion, above a seat's centre line
    "roofdrop": 0.08,   # the headliner that much lower at the doors (it curves down to them)
    "door": 0.36,       # a door's inner trim from its seat's centre line, outward
    "console": 0.20,    # the centre console's armrest over the cushion (in front of it, by the gear lever, half that)
    "consolew": 0.18,   # the console's width (midway between the seats)
    "wheelx": 0.47,     # the steering wheel's centre from the driver's bight (GTA V's driver holds it 0.35 m ahead of his
    #                     pelvis and 0.46 m above it; at 0.62 an upright driver's hands stopped 14 cm short of the rim)
    "wheelz": 0.48,     # the steering wheel's centre over the cushion
    "wheelr": 0.19,     # the wheel's rim radius
    "wheelt": 24.0,     # the wheel's face turned up toward the driver (its column's rise; its top further from him)
    "dashx": 0.75,      # the dashboard's lower part (ahead of the knees) from the bight
    "dashlow": 0.16,    # the dashboard's lower edge over the cushion (below it the footwell, open to the floor)
    "dashtop": 0.52,    # the dashboard's top over the cushion
    "header": 0.58,     # the windscreen's top edge (at the roof) from the bight
    "screen": 1.25,     # the windscreen's bottom edge (at the dashboard's top) from the bight
    "slide": 0.0,       # the driver's seat moved back from its usual place (the car round it stays)
    "recline": 0.0,     # the driver's seat back reclined this much more than `back`
    "plift": 0.0,       # the passenger's cushion (and seat) this much higher than the driver's (2026-12-14, the measured
    #                     sedan: her seated pelvis 0.06 m higher than his)
}


HIP_UP = 0.10        # a sitter's hip joints over the cushion (body_clip's hips: 0.095 round them)
BACK_GAP = 0.02      # a sitter's shoulder blades in front of the seat back's face
BACKREST = 0.58      # the backrest's top along the back from the bight (the headrest above it, to backh)
HEADREST = (0.14, -0.12, 0.02)   # the headrest: half its width, its back and its face (in front of the backrest's face)
CAR_TOL = 0.015      # the cabin check's tolerance (as body_clip's)


def _box_sdf(q, lo, hi):
    """Signed distance from q to the box lo..hi (three coordinates each; negative inside)."""
    d = [max(lo_ - x, x - hi_) for x, lo_, hi_ in zip(q, lo, hi)]
    return math.sqrt(sum(max(0.0, x) ** 2 for x in d)) + min(0.0, max(d))


def _seg_sdf(q, a, b, r):
    """Signed distance from q to the capsule a-b of radius r."""
    ab = vsub(b, a)
    t = max(0.0, min(1.0, dot(vsub(q, a), ab) / max(1e-12, dot(ab, ab))))
    return length(vsub(q, vadd(a, vmul(ab, t)))) - r


class CarScene(Scene):
    """In a car's front seats, him in the driver's (CAR: the cabin's assumed numbers, each a parameter). The frame:
    the car faces hd (head=back, the default: the player's way, +y), hl is its right (a left-hand drive car: the
    driver's door on his left, the passenger's seat `apart` to his right), the cabin floor on the scene's ground
    (z = -1); P(0, 0, 0) is the driver's seat's bight on its cushion (`surface` up), `at` m in front of the origin.
    In the scene's own coordinates (along hd, along hl, up from the cushion) a point of the car (not of the driver's
    moved seat) is car(a, s, h), a from his seat's usual bight. The report checks both bodies against the cabin's
    solids (roof, windscreen, dashboard, wheel and column, console, doors: hard; seat backs and headrests: padded);
    the cushions and the floor are the surface (surface_at)."""
    extra = dict(CAR, head="back", at=0.0)

    def prepare(self):
        self.make_cabin()
        self.car_prepare()

    def car_prepare(self):
        pass

    # -- the cabin
    def loc(self, p):
        """A world point in the scene's own coordinates: (along hd, along hl, up from the cushion) from P(0, 0, 0)."""
        v = vsub(p, self.base)
        return dot(v, self.hd), dot(v, self.hl), v[2]

    def W(self, q):
        """Scene coordinates -> a world point."""
        return self.P(*q)

    def Wd(self, v):
        """A direction in scene coordinates -> the world's."""
        return vadd(vadd(vmul(self.hd, v[0]), vmul(self.hl, v[1])), vmul(Z, v[2]))

    def car(self, a, s, h):
        return (a + self.p["slide"], s, h)

    def seat_origin(self, seat):
        return (0.0, 0.0) if seat == "driver" else (self.p["slide"], self.p["apart"])

    def back_angle(self, seat):
        return self.p["back"] + (self.p["recline"] if seat == "driver" else 0.0)

    def seat_lift(self, seat):
        """A seat's cushion over the driver's (`plift` for the passenger's)."""
        return self.p.get("plift", 0.0) if seat == "passenger" else 0.0

    def back_coords(self, q, seat):
        """q (scene coordinates) in a seat back's frame: (in front of its face, from its centre line, up along it)."""
        a0, s0 = self.seat_origin(seat)
        g = math.radians(self.back_angle(seat))
        a, h = q[0] - a0, q[2] - self.seat_lift(seat)
        return a * math.cos(g) + h * math.sin(g), q[1] - s0, -a * math.sin(g) + h * math.cos(g)

    def from_back(self, w, s, u, seat):
        """A seat back's frame (in front of its face, from its centre line, up along it) -> scene coordinates."""
        a0, s0 = self.seat_origin(seat)
        g = math.radians(self.back_angle(seat))
        return a0 + w * math.cos(g) - u * math.sin(g), s0 + s, w * math.sin(g) + u * math.cos(g) + self.seat_lift(seat)

    def roof_at(self, s):
        """The headliner over the cushion at side s: `roof` over the seats' centre lines, curving down to the doors."""
        p = self.p
        half = p["apart"] / 2.0 + p["door"]
        us = (p["apart"] / 2.0) / half
        u = min(1.0, abs(s - p["apart"] / 2.0) / half)
        return p["roof"] + p["roofdrop"] * (us * us - u * u) / (1.0 - us * us)

    def wheel_frame(self):
        """(centre, face normal toward the driver, the rim's 3 o'clock way, its 12 o'clock way), scene coordinates."""
        p = self.p
        t = math.radians(p["wheelt"])
        return self.car(p["wheelx"], 0.0, p["wheelz"]), (-math.cos(t), 0.0, math.sin(t)), (0.0, 1.0, 0.0), \
            (math.sin(t), 0.0, math.cos(t))

    def rim(self, clock, out=0.0):
        """A point on the wheel's rim (scene coordinates), `clock` degrees round from 12 o'clock as the driver sees
        it (90: 3 o'clock, his right), `out` m out from its middle line toward him."""
        c, n, e1, e2 = self.wheel_frame()
        a = math.radians(clock)
        r = self.p["wheelr"]
        return tuple(c[k] + r * (math.sin(a) * e1[k] + math.cos(a) * e2[k]) + out * n[k] for k in range(3))

    def wheel_grip(self, clock):
        """A hand holding the rim at `clock` (rim's clock): (its palm's middle, the way the palm faces) in the world:
        the palm on the rim's outer side toward the driver, facing in toward the wheel's middle and forward."""
        c, n, e1, e2 = self.wheel_frame()
        a = math.radians(clock)
        inward = tuple(-(math.sin(a) * e1[k] + math.cos(a) * e2[k]) for k in range(3))
        on = tuple(self.rim(clock)[k] - 0.028 * inward[k] + 0.012 * n[k] for k in range(3))
        return self.W(on), unit(self.Wd(tuple(0.8 * inward[k] - 0.6 * n[k] for k in range(3))))

    def make_cabin(self):
        """The cabin's solids: [(name, kind, signed distance of a point in scene coordinates)]."""
        p = self.p
        mid = p["apart"] / 2.0
        far = p["apart"] + p["door"]
        sol = []

        def box(name, kind, lo, hi):
            sol.append((name, kind, lambda q, lo=lo, hi=hi: _box_sdf(q, lo, hi)))
        sol.append(("roof", "hard", lambda q: self.roof_at(q[1]) - q[2]))
        ha, hh = self.car(p["header"], 0.0, p["roof"])[0], p["roof"]
        sa, sh = self.car(p["screen"], 0.0, p["dashtop"])[0], p["dashtop"]
        ln = math.hypot(sa - ha, sh - hh)
        sol.append(("windscreen", "hard", lambda q: -((sa - ha) * (q[2] - hh) - (sh - hh) * (q[0] - ha)) / ln))
        dx = self.car(p["dashx"], 0.0, 0.0)[0]
        box("dashboard", "hard", (dx, -p["door"] - 0.3, p["dashlow"]), (dx + 1.0, far + 0.3, p["dashtop"]))
        c, n, _e1, _e2 = self.wheel_frame()
        rr = p["wheelr"] + 0.015

        def wheel(q):
            v = vsub(q, c)
            ax = dot(v, n)
            d1, d2 = length(vsub(v, vmul(n, ax))) - rr, abs(ax) - 0.02
            return min(max(d1, d2), 0.0) + math.hypot(max(d1, 0.0), max(d2, 0.0))
        sol.append(("wheel", "hard", wheel))
        col = vadd(c, vmul(n, -0.30))
        sol.append(("column", "hard", lambda q: _seg_sdf(q, c, col, 0.045)))
        cw = p["consolew"] / 2.0
        box("console", "hard", self.car(-0.10, mid - cw, -p["surface"]), self.car(0.30, mid + cw, p["console"]))
        box("console", "hard", self.car(0.30, mid - cw, -p["surface"]), self.car(p["dashx"], mid + cw, p["console"] / 2))
        sol.append(("driver's door", "hard", lambda q: q[1] + p["door"]))
        sol.append(("passenger's door", "hard", lambda q: far - q[1]))
        hw, hb, hf = HEADREST
        for seat, label in (("driver", "his seat back"), ("passenger", "her seat back")):
            sol.append((label, "padded", lambda q, seat=seat: _box_sdf(
                self.back_coords(q, seat), (-0.14, -p["width"] / 2, -0.05), (0.0, p["width"] / 2, BACKREST))))
            sol.append((label.replace("seat back", "headrest"), "padded", lambda q, seat=seat: _box_sdf(
                self.back_coords(q, seat), (hb, -hw, BACKREST + 0.02), (hf, hw, p["backh"]))))
        self.solids = sol

    def surface_at(self, p):
        """Under a point: a seat's cushion, or the cabin floor."""
        a, s, _h = self.loc(p)
        for seat in ("driver", "passenger"):
            a0, s0 = self.seat_origin(seat)
            if a0 - 0.15 <= a <= a0 + self.p["depth"] and abs(s - s0) <= self.p["width"] / 2.0:
                return self.surf + self.seat_lift(seat)
        return -1.0

    def cabin_check(self, wa, wb, turn_of, log, step=2):
        """Both bodies' capsules (body_clip's) against the cabin's solids: how deep at worst, in how many frames; and
        each hard part's nearest body part over the clip (its clearance: the margin a measured car may take away)."""
        found, near, n = {}, {}, 0
        holds = getattr(self, "holds", frozenset())
        for f in range(0, len(wa.frames), step):
            n += 1
            for who, pose, female in (("his", wa, False), ("her", wb, True)):
                for cname, a, b, r in body_clip.capsules(pose, f, female, turn_of):
                    qs = [self.loc(vadd(a, vmul(vsub(b, a), k / 4.0))) for k in range(5)]
                    for sname, kind, sdf in self.solids:
                        depth = r - min(sdf(q) for q in qs)
                        held = (who, cname, sname) in holds
                        if kind == "hard" and not held and (sname not in near or -depth < near[sname][0]):
                            near[sname] = (-depth, who, cname)
                        if held:
                            kind = "holds"
                        if depth > CAR_TOL:
                            w, frames = found.get((kind, who, cname, sname), (0.0, set()))
                            frames.add(f)
                            found[(kind, who, cname, sname)] = (max(w, depth), frames)
        self.cabin_found = {k: (w, len(fs) / float(n)) for k, (w, fs) in found.items()}
        self.cabin_near = near
        if not found:
            log("cabin: nothing deeper than %.0f mm into the car" % (1000 * CAR_TOL))
        else:
            log("cabin: into the car deeper than %.0f mm (worst, share of frames; padded: a seat's give; holds: a hand "
                "round what it holds, by design):" % (1000 * CAR_TOL))
            for (kind, who, cname, sname), (w, share) in sorted(self.cabin_found.items(), key=lambda kv: -kv[1][0]):
                log("  %-6s %s %-12s into %-18s %3.0f mm, %3.0f %%" % (kind, who, cname, sname, 1000 * w, 100 * share))
        log("cabin clearances (nearest body part over the clip; negative: into it): " + ", ".join(
            "%s %+.0f mm (%s %s)" % (sname, 1000 * c, who, cname) for sname, (c, who, cname) in sorted(near.items())))

    def outlines(self):
        """The cabin as lines for the preview: [(world points, colour)]."""
        p = self.p
        out = []
        seat_c, wheel_c, car_c, roof_c = (150, 150, 150), (0, 150, 80), (170, 130, 80), (190, 190, 190)

        def edges(corner, colour):   # corner(i, j, k) for i, j, k in 0/1 -> scene coordinates: a box's 12 edges
            for a in range(2):
                for b in range(2):
                    for ax in range(3):
                        ends = []
                        for e in range(2):
                            ijk = [a, b]
                            ijk.insert(ax, e)
                            ends.append(self.W(corner(*ijk)))
                        out.append((ends, colour))

        def lohi(lo, hi):
            return lambda i, j, k: (hi[0] if i else lo[0], hi[1] if j else lo[1], hi[2] if k else lo[2])
        hw, hb, hf = HEADREST
        for seat in ("driver", "passenger"):
            a0, s0 = self.seat_origin(seat)
            w2 = p["width"] / 2
            edges(lohi((a0 - 0.05, s0 - w2, -0.14), (a0 + p["depth"], s0 + w2, 0.0)), seat_c)
            edges(lambda i, j, k, seat=seat: self.from_back((-0.14, 0.0)[i], (-w2, w2)[j], (-0.05, BACKREST)[k], seat),
                  seat_c)
            edges(lambda i, j, k, seat=seat: self.from_back((hb, hf)[i], (-hw, hw)[j], (BACKREST + 0.02, p["backh"])[k],
                                                            seat), seat_c)
        mid, cw = p["apart"] / 2.0, p["consolew"] / 2.0
        edges(lohi(self.car(-0.10, mid - cw, -p["surface"]), self.car(0.30, mid + cw, p["console"])), car_c)
        edges(lohi(self.car(0.30, mid - cw, -p["surface"]), self.car(p["dashx"], mid + cw, p["console"] / 2)), car_c)
        c, n, e1, e2 = self.wheel_frame()
        ring = [self.W(self.rim(k * 15.0)) for k in range(25)]
        out.append((ring, wheel_c))
        out.append(([self.W(c), self.W(vadd(c, vmul(n, -0.30)))], wheel_c))
        left, right = -p["door"], p["apart"] + p["door"]
        dx = self.car(p["dashx"], 0.0, 0.0)[0]
        for h in (p["dashlow"], p["dashtop"]):
            out.append(([self.W((dx, left, h)), self.W((dx, right, h))], car_c))
        for s in (left, right):
            out.append(([self.W((dx, s, p["dashlow"])), self.W((dx, s, p["dashtop"]))], car_c))
        ha = self.car(p["header"], 0.0, 0.0)[0]
        sa = self.car(p["screen"], 0.0, 0.0)[0]
        out.append(([self.W((sa, left, p["dashtop"])), self.W((sa, right, p["dashtop"]))], car_c))
        for s in (left, right):
            out.append(([self.W((sa, s, p["dashtop"])), self.W((ha, s, self.roof_at(s)))], car_c))
        for a in (ha, self.car(-0.45, 0.0, 0.0)[0]):   # the roof's curve across the car, at the windscreen and behind
            out.append(([self.W((a, left + (right - left) * k / 16.0, self.roof_at(left + (right - left) * k / 16.0)))
                         for k in range(17)], roof_c))
        for s in (left, right):   # the doors (their inner trim) and the roof's edge along them
            back = self.car(-0.45, 0.0, 0.0)[0]
            out.append(([self.W((back, s, -p["surface"])), self.W((ha, s, -p["surface"])),
                         self.W((ha, s, self.roof_at(s))), self.W((back, s, self.roof_at(s))),
                         self.W((back, s, -p["surface"]))], roof_c))
        return out

    # -- people in the seats
    def roll(self, q, degrees):
        """q turned about its own front (its head toward its own right: +)."""
        return qmul(turn(qrot(q, Y), degrees), q)

    def hips_x(self, seat):
        """A sitter's hip joints from the seat's bight: the hips (body_clip's capsule) 1 cm off the seat back."""
        g = math.radians(self.back_angle(seat))
        return (0.095 + 0.01 - HIP_UP * math.sin(g)) / math.cos(g)

    def seated(self, rig, seat, chest, head=0.0, feet=0.70, spread=0.13, hips_in=0.0, pelvis=0.0, slouch=0.0):
        """A sitter facing hd in a seat: hips on its cushion against its back (moved `hips_in` toward the car's
        middle, `slouch` forward along the cushion), the pelvis turned back with the seat back (and `pelvis` degrees
        more), the chest `chest` degrees back from upright, the head `head`; the feet flat on the floor `feet` m ahead
        of the hip joints, `spread` from the seat's middle line, knees forward and up. The sitter's left is -hl."""
        a0, s0 = self.seat_origin(seat)
        g = self.back_angle(seat)
        toward = 1.0 if s0 < self.p["apart"] / 2.0 else -1.0       # the car's middle, from this seat
        hx = a0 + self.hips_x(seat) + slouch
        spec = {"hips": self.P(hx, s0 + toward * hips_in, HIP_UP + self.seat_lift(seat)),
                "pelvis": self.bend(self.upright, -(0.55 * g + 6.0) + pelvis),
                "chest": self.bend(self.upright, -chest), "head": self.bend(self.upright, head)}
        a = math.radians(12.0)   # the toes a little up (the floor rises to the pedals)
        legs = {}
        for s, side in (("L", -spread), ("R", spread)):
            out = vmul(self.hl, 1.0 if side > 0 else -1.0)
            legs[s] = {"target": self.P(hx + feet, s0 + toward * hips_in + side, -self.p["surface"] + 0.09),
                       "pole": unit(vadd(vadd(self.hd, vmul(Z, 0.7)), vmul(out, 0.15))),
                       "foot": (unit(vadd(vadd(vmul(self.hd, math.cos(a)), vmul(Z, math.sin(a))), vmul(out, 0.12))),
                                vadd(vmul(self.hd, -math.sin(a)), vmul(Z, math.cos(a))))}
        spec["legs"] = legs
        return spec

    def lean_back(self, rig, make, seat, gap=BACK_GAP, bones=("SKEL_L_Scapula", "SKEL_R_Scapula")):
        """The chest's angle back from upright at which make(angle) -> spec puts the shoulder blades `gap` in front
        of the seat back's face."""
        idx = [rig.index[b] for b in bones]

        def ahead(c):
            spec = make(c)
            spec.pop("legs", None)
            spec.pop("arms", None)
            pos = build(rig, spec)[2]
            return min(self.back_coords(self.loc(pos[i]), seat)[0] for i in idx)
        return bisect(ahead, -10.0, 75.0, gap, 30)

    def hips_over(self, rig, pelvis, knee_l, a, s):
        """The hips' middle at scene (a, s), its height solved so the left hip joint is a thigh from the planted left
        knee (above it): knee_hips's along-given case, for a body facing any way."""
        j, r = rig.chains["legL"][0], rig.chains["legR"][0]
        off = qrot(pelvis, vsub(rig.pos[j], vmul(vadd(rig.pos[j], rig.pos[r]), 0.5)))
        l1 = rig.length[rig.chains["legL"][1]]
        d = vsub(vadd(self.P(a, s, 0.0), off), knee_l)
        return self.P(a, s, -d[2] + math.sqrt(max(0.0, l1 * l1 - d[0] * d[0] - d[1] * d[1])))

    def grip_on(self, rig, s, sh, on, palm, pole, way=None):
        """A hand's spec with its palm's middle on `on` facing `palm`, the fingers on along the forearm's line (or
        `way`), the wrist kept nearly straight: the elbow moves with the hand's target (EdgeBlowjob's way)."""
        if way is not None:
            fingers = unit(vsub(way, vmul(palm, dot(way, palm))))
            return vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1])), fingers
        w = vsub(on, sh)
        for _ in range(3):
            fingers = unit(vsub(w, vmul(palm, dot(w, palm))))
            target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
            w = vsub(target, elbow_at(rig, s, sh, target, pole))
        return target, fingers

    def car_note(self):
        p = self.p
        return "the car: cushion %.2f m up, seats %.2f m apart, roof %.2f m over the cushion, seat back %.0f+%.0f " \
               "degrees, the driver's seat %.2f m back; the wheel %.2f m ahead, %.2f m up" % (
                   p["surface"], p["apart"], p["roof"], p["back"], p["recline"], p["slide"],
                   p["wheelx"] + p["slide"], p["wheelz"])
