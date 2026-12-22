"""Hot CofVIe setup: checks what the mod needs, makes the scene data from your own GTA VI, builds the plugin, runs its
selftests and installs it into your game. Double-click setup.cmd, or:

  python setup.py                 the mod, all of it (one build for everyone, the animation library for the
                                  Animations page too): what is not done yet, or what changed since
  python setup.py settings        asks the menu key (then sets up; else it is a key free on your runner)
  python setup.py check           only the checks
  python setup.py data|build|install|names|animations
  python setup.py launch          start the game: vodka's launcher, or LarpCity's series-x.cmd, found by itself
                                  (else the command saved in setup.ini, asked for once)
  python setup.py uninstall       takes out what setup installed (the list shown, then asked; --yes: not asked);
                                  your own files stay (keys, outfits, options, files you changed)
  options: --game <folder>  --runner <folder>  --menu-key F1..F12  --launcher-key F1..F12|Insert|Home|End
           --force (redo every step)  --jobs N

Hot CofVIe is a VISE plugin (install the latest VISE; tested: the release in VISE_TESTED below, and setup says when
yours is newer or older). VISE sits beside the runner: vodka.exe (vodka) or larp.exe (Larp, in its bin\\ folder);
setup looks for the game and the runners in the usual places (a Larp folder's game-dir.txt names its game) and asks
only when it finds none or several. Install VISE there first (its Install-VISE.cmd); setup checks it and puts the mod
into VISE's plugins\\ folder: plugins\\hotcofvie.asi and plugins\\hotcofvie\\. vodka's launcher lists it under Mods,
VISE.

The order: checks, scene data (every scene build in one pool, --jobs at a time: about 75 s on 32 threads), build
(the plugin, its projects in parallel), install (the mod works from here), then the furniture names (about 3
minutes; Where = bed / sofa / bench waits for them, the game can already run) and their install, then the animation
library and its install (its two catalogues at once, under a minute; the Animations page). One build for everyone.
A run after an update builds only what changed (data/stamps.json: each build's inputs). Your answers are kept in
setup.ini next to this file (not in git). Every step reads only your own files and writes into data/ (git-ignored), build/ and your
runner's VISE plugins folder. Nothing is downloaded.
"""
import argparse
import configparser
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(ROOT, "data")
BUILD = os.path.join(ROOT, "build")
INI = os.path.join(ROOT, "setup.ini")
# The built scenes: each one's patches (data/<id>_a.viap and _b.viap) and the position it is built from
# (tools/pose_builder.py: a scene and its settings). The variations are the same positions in another pose (speed
# is the player's: a variation that would only change it, or the stroke's depth, is not made).
# (Order 46, 2026-12-15) each scene's alignment with the game's own bodies: his chain's base (mh_c_penisbase, 15.1 cm
# below his pelvis bone, 9.1 cm to his front) and her opening (14 cm below hers, 4 cm to her front), both read in the
# game; her opening 6-7 cm from his base at the deepest, the top of the stroke within 14 cm (the cowgirls 15; the chain
# hangs 10.6 cm and reaches 17): her moved (her_a: along the bodies' line, Scene.posed; gap: the cowgirls' out of his
# front, their knees planted; up: lotus's up his shaft; deep: blowjob's mouth), the pose kept. docs/ALIGNMENT.md.
# (Order 61, 2026-12-15) the clipping left over: the cowgirls' pelvis tipped forward (tilt) with a shorter ride, his
# hips out of her knees; spooning re-posed (her hips tipped back, her top leg up, his hips forward under her) to bring
# her into his chain's reach; doggy's hands (the class's own).
SCENES = [
    ("cowgirl1", "cowgirl,gap=0.04,ride=0.0225,tilt=12"),
    ("missionary1", "missionary,her_a=0.04"),
    ("doggy1", "doggy,her_a=0.04"),
    ("spooning1", "spooning,arch=32.5,her_chest=-5,her_draw=10,her_lift=20,hips=0,his_chest=25,his_draw=5,"
                  "behind=0.18,low=0.06,thrust=83.8"),
    ("reversecowgirl1", "reversecowgirl,her_a=0.06,lean=38"),
    ("blowjob1", "blowjob,deep=0.055"),
    ("cunnilingus1", "cunnilingus"),
    ("sixtynine1", "sixtynine"),
    ("lotus1", "lotus,up=0.06"),
    ("standingdoggy1", "standingdoggy,her_a=0.01"),
    ("cowgirl2", "cowgirl,lean=30,ride=0.0225,strokes=5,rest=1,gap=0.04,tilt=22"),
    ("standingdoggy2", "standingdoggy,bend=85,stroke=0.10,punch=0.9,her_a=0.008"),
    ("edgelotus1", "edgelotus,up=0.06"),
    ("edgelotus2", "edgelotus,surface=0.55,up=0.04"),
    ("edgemissionary1", "edgemissionary,her_a=0.05"),
    ("edgemissionary2", "edgemissionary,surface=0.45,her_a=0.05"),
    ("bentover1", "bentover,her_a=0.01"),
    ("bentover2", "bentover,top=0.45,bend=98,her_a=0.01"),
    ("edgeblowjob1", "edgeblowjob"),
    ("edgeblowjob2", "edgeblowjob,surface=0.55"),
    # the bed edge scenes built for other beds' heights (hotcoffee.ini `variant =`; the 0.45 builds are the sofa's, the
    # 0.55 ones the scenes' own): the apartment's bed is 0.66 m, the scenes were all built for 0.55 and sank the body on
    # it 11 cm (2026-12-15). Where a body's legs cannot reach the floor any higher the build stops (his feet float 9 cm
    # at 0.75 in edgemissionary, 3 cm in edgeblowjob, which then clips: those two stop at 0.66; lotus floats 1 cm and
    # bentover is not seated or standing on the bed: both go to 0.75)
    ("edgelotus3", "edgelotus,surface=0.66,up=0.04"),
    ("edgelotus4", "edgelotus,surface=0.75,up=0.04"),
    ("edgemissionary3", "edgemissionary,surface=0.66,her_a=0.05"),
    ("edgeblowjob3", "edgeblowjob,surface=0.66"),
    ("bentover3", "bentover,top=0.66,her_a=0.01"),
    ("bentover4", "bentover,top=0.75,her_a=0.01"),
    # not a scene of hotcoffee.ini: the cuddle (core_cuddle.inl), spooning held still, slow breaths; built in the
    # scenes' own frame so a scene on the bed goes into it with nobody moved (the game's own bed loops float a metre
    # above the bed there: 2026-12-12)
    ("cuddle1", "spooning,stroke=0,punch=0,strokes=2,tuck=0,hips=10"),
]
# The scenes in a car (hotcoffee.ini's `car = front`; Order 25): tools/car_build.py on the measured sedan, each part from
# its own seat; their loop's patches only (a, b: no stage clips)
CAR_SCENES = ["carlap", "caroral", "carlapreverse", "carhand"]
# each measured car's own build (Order 30): the sedan's is <scene>_a.viap (any car not measured), another's
# <scene>_<car>_a.viap (hotcoffee.ini's `car = front <model>` variants)
CAR_BUILDS = ["sedan", "windsor"]
TEMPLATE_DICT = "scripted@safehouse@partner_interactions@ch1@bed@jason"
# Each built scene's patches: the loop (a, b) and, from gtav_pair.py --stages, its ending (ea, eb) and exit (xa, xb;
# they hold the enter too, which shares their animation). hotcoffee.ini lists them, with the enter / ending / exit clips.
STAGE_PATCHES = ("a", "b", "ea", "eb", "xa", "xb")
TEMPLATE = os.path.join(DATA, "templates", "scripted_safehouse_partner_interactions_ch1_bed_jason.bin")
# Where game build 1.0.2.1's story000.rpf keeps the template dictionary (its streams: offset, stored size, raw): read
# directly and checked (name hash, parse) by anim_extract.py, which walks the archive only when it is not there.
TEMPLATE_AT = "0xD9FDB010:3481885:0,0xDA32D130:970:0"
GAME_FILES = ["game_scarlett_master.exe", "packs.rpf", "anim.rpf", os.path.join("pack", "story000", "story000.rpf")]
KEEP = {"outfits.ini", "categories.ini", "ui.ini"}   # yours: installed only when missing


def say(msg=""):
    print(msg, flush=True)


def step(title):
    say("\n== " + title)


class Fail(Exception):
    pass


# ---- settings
def settings():
    c = configparser.ConfigParser(interpolation=None)   # a '%' in a folder name is no format (it raised ValueError)
    c.read(INI, encoding="utf-8")
    if not c.has_section("setup"):
        c.add_section("setup")
    return c


def save(c):
    with open(INI, "w", encoding="utf-8") as f:
        f.write("; Hot CofVIe setup: your game folder and launch command (python setup.py). Not in git.\n")
        c.write(f)


def ask(prompt):
    try:
        return input(prompt).strip().strip('"')
    except EOFError:
        return ""


def answer_paths(text):
    """The folders a typed, pasted or dragged answer may mean, best first: quotes of either kind and a PowerShell
    '& ' dropped, a file (vodka.exe dragged onto the console) taken as its folder, and, as a second try, the line copied
    from setup's own list ('1. X:\\runners\\vodka  (VISE installed)') without its number and its tag."""
    t = (text or "").strip()
    if t.startswith("& "):
        t = t[2:].strip()
    while len(t) >= 2 and t[0] == t[-1] and t[0] in "\"'":
        t = t[1:-1].strip()
    t = t.strip("\"'").strip()
    if not t:
        return []
    tries = [t]
    m = re.match(r"^(?:\d+[.)]|\[\d+\])\s+(.+)$", t)
    if m:
        tries.append(m.group(1).strip())
    for u in list(tries):
        m = re.match(r"^(.*\S)\s+[(\[][^()\[\]]*[)\]]$", u)
        if m:
            tries.append(m.group(1).strip())
    out = []
    for u in tries:
        u = os.path.dirname(u) if os.path.isfile(u) else u   # a dragged vodka.exe: its folder
        u = os.path.normpath(u) if ("\\" in u or "/" in u) else u   # no trailing backslash
        if u not in out:
            out.append(u)
    return out


