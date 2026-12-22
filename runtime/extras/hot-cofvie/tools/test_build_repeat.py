"""Two builds of the same inputs are byte for byte the same (2026-12-15: the blocks' signatures were random before).

  python -I tools/test_build_repeat.py                 one scene's patches built twice (two processes, two folders),
                                                       compared byte for byte; needs setup's data (the template clip
                                                       and the skeletons in data/), else it says so and passes
  python -I tools/test_build_repeat.py <dir> <dir>     two data folders compared (every file but logs/): what setup's
                                                       data step made before and after a change to the build

Exit 0 when the same, 1 when not (each file that differs is named, with how many bytes differ).
"""
# selftest: two builds give the same bytes (tools/test_build_repeat.py)
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data")
TEMPLATE = os.path.join(DATA, "templates", "scripted_safehouse_partner_interactions_ch1_bed_jason.bin")
SPEC = "missionary,her_a=0.04,strokes=2"


def files(root):
    out = {}
    for d, dirs, names in os.walk(root):
        dirs[:] = [x for x in dirs if x != "logs"]
        for n in names:
            p = os.path.join(d, n)
            out[os.path.relpath(p, root)] = p
    return out


def compare(a, b, say=print):
    fa, fb = files(a), files(b)
    bad = 0
    for k in sorted(set(fa) | set(fb)):
        if k not in fa or k not in fb:
            say("  only in %s: %s" % (a if k in fa else b, k))
            bad += 1
            continue
        x, y = open(fa[k], "rb").read(), open(fb[k], "rb").read()
        if x != y:
            n = sum(1 for i in range(min(len(x), len(y))) if x[i] != y[i]) + abs(len(x) - len(y))
            say("  differs: %s (%d byte(s); sizes %d, %d)" % (k, n, len(x), len(y)))
            bad += 1
    say("%d file(s) compared, %d differ" % (len(set(fa) | set(fb)), bad))
    return bad == 0


def build_twice():
    vm, vf = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
    if not all(os.path.isfile(p) for p in (TEMPLATE, vm, vf)):
        print("build repeat test: not tried (setup's data step has not made the template clip and the skeletons)")
        return True
    with tempfile.TemporaryDirectory(prefix="hcv-repeat-") as tmp:
        procs = []
        for k in ("one", "two"):
            d = os.path.join(tmp, k)
            os.makedirs(d)
            args = [sys.executable, "-I", os.path.join(HERE, "gtav_pair.py"), TEMPLATE, "-", os.path.join(d, "repeat"),
                    "--a", "b_makeout_loop_jason", "pose:" + SPEC, "-", vm, "--b", "b_makeout_loop_lucia",
                    "pose:" + SPEC, "-", vf, "--beats", "b-pelvis"]
            procs.append(subprocess.Popen(args, cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE))
        for p in procs:
            _out, err = p.communicate()
            if p.returncode:
                print(err.decode("utf-8", "replace")[-2000:])
                print("build repeat test: FAILED (the build failed)")
                return False
        made = files(os.path.join(tmp, "one"))
        if not made:
            print("build repeat test: FAILED (nothing was built)")
            return False
        ok = compare(os.path.join(tmp, "one"), os.path.join(tmp, "two"))
        print("build repeat test: %s (%s built twice)" % ("passed" if ok else "FAILED", ", ".join(sorted(made))))
        return ok


def main():
    if len(sys.argv) == 3:
        ok = compare(sys.argv[1], sys.argv[2])
        print("the same" if ok else "NOT the same")
    else:
        ok = build_twice()
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
