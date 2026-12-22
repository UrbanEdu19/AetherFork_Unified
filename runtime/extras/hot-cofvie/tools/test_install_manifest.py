"""setup.py's install manifest (1.3.1): prune and uninstall on a made-up runner folder, no game, no build.

  python -I tools/test_install_manifest.py

Each rule its case: prune takes out only what an earlier manifest lists and this version no longer ships (never by a
pattern); the player's files, files setup did not install and files changed since setup installed them stay; nothing
outside setup's places is touched, whatever the manifest says; uninstall shows the list and asks, takes nothing out
when the answer is no (or when it cannot ask), and keeps the same files as prune; a run's installs are written to
the manifest, fonts and the player's files never; a file this run installed is never taken out, even when the
shipped list forgets it; a place whose source cannot be listed (data\\packs not built, an empty config\\ or
scripts\\) counts as shipped whole. With setup's build and data in this tree, also a full install on a made-up runner:
every file it installs in setup's places is in the shipped list (the two lists agree), and a second identical
install takes out nothing.
"""
# selftest: setup's install manifest, prune and uninstall (tools/test_install_manifest.py)
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
import setup  # noqa: E402

FAILS = []


def expect(ok, what):
    if not ok:
        FAILS.append(what)


def make(runner, rel, text="x"):
    path = os.path.join(runner, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return path


def runner_with_files(t):
    runner = os.path.join(t, "runner")
    files = {
        # setup's, listed in the earlier manifest below
        "plugins\\hotcofvie.asi": "host", "plugins\\hotcofvie\\hotcofvie_core.dll": "core",
        "plugins\\hotcofvie\\hotcoffee.ini": "scenes", "plugins\\hotcofvie\\cowgirl1_a.viap": "p1",
        "plugins\\hotcofvie\\gone1_a.viap": "old scene", "plugins\\hotcofvie\\dropped.ini": "old ini",
        "scripts\\hotcofvie.luau": "script", "scripts\\lib\\hotcofvie_gone.luau": "old module",
        "plugins\\hotcofvie\\packs\\oldpack\\oldpack_1_a.viap": "old pack",
        # the player's and others', never setup's to take
        "plugins\\hotcofvie\\keys.ini": "menu = F11", "plugins\\hotcofvie\\outfits.ini": "mine",
        "plugins\\hotcofvie\\hotcoffee_options.ini": "auto=1", "plugins\\hotcofvie\\my1_a.viap": "my own scene",
        "scripts\\lib\\other_mod.luau": "another mod", "scripts\\hotcofvie\\fonts\\segoeui.ttf": "font",
        "plugins\\other.asi": "another plugin", "outside.txt": "not in the mod",
    }
    for rel, text in files.items():
        make(runner, rel, text)
    return runner, os.path.join(runner, "plugins"), files


def manifest_of(runner, rels):
    return {rel: setup.sha(os.path.join(runner, rel)) for rel in rels}


def main():
    with tempfile.TemporaryDirectory(prefix="hcv-manifest-") as t:
        # 1. prune: only what the earlier manifest lists and is no longer shipped
        runner, plugins, files = runner_with_files(t)
        listed = ["plugins\\hotcofvie.asi", "plugins\\hotcofvie\\hotcofvie_core.dll", "plugins\\hotcofvie\\hotcoffee.ini",
                  "plugins\\hotcofvie\\cowgirl1_a.viap", "plugins\\hotcofvie\\gone1_a.viap",
                  "plugins\\hotcofvie\\dropped.ini", "scripts\\hotcofvie.luau", "scripts\\lib\\hotcofvie_gone.luau",
                  "plugins\\hotcofvie\\packs\\oldpack\\oldpack_1_a.viap",
                  # entries no manifest of setup's would have: never acted on
                  "plugins\\hotcofvie\\keys.ini", "plugins\\hotcofvie\\outfits.ini", "outside.txt", "plugins\\other.asi",
                  "..\\escape.txt", "scripts\\hotcofvie\\fonts\\segoeui.ttf"]
        old = manifest_of(runner, [r for r in listed if os.path.isfile(os.path.join(runner, r))])
        old["..\\escape.txt"] = "0" * 64
        make(runner, "plugins\\hotcofvie\\dropped.ini", "the player's edit")   # changed after setup installed it
        shipped = {os.path.normcase(r) for r in ("plugins\\hotcofvie.asi", "plugins\\hotcofvie\\hotcofvie_core.dll",
                                                 "plugins\\hotcofvie\\hotcoffee.ini", "plugins\\hotcofvie\\cowgirl1_a.viap",
                                                 "scripts\\hotcofvie.luau")}
        said = []
        removed = setup.prune(runner, plugins, old, shipped, say=said.append)
        want = {"plugins\\hotcofvie\\gone1_a.viap", "scripts\\lib\\hotcofvie_gone.luau",
                "plugins\\hotcofvie\\packs\\oldpack\\oldpack_1_a.viap"}
        expect(set(removed) == want, "prune took out %s, not %s" % (sorted(removed), sorted(want)))
        for rel in files:
            if rel not in want:
                expect(os.path.isfile(os.path.join(runner, rel)), "prune took out %s" % rel)
        expect(not os.path.isdir(os.path.join(runner, "plugins\\hotcofvie\\packs\\oldpack")), "an emptied pack folder stayed")
        expect(any("dropped.ini: kept (changed" in l for l in said), "the changed file was not named: %s" % said)

        # 1b. a file this run installed is never taken out, even when the shipped list forgets it
        runner2, plugins2, _f = runner_with_files(os.path.join(t, "b"))
        old2 = manifest_of(runner2, ["plugins\\hotcofvie\\gone1_a.viap", "scripts\\lib\\hotcofvie_gone.luau"])
        setup.INSTALLED.clear()
        setup.note(os.path.join(runner2, "plugins\\hotcofvie\\gone1_a.viap"))
        said = []
        removed = setup.prune(runner2, plugins2, old2, set(), say=said.append)
        expect(removed == ["scripts\\lib\\hotcofvie_gone.luau"], "prune with a just-installed file: %s" % removed)
        expect(os.path.isfile(os.path.join(runner2, "plugins\\hotcofvie\\gone1_a.viap")),
               "prune took out a file this run installed")
        expect(any("installed just now" in l for l in said), "the just-installed file was not named: %s" % said)
        setup.INSTALLED.clear()

        # 1c. a source that cannot be listed: its place counts as shipped whole
        empty = os.path.join(t, "empty")
        os.makedirs(empty)
        root, data = setup.ROOT, setup.DATA
        try:
            setup.ROOT, setup.DATA = empty, os.path.join(empty, "data")
            got = setup.shipped_paths(runner, plugins)
        finally:
            setup.ROOT, setup.DATA = root, data
        for rel in ("plugins\\hotcofvie\\packs\\somepack\\somepack_1_a.viap", "plugins\\hotcofvie\\new.ini",
                    "plugins\\hotcofvie\\body_presets\\mine.ini", "plugins\\hotcofvie\\lines\\en.ini",
                    "scripts\\hotcofvie.luau", "scripts\\lib\\hotcofvie_x.luau", "scripts\\hotcofvie\\portraits\\a.jpg",
                    "scripts\\hotcofvie\\icons\\hotcofvie.png", "scripts\\hotcofvie\\icons\\market.png"):   # (1.3.3) icons made at install
            expect(rel in got, "%s counts as no longer shipped when its source cannot be listed" % rel)
        places = setup.manifest_places(runner, plugins)
        expect(setup.manifest_place("scripts\\hotcofvie\\icons\\palmline.png", places), "the phone icons are not setup's place")
        expect("plugins\\hotcofvie\\gone1_a.viap" not in got, "an unlisted scene patch counts as shipped")
        expect(len(got.notes) == 7, "the places not listed were not said: %s" % got.notes)   # (1.3.3) + body_presets, the lines
        old3 = {"plugins\\hotcofvie\\packs\\p\\p_1_a.viap": "1" * 64}
        make(runner, "plugins\\hotcofvie\\packs\\p\\p_1_a.viap", "pack")
        old3 = manifest_of(runner, list(old3))
        expect(setup.prune(runner, plugins, old3, got, say=lambda *_a: None) == [],
               "a pack file went while data\\packs could not be listed")

        # 2. a run's installs into the manifest: setup's places only (no fonts, no player's files)
        setup.INSTALLED.clear()
        for rel in ("plugins\\hotcofvie\\cowgirl1_a.viap", "plugins\\hotcofvie\\hotcoffee.ini",
                    "scripts\\hotcofvie\\fonts\\segoeui.ttf",
                    "plugins\\hotcofvie\\keys.ini", "scripts\\hotcofvie.luau"):
            setup.note(os.path.join(runner, rel))
        setup.manifest_save(runner, plugins, shipped, say=lambda *_a: None)
        saved = setup.read_manifest(plugins)
        expect("plugins\\hotcofvie\\cowgirl1_a.viap" in saved and "scripts\\hotcofvie.luau" in saved,
               "the run's installs are not in the manifest: %s" % sorted(saved))
        expect(not any(k.endswith(("segoeui.ttf", "keys.ini", "outfits.ini", "escape.txt", "other.asi")) for k in saved),
               "the manifest lists a file not setup's: %s" % sorted(saved))
        expect("plugins\\hotcofvie\\dropped.ini" not in saved, "a changed, no longer shipped file is still listed")

        # 3. uninstall: shows the list and asks; no answer or no: nothing taken out
        make(runner, "plugins\\hotcofvie\\hotcoffee.ini", "the player's edit")   # an edit after the install
        before = {rel for rel in files if os.path.isfile(os.path.join(runner, rel))}
        said = []
        got = setup.uninstall(runner, plugins, say=said.append, ask=lambda _q: "", interactive=True)
        expect(got == [] and all(os.path.isfile(os.path.join(runner, r)) for r in before), "uninstall took out files on no")
        expect(any(l.strip() == "plugins\\hotcofvie\\cowgirl1_a.viap" for l in said), "uninstall did not list the files")
        got = setup.uninstall(runner, plugins, say=lambda *_a: None, interactive=False)
        expect(got == [], "uninstall took out files without asking (no console)")

        # 4. uninstall, yes: what the manifest lists, unchanged; the rest stays
        said = []
        got = setup.uninstall(runner, plugins, say=said.append, ask=lambda _q: "y", interactive=True)
        listed_now = set(saved) - {"plugins\\hotcofvie\\hotcoffee.ini"}
        expect(set(got) == {r for r in listed_now if r in before}, "uninstall took out %s" % sorted(got))
        for rel in ("plugins\\hotcofvie\\hotcoffee.ini", "plugins\\hotcofvie\\keys.ini", "plugins\\hotcofvie\\outfits.ini",
                    "plugins\\hotcofvie\\hotcoffee_options.ini", "plugins\\hotcofvie\\my1_a.viap",
                    "scripts\\lib\\other_mod.luau", "scripts\\hotcofvie\\fonts\\segoeui.ttf", "plugins\\other.asi",
                    "outside.txt", "plugins\\hotcofvie\\dropped.ini"):
            expect(os.path.isfile(os.path.join(runner, rel)), "uninstall took out %s" % rel)
        expect(any("hotcoffee.ini: kept (changed" in l for l in said), "the edited hotcoffee.ini was not named")
        expect(any("yours, kept" in l and "keys.ini" in l for l in said), "the player's files were not named")

        # 5. no manifest: nothing
        said = []
        expect(setup.uninstall(runner, plugins, say=said.append, ask=lambda _q: "y", interactive=True) == [],
               "uninstall without a manifest took out files")
        expect(any("no manifest" in l for l in said), "uninstall without a manifest did not say so")
        # 6. (review 2026-12-15) the plugins folder on another drive than the runner (vise.ini's plugins_dir): no error
        # (os.path.relpath raises ValueError there), such files left out of the manifest with a line saying so
        other = os.path.join(t, "otherdrive")
        real = os.path.relpath

        def relpath(p, start=os.curdir):
            if os.path.normcase(os.path.abspath(p)).startswith(os.path.normcase(other)) != \
                    os.path.normcase(os.path.abspath(start)).startswith(os.path.normcase(other)):
                raise ValueError("path is on mount 'X:', start on mount 'C:'")
            return real(p, start)
        runner2, plugins2 = os.path.join(t, "runner2"), os.path.join(other, "plugins")
        core = make(plugins2, "hotcofvie\\hotcofvie_core.dll", "core")
        script = make(runner2, "scripts\\hotcofvie.luau", "script")
        said, setup.os.path.relpath = [], relpath
        try:
            setup.INSTALLED.clear()
            setup.INSTALLED[os.path.abspath(core)] = setup.sha(core)
            setup.INSTALLED[os.path.abspath(script)] = setup.sha(script)
            shipped = setup.shipped_paths(runner2, plugins2)
            setup.manifest_save(runner2, plugins2, shipped, say=said.append)
            listed = setup.read_manifest(plugins2)
            expect(list(listed) == ["scripts\\hotcofvie.luau"], "another drive: the manifest lists %s" % sorted(listed))
            expect(any("another drive" in l and "1 file(s)" in l for l in said), "another drive: no line said so (%s)" % said)
        except ValueError as e:
            expect(False, "another drive: %s" % e)
        finally:
            setup.os.path.relpath = real
            setup.INSTALLED.clear()
    full = full_install()
    for f in FAILS:
        print("  " + f)
    print("install manifest test: %s%s" % ("passed" if not FAILS else "FAILED (%d)" % len(FAILS), full))
    return 1 if FAILS else 0


def full_install():
    """With setup's build and data here: a real install (twice) into a made-up runner. "" when run, else a note."""
    if not (os.path.isfile(os.path.join(setup.BUILD, "plugins", "hotcofvie_core.dll"))
            and os.path.isfile(os.path.join(setup.DATA, "cowgirl1_a.viap"))):
        return " (the full install not tried: it needs setup's build and data in this tree)"
    quiet, said = setup.say, []
    with tempfile.TemporaryDirectory(prefix="hcv-install-") as t:
        runner = os.path.join(t, "runner")
        plugins = os.path.join(runner, "plugins")
        os.makedirs(plugins)
        try:
            setup.say = said.append
            removed = []
            for run in (1, 2):
                setup.INSTALLED.clear()
                setup.install(plugins, "F11", "F12")
                setup.install_fonts(runner)
                setup.install_scripts(runner)
                shipped = setup.shipped_paths(runner, plugins)
                if run == 1:
                    places = setup.manifest_places(runner, plugins)
                    for path in setup.INSTALLED:
                        rel = os.path.relpath(path, runner)
                        if setup.manifest_place(rel, places):
                            expect(os.path.normcase(rel) in shipped.paths,
                                   "installed but not in the shipped list (the lists disagree): %s" % rel)
                    expect(not shipped.notes, "a place of the shipped list was not listed: %s" % shipped.notes)
                removed += setup.manifest_save(runner, plugins, shipped, say=said.append)
                setup.install_names(plugins)
                setup.install_animations(plugins)
                removed += setup.manifest_save(runner, plugins, say=said.append)
            expect(removed == [], "an identical install took out %s" % removed)
            expect(len(setup.read_manifest(plugins)) > 100, "the manifest of a full install is short: %d"
                   % len(setup.read_manifest(plugins)))
        finally:
            setup.say = quiet
            setup.INSTALLED.clear()
    return ""


if __name__ == "__main__":
    sys.exit(main())
