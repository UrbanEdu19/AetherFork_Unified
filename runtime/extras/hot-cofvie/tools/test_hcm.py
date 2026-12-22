"""The animation files' tests (tools/hcm.py, tools/hcs.py, tools/hcm_from_pose.py), without the game.

  python -I tools/test_hcm.py

Round trips, the smallest-three packing, every error path of the readers and of the .hcs compiler, the loop's
continuity at the wrap and, when data/ holds the skeletons (setup.py writes it), one real scene exported and read
back. Exit code 0 and the line "hcm test: passed" when all is as expected."""
# selftest: the animation files, .hcs and .hcm (tools/test_hcm.py)
import math
import os
import random
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hcm  # noqa: E402
import hcm_from_pose  # noqa: E402
import hcs  # noqa: E402

ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "data")
SAMPLE = os.path.join(ROOT, "docs", "examples", "sample_scene.hcs")
fails = []


def check(cond, what):
    if not cond:
        fails.append(what)
        print("FAILED  " + what)


def raises(fn, text, what):
    try:
        fn()
    except (hcm.HcmError, hcs.HcsError) as e:
        check(text in str(e), "%s: the message '%s' should contain '%s'" % (what, e, text))
        return
    check(False, "%s: no error" % what)


def rquat(rng):
    q = [rng.gauss(0, 1) for _ in range(4)]
    n = math.sqrt(sum(c * c for c in q))
    return tuple(c / n for c in q)


# a made-up skeleton: root, pelvis, a spine bone, a hand
def skel(rest_root=(0.0, 0.0, 1.0, 0.0)):
    names = ["SKEL_ROOT", "SKEL_Pelvis", "SKEL_Spine0", "SKEL_L_Hand"]
    par = [None, 0, 1, 2]
    rest = [rest_root, (0.0, 0.70710678, 0.0, 0.70710678), (0.0, 0.0, 0.0, 1.0), (0.0, 0.0, 0.0, 1.0)]
    return [{"name": n, "hash": hcm.joaat(n), "parent": p, "rotation": list(r), "translation": [0.0, 0.0, 0.1 * i]}
            for i, (n, p, r) in enumerate(zip(names, par, rest))]


SK = {"male": skel(), "female": skel()}


def anim(rng, frames=9, bones=7):
    ids = [hcm.joaat("bone%d" % i) for i in range(bones)]
    acts = [hcm.Actor(hcm.joaat(n), list(ids), [[rquat(rng) for _ in ids] for _ in range(frames)],
                      [(rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(-3, 3)) for _ in range(frames)])
            for n in ("vi_skeleton_male", "vi_skeleton_female")]
    return hcm.Anim(30, True, frames / 30.0, acts,
                    [hcm.Marker("beat", 0), hcm.Marker("contact_on", 3, 1, hcm.joaat("hand")),
                     hcm.Marker("loop_begin", 0), hcm.Marker("loop_end", frames - 1)],
                    {"label": "t\u00e9st", "author": "me", "licence": "CC0", "performer": "both", "aim": "0.1"})


def test_roundtrip(tmp):
    rng = random.Random(7)
    a = anim(rng)
    path = os.path.join(tmp, "a.hcm")
    hcm.write(path, a)
    b = hcm.read(path)
    check(b.fps == 30 and b.loop and abs(b.seconds - a.seconds) < 1e-6 and b.frames == a.frames, "header round trip")
    check(b.meta == a.meta and b.markers == a.markers, "meta and markers round trip")
    worst = 0.0
    for x, y in zip(a.actors, b.actors):
        check(x.bones == y.bones and x.skeleton == y.skeleton, "bone lists round trip")
        for fx, fy in zip(x.rot, y.rot):
            for qx, qy in zip(fx, fy):
                worst = max(worst, hcm.quat_error(qx, qy))
        check(all(max(abs(float(u) - v) for u, v in zip(px, py)) < 1e-6 for px, py in zip(x.pos, y.pos)),
              "positions round trip (float32)")
    check(worst <= hcm.QUANT_ERROR, "rotations within %g of the originals (worst %.2e)" % (hcm.QUANT_ERROR, worst))
    # a second round trip changes nothing: the packing is stable
    path2 = os.path.join(tmp, "b.hcm")
    hcm.write(path2, b)
    check(open(path, "rb").read() == open(path2, "rb").read(), "writing what was read gives the same bytes")


