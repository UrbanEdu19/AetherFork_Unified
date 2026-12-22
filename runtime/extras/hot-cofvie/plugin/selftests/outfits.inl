// Core selftest: outfits.ini (core_clothing.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestOutfits() {
    int fails = 0;
    auto o = ParseOutfits("; note\r\n[Lucia]\r\nA = 0x44E21C90C62B1D1B 0x5845B63A ; tail\r\nbad line\r\n[jason]\r\nB=0x1E2F0834ED0BC2D8\r\nEmpty =\r\n");
    if (o["lucia"].size() != 1 || o["lucia"][0].keys.size() != 2 || o["lucia"][0].keys[1] != 0x44E21C905845B63Aull) { std::printf("FAIL parse lucia\n"); ++fails; }
    if (o["jason"].size() != 1 || o["jason"][0].name != "B" || o["jason"][0].keys[0] != 0x1E2F0834ED0BC2D8ull) { std::printf("FAIL parse jason\n"); ++fails; }
    char tmp[MAX_PATH];
    GetTempPathA(sizeof(tmp), tmp);
    g_dir = std::string(tmp) + "wardrobe_test\\";
    CreateDirectoryA(g_dir.c_str(), nullptr);
    DeleteFileA((g_dir + "outfits.ini").c_str());
    LoadOutfits();  // writes the empty file
    if (!g_outfits["lucia"].empty() || !g_outfits["jason"].empty()) { std::printf("FAIL defaults\n"); ++fails; }  // empty at first
    AppendOutfit("lucia", "New one", {0x44E21C90AAAAAAAAull});
    AppendOutfit("jason", "New two", {0x44E21C90BBBBBBBBull});
    AppendOutfit("other", "New three", {0x44E21C90CCCCCCCCull});
    LoadOutfits();
    if (g_outfits["lucia"].size() != 1 || g_outfits["lucia"].back().name != "New one" || g_outfits["jason"].size() != 1 ||
        g_outfits["jason"].back().name != "New two" || g_outfits["other"].size() != 1) {
        std::printf("FAIL append\n");
        ++fails;
    }
    std::printf("%s", ReadFile(g_dir + "outfits.ini").c_str());
    return fails;
}
HC_SELFTEST("outfits", SelftestOutfits)
