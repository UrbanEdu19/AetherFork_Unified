"""The release check: every release goes through it before its tag (CONTRIBUTING.md, "Releasing").

One fresh clone, built once as a player builds it, and two starts of the game in which everything the mod does is
tried (tools/battery.py), on a stock runner with the VISE release the mod names (setup.py's VISE_TESTED; --latest: the
newest, to try one before raising VISE_TESTED to it):

  python -I tools/release_check.py --game <game folder> --runner <test runner> [--ref main] [--work <folder>] STEP

  prepare   that VISE release's runner bundle, downloaded from GitHub and checked against the release's SHA-256; the
            test runner's VISE replaced by it as its own installer (Install-VISE.cmd) lays it out, without its
            optional trainer; the mod's last install there goes. One fresh clone of --ref: <work>\\src.
  build     in that clone, setup.cmd as a player runs it, with its defaults (the menu key free on this runner): the
            one build setup makes (since Order 53, 2026-12-15: the mod, its scenes and packs, the furniture names and
            the animation library), its install checked.
  play      the game started twice (tools/battery.release_games) and the whole battery (tools/battery.py: its items,
            each waiting for the mod's own log line, a picture of each for the contact sheet). Then the game is
            stopped as a player stops it (Ctrl+C in its console, never killed).
            After a fix: `play --attach --only <items>` runs items again in a game left running (`play --keep`),
            without another start; their new results replace the old ones.
  looked    you looked over <work>\\shots.html, the pictures of every item: `looked --ok`, or `looked --bad "what"`.
            The log cannot see a "?" for a letter, a pair in the air or a camera in a wall; a person can, in a minute.
  report    <work>\\report.md: the build's checks, every item, the look-over. A release is tagged only when it says
            PASSED. `report --waive item="why"` (the owner's call) lets one item be (`looked`: what the look-over
            found), and says so in the report.
  status    does the last report still stand for --ref? The check stands for a payload: every file a player builds
            and runs. A commit that changes only the README, the docs or the check itself needs no new run.
  all       prepare, build, play, report: unattended, about a quarter of an hour; then look and `looked`.

A second runner (the mod supports vodka and LarpCity) costs one more game start, not another build: run the steps
with the other runner, its own --work, and `--from <the first work folder>` (prepare then takes that clone as built).

The test runner is a stock vodka folder or a stock LarpCity folder (its release zip, nothing else; VISE goes beside
the runner's exe: vodka.exe, or larp.exe in LarpCity's bin\\) with a save copied into its data\\ in which the other
story character is near the player at home. Keep that folder between releases, and a copy of its saves folder made
when the save was right (--save: put back before every start; the game saves by itself while it runs, so the save it
would continue drifts): the check's fixture. A battery.ini in that copy names the two places the battery plays in
with that save (open: level ground with nothing round it, for the scenes where the pair stand and every camera;
home: beside the bed; see tools/battery.py): the pair is moved there, so nothing is played where the save happens
to start (a balcony: the scenes squeezed between walls, the cameras in them). The game is started without its intro
video (the title's -skipToIIS, as the runners' launchers pass it). The game folder holds the game's files (setup reads
them; nothing is installed there). The runner must not be running for prepare and build. --data keeps what the
tools read out of the game's archives (model names, the animation catalogues: minutes of reading) between checks, for
as long as those tools and the archives are the same. Downloads: the VISE runner bundle only (GitHub's public API).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.request
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # battery (-I leaves the script's folder out)
import battery  # noqa: E402
from battery import say  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
API = "https://api.github.com/repos/letilav0/VISE/releases/"   # + "tags/<version>" or "latest"
# What a release's payload is not: a change to these alone leaves a passed check standing (`status`).
NOT_PAYLOAD = ("README.md", "CONTRIBUTING.md", "COMMUNITY_RULES.md", "CREDITS.md", "LICENSE", ".gitignore", ".gitattributes",
               "HotCofVIe.png", "images/", "docs/", "tools/release_check.py", "tools/battery.py", "tools/battery_selftest.py",
               "tools/check_repo.py")
# What setup reads out of the game's archives with these tools, kept between checks (--data) while both are the same.
READERS = ("tools/prop_names.py", "tools/anim_catalogue.py", "tools/rpf_walk.py", "third_party/mandy/tools")
READ_OUT = {"prop_names.tsv": ("levels.rpf", "packs.rpf", "pack/core_restofworld/core_restofworld.rpf", "pack/story000/story000.rpf"),
            "anim_catalogue.tsv": ("anim.rpf",),
            "anim_catalogue.story000.tsv": ("pack/story000/story000.rpf",)}


class Fail(Exception):
    pass


def git(args, cwd=ROOT):
    r = subprocess.run(["git"] + args, cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        raise Fail("git %s: %s" % (" ".join(args), r.stderr.strip()))
    return r.stdout


def state_path(work):
    return os.path.join(work, "state.json")


def load_state(work):
    p = state_path(work)
    return json.load(open(p, encoding="utf-8")) if os.path.isfile(p) else {}


def save_state(work, st):
    os.makedirs(work, exist_ok=True)
    with open(state_path(work), "w", encoding="utf-8") as f:
        json.dump(st, f, indent=1)


def pinned_vise(root=ROOT):
    """setup.py's VISE_TESTED: the VISE release this Hot CofVIe names (README links it)."""
    m = re.search(r'VISE_TESTED = "([^"]+)"', open(os.path.join(root, "setup.py"), encoding="utf-8").read())
    if not m:
        raise Fail("setup.py has no VISE_TESTED")
    return m.group(1)


