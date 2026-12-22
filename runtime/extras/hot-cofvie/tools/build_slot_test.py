"""Builds the files for the second-slot experiment (tooling; nothing in the game uses it yet; tools/anim_slots.py).

  python -I tools/build_slot_test.py [--a missionary1] [--b doggy1] [--slot c_kiss_double_02] [--out data/slot_test]
  python -I tools/build_slot_test.py --list      the dictionary's pair clips: seconds, frames, tracks, what they share

Scene A goes into slot A as setup builds it (its six files, copied from data/ into the folder); scene B's loop is built
for slot B, the pair clip --slot (gtav_pair.py --slot): <B>__<slot>_a.viap / _b.viap. Then it prints the commands to
type in the game (cmd.txt, one a line) and what each logs. Needs setup's data step (the template clip, the skeletons and
scene A's patches in data/)."""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, ROOT)
import anim_slots  # noqa: E402

DATA = os.path.join(ROOT, "data")
TEMPLATE = os.path.join(DATA, "templates", "scripted_safehouse_partner_interactions_ch1_bed_jason.bin")
MANDY = os.path.join(ROOT, "third_party", "mandy")
DICT = "scripted@safehouse@partner_interactions@ch1@bed@jason"
LOOP = "b_makeout_loop"
STAGE_FILES = ("a", "b", "ea", "eb", "xa", "xb")


def scene_spec(name):
    import setup
    for s, spec in setup.SCENES:
        if s == name:
            return spec
    sys.exit("no scene '%s' in setup.SCENES (%s)" % (name, ", ".join(s for s, _ in setup.SCENES)))


def slot_command(spec, prefix, slot, check=True):
    """gtav_pair.py's arguments (after the interpreter) for scene `spec` onto `slot`: setup.py's loop command."""
    vm, vf = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
    return [os.path.join(HERE, "gtav_pair.py"), TEMPLATE, "-", prefix, "--a", LOOP + "_jason", "pose:" + spec, "-", vm,
            "--b", LOOP + "_lucia", "pose:" + spec, "-", vf, "--beats", "b-pelvis", "--slot", slot] + (["--check"] if check else [])


def list_slots():
    dic = anim_slots.Dictionary(TEMPLATE, MANDY)
    today = anim_slots.today_clips(LOOP, ["a_to_am", "b_ending_01", "am_to_a"])
    print("%-24s %7s %6s  %-26s %s" % ("pair clip", "seconds", "frames", "animations jason / lucia (tracks)", "shared with today's"))
    for base, sec, frames, lay, same in anim_slots.table(dic, today, LOOP):
        mine = " ".join("%s%d:%d" % (side[0], i, n) for side, i, n, _c, _sh in lay)
        shared = ",".join("%s%d" % (side[0], i) for side, i, _n, _c, sh in lay if sh) or "-"
        print("%-24s %7.4f %6d  %-34s %-10s tracks %s" % (base, sec, frames, mine, shared, "same as the loop's" if same else "differ"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--a", default="missionary1", help="the scene in slot A (its built files from data/)")
    ap.add_argument("--b", default="doggy1", help="the scene built for slot B")
    ap.add_argument("--slot", default="c_kiss_double_02", help="slot B's pair clip (--list shows them)")
    ap.add_argument("--out", default=os.path.join(DATA, "slot_test"))
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    if not os.path.isfile(TEMPLATE):
        print("build slot test: not tried (setup's data step has not made the template clip in data/)")
        return 0
    if a.list:
        list_slots()
        return 0
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    files = []
    for k in STAGE_FILES:
        src = os.path.join(DATA, "%s_%s.viap" % (a.a, k))
        if not os.path.isfile(src):
            sys.exit("%s is not built (python setup.py, or --a another scene)" % src)
        shutil.copyfile(src, os.path.join(out, os.path.basename(src)))
        files.append(os.path.join(out, os.path.basename(src)))
    prefix = os.path.join(out, a.b)
    r = subprocess.run([sys.executable, "-I"] + slot_command(scene_spec(a.b), prefix, a.slot), cwd=ROOT,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = r.stdout.decode("utf-8", "replace")
    if r.returncode:
        print(log[-3000:])
        sys.exit("the slot build failed (above)")
    slot_files = [os.path.join(out, "%s__%s_%s.viap" % (a.b, a.slot, k)) for k in ("a", "b")]
    slot_files = [f for f in slot_files if os.path.isfile(f)]
    print("\n".join(l for l in log.splitlines() if l.startswith(("slot ", "a layer", "b layer", "patch ", "check:"))))
    print("\nfiles in %s:" % out)
    for f in files + slot_files:
        print("  %s  (%d bytes)" % (os.path.basename(f), os.path.getsize(f)))
    sj, sl = a.slot + "_jason", a.slot + "_lucia"
    text = """
Commands to type in the game (cmd.txt, one a line; paths are absolute, so the files may stay where they are; start from a
clean state: animunpatch first). The dictionary is %(dict)s.

 1. animunpatch                         logs: animunpatch: N animation(s) restored, M no longer patched
 2. animpatch %(Ap)s_a.viap and the five others of scene %(A)s: _b, _ea, _eb, _xa, _xb   (slot A as today; the loop and its
    stage clips share animations, so every one of the six is needed)
                                        logs per layer: animpatch: layer L (animation ADDR): n blocks, f frames per block
                                        (was f, n blocks), then: animpatch: K of M layer(s) of clip HASH patched
 3. animpatch %(Bj)s   (slot B, his: 3 layers: its 3 own animations)
    animpatch %(Bl)s   (slot B, hers: 2 layers: her third animation is shared with the ending, left to the game)
                                        the same lines; clip HASH is the joaat of %(sj)s / %(sl)s. A line "layer L
                                        is patched already" or "is not the patch's template" means it did not apply.
 4. animinfo %(dict)s %(sj)s      one line a layer: its animation's address. Compare with
    animinfo %(dict)s %(loop)s_jason: the three addresses must all differ (and likewise for lucia: layers 0 and 1; her layer 2
    is the ending's animation by design). The same address would mean the two clips share an animation.
 5. anim2 %(dict)s %(loop)s_jason %(loop)s_lucia same loop=1      slot A on the pair (no scene start: scene %(A)s's position)
 6. anim2 %(dict)s %(sj)s %(sl)s same loop=1 blendin=0.8   slot B played over it with a 0.8 s blend (the crossfade)
                                        logs: anim2: after 300 ms: player status S playing 1, partner status S playing 1
 7. anim2 ... the first clips again, blendin=0.8   back to A. To see slot B alone, run step 6 first after the patches.
 8. animunpatch                         puts every patched animation back (it undoes all patches, A and B).
Expected look: A is %(A)s, B is %(B)s's loop at the clip's length (%(secs).4f s for the same 6 strokes); if B plays A's
motion, or A changed, the two clips shared one animation (step 4 would have shown it)."""
    sec = anim_slots.Dictionary(TEMPLATE, MANDY).seconds(sj)
    print(text % {"dict": DICT, "A": a.a, "Ap": os.path.join(out, a.a), "B": a.b, "sj": sj, "sl": sl, "loop": LOOP,
                  "Bj": slot_files[0] if slot_files else "?", "Bl": slot_files[1] if len(slot_files) > 1 else "?", "secs": sec})
    return 0


if __name__ == "__main__":
    sys.exit(main())
