"""The streams of a GTA VI RPF9 archive's data area, as mandy's anim_index.scan_rpf(path) lists them, found faster.

The archives' tables of contents are encrypted, so scan_rpf walks the data area and inflates every stream to find where
the next one starts: one process takes minutes for anim.rpf (4.4 GB) and ten for story000.rpf (20 GB). Here the data
area is cut into parts that several processes walk at once. Each part reads PART_OVERLAP past its end; part k is taken
from the first stream that part k-1 also found (both walks agree from there). Where part k-1 found nothing past the
cut (story000.rpf has 9.5 GB without a single stream), the cut lies in a gap when no stream part k-1 decoded runs
across it, and part k's own walk is the true one; when one does, a short walk from its end meets part k. Anything
else falls back to one walk of the whole archive. The result is the same list (checked against one walk: every
record of story000.rpf, and the catalogues of anim.rpf and story000.rpf byte for byte).

The list is kept in the temp folder for the archive as it is (path, size, time), so the catalogue and the template
extraction walk story000.rpf once.

Used by anim_catalogue.py and anim_extract.py.
"""
import multiprocessing
import os
import pickle
import struct
import sys
import tempfile

PART_MIN = 256 << 20      # no part smaller than this
PART_OVERLAP = 256 << 20  # each part reads this far past its end (the story pack's videos are up to ~130 MB)
MANDY = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "mandy")


def setup(mandy=MANDY):
    """mandy's readers on the path (in this process and, as a pool initializer, in the workers)."""
    tools = os.path.join(mandy, "tools")
    if tools not in sys.path:
        sys.path.insert(0, tools)


def _part(args):
    path, lo, length = args
    import anim_index
    return lo, anim_index.scan_rpf(path, lo, length)[0]


def _cache(path):
    st = os.stat(path)
    key = "%s_%d_%d" % (os.path.basename(path), st.st_size, st.st_mtime_ns)
    return os.path.join(tempfile.gettempdir(), "hotcofvie_walk_%s.pickle" % key)


def merge(path, done):
    """One list from the parts' (start, records), in order: see the module's notes."""
    import anim_index
    rows = list(done[0][1])
    for lo, part in done[1:]:
        before = [r for r in rows if r["offset"] < lo]
        past = [r for r in rows if r["offset"] >= lo]
        ahead = {r["offset"] for r in part}
        meet = next((r["offset"] for r in past if r["offset"] in ahead), None)
        if meet is not None:
            rows = [r for r in rows if r["offset"] < meet] + [r for r in part if r["offset"] >= meet]
            continue
        end = before[-1]["offset"] + before[-1]["stored"] if before else lo
        if not past and end <= lo:
            rows = before + list(part)  # the cut is in a gap: part k walked it as one walk would
            continue
        # a stream runs across the cut, or the parts disagree: walk on from the last stream before the cut
        for window in (256 << 20, 2 << 30):
            bridge = anim_index.scan_rpf(path, end, window)[0]
            meet = next((r["offset"] for r in bridge if r["offset"] in ahead), None)
            if meet is not None:
                break
        if meet is None:
            print("  the parts of %s did not meet at %d: walking it in one go" % (os.path.basename(path), lo), flush=True)
            return anim_index.scan_rpf(path, None, None)[0]
        rows = before + [r for r in bridge if r["offset"] < meet] + [r for r in part if r["offset"] >= meet]
    return rows


def walk(path, jobs, pool=None, mandy=MANDY):
    """Every stream of the archive's data area, in order. `pool`: a multiprocessing pool set up with setup(mandy)
    (one is made when none is given)."""
    setup(mandy)
    import anim_index
    cache = _cache(path)
    if os.path.isfile(cache):
        try:
            with open(cache, "rb") as f:
                return pickle.load(f)
        except Exception:
            pass
    with open(path, "rb") as f:
        head = f.read(8)
    first, size = struct.unpack_from("<I", head, 4)[0], os.path.getsize(path)
    span = size - first
    n = min(4 * jobs, max(1, span // PART_MIN))
    if jobs <= 1 or n <= 1:
        rows = anim_index.scan_rpf(path, None, None)[0]
    else:
        step = -(-span // n)
        parts = [(path, first + i * step, min(size - (first + i * step), step + PART_OVERLAP)) for i in range(n)
                 if first + i * step < size]
        own = pool is None
        if own:
            pool = multiprocessing.Pool(jobs, initializer=setup, initargs=(mandy,))
        try:
            done = sorted(pool.imap_unordered(_part, parts), key=lambda r: r[0])
        finally:
            if own:
                pool.close()
                pool.join()
        rows = merge(path, done)
    try:
        with open(cache + ".tmp", "wb") as f:
            pickle.dump(rows, f, protocol=pickle.HIGHEST_PROTOCOL)
        os.replace(cache + ".tmp", cache)
    except OSError:
        pass
    return rows
