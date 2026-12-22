"""Builds hot coffee scenes from a description of the position, not from a recording: each scene below says where
the two bodies are (hips, how the pelvis, chest and head turn, where hands and feet go, which way knees and elbows
point) as functions of the stroke's phase; this module turns that into both VI skeletons' poses, frame by frame,
as the same Pose gtav_retarget.py makes from GTA V clips. gtav_pair.py takes `pose:<scene>[,key=value...]` in
place of a GTA V clip (for --a and --b alike) and writes the patches.

The positions themselves are one file each in tools/poses/ (registered by name; poses/common.py holds what they share);
this file has the scene parsing, the gaze and head pass, the report, the preview and the command line.

Building a pose:
  * the trunk: the pelvis, chest and head each turn VI's rest pose (upright, facing +y) as a whole; VI's seven spine
    bones share the turn from the pelvis's to the chest's, its three neck bones from the chest's to the head's, so
    the spine keeps VI's own curve;
  * the hips: where the two hip joints' middle is (VI's pelvis joint sits 6-9 cm above them);
  * limbs: an ankle or wrist target and the way the knee or elbow points (or the knee itself, for a planted knee);
    each limb bends in that plane, turned about its own axis as it is at rest;
  * feet and hands: the way the toes or fingers point and the way the top of the foot or the palm faces.
The pair's frame is gtav_retarget's: the player's ped at the origin facing +y, ground at z = -1. Hot coffee plays
both halves on that spot, so a lying scene lies in front of the player: on the floor, or (surface=0.55) on a bed
the player stands beside.

Scenes (parameters: key=value after the name). Every scene: surface (0: the floor; 0.55: a bed) m, at (0.75) m:
the bodies' line in front of the player, along the player's left-right, heads to the player's left (head=right:
to the right); strokes (6) in seconds (4.2333, the template clip's length); punch (0.7; the oral scenes 0.35): a
slower pull back and a harder, faster drive in at the same tempo, and the jolt each impact sends through the other
body (0: an even, gentle cosine); her_a, her_s, her_h (0) m: her whole body moved along the bodies' line (hd), across
it and up, after the scene has placed her (Scene.posed): her opening brought to where his chain reaches, the pose kept.
Hands curl their fingers (`grip` degrees in an arm's spec: a palm on a surface about 4, holding a hip or thigh 30-35)
and heads look at the other body (a scene's `looks`: face, pelvis, bottom or chest), both checked in the game.
  cowgirl: he lies on his back, she kneels astride his hips facing him and rides; his hands on her thighs, hers
    planted on his chest. ride (0.05) m up and down, lean (45) degrees forward, gap (0) m: at the bottom her vulva
    that far out of his front from his shaft's base (her knees planted), tilt (0) degrees: her pelvis tipped that much
    more forward than her lean gives (her thighs off his hips).
  missionary: she lies on her back, knees up and apart; he is over her on straight arms, on the balls of his feet,
    and thrusts; her hands on his flanks. stroke (0.09) m, spread (0.36) m: her feet apart from her middle.
  doggy: she is on all fours; he kneels upright behind her, hands on her hips, and thrusts. stroke (0.08) m, arch
    (12) degrees: her bottom tipped up, chest (-18) degrees: her chest raised, lean (15) degrees: his chest forward.
  spooning: both lie on their right sides, she in front; he thrusts from behind, his top hand on her hip. stroke
    (0.07) m, behind (0.21) m and low (0.08) m: his hips behind hers and toward her feet; hips (22) and tuck (10)
    degrees: his pelvis's bend and its tuck each stroke; arch (15) degrees: her pelvis tipped forward; her_chest (-6)
    and his_chest (-3) degrees: their chests bent forward; thrust (44) degrees: his stroke's way from straight ahead
    toward their heads; her_draw, his_draw (0) degrees: their thighs drawn up; her_lift (0) degrees: her top leg up.
  reversecowgirl: as cowgirl, but she faces his feet, leaning forward with her hands on his knees; he lies still,
    legs together, hands behind his head. ride (0.03) m, lean (30) degrees.
  blowjob: he lies on his back, head raised, hands behind his head; she kneels between his legs, hands on his
    thighs, and bobs over his lap. strokes (5), bob (0.06) m, deep (0.04) m: below the shaft's tip.
  cunnilingus: she lies on her back, knees up and wide; he lies on his front between her legs, his mouth at her
    vulva, his hands on her thighs. strokes (6), spread (0.44) m.
  sixtynine: he lies on his back; she is over him the other way round, knees beside his head, her mouth at his lap.
    strokes (5), bob (0.05) m, deep (0.04) m, lift (12) degrees: his head raised, ks (0.36) m: her knees apart.
  lotus: seated face to face, she in his lap with her legs round him and her hands on his shoulders, rocking; his
    hands on her waist. strokes (5), rock (0.025) m, at (0.6) m, up (0.09) m: her vulva up his shaft from its base.
  standingdoggy: she stands bent over, hands on her thighs; he stands behind her, hands on her hips, and thrusts.
    stroke (0.08) m, at (0.30) m, bend (70) degrees: her bend at the hips, gap (0.04) m: short of full depth.
  prone: she lies flat on her front, legs apart; he is over her from behind on straight arms, legs between hers,
    and thrusts down and forward. stroke (0.07) m, dive (55) degrees below level, depth (0.056) m, arch (10) degrees:
    her bottom up, spread (0.17) m: her feet apart from her middle.
  edgereverse: he sits on the edge of a sofa (surface 0.45), she sits on his lap facing away, her feet on the floor
    outside his, her hands on his knees, and rides. ride (0.04) m, lean (40) degrees, up (0.05) m, shaft (30)
    degrees, fs (0.40) m: her feet from the middle.
  standingface: both stand face to face, her left leg lifted round his hip, his hand under her thigh; he thrusts.
    stroke (0.06) m, depth (0.04) m, shaft (35) degrees, toe (0.08) m: her standing foot's heel up, fw (0.30) m: his
    feet from the middle.
Car scenes (offline mock-ups, not built by setup.py yet): a car's front seats (CAR: the cabin's numbers, ASSUMED until
measured in the game, each a parameter: surface 0.28 m the cushion over the cabin floor, apart 0.80 m between the
seats, roof 1.05 m over the cushion, back 24 degrees, the wheel, dashboard, console, doors), him in the driver's seat;
the car faces +y (head=back), the driver's seat's bight `at` (0) m in front of the origin. The report adds the
cabin: what goes into the roof, windscreen, dashboard, wheel, console, doors and seat backs, and how near each comes.
  carlap: his seat slid back and reclined; she kneels astride his lap facing him, her hands on his shoulders, and
    rides under the roof. ride (0.035) m, lean (36) degrees, tilt (18): her head toward the car's middle.
  carlapreverse: she sits in his lap facing forward, her feet on the floor, her hands on the wheel, and rides.
    ride (0.035) m, lean (40) degrees, hold (0): her hands on the wheel at 10 and 2, 1 on her knees, 2 on the
    dashboard either side of the wheel (dashat 0.02 m onto its top, dashout 0.30 m out from the wheel's middle).
  caroral: she kneels on the passenger's seat, bent over the console to his lap; he sits, his hand on her head.
    bob (0.05) m, deep (0.10) m, angle (35) degrees.
  carhand: side by side, each in their own seat. who (her): her hand on him over the console, stroke (0.07) m;
    who=his: his hand on her, rub (0.025) m.

Usage (preview only; patches come from gtav_pair.py):
  python -I pose_builder.py <vi_skeleton_male.json> <vi_skeleton_female.json> <scene>[,key=value...] --preview out.png
"""
import argparse
import math
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import body_clip  # noqa: E402
import bvh_retarget as B  # noqa: E402
import gtav_retarget as R  # noqa: E402
from bvh_retarget import cross, dot, frame_quat, length, unit, vadd, vmul, vsub  # noqa: E402
from gtav_retarget import qmul, qnorm, qrot, qslerp  # noqa: E402


