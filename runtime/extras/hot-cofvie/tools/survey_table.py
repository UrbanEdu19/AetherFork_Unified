"""Order 20 B's table from the mod's log alone: every `bodydetails survey` block in it, one row each.

  python -I tools/survey_table.py <hotcofvie.log> [--from-line N] [--out <file.md>]
  python -I tools/survey_table.py --selftest

Columns: the model (32-bit, as the core writes it), the name (the people data's profile or street role for that model;
Lucia or Jason when the core says so; "?" for anyone else, e.g. a passer-by), the body details she wears natively (their
kinds), then one column per family and source (nipples, areolas, vulva; her profile's style, Lucia's style): the style's
item and the verdict, short:
  held       built and held after 2 s           reset (N)  built and the look reset (N of her clothes changed)
  refused    refused by the game's build         dropped    built, then dropped (her look otherwise kept)
  native     worn natively (not built)           not built  the look was not built
  off (F)    held, then taken off by a later build of family F (another family's style)
  -          not tried (an earlier reset ended the survey, or no such style)
A style with two words (held, then off) shows both in its cell: "768F20FB held, off (areolas)".
and the survey's end. The log keeps old days too (no dates in it): --from-line takes only the lines from there on
(`wc -l` the log before the run). Without --out the table goes to the screen.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import battery  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PEOPLE = os.path.join(ROOT, "scripts", "lib", "hotcofvie_people.luau")
HEAD = re.compile(r"bodydetails survey ([0-9A-F]{16} [0-9A-F]{16}): (model [0-9A-F]{8}.*|refused .*)$")
LINE = re.compile(r"^\[[\d:.]+\] (.*)$")
FAMILIES = ("nipples", "areolas", "vulva")
SOURCES = ("her profile's", "Lucia's")


def names_by_model(path=PEOPLE):
    """32-bit model (upper hex) -> the names the people data gives it (profiles, then the street roles)."""
    text = open(path, encoding="utf-8").read()
    out = {}
    for name, model in re.findall(r'name = "([^"]+)", model = "0x([0-9A-Fa-f]{16})"', text):
        out.setdefault(model[-8:].upper(), []).append(name)
    for model, name in re.findall(r'model = "0x([0-9A-Fa-f]{16})", name = "([^"]+)"', text):
        out.setdefault(model[-8:].upper(), []).append(name)
    return out


def blocks(lines):
    """Each survey's own lines, in order: from its head line to its "done" line (other lines between left out)."""
    out, cur = [], None
    for raw in lines:
        m = LINE.match(raw)
        text = m.group(1) if m else raw
        h = HEAD.match(text)
        if h:
            cur = {"who": h.group(1), "lines": [text], "refused": h.group(2) if h.group(2).startswith("refused") else None}
            out.append(cur)
            continue
        if cur is None:
            continue
        if text.startswith("bodydetails survey: "):
            cur["lines"].append(text)
        elif text.startswith("bodydetails survey %s: " % cur["who"]):
            cur["lines"].append(text)
            if ": done: " in text:
                cur = None
    return out


def short(verdict):
    v = verdict
    if v.startswith("built and held"):
        return "held"
    if v.startswith("refused"):
        return "refused"
    m = re.match(r"built and the look reset \((\d+) of", v)
    if m:
        return "reset (%s)" % m.group(1)
    if v.startswith("built, then dropped"):
        return "dropped"
    if v.startswith("worn natively"):
        return "native"
    if v.startswith("the look was not built"):
        return "not built"
    m = re.match(r"taken off by a later build \((\w+)\)", v)
    if m:
        return "off (%s)" % m.group(1)
    return v


def rows(lines, names=None):
    names = names if names is not None else names_by_model()
    out = []
    for b in blocks(lines):
        if b["refused"]:
            out.append({"model": "?", "name": "?", "who": b["who"], "native": "", "cells": {}, "done": b["refused"]})
            continue
        s = battery.parse_survey(b["lines"])
        if not s:
            continue
        head = b["lines"][0]
        story = re.search(r"model [0-9A-F]{8} \((Lucia|Jason)\)", head)
        name = story.group(1) if story else " / ".join(names.get(s["model"], [])) or "?"
        kinds = []
        for l in b["lines"]:
            m = re.match(r"bodydetails survey: worn natively: (.+?) [0-9A-F]{8}:[0-9A-F]{8}", l)
            if m and m.group(1) not in kinds:
                kinds.append(m.group(1))
        cells = {}
        for t in s["tries"]:
            key, word = (t["family"], t["source"]), short(t["verdict"])
            was = cells.get(key)   # a later word on the same style (taken off by a later build) is added to its cell
            cells[key] = "%s, %s" % (was, word) if was and was.startswith(t["item"] + " ") else "%s %s" % (t["item"], word)
        out.append({"model": s["model"], "name": name, "who": s["who"], "native": ", ".join(kinds) or "none",
                    "cells": cells, "done": s["done"] or "not finished in the log"})
    return out