def default_menu_key(clone, runner):
    """The menu key the clone's setup.py writes by default on this runner (Order 39: KEYS_DEFAULT, a key free on the
    runner: vodka F11, LarpCity F5); F5 for a setup.py from before."""
    text = open(os.path.join(clone, "setup.py"), encoding="utf-8").read()
    m = re.search(r'KEYS_DEFAULT = \{"vodka": \("(F\d+)", "[^"]+"\), "larp": \("(F\d+)"', text)
    if not m:
        return "F5"
    return m.group(2) if os.path.isfile(os.path.join(runner, "larp.exe")) else m.group(1)


def fingerprint(commit, cwd=ROOT):
    """A commit's payload: (a hash over every file of it a player builds and runs, {path: blob})."""
    files = {}
    for line in git(["ls-tree", "-r", commit], cwd).splitlines():
        meta, path = line.split("\t", 1)
        if not any(path == n or (n.endswith("/") and path.startswith(n)) for n in NOT_PAYLOAD):
            files[path] = meta.split()[2]
    h = hashlib.sha256("\n".join("%s %s" % (p, files[p]) for p in sorted(files)).encode("utf-8")).hexdigest()
    return h[:16], files


def fetch(url, timeout=60):
    req = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json", "User-Agent": "release-check"})
    return urllib.request.urlopen(req, timeout=timeout)


def runner_bundle(work, version):
    """A VISE release's Windows runner bundle (version: a tag, or "latest"), checked against the release's SHA-256
    (the asset's digest, else its SHA256SUMS.txt): (version, path, sha). A bundle already downloaded and whole is
    taken as it is (no network needed)."""
    dl = os.path.join(work, "download")
    os.makedirs(dl, exist_ok=True)
    note = os.path.join(dl, "bundle.json")
    had = json.load(open(note, encoding="utf-8")) if os.path.isfile(note) else {}
    if version != "latest" and had.get("version") == version and os.path.isfile(had.get("path", "")) and \
            hashlib.sha256(open(had["path"], "rb").read()).hexdigest() == had.get("sha256"):
        return had["version"], had["path"], had["sha256"]
    rel = json.load(fetch(API + ("latest" if version == "latest" else "tags/" + version)))
    assets = rel.get("assets", [])
    asset = next((a for a in assets if a["name"].startswith("VISE-Runner-Bundle-") and a["name"].endswith("-windows-x64.zip")), None)
    if not asset:
        raise Fail("VISE's release %s has no Windows runner bundle" % rel.get("tag_name"))
    want = (asset.get("digest") or "").replace("sha256:", "").lower()
    sums = next((a for a in assets if a["name"] == "SHA256SUMS.txt"), None)
    if not want and sums:
        for line in fetch(sums["browser_download_url"]).read().decode("utf-8", "replace").splitlines():
            parts = line.split()
            if len(parts) == 2 and parts[1].lstrip("*") == asset["name"]:
                want = parts[0].lower()
    if not want:
        raise Fail("the release gives no SHA-256 for %s: not downloading it unchecked" % asset["name"])
    path = os.path.join(dl, asset["name"])
    if not os.path.isfile(path) or hashlib.sha256(open(path, "rb").read()).hexdigest() != want:
        say("  downloading %s" % asset["browser_download_url"])
        with fetch(asset["browser_download_url"], 300) as r, open(path + ".part", "wb") as f:
            shutil.copyfileobj(r, f)
        os.replace(path + ".part", path)
    got = hashlib.sha256(open(path, "rb").read()).hexdigest()
    if got != want:
        raise Fail("%s: SHA-256 %s, the release says %s" % (asset["name"], got, want))
    with open(note, "w", encoding="utf-8") as f:
        json.dump({"version": rel.get("tag_name"), "path": path, "sha256": got}, f)
    return rel.get("tag_name"), path, got


