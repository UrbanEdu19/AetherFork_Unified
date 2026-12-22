// Core selftest: the writers after the game's pose pass (core_pose.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static std::vector<int> g_stPassOrder;
static int g_stPassState = 0;   // the stand-in skeleton the test writers answer to
static void StPassEarly(void* s) { if (s == &g_stPassState) g_stPassOrder.push_back(50); }
static void StPassLate(void* s) { if (s == &g_stPassState) g_stPassOrder.push_back(250); }
HC_AFTER_PASS(250, "test late", StPassLate)
HC_AFTER_PASS(50, "test early", StPassEarly)
static int SelftestPose() {
    int fails = 0;
    {   // (1.3.3) one dispatcher, writers in their fixed order whatever order they were registered in: Aim's raise at 100
        // (its PoseAfter leaves a skeleton that is not its target alone), the others before and after it
        g_stPassOrder.clear();
        pose::PassAll(&g_stPassState, nullptr, nullptr);
        std::string names;
        for (int i = 0; i < pose::g_afterN; ++i) names += std::string(i ? ", " : "") + pose::g_after[i].name;
        bool sorted = true;
        for (int i = 1; i < pose::g_afterN; ++i) sorted = sorted && pose::g_after[i - 1].order <= pose::g_after[i].order;
        if (g_stPassOrder != std::vector<int>{50, 250} || !sorted || names.find("test early, aim") == std::string::npos) {
            std::printf("FAIL after pass: ran %zu writer(s) of ours, sorted %d, the list [%s]\n", g_stPassOrder.size(), sorted, names.c_str());
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("pose", SelftestPose)