def test_packing():
    s = math.sqrt(0.5)
    cases = {"x largest": (0.9, 0.1, 0.2, 0.1), "y largest": (0.1, -0.9, 0.2, 0.1), "z largest": (0.1, 0.2, 0.9, -0.1),
             "w largest": (0.1, 0.2, 0.3, 0.9), "negative w": (0.0, 0.0, 0.0, -1.0), "negative largest x": (-0.9, 0.1, 0.2, 0.1),
             "ties": (0.5, 0.5, 0.5, 0.5), "diagonal": (s, 0.0, 0.0, s), "identity": (0.0, 0.0, 0.0, 1.0)}
    for name, q in cases.items():
        n = math.sqrt(sum(c * c for c in q))
        q = tuple(c / n for c in q)
        three, drop = hcm.pack_quat(q)
        check(abs(q[drop]) >= max(abs(c) for c in q) - 1e-12, "%s: the dropped component is the largest" % name)
        r = hcm.unpack_quat(three, drop)
        check(r[drop] >= 0, "%s: the dropped component comes back positive" % name)
        check(hcm.quat_error(q, r) <= hcm.QUANT_ERROR, "%s: rebuilt within the bound (%.2e)" % (
            name, hcm.quat_error(q, r)))
        check(all(-32767 <= v <= 32767 for v in three), "%s: the kept components fit int16" % name)
    rng = random.Random(1)
    worst = max(hcm.quat_error(q, hcm.unpack_quat(*hcm.pack_quat(q))) for q in (rquat(rng) for _ in range(20000)))
    check(worst <= hcm.QUANT_ERROR, "20000 random quaternions: worst error %.2e within %g" % (worst, hcm.QUANT_ERROR))
    raises(lambda: hcm.pack_quat((0.0, 0.0, 0.0, 2.0)), "not a unit quaternion", "a long quaternion")
    raises(lambda: hcm.pack_quat((0.0, 0.0, 0.0, 0.0)), "not a unit quaternion", "a zero quaternion")