# the vise.ini VISE's Install-VISE.cmd writes on a fresh install
VISE_INI = "[vise]\ntick_hz = 60\nlog_level = info\nenable_luau_watch = true\nenable_overlay = true\n\n[luau]\nmax_scripts = 32\n"
# What Install-VISE.cmd copies beside the runner (its payload: the bundle's root files and these folders), and the one
# piece it asks about, left out here: its trainer, which Hot CofVIe does not need.
VISE_FILES = ("xinput1_4.dll", "vise_core.dll", "ViceHook.dll", "vise-bundle.json")
VISE_DIRS = ("profiles", "plugins", "scripts", "mods", "tools")
VISE_TRAINER = "plugins/vise-menu.asi"
# What a test runner's last VISE (and Hot CofVIe) left that prepare clears first: VISE's own folders whole, and in
# scripts\ (vodka ships its own there) only VISE's and the mod's.
VISE_OLD_DIRS = ("profiles", "plugins", "mods", "tools", os.path.join("scripts", "lib"), os.path.join("scripts", "examples"),
                 os.path.join("scripts", "hotcofvie"))


def rmtree(d):
    shutil.rmtree(d, onerror=lambda f, p, e: (os.chmod(p, 0o666), f(p)))


def data_key(clone, game, name):
    """What a read-out file stands for: the tools that read it and the archives it is read from."""
    h = hashlib.sha256()
    for rel in READERS:
        p = os.path.join(clone, *rel.split("/"))
        for f in sorted([p] if os.path.isfile(p) else [os.path.join(p, n) for n in os.listdir(p) if n.endswith(".py")]):
            h.update(open(f, "rb").read())
    for rel in READ_OUT[name]:
        a = os.path.join(game, *rel.split("/"))
        h.update(("%s %s %d" % (rel, os.path.getsize(a), os.path.getmtime(a)) if os.path.isfile(a) else rel + " -").encode())
    return h.hexdigest()[:16]


def data_take(a, clone):
    """--data: the read-out files this clone's tools would make again from the same archives, put into its data\\."""
    took = []
    if not a.data:
        return took
    os.makedirs(os.path.join(clone, "data"), exist_ok=True)
    for name in READ_OUT:
        kept = os.path.join(a.data, "%s.%s" % (name, data_key(clone, a.game, name)))
        if os.path.isfile(kept):
            shutil.copyfile(kept, os.path.join(clone, "data", name))   # a new file time: setup takes it as made now
            took.append(name)
    return took


def data_keep(a, clone):
    if not a.data:
        return
    os.makedirs(a.data, exist_ok=True)
    for name in READ_OUT:
        src = os.path.join(clone, "data", name)
        kept = os.path.join(a.data, "%s.%s" % (name, data_key(clone, a.game, name)))
        if os.path.isfile(src) and not os.path.isfile(kept):
            for old in [n for n in os.listdir(a.data) if n.startswith(name + ".")]:
                os.remove(os.path.join(a.data, old))
            shutil.copyfile(src, kept)


