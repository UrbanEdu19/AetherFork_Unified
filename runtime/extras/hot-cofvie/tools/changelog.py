"""Assembles a version's changelog from docs/changes/, one small file per change, so branches worked on side by side
never edit the same lines. The assembled docs/CHANGELOG-<version>.md is not kept in the tree while the version is being
worked on (two branches would both regenerate it, and conflict in it): it is written at release time (--write).

docs/changes/_head.md: a `version: <version>` line (the version assembled when none is asked: the next dot), one
    `section: <name>` line per section in the order the changelog shows them, a blank line, then the changelog's title
    and introduction (put at its top as they are; `{version}` there is the version assembled).
docs/changes/<topic>.md: one change. Its first lines: `section: <name>` (one of _head.md's) and `version: <x.y.z>` (the
    dot it is planned for: stage takes the next dot, a later one waits); the rest is the entry itself, a Markdown list
    item: `- **What changed** (`branch`): what it does for the player ... seen in the game or not.`
    Within a section the entries follow their files' names.

Usage: python -I tools/changelog.py [--version x.y.z]          prints that version's changelog as it stands (default:
                                                               _head.md's version)
       python -I tools/changelog.py [--version x.y.z] --write  writes docs/CHANGELOG-<version>.md (at release time:
                                                               then that version's fragments go)
       python -I tools/changelog.py --check  exit code 1 when a fragment or _head.md is not well formed (check_repo
                                             runs the same check, and refuses the current version's assembled file in git)
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHANGES = os.path.join(ROOT, "docs", "changes")


def _read(path):
    with open(path, encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n")


VERSION = re.compile(r"^\d+\.\d+\.\d+$")


def fragments(root=ROOT):
    """[(file name, {header: value}, entry text)] of docs/changes/, and problems: the header lines (`key: value`) come
    first, the entry (a Markdown list item) after them."""
    changes = os.path.join(root, "docs", "changes")
    out, problems = [], []
    for name in sorted(os.listdir(changes)):
        if not name.endswith(".md") or name.startswith("_"):
            continue
        lines = _read(os.path.join(changes, name)).split("\n")
        head = {}
        while lines and re.match(r"^[a-z]+: ", lines[0]):
            key, _, value = lines.pop(0).partition(": ")
            head[key] = value.strip()
        body = "\n".join(lines).strip("\n")
        if not body.startswith("- "):
            problems.append("docs/changes/%s: the entry must be a Markdown list item (`- **What** ...`) after its "
                            "`section:` and `version:` lines" % name)
            continue
        if not VERSION.match(head.get("version", "")):
            problems.append("docs/changes/%s: no `version: x.y.z` line (the dot it is planned for)" % name)
            continue
        out.append((name, head, body))
    return out, problems


def assemble(root=ROOT, version=None):
    """(the changelog's path, its text, problems): the text docs/changes/ makes for `version` (default: _head.md's),
    and what is wrong with the fragments (all of them, whatever their version)."""
    changes = os.path.join(root, "docs", "changes")
    problems = []
    want_version = version
    head = _read(os.path.join(changes, "_head.md"))
    meta, _, top = head.partition("\n\n")
    version, sections = "", []
    for line in meta.splitlines():
        key, _, value = line.partition(":")
        if key.strip() == "version":
            version = value.strip()
        elif key.strip() == "section":
            sections.append(value.strip())
        elif line.strip():
            problems.append("docs/changes/_head.md: a line that is not `version:` or `section:`: %s" % line.strip())
    if not VERSION.match(version):
        problems.append("docs/changes/_head.md: no `version: x.y.z` line")
    want = want_version or version
    entries = {s: [] for s in sections}
    found, bad = fragments(root)
    problems += bad
    for name, head, body in found:
        section = head.get("section", "")
        if section not in entries:
            problems.append("docs/changes/%s: `section: %s` is not a section of _head.md (%s)" % (name, section,
                                                                                               ", ".join(sections)))
        elif head["version"] == want:
            entries[section].append(body)
    version = want
    parts = [top.strip("\n").replace("{version}", version)]
    for s in sections:
        if entries[s]:
            parts.append("## %s\n\n%s" % (s, "\n".join(entries[s])))
    path = os.path.join(root, "docs", "CHANGELOG-%s.md" % version)
    return path, "\n\n".join(parts) + "\n", problems


def check(root=ROOT, tracked=None):
    """Problems as lines (empty: every fragment and _head.md well formed). With `tracked` (the files git tracks, "/"
    paths from the root): no version that still has fragments has its assembled changelog among them (it is written
    at release, when its fragments go)."""
    if not os.path.isdir(os.path.join(root, "docs", "changes")):
        return []
    _path, _text, problems = assemble(root)
    found, _bad = fragments(root)
    for v in sorted({head["version"] for _n, head, _b in found}):
        rel = "docs/CHANGELOG-%s.md" % v
        if tracked is not None and rel in tracked:
            problems.append("%s: the assembled changelog of a version still being worked on is not kept in git "
                            "(branches would conflict in it): git rm it; tools/changelog.py --version %s --write makes "
                            "it at release time" % (rel, v))
    return problems


def main(argv):
    if "--check" in argv:
        problems = check()
        for p in problems:
            print(p)
        return 1 if problems else 0
    version = argv[argv.index("--version") + 1] if "--version" in argv and argv.index("--version") + 1 < len(argv) else None
    path, text, problems = assemble(version=version)
    for p in problems:
        print(p, file=sys.stderr)
    if problems:
        return 1
    if "--write" not in argv:
        sys.stdout.write(text)
        return 0
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("changelog: %s written" % os.path.relpath(path, ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
