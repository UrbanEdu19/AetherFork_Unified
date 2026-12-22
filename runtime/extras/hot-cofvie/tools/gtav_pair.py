"""Writes the two patches of every hot coffee scene. The default scenes are built from a description
(`pose:<scene>`, pose_builder.py; see below). GTA V clips as the source are LEGACY: kept for development and
testing only (README.md, "Making the scene data by hand", Legacy). Motion capture (BVH) is optional.

Builds the two patches of a GTA V pair scene (a synchronised scene: two clips authored together) for a VI pair
template (two clips played together, e.g. Jason's and Lucia's halves of a safehouse interaction), with contact
fixes after the retarget (gtav_retarget.py):

  * feet: each foot is bent (thigh/calf) onto GTA V's footprint; a ped whose legs cannot reach is lowered first;
  * the first ped's hands: onto the second ped where GTA V has them (their offset from her pelvis);
  * the second ped's hands: `lean` = GTA V's own hand positions (Poppy leans on something about 0.8 m high: start
    the scene facing a car bonnet or a counter), `knees` = on her own knees (open ground);
  * --seat H, for seated scenes (GTA V's car scenes: their clips are placed on the car's seats): the pair comes
    down so the first ped's pelvis is H metres above the ground (a couch or a bed edge: about 0.55), and his feet
    bend down to the ground (in the car they rest on the footwell); the second ped keeps her place on him.

A scene built from a description (pose_builder.py) goes in as `pose:<scene>[,key=value...]`, the same for --a and
--b (and '-' for the GTA V skeleton and the .json); its contacts are part of it.

The source can also be motion capture: a .bvh file in place of each GTA V clip (and '-' for the GTA V skeleton
and the .json), read by bvh_retarget.py; GTA V's joints are then the BVH's (the contacts, --seat and --beats work
the same). Both files of one scene, or `file.bvh#1` and `file.bvh#2` for two skeletons in one file.

Usage:
  python -I gtav_pair.py <template.bin> <gtav.json> <out prefix>
         --a <template clip> <gtav clip> <gtav.skel> <vi_skeleton.json>
         --b <template clip> <gtav clip> <gtav.skel> <vi_skeleton.json> [--hands lean|knees] [--check]
  python -I gtav_pair.py <template.bin> - <out prefix>
         --a <template clip> <his.bvh> - <vi_skeleton.json> --b <template clip> <her.bvh> - <vi_skeleton.json>
         [--bvh-ground zero|auto|M] [--bvh-up AXIS] [--bvh-b-offset X Y Z] [--bvh-b-turn DEG] [--bvh-map FILE]
-> <out prefix>_a.viap and <out prefix>_b.viap
"""
import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import anim_patch  # noqa: E402
import bvh_retarget  # noqa: E402
import gtav_patch  # noqa: E402
import gtav_retarget as R  # noqa: E402

SIDES = ("L", "R")


def reach_drop(pose):
    """How far the whole ped must come down for its feet to reach GTA V's footprints (legs too short)."""
    worst = 0.0
    for f in range(len(pose.frames)):
        pos = pose.positions(f)
        for s in SIDES:
            hip = pos[pose.index["SKEL_%s_Thigh" % s]]
            knee = pos[pose.index["SKEL_%s_Calf" % s]]
            ankle = pos[pose.index["SKEL_%s_Foot" % s]]
            reach = math.dist(hip, knee) + math.dist(knee, ankle) - 0.01
            target = pose.frames[f]["v_pos"]["SKEL_%s_Foot" % s]
            worst = max(worst, math.dist(hip, target) - reach)
    return worst


def lower(pose, dz):
    """The whole ped (its roots) dz lower."""
    if dz > 0:
        for fr in pose.frames:
            for i, r in fr["roots"].items():
                fr["roots"][i] = (r[0], r[1], r[2] - dz)


def seat_origin(pose, origin, scale):
    """A seated part (a car scene, 2026-12-14): its roots taken from its own seated place `origin` (the scene's frame,
    metres) instead of the scene's origin. A seated ped is held in its seat and plays a clip from its own place; the
    game scales the clip's roots about that place (pose_builder.to_clip), so the clip's roots move by origin / scale."""
    for fr in pose.frames:
        for i, r in fr["roots"].items():
            fr["roots"][i] = tuple(r[k] - origin[k] / scale for k in range(3))


