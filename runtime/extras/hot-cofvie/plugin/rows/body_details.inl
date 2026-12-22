// The Hot coffee page's option rows and its Dev page's rows: body details. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsDev, 1800, "Body parts: the game's content tag", [](hcv::ui::Page& dev) {
    dev.Toggle("Body parts: the game's content tag", &body_details::tag::g_use)
        .Hint("On: the game's tag that lets a tone's own vulva go on is switched on while one is put on or worn, off after "
              "(the apps' people's tone parts); off: the tag is never touched (as in 1.3.0)");
})
