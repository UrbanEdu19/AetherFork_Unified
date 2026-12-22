// Core selftest: the Hot coffee page's rows (core_engine.inl HC_PAGE_ROW, plugin/rows/). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static bool RowsInOrder(const hcv::ui::Page& page, const std::vector<std::string>& want, std::string& got) {
    std::size_t at = 0;
    for (const hcv::ui::Item& it : page.Items()) {
        got += (got.empty() ? "" : " | ") + it.label;
        if (at < want.size() && it.label == want[at]) ++at;
    }
    return at == want.size();
}
static int SelftestPages() {
    int fails = 0;
    {   // (org/registries) the option rows and the Dev rows of 2026-12-15 are all there, in the order they had (the
        // registry's places); a new row anywhere between them is fine (no line needed here)
        const std::vector<std::string> options = {
            "Cinematic", "Where", "Camera", "Auto play", "Bonuses after a finish", "People can say no",
            "Hot coffee on focus", "Street hookers", "Prompts"};
        const std::vector<std::string> dev = {
            "Hot coffee prompt", "Force cuddle", "Cuddle now", "Voice", "Voice volume", "Voice sound",
            "Voice audition (partner)", "Voice audition (me)", "Voice: play it now", "Where: heads the other way",
            "Cinematic: enter and exit clips", "Keep partner near (tests)", "Aim", "Aim angle", "Aim length",
            "Aim girth", "Aim depth", "Body parts: the game's content tag", "Scene lights", "Lens blur",
            "HUD style", "Test: IK off (Lucia's bounce)"};
        const bool car = g_hcMenuCar;
        g_hcMenuCar = false;   // Where shows outside a car
        hcv::ui::Page po("options"), pd("dev");
        HcAddRows(kHcRowsOptions, po);
        HcAddRows(kHcRowsDev, pd);
        g_hcMenuCar = car;
        std::string gotO, gotD;
        if (!RowsInOrder(po, options, gotO) || !RowsInOrder(pd, dev, gotD)) {
            std::printf("FAIL page rows: options [%s]; dev [%s]\n", gotO.c_str(), gotD.c_str());
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("pages", SelftestPages)
