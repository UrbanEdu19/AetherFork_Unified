// The Hot coffee page's option rows: the fit (core_fitscene.inl, 1.3.4). Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key), so a feature adds its row here, nothing else to edit.

HC_PAGE_ROW(kHcRowsOptions, 497, "Fit to partner", [](hcv::ui::Page& page) {
    page.Toggle("Fit to partner", &g_hcFit)
        .Hint("Scenes made for it bring a hand onto the partner's body where the clip misses it (now: the hand scenes). Off by default");
})