def step_prepare(a, st):
    if battery.game_pids(a.runner):
        raise Fail("the test runner is running: close the game first (Ctrl+C in its console)")
    pinned = pinned_vise()
    say("== VISE %s" % ("(the latest)" if a.latest else pinned + " (setup.py's VISE_TESTED)"))
    ver, zpath, sha = runner_bundle(a.work, "latest" if a.latest else pinned)
    say("  %s, %s (SHA-256 %s... as the release says)" % (ver, os.path.basename(zpath), sha[:16]))
    say("  the test runner: %s in %s" % (a.exe, a.runner))
    for n in VISE_FILES + ("vise.ini",):
        if os.path.isfile(os.path.join(a.runner, n)):
            os.remove(os.path.join(a.runner, n))
    for d in VISE_OLD_DIRS:
        if os.path.isdir(os.path.join(a.runner, d)):
            rmtree(os.path.join(a.runner, d))
    copied = 0
    with zipfile.ZipFile(zpath) as z:
        for m in z.namelist():
            rel = m.split("/", 1)[1] if "/" in m else ""
            if m.endswith("/") or rel == VISE_TRAINER or not (rel in VISE_FILES or rel.split("/")[0] in VISE_DIRS and "/" in rel):
                continue
            dst = os.path.join(a.runner, *rel.split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with z.open(m) as src, open(dst, "wb") as out:
                shutil.copyfileobj(src, out)
            copied += 1
    with open(os.path.join(a.runner, "vise.ini"), "w", encoding="utf-8", newline="\n") as f:
        f.write(VISE_INI)
    os.makedirs(os.path.join(a.runner, "plugins"), exist_ok=True)
    luau = os.path.isfile(os.path.join(a.runner, "plugins", "vise-luau.asi"))
    say("  the test runner's VISE is %s as its installer lays it out, %d files, without the trainer (Luau: %s)"
        % (ver, copied, "yes" if luau else "NO"))
    if not luau:
        raise Fail("the bundle has no plugins/vise-luau.asi: the mod's scripts need it")
    if ver != pinned:
        say("  NOTE: setup.py's VISE_TESTED is %s; once this check passes with %s, set it (and README's link) to %s "
            "before tagging" % (pinned, ver, ver))
    for n in ("held", "shots"):
        if os.path.isdir(os.path.join(a.work, n)):
            rmtree(os.path.join(a.work, n))
    for n in ("battery.json", "battery.md", "shots.html", "report.md"):
        if os.path.isfile(os.path.join(a.work, n)):
            os.remove(os.path.join(a.work, n))
    st.clear()
    if a.from_work:
        first = load_state(a.from_work)
        if not first.get("build", {}).get("passed"):
            raise Fail("--from %s: no passed build there (run its prepare and build first)" % a.from_work)
        clone = first["clone"]
        say("== The clone another check built: %s" % clone)
        st.update({k: first[k] for k in ("ref", "head", "commit", "fingerprint", "source")})
        st["built_by"] = a.from_work
    else:
        say("== A fresh clone of %s" % a.ref)
        url = a.source or git(["remote", "get-url", "origin"]).strip()
        clone = os.path.join(a.work, "src")
        if os.path.isdir(clone):
            rmtree(clone)
        r = subprocess.run(["git", "clone", "-q", "-b", a.ref, url, clone], capture_output=True, text=True)
        if r.returncode:
            raise Fail("git clone %s %s: %s" % (url, a.ref, r.stderr.strip()))
        commit = git(["rev-parse", "HEAD"], clone).strip()
        st.update({"ref": a.ref, "head": git(["log", "--oneline", "-1"], clone).strip(), "commit": commit,
                   "fingerprint": fingerprint(commit, clone)[0], "source": url})
        took = data_take(a, clone)
        if took:
            say("  read out of the game's archives before, by these same tools (--data): %s" % ", ".join(took))
        st["data_reused"] = took
    say("  %s (payload %s)" % (st["head"], st["fingerprint"]))
    st.update({"clone": clone, "vise": ver, "zip": zpath, "sha256": sha, "runner": a.exe, "runner_dir": a.runner,
               "prepared": time.strftime("%Y-%m-%d %H:%M")})


def run_setup(clone, args, log):
    """setup.py in the clone, its output kept in `log`: (exit code, output, seconds)."""
    t0 = time.time()
    r = subprocess.run([sys.executable, "-u", "setup.py"] + args, cwd=clone, capture_output=True, text=True,
                       stdin=subprocess.DEVNULL)
    out = r.stdout + r.stderr
    with open(log, "w", encoding="utf-8") as f:
        f.write(out)
    return r.returncode, out, round(time.time() - t0)


def installed(runner):
    """What setup put into the runner: {path under the runner: SHA-256} (the mod's files; what the game writes
    there while it runs is left out)."""
    made = re.compile(r"^(hotcofvie\.log|cmd\.(txt|tmp)|hotcoffee_options\.ini|hud_dump\.txt|core-\d+-\d+\.dll|shots)$")
    out = {}
    for top in (os.path.join("plugins", "hotcofvie"), os.path.join("scripts", "hotcofvie")):
        for d, _dirs, files in os.walk(os.path.join(runner, top)):
            for n in files:
                rel = os.path.relpath(os.path.join(d, n), runner).replace("\\", "/")
                if not made.match(rel.split("/")[2] if rel.startswith("plugins/") else ""):
                    out[rel] = hashlib.sha256(open(os.path.join(d, n), "rb").read()).hexdigest()
    asi = os.path.join(runner, "plugins", "hotcofvie.asi")
    if os.path.isfile(asi):
        out["plugins/hotcofvie.asi"] = hashlib.sha256(open(asi, "rb").read()).hexdigest()
    return out


def repo_pack_scenes(clone):
    """The scenes of the clone's scene packs (packs/<id>/pack.ini: its [scene ...] sections)."""
    packs, n = os.path.join(clone, "packs"), 0
    for d in sorted(os.listdir(packs)) if os.path.isdir(packs) else []:
        ini = os.path.join(packs, d, "pack.ini")
        if os.path.isfile(ini):
            n += len(re.findall(r"(?m)^\s*\[scene ", open(ini, encoding="utf-8-sig", errors="replace").read()))
    return n


def installed_pack_scenes(mod):
    """The scenes setup installed from scene packs (<mod folder>\\packs\\<id>\\scenes.ini, made = setup)."""
    packs, n = os.path.join(mod, "packs"), 0
    for d in sorted(os.listdir(packs)) if os.path.isdir(packs) else []:
        ini = os.path.join(packs, d, "scenes.ini")
        text = open(ini, encoding="utf-8", errors="replace").read() if os.path.isfile(ini) else ""
        if re.search(r"(?m)^made = setup\s*$", text):
            n += len(re.findall(r"(?m)^\[", text))
    return n


def step_build(a, st):
    if "clone" not in st:
        raise Fail("run prepare first")
    if battery.game_pids(a.runner):
        raise Fail("the test runner is running: close the game first (Ctrl+C in its console)")
    clone, mod = st["clone"], os.path.join(a.runner, "plugins", "hotcofvie")
    scenes = len(re.findall(r'^\s+\("\w+", "', open(os.path.join(clone, "setup.py"), encoding="utf-8").read(), re.M))
    pack_scenes = repo_pack_scenes(clone)
    version = re.search(r'HOTCOFVIE_VERSION "([^"]+)"', open(os.path.join(clone, "plugin", "hotcofvie_core.cpp"),
                                                             encoding="utf-8").read()).group(1)
    held = os.path.join(a.work, "held")   # (the two builds' held files before Order 53)
    if os.path.isdir(held):
        rmtree(held)
    b = st["build"] = {"version": version, "passed": False}
    # (Order 53) one build, as a player makes it: setup's defaults in a fresh clone (the menu key free on this runner:
    # F11 on vodka, F5 on LarpCity since Order 39; F5 for a clone from before). A clone another runner's check built has
    # that runner's answers saved: the key is then named.
    first = default_menu_key(clone, a.runner)
    runs = (("setup", (["--menu-key", first] if st.get("built_by") else []), first),)
    for which, args, key in runs:
        say("== The %s build: setup.py %s" % (which, " ".join(args) or "(its defaults)"))
        code, out, secs = run_setup(clone, args + ["--game", a.game, "--runner", a.runner],
                                    os.path.join(a.work, "setup_%s.log" % which))
        lib = os.path.isfile(os.path.join(mod, "animations.tsv"))
        # (P6, 2026-12-15) the tools' own tests, on the clone setup just built (its data/ there)
        tools_log = os.path.join(a.work, "selftest_tools.log")
        try:   # a hung tool must not hang the check: 10 minutes at most (the quick tests take seconds)
            r = subprocess.run([sys.executable, "-I", os.path.join(clone, "tools", "selftest.py")], cwd=clone,
                               capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=600)
            tools_ok, tools_out = r.returncode == 0 and "selftests: passed" in r.stdout, r.stdout + r.stderr
        except subprocess.TimeoutExpired as e:
            tools_ok = False
            tools_out = (e.stdout.decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or "")) + \
                "\ntimed out after 600 s\n"
        with open(tools_log, "w", encoding="utf-8") as f:
            f.write(tools_out)
        checks = [
            ("setup ended well", code == 0 and "Done." in out),
            ("it found the test runner's VISE, overlay on", "[ok] VISE beside " in out and os.path.normcase(a.runner) in
             os.path.normcase(out) and "[ok] VISE's overlay is on" in out),
            ("the selftests passed", "100% tests passed" in out),
            ("the mod is installed", os.path.isfile(os.path.join(a.runner, "plugins", "hotcofvie.asi"))
             and os.path.isfile(os.path.join(mod, "hotcofvie_core.dll"))),
            ("the furniture names are installed", os.path.isfile(os.path.join(mod, "prop_names.tsv"))),
            ("the body detail names are installed", os.path.isfile(os.path.join(mod, "body_drawable_names.tsv"))),
            ("the menu key is %s (keys.ini)" % key, os.path.isfile(os.path.join(mod, "keys.ini"))
             and re.search(r"(?m)^menu = %s\s*$" % key, open(os.path.join(mod, "keys.ini"), encoding="utf-8").read())
             is not None),
            ("the scenes are installed (%d)" % scenes,
             len([n for n in os.listdir(mod) if n.endswith(".viap")]) >= 2 * scenes if os.path.isdir(mod) else False),
            ("the packs are installed (%d scenes)" % pack_scenes, installed_pack_scenes(mod) == pack_scenes),
            ("the animation library is installed", lib),
            ("the tools' selftests passed (%s)" % tools_log if tools_ok or "timed out after" not in tools_out
             else "the tools' selftests passed: TIMED OUT (%s)" % tools_log, tools_ok),
        ]
        for what, ok in checks:
            say("  [%s] %s" % ("ok" if ok else "!!", what))
        b[which] = {"seconds": secs, "checks": checks, "key": key, "passed": all(ok for _w, ok in checks)}
        say("  %d s" % secs)
        if not b[which]["passed"]:
            raise Fail("the build failed: see %s" % os.path.join(a.work, "setup_%s.log" % which))
        b["files"] = len(installed(a.runner))
    data_keep(a, clone)
    say("  %d files installed" % b["files"])
    b["passed"] = True


