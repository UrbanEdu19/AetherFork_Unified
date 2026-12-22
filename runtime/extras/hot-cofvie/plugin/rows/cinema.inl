// The Hot coffee page's option rows and its Dev page's rows: the Cinematic flow. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 100, "Cinematic", [](hcv::ui::Page& page) {
    page.Toggle("Cinematic", &g_hcCinema)
        .Hint("Fades to black, each scene's enter, ending and exit, and camera cuts. Off: the plain loop");
})

HC_PAGE_ROW(kHcRowsDev, 1100, "Cinematic: enter and exit clips", [](hcv::ui::Page& dev) {
    dev.Toggle("Cinematic: enter and exit clips", &g_cinClips)
        .Hint("Climbing on and getting off as clips (with a camera pulling in): off, the scene fades in on its loop and out after the afterglow");
})