# ---- VISE (the plugin loader) and the runner it sits beside
VISE_TESTED = "v0.6.0"
VISE_TESTED_URL = "https://github.com/letilav0/VISE/releases/tag/" + VISE_TESTED
# (2026-12-15) players install the latest VISE; setup says when the one installed is newer (or older) than the tested
VISE_LATEST_URL = "https://github.com/letilav0/VISE/releases/latest"
RUNNERS = ("vodka.exe", "larp.exe")


def runner_in(folder):
    """The runner folder (vodka.exe or larp.exe in it) at `folder` or its bin\\ (a Larp folder), else None."""
    folder = os.path.dirname(folder) if os.path.isfile(folder) else folder   # vodka.exe itself
    for d in (folder, os.path.join(folder, "bin")):
        if any(os.path.isfile(os.path.join(d, r)) for r in RUNNERS):
            return os.path.normpath(d)
    return None


def vise_ini(runner, key, default):
    """A setting of the runner's vise.ini (any section), else `default`."""
    try:
        with open(os.path.join(runner, "vise.ini"), encoding="utf-8-sig") as f:
            for line in f:
                k, _, v = line.split(";")[0].split("#")[0].partition("=")
                if k.strip().lower() == key and v.strip():
                    default = v.strip()
    except OSError:
        pass
    return default


def vise_reads_plugins(runner):
    """The plugins folder the VISE beside `runner` really reads: vise.ini's [vise] plugins_dir when VISE accepts it (a
    folder inside the runner folder, no drive, no '..', no leading slash: core_config.cpp's is_safe_relative_subdir; the
    last good line wins, a refused one leaves the earlier value), else plugins\\."""
    got, section = "plugins", ""
    try:
        with open(os.path.join(runner, "vise.ini"), encoding="utf-8-sig") as f:
            for raw in f:
                line = raw.replace("#", ";").split(";")[0].strip()
                if line.startswith("["):
                    section = line.strip("[] \t").lower()
                    continue
                k, eq, v = line.partition("=")
                v = v.strip()
                if (eq and section == "vise" and k.strip().lower() == "plugins_dir" and v and ":" not in v
                        and v[0] not in "/\\" and ".." not in re.split(r"[/\\]", v)):
                    got = v
    except OSError:
        pass
    return os.path.join(runner, got)


def vise_plugins(runner):
    """VISE's plugins folder beside the runner (vise.ini's plugins_dir, plugins by default); None without VISE."""
    if not all(os.path.isfile(os.path.join(runner, n)) for n in ("vise_core.dll", "xinput1_4.dll")):
        return None
    return os.path.join(runner, vise_ini(runner, "plugins_dir", "plugins"))


def vise_version(runner):
    """The installed VISE's version from its vise-bundle.json beside the runner ("0.6.0"), else None."""
    try:
        with open(os.path.join(runner, "vise-bundle.json"), encoding="utf-8-sig") as f:
            v = json.load(f).get("version")
        return str(v) if v else None
    except (OSError, ValueError, AttributeError):
        return None


def version_key(v):
    return tuple(int(x) for x in re.findall(r"\d+", v or "")[:3])


def vise_overlay(runner):
    """True when vise.ini turns VISE's overlay on (the menu and the HUD draw with it)."""
    # VISE reads true, false, 1 or 0 (core_config.cpp parse_bool) and leaves anything else, or a missing key, at its own
    # default: on since v0.5.0 (its v0.6.0 bundle's vise.ini no longer lists the key), off before
    v = vise_ini(runner, "enable_overlay", "").strip().lower()
    if v in ("true", "1"):
        return True
    if v in ("false", "0"):
        return False
    have = vise_version(runner)
    return not (have and version_key(have) < (0, 5, 0))


def usual_places(game=None):
    """Where setup looks for the game and the runners: near the game, the user's folders, the drives' roots."""
    home = os.path.expanduser("~")
    starts = []
    if game:
        g = os.path.normpath(game)
        starts += [os.path.dirname(g), os.path.dirname(os.path.dirname(g))]
    starts += [os.path.join(home, "Desktop"), os.path.join(home, "Downloads"), os.path.join(home, "Documents"), home,
               os.path.join(os.environ.get("LOCALAPPDATA", home), "Programs")]
    return starts + ["%s:\\" % d for d in "CDEFGHIJKLMN" if os.path.isdir("%s:\\" % d)]


def game_candidates():
    """Folders with game_scarlett_master.exe in the usual places, up to three levels down, and the game folders
    LarpCity's configure.cmd wrote (game-dir.txt in a Larp folder)."""
    both = walk_for(usual_places(), lambda d: os.path.isfile(os.path.join(d, "game_scarlett_master.exe")) or
                    os.path.isfile(os.path.join(d, "bin", "larp.exe")))
    found = [d for d in both if os.path.isfile(os.path.join(d, "game_scarlett_master.exe"))]
    for larp in [d for d in both if os.path.isfile(os.path.join(d, "bin", "larp.exe"))]:
        try:
            with open(os.path.join(larp, "game-dir.txt"), encoding="utf-8-sig") as f:
                g = f.readline().strip().strip('"')
        except OSError:
            continue
        if g and os.path.isfile(os.path.join(g, "game_scarlett_master.exe")):
            found.append(g)
    return list(dict.fromkeys(os.path.normpath(f) for f in found))


_walks = {}


def walk_for(starts, want):
    """Folders under `starts` (up to three levels down, 20 s at most) for which want(folder) is true."""
    key = (tuple(starts), want.__code__)
    if key in _walks:
        return list(_walks[key])
    skip = {"windows", "programdata", "$recycle.bin", "system volume information", "appdata", "node_modules", "winsxs",
            "cache", "data", "plugins", "shader-replace"}
    found, seen, t0 = [], set(), time.time()

    def walk(d, depth):
        if time.time() - t0 > 20:
            return
        try:
            entries = list(os.scandir(d))
        except OSError:
            return
        if want(d):
            found.append(d)
        if depth == 0:
            return
        for e in entries:
            try:
                if not e.is_dir(follow_symlinks=False) or e.name.startswith((".", "$")) or e.name.lower() in skip:
                    continue
            except OSError:
                continue
            k = os.path.normcase(e.path)
            if k not in seen:
                seen.add(k)
                walk(e.path, depth - 1)
    for st in starts:
        if os.path.isdir(st):
            walk(st, 3)
    _walks[key] = list(found)
    return found


def runner_candidates(game):
    """vodka and Larp runner folders near the game and in the usual places, up to three levels down; those with VISE
    first."""
    found = walk_for(usual_places(game), lambda d: any(os.path.isfile(os.path.join(d, r)) for r in RUNNERS))
    uniq = list(dict.fromkeys(os.path.normpath(f) for f in found))
    return sorted(uniq, key=lambda r: vise_plugins(r) is None)


def runner_from(answer):
    """The runner folder an answer names (see answer_paths), else None."""
    for p in answer_paths(answer):
        r = runner_in(p)
        if r:
            return r
    return None


def game_from(answer):
    """The game folder an answer names (a folder or the game's exe), else None."""
    for p in answer_paths(answer):
        if os.path.isfile(os.path.join(p, "game_scarlett_master.exe")):
            return p
    return None


def runner_folder(c, game, given):
    """The runner Hot CofVIe goes into (the folder of vodka.exe or larp.exe, VISE beside it), asked once and kept in
    setup.ini."""
    r = None
    for g in (given, c.get("setup", "runner", fallback="")):
        if g:
            r = runner_from(g)
            if r:
                break
            say("  %s has no vodka.exe or larp.exe" % g)
    if not r:
        found = runner_candidates(game)
        if len(found) == 1:
            r = found[0]
        elif found:
            say("Runners found:")
            for i, f in enumerate(found, 1):
                say("  %d. %s%s" % (i, f, "  (VISE installed)" if vise_plugins(f) else ""))
            got = ask("Which one do you play with? 1-%d, or its folder [1]: " % len(found)) or "1"
            r = found[int(got) - 1] if got.isdigit() and 1 <= int(got) <= len(found) else runner_from(got)
        while not r:
            got = ask("Your vodka (or Larp) folder, the one with vodka.exe / larp.exe: ")
            if not got:
                raise Fail("no runner folder given")
            r = runner_from(got)
            if not r:
                say("  no vodka.exe or larp.exe there")
    c.set("setup", "runner", r)
    save(c)
    return r


MENU_KEYS = ["F%d" % i for i in range(1, 13)]
LAUNCHER_KEYS = MENU_KEYS + ["INSERT", "HOME", "END"]
# (Order 39) The keys others take of F1..F12 and Insert / Home / End (2026-12-14, from their sources and notes).
# vodka 0.7.x: F5 on-foot mode, F6 cursor lock, F8 auto-center, F10 its settings; its source keeps F5 to F10 for itself.
# LarpCity 1.3.1: F7 first person, F9 its performance panel, F10 its settings. VISE: its trainer VISE Menu on Insert
# (fresh installs) or F4 (upgrades), Kerosene F4, vise-mnk F2 (it stands by on vodka and Larp: they read the keyboard
# themselves), the native console ~. The game: none (under both runners it sees a pad). Ours: the menu and the phone
# pages' launcher (with the phone out), a pair free on each runner; LarpCity keeps the F5 / F8 it always had.
KEYS_TAKEN = {"vodka": {"F4", "F5", "F6", "F7", "F8", "F9", "F10", "INSERT"},
              "larp": {"F4", "F7", "F9", "F10", "INSERT"}}
KEYS_DEFAULT = {"vodka": ("F11", "F12"), "larp": ("F5", "F8")}
RUNNER_NAMES = {"vodka": "vodka", "larp": "LarpCity"}


def runner_kind(runner):
    return "larp" if runner and os.path.isfile(os.path.join(runner, "larp.exe")) else "vodka"


