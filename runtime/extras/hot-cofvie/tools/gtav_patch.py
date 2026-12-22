"""LEGACY (GTA V; development and testing only, see README.md). Builds an animation patch that puts a GTA V
clip (ycd2json JSON) into a GTA VI template clip, retargeted to a VI skeleton (gtav_retarget.py), for the Hot CofVIe
core's `animpatch`. (gtav_pair.py still takes its list of track types to keep, KEEP.)

Two clips authored together (a GTA V synchronised scene, e.g. rcmpaparazzo_2 shag_loop_a + shag_loop_poppy) keep
their placement: each ped's mover is baked into its root relative to one origin, the first frame of
--origin-clip's mover, so that ped stands where the pair is started (facing its heading) and the other where GTA V
put it. (VI's scripted-anim task does not place peds by the clip's mover.)

Usage:
  python -I gtav_patch.py <template.bin> <template clip> <gtav.json> <gtav clip> <gtav.skel> <vi_skeleton.json>
                          <out.viap> [--origin-clip <gtav clip>] [--check]
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import anim_patch  # noqa: E402
import gtav_retarget  # noqa: E402
import vi_anim  # noqa: E402

# track types that always keep the template's own values: not bones (controls, camera) and the mover tracks this
# tool does not fill
KEEP = {vi_anim.joaat(n) for n in ("genericcontrol", "cameratranslation", "generictranslation")} | {0x60D0644C,
                                                                                                    0xBD8D191D}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("template")
    ap.add_argument("template_clip")
    ap.add_argument("gtav_json")
    ap.add_argument("gtav_clip")
    ap.add_argument("gtav_skel")
    ap.add_argument("vi_skeleton")
    ap.add_argument("out")
    ap.add_argument("--origin-clip", help="GTA V clip whose first mover position (x, y) becomes the origin")
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    data = json.load(open(a.gtav_json, encoding="utf-8"))
    origin = gtav_retarget.clip_mover(data, a.origin_clip or a.gtav_clip)
    dur, src = gtav_retarget.retarget(data, a.gtav_clip, a.gtav_skel, a.vi_skeleton, origin)
    print("source %s: %.3f s, %d VI tracks, origin %s" % (a.gtav_clip, dur, len(src),
                                                          [round(x, 3) for x in origin[0]] if origin else None))
    td, tc, layers, report = anim_patch.build(a.template, a.template_clip, None, None, a.mandy, "auto", a.vi_skeleton,
                                              src=src, keep_types=KEEP)
    for r in report:
        print(r)
    size = anim_patch.write(a.out, td, tc, layers)
    print("patch %s: %d bytes, dictionary %08X clip %08X" % (a.out, size, td["hash"], tc["hash"]))
    if a.check:
        worst = anim_patch.check(a.template, layers, a.mandy)
        print("check: patched copy decodes back with worst rotation error %.6f degrees" % worst)
        return 0 if worst < anim_patch.CHECK_DEGREES else 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
