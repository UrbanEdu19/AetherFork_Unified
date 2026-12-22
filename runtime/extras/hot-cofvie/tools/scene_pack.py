"""Scene packs: Hot coffee scenes contributed without touching the mod's own files (README.md, "Scene packs";
CONTRIBUTING.md, "Contributing a scene"). A pack is a folder of the repository's packs\\: packs/<id>/pack.ini (and a
README.md and a LICENSE file, nothing else). Setup builds every pack the way it builds the mod's own scenes and
installs it into <mod folder>\\packs\\<id>\\ (its patches and a scenes.ini, in hotcoffee.ini's format); the core lists
each pack under its name on the Hot coffee page.

Rebuilt from Encrypted's tools/enc_anim_hotc.py (pull request #8: one scene staged from a pose or two BVH files, with a
scene file for the core); its BVH import is the `bvh` command here.

  python -I tools/scene_pack.py new <id> "<name>"        a skeleton pack folder: packs/<id>/ with pack.ini, README.md
  python -I tools/scene_pack.py check <folder> [...]     the fields, the id, the poses and their parameters, the files
  python -I tools/scene_pack.py build <folder> [--jobs N] [--force]
                                                          into data/packs/<id>/ (what setup does), with each scene's
                                                          report (contacts, clipping, wrists) printed
  python -I tools/scene_pack.py bvh <id> "<label>" <his.bvh> <her.bvh> --runner <folder> [--name "<pack name>"]
        [--beats a|b-pelvis|b-head] [--hands partner|lean|knees] [--start S] [--bvh-ground ...] [--bvh-up ...]
        [--bvh-b-offset X Y Z] [--bvh-b-turn DEG] [--bvh-scale M] [--bvh-map FILE]
                                                          a local pack from your own motion capture, built straight
                                                          into the installed mod (<mod folder>\\packs\\<id>\\); the
                                                          same id again adds a scene to it. Never into the repository,
                                                          and the BVH files are only read.

pack.ini:
  [pack]
  name = <the sub-list's name on the Hot coffee page>       (up to 40 characters)
  author = <who made it>                                    (up to 60)
  license = <SPDX id>: GPL-3.0-or-later, or one that may go into it (LICENSES below; another than GPL-3.0-or-later
            needs its text in a LICENSE file beside pack.ini)
  about = <one line>                                        (up to 200)
  [scene <its name in the menu>]                            (up to 16 scenes; names up to 48, none a stock scene's)
  pose = <scene>[,key=value...]     a position of tools/pose_builder.py and its parameters (its docstring lists them;
                                    the build's own: mode, seconds, loop, scale_a, scale_b, are not set here)
  and, as in hotcoffee.ini: edge, undress, ik, shoulders, floor, mirror, aim, performer, shot (repeatable), and service =
  hand | oral | sex (what the scene is for, written into scenes.ini: the core reads it, 1.3.2: the street's paid services
  start a scene of the service the player paid for; none: the street offers it for nothing), and receiver = jason |
  lucia | both (1.3.3: whose voice plays; none: from aim, head or hand: jason, else both), fit = hand-on-chain | auto |
  off (1.3.4: what the option "Fit to partner" fits; auto is EXPERIMENTAL; none: nothing), and wall = on | off (1.3.4: the
  scene stands against a wall: at its start the core finds one near the player and puts the scene's origin 0.455 m
  out from it, the pose's wall the plane y = -0.45 of its frame; with none within two steps the scene is refused. Its
  scenes.ini lines carry `patch = needs/wall` first: a core that knows wall scenes takes it as a requirement and skips
  it, a core before 1.3.4 leaves the scene out (a pack's patch must be a plain file name), never plays it where the
  player stands). Left out, a scene takes
  the stock scene's of its position (config/hotcoffee.ini: its shots, shoulders, floor, mirror), ik = off as every
  built scene; edge comes from the build (an edge position says where the furniture's edge is), and an edge written
  here must match it.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PACKS = os.path.join(ROOT, "packs")
DATA = os.path.join(ROOT, "data")
sys.path.insert(0, HERE)

ID = re.compile(r"[a-z0-9_]{1,32}")
# The repository's own license and those that may be combined into it (a pack under one of the others brings its
# text as a LICENSE file)
LICENSES = ("GPL-3.0-or-later", "GPL-3.0-only", "LGPL-3.0-or-later", "Apache-2.0", "MIT", "BSD-2-Clause", "BSD-3-Clause",
            "ISC", "Zlib", "CC0-1.0", "Unlicense", "CC-BY-4.0")
FIELDS = {"name": 40, "author": 60, "license": 40, "about": 200}
SCENE_KEYS = ("pose", "edge", "undress", "ik", "shoulders", "floor", "mirror", "aim", "performer", "service", "receiver",
              "fit", "contact", "wall", "shot")
CONTACTS = ("chain-opening", "chain-mouth", "chain-hand", "mouth-opening")   # contact = (1.3.3): one or more, in turn
AIMS = ("nearest", "pelvis", "head", "hand")   # aim = what Aim points his genitals at (hotcoffee.ini's)
SWITCHES = {"undress": ("yes", "no"), "ik": ("on", "off"), "shoulders": ("on", "off"), "floor": ("on", "off"),
            "mirror": ("yes", "no"), "performer": ("jason", "lucia", "both"), "service": ("hand", "oral", "sex"),
            "receiver": ("jason", "lucia", "both"), "fit": ("hand-on-chain", "auto", "off"), "wall": ("on", "off")}
BUILD_OWN = ("mode", "seconds", "loop", "scale_a", "scale_b")   # the build sets these: never a pack
MAX_SCENES, MAX_LABEL, MAX_FILE = 16, 48, 64 * 1024
FILES = re.compile(r"^(pack\.ini|README\.md|LICENSE(\.md|\.txt)?)$")
SHOT_WORDS = {"mid", "faces", "her", "him", "contact", "push", "pull", "orbit+", "orbit-", "rise", "still", "sig"}

# The scenes' template (setup.py's TEMPLATE_DICT): the loop the patches fill, the stage clips (pose_builder.STAGES)
TEMPLATE_DICT = "scripted@safehouse@partner_interactions@ch1@bed@jason"
TEMPLATE = os.path.join(DATA, "templates", TEMPLATE_DICT.replace("@", "_") + ".bin")
CLIPS = ("b_makeout_loop_jason", "b_makeout_loop_lucia")
LOOP_SECONDS = 4.2333
PLAY = "ch1 · bed · jason · b makeout loop"
STAGE_PATCHES = ("a", "b", "ea", "eb", "xa", "xb")
BUILDER = ("pose_builder.py", "gtav_pair.py", "vi_anim.py", "anim_patch.py", "scene_pack.py")


class PackError(Exception):
    pass


# ---- reading
def read(folder):
    """pack.ini of `folder` -> {"id", "folder", "fields": {...}, "scenes": [{"label", "keys": [(key, value)]}]} and
    the problems found while reading (a list of strings)."""
    pid = os.path.basename(os.path.normpath(folder))
    pack = {"id": pid, "folder": folder, "fields": {}, "scenes": []}
    problems = []
    path = os.path.join(folder, "pack.ini")
    if not os.path.isfile(path):
        return pack, ["no pack.ini"]
    section = None
    with open(path, encoding="utf-8-sig", errors="strict") as f:
        try:
            lines = f.read().splitlines()
        except UnicodeDecodeError:
            return pack, ["pack.ini is not UTF-8 text"]
    for n, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line or line[0] in ";#":
            continue
        if line.startswith("["):
            if not line.endswith("]"):
                problems.append("pack.ini:%d: a section line ends with ]" % n)
                continue
            head = line[1:-1].strip()
            if head == "pack":
                if section == "pack" or pack["fields"] or pack["scenes"]:
                    problems.append("pack.ini:%d: [pack] once, before the scenes" % n)
                section = "pack"
            elif head.startswith("scene "):
                section = "scene"
                pack["scenes"].append({"label": head[6:].strip(), "keys": [], "line": n})
            else:
                problems.append("pack.ini:%d: [%s]: the sections are [pack] and [scene <name>]" % (n, head))
                section = None
            continue
        if "=" not in line:
            problems.append("pack.ini:%d: not key = value: %s" % (n, line[:60]))
            continue
        k, v = (x.strip() for x in line.split("=", 1))
        k = k.lower()
        if section == "pack":
            if k not in FIELDS:
                problems.append("pack.ini:%d: [pack] has %s only, not %s" % (n, ", ".join(FIELDS), k))
            elif k in pack["fields"]:
                problems.append("pack.ini:%d: %s twice" % (n, k))
            else:
                pack["fields"][k] = v
        elif section == "scene":
            pack["scenes"][-1]["keys"].append((k, v))
        else:
            problems.append("pack.ini:%d: %s outside [pack] or a [scene ...]" % (n, k))
    return pack, problems


def stock_names():
    """The mod's own scene names (config/hotcoffee.ini), lower case."""
    path = os.path.join(ROOT, "config", "hotcoffee.ini")
    if not os.path.isfile(path):
        return set()
    return {m.group(1).strip().lower() for m in re.finditer(r"(?m)^\[([^\]]+)\]", open(path, encoding="utf-8").read())}


