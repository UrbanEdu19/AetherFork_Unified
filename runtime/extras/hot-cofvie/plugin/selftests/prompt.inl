// Core selftest: the prompt lines' button (core_nprompt.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestPrompt() {
    int fails = 0;
    {   // (Order 26) the prompt lines' button: keys.ini's tip_key as a pad button, its key from bindings.ini (here none
        // beside the test: vodka's defaults), or an old key
        g_padKeys = PadKeys{};
        g_padKeysPath.clear();
        g_padKeys.read = true;
        PadKeysApply({});   // (review 2026-12-15) vodka's defaults, no file read (no runner's bindings.ini found by chance)
        g_tipKey = 0, g_tipKeyName.clear(), g_tipButton = -1;
        const std::string def = TipKeyLine();
        const bool named = TipButtonNamed("dpadleft");
        const std::string left = TipKeyLine();
        const bool trigger = TipButtonNamed("RT");
        g_tipKey = 0x54, g_tipKeyName = "T";
        const std::string old = TipKeyLine();
        if (def != "tipkey: button DpadDown key DOWN 40" || !named || left != "tipkey: button DpadLeft key LEFT 37" || trigger ||
            old != "tipkey: key T 84") {
            std::printf("FAIL tipkey: %s | %s | %s (named %d, trigger %d)\n", def.c_str(), left.c_str(), old.c_str(), named, trigger);
            ++fails;
        }
        g_tipKey = 0, g_tipKeyName.clear(), g_tipButton = -1, g_padKeys = PadKeys{};
    }
    return fails;
}
HC_SELFTEST("prompt", SelftestPrompt)
