"""The second-slot build's tests (tools/anim_slots.py, gtav_pair.py --slot, tools/build_slot_test.py), without the game.

  python -I tools/test_slots.py

Needs setup's data (the template clip and the skeletons in data/), else it says "not tried" and passes. Checks that
  * a build without --slot is byte for byte what the code before this feature built (git merge-base with dev/1.3.1;
    two scenes, with --stages; not tried when git has no such base),
  * a slot build is the same bytes twice, is named <out>__<slot>_a / _b, and leaves out the layer it shares,
  * the refusals: a clip sharing the body animation, a clip that does not exist, the template's own loop, --slot with
    --stages, a clip lacking a track the scene moves.
Exit 0 and the line "slot test: passed" when all is as expected."""
import io
import os
import subprocess
import sys
import tarfile
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import test_build_repeat  # noqa: E402

DATA = os.path.join(ROOT, "data")
TEMPLATE = test_build_repeat.TEMPLATE
VM, VF = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
SPECS = ("missionary,her_a=0.04", "doggy,her_a=0.04,strokes=2")
SLOT = "c_kiss_double_02"
MANDY = os.path.join(ROOT, "third_party", "mandy")
fails = []


def check(cond, what):
    if not cond:
        fails.append(what)
        print("FAILED  " + what)


def build(tools, prefix, spec, *extra):
    args = [sys.executable, "-I", os.path.join(tools, "gtav_pair.py"), TEMPLATE, "-", prefix,
            "--a", "b_makeout_loop_jason", "pose:" + spec, "-", VM, "--b", "b_makeout_loop_lucia", "pose:" + spec, "-", VF,
            "--beats", "b-pelvis", "--mandy", MANDY] + list(extra)
    return subprocess.Popen(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def base_tools(tmp):
    """The tools folder as it was before this feature (the merge base with dev/1.3.1), or None."""
    try:
        base = subprocess.run(["git", "merge-base", "HEAD", "dev/1.3.1"], cwd=ROOT, capture_output=True, check=True).stdout.decode().strip()
        raw = subprocess.run(["git", "archive", base, "tools"], cwd=ROOT, capture_output=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None
    with tarfile.open(fileobj=io.BytesIO(raw)) as t:
        t.extractall(tmp, filter="data") if hasattr(tarfile, "data_filter") else t.extractall(tmp)
    return os.path.join(tmp, "tools")


def main():
    if not all(os.path.isfile(p) for p in (TEMPLATE, VM, VF)):
        print("slot test: not tried (setup's data step has not made the template clip and the skeletons)")
        return 0
    sys.path.insert(0, ROOT)
    import anim_slots
    with tempfile.TemporaryDirectory(prefix="hcv-slots-") as tmp:
        old = base_tools(os.path.join(tmp, "old_tools"))
        jobs = []
        for i, spec in enumerate(SPECS):
            for who, tools in (("new", HERE), ("old", old)):
                if tools is None:
                    continue
                d = os.path.join(tmp, "%s%d" % (who, i))
                os.makedirs(d)
                jobs.append((who, i, build(tools, os.path.join(d, "plain"), spec, "--stages")))
            d = os.path.join(tmp, "slot%d" % i)
            for k in ("x", "y"):
                os.makedirs(d + k)
                jobs.append(("slot" + k, i, build(HERE, os.path.join(d + k, "s"), spec, "--slot", SLOT, "--check")))
        for who, i, p in jobs:
            out = p.communicate()[0].decode("utf-8", "replace")
            check(p.returncode == 0, "%s build of scene %d failed: %s" % (who, i, out[-600:]))
        if old is None:
            print("slot test: default output not compared (no git merge base with dev/1.3.1)")
        for i in range(len(SPECS)):
            if old is not None:
                check(test_build_repeat.compare(os.path.join(tmp, "new%d" % i), os.path.join(tmp, "old%d" % i), say=lambda *_: None),
                      "scene %d: a build without --slot differs from the code before it" % i)
            sx, sy = os.path.join(tmp, "slot%dx" % i), os.path.join(tmp, "slot%dy" % i)
            check(test_build_repeat.compare(sx, sy, say=lambda *_: None), "scene %d: the slot build is not the same twice" % i)
            names = sorted(os.listdir(sx))
            check(names == ["s__%s_a.viap" % SLOT, "s__%s_b.viap" % SLOT],
                  "scene %d: the slot files are %s, not s__%s_a / _b" % (i, names, SLOT))
        # the refusals: no file, a message
        def refused(what, text, *extra):
            d = os.path.join(tmp, "r")
            os.makedirs(d, exist_ok=True)
            p = build(HERE, os.path.join(d, "r"), SPECS[0], *extra)
            out = p.communicate()[0].decode("utf-8", "replace")
            check(p.returncode != 0 and text in out, "%s: expected a refusal with '%s', exit %d: %s" % (what, text, p.returncode, out[-300:]))
            check(not [f for f in os.listdir(d) if f.endswith(".viap")], "%s: wrote a patch" % what)
        refused("a clip sharing the body animation", "body layer", "--slot", "cm_kiss_double_02")
        refused("no such clip", "no pair clip", "--slot", "nope")
        refused("the template's own loop", "template's own loop", "--slot", "b_makeout_loop")
        refused("--slot with --stages", "the loop only", "--slot", SLOT, "--stages")
        # a clip lacking a track the scene moves (a track of the template's animation that c_kiss_double_02's has not)
        dic = anim_slots.Dictionary(TEMPLATE, MANDY)
        gone = sorted(dic.tracks(dic.layers("b_makeout_loop_jason")[0][0]) - dic.tracks(dic.layers(SLOT + "_jason")[0][0]))
        check(bool(gone), "the template's body animation should have a track c_kiss_double_02's has not")
        today = anim_slots.today_clips("b_makeout_loop", ["a_to_am", "b_ending_01", "am_to_a"])
        moving = [(0.0, 0.0, 0.0, 1.0), (0.0, 0.0, 0.2, 0.98)]
        try:
            anim_slots.plan(dic, "b_makeout_loop", SLOT, today, {gone[0]: moving}, {}, 4.2333)
            check(False, "a moving track the clip lacks was not refused")
        except anim_slots.SlotError as e:
            check("lacks 1 track" in str(e), "the missing-track refusal said: %s" % e)
        plan = anim_slots.plan(dic, "b_makeout_loop", SLOT, today, {gone[0]: [moving[0]] * 2}, {}, 4.2333)   # held still: fine
        check(plan["k"] == 1 and abs(plan["stretch"] - 4.3333 / 4.2333) < 1e-3, "the loop's mapping onto %s: %s" % (SLOT, plan))
        check(len(plan["skip"]["a"]) == 0 and len(plan["skip"]["b"]) == 1, "the shared layer left out: %s" % plan["skip"])
        long_plan = anim_slots.plan(dic, "b_makeout_loop", "d_ending_01", today, {}, {}, 4.2333)
        check(long_plan["k"] == 6, "a 27.17 s clip should take 6 loops, not %d" % long_plan["k"])
    print("slot test: %s" % ("passed" if not fails else "FAILED (%d)" % len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
