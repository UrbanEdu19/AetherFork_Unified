// The Hot coffee page's option rows and its Dev page's rows: the bonus after a finish. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 500, "Bonuses after a finish", [](hcv::ui::Page& page) {
    page.Toggle("Bonuses after a finish", &g_hcBonus)
        .Hint("A satisfied finish fills health and stamina; for 10 minutes (15 with no misses) stamina lasts longer and health comes back faster. Off by default");
})
