// The Hot coffee page's option rows and its Dev page's rows: the hot coffee scenes. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 200, "Where", [](hcv::ui::Page& page) {
    if (!g_hcMenuCar) page.Choice("Where", &g_hcWhere, kHcWhere)
        .Hint("Nearest: the nearest bed, sofa or bench within 15 m, else here (the floor in front of you); or only beds, sofas or benches (needs prop_names.tsv)");
})

HC_PAGE_ROW(kHcRowsOptions, 400, "Auto play", [](hcv::ui::Page& page) {
    page.Toggle("Auto play", &g_hcAuto)
        .Hint("The scene plays itself: a stroke on every beat, building up speed, and the finish. On by default");
})

// (1.3.3) the split pleasure meters (core_meters.inl) and the lead's four decisions, each saved
HC_PAGE_ROW(kHcRowsOptions, 420, "Split pleasure meters", [](hcv::ui::Page& page) {
    page.Toggle("Split pleasure meters", &g_hcSplit).Hint("On: a meter for you and one for your partner, each finishes; off: one meter, as before (from the next scene)");
})

HC_PAGE_ROW(kHcRowsOptions, 430, "Finishing too early", [](hcv::ui::Page& page) {
    static const std::vector<std::string> kEarly{"A pause", "Ends the scene"};
    page.Choice("Finishing too early", &g_hcTooEarly, kEarly).Hint("When you finish before your partner: a 10 s pause and go on, or the scene ends");
})

HC_PAGE_ROW(kHcRowsOptions, 432, "Partners finish at 100 %", [](hcv::ui::Page& page) {
    page.Toggle("Partners finish at 100 %", &g_hcPeaks).Hint("A partner whose meter is full finishes by herself on the next beat (up to three times a scene)");
})

HC_PAGE_ROW(kHcRowsOptions, 434, "Pad A forces the finish", [](hcv::ui::Page& page) {
    page.Toggle("Pad A forces the finish", &g_hcPadForce).Hint("Off: in manual play the pad's A is the Finish press; on: it forces the finish as before. Auto play: always");
})

HC_PAGE_ROW(kHcRowsOptions, 450, "Fade between positions", [](hcv::ui::Page& page) {
    page.Toggle("Fade between positions", &g_hcSwapFade)
        .Hint("A quick fade to black when the scene changes position, so it is not just a jump. Off: the instant change");
})

