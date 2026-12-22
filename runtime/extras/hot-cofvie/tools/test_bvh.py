"""Round trip for bvh_retarget.py, with no BVH from the web: a GTA V pair scene (ycd2json output) is written as two
BVH files (GTA V's own joints, GTA V's rest pose as the BVH's rest pose),
read back with bvh_retarget onto the VI skeletons, and compared with gtav_retarget's direct retarget of the same
clips: VI's joint positions and rotations, frame by frame, in the pair's frame (the first ped's hip joints at the
origin, facing +y at the start).

The two paths differ on purpose in one thing: gtav_retarget keeps VI's bones on GTA V's (a rotation each), the BVH
path puts VI's rest pose under the BVH's motion (spine, head, feet) and lays the limbs along the BVH's bones. So
expect a few centimetres, not zero; a broken reader, axis or unit shows as decimetres.

Usage: python -I test_bvh.py <gtav.json> <out dir> --a <gtav clip> <gtav.skel> <vi_skeleton.json>
                                                    --b <gtav clip> <gtav.skel> <vi_skeleton.json> [--start S] [--end E]
Each clip is written in several exporters' ways (Mixamo, Second Life, 3ds Max Biped, Unreal, Avastar, CMU: names,
units, up axis, Euler order), which must all import as the Mixamo one does, and both in one file (two skeletons).
Writes the .bvh files in <out dir> (user-side data: keep them out of the repo).
"""
# selftest: no (it needs a GTA V pair's ycd2json output and the clip names)
import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bvh_retarget as B  # noqa: E402
import gtav_retarget as R  # noqa: E402
from gtav_retarget import qinv, qmul, qnorm, qrot  # noqa: E402

# (GTA V bone, part, parent part): GTA V's four spine bones as four BVH spine joints
PARTS = [("SKEL_Pelvis", "pelvis", None)]
for _s in "LR":
    PARTS += [("SKEL_%s_Thigh" % _s, _s + "thigh", "pelvis"), ("SKEL_%s_Calf" % _s, _s + "calf", _s + "thigh"),
              ("SKEL_%s_Foot" % _s, _s + "foot", _s + "calf"), ("SKEL_%s_Toe0" % _s, _s + "toe", _s + "foot")]
PARTS += [("SKEL_Spine0", "spine0", "pelvis"), ("SKEL_Spine1", "spine1", "spine0"), ("SKEL_Spine2", "spine2", "spine1"),
          ("SKEL_Spine3", "spine3", "spine2"), ("SKEL_Neck_1", "neck", "spine3"), ("SKEL_Head", "head", "neck")]
for _s in "LR":
    PARTS += [("SKEL_%s_Clavicle" % _s, _s + "clavicle", "spine3"), ("SKEL_%s_UpperArm" % _s, _s + "upperarm", _s + "clavicle"),
              ("SKEL_%s_Forearm" % _s, _s + "forearm", _s + "upperarm"), ("SKEL_%s_Hand" % _s, _s + "hand", _s + "forearm")]
ENDS = ("head", "Ltoe", "Rtoe", "Lhand", "Rhand")


def _names(table, sides):
    out = {}
    for part, name in table.items():
        if "{" in name:
            for s, word in zip("LR", sides):
                out[s + part] = name.format(s=word)
        else:
            out[part] = name
    return out


