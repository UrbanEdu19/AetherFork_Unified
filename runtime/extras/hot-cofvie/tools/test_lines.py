"""The lines people say: config/lines/*.ini against the rules for every line (1.3.3, the lead's item I).

  python -I tools/test_lines.py

Reads each lines file the way the core does (plugin/core_lines.inl: `key = a | b | c`, `;` comments, [sections] only
for reading) and fails when:
- a line cannot be read, or a key is given twice;
- a variant is over 60 characters where a person says it (the scene, the offers, the texts), over 90 in the mod's own
  messages (the answers, refusals, payments: moved from the scripts with their wording), or names a placeholder other
  than {name} {call} {price} {n} {reason} {s};
- a scene moment lacks a line for a speaker who can have it (the start, near the peak, Together and the afterglow
  for jason, lucia, made and paid; his finish for jason, made and paid; her finish for lucia, made and paid; too early
  for jason and lucia, the player), or a street level has no offer;
- a variant uses a word the tone rules keep out (anything that reads as a minor, a threat or no choice).
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LINES = os.path.join(ROOT, "config", "lines")
MAX = 60          # what a person says
MAX_MESSAGE = 90  # the mod's own messages
SPOKEN = re.compile(r"^scene\.|\.offer\.|\.text\.")
PLACEHOLDERS = {"name", "call", "price", "n", "reason", "s"}
SPEAKERS = ("jason", "lucia", "made", "paid")
NEEDED = {
    "scene.start": SPEAKERS,
    "scene.peak": SPEAKERS,
    "scene.together": SPEAKERS,
    "scene.afterglow": SPEAKERS,
    "scene.finish.him": ("jason", "made", "paid"),
    "scene.finish.her": ("lucia", "made", "paid"),
    "scene.tooearly": ("jason", "lucia"),
    "street.offer": ("cheap", "street", "upscale"),
}
# the tone rules: nothing that reads as a minor, a threat or no choice (whole words, any case)
KEPT_OUT = re.compile(r"\b(teen|teens|kid|kids|child|children|minor|underage|schoolgirl|school|young girl|little girl|"
                      r"or else|no choice|you have to|you must|force you|make you)\b", re.I)


def parse(text):
    """-> ({key: [variants]}, [problems]) as the core reads the file"""
    table, bad = {}, []
    for n, raw in enumerate(text.splitlines(), 1):
        s = raw.strip().lstrip("﻿")
        if not s or s[0] in ";#[":
            continue
        if "=" not in s:
            bad.append("line %d: no '='" % n)
            continue
        key, rest = s.split("=", 1)
        key = key.strip().lower()
        if not key or " " in key:
            bad.append("line %d: not a key" % n)
            continue
        variants = [v.strip() for v in rest.split("|") if v.strip()]
        if not variants:
            bad.append("line %d: %s has no text" % (n, key))
        if key in table:
            bad.append("line %d: %s given twice" % (n, key))
        table[key] = variants
    return table, bad


def check(table):
    """-> [problems] of a read table against the rules"""
    bad = []
    for key, variants in sorted(table.items()):
        most = MAX if SPOKEN.search(key) else MAX_MESSAGE
        for v in variants:
            if len(v) > most:
                bad.append("%s: %d characters (%d at most): %s" % (key, len(v), most, v))
            for name in re.findall(r"\{(\w+)\}", v):
                if name not in PLACEHOLDERS:
                    bad.append("%s: an unknown placeholder {%s}" % (key, name))
            m = KEPT_OUT.search(v)
            if m:
                bad.append("%s: \"%s\" is kept out by the tone rules: %s" % (key, m.group(0), v))
    for key, kinds in NEEDED.items():
        for kind in kinds:
            if "%s.%s" % (key, kind) not in table and key not in table:
                bad.append("%s: no line for %s" % (key, kind))
    return bad


def main():
    fails = []
    files = sorted(glob.glob(os.path.join(LINES, "*.ini")))
    if not any(os.path.basename(f) == "en.ini" for f in files):
        fails.append("config/lines/en.ini is not there")
    for path in files:
        with open(path, encoding="utf-8") as f:
            table, bad = parse(f.read())
        for b in bad + check(table):
            fails.append("%s: %s" % (os.path.basename(path), b))
    # the checker itself: a long line, an unknown placeholder, a kept-out word, a missing speaker are each caught
    probe, _ = parse("scene.start.jason = %s\nscene.peak = Hi {who}\nstreet.offer = A school trip?\n" % ("x" * 61))
    caught = check(probe)
    for what in ("characters", "unknown placeholder", "kept out", "scene.start: no line for lucia"):
        if not any(what in c for c in caught):
            fails.append("the checker misses: %s" % what)
    for f in fails:
        print("FAIL " + f)
    print("lines test: %s (%d file(s))" % ("passed" if not fails else "FAILED (%d)" % len(fails), len(files)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