def lower_to_reach(pose):
    """Lowers the whole ped by reach_drop (kept for gtav_patch's single clips)."""
    worst = reach_drop(pose)
    lower(pose, worst)
    return worst


def plant_feet(pose):
    for s in SIDES:
        pole = []
        for f in range(len(pose.frames)):
            R.two_bone_ik(pose, f, "SKEL_%s_Thigh" % s, "SKEL_%s_Calf" % s, "SKEL_%s_Foot" % s,
                          pose.frames[f]["v_pos"]["SKEL_%s_Foot" % s], pole=pole)


FOOT_ABOVE_GROUND = 0.11  # the foot bone over the ground in GTA V's standing clips (the pair scenes: 0.11 m)


def seat(pairs, height):
    """Seated scenes: every pose of `pairs` [(a, b), ...] comes down so the loop's a has his pelvis `height` m above
    the ground (z = -1 in the pair's frame), GTA V's joints with it (the contact targets); a's foot targets go to the
    ground. Returns how far the pair came down."""
    a0 = pairs[0][0]
    pz = sum(fr["v_pos"]["SKEL_Pelvis"][2] for fr in a0.frames) / len(a0.frames)
    drop = pz + 1.0 - height
    for pa, pb in pairs:
        for p in (pa, pb):
            for fr in p.frames:
                for i, r in fr["roots"].items():
                    fr["roots"][i] = (r[0], r[1], r[2] - drop)
                fr["v_pos"] = {k: (v[0], v[1], v[2] - drop) for k, v in fr["v_pos"].items()}
        for fr in pa.frames:
            for side in SIDES:
                k = "SKEL_%s_Foot" % side
                v = fr["v_pos"][k]
                fr["v_pos"][k] = (v[0], v[1], -1.0 + FOOT_ABOVE_GROUND)
    print("seated: the pair came down %.3f m (a's pelvis %.2f m above the ground), a's feet on the ground" % (drop, height))
    return drop


def smooth(values, k=4):
    """A moving average over 2k + 1 frames (contact weights must not switch in one frame)."""
    n = len(values)
    return [sum(values[max(0, i - k):min(n, i + k + 1)]) / (min(n, i + k + 1) - max(0, i - k)) for i in range(n)]


# body joints a hand can rest on: (GTA V bone, VI bone at the same place)
ANCHORS = [("SKEL_Pelvis", "SKEL_Pelvis"), ("SKEL_L_Thigh", "SKEL_L_Thigh"), ("SKEL_R_Thigh", "SKEL_R_Thigh"),
           ("SKEL_L_Calf", "SKEL_L_Calf"), ("SKEL_R_Calf", "SKEL_R_Calf"), ("SKEL_Spine2", "SKEL_Spine4"),
           ("SKEL_Spine3", "SKEL_Spine6"), ("SKEL_L_Clavicle", "SKEL_L_Clavicle"), ("SKEL_R_Clavicle", "SKEL_R_Clavicle"),
           ("SKEL_L_UpperArm", "SKEL_L_UpperArm"), ("SKEL_R_UpperArm", "SKEL_R_UpperArm"), ("SKEL_Neck_1", "SKEL_Neck0")]


def contact_limit(vname):
    """How far (usually) a hand may be from the joint it rests on: hips are wide, a hand on them is about 27 cm
    from the pelvis's centre."""
    return 0.32 if vname == "SKEL_Pelvis" else 0.25