def key_text(k):
    return k if k.startswith("F") else k.capitalize()


def preferences(c, a, runner):
    """The menu key and the phone launcher's key, kept in setup.ini. The keys default to a pair free on the runner
    (vodka F11 / F12, LarpCity F5 / F8); the menu key is asked only by `setup.cmd settings` (--menu-key names one; a
    saved one the runner also uses moves to the free one, unless you chose it there); the launcher's is picked
    (--launcher-key names one)."""
    interactive = sys.stdin.isatty()
    again = a.what == "settings"
    kind = runner_kind(runner)
    taken, (menu_default, launcher_default) = KEYS_TAKEN[kind], KEYS_DEFAULT[kind]
    taken_text = ", ".join(key_text(k) for k in sorted(taken, key=lambda k: (len(k), k)))
    key = (a.menu_key or c.get("setup", "menu_key", fallback="")).upper()
    clash = key in taken and not a.menu_key and key != c.get("setup", "menu_key_clash_ok", fallback="").upper()
    if key not in MENU_KEYS or again or clash:
        # (2026-12-15) not asked: a key free on the runner, unless `setup.cmd settings` (or --menu-key) chooses one
        if clash:
            say("Your menu key %s is also one of %s's own keys or VISE's (%s): the menu now opens with %s "
                "('setup.cmd settings' chooses another)." % (key, RUNNER_NAMES[kind], taken_text, menu_default))
        key = key if key in MENU_KEYS and not clash else menu_default
        while interactive and again:
            got = ask("Which key opens Hot CofVIe's menu in the game? F1 to F12 (%s and VISE use %s) [%s]: "
                      % (RUNNER_NAMES[kind], taken_text, key)).upper() or key
            if got in MENU_KEYS:
                key = got
                if key in taken:   # your choice: not asked again for it
                    c.set("setup", "menu_key_clash_ok", key)
                break
            say("  F1 to F12, please")
    launcher = (getattr(a, "launcher_key", None) or c.get("setup", "launcher_key", fallback="")).upper()
    if launcher not in LAUNCHER_KEYS or launcher == key or (launcher in taken and not getattr(a, "launcher_key", None)):
        launcher = next(k for k in (launcher_default, "F11", "F12", "F3", "F1", "HOME", "END") if k not in taken and k != key)
    c.set("setup", "launcher_key", launcher)
    c.set("setup", "menu_key", key)
    c.remove_option("setup", "build")   # (Order 53) one build for everyone: the old quick / full answer goes
    save(c)
    return key, launcher


def game_folder(c, given):
    """The game folder: given, saved in setup.ini, found by itself (2026-12-15: one less question; several found:
    which one, the first by Enter), else asked."""
    g = given or c.get("setup", "game", fallback="")
    if not g:
        found = game_candidates()
        if len(found) == 1:
            g = found[0]
            say("Your game: %s (found; --game names another)" % g)
        elif found:
            say("Game folders found:")
            for i, f in enumerate(found, 1):
                say("  %d. %s" % (i, f))
            got = ask("Which one do you play? 1-%d, or its folder [1]: " % len(found)) or "1"
            g = found[int(got) - 1] if got.isdigit() and 1 <= int(got) <= len(found) else got
    while not game_from(g or ""):
        if g:
            say("  %s has no game_scarlett_master.exe" % g)
        g = ask("Your GTA VI folder (the one with game_scarlett_master.exe): ")
        if not g:
            raise Fail("no game folder given")
    g = game_from(g)
    c.set("setup", "game", g)
    save(c)
    return g


# ---- checks
# Visual Studio 2022 or newer (the owner, 2026-12-14: players installed 2026, version 18, and setup said it was
# missing): the newest one with the C++ desktop tools, the CMake generator by its major version. VS 2026 has not
# built the mod here yet (its compiler should build the same code; the selftests tell).
VS_GENERATORS = {17: "Visual Studio 17 2022", 18: "Visual Studio 18 2026"}


