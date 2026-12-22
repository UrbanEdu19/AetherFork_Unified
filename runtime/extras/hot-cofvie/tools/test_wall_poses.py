"""The wall positions of the pose builder (tools/poses/wall*.py) and their wall check, without the game.

  python -I tools/test_wall_poses.py

Needs setup's data/ (the VI skeletons); without it: not tried. With it: each of the three positions builds with its report
saying the wall check passed (nothing through the wall plane, what should touch it within 1 cm), and a position moved into
the wall (a parameter that sinks it) does not build: the check raises. Exit code 0 when all is as expected."""
# selftest: the wall positions and their wall check (tools/test_wall_poses.py)
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
DATA = os.path.join(os.path.dirname(HERE), "data")
POSITIONS = ("wallback", "wallface", "walllift")


def stand_matches():
    """The core's kStand (plugin/core_wall.inl) is the builder's WALL_STAND: the origin stands that far out from the wall."""
    import re
    from poses.common_wall import WALL_STAND
    with open(os.path.join(os.path.dirname(HERE), "plugin", "core_wall.inl"), encoding="utf-8") as f:
        m = re.search(r"kStand\s*=\s*([0-9.]+)f", f.read())
    return m is not None and abs(float(m.group(1)) - WALL_STAND) < 1e-9


def main():
    if not stand_matches():
        print("FAIL the core's kStand is not the builder's WALL_STAND (plugin/core_wall.inl, tools/poses/common_wall.py)")
        print("wall poses test: FAILED (1)")
        return 1
    vm, vf = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
    if not (os.path.isfile(vm) and os.path.isfile(vf)):
        print("wall poses test: not tried (setup's data step has not made the skeletons)")
        return 0
    import pose_builder
    fails = 0

    def expect(name, ok, detail=""):
        nonlocal fails
        print("%s %s%s" % ("ok  " if ok else "FAIL", name, "" if ok else ": " + detail))
        fails += 0 if ok else 1
    for name in POSITIONS:
        lines = []
        try:
            pose_builder.pair_poses(name, vm, vf, log=lines.append)
            said = "\n".join(lines)
            expect("%s builds with the wall check passed" % name, "wall: nothing through the wall" in said and "wall touch:" in said,
                   "the report has no wall check lines")
        except ValueError as e:
            expect("%s builds" % name, False, str(e))
    # a position pushed into the wall: her bottom `touch` 3 cm inside it (the calibration puts it there), the hands too
    for spec in ("wallback,touch=-0.03", "wallface,ey=-0.03", "walllift,touch=-0.03"):
        try:
            pose_builder.pair_poses(spec, vm, vf, log=lambda _l: None)
            expect("%s is refused by the wall check" % spec, False, "it built")
        except ValueError as e:
            expect("%s is refused by the wall check" % spec, "breaks the wall check" in str(e), str(e))
    # a position pulled off the wall: what should touch it does not
    try:
        pose_builder.pair_poses("wallback,touch=0.05", vm, vf, log=lambda _l: None)
        expect("wallback 5 cm off the wall is refused", False, "it built")
    except ValueError as e:
        expect("wallback 5 cm off the wall is refused", "from the wall" in str(e), str(e))
    print("wall poses test: %s" % ("passed" if not fails else "FAILED (%d)" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
