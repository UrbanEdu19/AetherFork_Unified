"""Model names for the core's object scan (objscan, and finding beds, sofas, chairs and benches to play scenes on):
every model's name hash (joaat of the drawable or fragment name, as the game names its models) and name, read from
your own archives without their encrypted tables of contents (mandy's rpf9_names, in third_party/mandy).

Usage:
  python -I tools/prop_names.py [--jobs N] <out prop_names.tsv> <archive.rpf | names index .json> [...]

An .rpf is scanned by rpf9_names: its table of contents is encrypted, so the whole data area is walked and every
compressed stream inflated to find the names (the map's levels.rpf is 76 GB). The archives are cut into parts that
up to N processes (default: the processors less two, at most 16) scan at once at below-normal priority; each part
reads PART_OVERLAP past its end so the streams it starts are finished, and only the set of names is kept. A .json is
an index rpf9_names already wrote. Copy the .tsv to <VISE plugins>/hotcofvie/ (setup.py does).
"""
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = os.path.join(HERE, "..", "third_party", "mandy", "tools", "rpf9_names.py")
# Furniture kinds by the words of a name (split at '_' and digits): a word that is one of these or ends in one
# (armchair, sofabed), and not one of the exceptions.
KINDS = [("bed", ("bed", "beds", "mattress", "futon")), ("sofa", ("sofa", "couch", "loveseat", "settee", "sectional")),
         ("bench", ("bench", "pew")), ("chair", ("chair", "stool", "recliner", "lounger"))]
NOT = {"flowerbed", "seabed", "riverbed", "hotbed", "roadbed", "bedside", "bedroll", "bedroom", "bedding", "truckbed", "truckbeds", "flatbed", "flatbeds"}


def kind_of(name):
    for word in re.split(r"[^a-z]+", name.lower()):
        if not word or word in NOT:
            continue
        for kind, ends in KINDS:
            if any(word == e or word.endswith(e) for e in ends):
                return kind
    return ""


def joaat(s):
    h = 0
    for c in s.lower().encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


PART_MIN = 1 << 30        # no part smaller than this
PART_OVERLAP = 256 << 20  # each part reads this far past its end, to finish the streams it starts there
BELOW_NORMAL = 0x00004000 if os.name == "nt" else 0


def data_area(path):
    """(first byte of the data area, file size) of an RPF9 archive."""
    with open(path, "rb") as f:
        head = f.read(8)
    if len(head) < 8 or head[:4] not in (b"RPF9", b"9FPR"):
        raise SystemExit("%s: not an RPF9 archive" % path)
    return struct.unpack_from("<I", head, 4)[0], os.path.getsize(path)


def scan(archives, jobs):
    """The names rows of every archive: its data area cut into parts, up to `jobs` scanned at once."""
    areas = {a: data_area(a) for a in archives}
    total = sum(size - start for start, size in areas.values())
    part = max(PART_MIN, -(-total // max(1, 2 * jobs)))  # about two parts a process: the busy ones even out
    todo = []
    for a, (start, size) in areas.items():
        n = max(1, -(-(size - start) // part))
        step = -(-(size - start) // n)
        for i in range(n):
            lo = start + i * step
            if lo < size:
                todo.append((a, lo, min(size - lo, step + (PART_OVERLAP if n > 1 else 0)), n > 1))
    print("scanning %d archive(s), %.1f GB, in %d part(s), %d at a time (below-normal priority)..."
          % (len(areas), total / 1e9, len(todo), jobs), flush=True)
    tmp = tempfile.mkdtemp(prefix="prop_names_")
    running, rows, done, started, t0 = [], [], 0, 0, time.time()
    try:
        while todo or running:
            while todo and len(running) < jobs:
                a, lo, length, sliced = todo.pop(0)
                out = os.path.join(tmp, "%d.json" % started)
                started += 1
                args = [sys.executable, "-I", NAMES, a, out, "--quiet"]
                if sliced:
                    args += ["--start", str(lo), "--limit", str(length)]
                running.append((subprocess.Popen(args, creationflags=BELOW_NORMAL), out, a))
            time.sleep(0.5)
            for item in [r for r in running if r[0].poll() is not None]:
                running.remove(item)
                proc, out, a = item
                if proc.returncode:
                    raise SystemExit("rpf9_names failed on %s (exit %d)" % (a, proc.returncode))
                rows += json.load(open(out, encoding="utf-8")).get("files", [])
                done += 1
                print("  part %d of %d done (%.0f s)" % (done, done + len(running) + len(todo), time.time() - t0), flush=True)
    finally:
        for proc, _out, _a in running:
            proc.kill()
        for n in os.listdir(tmp):
            os.remove(os.path.join(tmp, n))
        os.rmdir(tmp)
    return rows


def main():
    args = sys.argv[1:]
    jobs = max(1, min(16, (os.cpu_count() or 4) - 2))
    if len(args) >= 2 and args[0] == "--jobs":
        jobs = max(1, int(args[1]))
        args = args[2:]
    if len(args) < 2:
        print(__doc__)
        return 2
    out_path, sources = args[0], args[1:]
    rows = []
    for src in sources:
        if src.lower().endswith(".json"):
            rows += json.load(open(src, encoding="utf-8")).get("files", [])
    archives = [s for s in sources if not s.lower().endswith(".json")]
    if archives:
        rows += scan(archives, jobs)
    names = {}
    for row in rows:
        for n in row.get("names", []):
            base = re.sub(r"\.#(dr|ft|dd)$", "", n)
            names.setdefault(joaat(base), base)
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# model hash\tname (joaat of the name; from the player's own archives)\n")
        for h, n in sorted(names.items(), key=lambda kv: kv[1]):
            f.write("%08X\t%s\n" % (h, n))
    counts = {k: sum(1 for n in names.values() if kind_of(n) == k) for k, _ in KINDS}
    print("%d model names -> %s (%s)" % (len(names), out_path, ", ".join("%s %d" % kv for kv in counts.items())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
