// The Hot coffee page's option rows and its Dev page's rows: who counts as focused (core_select.inl). Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsDev, 150, "Focus: only while the focus key is held", [](hcv::ui::Page& dev) {
    dev.Toggle("Focus: only while the focus key is held", &g_focusHold)
        .Hint("On: a person counts as focused (Hot coffee on focus, the street's Pay for services, the club's lines) only "
              "while you hold the focus / aim key with no weapon in hand. Off: whenever the game's own target is a person, "
              "as in 1.3.0. On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 720, "Street hookers", [](hcv::ui::Page& page) {
    page.Toggle("Street hookers", &g_hookers)
        .Hint("At night near the street spots (the clubs' doors, a gas station, a cafe) a few women stand by the road: hold the "
              "focus key on one and the prompt line offers Hand, Oral or Sex for a price. Off: none are made. On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 725, "Hookers round the map", [](hcv::ui::Page& page) {
    page.Toggle("Hookers round the map", &g_hookersMap)
        .Hint("At night hookers also stand round you anywhere, of the area's level (cheap, street, upscale; none in the "
              "suburbs), not only at the street spots. Off by default (new in 1.3.3)");
})
