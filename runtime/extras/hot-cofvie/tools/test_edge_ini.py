"""The edge scenes' lines in config/hotcoffee.ini against what setup builds (2026-12-15).

  python -I tools/test_edge_ini.py

An edge scene's `edge = <top> <y>` and each `variant = <top> <y> <patch name>` say where the furniture's front edge is
in the scene (y m in front of the origin) and how high its top is; the build knows (its log, data/logs/scene_<name>.log,
has `; edge = <top> <y> (`). The bed's lotus and blowjob said 0.50 for 0.55 m for three days while their builds said
0.62 (the edge moves with a seat's height): a seated man sat 12 cm too far onto the bed. This reads both and fails when
they differ by over 1 cm, or when a variant names a build setup does not make. Not tried without setup's data/logs."""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, ROOT)
import setup  # noqa: E402

LOGS = os.path.join(ROOT, "data", "logs")


def sections(path):
    """[(scene name, {key: [values]})] of hotcoffee.ini."""
    out = []
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line or line[0] in ";#":
            continue
        if line[0] == "[":
            out.append((line[1:line.index("]")], {}))
        elif "=" in line and out:
            k, _, v = line.partition("=")
            out[-1][1].setdefault(k.strip().lower(), []).append(v.strip())
    return out


def built_edge(name):
    """(top, y) a build's log says, or None."""
    path = os.path.join(LOGS, "scene_%s.log" % name)
    if not os.path.isfile(path):
        return None
    m = re.search(r"; edge = ([0-9.]+) ([0-9.]+) \(", open(path, encoding="utf-8", errors="replace").read())
    return (float(m.group(1)), float(m.group(2))) if m else None


def main():
    known = {s for s, _spec in setup.SCENES}
    problems, checked, missing = [], 0, 0
    for scene, keys in sections(os.path.join(ROOT, "config", "hotcoffee.ini")):
        if "edge" not in keys:
            continue
        own = keys["patch"][0].rsplit("_", 1)[0] if keys.get("patch") else None
        wants = [(own, keys["edge"][0])] + [(v.split()[2], " ".join(v.split()[:2])) for v in keys.get("variant", [])
                                           if len(v.split()) >= 3]
        for name, written in wants:
            if name not in known:
                problems.append("[%s]: %s is not a scene setup builds (setup.py SCENES)" % (scene, name))
                continue
            got = built_edge(name)
            if got is None:
                missing += 1
                continue
            checked += 1
            top, y = (float(x) for x in written.split()[:2])
            if abs(top - got[0]) > 0.011 or abs(y - got[1]) > 0.011:
                problems.append("[%s]: %s says edge %.2f %.2f, its build puts the furniture's edge at %.2f %.2f"
                                % (scene, name, top, y, got[0], got[1]))
    for p in problems:
        print("FAILED  " + p)
    if problems:
        return 1
    if not checked:
        print("not tried: no build logs in data/logs (setup.py writes them)")
        return 0
    print("edge ini test: passed (%d build(s) checked%s)" % (checked, ", %d without a log" % missing if missing else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