def step_play(a, st):
    if not st.get("build", {}).get("passed"):
        raise Fail("run build first")
    split = lambda s: [x.strip() for x in s.split(",") if x.strip()] if s else None  # noqa: E731
    if not a.attach:
        if battery.game_pids(a.runner):
            raise Fail("the test runner is running: close the game first (Ctrl+C in its console), or play --attach")
    # two games (battery.release_games: the club and what follows in a fresh game, the full run dying at the club about
    # one time in two); one with --one-game, --only or --attach
    games = [split(a.only)] if a.only or a.attach or a.one_game else battery.release_games()
    seconds = 0
    try:
        for k, only in enumerate(games):
            if len(games) > 1:
                say("== Game %d of %d: %s" % (k + 1, len(games), ", ".join(only)))
            doc = battery.battery(a.runner, a.exe, a.work, game=a.game, attach=a.attach,
                                  keep=a.attach or (a.keep and k == len(games) - 1),
                                  only=only, skip=None, version=st["build"]["version"],
                                  places={"open": a.open, "home": a.home},
                                  cache=a.cache, save=a.save,
                                  title="%s on %s" % (st["head"], a.exe))
            seconds += doc["facts"].get("seconds") or 0
    except battery.GameGone as e:
        raise Fail(str(e))
    st["play"] = {"at": time.strftime("%Y-%m-%d %H:%M"), "seconds": seconds, "games": len(games) if not a.only else
                  st.get("play", {}).get("games", 1),
                  "starts": st.get("play", {}).get("starts", 0) + (0 if a.attach else len(games))}
    st.pop("looked", None)   # new pictures: to be looked over again
    ran = split(a.only) or [it["id"] for it in battery.ITEMS]
    return battery.passed(doc, ran)


