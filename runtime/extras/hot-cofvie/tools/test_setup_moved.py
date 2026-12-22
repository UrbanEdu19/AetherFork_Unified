"""setup.py after the mod's folder was moved or renamed (1.3.2): no game, no build.
  python -I tools/test_setup_moved.py
A first setup leaves a CMake build folder whose cache names the folder it was made in; moved or renamed, CMake refuses
it ("CMakeCache.txt directory ... is different", "The source directory ... does not exist") and setup died in its
build step. setup.build_folder_problem now says why such a cache is not used (setup configures again from clean): made
at another path; not for the same path written another way (case, slashes); also made with another Visual Studio or
from a configure that did not finish (as before). And the scene data's stamps (data/stamps.json) are the same for a
moved copy: no scene is built again after a move.
"""
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
import setup  # noqa: E402

FAILS = []
GEN = "Visual Studio 17 2022"


def expect(ok, what):
    if not ok:
        FAILS.append(what)


def cache(folder, home, made, gen=GEN, project="hot_cofvie"):
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "CMakeCache.txt")
    with open(path, "w", encoding="utf-8") as f:
        f.write("# This is the CMakeCache file.\n// Name of generator.\n")
        if project:
            f.write("CMAKE_PROJECT_NAME:STATIC=%s\n" % project)
        f.write("CMAKE_CACHEFILE_DIR:INTERNAL=%s\nCMAKE_GENERATOR:INTERNAL=%s\nCMAKE_HOME_DIRECTORY:INTERNAL=%s\n"
                % (made.replace("\\", "/"), gen, home.replace("\\", "/")))
    return path


def main():
    with tempfile.TemporaryDirectory(prefix="hcv-moved-") as t:
        old, new = os.path.join(t, "Hot-CofVIe"), os.path.join(t, "Hot-CofVIe-renamed")
        # 1. made at the old path, read at the new one: configured again, the old path named
        c = cache(os.path.join(new, "build"), old, os.path.join(old, "build"))
        why = setup.build_folder_problem(c, new, os.path.join(new, "build"), GEN) or ""
        expect("moved or renamed" in why and os.path.normpath(os.path.join(old, "build")) in why,
               "a build folder made at another path was not recognised: %r" % why)
        # 2. only its home directory differs (the folder copied elsewhere with its build): recognised too
        c = cache(os.path.join(new, "build"), old, os.path.join(new, "build"))
        expect("moved or renamed" in (setup.build_folder_problem(c, new, os.path.join(new, "build"), GEN) or ""),
               "a cache whose source folder is elsewhere was not recognised")
        # 3. the same path written another way (drive letter's case, slashes): used as it is
        c = cache(os.path.join(new, "build"), new.upper(), os.path.join(new, "build").lower())
        expect(setup.build_folder_problem(c, new, os.path.join(new, "build"), GEN) is None,
               "the same path in another case or with other slashes counted as moved")
        # 4. as before: another Visual Studio, a configure that did not finish, no cache at all
        c = cache(os.path.join(new, "build"), new, os.path.join(new, "build"), gen="Visual Studio 16 2019")
        expect("made with Visual Studio 16 2019" in (setup.build_folder_problem(c, new, os.path.join(new, "build"), GEN) or ""),
               "a build folder of another Visual Studio was not recognised")
        c = cache(os.path.join(new, "build"), new, os.path.join(new, "build"), project=None)
        expect("did not finish" in (setup.build_folder_problem(c, new, os.path.join(new, "build"), GEN) or ""),
               "a configure that did not finish was not recognised")
        expect(setup.build_folder_problem(os.path.join(t, "none", "CMakeCache.txt"), new, os.path.join(new, "build"), GEN)
               is None, "no cache at all counted as a problem")
        # 5. the stamps of a moved copy: the same tool bytes and arguments under another folder give the same stamp
        keys = []
        real = setup.ROOT
        try:
            for here in (old, new):
                tool = os.path.join(here, "tools", "pose_builder.py")
                os.makedirs(os.path.dirname(tool), exist_ok=True)
                with open(tool, "w", encoding="utf-8") as f:
                    f.write("# the same bytes in both copies\n")
                setup.ROOT = here
                setup._hashes.clear()
                keys.append(setup.stamp_key([os.path.join(here, "tools", "pose_builder.py"), os.path.join(here, "data"),
                                             "missionary", "--at", "0.5"], [tool]))
        finally:
            setup.ROOT = real
            setup._hashes.clear()
        expect(keys[0] == keys[1], "a moved copy's stamp differs: every scene would be built again")
    for f in FAILS:
        print("  " + f)
    print("setup moved folder test: %s" % ("passed" if not FAILS else "FAILED (%d)" % len(FAILS)))
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