def stock_by_position():
    """{position: {"shot": [...], "shoulders", "floor", "mirror"}}: the mod's first scene of each position
    (setup.py SCENES, config/hotcoffee.ini), its plain variant where there is one; what a pack scene of that position
    takes when it leaves them out."""
    specs = dict(re.findall(r'(?m)^\s+\("(\w+)", "([^"]+)"\)', open(os.path.join(ROOT, "setup.py"), encoding="utf-8").read()))
    text = open(os.path.join(ROOT, "config", "hotcoffee.ini"), encoding="utf-8").read()
    out = {}
    for block in re.split(r"(?m)^(?=\[)", text):
        m = re.match(r"\[([^\]]+)\]", block)
        p = re.search(r"(?m)^patch\s*=\s*(\w+?)_a\.viap", block)
        if not m or not p or p.group(1) not in specs:
            continue
        spec = specs[p.group(1)]
        pos = spec.split(",")[0]
        keys = {"shot": re.findall(r"(?m)^shot\s*=\s*(.+?)\s*$", block)}
        for k in ("shoulders", "floor", "mirror", "performer"):
            v = re.search(r"(?m)^%s\s*=\s*(\S+)" % k, block)
            if v:
                keys[k] = v.group(1)
        if pos not in out or ("," not in spec and out[pos]["_spec"].count(",")):
            keys["_spec"] = spec
            out[pos] = keys
    return out


