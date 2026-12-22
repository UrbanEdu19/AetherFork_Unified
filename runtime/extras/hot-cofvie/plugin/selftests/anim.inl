// Core selftest: animations.tsv (core_anim.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestAnim() {
    int fails = 0;
    {
        // animations.tsv: comments and bad lines skipped, CRLF tolerated, pair and twin columns read
        std::FILE* f = std::fopen((g_dir + "animations.tsv").c_str(), "wb");
        const char* tsv = "# header\n"
                          "Together: couples\tStand (tame)\tLoop\tp\tloop\tdictA\tc_ped_00\tdictA\tc_ped_01\t5.0\tsame\r\n"
                          "Standing\tSmoke\tMan A\tm\tloop\tdm\tbase\tdf\tbase\t4.8\n"
                          "Poses\tReference poses\tKneel\ta\tonce\tdp\tpose_kneel\t\t\t0.1\t\t1\n"
                          "broken line\n";
        std::fwrite(tsv, 1, std::strlen(tsv), f);
        std::fclose(f);
        LoadAnimLib();
        if (g_animLib.size() != 3) {
            std::printf("FAIL animations.tsv count %zu\n", g_animLib.size());
            ++fails;
        } else {
            if (g_animLib[0].who != 'p' || g_animLib[0].clip2 != "c_ped_01" || !g_animLib[0].loop || g_animLib[0].secs != 5.0f || g_animLib[0].place != 'o') { std::printf("FAIL pair row\n"); ++fails; }
            if (g_animLib[1].place != 0) { std::printf("FAIL place default\n"); ++fails; }
            if (!g_animLib[2].hidden || g_animLib[1].hidden) { std::printf("FAIL hidden\n"); ++fails; }
            if (g_animLib[1].search.find("standing smoke man a dm base") == std::string::npos) { std::printf("FAIL search text\n"); ++fails; }
            if (g_animLib[1].who != 'm' || g_animLib[1].dict2 != "df") { std::printf("FAIL twin row\n"); ++fails; }
            if (g_animLib[2].loop || !g_animLib[2].dict2.empty()) { std::printf("FAIL once row\n"); ++fails; }
        }
        if (NameHash("pack:/base.clip") != 0x44E21C90u || NameHash("base") != 0x44E21C90u || NameHash("0x02957F12") != 0x02957F12u) {
            std::printf("FAIL NameHash\n");
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("anim", SelftestAnim)
