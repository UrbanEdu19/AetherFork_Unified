// The Hot coffee page's option rows and its Dev page's rows: tongue movement. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 460, "Tongue movement", [](hcv::ui::Page& page) {
    page.Toggle("Tongue movement", &g_hcTongue)
        .Hint("In scenes whose position says so (oral sex), the jaw opens and the tongue moves in time with the scene. "
              "Posed after the game's own pose pass (VISE 0.6 with its pose hook). On by default");
})