# The mod's own packs (in this repository, made with the mod): the positions they name are open to every pack
# (Order 50, 2026-12-15: more_positions brings the standing carry and side by side, face to face)
OWN_PACKS = ("example", "more_positions", "street_services", "wall_positions")


def allowed_positions():
    """The positions (pose classes) a pack may name (the lead, Order 19, 2026-12-14): those the mod's own scenes use
    (setup.py SCENES) and those of the mod's own packs (OWN_PACKS). Until a new position (the car ones, mocked up
    offline) is made real in the game, a pack cannot name it: pose_builder may know it, but nothing has checked it in
    the game."""
    text = open(os.path.join(ROOT, "setup.py"), encoding="utf-8").read()
    out = {spec.split(",")[0].strip().lower() for _n, spec in re.findall(r'(?m)^\s+\("(\w+)", "([^"]+)"\)', text)}
    for own in OWN_PACKS:
        ini = os.path.join(PACKS, own, "pack.ini")
        if os.path.isfile(ini):
            for m in re.finditer(r"(?m)^\s*pose\s*=\s*([^,\s]+)", open(ini, encoding="utf-8").read()):
                out.add(m.group(1).strip().lower())
    return out


def pose_problem(spec):
    """Why a pose spec does not parse ("" when it does): its position (one the mod's own scenes or its own packs use)
    and parameters, as pose_builder takes them."""
    import pose_builder
    body = spec[5:] if spec.startswith("pose:") else spec
    position = body.split(",")[0].strip().lower()
    if position not in allowed_positions():
        return ("%s: not a position the mod's own scenes or its own packs use (a new position, the car ones too, is "
                "open to packs once it is made real in the game)" % position)
    params = [kv.split("=", 1)[0].strip() for kv in body.split(",")[1:]]
    own = [k for k in params if k in BUILD_OWN]
    if own:
        return "%s: set by the build, not by a pack" % ", ".join(own)
    if len(params) != len(set(params)):
        return "a parameter twice"
    try:
        pose_builder.parse(body)
    except (ValueError, TypeError) as e:
        return str(e)
    return ""


def shot_problem(v):
    w = v.split()
    try:
        nums = [float(x) for x in w[:4]]
    except ValueError:
        return "<angle> <pitch> <distance> <fov> come first"
    if len(nums) < 4:
        return "<angle> <pitch> <distance> <fov> come first"
    if not 0.2 <= nums[2] <= 6.0 or not 20.0 <= nums[3] <= 100.0:
        return "distance 0.2 to 6 m, fov 20 to 100"
    for t in w[4:]:
        if t in SHOT_WORDS:
            continue
        try:
            if 2.0 <= float(t) <= 15.0:
                continue
        except ValueError:
            pass
        return "%s: a look (mid, faces, her, him, contact), a move (push, pull, orbit+, orbit-, rise, still), sig, or 2-15 seconds" % t
    return ""