HC_PAGE_ROW(kHcRowsOptions, 470, "Finish effect", [](hcv::ui::Page& page) {
    page.Toggle("Finish effect", &g_hcFinishFx)
        .Hint("At his finish, a few short white pulses from the tip (hidden when inside her). On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 480, "Wet look after", [](hcv::ui::Page& page) {
    page.Toggle("Wet look after", &g_hcWetAfter)
        .Hint("After a finish both look wet and sweaty for the afterglow, drying over 30 s. On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 490, "Scene captions", [](hcv::ui::Page& page) {
    page.Toggle("Scene captions", &g_hcCaptions)
        .Hint("A short line at the top right at a scene's moments: the start, near the peak, a finish, the afterglow. On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 495, "Partner voice lines", [](hcv::ui::Page& page) {
    page.Toggle("Partner voice lines", &g_hcVoiceLines)
        .Hint("People greet, thank and say goodbye in the game's own voice when theirs has the line (silent otherwise). On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 600, "People can say no", [](hcv::ui::Page& page) {
    page.Toggle("People can say no", &g_hcConsent)
        .Hint("On: someone from the street plays a scene only once they have said yes (talk to them first: the phone's "
              "Relationships page, " + g_launcherKeyName + "). Jason and Lucia always say yes. Off by default");
})

HC_PAGE_ROW(kHcRowsOptions, 650, "Oral faces", [](hcv::ui::Page& page) {
    page.Toggle("Oral faces", &g_hcOralFaces)
        .Hint("In an oral scene the one performing holds an open mouth (tongue out for him where the scene has one) instead "
              "of the usual faces, until the finish. Off: the usual faces everywhere. On by default");
})

HC_PAGE_ROW(kHcRowsOptions, 700,"Hot coffee on focus", [](hcv::ui::Page& page) {
    page.Toggle("Hot coffee on focus", &g_hcOnFocus)
        .Hint("Hold the aim on a partner within 3 m (the other story character, a companion, someone who said yes): a Hot "
              "coffee line shows as the game's own Greet does; its button starts a scene with them. On by default");
})

HC_PAGE_ROW(kHcRowsDev, 100, "Hot coffee prompt", [](hcv::ui::Page& dev) {
    dev.Toggle("Hot coffee prompt", &g_hcCoffeePrompt)
        .Hint("The Hot coffee line (the D-pad down button) that offers a scene near a person or in a car. Off: it is not shown. On by default");
})

HC_PAGE_ROW(kHcRowsDev, 400, "Voice", [](hcv::ui::Page& dev) {
    dev.Toggle("Voice", &g_hcVoice)
        .Hint("Moans and breaths with the reactions during a scene (the game's own sounds), softer early, stronger at the peak; Jason too, less often");
})

HC_PAGE_ROW(kHcRowsDev, 500, "Voice volume", [](hcv::ui::Page& dev) {
    dev.Choice("Voice volume", &g_hcVoiceVol, kVoiceVolumes).Hint("Their voices, louder than the game's own level");
})

HC_PAGE_ROW(kHcRowsDev, 600, "Voice sound", [](hcv::ui::Page& dev) {
    dev.Choice("Voice sound", &g_hcVoiceId, HcVoiceIds())
        .Hint("To listen for more: one of the game's numbered vocal sounds (1 and 7 are the ones in use)");
})

HC_PAGE_ROW(kHcRowsDev, 700, "Voice audition (partner)", [](hcv::ui::Page& dev) {
    dev.Button("Voice audition (partner)", [] { VoiceAuditionStart(false); })
        .Hint("16 of the game's vocal sounds, one every 3 s on your partner, each named on screen: note the ones that fit");
})

HC_PAGE_ROW(kHcRowsDev, 800, "Voice audition (me)", [](hcv::ui::Page& dev) {
    dev.Button("Voice audition (me)", [] { VoiceAuditionStart(true); }).Hint("The same on you (Jason's or Lucia's voice)");
})

HC_PAGE_ROW(kHcRowsDev, 900, "Voice: play it now", [](hcv::ui::Page& dev) {
    dev.Button("Voice: play it now", [] {
        bool story = false;
        HcVoicePlay(g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story), g_hcVoiceId);
    }).Hint("The sound above, once, on your partner");
})

HC_PAGE_ROW(kHcRowsDev, 1000, "Where: heads the other way", [](hcv::ui::Page& dev) {
    dev.Toggle("Where: heads the other way", &g_hcFlip).Hint("On furniture: the bodies' heads toward its other end");
})

HC_PAGE_ROW(kHcRowsDev, 1200, "Keep partner near (tests)", [](hcv::ui::Page& dev) {
    dev.Toggle("Keep partner near (tests)", &g_keepNear)
        .Hint("Between scenes: brings the other story character back in front of you when she wanders off more than 6 m, and has her stand and wait (an idle, the game's events blocked)");
})

HC_PAGE_ROW(kHcRowsDev, 2100, "HUD style", [](hcv::ui::Page& dev) {
    static std::vector<std::string> styles{"Game", "Dial"};
    dev.Choice("HUD style", &g_hcHud, styles).Hint("Game: bars like the game's own meters; Dial: the round meter");
})

HC_PAGE_ROW(kHcRowsDev, 2200, "Test: IK off (Lucia's bounce)", [](hcv::ui::Page& dev) {
    dev.Toggle("Test: IK off (Lucia's bounce)", &g_hcNoIk)
        .Hint("The game's leg, head and arm IK off on both while a scene plays: does the leg-up scene still bounce?");
})
