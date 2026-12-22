"""Checks the files git tracks (and those staged for the next commit) against COMMUNITY_RULES.md:

- no game files or anything made from them (archives, models, animations, patches, exports, skeleton JSON);
- no binaries (executables, libraries, archives, images, video), and nothing that looks binary inside; the pictures
  allowed by name: the logo, the README's screenshots, the people's portraits (JPEGs in one folder, capped);
- nothing over 512 KB;
- no machine-specific paths (C:\\Users\\..., a drive path, /Users/...) or e-mail addresses in the files;
- every folder of third_party/ keeps its license and a README naming its source.
- a scene pack (packs/<id>/) holds pack.ini, README.md and a LICENSE file only, and passes
  `tools/scene_pack.py check`.
- the changelog's fragments (docs/changes/) are well formed, and the version being worked on has no assembled
  docs/CHANGELOG-<version>.md in git (`tools/changelog.py` writes it at release time).

Usage: python -I tools/check_repo.py      (exit code 1 when something breaks a rule)
As a pre-commit hook: put "python -I tools/check_repo.py" in .git/hooks/pre-commit.
"""
import importlib.util
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAX_BYTES = 512 * 1024

# Game formats (GTA VI, GTA V and their exports) and what the tools make from them.
GAME = {".rpf", ".ycd", ".ydr", ".ydd", ".yft", ".ytd", ".ymt", ".ymap", ".ytyp", ".ybn", ".ypt", ".awc", ".gxt2",
        ".ysc", ".ttpf", ".gfx", ".viap", ".bin", ".skel", ".mesh", ".oft", ".odr", ".odd", ".otd", ".dds", ".glb",
        ".json", ".tsv"}
# The game-sourced tables pull request #8 brought (wardrobe and outfit names): accepted in git for now,
# the owner's decision 2026-12-13, each still under the other rules (size, binary content, personal data). To do:
# build them at setup from the player's own game, as the furniture names are, and take them out of git.
GAME_OK = {"config/catalogues/catalogue_names.tsv", "config/catalogues/named_outfits.tsv"}
# Motion capture: not game data, but someone else's work under its own license; players download it themselves.
MOCAP = {".bvh", ".fbx"}
BINARY = {".dll", ".asi", ".exe", ".pdb", ".lib", ".obj", ".zip", ".7z", ".rar", ".jpg", ".jpeg", ".png", ".gif",
          ".bmp", ".mp4", ".webm", ".wav", ".ogg"}
PERSONAL = [
    (re.compile(r"[A-Za-z]:[\\/]Users[\\/]"), "a Windows user folder"),
    (re.compile(r"(?<![<\w])[A-Za-z]:[\\/](?![\\/])(?!<)[A-Za-z]"), "a drive path"),
    (re.compile(r"/Users/(?!<)"), "a user folder"),
    # a domain has no underscores and no second @ (GTA's animation names do: mini@prostitutes@sexnorm_veh.ycd)
    (re.compile(r"(?<![\w.@+-])[\w.+-]+@(?:[A-Za-z0-9-]+\.)+[A-Za-z]{2,}(?![\w@-])"), "an e-mail address"),
]
# The images the repository carries: the project's logo (the owner's own artwork), as it is, and the README's
# screenshots (the owner's own, 1280 wide JPEGs in images/, under SHOT_MAX bytes each).
LOGO = {"HotCofVIe.png"}
SHOT_MAX = 600 * 1024
# The people's portraits (Encrypted's, from pull request #8: "sourced from the game or AI generated from game assets",
# the owner 2026-12-13; the phone apps draw them): JPEGs only, directly in this one folder, each under PORTRAIT_MAX,
# all of them under PORTRAITS_MAX, with no EXIF or XMP block (where a camera or an editor writes who and where). Any
# other picture anywhere is still refused.
PORTRAITS = "scripts/hotcofvie/portraits/"
PORTRAIT_MAX = 320 * 1024
PORTRAITS_MAX = 8 * 1024 * 1024
# Scene packs (tools/scene_pack.py): packs/<id>/ holds pack.ini, README.md and a LICENSE file, nothing else (no
# patches, motion capture or pictures: setup builds a pack from the player's own game), and each pack passes
# `scene_pack.py check`.
PACK_FILE = re.compile(r"^packs/[^/]+/(pack\.ini|README\.md|LICENSE(\.md|\.txt)?)$")
# Text that names these on purpose (the rules themselves, license texts).
PERSONAL_OK = {"COMMUNITY_RULES.md", "LICENSE", "third_party/mandy/LICENSE", "plugin/sdk/LICENSE",
               "tools/check_repo.py"}