_LIMBS = ("thigh", "calf", "foot", "toe", "clavicle", "upperarm", "forearm", "hand")
# style: (joint names, units per metre, world turn (from z up, +y forward), Euler order). Every style holds the same
# motion, so each must import exactly as the first does.
STYLES = {
    "mixamo": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                               ("Hips", "Spine", "Spine1", "Spine2", "Spine3", "Neck", "Head", "{s}UpLeg", "{s}Leg",
                                "{s}Foot", "{s}ToeBase", "{s}Shoulder", "{s}Arm", "{s}ForeArm", "{s}Hand"))),
                      ("Left", "Right")), 100.0, (-math.sqrt(0.5), 0.0, 0.0, math.sqrt(0.5)), "ZXY"),
    "second life": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                                    ("hip", "abdomen", "chest", "chestUpper", "chest2", "neck", "head", "{s}Thigh",
                                     "{s}Shin", "{s}Foot", "{s}Toe", "{s}Collar", "{s}Shldr", "{s}ForeArm", "{s}Hand"))),
                           ("l", "r")), 1 / 0.0254, (-math.sqrt(0.5), 0.0, 0.0, math.sqrt(0.5)), "XYZ"),
    "biped": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                              ("Bip01 Pelvis", "Bip01 Spine", "Bip01 Spine1", "Bip01 Spine2", "Bip01 Spine3",
                               "Bip01 Neck", "Bip01 Head", "Bip01 {s} Thigh", "Bip01 {s} Calf", "Bip01 {s} Foot",
                               "Bip01 {s} Toe0", "Bip01 {s} Clavicle", "Bip01 {s} UpperArm", "Bip01 {s} Forearm",
                               "Bip01 {s} Hand"))), ("L", "R")), 1.0, B.yaw_quat(math.radians(90)), "ZYX"),
    "unreal": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                               ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "neck_01", "head",
                                "thigh_{s}", "calf_{s}", "foot_{s}", "ball_{s}", "clavicle_{s}", "upperarm_{s}",
                                "lowerarm_{s}", "hand_{s}"))), ("l", "r")), 1000.0, B.yaw_quat(math.radians(-90)), "YXZ"),
    "avastar": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                                ("mPelvis", "mTorso", "mSpine3", "mSpine4", "mChest", "mNeck", "mHead", "mHip{s}",
                                 "mKnee{s}", "mAnkle{s}", "mFoot{s}", "mCollar{s}", "mShoulder{s}", "mElbow{s}",
                                 "mWrist{s}"))), ("Left", "Right")), 100.0, (0.5, 0.5, 0.5, 0.5), "XZY"),
    "cmu": (_names(dict(zip(("pelvis", "spine0", "spine1", "spine2", "spine3", "neck", "head") + _LIMBS,
                            ("Hips", "LowerBack", "Spine", "Spine1", "Spine2", "Neck", "Head", "{s}UpLeg", "{s}Leg",
                             "{s}Foot", "{s}ToeBase", "{s}Shoulder", "{s}Arm", "{s}ForeArm", "{s}Hand"))),
                   ("Left", "Right")), 1 / 0.056444, (-math.sqrt(0.5), 0.0, 0.0, math.sqrt(0.5)), "ZYX"),
}
COMPARE = ["SKEL_Pelvis", "SKEL_Spine4", "SKEL_Spine6", "SKEL_Head"] + [
    "SKEL_%s_%s" % (s, b) for s in "LR" for b in ("Thigh", "Calf", "Foot", "Clavicle", "UpperArm", "Forearm", "Hand")]


def qmat(q):
    x, y, z, w = q
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def euler(q, order):
    """q = R_order[0](a) R_order[1](b) R_order[2](c) -> (a, b, c) degrees, for BVH rotation channels in that order."""
    i, j, k = ("XYZ".index(c) for c in order)
    s = 1.0 if (i, j, k) in ((0, 1, 2), (1, 2, 0), (2, 0, 1)) else -1.0
    m = qmat(qnorm(q))
    b = math.asin(max(-1.0, min(1.0, s * m[i][k])))
    a = math.atan2(-s * m[j][k], m[k][k])
    c = math.atan2(-s * m[i][j], m[i][i])
    return tuple(math.degrees(x) for x in (a, b, c))


