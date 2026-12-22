// The Hot coffee page's option rows and its Dev page's rows: Aim. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

// (Order 32) the chain's size while raised, 80 to 150 % of his own in steps of 5 (`aimsize`; kept with the options)
static const std::vector<std::string> kAimSizes = [] {
    std::vector<std::string> v;
    for (int p = 80; p <= 150; p += 5) v.push_back(std::to_string(p) + " %");
    return v;
}();

HC_PAGE_ROW(kHcRowsDev, 1300, "Aim", [](hcv::ui::Page& dev) {
    dev.Toggle("Aim", &g_hcAim)
        .Hint("His genitals raised while a scene plays (Aim angle), put back after: posed after the game's own pose pass "
              "(VISE 0.6 with its pose hook); on an older VISE the game's physics, within its limits");
})

HC_PAGE_ROW(kHcRowsDev, 1400, "Aim angle", [](hcv::ui::Page& dev) {
    dev.Choice("Aim angle", &g_hcAimAngle, kAimAngles)
        .Hint("Toward the partner (follows her pelvis or mouth through the animation), Low, Medium, High (with the pose way about "
              "50, 105 and 120 degrees from straight down), or rising with the scene's pleasure");
})

HC_PAGE_ROW(kHcRowsDev, 1500, "Aim length", [](hcv::ui::Page& dev) {
    static int aimLengthAt = 4;
    aimLengthAt = std::clamp((g_hcAimLength - 80) / 5, 0, 14);
    dev.Choice("Aim length", &aimLengthAt, kAimSizes, [] { g_hcAimLength = 80 + 5 * aimLengthAt; })
        .Hint("His length while raised, per cent of his own: with the pose way only (VISE 0.6), and only while raised");
})

HC_PAGE_ROW(kHcRowsDev, 1600, "Aim girth", [](hcv::ui::Page& dev) {
    static int aimGirthAt = 4;
    aimGirthAt = std::clamp((g_hcAimGirth - 80) / 5, 0, 14);
    dev.Choice("Aim girth", &aimGirthAt, kAimSizes, [] { g_hcAimGirth = 80 + 5 * aimGirthAt; })
        .Hint("His girth while raised, per cent of his own: with the pose way only (VISE 0.6), and only while raised");
})

HC_PAGE_ROW(kHcRowsDev, 1700, "Aim depth", [](hcv::ui::Page& dev) {
    // (1.3.1) how far past her opening (or her lips) the chain is aimed: it goes in, and the stroke slides it
    static const std::vector<std::string> kAimDepths = [] {
        std::vector<std::string> v;
        for (int c = 0; c <= 10; ++c) v.push_back(c ? std::to_string(c) + " cm" : std::string("at the opening"));
        return v;
    }();
    static int aimDepthAt = 6;
    aimDepthAt = std::clamp(g_hcAimDepth, 0, 10);
    dev.Choice("Aim depth", &aimDepthAt, kAimDepths, [] { g_hcAimDepth = aimDepthAt; })
        .Hint("How far past her opening (or her lips, at most 5 cm; her hand: through her grip) the chain is aimed: in, the "
              "stroke sliding it in and out, growing at most to 1.3 times its length; with the pose way only (VISE 0.6)");
})
