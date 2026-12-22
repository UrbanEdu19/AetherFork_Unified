"""The carhand position(s) of the pose builder (see poses/__init__.py)."""
import gtav_retarget as R
import math
from bvh_retarget import cross, dot, length, unit, vadd, vmul, vsub
from gtav_retarget import qmul, qrot
from . import register
from .common import LAP_UP, MALE_BASE, MONS, PALM_AT, Y, Z, contact, elbow_at
from .common_car import CarScene


# a car scene (not built by setup.py yet: an offline mock-up, the cabin's numbers assumed)
@register("carhand")
class CarHand(CarScene):
    """Side by side, each in their own seat, turned to each other, both hips moved toward the console. who=her: she
    leans over toward him from the passenger's seat, her left elbow on the console's armrest (sliding along it), her
    left hand round his shaft moving along its line (`stroke` m), her right on her own thigh; he sits back, his left
    hand on the wheel at 9 o'clock, his right on his right knee. who=his: he leans over to her, his right elbow on the
    armrest, his palm on the front of her pelvis rubbing up and down (`rub` m), his left hand on the wheel; she sits
    back in her seat, her knees apart, her left hand on her own thigh (hold: 0 on his forearm, 1 on the armrest, 3 on
    his upper arm), her right holding the grab handle over her door."""
    looks = {"his": ("face", "pelvis"), "her": ("face", "pelvis")}
    holds = frozenset({("his", "L fingers", "wheel"), ("his", "L hand", "wheel")})
    # who=his: his hand on the front of her pelvis, between her thighs (body_clip's hips round her hip joints reach
    # 10.5 cm, past her vulva: any hand there is in them)
    # who=her: her hand round his shaft, against his lower belly (seated, his shaft's base is inside body_clip's belly
    # round his spine: 13.5 cm out)
    HER_CONTACTS = frozenset({("belly", "L hand"), ("belly", "L fingers"), ("hips", "L hand"), ("hips", "L fingers")})
    # (and his forearm resting on her left thigh on its way there)
    HIS_CONTACTS = frozenset({("R hand", "hips"), ("R fingers", "hips"), ("R hand", "L thigh"), ("R fingers", "L thigh"),
                              ("R hand", "R thigh"), ("R fingers", "R thigh"), ("R hand", "belly"), ("R fingers", "belly"),
                              ("R forearm", "L thigh")})
    # hin, hisin: her and his hips moved toward the console; lean, twist: her chest's sideways lean and turn toward
    # him, hroll: her pelvis's share of the lean (hislean, histwist: his); gat: her hand's lowest place up his shaft;
    # ea, es: her elbow on the armrest (from his bight; in from the console's middle toward him; elbow=0: free, her
    # hand then stopped 5-9 cm short of him and her forearm went 50-60 mm through his belly); thumb 0: her thumb
    # toward his shaft's base (her forearm then went 66 mm into his thigh); rknee, rthigh: her right hand, his right
    # hand on their own thighs (of the way to the knee; his on the gear lever or the armrest crossed her arm);
    # hisel, hises, hiseh: his elbow on the armrest (who=his); herhead: her head forward; lthigh: her left hand on
    # her thigh (who=his). The offline search, 2026-12-14.
    extra = dict(CarScene.extra, who="her", stroke=0.07, rub=0.025, strokes=5.0, punch=0.3, angle=35.0, hin=0.12,
                 lean=40.0, twist=25.0, hislean=8.0, knees=0.12, rknee=0.45, gat=0.05, hisin=0.03, histwist=0.0,
                 elbow=1.0, ea=0.09, es=0.11, thumb=1.0, hroll=0.2, rthigh=0.8, hisel=0.08, hises=-0.03, hold=0.0,
                 hiseh=0.05, herhead=4.0, lthigh=0.6)
    # who=his: the leans the other way round, his elbow on the armrest, her left hand on her own thigh (unless given)
    HIS_WAY = {"lean": 6.0, "twist": 15.0, "hislean": 38.0, "hin": 0.12, "hisin": 0.0, "knees": 0.14, "hold": 2.0,
               "hisel": 0.10, "hises": -0.06, "hiseh": 0.09, "herhead": 14.0, "lthigh": 0.75}
    touch_label = "the hand from its place on the other body"
    game_touch = "hand"   # who=her: her left palm on him

    def __init__(self, params):
        CarScene.__init__(self, params)
        self.given = set(params)

    def car_prepare(self):
        p = self.p
        if p["who"] not in ("her", "his"):
            raise ValueError("carhand: who=her or who=his")
        if p["who"] == "his":
            p.update({k: v for k, v in self.HIS_WAY.items() if k not in self.given})
            self.contacts = self.HIS_CONTACTS
        else:
            self.contacts = self.HER_CONTACTS
        self.his_chest, self.her_chest = 20.0, 20.0
        self.his_chest = self.lean_back(self.rig_a, lambda c: self.his(0.0, c=c), "driver")
        self.her_chest = self.lean_back(self.rig_b, lambda c: self.her(0.0, c=c, upright=True), "passenger")
        a = math.radians(p["angle"])
        self.shaft_way = (0.0, math.cos(a), math.sin(a))

    def his(self, t, c=None):
        c = self.his_chest if c is None else c
        p = self.p
        spec = self.seated(self.rig_a, "driver", c + 1.0 * self.slow(t), head=6.0, feet=0.70, spread=0.14,
                           hips_in=p["hisin"])
        spec["chest"] = self.look(self.roll(spec["chest"], p["hislean"]), -0.6 * p["hislean"] - p["histwist"])
        # his hips roll with it (the chest alone moved his shoulder 3 cm toward her at 30 degrees: the lower spine
        # keeps to the pelvis) and turn toward her (histwist)
        spec["pelvis"] = self.look(self.roll(spec["pelvis"], 0.35 * p["hislean"]), -p["histwist"])
        return spec

    def her(self, t, c=None, upright=False):
        c = self.her_chest if c is None else c
        p = self.p
        spec = self.seated(self.rig_b, "passenger", c + 1.0 * self.slow(t, 1, 90.0), head=p["herhead"], feet=0.62,
                           spread=0.10 if p["who"] == "her" else p["knees"], hips_in=p["hin"])
        if not upright:   # toward him (her left; leaning forward too only took her hand further from him)
            spec["chest"] = self.look(self.roll(spec["chest"], -p["lean"]), p["twist"])
            spec["pelvis"] = self.look(self.roll(spec["pelvis"], -p["hroll"] * p["lean"]), 0.3 * p["twist"])
        return spec

    def bodies(self, t):
        return self.his(t), self.her(t)

    def shaft_point(self, sa, d):
        return vadd(contact(sa, MALE_BASE), vmul(qrot(sa["pelvis"], self.shaft_way), d))

    def arms(self, t, him, her):
        _a, _r, ph = him
        _b, _q, pb = her
        ra, rb = self.rig_a, self.rig_b
        p = self.p
        his, hers = {}, {}
        sh = ph[ra.index["SKEL_L_UpperArm"]]
        pole = unit(vadd(vmul(self.hl, -0.6), vmul(Z, -1.0)))
        on, palm = self.wheel_grip(-90.0)
        target, fingers = self.grip_on(ra, "L", sh, on, palm, pole)
        his["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 40.0}
        w = self.inn(t)
        if p["who"] == "her":
            # her left hand round his shaft, a handshake's grip: fingers across it along her forearm, thumb toward
            # its tip; it slides between deep and deep + stroke
            sa = self.his(t)
            shaft = qrot(sa["pelvis"], self.shaft_way)
            point = self.shaft_point(sa, p["gat"] + p["stroke"] * (1.0 - w))
            sh = pb[rb.index["SKEL_L_UpperArm"]]
            pole = unit(vadd(vmul(self.hl, 0.6), vmul(Z, -1.0)))
            # her elbow on the console's armrest (elbow=1; free, her arm stopped 5-9 cm short of him and went 50-60
            # mm through his belly: offline search, 2026-12-14)
            rest = None
            if p["elbow"] >= 0.5:   # sliding along the armrest with the hand (about half its travel)
                slide = vsub(point, self.shaft_point(sa, p["gat"] + p["stroke"] / 2.0))
                rest = vadd(self.W(self.car(p["ea"], p["apart"] / 2.0 - p["es"], p["console"] + 0.045)),
                            vmul(vsub(slide, vmul(Z, slide[2])), 0.5))
            fore = vsub(point, rest if rest else sh)
            for _ in range(3):
                fingers = unit(vsub(fore, vmul(shaft, dot(fore, shaft))))
                palm = unit(cross(fingers, shaft) if p["thumb"] >= 0.5 else cross(shaft, fingers))
                on = vsub(point, vmul(palm, 0.025))       # the palm's middle on the shaft's side
                target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
                fore = vsub(target, rest if rest else elbow_at(rb, "L", sh, target, pole))
            hers["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 55.0}
            if rest:
                hers["L"]["mid"] = rest
            self.hand_at = (on, point)
            # her right hand on her own right thigh, palm down
            hip, knee = pb[rb.index["SKEL_R_Thigh"]], pb[rb.index["SKEL_R_Calf"]]
            along = unit(vsub(knee, hip))
            top = unit(vsub(Z, vmul(along, dot(Z, along))))
            on = vadd(vadd(hip, vmul(vsub(knee, hip), p["rknee"])), vmul(top, LAP_UP))
            sh = pb[rb.index["SKEL_R_UpperArm"]]
            pole = unit(vadd(vmul(self.hl, 0.7), vmul(Z, -0.5)))
            target, fingers = self.grip_on(rb, "R", sh, on, vmul(top, -1.0), pole)
            hers["R"] = {"target": target, "pole": pole, "hand": (fingers, vmul(top, -1.0)), "grip": 10.0}
            # his right hand on his right knee (on her upper arm, close by his shoulder, his elbow went 106 mm into
            # his seat back and his wrist twisted 128 degrees; on the armrest, the gear lever or halfway down his thigh
            # his arm crossed hers)
            sh = ph[ra.index["SKEL_R_UpperArm"]]
            pole = unit(vadd(vmul(self.hl, 0.5), vmul(Z, -1.0)))
            hip, knee = ph[ra.index["SKEL_R_Thigh"]], ph[ra.index["SKEL_R_Calf"]]
            along = unit(vsub(knee, hip))
            top = unit(vsub(Z, vmul(along, dot(Z, along))))
            on, palm = vadd(vadd(hip, vmul(vsub(knee, hip), p["rthigh"])), vmul(top, LAP_UP)), vmul(top, -1.0)
            target, fingers = self.grip_on(ra, "R", sh, on, palm, pole)
            his["R"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 25.0}
        else:
            # his right elbow on the console's armrest, his palm on the front of her pelvis (seated, her vulva faces
            # down into the cushion: a palm on it was under her), fingers down between her thighs, rubbing up and
            # down along her pelvis's front (`rub` m)
            sb = self.her(t)
            fwd, up_p = qrot(sb["pelvis"], Y), qrot(sb["pelvis"], Z)
            on = vadd(vadd(sb["hips"], qrot(sb["pelvis"], MONS)), vmul(up_p, p["rub"] * (w - 0.5)))
            palm = vmul(fwd, -1.0)
            elbow = self.W(self.car(p["hisel"], p["apart"] / 2.0 - p["hises"], p["console"] + p["hiseh"]))
            way = vsub(on, elbow)   # fingers on along his forearm, down over her front (fingers down: twisted 150)
            fingers = unit(vsub(way, vmul(palm, dot(way, palm))))
            target = vsub(vsub(on, vmul(fingers, PALM_AT[0])), vmul(palm, PALM_AT[1]))
            his["R"] = {"target": target, "mid": elbow, "pole": vmul(Z, -1.0), "hand": (fingers, palm), "grip": 30.0}
            self.hand_at = (on, on)
            # her left hand (hold; on his shoulder her wrist bent 74 and twisted 101 degrees; on the armrest her arm
            # folded back 102 mm into her seat back; on his forearm she crossed it), her right on the grab handle over
            # her door (above her shoulder, as in most cars)
            sh = pb[rb.index["SKEL_L_UpperArm"]]
            pole = unit(vadd(vmul(self.hl, 0.4), vmul(Z, -1.0)))
            if p["hold"] >= 2.5:   # 3: holding his right upper arm above the elbow
                ua = ph[ra.index["SKEL_R_UpperArm"]]
                on = vadd(vadd(ua, vmul(vsub(elbow, ua), 0.7)), vmul(Z, 0.065))
                palm = vmul(Z, -1.0)
            elif p["hold"] >= 1.5:   # 2: on her own left thigh (lthigh of the way to her knee), her elbow out to
                #   her left (toward him)
                pole = unit(vadd(vadd(vmul(self.hl, -0.4), vmul(Z, -1.0)), vmul(self.hd, -0.2)))
                hip, knee = pb[rb.index["SKEL_L_Thigh"]], pb[rb.index["SKEL_L_Calf"]]
                along = unit(vsub(knee, hip))
                top = unit(vsub(Z, vmul(along, dot(Z, along))))
                on, palm = vadd(vadd(hip, vmul(vsub(knee, hip), p["lthigh"])), vmul(top, LAP_UP)), vmul(top, -1.0)
            elif p["hold"] >= 0.5:   # 1: on the armrest, behind his elbow
                on, palm = self.W(self.car(p["hisel"] - 0.12, p["apart"] / 2.0 + 0.04, p["console"] + 0.025)), vmul(Z, -1.0)
            else:                    # 0: on his forearm
                on, palm = vadd(vmul(vadd(elbow, target), 0.5), vmul(Z, 0.05)), vmul(Z, -1.0)
            target, fingers = self.grip_on(rb, "L", sh, on, palm, pole)
            hers["L"] = {"target": target, "pole": pole, "hand": (fingers, palm), "grip": 30.0 if p["hold"] < 0.5 else 12.0}
            s_h = p["apart"] + p["door"] - 0.05
            on = self.W(self.car(0.02, s_h, self.roof_at(s_h) - 0.12))
            sh = pb[rb.index["SKEL_R_UpperArm"]]
            pole = unit(vadd(vmul(self.hl, 0.4), vmul(Z, -1.0)))
            target, fingers = self.grip_on(rb, "R", sh, on, vmul(self.hl, -1.0), pole)
            hers["R"] = {"target": target, "pole": pole, "hand": (fingers, vmul(self.hl, -1.0)), "grip": 50.0}
        return his, hers

    def touch_distance(self, sa, sb, him, her):
        """The working palm's middle from where it should be (on his shaft's side, or on the front of her pelvis)."""
        rig, built, s = (self.rig_b, her, "L") if self.p["who"] == "her" else (self.rig_a, him, "R")
        iw, _r, pos = built
        h = rig.index["SKEL_%s_Hand" % s]
        tq = qmul(iw[h], R.qinv(rig.rot[h]))
        f0, n0 = rig.hand_rest[s]
        palm_mid = vadd(vadd(pos[h], vmul(qrot(tq, f0), PALM_AT[0])), vmul(qrot(tq, n0), PALM_AT[1]))
        return length(vsub(palm_mid, self.hand_at[0]))

    def summary(self):
        return "%s hand; chests %.0f (his) and %.0f (hers) degrees back, leaning to each other %.0f / %.0f; %s" % (
            self.p["who"], self.his_chest, self.her_chest, self.p["hislean"], self.p["lean"], self.car_note())