def write_bvh(path, peds, style, prefixes=None):
    """GTA V clips' joints [(pose, GTA V skeleton)] (pose.frames' v_rot / v_pos, the pair's frame) as one BVH file,
    one ROOT each (`prefixes` before their names), in `style` (STYLES): rest = GTA V's rest pose."""
    names, upm, E, order = STYLES[style]
    prefixes = prefixes or [""] * len(peds)
    lines = ["HIERARCHY"]
    chans = " ".join(c + "rotation" for c in order)
    rigs = []
    for (pose, v_skel), pre in zip(peds, prefixes):
        V = R.read_skel(v_skel)
        vix = {b["name"]: i for i, b in enumerate(V)}
        vr, vp = R.world_pose(V, {})
        rigs.append((pose, vix, vr))
        order_out = []

        def emit(k, depth):
            vname, part, parent = PARTS[k]
            order_out.append(k)
            pad = "  " * depth
            lines.append(("ROOT " if parent is None else pad + "JOINT ") + pre + names[part])
            if parent is None:
                off = (0.0, 0.0, 0.0)
            else:
                pv = next(t[0] for t in PARTS if t[1] == parent)
                off = qrot(E, B.vmul(B.vsub(vp[vix[vname]], vp[vix[pv]]), upm))
            lines.append(pad + "{")
            lines.append(pad + "  OFFSET %.6f %.6f %.6f" % off)
            lines.append(pad + "  CHANNELS " + ("6 Xposition Yposition Zposition " if parent is None else "3 ") + chans)
            for i, t in enumerate(PARTS):
                if t[2] == part:
                    emit(i, depth + 1)
            if part in ENDS:
                end = qrot(E, qrot(vr[vix[vname]], (0.1 * upm, 0.0, 0.0)))
                lines.extend([pad + "  End Site", pad + "  {", pad + "    OFFSET %.6f %.6f %.6f" % end, pad + "  }"])
            lines.append(pad + "}")

        emit(0, 0)
        rigs[-1] += (order_out,)
    n = len(peds[0][0].frames)
    lines += ["MOTION", "Frames: %d" % n, "Frame Time: %.6f" % (peds[0][0].duration / (n - 1))]
    for f in range(n):
        row = []
        for pose, vix, vr, order_out in rigs:
            fr = pose.frames[f]
            world = {}
            for vname, part, _p in PARTS:
                w = qmul(fr["v_rot"][vname], qinv(vr[vix[vname]]))
                world[part] = qnorm(qmul(qmul(E, w), qinv(E)))
            for k in order_out:
                vname, part, parent = PARTS[k]
                if parent is None:
                    p = fr["v_pos"][vname]
                    row += list(qrot(E, (p[0] * upm, p[1] * upm, (p[2] + 1.0) * upm)))
                    local = world[part]
                else:
                    local = qmul(qinv(world[parent]), world[part])
                row += list(euler(local, order))
        lines.append(" ".join("%.6f" % x for x in row))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def frame_of(pose):
    """The pair's frame as bvh_retarget sets it, from a direct retarget's GTA V joints: (yaw, hips middle)."""
    v = pose.frames[0]["v_pos"]
    left = B.vsub(v["SKEL_L_Thigh"], v["SKEL_R_Thigh"])
    mid = B.vmul(B.vadd(v["SKEL_L_Thigh"], v["SKEL_R_Thigh"]), 0.5)
    return B.yaw_quat(-B.heading_of((left[1], -left[0], 0.0))), (mid[0], mid[1], 0.0)


def positions(pose, f, turn=None, mid=None):
    p = pose.positions(f)
    if turn is not None:
        p = [qrot(turn, B.vsub(x, mid)) for x in p]
    return p


def compare(direct, imported, turn, mid, detail):
    """-> (worst position off (m), worst limb rotation off (degrees)), per bone lines when detail."""
    worst, worst_limb = 0.0, 0.0
    for tag, d, m in zip("ab", direct, imported):
        n = min(len(d.frames), len(m.frames))
        if detail:
            print("%s: %d frames (direct %d, BVH %d)" % (tag, n, len(d.frames), len(m.frames)))
        for name in COMPARE:
            i = d.index[name]
            dist, ang = [], []
            for f in range(n):
                dist.append(B.length(B.vsub(positions(d, f, turn, mid)[i], m.positions(f)[i])))
                ang.append(R.qangle(qmul(turn, d.frames[f]["rot"][i]), m.frames[f]["rot"][i]))
            worst = max(worst, max(dist))
            if any(x in name for x in ("Clavicle", "Arm", "Forearm", "Thigh", "Calf")):
                worst_limb = max(worst_limb, max(ang))
            if detail:
                print("  %-16s position off %.3f m mean, %.3f m worst; rotation off %5.1f deg mean, %5.1f worst" %
                      (name, sum(dist) / n, max(dist), sum(ang) / n, max(ang)))
    return worst, worst_limb