def table(rs):
    cols = ["model", "name", "worn natively"] + ["%s, %s" % (f, src.replace("her profile's", "profile").replace("Lucia's", "Lucia's"))
                                                   for f in FAMILIES for src in SOURCES] + ["end"]
    lines = ["| " + " | ".join(cols) + " |", "|" + "---|" * len(cols)]
    for r in rs:
        cells = [r["model"], r["name"], r["native"]] + [r["cells"].get((f, src), "-") for f in FAMILIES for src in SOURCES] + [r["done"]]
        lines.append("| " + " | ".join(c.replace("|", "/") for c in cells) + " |")
    return "\n".join(lines) + "\n"


SAMPLE = """[16:00:00.000] bodydetails survey A5B52424D01D8963 0002000000000006: model 168CA0AB, female, 42 item(s)
[16:00:00.010] bodydetails survey: worn natively: Areola 5B0D65BE:44E21C90 Base (no drawable name)
[16:00:00.500] cmd: partner of 396219FA511720CC 000203656B207BCA
[16:00:02.000] bodydetails survey: nipples, her profile's Nipple shape 768F20FB:44E21C90 Base (no drawable name): built and held after 2 s
[16:00:04.000] bodydetails survey: nipples, Lucia's Nipple shape C4A50FF5:44E21C90 Base (bodynipplesgen_fr1_000_regular_ws00_full): built and held after 2 s
[16:00:04.100] bodydetails survey: areolas, her profile's Areola 5B0D65BE:44E21C90 Base (no drawable name): worn natively (not built)
[16:00:06.000] bodydetails survey: nipples, Lucia's Nipple shape C4A50FF5:44E21C90 Base (bodynipplesgen_fr1_000_regular_ws00_full): taken off by a later build (areolas)
[16:00:06.000] bodydetails survey: areolas, Lucia's Areola 9DF06B83:44E21C90 Base (no drawable name): built and the look reset (7 of her clothes changed)
[16:00:06.100] bodydetails survey A5B52424D01D8963 0002000000000006: her look reset: no more builds on her; put back (4 build(s))
[16:00:07.000] bodydetails survey A5B52424D01D8963 0002000000000006: done: 4 build(s); put back as she was
[16:01:00.000] bodydetails survey 396219FA511720CC 000203656B207BCA: model 6DDD663E (Lucia), female, 61 item(s)
[16:01:00.010] bodydetails survey: worn natively: no body details
[16:01:02.000] bodydetails survey: vulva, Lucia's Vulva 2B55A578:44E21C90 Base (no drawable name): refused by the game's build
[16:01:03.000] bodydetails survey 396219FA511720CC 000203656B207BCA: done: 1 build(s); put back as she was
[16:02:00.000] bodydetails survey 0000000000000001 0000000000000002: refused (the adult check)
"""


def selftest():
    names = {"168CA0AB": ["Pricilla Pace"]}
    rs = rows(SAMPLE.splitlines(), names)
    wrong = []
    if len(rs) != 3:
        wrong.append("%d rows, not 3" % len(rs))
    else:
        a, b, c = rs
        if (a["model"], a["name"], a["native"]) != ("168CA0AB", "Pricilla Pace", "Areola"):
            wrong.append("row 1's head: %s" % a)
        if a["cells"].get(("nipples", "her profile's")) != "768F20FB held" or a["cells"].get(("areolas", "Lucia's")) != "9DF06B83 reset (7)" \
                or a["cells"].get(("areolas", "her profile's")) != "5B0D65BE native" or a["done"] != "4 build(s); put back as she was":
            wrong.append("row 1's cells: %s" % a["cells"])
        if b["name"] != "Lucia" or b["native"] != "none" or b["cells"].get(("vulva", "Lucia's")) != "2B55A578 refused":
            wrong.append("row 2 (Lucia): %s" % b)
        if not c["done"].startswith("refused"):
            wrong.append("row 3 (refused): %s" % c)
    t = table(rs)
    if "| 168CA0AB | Pricilla Pace | Areola | 768F20FB held | C4A50FF5 held, off (areolas) |" not in t:
        wrong.append("the table's first row:\n" + t)
    print("%s survey table from the log" % ("ok  " if not wrong else "FAIL"))
    for w in wrong:
        print("     " + w)
    return 1 if wrong else 0


def main(argv):
    if argv and argv[0] == "--selftest":
        return selftest()
    if not argv:
        print(__doc__)
        return 2
    path, start, out = argv[0], 0, None
    rest = argv[1:]
    while rest:
        if rest[0] == "--from-line" and len(rest) > 1:
            start, rest = max(0, int(rest[1]) - 1), rest[2:]
        elif rest[0] == "--out" and len(rest) > 1:
            out, rest = rest[1], rest[2:]
        else:
            print("unknown: " + rest[0])
            return 2
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()[start:]
    rs = rows(lines)
    t = table(rs)
    if out:
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
        print("survey table: %d row(s) -> %s" % (len(rs), out))
    else:
        sys.stdout.write(t)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
