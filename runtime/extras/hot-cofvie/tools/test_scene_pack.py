"""The scene packs' check (tools/scene_pack.py `check`), on packs written here, without the game.

  python -I tools/test_scene_pack.py

The example pack passes; a pack naming a position the mod's own scenes and the example pack do not use (the car
poses mocked up offline: carlap, caroral) is refused for that and only that (Order 19, 2026-12-14); one naming a used
position with its own parameters passes. Exit code 0 when all is as expected."""
# selftest: scene packs (tools/scene_pack.py)
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scene_pack as S  # noqa: E402

PACK = """[pack]
name = Test scenes
author = Hot CofVIe
license = GPL-3.0-or-later
about = A pack for the check's own test

[scene %s]
pose = %s
"""


def write(root, pid, label, pose):
    folder = os.path.join(root, pid)
    os.makedirs(folder)
    with open(os.path.join(folder, "pack.ini"), "w", encoding="utf-8") as f:
        f.write(PACK % (label, pose))
    with open(os.path.join(folder, "README.md"), "w", encoding="utf-8") as f:
        f.write("# Test scenes\n")
    return folder


def wall_installed(root, expect):
    """(1.3.4, the lead's V) The wall pack is built and installed with exactly its real files: its scenes finished as
    setup finishes them (the builds stood in by empty patch files and a log with the beats), installed by setup's own
    install_packs, counted by the release check's own count. Its `patch = needs/wall` lines are a need, not a file."""
    sys.path.insert(0, os.path.dirname(S.PACKS))   # the repository: setup.py
    import setup
    import release_check
    pid = "wall_positions"
    pack, _p = S.read(os.path.join(S.PACKS, pid))
    data = os.path.join(root, "data")
    out = os.path.join(data, "packs", pid)
    os.makedirs(out)
    jobs, files = [], []
    for n, sc in enumerate(pack["scenes"], 1):
        logfile = os.path.join(root, "pack_%s_%d.log" % (pid, n))
        with open(logfile, "w", encoding="utf-8") as f:
            f.write("beats = 0.50 1.00  (two, the stand-in)\n")
        for k in S.STAGE_PATCHES:
            name = "%s_%d_%s.viap" % (pid, n, k)
            open(os.path.join(out, name), "wb").close()
            files.append(name)
        jobs.append((n, sc, dict(sc["keys"])["pose"], logfile, []))
    try:
        said = S.finish({"id": pid, "out": out, "pack": pack, "jobs": jobs}, {n: 0 for n, *_r in jobs}, log=lambda *_a: None)
    except S.PackError as e:
        said = "LEFT OUT: %s" % e
    expect("the wall pack is finished (not left out)", said == "%s: %d scene(s)" % (pid, len(pack["scenes"])), said)
    saved = (setup.DATA, setup.say, setup.note)
    mod = os.path.join(root, "mod")
    try:
        setup.DATA, setup.say, setup.note = data, (lambda m="": None), (lambda dst: None)
        if os.path.isdir(out):
            setup.install_packs(mod)
    finally:
        setup.DATA, setup.say, setup.note = saved
    dest = os.path.join(mod, "packs", pid)
    got = sorted(os.listdir(dest)) if os.path.isdir(dest) else []
    expect("the wall pack is installed with exactly its real files", got == sorted(files + ["scenes.ini"]), ", ".join(got) or "nothing")
    text = open(os.path.join(dest, "scenes.ini"), encoding="utf-8").read() if "scenes.ini" in got else ""
    sections = text.split("\n[")[1:]
    gated = len(sections) == len(pack["scenes"]) and all(
        [l[len("patch = "):] for l in s.splitlines() if l.startswith("patch = ")][:1] == ["needs/wall"] for s in sections)
    real = [l[len("patch = "):] for l in text.splitlines() if l.startswith("patch = ") and not S.is_need(l[len("patch = "):])]
    expect("each wall scene names needs/wall first, then its own files (all installed)",
           gated and sorted(real) == sorted(files), "%d section(s); files named: %s" % (len(sections), ", ".join(real)))
    expect("the release check counts the wall scenes installed", release_check.installed_pack_scenes(mod) == len(pack["scenes"]),
           str(release_check.installed_pack_scenes(mod)))
    refused = []
    for bad in ("needs/fly", "needs/../x", "../x.viap", "needs/wall/x"):
        try:
            S.scene_lines("T", [bad], "0.5 1.0", [], stages=False)
        except S.PackError:
            refused.append(bad)
    expect("an unknown need or a path is still refused", len(refused) == 4, "refused: " + ", ".join(refused))


