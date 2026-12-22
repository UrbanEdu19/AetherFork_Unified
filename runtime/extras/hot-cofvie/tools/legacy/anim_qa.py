"""LEGACY (GTA V scenes; development and testing only, see README.md). Frame-by-frame checks of a GTA V pair scene as gtav_pair.py builds it (no patches written): both peds are
retargeted and given the same contacts, then every frame is measured in the pair's shared frame against GTA V's own
joints (`v_pos`): the distance and height of the two pelvises, hand and foot contacts, feet above the ground and
sliding, per-bone rotation jumps between frames (pops), the loop's seam, and the jump from the loop into the finish.

Usage (same arguments as gtav_pair.py, nothing is written):
  python -I tools/legacy/anim_qa.py <gtav.json> --a <gtav clip> <gtav.skel> <vi_skeleton.json>
         --b <gtav clip> <gtav.skel> <vi_skeleton.json> [--hands lean|knees] [--start S --end E]
         [--finish GCLIP_A GCLIP_B START END] [--csv out.csv]
"""
import argparse
import csv
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # tools/
import gtav_pair as P  # noqa: E402
import gtav_retarget as R  # noqa: E402

SIDES = ("L", "R")


def flat(v):
    return math.hypot(v[0], v[1])


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def local_rots(pose, f):
    fr = pose.frames[f]
    out = []
    for i, b in enumerate(pose.I):
        p = b["parent"]
        out.append(fr["rot"][i] if p is None else R.qnorm(R.qmul(R.qinv(fr["rot"][p]), fr["rot"][i])))
    return out


def qdeg(a, b):
    return R.qangle(a, b)  # degrees already


