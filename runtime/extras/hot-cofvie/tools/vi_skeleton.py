"""Writes the GTA VI body skeletons the animation tools retarget onto (vi_skeleton_male.json, vi_skeleton_female.json)
from YOUR packs.rpf: every joint's name, hash, parent, default rotation and translation. Nothing of the game is
in this repository; this reads it from your copy.

Usage: python -I vi_skeleton.py <game folder or packs.rpf> <out folder>

The skeletons are the two body fragments at known places in packs.rpf of the 1.0.2.1 build (Xbox Series, PE
timestamp 1794606036), each checked (joint count, a few joints by name) before it is written. Read with mandy's
skeleton reader (third_party/mandy/tools/vi_skeleton_reader.py).
"""
import argparse
import json
import mmap
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy", "tools"))
import vi_skeleton_reader as reader  # noqa: E402

# (file name, first stream of the fragment in packs.rpf, joint count) for build 1794606036
SKELETONS = [("vi_skeleton_male.json", 0x454ED010, 560), ("vi_skeleton_female.json", 0x45417010, 596)]
MUST_HAVE = ("SKEL_ROOT", "SKEL_Pelvis", "SKEL_Spine0", "SKEL_Head", "SKEL_L_Hand", "SKEL_R_Foot")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", help="the game folder (with packs.rpf) or packs.rpf itself")
    ap.add_argument("out", help="folder for the skeleton files")
    a = ap.parse_args()
    arch = a.game if a.game.lower().endswith(".rpf") else os.path.join(a.game, "packs.rpf")
    os.makedirs(a.out, exist_ok=True)
    with open(arch, "rb") as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as m:
        for name, at, count in SKELETONS:
            try:
                pages, _gfx = reader.load_resource(m, at)
                joints, worst = reader.read_skeleton(pages, reader.drawable_at(pages, None))
            except Exception as e:  # a different build or a damaged archive
                raise SystemExit("%s: no skeleton at 0x%X of %s (%s). This tool knows the 1.0.2.1 build only."
                                 % (name, at, arch, e))
            names = {j["name"] for j in joints}
            if len(joints) != count or any(n not in names for n in MUST_HAVE):
                raise SystemExit("%s: the fragment at 0x%X has %d joints, not the %d expected" % (name, at, len(joints), count))
            out = [{"name": j["name"], "hash": j["hash"], "parent": j["parent"], "rotation": list(j["rotation"]),
                    "translation": list(j["translation"])} for j in joints]
            path = os.path.join(a.out, name)
            with open(path, "w") as f:
                json.dump(out, f, indent=0)
            print("%s: %d joints (bind check %.1g)" % (path, len(joints), worst))


if __name__ == "__main__":
    main()
