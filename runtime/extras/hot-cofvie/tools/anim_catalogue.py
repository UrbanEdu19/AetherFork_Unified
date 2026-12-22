"""List every animation clip dictionary in GTA VI's anim.rpf with its clips, without decoding keyframes.

Uses the local mandy checkout's readers (tools/anim_index.py walks the RPF9 data area, tools/anim_clips.py groups the
streams into dictionaries and parses them); reads the archive only. The walk is rpf_walk.py's (in parts, by --jobs
processes at once). Output, one line per clip:

    dictionary name, dictionary hash, clip hash, clip kind, clip name (when stored), duration in seconds (when known)

Usage:
    python -I anim_catalogue.py <anim.rpf> <out.tsv> [--jobs N] [--mandy <mandy checkout>]
"""
import argparse
import mmap
import os
import sys
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # rpf_walk (-I leaves the script's folder out)
import rpf_walk  # noqa: E402


def _setup(mandy):
    sys.path.insert(0, os.path.join(mandy, "tools"))


def work(args):
    path, segments = args
    import anim_clips  # noqa: E402  (imported in the worker too)
    try:
        with open(path, "rb") as fh:
            data = b""
            for off, stored, raw in segments:
                fh.seek(off)
                data += fh.read(stored) if raw else zlib.decompressobj().decompress(fh.read(stored))
        d = anim_clips.parse_dictionary(anim_clips.System(data))
    except Exception as e:  # not a clip dictionary, or unreadable: reported, not fatal
        return {"offset": segments[0][0], "error": type(e).__name__ + ": " + str(e)[:80]}
    # what each clip moves: its animations' bone tracks (the packs hold them; a clip points at them by offset)
    import anim_index
    by_off = {an["offset"]: an for pk in d["packs"] for an in pk["animations"]}
    bone_types = {anim_index.joaat32("bonerotation"), anim_index.joaat32("bonetranslation")}
    facial, camera = anim_index.joaat32("facialtranslation"), {anim_index.joaat32("cameratranslation"),
                                                               anim_index.joaat32("camerarotation")}
    # VI names a track's bone by joaat of the lower-case bone name (OpenRAGE clip6.rs): a person's clip moves the hips,
    # a leg and the head; props and soft-body rigs (pillows, mattresses) do not
    marks = ((anim_index.joaat32("skel_pelvis"), "P"), (anim_index.joaat32("skel_l_thigh"), "L"),
             (anim_index.joaat32("skel_head"), "H"))
    clips = []
    for c in d["clips"]:
        bones, flags, known = set(), "", True
        for ref in c.get("animations") or []:
            an = by_off.get(ref.get("animation"))
            if an is None:
                known = False  # in another dictionary's pack
                continue
            for bone, ttype, _fmt in an["tracks"]:
                if ttype in bone_types and bone != 0:
                    bones.add(bone)
                elif ttype == facial:
                    flags += "" if "F" in flags else "F"
                elif ttype in camera:
                    flags += "" if "C" in flags else "C"
        flags = "".join(f for b, f in marks if b in bones) + flags
        nb = len(bones) if known or bones else -1
        dur = None
        anims = c.get("animations") or []
        try:
            if anims:
                a = anims[0]
                rate = a.get("rate") or 1.0
                dur = (a.get("end", 0.0) - a.get("start", 0.0)) / (rate if rate else 1.0)
        except Exception:
            dur = None
        clips.append((c.get("hash", 0), c.get("kind", ""), c.get("name") or "", dur, nb, flags))
    return {"offset": segments[0][0], "name": d["name"] or "", "hash": d["hash"], "clips": clips}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("archive")
    ap.add_argument("out")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--mandy", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy"),
                    help="mandy's readers (default: the copy in third_party/mandy)")
    a = ap.parse_args()
    _setup(a.mandy)
    import anim_clips
    import anim_index
    t0 = time.time()
    import multiprocessing
    with multiprocessing.Pool(a.jobs, initializer=_setup, initargs=(a.mandy,)) as pool:
        rows = rpf_walk.walk(a.archive, a.jobs, pool, a.mandy)
        with open(a.archive, "rb") as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as m:
            groups, unresolved, _gaps = anim_clips.group(m, rows)
        jobs = [(a.archive, [anim_clips.segment(rows, k) for k in parts]) for _i, parts in groups]
        print(f"streams {len(rows)}, dictionaries {len(jobs)}, unresolved {sum(unresolved.values())}, walk {time.time() - t0:.0f} s",
              flush=True)
        out, errors, nclips = [], 0, 0
        for n, r in enumerate(pool.imap_unordered(work, jobs, chunksize=16), 1):
            out.append(r)
            if n % 10000 == 0:
                print(f"  {n}/{len(jobs)} ({time.time() - t0:.0f} s)", flush=True)
    out.sort(key=lambda r: (r.get("name") or "~", r["offset"]))
    with open(a.out, "w", encoding="utf-8", newline="") as f:
        f.write("# GTA VI animation clips (anim.rpf), listed with mandy's readers by vi-mods/tools/anim_catalogue.py\r\n")
        f.write("# dictionary\tdictionary hash\tclip hash\tkind\tclip name\tseconds\tbones\tflags (P pelvis, L leg, H head, F face, C camera)\r\n")
        for r in out:
            if "error" in r:
                errors += 1
                continue
            for h, kind, name, dur, nb, flags in r["clips"]:
                nclips += 1
                f.write(f"{r['name']}\t{r['hash']:08X}\t{h:08X}\t{kind}\t{name}\t{'' if dur is None else f'{dur:.3f}'}\t{nb}\t{flags}\r\n")
    print(f"dictionaries {len(out) - errors}, unreadable {errors}, clips {nclips}, {time.time() - t0:.0f} s", flush=True)


if __name__ == "__main__":
    main()
