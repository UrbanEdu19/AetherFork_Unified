"""The tools' own tests in one run (P6 of the 2026-12-15 cleanup: these were run by no check).

  python -I tools/selftest.py              the quick ones, side by side (under a minute)
  python -I tools/selftest.py --battery    the battery's own test too (a few minutes)

Each test is one line: ok, FAILED (its last lines follow) or not tried (it needs setup's data/ and says so). Exit 1
when one failed. The release check runs it after setup's data step.
Then, optional, the VISE scripts' Luau syntax (scripts/*.luau and scripts/lib/*.luau through luau-compile, which the
game's own loader would otherwise be the first to run): the compiler from HOTCOFVIE_LUAU_COMPILE, else luau-compile on
PATH; without one, one "not tried" line (CONTRIBUTING.md says how to build it from the Luau source VISE fetches).
"""
import glob
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
# (what it checks, its command after the interpreter, the line it prints when it passed). Every tools/test_*.py is found
# by its name (sorted) and run with no arguments; it passes when it exits 0 and prints a line "... test: passed", and is
# not tried when it says "not tried" (it needs setup's data/). A line "# selftest: <label>" in it names it here (else its
# docstring's first words); "# selftest: no (why)" leaves it out (it needs arguments). The tools' own --selftest modes:
EXTRA = [
    ("the survey table (tools/survey_table.py)", ["survey_table.py", "--selftest"], "ok   survey table"),
    ("the car scenes' cabin (tools/car_build.py)", ["car_build.py", "--selftest"], "ok   the car scenes"),
]
PASSED = "test: passed"


def found_tests():
    """(label, [file], PASSED) for each tools/test_*.py not marked `# selftest: no`, in name order."""
    out = []
    for path in sorted(glob.glob(os.path.join(HERE, "test_*.py"))):
        with open(path, encoding="utf-8", errors="replace") as f:
            text = f.read()
        mark = re.search(r"(?m)^# selftest: (.+?)\s*$", text)
        if mark and re.match(r"no\b", mark.group(1)):
            continue
        name = os.path.basename(path)
        if mark:
            label = mark.group(1)
        else:
            doc = re.match(r'\s*"""(.*?)(?:\n|""")', text, re.S)
            first = re.split(r"[:(]", doc.group(1))[0].strip() if doc else ""
            label = "%s (tools/%s)" % (first or name, name)
        out.append((label, [name], PASSED))
    return out


BATTERY = ("the battery against its stand-in (tools/battery.py)", ["battery.py", "--selftest"], "battery selftest: passed")


def luau_compile():
    """The Luau compiler: HOTCOFVIE_LUAU_COMPILE when it names a file, else luau-compile on PATH; None when neither."""
    named = os.environ.get("HOTCOFVIE_LUAU_COMPILE", "")
    if named and os.path.isfile(named):
        return named
    return shutil.which("luau-compile")


def luau_syntax():
    """(passed or None when not tried, the line to print): every script compiled with --null (no output written)."""
    tool = luau_compile()
    scripts = sorted(glob.glob(os.path.join(ROOT, "scripts", "*.luau")) + glob.glob(os.path.join(ROOT, "scripts", "lib", "*.luau")))
    if not tool:
        return None, ("not tried  the scripts' Luau syntax: no luau-compile (HOTCOFVIE_LUAU_COMPILE or PATH; "
                      "CONTRIBUTING.md says how to build it)")
    bad = []
    for f in scripts:
        r = subprocess.run([tool, "--null", f], capture_output=True, text=True)
        if r.returncode:
            said = (r.stderr or r.stdout).strip().splitlines()
            bad.append("%s: %s" % (os.path.relpath(f, ROOT), said[-1] if said else "exit %d" % r.returncode))
    if bad:
        return False, "FAILED     the scripts' Luau syntax:\n" + "\n".join("           " + b for b in bad)
    return True, "ok         the scripts' Luau syntax (luau-compile, %d files)" % len(scripts)


def main():
    tests = sorted(EXTRA + found_tests()) + ([BATTERY] if "--battery" in sys.argv[1:] else [])
    for what, cmd, _ok in [t for t in tests if not os.path.isfile(os.path.join(HERE, t[1][0]))]:
        print("not tried  %s: not in this tree" % what)
    tests = [t for t in tests if os.path.isfile(os.path.join(HERE, t[1][0]))]
    t0 = time.time()
    running = [(what, ok, subprocess.Popen([sys.executable, "-I", os.path.join(HERE, cmd[0])] + cmd[1:], cwd=ROOT,
                                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT))
               for what, cmd, ok in tests]
    failed = 0
    for what, ok, proc in running:
        out = proc.communicate()[0].decode("utf-8", "replace")
        if proc.returncode == 0 and ok in out:
            print("ok         %s" % what)
        elif proc.returncode == 0 and "not tried" in out:
            print("not tried  %s: %s" % (what, next(l for l in out.splitlines() if "not tried" in l).strip()))
        else:
            failed += 1
            print("FAILED     %s (exit %d):" % (what, proc.returncode))
            print("\n".join("           " + l for l in out.strip().splitlines()[-12:]))
    passed, line = luau_syntax()
    print(line)
    failed += passed is False
    print("selftests: %s (%d test(s), %.0f s)" % ("passed" if not failed else "%d FAILED" % failed,
                                                  len(tests) + (passed is not None), time.time() - t0))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