def find_vs_instance():
    """The newest Visual Studio 2022 or newer with the C++ desktop tools: (its folder, its major version), else None."""
    base = os.environ.get("ProgramFiles(x86)")
    if not base:
        return None
    vswhere = os.path.join(base, "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if not os.path.isfile(vswhere):
        return None
    out = subprocess.run([vswhere, "-latest", "-products", "*", "-version", "[17.0,)", "-requires",
                          "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-format", "json", "-utf8"],
                         capture_output=True, text=True, encoding="utf-8").stdout
    try:
        found = json.loads(out or "[]")
    except ValueError:
        return None
    if not found or not found[0].get("installationPath"):
        return None
    try:
        major = int(str(found[0].get("installationVersion", "17")).split(".")[0])
    except ValueError:
        major = 17
    return found[0]["installationPath"], major


def find_vs():
    vs = find_vs_instance()
    return vs[0] if vs else None


def vs_cmake(vs):
    p = os.path.join(vs, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake", "CMake", "bin", "cmake.exe")
    return p if os.path.isfile(p) else None


def find_cmake():
    """CMake: Visual Studio's own for a Visual Studio newer than 2022 (an older CMake on PATH may not know its
    generator), else the one on PATH, else Visual Studio's own."""
    vs = find_vs_instance()
    if vs and vs[1] > 17 and vs_cmake(vs[0]):
        return vs_cmake(vs[0])
    exe = shutil.which("cmake")
    if exe:
        return exe
    return vs_cmake(vs[0]) if vs else None


def find_windows_sdk():
    """The newest Windows 10 / 11 SDK with what the build needs (windows.h, the x64 kernel32.lib and ucrt.lib): its
    version, else None. Without one CMake stops with "No CMAKE_C_COMPILER could be found" (a player's report,
    2026-12-15: Visual Studio was there, the SDK was not)."""
    roots = []
    try:
        import winreg
        for view in (winreg.KEY_WOW64_32KEY, winreg.KEY_WOW64_64KEY):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows Kits\Installed Roots", 0,
                                    winreg.KEY_READ | view) as k:
                    roots.append(winreg.QueryValueEx(k, "KitsRoot10")[0])
            except OSError:
                pass
    except ImportError:
        pass
    if os.environ.get("ProgramFiles(x86)"):
        roots.append(os.path.join(os.environ["ProgramFiles(x86)"], "Windows Kits", "10"))
    for root in dict.fromkeys(roots):
        try:
            versions = [v for v in os.listdir(os.path.join(root, "Include")) if v.startswith("10.")]
        except OSError:
            continue
        for v in sorted(versions, key=lambda v: [int(x) if x.isdigit() else 0 for x in v.split(".")], reverse=True):
            if all(os.path.isfile(os.path.join(root, *parts)) for parts in (
                    ("Include", v, "um", "windows.h"), ("Lib", v, "um", "x64", "kernel32.lib"),
                    ("Lib", v, "ucrt", "x64", "ucrt.lib"))):
                return v
    return None


def vs_generator():
    """The CMake generator for the newest Visual Studio found (None: CMake picks; a version newer than this setup
    knows)."""
    vs = find_vs_instance()
    return VS_GENERATORS.get(vs[1] if vs else 17)


def check(game, runner):
    step("Checking what Hot CofVIe needs")
    problems = []

    def line(ok, what, hint="", must=True):
        say("  [%s] %s%s" % ("ok" if ok else "!!" if must else "..", what, "" if ok else "  -> " + hint))
        if not ok and must:
            problems.append(what)
    line(sys.version_info >= (3, 12), "Python 3.12 or newer (this is %d.%d)" % sys.version_info[:2],
         "install Python 3.12+ from python.org")
    vs = find_vs()
    line(bool(vs), "Visual Studio 2022 or newer with the C++ desktop tools",
         "install the 'Desktop development with C++' workload (Visual Studio Community is free)")
    sdk = find_windows_sdk()
    line(bool(sdk), "a Windows SDK (10 or 11) for the C++ tools%s" % (" (%s)" % sdk if sdk else ""),
         "open the Visual Studio Installer, Modify, 'Desktop development with C++': tick a Windows 11 SDK (or a "
         "Windows 10 SDK) in the list on the right, install, then run setup again")
    cm = find_cmake()
    line(bool(cm), "CMake", "install CMake 3.24+ (or Visual Studio's CMake component)")
    for f in GAME_FILES:
        line(os.path.isfile(os.path.join(game, f)), "game file %s" % f, "is this the GTA VI 1.0.2.1 folder?")
    plugins = vise_plugins(runner)
    have = vise_version(runner) if plugins else None
    line(bool(plugins), "VISE beside %s%s (Hot CofVIe is tested with VISE %s)" % (runner, " (v%s)" % have if have else "",
                                                                                  VISE_TESTED),
         "install the latest VISE there: download VISE-Runner-Bundle-*-windows-x64.zip from %s, extract it, run "
         "Install-VISE.cmd (it finds the runner; its trainer is optional), then run setup again" % VISE_LATEST_URL)
    if plugins:
        reads = vise_reads_plugins(runner)
        line(os.path.normcase(os.path.normpath(plugins)) == os.path.normcase(os.path.normpath(reads)),
             "the plugins folder setup installs into is the one VISE reads (%s)" % reads,
             "vise.ini's plugins_dir names %s, which VISE refuses (only a folder inside the runner folder is allowed: "
             "no drive letter, no '..'), so it reads %s and would not list Hot CofVIe: delete the plugins_dir line in %s"
             % (plugins, reads, os.path.join(runner, "vise.ini")))
    if have and version_key(have) > version_key(VISE_TESTED):
        say("  [ok] VISE v%s is newer than the tested %s: Hot CofVIe should work with it (if something does not, say "
            "which VISE you have)" % (have, VISE_TESTED))
    elif have and version_key(have) < version_key(VISE_TESTED):
        line(False, "VISE v%s is older than the tested %s" % (have, VISE_TESTED), "update VISE (the latest: %s): on an "
             "older one Aim's pose way and the people's pictures do not work" % VISE_LATEST_URL, must=False)
    if plugins:
        line(vise_overlay(runner), "VISE's overlay is on (vise.ini: enable_overlay = true): the menu and the HUD draw "
             "with it", "add enable_overlay = true under [vise] in %s" % os.path.join(runner, "vise.ini"))
        # not a stop: the menu and the scenes run without it; the phone pages, the prompt lines (the club's tip, the
        # street's pickups, Hot coffee in a car) and the meetups are its scripts
        line(os.path.isfile(os.path.join(plugins, "vise-luau.asi")), "VISE's Luau plugin (plugins\\vise-luau.asi): the "
             "phone pages and the prompt lines run on it", "run VISE's Install-VISE.cmd again (its bundle has it); the "
             "menu and the scenes work without it", must=False)
    if problems:
        raise Fail("%d check(s) failed: fix them and run setup again" % len(problems))
    return cm, plugins


# ---- data
def run(args, what):
    say("  " + what)
    r = subprocess.run([sys.executable, "-I"] + args, cwd=ROOT)
    if r.returncode:
        raise Fail("%s failed (exit %d)" % (what, r.returncode))


def fresh(out, force, inputs=()):
    """True when `out` exists and is newer than every input (the step can be skipped)."""
    if force or not os.path.exists(out):
        return False
    t = os.path.getmtime(out)
    return all(os.path.getmtime(i) <= t for i in inputs if os.path.exists(i))


# (2026-12-15) Whether a built scene is up to date: a stamp of its inputs (its command with the spec, the bytes of every
# tool it runs and imports, the template clip and the skeletons), kept in data/stamps.json. Before, a scene was built
# again when a tool's file time was newer than its patches: a git pull or checkout rebuilt everything, and a scene
# whose spec changed in SCENES with no tool changed kept its old patches (setup.py was not an input).
STAMPS = os.path.join(DATA, "stamps.json")
_hashes = {}


def file_hash(path):
    if path not in _hashes:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        _hashes[path] = h.hexdigest()
    return _hashes[path]


# the test tools a build tool imports only to read a game's log (car_build.py --from-log): never inputs of a build
NOT_INPUTS = {"battery.py", "battery_selftest.py", "release_check.py"}


def tool_deps(names):
    """The tools/ scripts `names` and every tools/ module they import (read from their import lines, those inside
    functions too, and every file of a package such as tools/poses/; NOT_INPUTS left out), as paths."""
    tools = os.path.join(ROOT, "tools")
    seen, todo = set(), list(names)
    while todo:
        n = todo.pop()
        p = os.path.join(tools, n)
        if n in seen or n in NOT_INPUTS or not os.path.isfile(p):
            continue
        seen.add(n)
        with open(p, encoding="utf-8", errors="replace") as f:
            for frm, imp in re.findall(r"(?m)^\s*(?:from\s+(\w+)\s+import\b|import\s+([\w ,]+))", f.read()):
                for mod in [frm] if frm else [x.split(" as ")[0].strip() for x in imp.split(",")]:
                    if mod and os.path.isfile(os.path.join(tools, mod + ".py")):
                        todo.append(mod + ".py")
                    elif mod and os.path.isfile(os.path.join(tools, mod, "__init__.py")):   # a package (tools/poses/)
                        todo += [mod + "/" + f for f in sorted(os.listdir(os.path.join(tools, mod))) if f.endswith(".py")]
    return [os.path.join(tools, n) for n in sorted(seen)]


def stamp_key(args, files):
    """The stamp of a build: its arguments (this folder's path left out, so a moved copy keeps its stamps) and the
    bytes of `files`."""
    h = hashlib.sha256(b"hotcofvie-stamp 1\n")
    for a in args:
        h.update(str(a).replace(ROOT, "<root>").replace("\\", "/").encode("utf-8") + b"\n")
    for f in files:
        h.update(("%s %s\n" % (os.path.relpath(f, ROOT).replace("\\", "/"),
                                file_hash(f) if os.path.isfile(f) else "missing")).encode("utf-8"))
    return h.hexdigest()


def read_stamps():
    try:
        with open(STAMPS, encoding="utf-8") as f:
            got = json.load(f)
        return got if isinstance(got, dict) else {}
    except (OSError, ValueError):
        return {}


def write_stamps(stamps):
    with open(STAMPS, "w", encoding="utf-8", newline="\n") as f:
        json.dump(stamps, f, indent=1, sort_keys=True)
        f.write("\n")


def data(game, force, jobs):
    step("Scene data from your GTA VI (into data/)")
    os.makedirs(DATA, exist_ok=True)
    t = lambda n: os.path.join(ROOT, "tools", n)  # noqa: E731
    vm, vf = os.path.join(DATA, "vi_skeleton_male.json"), os.path.join(DATA, "vi_skeleton_female.json")
    if fresh(vm, force) and fresh(vf, force):
        say("  skeletons: done")
    else:
        run([t("vi_skeleton.py"), game, DATA], "skeletons")
    if fresh(TEMPLATE, force):
        say("  template clip: done")
    else:
        run([t("anim_extract.py"), os.path.join(game, "pack", "story000", "story000.rpf"),
             os.path.join(DATA, "templates"), TEMPLATE_DICT, "--jobs", str(jobs), "--at", TEMPLATE_DICT + "=" + TEMPLATE_AT],
            "the template clip the scenes replace")
    logs = os.path.join(DATA, "logs")
    old, stamps = read_stamps(), {}
    inputs = [TEMPLATE, vm, vf]
    builder = tool_deps(["gtav_pair.py", "pose_builder.py"]) + inputs
    os.makedirs(logs, exist_ok=True)
    # (2026-12-15) Every scene to build is one process, and all of them go through one pool, `jobs` at a time: the
    # mod's own scenes, the car scenes (one process per car and scene) and the scene packs' scenes. Before, the car
    # builds and the packs ran one after another after the scenes (409 s for all of it on a 32-thread PC, 186 of them
    # the cars). The outputs are the same bytes either way (tools/test_build_repeat.py compares two builds).
    tasks = []   # (name, arguments after the interpreter, log file)

    def wanted(name, args, files, outs):
        """True when `name` is to be built (its stamp differs, an output is missing, or --force); else said done."""
        key = stamp_key(args, files)
        stamps[name] = key
        if not force and old.get(name) == key and all(os.path.isfile(o) for o in outs):
            say("  %s: done" % name)
            return False
        return True
    for s, spec in SCENES:
        # the loop's patches and its stages' (the enter is written in the exit's: they share an animation)
        outs = [os.path.join(DATA, "%s_%s.viap" % (s, k)) for k in STAGE_PATCHES]
        args = [t("gtav_pair.py"), TEMPLATE, "-", os.path.join(DATA, s), "--a", "b_makeout_loop_jason", "pose:" + spec, "-",
                vm, "--b", "b_makeout_loop_lucia", "pose:" + spec, "-", vf, "--beats", "b-pelvis", "--check", "--stages"]
        if wanted("scene " + s, args, builder, outs):
            tasks.append(("scene " + s, args, os.path.join(logs, "scene_%s.log" % s)))
    # the packs' scenes (tools/scene_pack.py: planned here, finished after the pool)
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import scene_pack
    folders = scene_pack.repo_packs()
    built = os.path.join(DATA, "packs")
    ids = {os.path.basename(f) for f in folders}
    if os.path.isdir(built):   # a built pack whose folder left the repository goes
        for n in os.listdir(built):
            if n not in ids and os.path.isdir(os.path.join(built, n)):
                shutil.rmtree(os.path.join(built, n))
    planned = []
    pack_tools = tool_deps(["scene_pack.py", "gtav_pair.py", "pose_builder.py"]) + inputs
    for folder in folders:
        pid = os.path.basename(folder)
        own = sorted(os.path.join(d, n) for d, _s, ns in os.walk(folder) for n in ns)
        if not wanted("scene pack " + pid, [os.path.relpath(f, folder) for f in own], own + pack_tools,
                      [os.path.join(built, pid, "scenes.ini")]):
            continue
        try:
            pl = scene_pack.plan(folder, DATA, force=True)
        except scene_pack.PackError as e:
            stamps.pop("scene pack " + pid, None)
            say("  scene pack LEFT OUT: %s" % e)
            continue
        planned.append(pl)
        for n, _sc, _spec, logfile, args in pl.get("jobs", []):
            tasks.append(("pack %s %d" % (pl["id"], n), args, logfile))
    # the scenes in a car: one process per measured car and scene (its report in data/logs/cars, cars_<car>)
    car_tools = tool_deps(["car_build.py", "gtav_pair.py", "pose_builder.py"]) + inputs
    for car in CAR_BUILDS:
        prefix = "" if car == "sedan" else "_" + car
        for s in CAR_SCENES:
            outs = [os.path.join(DATA, "%s%s_%s.viap" % (s, prefix, k)) for k in ("a", "b")]
            name = "car scene %s (%s)" % (s, car)
            args = [t("car_build.py"), "--car", car, "--scenes", s, "--out", os.path.join(logs, "cars" + prefix)]
            if wanted(name, args, car_tools, outs):
                tasks.append((name, args, os.path.join(logs, "car_%s_%s.log" % (car, s))))
    if tasks:
        say("  %d scene build(s), %d at a time" % (len(tasks), jobs))
    codes = pool(tasks, jobs)
    for n, _a, _l in tasks:
        if codes[n] and not n.startswith("pack "):
            stamps.pop(n, None)
    write_stamps(stamps)   # what failed is built again next time
    failed = [n for n, _a, _l in tasks if codes[n] and not n.startswith("pack ")]
    for n, _a, logfile in tasks:
        if codes[n] and not n.startswith("pack "):
            say("  %s FAILED (exit %d): %s" % (n, codes[n], logfile))
            with open(logfile, encoding="utf-8", errors="replace") as f:
                say("".join(f.readlines()[-15:]))
    if failed:
        raise Fail("%s failed" % ", ".join(failed))
    for pl in planned:
        mine = {n: codes["pack %s %d" % (pl["id"], n)] for n, *_rest in pl.get("jobs", [])}
        try:
            say("  scene pack " + scene_pack.finish(pl, mine, log=lambda *_a: None))
        except scene_pack.PackError as e:
            stamps.pop("scene pack " + pl["id"], None)
            write_stamps(stamps)
            say("  scene pack LEFT OUT: %s" % e)


def pool(tasks, jobs):
    """Runs `tasks` ([(name, arguments after the interpreter, log file)]), at most `jobs` at once, each one's output
    into its log file; says each name as it ends. Returns {name: exit code}."""
    pending, running, codes = list(tasks), [], {}
    while pending or running:
        while pending and len(running) < max(1, jobs):
            name, args, logfile = pending.pop(0)
            fh = open(logfile, "w", encoding="utf-8")
            running.append((name, fh, subprocess.Popen([sys.executable, "-I"] + args, cwd=ROOT, stdout=fh,
                                                       stderr=subprocess.STDOUT)))
        for r in list(running):
            if r[2].poll() is not None:
                running.remove(r)
                r[1].close()
                codes[r[0]] = r[2].returncode
                if not r[2].returncode:
                    say("  " + r[0])
        time.sleep(0.1)
    return codes


def names(game, force, jobs):
    """The furniture names (prop_names.tsv): every model's name, read from the archives (the map's is 76 GB, its table of
    contents encrypted, so it is walked whole: in parts, `jobs` at a time). Only Where = bed / sofa / bench needs them.
    Out of them, the body detail drawables' names (body_drawable_names.tsv), the body details' labels."""
    step("Furniture names from your GTA VI (into data/; the mod already works, the game can run)")
    os.makedirs(DATA, exist_ok=True)
    tool = os.path.join(ROOT, "tools", "prop_names.py")
    body_tool = os.path.join(ROOT, "tools", "body_names.py")
    out = os.path.join(DATA, "prop_names.tsv")
    if fresh(out, force):
        say("  model names: done")
    else:
        archives = [os.path.join(game, "levels.rpf"), os.path.join(game, "packs.rpf"),
                    os.path.join(game, "pack", "core_restofworld", "core_restofworld.rpf"),
                    os.path.join(game, "pack", "story000", "story000.rpf")]
        run([tool, "--jobs", str(jobs), out] + [a for a in archives if os.path.isfile(a)],
            "model names, to find beds, sofas and benches (a few minutes, below-normal priority)")
    body = os.path.join(DATA, "body_drawable_names.tsv")
    if fresh(body, force, [out, body_tool]):
        say("  body detail names: done")
    else:
        run([body_tool, out, body], "body detail names (from the model names)")


def animations(game, force, jobs):
    """The animation library: every clip of anim.rpf and story000.rpf, for the Animations page."""
    step("The animation library from your GTA VI (into data/; for the Animations page)")
    os.makedirs(DATA, exist_ok=True)
    t = lambda n: os.path.join(ROOT, "tools", n)  # noqa: E731
    cats = [(os.path.join(game, "anim.rpf"), os.path.join(DATA, "anim_catalogue.tsv")),
            (os.path.join(game, "pack", "story000", "story000.rpf"), os.path.join(DATA, "anim_catalogue.story000.tsv"))]
    # (2026-12-15) the two catalogues at once (each about 45 s; one after the other before), their output in
    # data/logs/catalogue_<archive>.log
    logs = os.path.join(DATA, "logs")
    os.makedirs(logs, exist_ok=True)
    tasks = []
    for rpf, out in cats:
        if fresh(out, force):
            say("  %s: done" % os.path.basename(out))
        else:
            tasks.append(("animation catalogue " + os.path.basename(rpf), [t("anim_catalogue.py"), rpf, out, "--jobs", str(jobs)],
                          os.path.join(logs, "catalogue_%s.log" % os.path.splitext(os.path.basename(rpf))[0])))
    if tasks:
        say("  %s (at once, a minute or two)" % ", ".join(n for n, _a, _l in tasks))
    codes = pool(tasks, len(tasks))
    for n, _a, logfile in tasks:
        if codes[n]:
            with open(logfile, encoding="utf-8", errors="replace") as f:
                say("".join(f.readlines()[-15:]))
            raise Fail("%s failed (exit %d): %s" % (n, codes[n], logfile))
    lib = os.path.join(DATA, "animations.tsv")
    if fresh(lib, force, [o for _r, o in cats] + [t("anim_library.py")]):
        say("  animations.tsv: done")
    else:
        run([t("anim_library.py")] + [o for _r, o in cats] + [lib], "animation library")
        run([t("anim_list_html.py"), lib, os.path.join(DATA, "animations.html")], "animation list page")


def install_animations(plugins):
    mod = os.path.join(plugins, "hotcofvie")
    for n in ("animations.tsv", "animations.html"):
        if os.path.isfile(os.path.join(DATA, n)) and os.path.isdir(mod):
            copy(os.path.join(DATA, n), os.path.join(mod, n), n + (" (the Animations page reloads it from its menu)" if n.endswith("tsv") else ""))


def install_names(plugins):
    mod = os.path.join(plugins, "hotcofvie")
    for n, what in (("prop_names.tsv", "prop_names.tsv (a running game picks it up by itself)"),
                    ("body_drawable_names.tsv", "body_drawable_names.tsv (the body details' labels)")):
        src = os.path.join(DATA, n)
        if os.path.isfile(src) and os.path.isdir(mod):
            copy(src, os.path.join(mod, n), what)


# ---- build
def build_folder_problem(cache, root, build_dir, gen):
    """Why the build folder's CMake cache cannot be used as it is (the folder is then configured again from clean), or
    None. (1.3.2) Made at another path: the mod's folder was moved or renamed after a first setup, and CMake refuses a
    cache made elsewhere ("CMakeCache.txt directory ... is different", "The source directory ... does not exist").
    Made with another Visual Studio (CMake keeps a folder's generator). A configure that did not finish (no project
    name: "could not find CMAKE_PROJECT_NAME in Cache", a player's report of 2026-12-15)."""
    try:
        with open(cache, encoding="utf-8", errors="replace") as f:
            text = f.read()
    except OSError:
        return None
    vals = {}
    for ln in text.splitlines():
        key, sep, value = ln.partition("=")
        if sep and not ln.startswith(("//", "#")):
            vals[key.split(":")[0]] = value.strip()
    same = lambda a, b: os.path.normcase(os.path.normpath(a)) == os.path.normcase(os.path.normpath(b))  # noqa: E731
    home, made = vals.get("CMAKE_HOME_DIRECTORY"), vals.get("CMAKE_CACHEFILE_DIR")
    if (home and not same(home, root)) or (made and not same(made, build_dir)):
        return ("the build folder was made at %s (this folder was moved or renamed since): configured again here"
                % os.path.normpath(made or home))
    old = vals.get("CMAKE_GENERATOR")
    if old and gen and old != gen:
        return "the build folder was made with %s: made again with %s" % (old, gen)
    if not vals.get("CMAKE_PROJECT_NAME"):
        return "the build folder's last configure did not finish: configured again"
    return None


def build(cmake, force):
    step("Building the plugin (Release) and running its selftests")
    cache = os.path.join(BUILD, "CMakeCache.txt")
    gen = vs_generator()

    def forget(why):
        """The build folder's configure made again (its cache and CMakeFiles go; what was built stays)."""
        if why:
            say("  " + why)
        try:
            os.remove(cache)
        except OSError:
            pass
        shutil.rmtree(os.path.join(BUILD, "CMakeFiles"), ignore_errors=True)
    why = build_folder_problem(cache, ROOT, BUILD, gen)
    if why:
        forget(why)
    if force or not os.path.isfile(cache):
        r = subprocess.run([cmake, "-S", ROOT, "-B", BUILD] + (["-G", gen] if gen else []) + ["-A", "x64"], cwd=ROOT)
        if r.returncode:
            forget(None)   # never a cache the next run would trust
            raise Fail("cmake configure failed (its messages are above; the next run configures again)")
    # --parallel: MSBuild builds the projects side by side (the core and its selftest are the same large file, built
    # twice; one after the other before, 46 s of the build on a 32-thread PC)
    if subprocess.run([cmake, "--build", BUILD, "--config", "Release", "--parallel"], cwd=ROOT).returncode:
        raise Fail("the build failed")
    ctest = os.path.join(os.path.dirname(cmake), "ctest.exe")
    r = subprocess.run([ctest if os.path.isfile(ctest) else "ctest", "--test-dir", BUILD, "-C", "Release",
                        "--output-on-failure"], cwd=ROOT)
    if r.returncode:
        # The selftests check the build on this PC (hot reload, the HUD); the mod itself is built. A failure is
        # shown (please report it) but does not stop the install; the release check requires them to pass.
        say("\n  WARNING: a selftest failed (its output is above: please send it with your report). The plugin is"
            " built and is installed anyway.")


# ---- install
# ---- the install manifest (1.3.1, P3 of the 2026-12-15 cleanup)
# Every file setup installs is listed, with its SHA-256 as installed, in <plugins>\hotcofvie\installed.txt (paths
# relative to the runner). An install takes out what an earlier manifest lists and this version no longer ships; an
# uninstall takes out what the manifest lists, after showing the list and asking. Either only ever deletes a file an
# earlier manifest lists (never by a pattern), only in setup's own places (MANIFEST_PLACES), never the player's files
# (PLAYERS), and never one changed since setup installed it (its hash differs: the player's edit; it is named instead).
MANIFEST = "installed.txt"
PHONE_ICONS = ("hotcofvie.png", "palmline.png", "market.png")   # (1.3.3) tools/make_phone_icons.py, made at install
PLAYERS = KEEP | {"keys.ini", "hotcoffee_options.ini", "hotcofvie.log", "cmd.txt", MANIFEST}
INSTALLED = {}   # this run: installed file (full path) -> its SHA-256


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def note(dst):
    """A file setup has just installed (for the manifest)."""
    try:
        INSTALLED[os.path.abspath(dst)] = sha(dst)
    except OSError:
        pass


def rel_to(path, runner):
    """`path` relative to the runner, or None when it cannot be: on another drive than the runner (vise.ini's
    plugins_dir or scripts_dir may name one). Such a file is never in the manifest, so setup never takes it out."""
    try:
        return os.path.relpath(path, runner)
    except ValueError:
        return None


def manifest_places(runner, plugins):
    """Setup's own places, relative to the runner and normcased: (the host's path, the mod folder's prefix, the scripts
    folder's prefix); the first two None when the plugins folder is on another drive than the runner."""
    plug = rel_to(plugins, runner)
    scripts = os.path.normcase(vise_ini(runner, "scripts_dir", "scripts"))
    if plug is None:
        return None, None, scripts + os.sep
    plug = os.path.normcase(plug)
    return os.path.join(plug, "hotcofvie.asi"), os.path.join(plug, "hotcofvie") + os.sep, scripts + os.sep


def manifest_place(rel, places):
    """True when `rel` (relative to the runner) is one of setup's own places and not one of the player's files."""
    r = os.path.normcase(os.path.normpath(rel))
    host, mod, scripts = places
    if os.path.isabs(r) or r.startswith(".."):
        return False
    if os.path.basename(r) in {os.path.normcase(n) for n in PLAYERS}:
        return False
    if host is not None and (r == host or r.startswith(mod)):
        return True
    if r.startswith(scripts):
        rest = r[len(scripts):]
        return ((os.sep not in rest and rest.startswith("hotcofvie") and rest.endswith(".luau"))
                or (rest.startswith(os.path.join("lib", "hotcofvie_")) and rest.endswith(".luau"))
                or rest.startswith(os.path.join("hotcofvie", "portraits") + os.sep)
                or rest.startswith(os.path.join("hotcofvie", "icons") + os.sep))   # (1.3.3) the phone tile's icons
    return False


def manifest_path(plugins):
    return os.path.join(plugins, "hotcofvie", MANIFEST)


def read_manifest(plugins):
    """{path relative to the runner: SHA-256} of the last install's manifest ({} when there is none)."""
    out = {}
    try:
        with open(manifest_path(plugins), encoding="utf-8") as f:
            for line in f:
                h, _sp, rel = line.rstrip("\r\n").partition(" ")
                if len(h) == 64 and rel and not line.startswith(";"):
                    out[rel] = h
    except OSError:
        pass
    return out


class Shipped:
    """What this version ships (normcased paths from the runner), and the places whose list could not be read: a path
    in such a place counts as shipped (nothing there is taken out)."""

    def __init__(self):
        self.paths, self.kept, self.notes = set(), [], []

    def keep(self, prefix, ext, why):
        """Every file under `prefix` (normcased, from the runner) ending in `ext` counts as shipped."""
        self.kept.append((prefix, ext))
        self.notes.append(why)

    def __contains__(self, rel):
        r = os.path.normcase(rel)
        return r in self.paths or any(r.startswith(p) and r.endswith(e) for p, e in self.kept)


def shipped_paths(runner, plugins):
    """Every file this version of setup installs (a Shipped: normcased, relative to the runner), whether made yet or
    not: an earlier install's file not in it is no longer shipped. A place whose source cannot be listed, or lists
    nothing (data\\packs not built, config\\ or scripts\\ unreadable), counts as wholly shipped, and says so."""
    mod, scripts = os.path.join(plugins, "hotcofvie"), os.path.join(runner, vise_ini(runner, "scripts_dir", "scripts"))
    def rel(p):   # normcased from the runner; None on another drive (never in the manifest: nothing to keep there)
        r = rel_to(p, runner)
        return None if r is None else os.path.normcase(r)
    got = Shipped()
    out = [os.path.join(plugins, "hotcofvie.asi"), os.path.join(mod, "hotcofvie_core.dll")]
    out += [os.path.join(mod, n) for n in ("catalogue_names.tsv", "named_outfits.tsv", "animations.tsv", "animations.html",
                                          "prop_names.tsv", "body_drawable_names.tsv")]
    out += [os.path.join(mod, "%s_%s.viap" % (s, k)) for s, _spec in SCENES for k in STAGE_PATCHES]
    out += [os.path.join(mod, "%s%s_%s.viap" % (s, "" if car == "sedan" else "_" + car, k))
            for car in CAR_BUILDS for s in CAR_SCENES for k in ("a", "b")]

    def listed(folder, test, dest, prefix, ext, what):
        """dest(name) for each name in `folder` that passes `test`; when the folder cannot be listed or none pass,
        the place (prefix, ext) is kept whole."""
        try:
            names = [n for n in os.listdir(folder) if test(n)]
        except OSError:
            names = []
        if not names:
            if rel(prefix) is not None:
                got.keep(rel(prefix) + os.sep, ext, "%s: not listed (%s), nothing there taken out" % (what, folder))
        return [dest(n) for n in names]
    out += listed(os.path.join(ROOT, "config"), lambda n: n.endswith(".ini"), lambda n: os.path.join(mod, n), mod, ".ini",
                  "the configuration files")
    out += listed(os.path.join(ROOT, "config", "body_presets"), lambda n: n.endswith(".ini"),
                  lambda n: os.path.join(mod, "body_presets", n), os.path.join(mod, "body_presets"), ".ini", "the body shapes' presets")
    out += listed(os.path.join(ROOT, "config", "lines"), lambda n: n.endswith(".ini"),
                  lambda n: os.path.join(mod, "lines", n), os.path.join(mod, "lines"), ".ini", "the lines people say")
    built = os.path.join(DATA, "packs")
    packs = listed(built, lambda n: os.path.isdir(os.path.join(built, n)), lambda n: n, os.path.join(mod, "packs"), "",
                   "the built scene packs")
    for pid in packs:
        try:
            out += [os.path.join(mod, "packs", pid, n) for n in os.listdir(os.path.join(built, pid))]
        except OSError:
            if rel(os.path.join(mod, "packs", pid)) is not None:
                got.keep(rel(os.path.join(mod, "packs", pid)) + os.sep, "", "scene pack %s: not listed, nothing taken out" % pid)
    source = os.path.join(ROOT, "scripts")
    out += listed(source, lambda n: n.endswith(".luau"), lambda n: os.path.join(scripts, n), scripts, ".luau",
                  "the scripts")
    out += listed(os.path.join(source, "lib"), lambda n: n.startswith("hotcofvie_") and n.endswith(".luau"),
                  lambda n: os.path.join(scripts, "lib", n), os.path.join(scripts, "lib"), ".luau", "the scripts' modules")
    out += [os.path.join(scripts, "hotcofvie", "icons", n) for n in PHONE_ICONS]   # (1.3.3) made at install
    out += listed(os.path.join(source, "hotcofvie", "portraits"), lambda n: True,
                  lambda n: os.path.join(scripts, "hotcofvie", "portraits", n), os.path.join(scripts, "hotcofvie", "portraits"),
                  "", "the portraits")
    got.paths = {r for r in (rel(p) for p in out) if r is not None}
    return got


def prune(runner, plugins, old, shipped, say=say):
    """Takes out what `old` (an earlier manifest) lists and `shipped` does not, in setup's places, unchanged since setup
    installed it. Returns the paths taken out (relative to the runner)."""
    places, removed = manifest_places(runner, plugins), []
    mine = {os.path.normcase(p) for p in INSTALLED}
    for why in getattr(shipped, "notes", []):
        say("  " + why)
    for rel, h in sorted(old.items()):
        if os.path.normcase(rel) in shipped or not manifest_place(rel, places):
            continue
        path = os.path.join(runner, rel)
        if not os.path.isfile(path):
            continue
        if os.path.normcase(os.path.abspath(path)) in mine:
            # installed by this very run, yet not in the shipped list: the two lists disagree (a setup bug); kept
            say("  %s: kept (installed just now, but not in setup's list of what it ships)" % rel)
            continue
        if sha(path) != h:
            say("  %s: kept (changed since setup installed it; no longer shipped)" % rel)
            continue
        try:
            os.remove(path)
        except PermissionError:
            say("  %s: IN USE (the game is running): not taken out" % rel)
            continue
        removed.append(rel)
        say("  %s: taken out (no longer shipped)" % rel)
        d = os.path.dirname(path)
        while d.startswith(os.path.join(plugins, "hotcofvie") + os.sep) and os.path.isdir(d) and not os.listdir(d):
            os.rmdir(d)
            d = os.path.dirname(d)
    return removed


def manifest_save(runner, plugins, shipped=None, say=say):
    """The manifest written again: the earlier one's files still there (and still shipped, with `shipped`: what is no
    longer shipped is pruned first) and this run's installs. Returns what was pruned."""
    old = read_manifest(plugins)
    removed = prune(runner, plugins, old, shipped, say) if shipped is not None else []
    places, new = manifest_places(runner, plugins), {}
    for rel, h in old.items():
        if rel not in removed and os.path.isfile(os.path.join(runner, rel)) and \
                (shipped is None or os.path.normcase(rel) in shipped):
            new[rel] = h
    away = 0
    for path, h in INSTALLED.items():
        rel = rel_to(path, runner)
        if rel is None:
            away += 1
        elif manifest_place(rel, places):
            new[rel] = h
    if away:
        say("  the install list leaves out %d file(s) on another drive than the runner (%s): setup never takes them out; "
            "uninstall leaves them (take them out by hand)" % (away, runner))
    m = manifest_path(plugins)
    if os.path.isdir(os.path.dirname(m)):
        version = re.search(r"project\(hot_cofvie VERSION ([\d.]+)", open(os.path.join(ROOT, "CMakeLists.txt"),
                                                                       encoding="utf-8").read())
        with open(m, "w", encoding="utf-8", newline="\n") as f:
            f.write("; Hot CofVIe %s: the files setup installed (SHA-256, path from the runner). Setup takes out what a "
                    "later version no longer ships; setup.cmd uninstall, what is listed.\n" % (version.group(1) if version
                                                                                         else "?"))
            for rel in sorted(new, key=str.lower):
                f.write("%s %s\n" % (new[rel], rel))
    return removed


def uninstall(runner, plugins, yes=False, say=say, ask=ask, interactive=None):
    """Takes out what the manifest lists, after showing the list and asking (or with yes): files changed since setup
    installed them and the player's own files stay, and are named."""
    step("Uninstalling Hot CofVIe from " + runner)
    old = read_manifest(plugins)
    if not old:
        say("  no manifest (%s): nothing taken out. An install made before 1.3.1 has none: run setup once, then "
            "uninstall." % manifest_path(plugins))
        return []
    places, go, kept = manifest_places(runner, plugins), [], []
    for rel, h in sorted(old.items(), key=lambda kv: kv[0].lower()):
        path = os.path.join(runner, rel)
        if not os.path.isfile(path) or not manifest_place(rel, places):
            continue
        (go if sha(path) == h else kept).append(rel)
    for rel in go:
        say("  " + rel)
    for rel in kept:
        say("  %s: kept (changed since setup installed it)" % rel)
    mod = os.path.join(plugins, "hotcofvie")
    yours = [n for n in sorted(PLAYERS - {MANIFEST}) if os.path.isfile(os.path.join(mod, n))]
    if yours:
        say("  yours, kept: %s" % ", ".join(yours))
    if not go:
        say("  nothing to take out")
        return []
    if not yes:
        if not (sys.stdin.isatty() if interactive is None else interactive):
            say("  not taken out: run 'setup.cmd uninstall' in a console and answer, or add --yes")
            return []
        if ask("Take out these %d file(s)? [y/N]: " % len(go)).lower() not in ("y", "yes"):
            say("  nothing taken out")
            return []
    removed = []
    for rel in go:
        try:
            os.remove(os.path.join(runner, rel))
            removed.append(rel)
        except PermissionError:
            say("  %s: IN USE (the game is running): close it and uninstall again" % rel)
    for d in sorted({os.path.dirname(os.path.join(runner, r)) for r in removed}, key=len, reverse=True):
        while d.startswith(mod + os.sep) and os.path.isdir(d) and not os.listdir(d):
            os.rmdir(d)
            d = os.path.dirname(d)
    for sub in ("portraits", "icons"):
        left = os.path.join(runner, vise_ini(runner, "scripts_dir", "scripts"), "hotcofvie", sub)
        if os.path.isdir(left) and not os.listdir(left):
            os.rmdir(left)
    if len(removed) == len(go):
        os.remove(manifest_path(plugins))
    say("  %d file(s) taken out%s" % (len(removed), "; your own files in %s stay" % mod if yours else ""))
    return removed


def copy(src, dst, what):
    try:
        shutil.copy2(src, dst)
        note(dst)
        say("  %s" % what)
    except PermissionError:
        same = os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src)
        say("  %s: %s" % (what, "in use and unchanged" if same else "IN USE (the game is running): close it and install again"))


