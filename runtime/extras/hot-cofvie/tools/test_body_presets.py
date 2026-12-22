"""The body shapes' presets setup installs (config/body_presets/*.ini), without the game.
  python -I tools/test_body_presets.py
Each has a name and at least one bone line `<bone> = <sx> <sy> <sz>` (or one number), every factor within the core's
0.7..1.4 (core_bodyshape.inl ParsePreset clamps beyond it), at most 24 bones, no bone twice; three or four modest ones.
"""
# selftest: the body shapes' presets (config/body_presets)
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    fails = []
    folder = os.path.join(ROOT, "config", "body_presets")
    files = sorted(n for n in os.listdir(folder) if n.endswith(".ini"))
    if not 3 <= len(files) <= 6:
        fails.append("%d preset(s): three or four were asked for" % len(files))
    for n in files:
        name, bones = None, []
        for line in open(os.path.join(folder, n), encoding="utf-8"):
            line = line.split(";")[0].split("#")[0].strip()
            if "=" not in line:
                continue
            k, _, v = (x.strip() for x in line.partition("="))
            if k.lower() == "name":
                name = v
                continue
            nums = v.split()
            try:
                f = [float(x) for x in nums]
            except ValueError:
                fails.append("%s: %s: not numbers" % (n, k))
                continue
            if len(f) not in (1, 3):
                fails.append("%s: %s: 1 or 3 numbers" % (n, k))
            if any(not 0.7 <= x <= 1.4 for x in f):
                fails.append("%s: %s: a factor beyond 0.7..1.4" % (n, k))
            bones.append(k.lower())
        if not name:
            fails.append("%s: no name" % n)
        if not bones or len(bones) > 24 or len(set(bones)) != len(bones):
            fails.append("%s: %d bone(s), %d different" % (n, len(bones), len(set(bones))))
    for f in fails:
        print("  " + f)
    print("body presets test: %s" % ("passed" if not fails else "FAILED (%d)" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
