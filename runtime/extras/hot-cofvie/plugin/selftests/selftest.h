// The core selftest's harness (hotcofvie_core.cpp, WARDROBE_SELFTEST): each plugin/selftests/<module>.inl defines
// `static int SelftestXxx()` (its fail count) and registers it on its last line with HC_SELFTEST("<module>", SelftestXxx);
// the runner runs them in name order (`--reverse`: the other way, a check that no module depends on another's state)
// and prints one line per module, then SELFTEST PASSED or SELFTEST FAILED (what ctest and the tools read).
#pragma once
struct SelftestEntry {
    const char* name;
    int (*run)();
};
inline std::vector<SelftestEntry>& Selftests() {
    static std::vector<SelftestEntry> all;
    return all;
}
struct SelftestAdd {
    SelftestAdd(const char* name, int (*run)()) { Selftests().push_back({name, run}); }
};
#define HC_SELFTEST(name, fn) static const SelftestAdd kSelftestAdd_##fn{name, fn};
