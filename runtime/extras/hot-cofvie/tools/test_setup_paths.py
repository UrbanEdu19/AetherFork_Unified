"""setup.py's questions and its VISE check, on a made-up runner folder whose path has spaces (1.3.2): no game, no build.

  python -I tools/test_setup_paths.py

The answers a player can give to "which runner" and "your game folder": Enter, a number, the path with and without
quotes of either kind, a trailing backslash, trailing spaces, a path to vodka.exe itself (a dragged exe: the console
pastes it quoted), PowerShell's "& 'path'", a line copied from setup's own list ("1. path  (VISE installed)"). Also:
a '%' in a path (setup.ini raised ValueError), VISE v0.6.0's vise.ini without enable_overlay (VISE's default is on; the
check stopped setup before it installed anything), and the plugins folder VISE really reads (vise.ini's plugins_dir
only when it is a folder inside the runner folder).
"""
# selftest: setup's questions and VISE check with spaces in paths (tools/test_setup_paths.py)
import configparser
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


def touch(*parts):
    path = os.path.join(*parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").close()
    return path


def asked(answer, found):
    """The runner folder runner_folder() settles on when the player answers `answer` to its question."""
    left = [answer]
    setup.ask = lambda prompt: left.pop(0).strip().strip('"') if left else ""   # as ask() cleans it
    setup.runner_candidates = lambda game: found
    setup.save = lambda c: None
    c = configparser.ConfigParser(interpolation=None)
    c.add_section("setup")
    try:
        return setup.runner_folder(c, "", None)
    except setup.Fail:
        return None


def main():
    saved = (setup.ask, setup.runner_candidates, setup.save, setup.say)
    setup.say = lambda m="": None
    try:
        with tempfile.TemporaryDirectory(prefix="hcv paths & (test) ") as t:
            r1 = os.path.join(t, "gta 6 runtimes", "vodka-hotcofvie")
            r2 = os.path.join(t, "gta 6 runtimes", "vodka-other")
            exe = touch(r1, "vodka.exe")
            touch(r2, "vodka.exe")
            same = lambda a, b: a and os.path.normcase(a) == os.path.normcase(b)
            answers = {"Enter": ("", r1), "1": ("1", r1), "2": ("2", r2), "path": (r1, r1), "double quotes": ('"%s"' % r1, r1),
                       "single quotes": ("'%s'" % r1, r1), "trailing backslash": (r1 + "\\", r1),
                       "quoted, trailing backslash": ('"%s\\"' % r1, r1), "trailing spaces": (r1 + "   ", r1),
                       "path to vodka.exe": (exe, r1), "dragged exe, quoted": ('"%s"' % exe, r1),
                       "dragged exe, PowerShell": ("& '%s'" % exe, r1), "forward slashes": (r1.replace("\\", "/"), r1),
                       "list line copied": ("1. %s  (VISE installed)" % r1, r1),
                       "path with the tag": (r1 + "  (VISE installed)", r1)}
            for what, (answer, want) in answers.items():
                got = asked(answer, [r1, r2])
                expect(same(got, want), "the answer %r (%s) gave %r, not %r" % (answer, what, got, want))
            # a folder whose own name ends in a bracket is still itself
            r3 = os.path.join(t, "vodka (2)")
            touch(r3, "vodka.exe")
            expect(same(asked(r3, [r1, r2]), r3), "a folder named 'vodka (2)' was cut at its bracket")
            # the game folder: the folder, the exe, quoted
            g = os.path.join(t, "GTA VI")
            gexe = touch(g, "game_scarlett_master.exe")
            for a in (g, '"%s"' % g, '"%s"' % gexe, g + "\\"):
                expect(same(setup.game_from(a), g), "game answer %r gave %r" % (a, setup.game_from(a)))
            # a '%' in a saved path
            ini = os.path.join(t, "setup.ini")
            old = setup.INI
            try:
                setup.INI = ini
                setup.save = saved[2]
                c = setup.settings()
                c.set("setup", "runner", r"X:\100% runner")
                setup.save(c)
                expect(setup.settings().get("setup", "runner") == r"X:\100% runner", "a '%' in a path did not survive setup.ini")
            except ValueError as e:
                expect(False, "a '%%' in a path: %s" % e)
            finally:
                setup.INI = old
            # VISE v0.6.0's own vise.ini: no enable_overlay, and the plugins folder VISE reads
            for n in ("vise_core.dll", "xinput1_4.dll"):
                touch(r1, n)
            def ini_text(text):
                with open(os.path.join(r1, "vise.ini"), "w") as f:
                    f.write(text)
            ini_text("[vise]\ntick_hz = 60\ngame_tick = frame\nlog_level = info\nenable_luau_watch = true\n")
            expect(setup.vise_overlay(r1), "VISE 0.6.0's vise.ini (no enable_overlay) counted as overlay off")
            ini_text("[vise]\nenable_overlay = false\n")
            expect(not setup.vise_overlay(r1), "enable_overlay = false counted as on")
            ini_text("[vise]\nenable_overlay = 0\n")
            expect(not setup.vise_overlay(r1), "enable_overlay = 0 counted as on")
            # (review) as VISE reads it: a value it cannot read ("off") leaves its default (on since v0.5.0); a VISE before
            # v0.5.0 (its vise-bundle.json) with no line is off, as it was; true there is on
            ini_text("[vise]\nenable_overlay = off\n")
            expect(setup.vise_overlay(r1), "enable_overlay = off (not a value VISE reads) counted as off on VISE 0.5+")
            with open(os.path.join(r1, "vise-bundle.json"), "w") as f:
                f.write('{"version": "0.4.0"}')
            ini_text("[vise]\ntick_hz = 60\n")
            expect(not setup.vise_overlay(r1), "VISE 0.4.0 with no enable_overlay counted as on")
            ini_text("[vise]\nenable_overlay = true\n")
            expect(setup.vise_overlay(r1), "VISE 0.4.0 with enable_overlay = true counted as off")
            os.remove(os.path.join(r1, "vise-bundle.json"))
            plugins = os.path.join(r1, "plugins")
            for text, want in (("[vise]\ntick_hz = 60\n", "plugins"), ("[vise]\nplugins_dir = my plugins\n", "my plugins"),
                               ("[vise]\nplugins_dir = D:\\mods\\plugins\n", "plugins"), ("[vise]\nplugins_dir = ..\\x\n", "plugins"),
                               ("[vise]\nplugins_dir = a\nplugins_dir = D:\\b\n", "a"),
                               ("[luau]\nplugins_dir = no\n", "plugins"), ("[vise]\nplugins_dir = mods ; the folder\n", "mods")):
                ini_text(text)
                got = setup.vise_reads_plugins(r1)
                expect(same(got, os.path.join(r1, want)), "vise.ini %r: VISE reads %r, not %r" % (text, got, want))
            ini_text("[vise]\nplugins_dir = D:\\mods\\plugins\n")
            expect(not same(setup.vise_plugins(r1), setup.vise_reads_plugins(r1)),
                   "setup and VISE agree on a plugins folder VISE refuses")
            del plugins
    finally:
        setup.ask, setup.runner_candidates, setup.save, setup.say = saved
    if FAILS:
        print("setup paths test: FAILED")
        for f in FAILS:
            print("  " + f)
        return 1
    print("setup paths test: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
