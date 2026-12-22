// The Hot coffee page's option rows: three people (core_three.inl, 1.3.4, O). Each registered with HC_PAGE_ROW
// (core_engine.inl) with its place (the sort key), so a feature adds its row here, nothing else to edit.

HC_PAGE_ROW(kHcRowsOptions, 498, "Three people", [](hcv::ui::Page& page) {
    page.Toggle("Three people", &g_hcThree)
        .Hint("A prototype: two street partners together (\"Both of you\"); one waits beside you while the other plays, hold the swap key to take turns. Off by default");
})
