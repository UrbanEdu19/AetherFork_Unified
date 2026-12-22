// Core selftest: the menu's paths (core_menu.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestMenu() {
    int fails = 0;
    {   // the menu's paths with the club's tip row on top of the root (2026-12-14): in constant terms, never below zero
        struct Case { std::vector<int> in; bool tip; std::vector<int> want; };
        const Case cases[] = {
            {{3, 2}, true, {2, 2}},    // below the root, the row on: one less on the root
            {{3, 2}, false, {3, 2}},   // the row off: as it is
            {{0}, true, {0}},          // on the tip's row itself: not below zero
            {{5}, true, {4}},          // the root, the row on
            {{5}, false, {5}},         // the root, the row off
            {{}, true, {}},            // no path
        };
        for (const Case& c : cases) {
            const std::vector<int> got = MenuPathConst(c.in, c.tip);
            if (got != c.want) {
                std::printf("FAIL menu path: %zu step(s), tip %d: got %d\n", c.in.size(), c.tip ? 1 : 0, got.empty() ? -1 : got[0]);
                ++fails;
            }
        }
    }
    return fails;
}
HC_SELFTEST("menu", SelftestMenu)
