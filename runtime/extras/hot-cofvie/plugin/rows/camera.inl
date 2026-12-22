// The Hot coffee page's option rows and its Dev page's rows: the scene cameras. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 300, "Camera", [](hcv::ui::Page& page) {
    page.Choice("Camera", &g_camMode, kCamModes)
        .Hint("The view while a scene plays (C cycles it then): Free turns with the mouse, Page Up / Down zooms; Portrait: the faces, close, a long lens, as the game's cutscenes");
})

// (1.3.3) the Director's contact shots (core_contact.inl)
HC_PAGE_ROW(kHcRowsOptions, 310, "Contact shots", [](hcv::ui::Page& page) {
    static const std::vector<std::string> kContactChoices{"Off", "Sometimes", "Often"};
    page.Choice("Contact shots", &g_contactShots, kContactChoices)
        .Hint("Director: shots that show where you meet, his chain's base and her target both in view (Often: every second shot, when a place sees it past the bodies)");
})

HC_PAGE_ROW(kHcRowsDev, 1900, "Scene lights", [](hcv::ui::Page& dev) {
    dev.Toggle("Scene lights", &g_camLight).Hint("A warm key light and a cool rim light on the pair (with a camera view)");
})

HC_PAGE_ROW(kHcRowsDev, 2000, "Lens blur", [](hcv::ui::Page& dev) {
    dev.Toggle("Lens blur", &g_camDof).Hint("Depth of field: the pair sharp, the background soft (with a camera view)");
})