def check(folder):
    """The problems of one pack folder (an empty list: it is good)."""
    pack, problems = read(folder)
    pid = pack["id"]
    if not ID.fullmatch(pid):
        problems.append("the folder's name is the pack's id: [a-z0-9_], up to 32 characters (not %s)" % pid)
    names = sorted(os.listdir(folder)) if os.path.isdir(folder) else []
    for n in names:
        p = os.path.join(folder, n)
        if os.path.isdir(p) or not FILES.match(n):
            problems.append("%s: a pack holds pack.ini, README.md and a LICENSE file only (no patches, BVH or pictures)" % n)
        elif os.path.getsize(p) > MAX_FILE:
            problems.append("%s: %d KB, over the %d KB a pack's file may have" % (n, os.path.getsize(p) // 1024, MAX_FILE // 1024))
    for k, most in FIELDS.items():
        v = pack["fields"].get(k, "")
        if not v:
            problems.append("[pack] %s = is missing" % k)
        elif len(v) > most or any(c in v for c in "[]") or not v.isprintable():
            problems.append("[pack] %s: one printable line without [ ], up to %d characters" % (k, most))
    lic = pack["fields"].get("license", "")
    if lic and lic not in LICENSES:
        problems.append("[pack] license = %s: GPL-3.0-or-later or one that may go into it (%s)" % (lic, ", ".join(LICENSES[1:])))
    elif lic and lic != "GPL-3.0-or-later" and not any(n.startswith("LICENSE") for n in names):
        problems.append("[pack] license = %s: its text goes in a LICENSE file beside pack.ini" % lic)
    if not pack["scenes"]:
        problems.append("no [scene <name>] in pack.ini")
    if len(pack["scenes"]) > MAX_SCENES:
        problems.append("%d scenes: up to %d in a pack" % (len(pack["scenes"]), MAX_SCENES))
    stock, seen = stock_names(), set()
    for sc in pack["scenes"]:
        label, where = sc["label"], "[scene %s]" % sc["label"]
        if not label or len(label) > MAX_LABEL or any(c in label for c in "[]") or not label.isprintable():
            problems.append("%s: a name of 1 to %d printable characters without [ ]" % (where, MAX_LABEL))
        if label.lower() in seen:
            problems.append("%s: two scenes of that name" % where)
        if label.lower() in stock:
            problems.append("%s: the name of one of the mod's own scenes: choose another" % where)
        seen.add(label.lower())
        counts = {}
        for k, v in sc["keys"]:
            counts[k] = counts.get(k, 0) + 1
            if k == "patch":
                problems.append("%s: patch = %s: a pack names no patches (setup builds them from the pose, each a plain "
                                "file name of the pack's folder)" % (where, v))
            elif k not in SCENE_KEYS:
                problems.append("%s: %s: a scene has %s" % (where, k, ", ".join(SCENE_KEYS)))
            elif k == "pose":
                why = pose_problem(v)
                if why:
                    problems.append("%s: pose = %s: %s" % (where, v, why))
            elif k == "edge":
                try:
                    top, y = (float(x) for x in v.split())
                    if not (0.1 < top < 1.5 and 0.0 < y < 3.0):
                        raise ValueError
                except ValueError:
                    problems.append("%s: edge = <top> <y>, metres (0.1-1.5, 0-3)" % where)
            elif k == "shot":
                why = shot_problem(v)
                if why:
                    problems.append("%s: shot = %s: %s" % (where, v, why))
            elif k == "aim":
                if v.lower() not in AIMS:
                    problems.append("%s: aim = %s" % (where, " | ".join(AIMS)))
            elif k == "contact":
                if not v.split() or any(w.lower() not in CONTACTS for w in v.split()):
                    problems.append("%s: contact = %s (one or more)" % (where, " | ".join(CONTACTS)))
            elif v.lower() not in SWITCHES[k]:
                problems.append("%s: %s = %s" % (where, k, " or ".join(SWITCHES[k])))
        if counts.get("pose", 0) != 1:
            problems.append("%s: one pose = line" % where)
        problems += ["%s: %s twice" % (where, k) for k, c in counts.items() if c > 1 and k != "shot"]
    return problems


def repo_packs():
    """The repository's pack folders, in name order."""
    if not os.path.isdir(PACKS):
        return []
    return [os.path.join(PACKS, n) for n in sorted(os.listdir(PACKS)) if os.path.isdir(os.path.join(PACKS, n))]


# ---- building
def report_of(log):
    """The pose's report from a scene build's log: the first pose's lines (its contacts, the surface, the touch, the
    wrists, the clipping) up to the retarget's."""
    out, on = [], False
    for line in log.splitlines():
        if not on and line.startswith("pose:"):
            on = True
        elif on and line.startswith(("retarget only", "built scene")):
            break
        if on:
            out.append(line)
    return out


# (1.3.4) A pack scene's needs, written as its first patch lines (`patch = needs/<word>`): the core that knows the word
# takes the line as a requirement it meets; a core before it leaves the scene out (a pack's patch must be a plain file
# name). A need is no file: nothing is built, shipped or installed for it (the lead's V: setup's own plain-name check
# took needs/wall for a file and left the whole wall pack out).
NEEDS = ("wall",)


def is_need(patch):
    """True for a `needs/<word>` patch line of a need the core knows (NEEDS)."""
    return patch.startswith("needs/") and patch[len("needs/"):] in NEEDS


def scene_lines(label, patches, beats, keys, stages=True):
    """One scene of a scenes.ini, in hotcoffee.ini's format. Its patches are plain file names of the pack's folder (the
    core leaves out a pack scene with any other), or a need (is_need: needs/wall)."""
    import pose_builder
    bad = [p for p in patches if not is_need(p) and (not re.fullmatch(r"[A-Za-z0-9_.-]+", p) or ".." in p)]
    if bad:
        raise PackError("not plain file names: %s" % ", ".join(bad))
    lines = ["[%s]" % label] + ["patch = %s" % p for p in patches]
    if stages:
        for mode in ("enter", "ending", "exit"):
            clip, secs = pose_builder.STAGES[mode]
            lines.append("%s = %s %s_jason %s_lucia %s" % (mode, TEMPLATE_DICT, clip, clip, secs))
    lines += ["play = " + PLAY] + ["%s = %s %s %s" % (who, TEMPLATE_DICT, clip, LOOP_SECONDS)
                                  for who, clip in zip(("jason", "lucia"), CLIPS)]
    lines += ["seconds = %s" % LOOP_SECONDS, "beats = " + beats]
    lines += ["%s = %s" % kv for kv in keys]
    return lines


def write_scenes_ini(path, pack_fields, made, scenes):
    """scenes.ini: the pack's own lines, then its scenes (lists of lines)."""
    head = ["; Hot CofVIe scene pack, made by setup (tools/scene_pack.py build). Change the pack's pack.ini and build it "
            "again, not this file." if made == "setup" else "; Hot CofVIe scene pack, made by tools/scene_pack.py bvh from "
            "your own motion capture (a local pack: setup leaves it alone)."]
    head += ["%s = %s" % (k, pack_fields[k]) for k in ("name", "author") if pack_fields.get(k)] + ["made = " + made, ""]
    with open(path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(head + [l for sc in scenes for l in sc + [""]]))


def need_data(data):
    vm, vf = os.path.join(data, "vi_skeleton_male.json"), os.path.join(data, "vi_skeleton_female.json")
    template = os.path.join(data, "templates", os.path.basename(TEMPLATE))
    missing = [p for p in (vm, vf, template) if not os.path.isfile(p)]
    if missing:
        raise PackError("%s missing: run setup first (it makes them from your game)" % ", ".join(missing))
    return vm, vf, template


def fresh(out, folder):
    """True when the built pack in `out` is newer than its pack.ini and the tools that build it."""
    ini = os.path.join(out, "scenes.ini")
    if not os.path.isfile(ini):
        return False
    t = os.path.getmtime(ini)
    inputs = [os.path.join(folder, "pack.ini"), os.path.join(ROOT, "config", "hotcoffee.ini"), TEMPLATE]
    inputs += [os.path.join(HERE, n) for n in BUILDER]
    poses = os.path.join(HERE, "poses")   # the positions, one file each
    inputs += [os.path.join(poses, n) for n in sorted(os.listdir(poses)) if n.endswith(".py")]
    return all(os.path.getmtime(i) <= t for i in inputs if os.path.exists(i))


def plan(folder, data=DATA, out=None, force=False):
    """A pack's build, planned: a dict with its "id", "out", "pack" and "jobs" ([(n, scene, spec, logfile, args)]: one
    gtav_pair.py run a scene, its arguments after the interpreter), or "built" (a message) when it is built already.
    Raises PackError when the pack does not pass its check. The output folder is emptied (made again) here."""
    problems = check(folder)
    pack, _p = read(folder)
    pid = pack["id"]
    if problems:
        raise PackError("%s: %s" % (pid, "; ".join(problems)))
    out = out or os.path.join(data, "packs", pid)
    if not force and fresh(out, folder):
        return {"id": pid, "built": "%s: %d scene(s), built already" % (pid, len(pack["scenes"]))}
    vm, vf, template = need_data(data)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    logs = os.path.join(data, "logs")
    os.makedirs(logs, exist_ok=True)
    gtav_pair = os.path.join(HERE, "gtav_pair.py")
    jobs = []
    for n, sc in enumerate(pack["scenes"], 1):
        spec = dict(sc["keys"])["pose"]
        spec = spec[5:] if spec.startswith("pose:") else spec
        prefix = os.path.join(out, "%s_%d" % (pid, n))
        logfile = os.path.join(logs, "pack_%s_%d.log" % (pid, n))
        # the beats: her pelvis's down-strokes; a hand scene's (aim = hand) from her hand along his shaft (b-pelvis read
        # noise there, 14 a loop, and Auto play finished it in seconds)
        beats = "b-hand" if dict(sc["keys"]).get("aim") == "hand" else "b-pelvis"
        args = [gtav_pair, template, "-", prefix, "--a", CLIPS[0], "pose:" + spec, "-", vm, "--b", CLIPS[1], "pose:" + spec,
                "-", vf, "--beats", beats, "--check", "--stages"]
        jobs.append((n, sc, spec, logfile, args))
    return {"id": pid, "out": out, "pack": pack, "jobs": jobs}


def finish(planned, codes, log=print):
    """A planned pack once its scenes have run (`codes`: {n: exit code}, their output in their log files): its
    scenes.ini. Returns "<id>: n scene(s)"; raises PackError when one of its scenes did not build (the folder is then
    left empty, so nothing half-built is installed)."""
    if "built" in planned:
        return planned["built"]
    pid, out, pack = planned["id"], planned["out"], planned["pack"]
    stock = stock_by_position()
    scenes, failed = [], []
    for n, sc, spec, logfile, _args in planned["jobs"]:
        code = codes.get(n)
        text = open(logfile, encoding="utf-8", errors="replace").read() if os.path.isfile(logfile) else ""
        patches = ["%s_%d_%s.viap" % (pid, n, k) for k in STAGE_PATCHES]
        beats = re.search(r"(?m)^beats = ([0-9. ]+?)\s{2,}\(", text)
        if code or not beats or not all(os.path.isfile(os.path.join(out, p)) for p in patches):
            tail = [l for l in text.splitlines() if l.strip()][-3:]
            failed.append("[scene %s] did not build (exit %s): %s (%s)" % (sc["label"], code, " / ".join(tail)[:300], logfile))
            continue
        keys = dict((k, v.lower()) for k, v in sc["keys"] if k not in ("pose", "shot", "edge"))
        shots = [v for k, v in sc["keys"] if k == "shot"]
        built_edge = re.search(r"; edge = ([0-9.]+) ([0-9.]+) \(", text)
        written = dict(sc["keys"]).get("edge")
        if written and (not built_edge or any(abs(float(a) - float(b)) > 0.011 for a, b in
                                              zip(written.split(), built_edge.groups()))):
            failed.append("[scene %s] edge = %s, but the build puts the furniture's edge at %s: leave edge out (the "
                          "build's is used) or write that" % (sc["label"], written,
                                                              " ".join(built_edge.groups()) if built_edge else "none (not an edge position)"))
            continue
        base = stock.get(spec.split(",")[0], {})
        if not shots:
            shots = base.get("shot", [])
        for k in ("shoulders", "floor", "mirror", "performer"):
            if k not in keys and k in base:
                keys[k] = base[k]
        keys.setdefault("ik", "off")
        order = [(k, keys[k]) for k in ("performer", "undress", "ik", "shoulders", "floor", "mirror", "aim", "service", "receiver",
                                        "fit", "contact", "wall") if k in keys]
        if built_edge:
            order.insert(0, ("edge", " ".join(built_edge.groups())))
        if keys.get("wall", "").lower() == "on":   # (1.3.4) the gate an older core honours (it leaves the scene out)
            patches = ["needs/wall"] + list(patches)
        scenes.append(scene_lines(sc["label"], patches, beats.group(1).strip(), order + [("shot", s) for s in shots]))
        log("  %s [%s] pose:%s" % (pid, sc["label"], spec))
        for line in report_of(text)[1:]:
            log("    " + line)
    if failed:
        shutil.rmtree(out, ignore_errors=True)
        raise PackError("%s: %s" % (pid, "; ".join(failed)))
    write_scenes_ini(os.path.join(out, "scenes.ini"), pack["fields"], "setup", scenes)
    return "%s: %d scene(s)" % (pid, len(scenes))


def build(folder, data=DATA, out=None, jobs=4, force=False, log=print):
    """Builds a pack into `out` (data/packs/<id>/): six patches a scene (<id>_<n>_a.viap ... _xb.viap) and its
    scenes.ini. Returns "<id>: n scene(s)"; raises PackError with the reason when the pack or one of its scenes does
    not build (the folder is then left empty, so nothing half-built is installed). Setup runs plan() and finish()
    itself, the scenes in its one pool with the mod's own (2026-12-15)."""
    planned = plan(folder, data, out, force)
    if "built" in planned:
        return planned["built"]
    running = []
    for n, _sc, _spec, logfile, args in planned["jobs"]:
        fh = open(logfile, "w", encoding="utf-8")
        running.append((n, fh, subprocess.Popen([sys.executable, "-I"] + args, cwd=ROOT, stdout=fh, stderr=subprocess.STDOUT)))
        while len([r for r in running if r[2].poll() is None]) >= max(1, jobs):
            time.sleep(0.2)
    codes = {}
    for n, fh, proc in running:
        proc.wait()
        fh.close()
        codes[n] = proc.returncode
    return finish(planned, codes, log)


# ---- the commands
def cmd_new(a):
    if not ID.fullmatch(a.id):
        raise PackError("the id is [a-z0-9_], up to 32 characters")
    folder = os.path.join(PACKS, a.id)
    if os.path.exists(folder):
        raise PackError("%s is there already" % folder)
    name = a.name.strip()
    if not name or len(name) > FIELDS["name"] or any(c in name for c in "[]"):
        raise PackError("the name: one line without [ ], up to %d characters" % FIELDS["name"])
    os.makedirs(folder)
    with open(os.path.join(folder, "pack.ini"), "w", encoding="utf-8", newline="\n") as f:
        f.write("""; A Hot CofVIe scene pack (tools/scene_pack.py; CONTRIBUTING.md, "Contributing a scene").
[pack]
name = %s
author = your name
license = GPL-3.0-or-later
about = one line about the scenes

; One section per scene, its name as the menu shows it. pose: a position of tools/pose_builder.py and its parameters
; (pose_builder.py's docstring lists them). Optional, as in config/hotcoffee.ini: undress, ik, shoulders, floor, mirror,
; aim, shot (repeatable); left out, the stock scene of the same position lends its own. edge comes from the build.
[scene Cowgirl, upright and slow]
pose = cowgirl,lean=25,strokes=4
""" % name)
    with open(os.path.join(folder, "README.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# %s\n\nWhat the scenes are, and who made them.\n" % name)
    print("made %s: edit pack.ini, then: python -I tools/scene_pack.py check %s" % (folder, folder))


def cmd_check(a):
    bad = 0
    for folder in a.folders:
        problems = check(folder)
        pack, _p = read(folder)
        if problems:
            bad += 1
            print("%s: %d problem(s)" % (folder, len(problems)))
            for p in problems:
                print("  " + p)
        else:
            print("%s: good (%d scene(s))" % (pack["id"], len(pack["scenes"])))
    return 1 if bad else 0


def cmd_build(a):
    print(build(a.folder, jobs=a.jobs, force=a.force))
    return 0


def cmd_bvh(a):
    sys.path.insert(0, ROOT)
    import setup   # the runner's VISE plugins folder, as setup finds it
    if not ID.fullmatch(a.id):
        raise PackError("the id is [a-z0-9_], up to 32 characters")
    if os.path.isdir(os.path.join(PACKS, a.id)):
        raise PackError("packs/%s is one of the repository's packs: choose another id for your own" % a.id)
    label = a.label.strip()
    if not label or len(label) > MAX_LABEL or any(c in label for c in "[]") or not label.isprintable():
        raise PackError("the label: 1 to %d printable characters without [ ]" % MAX_LABEL)
    for b in (a.his, a.her):
        if not b.lower().endswith(".bvh") or not os.path.isfile(b):
            raise PackError("%s: not a .bvh file" % b)
    runner = setup.runner_in(a.runner)
    plugins = setup.vise_plugins(runner) if runner else None
    mod = os.path.join(plugins, "hotcofvie") if plugins else None
    if not mod or not os.path.isfile(os.path.join(mod, "hotcofvie_core.dll")):
        raise PackError("no installed Hot CofVIe beside %s: run setup first" % a.runner)
    dest = os.path.normpath(os.path.join(mod, "packs", a.id))
    try:
        inside = os.path.normcase(os.path.commonpath([os.path.abspath(dest), ROOT])) == os.path.normcase(ROOT)
    except ValueError:   # another drive
        inside = False
    if inside:
        raise PackError("%s is inside the repository: a BVH pack is never built there" % dest)
    ini = os.path.join(dest, "scenes.ini")
    old = open(ini, encoding="utf-8").read() if os.path.isfile(ini) else ""
    if old and not re.search(r"(?m)^made = bvh\s*$", old):
        raise PackError("%s is a pack setup installs: choose another id" % dest)
    vm, vf, template = need_data(DATA)
    n = len(re.findall(r"(?m)^\[", old)) + 1
    if n > MAX_SCENES:
        raise PackError("%s has %d scenes: up to %d in a pack" % (a.id, n - 1, MAX_SCENES))
    with tempfile.TemporaryDirectory(prefix="scene_pack-") as tmp:
        prefix = os.path.join(tmp, "%s_%d" % (a.id, n))
        args = [os.path.join(HERE, "gtav_pair.py"), template, "-", prefix, "--a", CLIPS[0], a.his, "-", vm,
                "--b", CLIPS[1], a.her, "-", vf, "--beats", a.beats, "--hands", a.hands, "--check"]
        for opt in ("start", "bvh_ground", "bvh_up", "bvh_scale", "bvh_map", "bvh_b_turn"):
            if getattr(a, opt) is not None:
                args += ["--" + opt.replace("_", "-"), str(getattr(a, opt))]
        if a.bvh_b_offset:
            args += ["--bvh-b-offset"] + [str(x) for x in a.bvh_b_offset]
        r = subprocess.run([sys.executable, "-I"] + args, cwd=ROOT, capture_output=True, text=True)
        print(r.stdout, end="")
        beats = re.search(r"(?m)^beats = ([0-9. ]+?)\s{2,}\(", r.stdout)
        patches = ["%s_%d_%s.viap" % (a.id, n, k) for k in ("a", "b")]
        if r.returncode or not beats or not all(os.path.isfile(os.path.join(tmp, p)) for p in patches):
            raise PackError("the scene did not build (exit %d): %s" % (r.returncode, (r.stderr or r.stdout).strip()[-400:]))
        if not beats.group(1).strip():
            raise PackError("no beats found: the importer found no thrust to time in the motion (--beats %s); try "
                            "--beats b-pelvis or b-head. Nothing was installed" % a.beats)
        os.makedirs(dest, exist_ok=True)
        for p in patches:
            shutil.copy2(os.path.join(tmp, p), os.path.join(dest, p))
    scene = scene_lines(label, patches, beats.group(1).strip(), [("ik", "off")], stages=False)
    if old:
        with open(ini, "a", encoding="utf-8", newline="\r\n") as f:
            f.write("\n" + "\n".join(scene) + "\n")
        name = re.search(r"(?m)^name = (.*?)\s*$", old)
        name = name.group(1) if name else a.id
    else:
        name = a.name or label
        write_scenes_ini(ini, {"name": name, "author": ""}, "bvh", [scene])
    print("%s: scene %d, [%s], in %s (the game picks it up at the next scene start; the Hot coffee page lists it under "
          "\"%s\")" % (a.id, n, label, dest, name))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("new")
    p.add_argument("id")
    p.add_argument("name")
    p = sub.add_parser("check")
    p.add_argument("folders", nargs="+")
    p = sub.add_parser("build")
    p.add_argument("folder")
    p.add_argument("--jobs", type=int, default=max(1, min(16, (os.cpu_count() or 4) - 2)))
    p.add_argument("--force", action="store_true")
    p = sub.add_parser("bvh")
    p.add_argument("id")
    p.add_argument("label")
    p.add_argument("his")
    p.add_argument("her")
    p.add_argument("--runner", required=True)
    p.add_argument("--name", help="the pack's name on the Hot coffee page (a new pack; default: the label)")
    p.add_argument("--beats", choices=("a", "b-pelvis", "b-head"), default="a")
    p.add_argument("--hands", choices=("lean", "knees", "partner"), default="partner",
                   help="where her hands go (gtav_pair.py; README: partner for motion capture)")
    p.add_argument("--start", type=float, help="seconds into the files to start (one frame in skips a reference pose)")
    p.add_argument("--bvh-ground")
    p.add_argument("--bvh-up")
    p.add_argument("--bvh-scale", type=float)
    p.add_argument("--bvh-map")
    p.add_argument("--bvh-b-turn", type=float)
    p.add_argument("--bvh-b-offset", type=float, nargs=3)
    a = ap.parse_args()
    try:
        return {"new": cmd_new, "check": cmd_check, "build": cmd_build, "bvh": cmd_bvh}[a.cmd](a)
    except PackError as e:
        print("scene_pack: %s" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