def step_looked(a, st):
    if not os.path.isfile(os.path.join(a.work, "shots.html")):
        raise Fail("no pictures yet: run play first")
    if not a.ok and not a.bad:
        raise Fail("looked --ok (nothing wrong in the pictures), or looked --bad \"what is wrong\" (once for each)")
    st["looked"] = {"at": time.strftime("%Y-%m-%d %H:%M"), "bad": a.bad or []}
    say("the look-over: %s" % ("nothing wrong" if not a.bad else "; ".join(a.bad)))


def verdict(st, doc):
    """(passed?, the reasons it did not)."""
    why = []
    if not st.get("build", {}).get("passed"):
        why.append("the build did not pass")
    waived = st.get("waived", {})
    have = {r["id"]: r for r in doc.get("items", [])}
    for it in battery.ITEMS:
        r = have.get(it["id"])
        if (not r or r["status"] != "ok") and it["id"] not in waived:
            why.append("%s: %s" % (it["id"], "not run" if not r else "%s (%s)" % (r["status"], r["why"])))
    if "looked" not in st:
        why.append("the pictures have not been looked over (shots.html, then: looked --ok)")
    elif st["looked"]["bad"] and "looked" not in waived:
        why.append("the look-over found: %s" % "; ".join(st["looked"]["bad"]))
    return not why, why


