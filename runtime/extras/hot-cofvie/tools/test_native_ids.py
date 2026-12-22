"""The native ids' scan (tools/native_ids.py): a name passed through a wrapper counts as called (1.3.3: the release
check found _GET_PED_WETNESS_AMOUNT and _GET_PED_SWEAT, called through FfxRead, missing from the ids while the check
said all were there).

  python -I tools/test_native_ids.py
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import native_ids as N  # noqa: E402

FAKE = [
    '''float FfxRead(const char* native, const PedKey& p) {
    std::uint64_t r[4] = {};
    return Call(native, {p.first, p.second}, r) ? hcv_u2f(r[0]) : 0.0f;
}
float Twice(const char* what, const PedKey& p) { return FfxRead(what, p) * 2.0f; }
void Use() {
    FfxRead("_GET_PED_WETNESS_AMOUNT", p);
    Twice("_GET_PED_SWEAT", p);
    Call("PLAYER_PED_ID", {}, r);
    Call(kRelease, {set}, r);
}
constexpr const char* kRelease = "RELEASE_THING";
void NotAWrapper(int count) { Call(kRelease, {count}, r); }
''',
]


def main():
    fails = 0

    def expect(what, good, detail=""):
        nonlocal fails
        print("%s %s%s" % ("ok  " if good else "FAIL", what, "" if good else ": " + detail))
        fails += 0 if good else 1

    wrapped = N.wrappers(FAKE)
    expect("a function passing its name parameter to Call is a wrapper, and so is one passing it to that wrapper",
           wrapped == ["FfxRead", "Twice"], str(wrapped))
    saved = N.sources
    try:
        N.sources = lambda: FAKE
        called = {n for names in N.natives_called() for n in names}
    finally:
        N.sources = saved
    expect("the names given to the wrappers count as called", {"_GET_PED_WETNESS_AMOUNT", "_GET_PED_SWEAT"} <= called, str(sorted(called)))
    expect("Call(\"NAME\") and the constants still count", {"PLAYER_PED_ID", "RELEASE_THING"} <= called, str(sorted(called)))
    expect("a constant passed on is not taken for a wrapper's name", "NotAWrapper" not in wrapped, str(wrapped))
    real = {n for names in N.natives_called() for n in names}
    have = {m.group(1) for m in N.ROW.finditer(open(N.OUT, encoding="utf-8").read())}
    expect("the plugin's own calls through FfxRead are found", {"_GET_PED_WETNESS_AMOUNT", "_GET_PED_SWEAT"} <= real,
           str(sorted(n for n in real if re.search("WET|SWEAT", n))))
    expect("every name the plugin calls has its id", real <= have, ", ".join(sorted(real - have)))
    print("native ids test: %s" % ("passed" if not fails else "FAILED (%d)" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
