"""Exports a built scene (tools/pose_builder.py) to an .hcm file (tools/hcm.py), so every existing scene can be
authored further as a file.

TOOLING ONLY: nothing in the game reads .hcm files yet. pose_builder.py is read, never changed: this uses its public
entry point `pair_poses(spec, vi_male, vi_female)`, which returns his and her Pose (tools/gtav_retarget.py): the
clip's local rotation of every bone and the root's place per frame, the very data the .viap encoder takes.

Usage:  python -I tools/hcm_from_pose.py <scene>[,key=value...] <out.hcm> [--data <folder with the skeleton json>]
        e.g.  python -I tools/hcm_from_pose.py missionary,stroke=0.1 missionary.hcm

What it carries: both actors, every bone of each skeleton (bone 0, SKEL_ROOT, also carries the position, in the
clip's frame: the pair's, ground at z = -1, as to_clip makes it), the beats (strokes, evenly spaced), the loop
stage's bounds, the meta (label, scene spec, performer both, surface / edge where the scene has them). What it
cannot carry: the contact markers (pose_builder keeps its contacts in its report, not in frames), the enter /
ending / exit stage clips (export each with `,mode=enter,seconds=...` like gtav_pair --stages), translations of
bones other than the root (the poses keep every other bone at its skeleton's rest translation), and the car scenes'
cabins (a scene's props are not part of an animation).
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hcm  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROT, TRANS = hcm.joaat("bonerotation"), hcm.joaat("bonetranslation")


def actor_from_pose(pose, skeleton_name):
    """A Pose (its .I skeleton bone dicts, .tracks() as in gtav_retarget.Pose) -> hcm.Actor."""
    bones = [hcm.joaat(b["name"]) for b in pose.I]
    if pose.I[0]["name"] != "SKEL_ROOT" or pose.I[0].get("parent") is not None:
        raise hcm.HcmError("the skeleton must start with the parentless SKEL_ROOT (it carries the position)")
    tracks = pose.tracks()
    try:
        cols = [tracks[(h, ROT)] for h in bones]
        pos = tracks[(bones[0], TRANS)]
    except KeyError as e:
        raise hcm.HcmError("the pose has no track %s" % (e,))
    n = len(pos)
    rot = [[col[f] for col in cols] for f in range(n)]
    return hcm.Actor(hcm.joaat(skeleton_name), bones, rot, [tuple(p) for p in pos])


def from_poses(pose_a, pose_b, strokes=0, meta=None, stage="loop", loop=True, skeleton_names=("vi_skeleton_male",
                                                                                           "vi_skeleton_female")):
    """His and her Pose -> hcm.Anim (beats = `strokes` evenly spaced from frame 0; the stage's bounds)."""
    a, b = actor_from_pose(pose_a, skeleton_names[0]), actor_from_pose(pose_b, skeleton_names[1])
    n = len(a.pos)
    if len(b.pos) != n:
        raise hcm.HcmError("his pose has %d frames, hers %d" % (n, len(b.pos)))
    markers = [hcm.Marker("beat", int(round(i / strokes * (n - 1)))) for i in range(int(strokes))]
    markers += [hcm.Marker(stage + "_begin", 0), hcm.Marker(stage + "_end", n - 1)]
    m = {"performer": "both"}
    m.update(meta or {})
    return hcm.Anim(hcm.FPS, loop, float(pose_a.duration), [a, b], markers, m)


def export_scene(spec, vi_male, vi_female, out):
    """A scene spec ('missionary,stroke=0.1') -> the .hcm at `out`; returns the Anim."""
    import pose_builder
    pa, pb = pose_builder.pair_poses(spec, vi_male, vi_female, log=lambda *a: None)
    sc = pose_builder.parse(spec)
    p = sc.p
    meta = {"label": spec, "author": "Hot CofVIe", "licence": "GPL-3.0-or-later"}
    for k in ("surface", "edge"):
        if k in p:
            meta[k] = str(p[k])
    anim = from_poses(pa, pb, strokes=round(float(p.get("strokes", 0))), meta=meta,
                      loop=p.get("mode", "loop") == "loop", stage=p.get("mode", "loop"))
    hcm.write(out, anim)
    return anim


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("scene")
    ap.add_argument("out")
    ap.add_argument("--data", default=os.path.join(ROOT, "data"))
    a = ap.parse_args()
    try:
        anim = export_scene(a.scene, os.path.join(a.data, "vi_skeleton_male.json"),
                            os.path.join(a.data, "vi_skeleton_female.json"), a.out)
    except (ValueError, OSError) as e:
        sys.exit(str(e))
    print("%s: %d frames over %.4f s, written to %s" % (a.scene, anim.frames, anim.seconds, a.out))


if __name__ == "__main__":
    main()