def main():
    fails = 0

    def expect(name, ok, detail=""):
        nonlocal fails
        print("%s %s%s" % ("ok  " if ok else "FAIL", name, "" if ok else ": " + detail))
        fails += 0 if ok else 1

    problems = S.check(os.path.join(S.PACKS, "example"))
    expect("the example pack passes", not problems, "; ".join(problems))
    allowed = S.allowed_positions()
    expect("the allowed positions are the mod's own and the example pack's",
           {"missionary", "doggy", "edgelotus", "edgeblowjob"} <= allowed and "carlap" not in allowed, ", ".join(sorted(allowed)))
    root = tempfile.mkdtemp(prefix="scene-pack-test-")
    try:
        for pid, pose in (("car_lap", "carlap"), ("car_oral", "caroral,lean=20")):
            problems = S.check(write(root, pid, "In the car", pose))
            position = pose.split(",")[0]
            refused = [p for p in problems if "not a position the mod's own scenes or its own packs use" in p]
            expect("a pack naming %s is refused for its position" % position, len(refused) == 1 and len(problems) == 1,
                   "; ".join(problems))
        problems = S.check(os.path.join(S.PACKS, "street_services"))
        expect("the street_services pack passes", not problems, "; ".join(problems))
        expect("its positions are open to packs", {"standinghand", "kneelingoral"} <= allowed, ", ".join(sorted(allowed)))
        for n, (value, good) in enumerate((("chain-mouth", True), ("chain-mouth mouth-opening", True), ("chain-hip", False))):   # (1.3.3)
            write(root, "ct_%d" % n, "Contact", "standinghand")
            ini = os.path.join(root, "ct_%d" % n, "pack.ini")
            with open(ini, "a", encoding="utf-8") as f:
                f.write("contact = %s\n" % value)
            problems = S.check(os.path.join(root, "ct_%d" % n))
            expect("contact = %s is %s" % (value, "accepted" if good else "refused"), (not problems) == good, "; ".join(problems))
        for value, good in (("oral", True), ("hand", True), ("sex", True), ("walk", False)):
            write(root, "svc_" + value, "Service", "standinghand")
            ini = os.path.join(root, "svc_" + value, "pack.ini")
            with open(ini, "a", encoding="utf-8") as f:
                f.write("service = %s\n" % value)
            problems = S.check(os.path.join(root, "svc_" + value))
            expect("service = %s is %s" % (value, "accepted" if good else "refused"), (not problems) == good, "; ".join(problems))
        for value, good in (("jason", True), ("lucia", True), ("both", True), ("him", False)):   # (1.3.3) whose voice plays
            write(root, "rcv_" + value, "Receiver", "standinghand")
            ini = os.path.join(root, "rcv_" + value, "pack.ini")
            with open(ini, "a", encoding="utf-8") as f:
                f.write("receiver = %s\n" % value)
            problems = S.check(os.path.join(root, "rcv_" + value))
            expect("receiver = %s is %s" % (value, "accepted" if good else "refused"), (not problems) == good, "; ".join(problems))
        for value, good in (("hand-on-chain", True), ("auto", True), ("off", True), ("hand", False)):   # (1.3.4) the fit
            write(root, "fit_" + value.replace("-", "_"), "Fit", "standinghand")
            ini = os.path.join(root, "fit_" + value.replace("-", "_"), "pack.ini")
            with open(ini, "a", encoding="utf-8") as f:
                f.write("fit = %s\n" % value)
            problems = S.check(os.path.join(root, "fit_" + value.replace("-", "_")))
            expect("fit = %s is %s" % (value, "accepted" if good else "refused"), (not problems) == good, "; ".join(problems))
        problems = S.check(os.path.join(S.PACKS, "wall_positions"))   # (1.3.4) the wall scenes
        expect("the wall_positions pack passes", not problems, "; ".join(problems))
        expect("its positions are open to packs", {"wallback", "wallface", "walllift"} <= allowed, ", ".join(sorted(allowed)))
        for value, good in (("on", True), ("off", True), ("yes", False), ("", False)):   # (1.3.4) wall = on | off
            write(root, "wl_" + (value or "none"), "Wall", "wallback")
            ini = os.path.join(root, "wl_" + (value or "none"), "pack.ini")
            with open(ini, "a", encoding="utf-8") as f:
                f.write("wall = %s\n" % value)
            problems = S.check(os.path.join(root, "wl_" + (value or "none")))
            expect("wall = %s is %s" % (value or "(empty)", "accepted" if good else "refused"), (not problems) == good, "; ".join(problems))
        problems = S.check(write(root, "wide", "Missionary, wider", "missionary,spread=0.55"))
        expect("a pack naming a used position with its own parameters passes", not problems, "; ".join(problems))
        wall_installed(root, expect)
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print("scene pack test: %s" % ("passed" if not fails else "FAILED (%d)" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
