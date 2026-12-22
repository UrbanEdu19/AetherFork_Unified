"""The names of the body detail drawables (body and genital hair, genitals, nipples), for the body details' labels
(core_body_details.inl DrawableName): taken out of a prop_names.tsv (tools/prop_names.py: every model name in the
player's own archives) and keyed by the game's 64-bit model-name hash. setup.py runs it after the furniture names.

Usage:
  python -I tools/body_names.py <prop_names.tsv> <out body_drawable_names.tsv>

Pull request #8 brought a table of 101 such names; 26 of them are drawables, which come out of prop_names.tsv here
(the same 26 names and hashes, checked 2026-12-13), and 75 are texture names inside those drawables, which
prop_names.tsv does not hold: their labels show the hash. A separate tool, so the release check's kept model names
(tools/prop_names.py among its READERS) stay valid.
"""
import re
import sys

_M64 = (1 << 64) - 1


def _rotl64(x, r):
    return ((x << r) | (x >> (64 - r))) & _M64


def _fmix64(k):
    k ^= k >> 33
    k = (k * 0xFF51AFD7ED558CCD) & _M64
    k ^= k >> 33
    k = (k * 0xC4CEB9FE1A85EC53) & _M64
    return k ^ (k >> 33)


def model_hash64(name):
    """The game's 64-bit model-name hash: MurmurHash3 x64-128, seed 0, the two halves added, of the name with A-Z
    folded to a-z and backslashes to slashes (VISE's vise.mm3_64 and ViseHelpers.model_hash64)."""
    data = name.lower().replace("\\", "/").encode()
    c1, c2 = 0x87C37B91114253D5, 0x4CF5AD432745937F
    h1 = h2 = 0
    blocks = len(data) // 16
    for i in range(blocks):
        k1 = int.from_bytes(data[i * 16:i * 16 + 8], "little")
        k2 = int.from_bytes(data[i * 16 + 8:i * 16 + 16], "little")
        k1 = (_rotl64((k1 * c1) & _M64, 31) * c2) & _M64
        h1 = (((_rotl64(h1 ^ k1, 27) + h2) & _M64) * 5 + 0x52DCE729) & _M64
        k2 = (_rotl64((k2 * c2) & _M64, 33) * c1) & _M64
        h2 = (((_rotl64(h2 ^ k2, 31) + h1) & _M64) * 5 + 0x38495AB5) & _M64
    tail = data[blocks * 16:]
    k1 = int.from_bytes(tail[:8], "little")
    k2 = int.from_bytes(tail[8:], "little")
    if len(tail) > 8:
        h2 ^= (_rotl64((k2 * c2) & _M64, 33) * c1) & _M64
    if tail:
        h1 ^= (_rotl64((k1 * c1) & _M64, 31) * c2) & _M64
    h1 ^= len(data)
    h2 ^= len(data)
    h1 = (h1 + h2) & _M64
    h2 = (h2 + h1) & _M64
    h1, h2 = _fmix64(h1), _fmix64(h2)
    return (h1 + h2) & _M64


# The body detail drawables by the start of their names (bodyhairfull_mr1_..., genitalhairfull_fr1_...,
# bodygenitalsgen_fr1_..., bodynipplesgen_fr1_...); a known pair checks the hash.
BODY_NAMES = re.compile(r"^(bodyhair|genitalhair|bodygenitals|bodynipples)")
BODY_KNOWN = ("bodygenitalsgen_fb1_008_regular_ws00_full", 0xF25CE576DE83479D)


def body_names(prop_tsv, out_path):
    if model_hash64(BODY_KNOWN[0]) != BODY_KNOWN[1]:
        raise SystemExit("model_hash64 is wrong: %016X for %s" % (model_hash64(BODY_KNOWN[0]), BODY_KNOWN[0]))
    names = {}
    with open(prop_tsv, encoding="utf-8", errors="replace") as f:
        for line in f:
            cells = line.rstrip("\r\n").split("\t")
            if len(cells) >= 2 and not line.startswith("#") and BODY_NAMES.match(cells[1].lower()):
                names.setdefault(model_hash64(cells[1]), cells[1])
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# hash\tbody detail drawable name (the game's 64-bit model-name hash; from the player's prop_names.tsv)\n")
        for h, n in sorted(names.items(), key=lambda kv: kv[1]):
            f.write("%016X\t%s\n" % (h, n))
    print("%d body detail drawable names -> %s" % (len(names), out_path))
    return 0


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    return body_names(sys.argv[1], sys.argv[2])


if __name__ == "__main__":
    sys.exit(main())