def step_report(a, st):
    for w in a.waive or []:
        item, _, reason = w.partition("=")
        if item not in [it["id"] for it in battery.ITEMS] + ["looked"] or not reason.strip():
            raise Fail("--waive item=\"why\": \"%s\" names no item (nor \"looked\", the look-over), or gives no reason" % w)
        st.setdefault("waived", {})[item] = reason.strip()
    path = os.path.join(a.work, "battery.json")
    doc = json.load(open(path, encoding="utf-8")) if os.path.isfile(path) else {"items": []}
    b = st.get("build", {})
    lines = ["# Release check: %s" % st.get("head", "?"), "",
             "- commit %s, payload %s (the check stands for every commit with this payload: `status`)"
             % (st.get("commit", "?")[:12], st.get("fingerprint", "?")),
             "- VISE: %s (runner bundle SHA-256 %s, as the release says; as its installer lays it out, without the "
             "trainer)" % (st.get("vise"), st.get("sha256", "")[:16]),
             "- prepared %s; test runner: %s (stock, nothing else); cloned from %s%s"
             % (st.get("prepared"), st.get("runner", "?"), st.get("source", "origin"),
                "; built by the check in %s" % st["built_by"] if st.get("built_by") else "")]
    p = st.get("play", {})
    if p.get("games", 1) > 1:
        a1, a2 = battery.release_games()
        lines.append("- played in %d games, as the check does since 2026-12-14: the full run died in the club about one "
                     "time in two (a GPU device removal, cause unknown; each game's runner stderr keeps what it said), "
                     "so the club and what follows play in a fresh game: first %s; then %s"
                     % (p["games"], ", ".join(a1), ", ".join(a2)))
    if doc.get("facts"):   # the battery's last game: what it ran with (the VISE ABI its host saw, the LARP_* names)
        lines.append("- " + battery.ran_with(doc["facts"]))
    lines.append("")
    lines.append("## The build (setup.cmd's defaults, one build)")
    if "setup" not in b:
        lines += ["not run", ""]
    else:
        lines.append("setup: %d s, %s files installed%s" % (b["setup"]["seconds"], b.get("files", "?"),
                                                           "; read out before, by the same tools: %s" % ", ".join(st["data_reused"])
                                                           if st.get("data_reused") else ""))
        lines += ["- [%s] %s" % ("x" if ok else " ", w) for w, ok in b["setup"]["checks"]]
        lines.append("")
    p = st.get("play", {})
    lines.append("## In the game: the battery (%s game start%s, %s s)" % (p.get("starts", 0), "" if p.get("starts") == 1 else "s",
                                                                       p.get("seconds", "?")))
    have = {r["id"]: r for r in doc.get("items", [])}
    waived = st.get("waived", {})
    for it in battery.ITEMS:
        r = have.get(it["id"])
        mark = "x" if r and r["status"] == "ok" else "~" if it["id"] in waived else " "
        lines.append("- [%s] **%s**: %s%s%s" % (mark, it["id"], it["title"],
                                                "" if r and r["status"] == "ok" else ": **%s**%s"
                                                % ((r["status"], ": " + r["why"]) if r else ("not run", "")),
                                                " (waived: %s)" % waived[it["id"]] if it["id"] in waived else ""))
        for n in (r or {}).get("notes", []):
            lines.append("  - %s" % n)
    lines.append("")
    lines.append("## The look-over (shots.html)")
    if "looked" not in st:
        lines.append("- [ ] not looked over yet")
    elif st["looked"]["bad"]:
        lines += ["- [%s] %s: %s" % ("~" if "looked" in waived else " ", st["looked"]["at"], x) for x in st["looked"]["bad"]]
        if "looked" in waived:
            lines.append("- waived: %s" % waived["looked"])
    else:
        lines.append("- [x] looked over %s: nothing wrong" % st["looked"]["at"])
    ok, why = verdict(st, doc)
    lines += ["", "**%s**" % ("PASSED: the release can be tagged" if ok else "NOT PASSED: do not tag yet")]
    lines += ["- %s" % w for w in why]
    st["passed"] = ok
    out = os.path.join(a.work, "report.md")
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    say("\n".join(lines))
    say("\n(%s)" % out)
    return 0 if ok else 1