import poses  # noqa: E402  (the positions: one file each in tools/poses/, registered by name)
from poses import SCENES  # noqa: E402
from poses.common import CHAIN, CHAIN_REACH, FPS, GAME_BASE, GAME_OPENING, ID, Rig, X, Y, Z, build, frame_of, gaze_turn, look_point, mouth, to_clip, turn  # noqa: E402

# What this file defined before the positions moved to tools/poses/ (the classes, their constants, the helpers) is
# still reachable here as pose_builder.<name>.
for _module in poses.MODULES:
    for _name, _value in vars(_module).items():
        if not _name.startswith("__"):
            globals().setdefault(_name, _value)


def parse(spec):
    """'pose:cowgirl,surface=0.55' or 'cowgirl,surface=0.55' -> Scene."""
    body = spec[5:] if spec.startswith("pose:") else spec
    name, *rest = body.split(",")
    if name not in SCENES:
        raise ValueError("no scene '%s' (scenes: %s)" % (name, ", ".join(sorted(SCENES))))
    params = {}
    for kv in rest:
        k, _, v = kv.partition("=")
        params[k.strip()] = v.strip()
    return SCENES[name](params)


def _gazes(scene, rig_a, rig_b, times):
    """{"his" / "her": per frame, the turn of the head toward what it looks at (scene.looks)}. Averaged over one
    stroke: the gaze follows the slow part, and the stroke's own nods and jolts stay whole."""
    if not scene.looks:
        return {}
    raw = {who: [] for who in scene.looks}
    for t in times:
        sa, sb = scene.posed(t)
        built = {"his": build(rig_a, sa), "her": build(rig_b, sb)}
        for who, (first, second) in scene.looks.items():
            other = "her" if who == "his" else "his"
            o_rig, o_spec = (rig_b, sb) if other == "her" else (rig_a, sa)
            target = look_point(first, o_rig, built[other], o_spec, other == "her")
            if second:
                w = scene.glance(t, who)
                target = vadd(vmul(target, 1.0 - w),
                              vmul(look_point(second, o_rig, built[other], o_spec, other == "her"), w))
            rig = rig_a if who == "his" else rig_b
            raw[who].append(gaze_turn(rig, built[who], target, scene.LOOK, scene.LOOK_MAX))
    loop = scene.p["mode"] == "loop"
    n = len(times) - 1 if loop else len(times)   # a loop's last frame is its first
    win = max(1, int(round((len(times) - 1) * scene.p["loop"] / scene.p["seconds"] / scene.p["strokes"])))
    out = {}
    for who, qs in raw.items():
        avg = []
        for k in range(n):
            acc = [0.0, 0.0, 0.0, 0.0]
            for j in range(k - win // 2, k - win // 2 + win):
                q = qs[j % n] if loop else qs[min(n - 1, max(0, j))]
                sign = 1.0 if sum(a * b for a, b in zip(q, qs[k])) >= 0 else -1.0
                acc = [a + sign * b for a, b in zip(acc, q)]
            avg.append(qnorm(tuple(acc)))
        out[who] = avg + [avg[0]] if loop else avg
    return out


# A head that looks at something (a scene's `looks`) keeps to an easy nod: its chin at most NOD_MAX degrees toward its
# chest (NOD_BACK_MAX tipped back), its face at most FACE_DOWN_MAX below level. 2026-12-12 the owner, in the game: the
# heads looked too far down, awkward; measured, his chin was 55-67 degrees toward his chest for most of a loop in the
# doggy scenes, missionary, reverse cowgirl and blowjob (84 on the edge blowjob), his face 64-89 below level, hers
# 66-70 in cowgirl. A head placed for a contact (a mouth) has no looks and is left as placed.
NOD_MAX, NOD_BACK_MAX, FACE_DOWN_MAX = 40.0, 35.0, 60.0


def easy_head(chest, head):
    """head (a turn of the rest pose) brought within the easy nod from chest (the same)."""
    cu, cf, cx = R.qrot(chest, Z), R.qrot(chest, Y), R.qrot(chest, X)
    hu = R.qrot(head, Z)
    nod = math.degrees(math.atan2(dot(hu, cf), dot(hu, cu)))   # +: the chin toward the chest
    if nod > NOD_MAX:
        head = R.qnorm(R.qmul(turn(cx, nod - NOD_MAX), head))     # about the chest's right: the chin up
    elif nod < -NOD_BACK_MAX:
        head = R.qnorm(R.qmul(turn(cx, nod + NOD_BACK_MAX), head))
    hf = R.qrot(head, Y)
    below = math.degrees(math.asin(max(-1.0, min(1.0, -hf[2]))))
    if below > FACE_DOWN_MAX:
        right = cross(hf, Z)
        if length(right) < 0.2:   # facing nearly straight down: the head's own right
            right = R.qrot(head, X)
        head = R.qnorm(R.qmul(turn(right, below - FACE_DOWN_MAX), head))
    return head


def pair_poses(spec, vi_a, vi_b, fps=FPS, log=print):
    """A scene -> (his Pose, her Pose), one clip's length (strokes whole, so the last frame is the first)."""
    scene = parse(spec)
    rig_a, rig_b = Rig(vi_a, scene.p["scale_a"]), Rig(vi_b, scene.p["scale_b"])
    scene.setup(rig_a, rig_b)
    dur = scene.p["seconds"]
    n = int(round(dur * fps)) + 1
    times = [k * dur / (n - 1) for k in range(n)]
    gaze = _gazes(scene, rig_a, rig_b, times)
    fa, fb = [], []
    for k, t in enumerate(times):
        sa, sb = scene.posed(t)
        for who, body in (("his", sa), ("her", sb)):
            if who in gaze:
                body["head"] = easy_head(body["chest"], qnorm(qmul(gaze[who][k], body["head"])))
        him, her = build(rig_a, sa), build(rig_b, sb)
        arms_a, arms_b = scene.arms(t, him, her)
        if arms_a:
            sa["arms"] = arms_a
            him = build(rig_a, sa)
        if arms_b:
            sb["arms"] = arms_b
            her = build(rig_b, sb)
        scene.note(k, sa, sb, him, her)
        fa.append(frame_of(rig_a, him))
        fb.append(frame_of(rig_b, her))
    # what the patches carry (the file's skeleton, roots for the game's scaling); .world: as built, at game size
    pa = R.Pose(rig_a.I_file, dur, [to_clip(rig_a, fr) for fr in fa])
    pb = R.Pose(rig_b.I_file, dur, [to_clip(rig_b, fr) for fr in fb])
    pa.world, pb.world = R.Pose(rig_a.I, dur, fa), R.Pose(rig_b.I, dur, fb)
    pa.source = pb.source = spec
    pa.scene = pb.scene = scene   # for the preview (a car scene's cabin)
    log("%s: %d frames over %.4f s, %g strokes; %s" % (spec, n, dur, scene.p["strokes"],
                                                     ", ".join("%s=%s" % kv for kv in sorted(scene.p.items()))))
    report(scene, rig_a, rig_b, fa, fb, log)
    return pa, pb


# What a wrist does, from the rest pose's hand on its forearm (degrees): bent toward the palm, back, to either side;
# twisted about the forearm (the forearm's own turn, which the limbs keep as at rest, shows up as the wrist's).
WRIST_BEND, WRIST_BACK, WRIST_SIDE, WRIST_TWIST = 80.0, 75.0, 40.0, 95.0


def wrist(rig, frames, s):
    """{"bend", "side", "twist": (least, most) over the frames} of one hand's turn on its forearm: the swing of the
    fingers toward the palm (+) or the back of the hand, sideways (+ toward the thumb), and the twist about the
    forearm, all from the rest pose."""
    ix = rig.index
    fa, h = ix["SKEL_%s_Forearm" % s], ix["SKEL_%s_Hand" % s]
    axis = unit(vsub(rig.pos[h], rig.pos[fa]))
    f0, n0 = rig.hand_rest[s]
    thumb = cross(n0, f0) if s == "R" else cross(f0, n0)
    if dot(thumb, vsub(rig.pos[ix["SKEL_%s_Finger01" % s]], rig.pos[h])) < 0:
        thumb = vmul(thumb, -1.0)
    out = {"bend": [], "side": [], "twist": []}
    for fr in frames:
        tf = qmul(fr["rot"][fa], R.qinv(rig.rot[fa]))
        th = qmul(fr["rot"][h], R.qinv(rig.rot[h]))
        q = qmul(R.qinv(tf), th)                                   # the hand's turn on the forearm, in rest axes
        v = (q[0], q[1], q[2])
        tw = qnorm((*vmul(axis, dot(v, axis)), q[3])) if abs(dot(v, axis)) + abs(q[3]) > 1e-9 else ID
        swing = qmul(q, R.qinv(tw))
        f = qrot(swing, f0)
        out["bend"].append(math.degrees(math.atan2(dot(f, n0), dot(f, f0))))      # in the fingers' bending plane
        out["side"].append(math.degrees(math.asin(max(-1.0, min(1.0, dot(f, thumb))))))   # out of it
        a = 2.0 * math.degrees(math.atan2(dot((tw[0], tw[1], tw[2]), axis), tw[3]))
        out["twist"].append((a + 180.0) % 360.0 - 180.0)
    return {k: (min(v), max(v)) for k, v in out.items()}


def _game_point(rig, fr, pos, down_front):
    """A place riding the pelvis bone (GAME_BASE, GAME_OPENING) in a built frame, and the pelvis's front."""
    ix = rig.index
    p = ix["SKEL_Pelvis"]
    up0 = unit(vsub(rig.pos[ix["SKEL_Spine2"]], rig.pos[p]))
    fr0 = unit(vsub(Y, vmul(up0, dot(Y, up0))))
    tq = qmul(fr["rot"][p], R.qinv(rig.rot[p]))
    up, front = qrot(tq, up0), qrot(tq, fr0)
    return vadd(vsub(pos[p], vmul(up, down_front[0])), vmul(front, down_front[1])), front


def game_line(scene, rig_a, rig_b, fa, fb, log):
    """Order 46: her opening (or mouth, or palm) from his chain's base, as the game has them, over the clip: the
    window (WINDOW) and the angle off his front at the deepest (the chain cannot point behind it)."""
    what = scene.game_touch
    if not what or (what == "hand" and scene.p.get("who") == "his"):
        return
    wa, wb = R.Pose(rig_a.I, 1, fa), R.Pose(rig_b.I, 1, fb)
    ds = []
    for f in range(len(fa)):
        pa, pb = wa.positions(f), wb.positions(f)
        g, front = _game_point(rig_a, fa[f], pa, GAME_BASE)
        if what == "mouth":
            o = mouth(rig_b, (fb[f]["rot"], fb[f]["roots"], pb))
        elif what == "hand":
            o = vmul(vadd(pb[rig_b.index["SKEL_L_Hand"]], pb[rig_b.index["SKEL_L_Finger21"]]), 0.5)
        else:
            o = _game_point(rig_b, fb[f], pb, GAME_OPENING)[0]
        d = vsub(o, g)
        ds.append((length(d), dot(d, front)))
    lo, front = min(ds)
    hi = max(d for d, _f in ds)
    angle = math.degrees(math.acos(max(-1.0, min(1.0, front / max(lo, 1e-9)))))
    win = scene.window
    off = lo < win[0] or hi > win[1] or front <= 0.0
    log("the game's: her %s from his chain's base %.3f m (deepest, %.0f degrees off his front) .. %.3f m (top); the "
        "window %.2f .. %.2f m (the chain %.3f m, reaching %.2f)%s" % (
            {"opening": "opening", "mouth": "mouth", "hand": "palm"}[what], lo, angle, hi, win[0], win[1], CHAIN,
            CHAIN_REACH, "  <- OUT OF THE WINDOW" if off else ""))


def report(scene, rig_a, rig_b, fa, fb, log):
    """Hands, feet, knees and elbows against their targets, the bodies against the surface, her against him."""
    def lowest(rig, frames):
        """(height above the surface, bone name) of the lowest SKEL bone over the clip."""
        out = []
        for fr in frames[::4]:
            pos = R.Pose(rig.I, 1, [fr]).positions(0)
            out += [(p[2] - scene.surface_at(p), rig.I[i]["name"]) for i, p in enumerate(pos)
                    if rig.I[i]["name"].startswith("SKEL_")]
        return min(out)
    log("lowest SKEL bone above the surface: his %.3f m (%s), hers %.3f m (%s)" %
        (lowest(rig_a, fa) + lowest(rig_b, fb)))
    for (who, label, key), want in sorted(scene.log.items()):
        frames = fa if who == "his" else fb
        off = max(length(vsub(frames[f]["v_pos"][key], at)) for f, at in want.items())
        log("  %s %s: off its target by %.3f m at worst" % (who, label, off))
    log("%s: %.3f m (deepest) .. %.3f m (shallowest). %s%s"
        % (scene.touch_label, min(scene.touch), max(scene.touch), scene.summary(), scene.edge_note()))
    game_line(scene, rig_a, rig_b, fa, fb, log)
    for who, rig, frames in (("his", rig_a, fa), ("her", rig_b, fb)):
        for s in "LR":
            w = wrist(rig, frames, s)
            bad = w["bend"][1] > WRIST_BEND or w["bend"][0] < -WRIST_BACK or abs(w["side"][0]) > WRIST_SIDE or \
                abs(w["side"][1]) > WRIST_SIDE or abs(w["twist"][0]) > WRIST_TWIST or abs(w["twist"][1]) > WRIST_TWIST
            if bad or max(abs(x) for v in w.values() for x in v) > 1.0:
                log("  %s %s wrist: bent %+.0f..%+.0f (+ toward the palm), sideways %+.0f..%+.0f, twisted %+.0f..%+.0f "
                    "degrees%s" % ((who, "left" if s == "L" else "right") + w["bend"] + w["side"] + w["twist"] +
                                   ("  <- PAST A WRIST'S RANGE" if bad else "",)))
    # clipping: both bodies as capsules (body_clip.py)
    wa, wb = R.Pose(rig_a.I, 1, fa), R.Pose(rig_b.I, 1, fb)
    rigs = {id(wa): rig_a, id(wb): rig_b}

    def turn_of(pose, f, bone):
        rig = rigs[id(pose)]
        i = rig.index[bone]
        return qmul(pose.frames[f]["rot"][i], R.qinv(rig.rot[i]))
    found = body_clip.check(wa, wb, scene.surface_at, turn_of, contact=scene.contacts)
    scene.clipping = found
    body_clip.report(found, len(range(0, len(fa), 2)), log)
    if hasattr(scene, "cabin_check"):   # the car scenes: both bodies against the car's seats, wheel, roof, doors
        scene.cabin_check(wa, wb, turn_of, log)
    if hasattr(scene, "wall_check"):    # the wall scenes: both bodies against the wall plane y = -0.45 (raises when broken)
        scene.wall_check(wa, wb, turn_of, log)


# ---- preview (a stick figure picture, for a look before the game)
class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = bytearray(b"\xff" * (w * h * 3))

    def dot(self, x, y, c, r=1):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + r:
                    xx, yy = int(x) + dx, int(y) + dy
                    if 0 <= xx < self.w and 0 <= yy < self.h:
                        o = (yy * self.w + xx) * 3
                        self.px[o:o + 3] = bytes(c)

    def line(self, a, b, c, r=1, clip=None):
        """A line from a to b; clip (x0, y0, x1, y1): only its part inside that box (a view's cell)."""
        n = int(max(abs(b[0] - a[0]), abs(b[1] - a[1]))) + 1
        if n > 20000:   # far off the picture
            return
        for i in range(n + 1):
            t = i / n
            x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
            if clip and not (clip[0] + r < x < clip[2] - r and clip[1] + r < y < clip[3] - r):
                continue
            self.dot(x, y, c, r)

    def png(self, path):
        raw = b"".join(b"\x00" + bytes(self.px[y * self.w * 3:(y + 1) * self.w * 3]) for y in range(self.h))

        def chunk(t, d):
            return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
        with open(path, "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", self.w, self.h, 8, 2, 0, 0, 0)) +
                    chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def preview(path, poses, times, surface, cell=420, scale=None, centre=None, outlines=()):
    """Rows: the given clip phases; columns: from the front (the player's view: x right, z up), from the side
    (y right, z up) and from above (x right, y up). His bones blue, hers red; grey: the ground and the surface.
    outlines: [(points, colour)]: lines drawn under the bodies (a car scene's cabin), fitted in with them."""
    if centre is None or scale is None:   # fit the bodies (and the ground) in every view
        pts = [p for pose in poses for ph in times
               for i, p in enumerate(pose.positions(int(round(ph * (len(pose.frames) - 1)))))
               if pose.I[i]["name"].startswith("SKEL_")]
        pts += [p for line, _c in outlines for p in line]
        lo = [min(min(p[k] for p in pts), -1.0 if k == 2 else 9.0) for k in range(3)]
        hi = [max(p[k] for p in pts) for k in range(3)]
        centre = centre or tuple((a + b) / 2 for a, b in zip(lo, hi))
        scale = scale or 0.85 * cell / max(max(b - a for a, b in zip(lo, hi)), 0.5)
    cx_, cy_, cz_ = centre
    views = [(0, 2, (cx_, cz_)), (1, 2, (cy_, cz_)), (0, 1, (cx_, cy_))]
    cv = Canvas(cell * 3, cell * len(times))
    colours = [(40, 80, 200), (210, 40, 60)]
    lefts = [(120, 190, 255), (255, 150, 60)]   # left limbs lighter (his light blue, her orange)
    rest_heads = [qnorm(qmul(B.TURN, R.world_pose(p.I, {})[0][p.index["SKEL_Head"]])) for p in poses]
    for row, ph in enumerate(times):
        for col, (ax, ay, (cx, cy)) in enumerate(views):
            ox, oy = col * cell, row * cell

            def to(p):
                return (ox + cell / 2 + (p[ax] - cx) * scale, oy + cell / 2 - (p[ay] - cy) * scale)
            for x in range(cell):
                cv.dot(ox + x, oy, (0, 0, 0), 0)
            for y in range(cell):
                cv.dot(ox, oy + y, (0, 0, 0), 0)
            if ay == 2:
                for zl in (-1.0, -1.0 + surface):
                    a, b = to((-3, -3, zl)), to((3, 3, zl))
                    cv.line((ox, a[1]), (ox + cell - 1, a[1]), (170, 170, 170), 0)
            cv.dot(*to((0.0, 0.0, 0.0)), (0, 160, 0), 3)   # the player's spot
            for line, c in outlines:
                for a, b in zip(line, line[1:]):
                    cv.line(to(a), to(b), c, 0, clip=(ox, oy, ox + cell, oy + cell))
            for pose, colour, light, rest_head in zip(poses, colours, lefts, rest_heads):
                f = int(round(ph * (len(pose.frames) - 1)))
                pos = pose.positions(f)
                for i, b in enumerate(pose.I):
                    p = b["parent"]
                    if p is None or not b["name"].startswith("SKEL_") or not pose.I[p]["name"].startswith("SKEL_"):
                        continue
                    if "Finger" in b["name"] or b["name"] in ("SKEL_Spine_Root",):
                        continue
                    cv.line(to(pos[p]), to(pos[i]), light if "_L_" in b["name"] else colour, 1)
                hi = pose.index["SKEL_Head"]
                up = qrot(qmul(pose.frames[f]["rot"][hi], R.qinv(rest_head)), Z)   # the head's up, as turned
                cv.dot(*to(vadd(pos[hi], vmul(up, 0.09))), colour, 6)
    cv.png(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("vi_male")
    ap.add_argument("vi_female")
    ap.add_argument("scene", help="a scene name (see SCENES) [,key=value...]")
    ap.add_argument("--preview", required=True, help="a PNG to write")
    ap.add_argument("--phases", default="0,0.04167,0.08333", help="clip phases to draw (rows; default: one "
                                                                    "stroke of six: down, half way, up)")
    ap.add_argument("--cell", type=int, default=420, help="each view's size in pixels")
    a = ap.parse_args()
    try:
        pa, pb = pair_poses(a.scene, a.vi_male, a.vi_female)
    except ValueError as e:
        print(e)
        return 2
    outlines = pa.scene.outlines() if hasattr(pa.scene, "outlines") else ()
    preview(a.preview, (pa.world, pb.world), [float(x) for x in a.phases.split(",")], parse(a.scene).p["surface"],
            cell=a.cell, outlines=outlines)
    print("preview:", a.preview)
    return 0


if __name__ == "__main__":
    sys.exit(main())