def measure(label, pa, pb, rows, loop=True):
    n = len(pa.frames)
    ia, ib = pa.index, pb.index
    seps, vseps, dz_a, dz_b, gaps = [], [], [], [], []
    hand_err = {}
    foot = {("a", s): [] for s in SIDES}
    foot.update({("b", s): [] for s in SIDES})
    ground = -1.0
    for f in range(n):
        A, B = pa.positions(f), pb.positions(f)
        va, vb = pa.frames[f]["v_pos"], pb.frames[f]["v_pos"]
        sep = flat(sub(A[ia["SKEL_Pelvis"]], B[ib["SKEL_Pelvis"]]))
        vsep = flat(sub(va["SKEL_Pelvis"], vb["SKEL_Pelvis"]))
        seps.append(sep)
        vseps.append(vsep)
        dz_a.append(A[ia["SKEL_Pelvis"]][2] - va["SKEL_Pelvis"][2])
        dz_b.append(B[ib["SKEL_Pelvis"]][2] - vb["SKEL_Pelvis"][2])
        for s in SIDES:
            # each hand against the partner's joint GTA V's hand is nearest (P.ANCHORS), at GTA V's offset
            for who, X, Y, vx, vy, idx_y in (("a", A, B, va, vb, ib), ("b", B, A, vb, va, ia)):
                hv = vx["SKEL_%s_Hand" % s]
                held = getattr(pa if who == "a" else pb, "hand_hold", {}).get(s)
                if held is None or held[1] > P.contact_limit(held[0][0]):
                    continue  # no contact IK on this hand
                vn, inn = held[0]
                tgt = [p + h - q for p, h, q in zip(Y[idx_y[inn]], hv, vy[vn])]
                near = math.dist(hv, vy[vn])
                err = math.dist(X[(ia if who == "a" else ib)["SKEL_%s_Hand" % s]], tgt)
                hand_err.setdefault((who, s), []).append((err, near))
            for who, X, idx in (("a", A, ia), ("b", B, ib)):
                ft = X[idx["SKEL_%s_Foot" % s]]
                toe = X[idx["SKEL_%s_Toe0" % s]] if "SKEL_%s_Toe0" % s in idx else ft
                foot[(who, s)].append((ft, toe))
        rows.append({"part": label, "frame": f, "sep": round(sep, 4), "v_sep": round(vsep, 4),
                     "a_pelvis_dz": round(dz_a[-1], 4), "b_pelvis_dz": round(dz_b[-1], 4),
                     "a_hand_L": round(hand_err.get(("a", "L"), [(-1, 0)])[-1][0], 4),
                     "a_hand_R": round(hand_err.get(("a", "R"), [(-1, 0)])[-1][0], 4)})
    d = [s - v for s, v in zip(seps, vseps)]
    print("== %s: %d frames" % (label, n))
    print("  pelvis to pelvis (flat): VI %.3f..%.3f m, GTA V %.3f..%.3f m, VI - V %+.3f..%+.3f (mean %+.3f)"
          % (min(seps), max(seps), min(vseps), max(vseps), min(d), max(d), sum(d) / n))
    print("  pelvis height VI - V: a %+.3f..%+.3f, b %+.3f..%+.3f" % (min(dz_a), max(dz_a), min(dz_b), max(dz_b)))
    for (who, s), e in sorted(hand_err.items()):
        touching = [err for err, _near in e]
        if touching:
            bad = sum(1 for x in touching if x > 0.02)
            print("  %s's %s hand, while GTA V's touches the partner (%d frames): off by up to %.3f m, %d frames over 2 cm"
                  % (who, s, len(touching), max(touching), bad))
    for (who, s), v in sorted(foot.items()):
        hz = [ft[2] - ground for ft, _t in v]
        tz = [t[2] - ground for _f, t in v]
        slide = max(flat(sub(v[i][0], v[i - 1][0])) for i in range(1, n)) if n > 1 else 0.0
        print("  %s's %s foot: ankle %.3f..%.3f m above the ground, toe %.3f..%.3f, largest step between frames %.3f m"
              % (who, s, min(hz), max(hz), min(tz), max(tz), slide))
    # pops: a bone's local rotation turning far more in one frame than it usually does
    for who, pose in (("a", pa), ("b", pb)):
        prev = local_rots(pose, 0)
        steps = {i: [] for i in range(len(pose.I))}
        for f in range(1, n):
            cur = local_rots(pose, f)
            for i in range(len(pose.I)):
                steps[i].append(qdeg(prev[i], cur[i]))
            prev = cur
        pops = []
        for i, st in steps.items():
            if not st:
                continue
            srt = sorted(st)
            med = srt[len(srt) // 2]
            for f, x in enumerate(st):
                if x > 8.0 and x > 4 * med + 2:
                    pops.append((x, f + 1, pose.I[i]["name"], med))
        pops.sort(reverse=True)
        print("  %s pops (> 8 deg in a frame, 4x the bone's median): %d%s" % (who, len(pops), ":" if pops else ""))
        for x, f, name, med in pops[:8]:
            print("     frame %d %s %.1f deg (median %.1f)" % (f, name, x, med))
        if loop:
            first, last = local_rots(pose, 0), local_rots(pose, n - 1)
            worst = sorted(((qdeg(first[i], last[i]), pose.I[i]["name"]) for i in range(len(pose.I))), reverse=True)[:3]
            r0, r1 = pose.frames[0]["roots"], pose.frames[-1]["roots"]
            rj = max(math.dist(r0[k], r1[k]) for k in r0)
            print("  %s loop seam: root moves %.3f m; worst bones %s" % (who, rj, ", ".join("%s %.1f" % (nm, x) for x, nm in worst)))


def transition(pa, pb, fa, fb, beats, cands):
    """The finish starts at the player's call, on a beat (a thrust peak): for each candidate first frame of the
    finish, how far it is from the loop's beat frames (pelvis jumps, the worst bones)."""
    lf = {f: (pa.positions(f), pb.positions(f), local_rots(pa, f), local_rots(pb, f)) for f in beats}
    for c in cands:
        F0, G0, la0, lb0 = fa.positions(c), fb.positions(c), local_rots(fa, c), local_rots(fb, c)
        ja = jb = 0.0
        worst = {}
        for f in beats:
            A, B, la, lb = lf[f]
            ja += math.dist(A[pa.index["SKEL_Pelvis"]], F0[fa.index["SKEL_Pelvis"]]) / len(beats)
            jb += math.dist(B[pb.index["SKEL_Pelvis"]], G0[fb.index["SKEL_Pelvis"]]) / len(beats)
            for who, pose, l0, l1 in (("a", pa, la, la0), ("b", pb, lb, lb0)):
                for i, bn in enumerate(pose.I):
                    if bn["name"].startswith("SKEL_") and "Finger" not in bn["name"]:
                        key = who + " " + bn["name"]
                        worst[key] = worst.get(key, 0.0) + qdeg(l0[i], l1[i]) / len(beats)
        top = sorted(worst.items(), key=lambda kv: -kv[1])[:5]
        print("  finish from frame %d: pelvis jumps a %.3f m, b %.3f m; worst %s"
              % (c, ja, jb, ", ".join("%s %.0f" % (k, v) for k, v in top)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("gtav_json")
    ap.add_argument("--a", nargs=3, required=True, metavar=("GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--b", nargs=3, required=True, metavar=("GCLIP", "GSKEL", "VISKEL"))
    ap.add_argument("--hands", choices=("lean", "knees", "partner"), default="lean")
    ap.add_argument("--start", type=float, default=0.0)
    ap.add_argument("--end", type=float, default=None)
    ap.add_argument("--finish", nargs=4, metavar=("GCLIP_A", "GCLIP_B", "START", "END"))
    ap.add_argument("--csv")
    ap.add_argument("--beats", help="the loop's beats (phases, space separated) for the finish's hand-over")
    a = ap.parse_args()
    data = json.load(open(a.gtav_json, encoding="utf-8"))
    rows = []
    origin = R.clip_mover(data, a.a[0], a.start)
    pa = R.retarget_pose(data, a.a[0], a.a[1], a.a[2], origin, start=a.start, end=a.end)
    pb = R.retarget_pose(data, a.b[0], a.b[1], a.b[2], origin, start=a.start, end=a.end)
    pairs = [(pa, pb)]
    if a.finish:
        ga, gb, fs, fe = a.finish[0], a.finish[1], float(a.finish[2]), float(a.finish[3])
        forigin = R.clip_mover(data, ga, fs)
        fa = R.retarget_pose(data, ga, a.a[1], a.a[2], forigin, start=fs, end=fe)
        fb = R.retarget_pose(data, gb, a.b[1], a.b[2], forigin, start=fs, end=fe)
        pairs.append((fa, fb))
    P.contacts(pairs, a.hands)
    measure("loop", pa, pb, rows)
    if a.finish:
        measure("finish", fa, fb, rows, loop=False)
        seps = [r["sep"] for r in rows if r["part"] == "finish"]
        peaks = [f for f in range(1, min(len(seps) - 1, 90)) if seps[f] <= seps[f - 1] and seps[f] < seps[f + 1]]
        print("  thrust peaks (pelvis gap minima) in the finish's first 3 s: %s" % ", ".join(
            "frame %d (%.2f s, gap %.3f)" % (f, fs + f / 30.0, seps[f]) for f in peaks))
        print("== loop -> finish (at the loop's beats)")
        beats = [int(round(float(x) * (len(pa.frames) - 1))) for x in (a.beats or "").split()] or [0]
        transition(pa, pb, fa, fb, beats, [0] + peaks)
    if a.csv:
        with open(a.csv, "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
            w.writeheader()
            w.writerows(rows)


if __name__ == "__main__":
    main()