def step_status(a, st):
    if not st.get("commit"):
        raise Fail("no check in %s yet" % a.work)
    commit = git(["rev-parse", a.ref]).strip()
    fp, files = fingerprint(commit)
    say("the check in %s: %s, payload %s: %s" % (a.work, st["head"], st["fingerprint"],
                                               "PASSED" if st.get("passed") else "not passed (see its report.md)"))
    if fp == st["fingerprint"]:
        say("%s (%s) has the same payload: the check stands for it%s" % (a.ref, commit[:12], "" if st.get("passed") else
                                                                     ", once it passes"))
        return 0 if st.get("passed") else 1
    try:
        _fp, old = fingerprint(st["commit"])
        diff = sorted(p for p in set(old) | set(files) if old.get(p) != files.get(p))
    except Fail:
        diff = ["(the checked commit is not in this repository)"]
    say("%s (%s) has another payload (%s): the check does not stand for it. Changed: %s" % (a.ref, commit[:12], fp, ", ".join(diff)))
    return 1


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "_ctrlc":
        battery.ctrl_c_helper(int(sys.argv[2]))
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("step", choices=["prepare", "build", "play", "looked", "report", "status", "all"])
    ap.add_argument("--game", help="the game folder")
    ap.add_argument("--runner", help="the test runner: a vodka folder (vodka.exe) or a LarpCity folder (larp.exe in its bin)")
    ap.add_argument("--ref", default="main")
    ap.add_argument("--work", default=os.path.join(ROOT, "..", "release-check"))
    ap.add_argument("--latest", action="store_true", help="prepare with the newest VISE instead of VISE_TESTED")
    ap.add_argument("--source", help="prepare: clone from this repository (a path or URL) instead of origin, e.g. "
                    "this clone while the forge cannot be reached; the report names it")
    ap.add_argument("--from", dest="from_work", help="prepare: the work folder of a check that built this --ref for "
                    "another runner: its clone is used as built (no second build)")
    ap.add_argument("--data", help="a folder that keeps what the tools read out of the game's archives between checks")
    ap.add_argument("--cache", help="play: the runner's shader cache folder (LARP_CACHE_DIR), e.g. your play LarpCity's "
                    "cache, so a fresh LarpCity does not build its own first")
    ap.add_argument("--save", help="play: a copy of the runner's saves folder (made when the save was right), put back "
                    "before the game starts: the game saves by itself, so the save it continues drifts. Its "
                    "battery.ini names the places the battery plays in (open, home)")
    ap.add_argument("--open", help="play: \"x y z [heading]\": open, level ground for the scenes where the pair stand "
                    "(wins over the save's battery.ini)")
    ap.add_argument("--home", help="play: \"x y z [heading]\": beside the bed, for the furniture scenes (wins over the "
                    "save's battery.ini)")
    ap.add_argument("--attach", action="store_true", help="play: in the game already running in the runner")
    ap.add_argument("--keep", action="store_true", help="play: leave the game running at the end")
    ap.add_argument("--only", help="play: only these items (a,b)")
    ap.add_argument("--one-game", action="store_true", help="play: the whole battery in one game (the check plays it in "
                    "two: the club and what follows in a fresh game; one game shows the club's crash when we want to "
                    "look at it)")
    ap.add_argument("--ok", action="store_true", help="looked: nothing wrong in the pictures")
    ap.add_argument("--bad", action="append", help="looked: what is wrong in them")
    ap.add_argument("--waive", action="append", help="report: item=\"why\" (the owner's call)")
    a = ap.parse_args()
    a.work = os.path.abspath(a.work)
    st = load_state(a.work)
    try:
        if a.step == "status":
            return step_status(a, st)
        if a.step == "looked":
            step_looked(a, st)
            save_state(a.work, st)
            return 0
        if a.step == "report":
            code = step_report(a, st)
            save_state(a.work, st)
            return code
        if not a.game or not a.runner:
            raise Fail("--game and --runner are needed for %s" % a.step)
        found = battery.runner_exe(os.path.abspath(a.runner))
        if not found:
            raise Fail("%s has no vodka.exe or larp.exe (nor its bin\\)" % a.runner)
        a.runner, a.exe = found
        a.game = os.path.abspath(a.game)
        played = True
        for name in ("prepare", "build", "play"):
            if a.step in (name, "all"):
                got = {"prepare": step_prepare, "build": step_build, "play": step_play}[name](a, st)
                played = got if name == "play" else played
                save_state(a.work, st)
        if a.step == "all":
            code = step_report(a, st)
            save_state(a.work, st)
            return code
        return 0 if played else 1
    except Fail as e:
        save_state(a.work, st)
        say("\nRELEASE CHECK STOPPED: %s" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