def test_errors(tmp):
    rng = random.Random(3)
    a = anim(rng)
    path = os.path.join(tmp, "e.hcm")
    hcm.write(path, a)
    data = open(path, "rb").read()

    def put(name, blob):
        p = os.path.join(tmp, name)
        open(p, "wb").write(blob)
        return p

    raises(lambda: hcm.read(put("magic", b"HCM2" + data[4:])), "magic", "wrong magic")
    raises(lambda: hcm.read(put("empty", b"")), "magic", "an empty file")
    raises(lambda: hcm.read(put("trunc1", data[:10])), "truncated", "a cut header")
    raises(lambda: hcm.read(put("trunc2", data[:len(data) // 2])), "truncated", "a cut frame block")
    raises(lambda: hcm.read(put("trunc3", data[:-1])), "truncated", "one byte short")
    raises(lambda: hcm.read(put("extra", data + b"\0")), "after the last frame", "trailing bytes")
    raises(lambda: hcm.read(put("ver", data[:4] + b"\x09\x00" + data[6:])), "version", "a wrong version")
    raises(lambda: hcm.read(put("fps", data[:6] + b"\x3c\x01" + data[8:])), "fps", "a wrong fps")
    raises(lambda: hcm.read(put("act", data[:12] + b"\x03" + data[13:])), "actors", "a wrong actor count")
    # a non-unit packed quaternion: three kept components of 32767 each
    head = len(data) - (a.frames * 2 * (7 * 6 + 2 + 12))
    bad = bytearray(data)
    bad[head:head + 6] = b"\xff\x7f" * 3
    raises(lambda: hcm.read(put("nonunit", bytes(bad))), "not a unit quaternion", "a non-unit quaternion in a file")
    # bone count mismatch (the bone list says 7, a frame row holds 6)
    c = anim(rng)
    c.actors[1].rot[2] = c.actors[1].rot[2][:-1]
    raises(lambda: hcm.write(os.path.join(tmp, "x.hcm"), c), "bone count mismatch", "a short rotation row")
    c = anim(rng)
    c.actors[1].pos = c.actors[1].pos[:-1]
    raises(lambda: hcm.write(os.path.join(tmp, "x.hcm"), c), "position frames", "a missing position frame")
    c = anim(rng)
    c.actors[0].rot[1][2] = (0.0, 0.0, 0.0, 3.0)
    raises(lambda: hcm.write(os.path.join(tmp, "x.hcm"), c), "not a unit quaternion", "a non-unit quaternion on writing")
    for what, fn, msg in [
            ("one actor", lambda x: x.actors.pop(), "holds 2"),
            ("marker past the end", lambda x: x.markers.append(hcm.Marker("beat", 99)), "frames"),
            ("a marker kind", lambda x: x.markers.append(hcm.Marker("boom", 1)), "marker kind"),
            ("a performer", lambda x: x.meta.update(performer="c"), "performer"),
            ("a meta line break", lambda x: x.meta.update(label="a\nb"), "line break"),
            ("an infinite position", lambda x: x.actors[0].pos.__setitem__(0, (math.inf, 0, 0)), "finite")]:
        c = anim(rng)
        fn(c)
        raises(lambda: hcm.write(os.path.join(tmp, "x.hcm"), c), msg, what)


def test_hcs():
    anim_ = hcs.compile_text(open(SAMPLE, encoding="utf-8").read(), SK)
    check(anim_.frames == 128 and anim_.loop and abs(anim_.seconds - 4.2333) < 1e-9, "the sample: 128 frames, a loop")
    check(sum(m.kind == "beat" for m in anim_.markers) == 6, "the sample: six beats")
    check(anim_.meta["label"] == "Sample rock" and anim_.meta["surface"] == "0.55" and anim_.meta["performer"] == "both",
          "the sample's meta")
    pa = anim_.actors[0].pos
    check(abs(pa[0][1] - 0.75) < 1e-9 and abs(pa[-1][1] - 0.75) < 1e-9, "the pelvis starts and ends at its phase 0 key")
    mid = pa[(anim_.frames - 1) // 2]
    check(abs(mid[1] - 0.85) < 2e-3, "the pelvis reaches its phase 0.5 key (%.4f)" % mid[1])
    # looped continuity: the step from the last frame to the first is no bigger than a step inside
    for who in (0, 1):
        act = anim_.actors[who]
        steps = [math.dist(act.pos[i], act.pos[i + 1]) for i in range(len(act.pos) - 1)]
        wrap = math.dist(act.pos[-1], act.pos[0])
        check(wrap <= max(steps) + 1e-9, "actor %d: the position's wrap step %.5f is within the largest step %.5f" % (
            who, wrap, max(steps)))
        check(max(hcm.quat_error(act.rot[-1][b], act.rot[0][b]) for b in range(len(act.bones))) < 1e-9,
              "actor %d: the last frame's rotations are the first's" % who)
        # the velocity does not jump at the wrap (Catmull-Rom is C1): first and last step alike
        check(abs(steps[0] - steps[-1]) <= 0.15 * max(steps) + 1e-9, "actor %d: the speed is continuous across the wrap "
              "(%.5f / %.5f)" % (who, steps[-1], steps[0]))
    # a rotation, halfway: the spine at 6 degrees about x from its rest, slerped
    spine = anim_.actors[0].rot[anim_.frames // 2][2]
    ang = 2 * math.degrees(math.acos(min(1.0, abs(spine[3]))))
    check(abs(ang - 12.0) < 0.5, "the spine key at phase 0.5 reaches 12 degrees (%.2f)" % ang)
    # shortest path: keys 350 and 10 degrees about z pass through 0, not 180
    t = "seconds 1\nactor a male\nkey 0 bone SKEL_Spine0 0 0 350\nkey 0.5 bone SKEL_Spine0 0 0 10\n" \
        "actor b male\nloop no\n"
    raises(lambda: hcs.compile_text(t, SK), "before the first actor", "a header key after an actor")
    t = t.replace("loop no\n", "")
    q = hcs.compile_text(t.replace("seconds 1\n", "seconds 1\nloop no\n"), SK).actors[0].rot[8][2]
    ang = 2 * math.degrees(math.asin(abs(q[2])))
    check(ang < 12.0, "slerp takes the short way between 350 and 10 degrees (%.2f at the quarter)" % ang)
    # a non-loop holds its end keys
    nl = hcs.compile_text("seconds 1\nloop no\nactor a male\nkey 0.2 pelvis 1 2 3\nkey 0.6 pelvis 2 2 3\nactor b female\n", SK)
    check(nl.actors[0].pos[0] == (1.0, 2.0, 3.0) and nl.actors[0].pos[-1] == (2.0, 2.0, 3.0) and not nl.loop,
          "a non-loop holds its first and last key outside them")
    # a one-key loop is constant; a bone's key at phase 1 stands in for phase 0
    one = hcs.compile_text("seconds 1\nactor a male\nkey 1 pelvis 1 2 3\nactor b female\n", SK)
    check(all(p == (1.0, 2.0, 3.0) for p in one.actors[0].pos), "one key in a loop: held")
    # the written .hcm reads back
    with tempfile.TemporaryDirectory() as tmp:
        p = os.path.join(tmp, "s.hcm")
        hcm.write(p, anim_)
        back = hcm.read(p)
        check(back.frames == anim_.frames and back.meta == anim_.meta, "the sample compiles, writes and reads back")


def test_hcs_errors():
    ok = "seconds 1\nactor a male\nactor b female\n"

    def c(text, msg, what):
        raises(lambda: hcs.compile_text(text, SK), msg, what)

    c("", "no 'seconds'", "an empty file")
    c("seconds 1\n", "no 'actor", "no actors")
    c("seconds 1\nactor a male\n", "no 'actor b", "one actor only")
    c("seconds x\n", "line 1: seconds 'x' is not a number", "a bad number")
    c("seconds 0\n" + ok, "between 0.1 and 600", "zero seconds")
    c("seconds 1\nseconds 2\n" + ok, "line 2: 'seconds' twice", "a duplicate header")
    c("seconds 1\nbeats 2.5\n" + ok, "line 2: beats", "bad beats")
    c("seconds 1\nloop maybe\n" + ok, "line 2: loop", "bad loop")
    c("seconds 1\nperformer c\n" + ok, "line 2: performer", "bad performer")
    c("seconds 1\nstage never\n" + ok, "line 2: stage", "bad stage")
    c("seconds 1\nfrobnicate 1\n" + ok, "line 2: unknown directive", "unknown directive")
    c("seconds 1\nlabel\n" + ok, "line 2: 'label' needs a text", "an empty label")
    c("seconds 1\nactor a robot\n", "line 2: 'actor a|b male|female'", "bad skeleton kind")
    c("seconds 1\nactor c male\n", "line 2: 'actor a|b", "bad actor name")
    c("seconds 1\nactor a male\nactor a male\n", "line 3: actor a twice", "a repeated actor")
    c("seconds 1\nkey 0 pelvis 0 0 0\n" + ok, "line 2: a key line before any 'actor'", "a key before an actor")
    c(ok + "key 2 pelvis 0 0 0\n", "line 4: phase 2 is outside 0..1", "a phase out of range")
    c(ok + "key a pelvis 0 0 0\n", "line 4: phase 'a' is not a number", "a bad phase")
    c(ok + "key 0\n", "line 4: 'key <phase>", "a short key line")
    c(ok + "key 0 pelvis 0 0\n", "line 4: 'key <phase> pelvis <x> <y> <z>'", "a short pelvis")
    c(ok + "key 0 turn\n", "line 4: 'key <phase> turn", "a turn without angles")
    c(ok + "key 0 turn 1 2 3 4\n", "line 4: 'key <phase> turn", "a long turn")
    c(ok + "key 0 bone SKEL_Spine0 1 2\n", "line 4: 'key <phase> bone", "a short bone line")
    c(ok + "key 0 bone SKEL_Spine0 1 2 q\n", "line 4: angle 'q' is not a number", "a bad angle")
    c(ok + "key 0 hand 1 2 3\n", "line 4: 'key <phase> hand': pelvis, turn or bone (hand, foot and look targets: not yet)",
      "a target (not yet)")
    c(ok + "key 0 pelvis 0 0 0\nkey 0 pelvis 1 1 1\n", "line 5: this channel of actor", "two keys at one phase")
    c(ok + "key 0 pelvis 0 0 0\nkey 1 pelvis 1 1 1\n", "line 5:", "phase 0 and 1 differing in a loop")
    try:
        hcs.compile_text("seconds 1\nactor a male\nkey 0 bone SKEL_Spine1 0 0 0\nactor b female\n", SK)
        check(False, "an unknown bone: no error")
    except hcs.HcsError as e:
        msg = str(e)
        check(msg.startswith("line 3: unknown bone 'SKEL_Spine1'") and "SKEL_Spine0" in msg,
              "an unknown bone names the line and the nearest bones: " + msg)
    c(ok.replace("actor a male", "actor a male\nkey 0 bone zzzz 0 0 0"), "no similar name", "a bone nothing is like")
    raises(lambda: hcs.compile_text(ok, {"male": SK["male"]}, data_dir=os.path.join(ROOT, "no_such_folder")),
           "line 3:", "a missing skeleton file")
    # a comment after a value is fine
    a = hcs.compile_text("seconds 1 # one second\n# note\nactor a male # him\nactor b female\n", SK)
    check(a.frames == 31, "comments are skipped")


def test_converter(tmp):
    class FakePose:   # what gtav_retarget.Pose offers: .I, .duration, .tracks()
        def __init__(self, sk, frames, seed):
            rng = random.Random(seed)
            self.I, self.duration = sk, frames / 30.0
            rot, tr = hcm.joaat("bonerotation"), hcm.joaat("bonetranslation")
            self.t = {}
            for b in sk:
                h = hcm.joaat(b["name"])
                self.t[(h, rot)] = [rquat(rng) for _ in range(frames)]
                self.t[(h, tr)] = [(float(f), 2.0, -1.0) if b["parent"] is None else tuple(b["translation"])
                                   for f in range(frames)]

        def tracks(self):
            return self.t

    pa, pb = FakePose(SK["male"], 13, 1), FakePose(SK["female"], 13, 2)
    an = hcm_from_pose.from_poses(pa, pb, strokes=3, meta={"label": "fake"})
    check(an.frames == 13 and len(an.actors[0].bones) == 4 and an.actors[1].pos[5] == (5.0, 2.0, -1.0),
          "the converter keeps the frames, bones and the root's place")
    check([m.frame for m in an.markers if m.kind == "beat"] == [0, 4, 8], "the converter's beats are evenly spaced")
    p = os.path.join(tmp, "f.hcm")
    hcm.write(p, an)
    back = hcm.read(p)
    worst = max(hcm.quat_error(x, y) for ca, cb in zip(an.actors, back.actors) for fx, fy in zip(ca.rot, cb.rot)
                for x, y in zip(fx, fy))
    check(worst <= hcm.QUANT_ERROR and back.meta["label"] == "fake", "a made-up pair writes and reads back")
    bad = FakePose(SK["male"][1:], 3, 4)
    raises(lambda: hcm_from_pose.actor_from_pose(bad, "x"), "SKEL_ROOT", "a skeleton without the root first")


def test_real_scene(tmp):
    if not (os.path.isfile(os.path.join(DATA, "vi_skeleton_male.json")) and
            os.path.isfile(os.path.join(DATA, "vi_skeleton_female.json"))):
        print("not tried  one real scene: data/ has no skeletons (run setup.py's data step)")
        return
    p = os.path.join(tmp, "real.hcm")
    an = hcm_from_pose.export_scene("missionary", os.path.join(DATA, "vi_skeleton_male.json"),
                                    os.path.join(DATA, "vi_skeleton_female.json"), p)
    back = hcm.read(p)
    check(back.frames == an.frames == 128 and back.loop and len(back.actors[0].bones) == 560 and
          len(back.actors[1].bones) == 596, "missionary exports: 128 frames, 560 and 596 bones")
    worst = max(hcm.quat_error(x, y) for ca, cb in zip(an.actors, back.actors) for fx, fy in zip(ca.rot, cb.rot)
                for x, y in zip(fx, fy))
    check(worst <= hcm.QUANT_ERROR, "missionary: read back within %g (worst %.2e)" % (hcm.QUANT_ERROR, worst))
    check(sum(m.kind == "beat" for m in back.markers) == 6, "missionary: six beats")
    # the sample .hcs against the real skeletons too
    real = hcs.compile_file(SAMPLE, data_dir=DATA)
    check(real.frames == 128, "the sample compiles against the real skeletons")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        for fn in (lambda: test_roundtrip(tmp), test_packing, lambda: test_errors(tmp), test_hcs, test_hcs_errors,
                   lambda: test_converter(tmp), lambda: test_real_scene(tmp)):
            fn()
    if fails:
        print("hcm test: %d FAILED" % len(fails))
        return 1
    print("hcm test: passed (rotations within %g, positions exact)" % hcm.QUANT_ERROR)
    return 0


if __name__ == "__main__":
    sys.exit(main())