def jpeg_problem(path):
    """Why a portrait is not a plain JPEG ("" when it is): the JPEG start, and no APP1 (EXIF, XMP) before the image data."""
    data = open(path, "rb").read()
    if data[:3] != b"\xff\xd8\xff":
        return "not a JPEG"
    i = 2
    while i + 4 <= len(data) and data[i] == 0xFF:
        marker = data[i + 1]
        if marker == 0xDA:   # the image data starts: no more blocks to look at
            return ""
        if marker == 0xE1:
            return "carries an EXIF or XMP block (metadata): save it without"
        i += 2 + int.from_bytes(data[i + 2:i + 4], "big")
    return "its blocks do not read as a JPEG's"


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout


def main():
    files = set(git("ls-files", "-z").split("\0")) | set(git("diff", "--cached", "--name-only", "-z").split("\0"))
    files.discard("")
    problems = []
    portraits = 0
    for f in sorted(files):
        path = os.path.join(ROOT, f)
        if not os.path.isfile(path):
            continue  # staged for deletion
        ext = os.path.splitext(f)[1].lower()
        if f in LOGO:
            continue
        if f.startswith(PORTRAITS):
            size = os.path.getsize(path)
            portraits += size
            why = jpeg_problem(path) if ext == ".jpg" and "/" not in f[len(PORTRAITS):] else \
                "only .jpg files, directly in %s" % PORTRAITS
            if not why and size > PORTRAIT_MAX:
                why = "%d KB, over the %d KB a portrait may have" % (size // 1024, PORTRAIT_MAX // 1024)
            if why:
                problems.append("%s: a portrait: %s" % (f, why))
            continue
        if f.startswith("packs/") and not PACK_FILE.match(f):
            problems.append("%s: a scene pack holds pack.ini, README.md and a LICENSE file only (packs/<id>/; no "
                            "patches, motion capture or pictures)" % f)
            continue
        if f.startswith("images/") and ext == ".jpg" and "/" not in f[len("images/"):]:
            if os.path.getsize(path) > SHOT_MAX:
                problems.append("%s: a README screenshot over %d KB: make it smaller" % (f, SHOT_MAX // 1024))
            continue
        if ext in GAME and f not in GAME_OK:
            problems.append("%s: a game format or game-made data (%s): it belongs in data/, never in git" % (f, ext))
        if ext in MOCAP:
            problems.append("%s: motion capture (%s): someone else's work under its own license; it belongs in data/, "
                            "never in git (link to where it is offered)" % (f, ext))
        if ext in BINARY:
            problems.append("%s: a binary (%s): everything builds from source" % (f, ext))
        size = os.path.getsize(path)
        if size > MAX_BYTES:
            problems.append("%s: %d KB, over the 512 KB limit" % (f, size // 1024))
        with open(path, "rb") as fh:
            head = fh.read(8192)
        if b"\0" in head:
            problems.append("%s: has NUL bytes: binary content" % f)
            continue
        if f in PERSONAL_OK:
            continue
        text = open(path, encoding="utf-8", errors="replace").read()
        for n, line in enumerate(text.splitlines(), 1):
            for rx, what in PERSONAL:
                if rx.search(line):
                    problems.append("%s:%d: %s: %s" % (f, n, what, line.strip()[:100]))
    if portraits > PORTRAITS_MAX:
        problems.append("%s: %d KB in all, over the %d KB the portraits may have" % (PORTRAITS, portraits // 1024,
                                                                                 PORTRAITS_MAX // 1024))
    for d in sorted({f.split("/")[1] for f in files if f.startswith("third_party/") and f.count("/") >= 2}):
        names = {f.split("/")[2] for f in files if f.startswith("third_party/%s/" % d)}
        if not any(n.upper().startswith(("LICENSE", "COPYING")) for n in names):
            problems.append("third_party/%s: no license file" % d)
        if not any(n.upper().startswith("README") for n in names):
            problems.append("third_party/%s: no README naming the source" % d)
    packs = sorted({f.split("/")[1] for f in files if PACK_FILE.match(f)})
    if packs:
        r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "scene_pack.py"), "check"] +
                           [os.path.join(ROOT, "packs", p) for p in packs], capture_output=True, text=True)
        if r.returncode:
            problems.append(r.stdout.strip())
    # every native the plugin calls has its permanent id (plugin/core_native_ids.inl, made by tools/native_ids.py)
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "native_ids.py"), "--check"],
                       capture_output=True, text=True)
    if r.returncode:
        problems.append(r.stdout.strip())
    # the changelog's fragments well formed, its assembled file not in git (tools/changelog.py; loaded by its path: -I
    # keeps tools/ off the path)
    spec = importlib.util.spec_from_file_location("changelog", os.path.join(ROOT, "tools", "changelog.py"))
    changelog = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(changelog)
    problems.extend(changelog.check(ROOT, {f for f in files if os.path.isfile(os.path.join(ROOT, f))}))   # not staged deletions
    for p in problems:
        print(p)
    print("check_repo: %d file(s), %s" % (len(files), "%d problem(s)" % len(problems) if problems else "all good"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