def same(p, q):
    """The worst difference between two imports of the same motion: (metres, degrees)."""
    worst_p, worst_r = 0.0, 0.0
    for a, b in zip(p, q):
        for f in range(len(a.frames)):
            pa, pb = a.positions(f), b.positions(f)
            for name in COMPARE:
                i = a.index[name]
                worst_p = max(worst_p, B.length(B.vsub(pa[i], pb[i])))
                worst_r = max(worst_r, R.qangle(a.frames[f]["rot"][i], b.frames[f]["rot"][i]))
    return worst_p, worst_r


def quiet(*_a, **_k):
    pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("gtav_json")
    ap.add_argument("out_dir")
    ap.add_argument("--a", nargs=3, required=True, metavar=("GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--b", nargs=3, required=True, metavar=("GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--start", type=float, default=0.0)
    ap.add_argument("--end", type=float, default=None)
    a = ap.parse_args()
    data = json.load(open(a.gtav_json, encoding="utf-8"))
    origin = R.clip_mover(data, a.a[0], a.start)
    direct = [R.retarget_pose(data, c, gs, vs, origin, start=a.start, end=a.end) for c, gs, vs in (a.a, a.b)]
    os.makedirs(a.out_dir, exist_ok=True)
    turn, mid = frame_of(direct[0])
    rc, base = 0, None
    for style in STYLES:
        files = []
        for (clip, gs, _vs), pose in zip((a.a, a.b), direct):
            path = os.path.join(a.out_dir, "%s_%s.bvh" % (clip, style.replace(" ", "_")))
            write_bvh(path, [(pose, gs)], style)
            files.append(path)
        log = print if base is None else quiet
        imported = B.pair_poses(files[0], files[1], a.a[2], a.b[2], log=log)
        if base is None:
            worst, limb = compare(direct, imported, turn, mid, True)
            n = len(direct[0].frames)
            gap_d = [B.length(B.vsub(direct[0].positions(f)[0], direct[1].positions(f)[0])) for f in range(n)]
            gap_m = [B.length(B.vsub(imported[0].positions(f)[0], imported[1].positions(f)[0])) for f in range(n)]
            print("roots apart: direct %.3f m, BVH %.3f m (mean)" % (sum(gap_d) / n, sum(gap_m) / n))
            print("%s vs the direct retarget: worst position off %.3f m, worst limb rotation off %.2f degrees"
                  % (style, worst, limb))
            rc |= worst >= 0.10 or limb >= 1.0
            base = imported
        else:
            dp, dr = same(base, imported)
            print("%-12s as mixamo: worst %.5f m, %.4f degrees" % (style, dp, dr))
            rc |= dp >= 0.001 or dr >= 0.05
    # both peds in one file, as two skeletons with namespaces
    path = os.path.join(a.out_dir, "pair_one_file.bvh")
    write_bvh(path, [(direct[0], a.a[1]), (direct[1], a.b[1])], "mixamo", ["Man:", "Woman:"])
    one = B.pair_poses(path + "#1", path + "#2", a.a[2], a.b[2], log=quiet)
    dp, dr = same(base, one)
    print("%-12s as mixamo: worst %.5f m, %.4f degrees" % ("one file", dp, dr))
    rc |= dp >= 0.001 or dr >= 0.05
    print("PASS" if not rc else "FAIL")
    return int(rc)


if __name__ == "__main__":
    sys.exit(main())
