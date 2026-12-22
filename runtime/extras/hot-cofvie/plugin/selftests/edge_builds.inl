// Core selftest: an edge scene's builds for several surface heights (core_places.inl: HcEdgePickBuild, HcEdgeSplit,
// HcEdgeStand; core_hotcoffee.inl: the `variant =` and `clear =` keys, HcSwapFits). A new test for it goes at the END of
// the function (plugin/selftests/selftest.h).
static int SelftestEdgeBuilds() {
    int fails = 0;
    auto isnear = [](float a, float b) { return std::fabs(a - b) < 1e-3f; };
    // a bed scene's builds: its own 0.55, then 0.45, 0.66 and 0.75
    const std::vector<HcEdgeBuildAt> b{{0.55f, 0.62f}, {0.45f, 0.50f}, {0.66f, 0.752f}, {0.75f, 0.86f}};
    {
        // the nearest build: the apartment's bed (0.66 measured) plays the 0.66 build, with nothing to share
        HcEdgePick p = HcEdgePickBuild(b, 0.66f);
        if (p.index != 2 || !isnear(p.diff, 0.0f) || p.lift != 0.0f || p.outside) {
            std::printf("FAIL edge build at 0.66: %d %.3f %.3f\n", p.index, p.diff, p.lift);
            ++fails;
        }
        // 0.60 is nearer 0.55 than 0.66: the 0.55 build, the furniture 5 cm higher, half of it shared (2.5 cm up)
        p = HcEdgePickBuild(b, 0.60f);
        if (p.index != 0 || !isnear(p.diff, 0.05f) || !isnear(p.lift, 0.025f)) {
            std::printf("FAIL edge build at 0.60: %d %.3f %.3f\n", p.index, p.diff, p.lift);
            ++fails;
        }
        // 0.64 is nearer 0.66 (2 cm under it): kept as it is, nothing shared (2 cm is as good as none)
        p = HcEdgePickBuild(b, 0.64f);
        if (p.index != 2 || !isnear(p.diff, -0.02f) || p.lift != 0.0f) {
            std::printf("FAIL edge build at 0.64: %d %.3f %.3f\n", p.index, p.diff, p.lift);
            ++fails;
        }
        // a tie (0.50 is 5 cm from 0.45 and from 0.55): the lower build
        p = HcEdgePickBuild(b, 0.50f);
        if (p.index != 1 || !isnear(p.diff, 0.05f)) {
            std::printf("FAIL edge build tie: %d %.3f\n", p.index, p.diff);
            ++fails;
        }
        // the tie holds whatever the order the builds are in
        const std::vector<HcEdgeBuildAt> rev{{0.75f, 0.86f}, {0.66f, 0.752f}, {0.55f, 0.62f}, {0.45f, 0.50f}};
        p = HcEdgePickBuild(rev, 0.50f);
        if (p.index != 3) {
            std::printf("FAIL edge build tie, reversed: %d\n", p.index);
            ++fails;
        }
        // out of range: a 0.95 top plays the highest build, the difference 20 cm, shared at most 4 cm; flagged
        p = HcEdgePickBuild(b, 0.95f);
        if (p.index != 3 || !isnear(p.diff, 0.20f) || !isnear(p.lift, kEdgeSplitMax) || !p.outside) {
            std::printf("FAIL edge build above the range: %d %.3f %.3f %d\n", p.index, p.diff, p.lift, p.outside);
            ++fails;
        }
        // a low top: 0.30 plays the lowest, the lift down; flagged
        p = HcEdgePickBuild(b, 0.30f);
        if (p.index != 1 || !isnear(p.diff, -0.15f) || !isnear(p.lift, -kEdgeSplitMax) || !p.outside) {
            std::printf("FAIL edge build below the range: %d %.3f %.3f %d\n", p.index, p.diff, p.lift, p.outside);
            ++fails;
        }
        // just past the end (0.80, 5 cm over 0.75): in range, half shared
        p = HcEdgePickBuild(b, 0.80f);
        if (p.index != 3 || p.outside || !isnear(p.lift, 0.025f)) {
            std::printf("FAIL edge build just above: %d %d %.3f\n", p.index, p.outside, p.lift);
            ++fails;
        }
        // nothing measured (0), no builds: the scene's own, nothing shifted
        p = HcEdgePickBuild(b, 0.0f);
        if (p.index != 0 || p.lift != 0.0f || HcEdgePickBuild({}, 0.6f).index != 0) {
            std::printf("FAIL edge build, none measured\n");
            ++fails;
        }
        // one build only (a sofa's scene): always it
        p = HcEdgePickBuild({{0.45f, 0.5f}}, 0.9f);
        if (p.index != 0 || !p.outside) {
            std::printf("FAIL edge build, one build\n");
            ++fails;
        }
        // the split is half of the difference, nothing under 2 cm, never over 4 cm, either way
        if (HcEdgeSplit(0.02f) != 0.0f || !isnear(HcEdgeSplit(0.03f), 0.015f) || !isnear(HcEdgeSplit(-0.055f), -0.0275f) ||
            !isnear(HcEdgeSplit(0.5f), 0.04f)) {
            std::printf("FAIL edge split\n");
            ++fails;
        }
    }
    {
        // the clearance: the origin stands `clear` farther from the furniture's front edge (the edge line is y in front
        // of it), her hips' distance to the edge growing by that much; kept between 0 and 0.3 m
        Vec3f pos;
        float h = 0.0f;
        // a bed along x, 1.6 m across, middle (0, 0), the player south: its near edge at y = -0.8; origin at edge y 0.95 out
        HcEdgeOrigin({0.0f, 0.0f, 1.55f}, 1.0f, 1.0f, 0.0f, 1.6f, {0.0f, -4.0f, 2.0f}, false, HcEdgeStand(0.95f, 0.0f), pos, h);
        const float before = pos.y;
        HcEdgeOrigin({0.0f, 0.0f, 1.55f}, 1.0f, 1.0f, 0.0f, 1.6f, {0.0f, -4.0f, 2.0f}, false, HcEdgeStand(0.95f, 0.06f), pos, h);
        if (!isnear(before, -0.8f - 0.95f) || !isnear(pos.y, -0.8f - 1.01f) || !isnear(pos.x, 0.0f)) {
            std::printf("FAIL edge clearance: %.3f -> %.3f\n", before, pos.y);
            ++fails;
        }
        if (!isnear(HcEdgeStand(0.5f, -1.0f), 0.5f) || !isnear(HcEdgeStand(0.5f, 5.0f), 0.8f)) {
            std::printf("FAIL edge clearance limits\n");
            ++fails;
        }
    }
    {
        // the ini: `variant = <top> <y> <name>` adds a build (six patches), `clear =` the clearance; bad lines are left out;
        // two scenes swap only with the same edge, top and clearance of the builds they play at that surface
        FILE* f = std::fopen((g_dir + "hc_edge_builds_test.ini").c_str(), "wb");
        const char* ini =
            "[Mis]\npatch = m1_a.viap\nedge = 0.55 0.95\nclear = 0.06\nvariant = 0.45 0.95 m2\nvariant = 0.66 0.95 m3\nvariant = 0.9 0.95 ..\\x\n"
            "variant = nonsense\n"
            "[Lot]\npatch = l1_a.viap\nedge = 0.55 0.62\nvariant = 0.66 0.752 l3\n"
            "[Blo]\npatch = b1_a.viap\nedge = 0.55 0.62\nvariant = 0.66 0.752 b3\n"
            "[Sofa]\nedge = 0.45 0.62\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_edge_builds_test.ini");
        if (g_hcScenes.size() != 4 || g_hcScenes[0].variants.size() != 2 || g_hcScenes[0].variants[1].patches.size() != 6 ||
            g_hcScenes[0].variants[1].patches[2] != "m3_ea.viap" || !isnear(g_hcScenes[0].variants[1].top, 0.66f) ||
            !isnear(g_hcScenes[0].edgeClear, 0.06f) || g_hcScenes[1].edgeClear != 0.0f || g_hcScenes[3].variants.size() != 0) {
            std::printf("FAIL variant / clear keys (%zu scenes)\n", g_hcScenes.size());
            ++fails;
        } else {
            for (auto& sc : g_hcScenes) sc.beats = {0.0f, 0.5f};
            const HcScene &mis = g_hcScenes[0], &lot = g_hcScenes[1], &blo = g_hcScenes[2], &sofa = g_hcScenes[3];
            // lotus and blowjob at a 0.66 bed: both play their 0.66 builds (edge 0.752), a fit; at no surface measured:
            // their own (0.62), a fit; the sofa (0.45, 0.62) fits neither (another top); the missionary's edge is far
            g_hcEdgeRise = 0.66f;
            const bool atBed = HcSwapFits(lot, blo) && !HcSwapFits(lot, sofa) && !HcSwapFits(lot, mis);
            g_hcEdgeRise = 0.0f;
            const bool plain = HcSwapFits(lot, blo) && !HcSwapFits(lot, sofa);
            if (!atBed || !plain) {
                std::printf("FAIL edge builds swap: %d %d\n", atBed, plain);
                ++fails;
            }
            // a clearance apart: the same edge but one stands 6 cm farther out: no swap (nobody is moved)
            HcScene apart = blo;
            apart.edgeClear = 0.06f;
            if (HcSwapFits(lot, apart)) {
                std::printf("FAIL edge builds swap with another clearance\n");
                ++fails;
            }
        }
        g_hcScenes.clear();
        g_hcEdgeRise = 0.0f;
        DeleteFileA((g_dir + "hc_edge_builds_test.ini").c_str());
    }
    return fails;
}
HC_SELFTEST("edge_builds", SelftestEdgeBuilds)
