// Core selftest: keys.ini (core_pad.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestKeys() {
    int fails = 0;
    {
        // keys.ini: the menu key (F5 when missing or wrong)
        auto keys = [&](const char* text) {
            std::FILE* f = std::fopen((g_dir + "keys.ini").c_str(), "wb");
            std::fwrite(text, 1, std::strlen(text), f);
            std::fclose(f);
            g_menuKey = 0x74;
            g_menuKeyName = "F5";
            LoadMenuKey();
        };
        keys("; note\r\nmenu = f6\r\n");
        if (g_menuKey != 0x75 || g_menuKeyName != "F6") { std::printf("FAIL keys.ini F6\n"); ++fails; }
        keys("menu=F12");
        if (g_menuKey != 0x7B) { std::printf("FAIL keys.ini F12\n"); ++fails; }
        keys("menu = F13\r\n");
        if (g_menuKey != 0x74) { std::printf("FAIL keys.ini F13 kept F5\n"); ++fails; }
        DeleteFileA((g_dir + "keys.ini").c_str());
        keys("");
        if (g_menuKey != 0x74) { std::printf("FAIL keys.ini missing\n"); ++fails; }
    }
    return fails;
}
HC_SELFTEST("keys", SelftestKeys)
