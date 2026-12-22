// Core selftest: the Cinematic flow (core_cinema.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestCinema() {
    int fails = 0;
    {
        // the Cinematic flow: the black's blend, and the stage clips' keys
        CinState c;
        c.from = 0.0f, c.to = 1.0f, c.fadeAt = 1000, c.fadeMs = 500;
        if (std::fabs(CinAlphaAt(c, 1250) - 0.5f) > 1e-4f || CinAlphaAt(c, 1500) != 1.0f || CinAlphaAt(c, 9000) != 1.0f) {
            std::printf("FAIL cinema fade\n");
            ++fails;
        }
        c.fadeMs = 0, c.to = 0.25f;
        if (CinAlphaAt(c, 0) != 0.25f) { std::printf("FAIL cinema fade at once\n"); ++fails; }
        std::FILE* f = std::fopen((g_dir + "hc_stage_test.ini").c_str(), "wb");
        const char* ini = "[S]\r\nenter = d a_to_am_jason a_to_am_lucia 2.5333\r\nending = d e_jason e_lucia\r\n"
                          "exit = d am_to_a_jason am_to_a_lucia 4.7\r\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_stage_test.ini");
        if (g_hcScenes.size() != 1 || !g_hcScenes[0].stage[kStageEnter].ok() || g_hcScenes[0].stage[kStageEnding].ok() ||
            !g_hcScenes[0].stage[kStageExit].ok() || g_hcScenes[0].stage[kStageExit].clipL != "am_to_a_lucia" ||
            std::fabs(g_hcScenes[0].stage[kStageEnter].seconds - 2.5333f) > 1e-4f) {
            std::printf("FAIL stage keys\n");
            ++fails;
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_stage_test.ini").c_str());
    }
    return fails;
}
HC_SELFTEST("cinema", SelftestCinema)