def install(plugins, menu_key="F5", launcher_key="F8"):
    step("Installing into VISE's plugins folder " + plugins)
    mod = os.path.join(plugins, "hotcofvie")
    os.makedirs(mod, exist_ok=True)
    out = os.path.join(BUILD, "plugins")
    if not os.path.isfile(os.path.join(out, "hotcofvie_core.dll")):
        raise Fail("nothing built yet: run setup without a step name")
    copy(os.path.join(out, "hotcofvie.asi"), os.path.join(plugins, "hotcofvie.asi"), "hotcofvie.asi (the host)")
    copy(os.path.join(out, "hotcofvie_core.dll"), os.path.join(mod, "hotcofvie_core.dll"),
         "hotcofvie_core.dll (a running game reloads it by itself)")
    cfg = os.path.join(ROOT, "config")
    for n in sorted(os.listdir(cfg)):
        if not n.endswith(".ini"):
            continue
        if n in KEEP and os.path.exists(os.path.join(mod, n)):
            say("  %s: yours is kept" % n)
            continue
        copy(os.path.join(cfg, n), os.path.join(mod, n), n)
    presets = os.path.join(cfg, "body_presets")   # (1.3.3) the body shapes' presets (your own, under other names, stay)
    if os.path.isdir(presets):
        os.makedirs(os.path.join(mod, "body_presets"), exist_ok=True)
        for n in sorted(os.listdir(presets)):
            if n.endswith(".ini"):
                copy(os.path.join(presets, n), os.path.join(mod, "body_presets", n), "body_presets\\" + n)
    said = os.path.join(cfg, "lines")   # (1.3.3) the lines people say, one file per language (core_lines.inl)
    if os.path.isdir(said):
        os.makedirs(os.path.join(mod, "lines"), exist_ok=True)
        for n in sorted(os.listdir(said)):
            if n.endswith(".ini"):
                copy(os.path.join(said, n), os.path.join(mod, "lines", n), "lines\\" + n)
    catalogues = os.path.join(cfg, "catalogues")
    for n in ("catalogue_names.tsv", "named_outfits.tsv"):
        source = os.path.join(catalogues, n)
        if os.path.isfile(source):
            copy(source, os.path.join(mod, n), n)
    for n in ("animations.tsv", "animations.html", "prop_names.tsv", "body_drawable_names.tsv"):
        if os.path.isfile(os.path.join(DATA, n)):
            copy(os.path.join(DATA, n), os.path.join(mod, n), n)
    # tip_key (Order 26): the button of the mod's prompt lines (Tip for more, Pay for services, the car scene's start),
    # a pad button pressed on a pad as itself and on the keyboard as the key the runner's bindings.ini gives it
    # (DpadDown: Down on vodka's defaults); the owner's own choice in keys.ini is kept (an old key such as T still works)
    tip_key = "DpadDown"
    keys_ini = os.path.join(mod, "keys.ini")
    if os.path.isfile(keys_ini):
        for line in open(keys_ini, encoding="utf-8", errors="replace"):
            name, eq, value = line.partition("=")
            if eq and name.strip().lower() == "tip_key" and value.strip():
                tip_key = value.strip()
    with open(keys_ini, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("; Hot CofVIe's keys, written by setup (setup.cmd settings changes the menu key; --launcher-key the\n"
                "; launcher's). Keys others take: vodka F5 to F10 (F5 on-foot mode, F6 cursor lock, F8 auto-center, F10\n"
                "; settings), LarpCity F7, F9, F10, VISE Menu Insert or F4; setup picks keys free on your runner.\n"
                "; The menu: F1..F12\nmenu = %s\n" % menu_key)
        f.write("; The phone pages' launcher, with the phone out: F1..F12, Insert, Home or End\nlauncher = %s\n"
                % key_text(launcher_key))
        f.write("; The button of the mod's prompt lines (Tip for more, Pay for services, the car scene's start): a pad button\n"
                "; (A, B, X, Y, LB, RB, LS, RS, View, Menu, DpadUp, DpadDown, DpadLeft, DpadRight), pressed on the keyboard\n"
                "; as the key the runner's bindings.ini gives it; an old key (a letter, a digit or F1..F12) is still read\n"
                "tip_key = %s\n" % tip_key)
    say("  keys.ini (the menu opens with %s; the prompt lines' button: %s)" % (menu_key, tip_key))
    names = [s for s, _spec in SCENES] + CAR_SCENES
    patches = [n for n in sorted(os.listdir(DATA)) if n.endswith(".viap") and any(n.startswith(s + "_") for s in names)]
    for n in patches:
        shutil.copy2(os.path.join(DATA, n), os.path.join(mod, n))
        note(os.path.join(mod, n))
    say("  %d scene patches" % len(patches))
    install_packs(mod)


def where_installed(runner, plugins):
    """Two lines: the folder the mod went into and how to see that VISE has it."""
    say("\nHot CofVIe is in %s (hotcofvie.asi and the folder hotcofvie\\), the plugins folder of the VISE beside %s." % (plugins, runner))
    say("To check: start the game; the runner's Mods > VISE tab lists hotcofvie, and %s names it (a line "
        "'loaded plugin ...hotcofvie'; vise.ini's plugins_dir and the plugins folder listing show where VISE looks)."
        % os.path.join(runner, "vise.log"))


def install_packs(mod):
    """The built scene packs (data/packs/<id>/) into <mod folder>\\packs\\<id>\\, as built (a file no longer built goes);
    a pack setup installed whose build is gone goes too. Local packs (tools/scene_pack.py bvh: made = bvh) stay."""
    built, dest = os.path.join(DATA, "packs"), os.path.join(mod, "packs")
    ids = sorted(n for n in os.listdir(built) if os.path.isfile(os.path.join(built, n, "scenes.ini"))) if os.path.isdir(built) else []
    if os.path.isdir(dest):
        for n in os.listdir(dest):
            ini = os.path.join(dest, n, "scenes.ini")
            mine = os.path.isfile(ini) and "\nmade = setup" in open(ini, encoding="utf-8", errors="replace").read()
            if mine and n not in ids:
                shutil.rmtree(os.path.join(dest, n))
                say("  scene pack %s: taken out (no longer built)" % n)
    for n in ids:
        src, to = os.path.join(built, n), os.path.join(dest, n)
        os.makedirs(to, exist_ok=True)
        files = sorted(os.listdir(src))
        for old in os.listdir(to):
            if old not in files:
                os.remove(os.path.join(to, old))
        for f in files:
            shutil.copy2(os.path.join(src, f), os.path.join(to, f))
            note(os.path.join(to, f))
        scenes = open(os.path.join(src, "scenes.ini"), encoding="utf-8").read().count("\n[")
        say("  scene pack %s: %d scene(s)" % (n, scenes))


# Hot CofVIe up to 1.0.x ran on ScriptHook VI: <shvi>\plugins\hotcofvie.asi and <shvi>\hotcofvie\ (<shvi>: the game
# folder's shvi, a Larp folder's bin\shvi, or the folder setup.ini named). Your own files there, carried over:
CARRY = ("outfits.ini", "categories.ini", "hotcoffee_options.ini")


def retire_shvi(c, game, runner, plugins):
    """An old ScriptHook VI copy of the mod is switched off (its hotcofvie.asi renamed, nothing deleted), so it does
    not run beside this one, and your outfits and options in it are carried over where this install has none."""
    places = [os.path.join(game, "shvi"), os.path.join(runner, "shvi"), os.path.join(os.path.dirname(runner), "bin", "shvi")]
    if c.get("setup", "shvi", fallback=""):
        places.insert(0, c.get("setup", "shvi"))
    seen, mod = set(), os.path.join(plugins, "hotcofvie")
    for shvi in places:
        key = os.path.normcase(os.path.abspath(shvi))
        if key in seen or not os.path.isdir(shvi):
            continue
        seen.add(key)
        old_asi, old_mod = os.path.join(shvi, "plugins", "hotcofvie.asi"), os.path.join(shvi, "hotcofvie")
        carry = [n for n in CARRY if os.path.isfile(os.path.join(old_mod, n)) and not os.path.isfile(os.path.join(mod, n))]
        if not carry and not os.path.isfile(old_asi):
            continue
        step("Hot CofVIe 1.0.x on ScriptHook VI found in " + shvi)
        os.makedirs(mod, exist_ok=True)
        for n in carry:
            shutil.copy2(os.path.join(old_mod, n), os.path.join(mod, n))
            say("  %s: carried over" % n)
        if os.path.isfile(old_asi):
            try:
                os.replace(old_asi, old_asi + ".off")
                say("  its hotcofvie.asi is switched off (renamed hotcofvie.asi.off), so only this copy runs. Hot "
                    "CofVIe no longer needs ScriptHook VI: remove it when nothing else of yours uses it.")
            except PermissionError:
                raise Fail("%s is in use (the game is running): close the game and run setup again" % old_asi)


FONTS = ("segoeui.ttf", "segoeuib.ttf", "bahnschrift.ttf")   # config/ui.ini's faces


def install_fonts(runner):
    """The menu's fonts into VISE's scripts\\hotcofvie\\fonts\\ (the one folder VISE's overlay loads fonts from):
    Windows' own Segoe UI, Segoe UI Bold and Bahnschrift, copied from this PC's Fonts folder (no font is in git or
    downloaded). Fonts you put there and name in ui.ini are left alone."""
    fonts = os.path.join(runner, vise_ini(runner, "scripts_dir", "scripts"), "hotcofvie", "fonts")
    os.makedirs(fonts, exist_ok=True)
    win = os.path.join(os.environ.get("WINDIR") or os.environ.get("SystemRoot", ""), "Fonts")
    for n in FONTS:
        if os.path.isfile(os.path.join(win, n)):
            copy(os.path.join(win, n), os.path.join(fonts, n), "font " + n)
        else:
            say("  font %s: not in %s (that face draws in VISE's built-in font)" % (n, win))
    plugins = vise_plugins(runner)
    if plugins and not os.path.isfile(os.path.join(plugins, "vise-luau.asi")):
        say("  note: VISE's Luau plugin (plugins\\vise-luau.asi, part of VISE's own install) is not there: the "
            "mod's scripts (its phone pages, the club) do not run without it")


def install_scripts(runner):
    """The mod's VISE Luau scripts (scripts\\*.luau and scripts\\lib\\hotcofvie_*.luau) into VISE's scripts folder (vise.ini
    scripts_dir), as Encrypted's pull request #8 installs its scripts: the bridge to the mod, money, the people. VISE's
    Luau plugin (vise-luau.asi) runs them; without it they wait there."""
    source = os.path.join(ROOT, "scripts")
    scripts = os.path.join(runner, vise_ini(runner, "scripts_dir", "scripts"))
    for sub, pattern in (("", ".luau"), ("lib", ".luau")):
        folder = os.path.join(source, sub)
        if not os.path.isdir(folder):
            continue
        os.makedirs(os.path.join(scripts, sub), exist_ok=True)
        for n in sorted(os.listdir(folder)):
            if n.endswith(pattern) and (sub == "" or n.startswith("hotcofvie_")) and os.path.isfile(os.path.join(folder, n)):
                copy(os.path.join(folder, n), os.path.join(scripts, sub, n), os.path.join(sub, n) if sub else n)
    # the people's portraits, where the pages draw them from (vise.ui.draw_image reads under the scripts folder)
    portraits = os.path.join(source, "hotcofvie", "portraits")
    if os.path.isdir(portraits):
        os.makedirs(os.path.join(scripts, "hotcofvie", "portraits"), exist_ok=True)
        names = sorted(n for n in os.listdir(portraits) if n.lower().endswith(".jpg"))
        for n in names:
            shutil.copy2(os.path.join(portraits, n), os.path.join(scripts, "hotcofvie", "portraits", n))
            note(os.path.join(scripts, "hotcofvie", "portraits", n))
        say("  hotcofvie\\portraits: %d portrait(s)" % len(names))
    # (1.3.3) the phone tile's icons: made here (tools/make_phone_icons.py, original art: no PNG is in git)
    icons = os.path.join(scripts, "hotcofvie", "icons")
    os.makedirs(icons, exist_ok=True)
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import make_phone_icons
    for n in PHONE_ICONS:
        dst = os.path.join(icons, n)
        try:
            with open(dst, "wb") as f:
                f.write(make_phone_icons.make(n))
            note(dst)
        except PermissionError:
            say("  hotcofvie\\icons\\%s: IN USE (the game is running): close it and install again" % n)
    say("  hotcofvie\\icons: the phone tile's %d icons" % len(PHONE_ICONS))
    plugins = vise_plugins(runner)
    if plugins and not os.path.isfile(os.path.join(plugins, "vise-luau.asi")):
        say("  note: the scripts need VISE's Luau plugin (plugins\\vise-luau.asi, part of VISE's own install)")


def launch_found(runner):
    """What starts the game for this runner, found by itself: vodka's launcher beside vodka.exe, or LarpCity's
    series-x.cmd in the Larp folder (larp.exe is in its bin\\; series-s.cmd for a Series S profile: save it as
    launch = in setup.ini); None when neither is there."""
    if not runner:
        return None
    for p in (os.path.join(runner, "vodka-launcher.exe"), os.path.join(os.path.dirname(runner), "series-x.cmd"),
              os.path.join(runner, "series-x.cmd")):
        if os.path.isfile(p):
            return p
    return None


def launch(c):
    cmd = c.get("setup", "launch", fallback="")
    runner = c.get("setup", "runner", fallback="")
    if not cmd:
        cmd = launch_found(runner)
    if not cmd:
        cmd = ask("The command or file that starts your game (vodka-launcher.exe, or your Larp .cmd; Enter: none): ")
        if not cmd:
            say("No launch command saved; start the game as you usually do.")
            return
        c.set("setup", "launch", cmd)
        save(c)
    say("Starting: " + cmd)
    # a .cmd (LarpCity's series-x.cmd: its launcher's log, then a pause) in its own window, not in setup's
    own = getattr(subprocess, "CREATE_NEW_CONSOLE", 0) if cmd.lower().endswith((".cmd", ".bat")) else 0
    subprocess.Popen(cmd, shell=True, cwd=os.path.dirname(cmd) if os.path.isfile(cmd) else None, creationflags=own)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", nargs="?", default="all",
                    choices=["all", "full", "settings", "check", "data", "build", "install", "names", "animations",
                             "launch", "uninstall"])
    ap.add_argument("--game")
    ap.add_argument("--runner", help="the folder of vodka.exe (or larp.exe, or your Larp folder), VISE beside it")
    ap.add_argument("--menu-key", help="the key that opens the menu: F1..F12 (a free one on your runner unless chosen)")
    ap.add_argument("--launcher-key", help="the key that opens the phone pages with the phone out: F1..F12, Insert, "
                    "Home or End (a free one on your runner unless chosen)")
    ap.add_argument("--build", help=argparse.SUPPRESS)   # (Order 53) no longer a choice: taken and left unused
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--yes", action="store_true", help="uninstall without asking")
    ap.add_argument("--jobs", type=int, default=max(1, min(16, (os.cpu_count() or 4) - 2)))
    a = ap.parse_args()
    c = settings()
    try:
        if a.what == "launch":
            launch(c)
            return 0
        if a.what == "uninstall":   # (1.3.1) the runner only: no game, no checks
            runner = runner_folder(c, c.get("setup", "game", fallback=""), a.runner)
            uninstall(runner, os.path.join(runner, vise_ini(runner, "plugins_dir", "plugins")), a.yes)
            return 0
        game = game_folder(c, a.game)
        runner = runner_folder(c, game, a.runner)
        key, launcher = preferences(c, a, runner)
        if a.what in ("settings", "full"):   # full: the name of the one build before Order 53, still taken
            a.what = "all"
        cmake, plugins = check(game, runner)
        mod = a.what == "all"
        if mod or a.what == "data":
            data(game, a.force, a.jobs)
        if mod or a.what == "build":
            build(cmake, a.force)
        if mod or a.what == "install":
            retire_shvi(c, game, runner, plugins)
            install(plugins, key, launcher)
            install_fonts(runner)
            install_scripts(runner)
            manifest_save(runner, plugins, shipped_paths(runner, plugins))   # what is no longer shipped goes
            where_installed(runner, plugins)
        if mod:
            say("\nInstalled: the mod works now (%s opens the menu, Hot coffee is its first page; with the phone out %s opens "
                "the phone pages; 'setup.cmd launch' starts the game). The furniture names come next." % (key, key_text(launcher)))
        if mod or a.what == "names":
            names(game, a.force, a.jobs)
            install_names(plugins)
            manifest_save(runner, plugins)
        if mod or a.what == "animations":
            animations(game, a.force, a.jobs)
            install_animations(plugins)
            manifest_save(runner, plugins)
        if mod:
            say("\nDone. In the game: %s opens the menu, Hot coffee is its first page. 'setup.cmd launch' starts the game."
                % key)
        return 0
    except Fail as e:
        say("\nSETUP STOPPED: %s" % e)
        return 1
    except KeyboardInterrupt:
        say("\nstopped")
        return 1


if __name__ == "__main__":
    sys.exit(main())
