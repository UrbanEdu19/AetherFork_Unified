// Core selftest: scene packs (core_hotcoffee.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestScenePacks() {
    int fails = 0;
    {
        // scene packs: the mod's own scenes, then packs\<id>\scenes.ini in name order; each pack's name and author
        // before its first scene (never a key of the last file's last scene); patches under the pack's folder, a
        // .animenccof name read as the .viap there; a scene with a patch missing left out; a folder of another name
        // passed over
        auto put = [&](const std::string& rel, const char* text) {
            std::FILE* f = std::fopen((g_dir + rel).c_str(), "wb");
            std::fwrite(text, 1, std::strlen(text), f);
            std::fclose(f);
        };
        const char* dirs[] = {"packs", "packs\\b_pack", "packs\\a_pack", "packs\\Bad Id"};
        for (const char* d : dirs) CreateDirectoryA((g_dir + d).c_str(), nullptr);
        put("hotcoffee.ini", "[Own]\r\npatch = own_a.viap\r\nseconds = 4\r\n");
        put("own_a.viap", "x");
        put("packs\\b_pack\\scenes.ini", "name = Bee\r\n[B one]\r\npatch = b_1_a.viap\r\n");
        put("packs\\b_pack\\b_1_a.viap", "x");
        put("packs\\a_pack\\scenes.ini", "seconds = 9\r\nname = Ay pack\r\nauthor = Someone\r\n[A one]\r\npatch = a_1_a.animenccof\r\n"
                                         "beats = 0 0.5\r\n[A two]\r\npatch = a_2_a.viap\r\n"
                                         // not plain file names: out of the pack's folder (the first one exists there)
                                         "[A up]\r\npatch = ..\\..\\own_a.viap\r\n[A sub]\r\npatch = sub/a_1_a.viap\r\n"
                                         "[A drive]\r\npatch = C:a_1_a.viap\r\n");
        put("packs\\a_pack\\a_1_a.viap", "x");
        put("packs\\Bad Id\\scenes.ini", "[Bad]\r\n");
        LoadHotCoffee();
        bool ok = g_hcScenes.size() == 3 && g_hcPacks.size() == 2 && g_hcScenes[0].name == "Own" && g_hcScenes[0].pack == -1 &&
                  g_hcScenes[0].seconds == 4.0f && g_hcScenes[1].name == "A one" && g_hcScenes[1].pack == 0 &&
                  g_hcScenes[1].patches.size() == 1 && g_hcScenes[1].patches[0] == "packs\\a_pack\\a_1_a.viap" &&
                  g_hcScenes[1].beats.size() == 2 && g_hcScenes[2].name == "B one" && g_hcScenes[2].pack == 1 &&
                  g_hcPacks[0].id == "a_pack" && g_hcPacks[0].name == "Ay pack" && g_hcPacks[0].author == "Someone" &&
                  g_hcPacks[1].name == "Bee" && g_hcLeftOut;
        if (!ok) {
            std::printf("FAIL scene packs: %zu scene(s), %zu pack(s)\n", g_hcScenes.size(), g_hcPacks.size());
            for (const HcScene& sc : g_hcScenes)
                std::printf("  [%s] pack %d, %zu patch(es) %s, seconds %.1f\n", sc.name.c_str(), sc.pack, sc.patches.size(),
                            sc.patches.empty() ? "" : sc.patches[0].c_str(), sc.seconds);
            ++fails;
        }
        FILETIME t = HcIniTime();
        if (!t.dwHighDateTime && !t.dwLowDateTime) { std::printf("FAIL scene packs: no write time\n"); ++fails; }
        const char* files[] = {"hotcoffee.ini", "own_a.viap", "packs\\b_pack\\scenes.ini", "packs\\b_pack\\b_1_a.viap",
                               "packs\\a_pack\\scenes.ini", "packs\\a_pack\\a_1_a.viap", "packs\\Bad Id\\scenes.ini"};
        for (const char* n : files) DeleteFileA((g_dir + n).c_str());
        for (int i = 3; i >= 0; --i) RemoveDirectoryA((g_dir + dirs[i]).c_str());
        g_hcScenes.clear();
        g_hcPacks.clear();
    }
    return fails;
}
HC_SELFTEST("scene_packs", SelftestScenePacks)