def hands_to(pose_a, pose_b, hold=None):
    """A's hands on B where GTA V has them: each hand on B's body joint nearest to it in GTA V (the most frames),
    at GTA V's offset from that joint, while GTA V's hand is there: the weight fades as GTA V's hand moves more than
    8 cm past its usual distance from the joint (a hand pulled onto her after GTA V let go flips the elbow), and a
    hand that is not on B (usually 25 cm or more from every joint) is left alone. hold: {side: (anchor, usual
    distance)} from another clip (a finish uses its loop's). -> the hold used."""
    n = len(pose_a.frames)
    anchors = [(v, i) for v, i in ANCHORS if v in pose_b.frames[0]["v_pos"] and i in pose_b.index]
    if hold is None:
        hold = {}
        for s in SIDES:
            votes = {}
            for f in range(n):
                hv = pose_a.frames[f]["v_pos"]["SKEL_%s_Hand" % s]
                best = min(anchors, key=lambda a: math.dist(hv, pose_b.frames[f]["v_pos"][a[0]]))
                votes[best] = votes.get(best, 0) + 1
            def usual(anc):
                d = sorted(math.dist(pose_a.frames[f]["v_pos"]["SKEL_%s_Hand" % s], pose_b.frames[f]["v_pos"][anc[0]])
                           for f in range(n))
                return d[len(d) // 2]
            anchor = max(votes, key=votes.get)
            # the pelvis is placed exactly where GTA V's is (the spine and limbs only roughly): a hand on the hips
            # goes there unless another joint is clearly nearer
            pelvis = ("SKEL_Pelvis", "SKEL_Pelvis")
            if anchor != pelvis and pelvis in anchors and usual(pelvis) <= usual(anchor) + 0.06:
                anchor = pelvis
            hold[s] = (anchor, usual(anchor))
    for s in SIDES:
        (vname, iname), usual = hold[s]
        if usual > contact_limit(vname):
            print("  %s hand: not on the partner (%.2f m from %s), left as retargeted" % (s, usual, vname))
            continue
        dist = [math.dist(pose_a.frames[f]["v_pos"]["SKEL_%s_Hand" % s], pose_b.frames[f]["v_pos"][vname]) for f in range(n)]
        weight = smooth([max(0.0, min(1.0, (usual + 0.20 - d) / 0.12)) for d in dist])
        print("  %s hand on %s (usually %.2f m from it), full weight on %d of %d frames"
              % (s, iname, usual, sum(1 for w in weight if w > 0.99), n))
        pole = []
        for f in range(n):
            if weight[f] <= 0.001:
                continue
            pb = pose_b.positions(f)
            va, vb = pose_a.frames[f]["v_pos"], pose_b.frames[f]["v_pos"]
            off = [h - p for h, p in zip(va["SKEL_%s_Hand" % s], vb[vname])]
            target = tuple(p + o for p, o in zip(pb[pose_b.index[iname]], off))
            R.two_bone_ik(pose_a, f, "SKEL_%s_UpperArm" % s, "SKEL_%s_Forearm" % s, "SKEL_%s_Hand" % s, target,
                          weight=weight[f], pole=pole)
    pose_a.hand_hold = hold  # for anim_qa
    return hold


def hands_on(pose_a, pose_b, hold=None):
    """(the old name) A's hands on B: see hands_to."""
    return hands_to(pose_a, pose_b, hold)


def hands_lean(pose):
    for s in SIDES:
        pole = []
        for f in range(len(pose.frames)):
            R.two_bone_ik(pose, f, "SKEL_%s_UpperArm" % s, "SKEL_%s_Forearm" % s, "SKEL_%s_Hand" % s,
                          pose.frames[f]["v_pos"]["SKEL_%s_Hand" % s], pole=pole)


def hands_knees(pose):
    """Hands a little above each knee, on the front of the thigh."""
    for s in SIDES:
        pole = []
        for f in range(len(pose.frames)):
            pos = pose.positions(f)
            hip = pos[pose.index["SKEL_%s_Thigh" % s]]
            knee = pos[pose.index["SKEL_%s_Calf" % s]]
            up = [h - k for h, k in zip(hip, knee)]
            n = math.sqrt(sum(x * x for x in up)) or 1.0
            target = tuple(k + 0.14 * u / n for k, u in zip(knee, up))
            R.two_bone_ik(pose, f, "SKEL_%s_UpperArm" % s, "SKEL_%s_Forearm" % s, "SKEL_%s_Hand" % s, target, pole=pole)
            # a resting hand: the wrist straight (the forearm's turn with the hand's rest local rotation), not GTA V's
            # (Poppy's hands lean on a car, differently in the loop and its finish: Lucia's wrist turned 90 degrees
            # between the two)
            fr = pose.frames[f]
            hi, fi = pose.index["SKEL_%s_Hand" % s], pose.index["SKEL_%s_Forearm" % s]
            fr["rot"][hi] = R.qnorm(R.qmul(fr["rot"][fi], pose.I[hi]["rotation"]))
            R._refollow(pose, fr, {hi}, set())


def contacts(pairs, hands, seated=False):
    """Feet and hands for a scene's clips [(a, b), ...] (the loop first, then its finish): both peds of every clip
    come down by the same amount, the most any of them needs to reach GTA V's footprints, so the pair's pelvises
    stay where GTA V has them relative to each other and the finish does not drop from the loop; then feet on the
    footprints, b's hands (`hands`: lean = GTA V's own places, knees = on her knees, partner = on a as GTA V has
    them; the same in the finish), a's hands on b, with the loop's holds. seated: the pair is placed already (seat())."""
    drop = 0.0 if seated else max(reach_drop(p) for pair in pairs for p in pair)
    if drop:
        print("both lowered %.3f m so every foot reaches GTA V's footprints" % drop)
    hold_a = hold_b = None
    for k, (a, b) in enumerate(pairs):
        print("%s:" % ("loop" if k == 0 else "finish"))
        for p in (a, b):
            lower(p, drop)
            plant_feet(p)
        if hands == "partner":
            print(" b's hands:")
            h = hands_to(b, a, hold_b)
            hold_b = hold_b or h
        else:
            (hands_lean if hands == "lean" else hands_knees)(b)
        print(" a's hands:")
        h = hands_to(a, b, hold_a)
        hold_a = hold_a or h


def report_contacts(label, pose_a, pose_b):
    f = len(pose_a.frames) // 2
    pa, pb = pose_a.positions(f), pose_b.positions(f)
    va, vb = pose_a.frames[f]["v_pos"], pose_b.frames[f]["v_pos"]
    for s in SIDES:
        foot_a = math.dist(pa[pose_a.index["SKEL_%s_Foot" % s]], va["SKEL_%s_Foot" % s])
        foot_b = math.dist(pb[pose_b.index["SKEL_%s_Foot" % s]], vb["SKEL_%s_Foot" % s])
        hand = math.dist(pa[pose_a.index["SKEL_%s_Hand" % s]],
                         [p + h - q for p, h, q in zip(pb[pose_b.index["SKEL_Pelvis"]], va["SKEL_%s_Hand" % s],
                                                        vb["SKEL_Pelvis"])])
        print("%s frame %d %s: a's foot off its footprint %.3f m, b's %.3f m; a's hand off its contact %.3f m"
              % (label, f, s, foot_a, foot_b, hand))


def tile(tracks, k):
    """Each track looped k times (the source is a loop: its last frame is its first)."""
    if k <= 1:
        return tracks
    return {key: v[:-1] * k + [v[-1]] for key, v in tracks.items()}


# The male genitals drawable's local chain (bodygenitalsgen_mr1_000_*): MH_C_PenisBase hangs off SKEL_Pelvis
# (whose x is down, y forward, z sideways), each bone's x runs along the chain and they bend about their z. Rest:
# Base +50.1 degrees (from down toward forward), 01 -17.3, 02 -12.8, 03 -19.1, so the tip points straight down; the
# game's spring physics adds gravity on top. Only a template with these tracks can steer it (2026-12-08: VI maps
# tracks to bones from the animation as loaded; of all VI clips only ie_panch scares_off_workoutman has them).
CHAIN = ("MH_C_PenisBase", "MH_C_Penis01", "MH_C_Penis02", "MH_C_Penis03", "MH_C_PenisHead", "MH_C_PenisTip")


def chain_tracks(angles, n):
    """{(bone, bonerotation): n frames} for the chain at these bends (degrees about z; Head and Tip 0 if not
    given)."""
    rot = anim_patch.vi_anim.joaat("bonerotation")
    out = {}
    for i, name in enumerate(CHAIN):
        a = math.radians(angles[i] if i < len(angles) else 0.0)
        out[(anim_patch.vi_anim.joaat(name), rot)] = [(0.0, 0.0, math.sin(a / 2), math.cos(a / 2))] * n
    return out


def print_beats(pose, repeat):
    """The thrusts of the first ped (its pelvis furthest forward along where it faces), as clip phases for
    hotcoffee.ini's beats line."""
    n = len(pose.frames)
    f0 = pose.frames[0]["v_rot"]["SKEL_ROOT"]
    fwd = R.qrot(f0, (0.0, 1.0, 0.0))
    x = [sum(a * b for a, b in zip(fr["v_pos"]["SKEL_Pelvis"], fwd)) for fr in pose.frames]
    span = max(x) - min(x)
    peaks = [i for i in range(n) if x[i] >= x[(i - 1) % n] and x[i] > x[(i + 1) % n] and x[i] - min(x) > 0.6 * span]
    phases = sorted(((r + i / (n - 1)) / repeat) for r in range(repeat) for i in peaks)
    print("beats = " + " ".join("%.3f" % p for p in phases) + "   (%d a loop of %.2f s, forward travel %.3f m)" % (len(peaks), pose.duration, span))


def print_beats_b(pose_a, pose_b, signal, repeat):
    """Beats from the second ped, for scenes where she moves (the seated ones): `b-pelvis` her pelvis at its lowest
    (riding: the down-strokes), `b-head` her head nearest his pelvis (oral), `b-hand` her left hand nearest his pelvis
    (a hand job: the strokes along his shaft; his pelvis and hers stand still, so b-pelvis found noise, 14 a loop);
    at least 0.3 s apart, under the middle of the range. Clip phases for hotcoffee.ini's beats line."""
    n = len(pose_b.frames)
    if signal == "b-pelvis":
        raw = [fr["v_pos"]["SKEL_Pelvis"][2] for fr in pose_b.frames]
    elif signal == "b-hand":
        raw = [math.dist(pose_b.frames[f]["v_pos"]["SKEL_L_Hand"], pose_a.frames[f]["v_pos"]["SKEL_Pelvis"]) for f in range(n)]
    else:
        raw = [math.dist(pose_b.frames[f]["v_pos"]["SKEL_Head"], pose_a.frames[f]["v_pos"]["SKEL_Pelvis"]) for f in range(n)]
    sig = [sum(raw[(i + j) % n] for j in range(-2, 3)) / 5 for i in range(n)]
    lo, hi, gap = min(sig), max(sig), max(1, int(round(0.3 * (n - 1) / max(pose_b.duration, 1e-6))))
    lows = []
    for i in range(n):
        if sig[i] == min(sig[(i + j) % n] for j in range(-gap, gap + 1)) and sig[i] <= (lo + hi) / 2 and                 (not lows or i - lows[-1] >= gap):
            lows.append(i)
    if len(lows) > 1 and lows[-1] - lows[0] > n - gap:
        lows.pop()  # the same moment across the loop's seam
    phases = sorted(((r + i / (n - 1)) / repeat) for r in range(repeat) for i in lows)
    print("beats = " + " ".join("%.3f" % p for p in phases) + "   (%d a loop of %.2f s, from %s: %.3f..%.3f m)" %
          (len(lows), pose_b.duration, signal, lo, hi))


def is_bvh(spec):
    return spec.partition("#")[0].lower().endswith(".bvh")


def is_built(spec):
    return spec.startswith("pose:")


def load_pair(a, data, clip_a, clip_b, start, end):
    """The pair's two source clips -> (pose a, pose b), in the frame of a's start: GTA V clips of <gtav_json> or
    BVH files (bvh_retarget.py)."""
    if is_built(clip_a) or is_built(clip_b):
        if clip_a != clip_b:
            sys.exit("a and b: the same pose:<scene> for both (%s, %s)" % (clip_a, clip_b))
        import pose_builder
        try:
            return pose_builder.pair_poses(clip_a, a.a[3], a.b[3])
        except ValueError as e:
            sys.exit(str(e))
    if is_bvh(clip_a) != is_bvh(clip_b):
        sys.exit("a and b: both GTA V clips or both .bvh files (%s, %s)" % (clip_a, clip_b))
    if is_bvh(clip_a):
        ov = json.load(open(a.bvh_map, encoding="utf-8")) if a.bvh_map else None
        return bvh_retarget.pair_poses(clip_a, clip_b, a.a[3], a.b[3], start=start, end=end, ground=a.bvh_ground,
                                       scale=a.bvh_scale, b_offset=a.bvh_b_offset, b_turn=a.bvh_b_turn, overrides=ov,
                                       up=a.bvh_up)
    if data is None:
        sys.exit("GTA V clips need <gtav_json> (it is '-')")
    origin = R.clip_mover(data, clip_a, start)
    return (R.retarget_pose(data, clip_a, a.a[2], a.a[3], origin, start=start, end=end),
            R.retarget_pose(data, clip_b, a.b[2], a.b[3], origin, start=start, end=end))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("template")
    ap.add_argument("gtav_json")
    ap.add_argument("out")
    ap.add_argument("--a", nargs=4, required=True, metavar=("TCLIP", "GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--b", nargs=4, required=True, metavar=("TCLIP", "GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--hands", choices=("lean", "knees", "partner"), default="lean")
    ap.add_argument("--start", type=float, default=0.0, help="source window start (seconds into the GTA V clips)")
    ap.add_argument("--end", type=float, default=None, help="source window end (seconds)")
    ap.add_argument("--repeat", type=int, default=1, help="loop the source this many times across the template clip")
    ap.add_argument("--template-a", help="the first ped's (a's) template dictionary when it is not <template> (its "
                                         "loop clip only; the finish stays in <template>)")
    ap.add_argument("--repeat-a", type=int, help="loops of the source across a's template clip (default --repeat)")
    ap.add_argument("--chain", help="a's genitals chain bends in degrees about z, comma-separated from "
                                    "MH_C_PenisBase on (rest 50.1,-17.3,-12.8,-19.1 hangs; e.g. 105,4,0,-4 points "
                                    "forward and a little up); the template must have the tracks")
    ap.add_argument("--finish", nargs=6, metavar=("TCLIP_A", "GCLIP_A", "TCLIP_B", "GCLIP_B", "START", "END"),
                    help="also the pair's finish: these template clips get these GTA V clips' [START, END] seconds "
                         "(same skeletons); written as <out>_fa / _fb, built together with the loop because clips "
                         "can share animations (the core patches an animation once)")
    ap.add_argument("--stages", action="store_true",
                    help="a built scene (pose:): also its enter, ending and exit (pose_builder.STAGES: each its own "
                         "clip of the template dictionary, the same scene with mode=enter / ending / exit), written as "
                         "<out>_ia / _ib, _ea / _eb, _xa / _xb; built with the loop because they share animations")
    ap.add_argument("--slot", metavar="CLIP",
                    help="a second slot (tooling for an experiment, tools/anim_slots.py): the loop goes onto this other pair "
                         "clip of the template's dictionary (a base name: CLIP_jason / CLIP_lucia, e.g. c_kiss_double_02), "
                         "stretched to its length (repeated when it is several loops long); written as "
                         "<out>__<CLIP>_a / _b. Refused when the clip shares its body animation with today's scene clips "
                         "or lacks a track the scene moves; no --stages / --finish / --repeat with it")
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    ap.add_argument("--beats", choices=("a", "b-pelvis", "b-head", "b-hand"), default="a",
                    help="beats from a's thrusts (default), b's pelvis down-strokes, b's head nearest a's pelvis, or b's "
                         "left hand nearest a's pelvis (a hand job)")
    ap.add_argument("--seat", type=float, metavar="H",
                    help="a seated scene (GTA V's car scenes): a's pelvis H m above the ground, his feet on it")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--origin-a", type=float, nargs=3, metavar=("X", "Y", "Z"),
                    help="a built scene's part a played seated (a car scene): its roots from this point of the "
                         "scene's frame (a's own seated place, metres), not the scene's origin; tools/car_build.py")
    ap.add_argument("--origin-b", type=float, nargs=3, metavar=("X", "Y", "Z"), help="the same for part b")
    g = ap.add_argument_group("BVH sources (a .bvh as GCLIP, '-' as GSKEL and gtav_json; see bvh_retarget.py)")
    g.add_argument("--bvh-ground", default="zero",
                   help="zero: the BVH's floor is at 0 (default); auto: the lowest foot over the clip is on the "
                        "ground; or the floor's height in metres")
    g.add_argument("--bvh-scale", type=float, help="metres per BVH unit (default: guessed from the legs)")
    g.add_argument("--bvh-map", help="JSON {joint name: class} for joint names it does not recognise")
    g.add_argument("--bvh-b-offset", type=float, nargs=3, metavar=("X", "Y", "Z"),
                   help="move b this far (metres; a faces +y, x is his right) when the files are not in one world "
                        "(Second Life's: each placed by its furniture)")
    g.add_argument("--bvh-b-turn", type=float, default=0.0, metavar="DEG",
                   help="turn b about a's start place (degrees, counter-clockwise from above)")
    g.add_argument("--bvh-up", choices=sorted(bvh_retarget.UP_AXES),
                   help="the world's up axis when it is not the rest pose's (bvh_retarget.py tells)")
    a = ap.parse_args()
    data = None if a.gtav_json == "-" else json.load(open(a.gtav_json, encoding="utf-8"))
    pose_a, pose_b = load_pair(a, data, a.a[1], a.b[1], a.start, a.end)
    if a.origin_a or a.origin_b:
        if not is_built(a.a[1]):
            sys.exit("--origin-a / --origin-b: for a built scene (pose:<scene>)")
        import pose_builder
        p = pose_builder.parse(a.a[1][len("pose:"):] if a.a[1].startswith("pose:") else a.a[1]).p
        for pose, origin, scale, tag in ((pose_a, a.origin_a, p["scale_a"], "a"), (pose_b, a.origin_b, p["scale_b"], "b")):
            if origin:
                seat_origin(pose, origin, scale)
                print("%s: seated, its roots from %.3f %.3f %.3f of the scene's frame (scale %.4f)" % ((tag,) + tuple(origin) + (scale,)))
    report_contacts("retarget only", pose_a, pose_b)
    pairs = [(pose_a, pose_b)]
    if a.finish:
        ta, ga, tb, gb, fs, fe = a.finish
        fs, fe = float(fs), float(fe)
        fa, fb = load_pair(a, data, ga, gb, fs, fe)
        pairs.append((fa, fb))
    if is_built(a.a[1]):
        print("built scene: its contacts are part of it (no --seat, no contact fixes)")
    else:
        if a.seat is not None:
            seat(pairs, a.seat)
        contacts(pairs, a.hands, seated=a.seat is not None)
    report_contacts("with contacts", pose_a, pose_b)
    if a.beats == "a":
        print_beats(pose_a, a.repeat)
    else:
        print_beats_b(pose_a, pose_b, a.beats, a.repeat)
    stages = []
    if a.stages:
        if not is_built(a.a[1]):
            sys.exit("--stages: for a built scene (pose:<scene>)")
        import pose_builder
        for mode, tag in (("enter", "i"), ("ending", "e"), ("exit", "x")):
            clip, secs = pose_builder.STAGES[mode]
            spec = "%s,mode=%s,seconds=%s" % (a.a[1], mode, secs)
            sa, sb = load_pair(a, data, spec, spec, 0.0, None)
            report_contacts(mode, sa, sb)
            stages.append((tag, clip, sa, sb))
    rep_a = a.repeat_a or a.repeat
    src_a = tile(pose_a.tracks(), rep_a)
    if a.chain:
        n = len(next(iter(src_a.values())))
        src_a.update(chain_tracks([float(x) for x in a.chain.split(",")], n))
        print("a's chain: %s degrees (MH_C_PenisBase on)" % a.chain)
    tmpl_a = a.template_a or a.template
    if tmpl_a != a.template or rep_a != a.repeat:
        print("a: template %s, %d loop(s) of %.3f s in its clip; beats above are per loop of b's clip: use them "
              "with the scene's per-ped loops" % (os.path.basename(tmpl_a), rep_a, pose_a.duration))
    jobs = [("a", tmpl_a, a.a[0], a.a[3], src_a), ("b", a.template, a.b[0], a.b[3], tile(pose_b.tracks(), a.repeat))]
    skip = {}
    if a.slot:
        import anim_slots
        import pose_builder
        if a.finish or a.stages or a.repeat != 1 or a.repeat_a or a.template_a or a.chain:
            sys.exit("--slot: the loop only (no --stages, --finish, --repeat, --repeat-a, --template-a, --chain)")
        if not (a.a[0].endswith("_jason") and a.b[0].endswith("_lucia")):
            sys.exit("--slot: the template loop clips are <name>_jason and <name>_lucia")
        dic = anim_slots.Dictionary(a.template, a.mandy)
        loop_base = a.a[0][:-len("_jason")]
        today = anim_slots.today_clips(loop_base, [c for c, _s in pose_builder.STAGES.values()])
        try:
            slot = anim_slots.plan(dic, loop_base, a.slot, today, pose_a.tracks(), pose_b.tracks(), pose_a.duration)
        except anim_slots.SlotError as e:
            sys.exit(str(e))
        for line in slot["notes"]:
            print(line)
        k = slot["k"]
        skip = slot["skip"]
        jobs = [("a", a.template, a.slot + "_jason", a.a[3], tile(pose_a.tracks(), k)),
                ("b", a.template, a.slot + "_lucia", a.b[3], tile(pose_b.tracks(), k))]
        a.out = "%s__%s" % (a.out, a.slot)
        if k > 1:   # the beats above are per loop: k loops in the clip repeat them at these phases divided by k
            print_beats(pose_a, k) if a.beats == "a" else print_beats_b(pose_a, pose_b, a.beats, k)
    if a.finish:
        report_contacts("finish", fa, fb)
        jobs += [("fa", a.template, ta, a.a[3], fa.tracks()), ("fb", a.template, tb, a.b[3], fb.tracks())]
    for tag, clip, sa, sb in stages:
        jobs += [(tag + "a", a.template, clip + "_jason", a.a[3], sa.tracks()),
                 (tag + "b", a.template, clip + "_lucia", a.b[3], sb.tracks())]
    # plan every clip first; a later clip starts from an earlier one's frames of an animation they share, and that
    # animation is written (once, with every window) into the patch of the last clip that has it. Animations are
    # keyed by (dictionary file, offset): two templates' offsets are unrelated.
    prior, planned = {}, []
    for tag, tmpl, tclip, viskel, src in jobs:
        mine_prior = {off: spec for (t, off), spec in prior.items() if t == tmpl}
        td, tc, layers, _r = anim_patch.build(tmpl, tclip, None, None, a.mandy, "auto", viskel, src=src,
                                              keep_types=gtav_patch.KEEP, prior=mine_prior, encode=False)
        for L in layers:
            prior[(tmpl, L["offset"])] = L["spec"]
        planned.append((tag, tmpl, td, tc, layers))
    last = {}
    for i, (_t, tmpl, _td, _tc, layers) in enumerate(planned):
        for L in layers:
            last[(tmpl, L["offset"])] = i
    rc = 0
    for i, (tag, tmpl, td, tc, layers) in enumerate(planned):
        # the blocks' signatures from the patch's own name (not its folder: the same build anywhere is the same bytes)
        anim_patch.vi_anim.SALT = ("%s_%s" % (os.path.basename(a.out), tag)).encode("utf-8")
        mine = [anim_patch.encode_layer(L) for L in layers
                if last[(tmpl, L["offset"])] == i and L["offset"] not in skip.get(tag, ())]
        for L in layers:
            if L["offset"] in skip.get(tag, ()):
                print(tag, "layer %d: shared with today's scene clips, not in this patch" % L["index"])
            elif last[(tmpl, L["offset"])] != i:
                print(tag, "layer %d: shared with a later clip, written in its patch" % L["index"])
        for L in mine:
            print(tag, L["report"])
        if not mine:
            continue
        out = "%s_%s.viap" % (a.out, tag)
        size = anim_patch.write(out, td, tc, mine)
        print("patch %s: %d bytes, dictionary %08X clip %08X" % (out, size, td["hash"], tc["hash"]))
        if a.check:
            worst = anim_patch.check(tmpl, mine, a.mandy)
            print("check: worst rotation error %.6f degrees" % worst)
            rc |= worst >= anim_patch.CHECK_DEGREES
    return rc


if __name__ == "__main__":
    sys.exit(main())
