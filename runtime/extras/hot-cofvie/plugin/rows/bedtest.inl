// The Dev page's rows: the bed test (core_bedtest.inl, 1.3.4, N). Dev builds only. Each registered with HC_PAGE_ROW
// (core_engine.inl) with its place (the sort key), so a feature adds its row here, nothing else to edit.
// (1.3.4, Q) the switch is the option "Furniture with anyone" now, on the Hot coffee page (every build)
HC_PAGE_ROW(kHcRowsOptions, 205, "Furniture with anyone", [](hcv::ui::Page& page) {
    page.Toggle("Furniture with anyone", &g_hcMadeFurniture)
        .Hint("Scenes with someone who is not Lucia or Jason use the bed, sofa or bench as Where says (else they play where you stand). Off by default");
})
