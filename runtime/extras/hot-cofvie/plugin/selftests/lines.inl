// Core selftest: the lines people say (core_lines.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl). The real lines file (config/lines/en.ini)
// is checked by tools/test_lines.py (every moment for both characters, the length, the tone words).

static int SelftestLines() {
    int fails = 0;
    {   // the file's form: variants, comments, sections, a BOM, a bad line said
        lines::Table t;
        const std::string notes = lines::Parse("\xEF\xBB\xBF; a comment\n[scene]\nscene.start.lucia = Come here. | Took you long enough. |  Slow. \n"
                                               "scene.start = Hey.\nbroken line\nScene.Peak.Made = Close.\nempty.key =  | \n",
                                               t);
        const bool ok = t.v.size() == 3 && t.v["scene.start.lucia"].size() == 3 && t.v["scene.start.lucia"][2] == "Slow." &&
                        t.v["scene.start"].size() == 1 && t.v.count("scene.peak.made") == 1 && notes.find("line 5") != std::string::npos &&
                        notes.find("line 7 (no text)") != std::string::npos;
        if (!ok) {
            std::printf("FAIL lines: the file's form (%zu keys, notes [%s])\n", t.v.size(), notes.c_str());
            ++fails;
        }
    }
    {   // a pick: the kind first, then the key; never the same variant twice in a row; the names filled; a missing key
        lines::Table t;
        lines::Parse("scene.start.lucia = A | B | C\nscene.start = Plain {name}\nstreet.price = It is {price}, {name}.\nsolo = Only\n", t);
        lines::Picker p;
        bool missing = false;
        std::string used, last;
        bool repeat = false, allSeen = true;
        std::set<std::string> seen;
        unsigned r = 12345;
        for (int i = 0; i < 60; ++i) {
            r = r * 1103515245u + 12345u;   // the rolls as rand() gives them
            const std::string s = lines::Pick(t, p, "scene.start", "lucia", r >> 16, {}, missing, &used);
            repeat = repeat || s == last;
            last = s;
            seen.insert(s);
        }
        allSeen = seen.size() == 3;
        const bool kind = used == "scene.start.lucia";
        const std::string plain = lines::Pick(t, p, "scene.start", "made", 7, {{"name", "Ana"}}, missing, &used);
        const bool fallback = plain == "Plain Ana" && used == "scene.start" && !missing;
        const std::string price = lines::Pick(t, p, "street.price", "", 1, {{"price", "$60"}, {"name", "hon"}}, missing);
        const std::string solo1 = lines::Pick(t, p, "solo", "", 3, {}, missing), solo2 = lines::Pick(t, p, "solo", "", 4, {}, missing);
        const std::string none = lines::Pick(t, p, "scene.nothing", "lucia", 1, {}, missing);
        const bool gone = none.empty() && missing;
        if (repeat || !allSeen || !kind || !fallback || price != "It is $60, hon." || solo1 != "Only" || solo2 != "Only" || !gone) {
            std::printf("FAIL lines: a pick (repeat %d, all seen %d, kind %d, fallback %d [%s], price [%s], one variant [%s %s], missing %d)\n", repeat,
                        allSeen, kind, fallback, plain.c_str(), price.c_str(), solo1.c_str(), solo2.c_str(), gone);
            ++fails;
        }
    }
    {   // Choose: never `last` when there is another, every other one reachable
        bool ok = lines::Choose(1, 0, 5) == 0 && lines::Choose(3, -1, 4) == 1;
        for (int last = 0; last < 4; ++last) {
            std::set<int> got;
            for (unsigned roll = 0; roll < 12; ++roll) got.insert(lines::Choose(4, last, roll));
            ok = ok && got.size() == 3 && !got.count(last);
        }
        if (!ok) {
            std::printf("FAIL lines: Choose\n");
            ++fails;
        }
    }
    {   // a missing key is said once, LineText gives nothing; the commands and the options are there
        const lines::Table saved = g_lines;
        g_lines = {};
        g_linesPick = {};
        const std::string a = LineText("scene.selftest.missing", "lucia"), b = LineText("scene.selftest.missing", "lucia");
        const bool once = a.empty() && b.empty() && g_linesPick.said.size() == 1;
        g_lines = saved;
        const auto c = HcOptions().find("captions"), v = HcOptions().find("voicelines");
        const bool registered = HcCommands().count("lines") == 1 && HcCommands().count("voiceline") == 1 && c != HcOptions().end() &&
                                c->second.b == &g_hcCaptions && v != HcOptions().end() && v->second.b == &g_hcVoiceLines && g_hcCaptions;
        if (!once || !registered) {
            std::printf("FAIL lines: a missing key once %d; the commands and options %d\n", once, registered);
            ++fails;
        }
    }
    {   // the scripts' pages: every key on exactly one page, each page under the bridge's 4 KB
        const lines::Table saved = g_lines;
        g_lines = {};
        for (int i = 0; i < 120; ++i) g_lines.v["k." + std::to_string(1000 + i)] = {std::string(40, 'a'), std::string(30, 'b')};
        const std::size_t pages = LinesPage(0, nullptr);
        std::size_t keys = 0;
        bool fits = true;
        for (std::size_t n = 0; n < pages; ++n) {
            std::vector<std::string> k;
            LinesPage(n, &k);
            keys += k.size();
            std::size_t bytes = 0;
            for (const std::string& key : k) bytes += key.size() + 90;
            fits = fits && bytes < 4000;
        }
        g_lines = saved;
        if (pages < 3 || keys != 120 || !fits) {
            std::printf("FAIL lines: the pages (%zu pages, %zu keys, fits %d)\n", pages, keys, fits);
            ++fails;
        }
    }
    {   // (1.3.3, the release check) the caption's speaker is who the person IS, whatever part they play: the same scene
        // with Lucia, Jason, a made partner (her name), a paid partner (no name), a stranger; the player as Jason (the
        // partner plays part b) and as Lucia (the partner plays part a). ch: CharOf (0 Lucia, 1 Jason, -1 nobody's)
        struct Case {
            const char* what;
            int ch;
            bool partner;
            const char* kind;
            const char* name;
            const char* wantKind;
            const char* wantShown;
        };
        const Case cases[] = {
            {"Lucia as the partner (Jason plays)", 0, true, "", "", "lucia", "Lucia: Hi."},
            {"Jason as the partner (Lucia plays)", 1, true, "", "", "jason", "Jason: Hi."},
            {"a made partner, her name", -1, true, "made", "Malena", "made", "Malena: Hi."},
            {"a paid partner, no name", -1, true, "paid", "", "paid", "\"Hi.\""},
            {"a stranger (the scripts said nothing)", -1, true, "", "", "made", "\"Hi.\""},
            {"a stranger who is not the partner, with the partner's word set", -1, false, "paid", "Malena", "made", "\"Hi.\""},
            {"Lucia playing, her line as herself (not the partner)", 0, false, "paid", "Malena", "lucia", "Lucia: Hi."},
        };
        for (const Case& c : cases) {
            const HcSpeaker sp = HcSpeakerFrom(c.ch, c.partner, c.kind, c.name);
            const std::string shown = HcCaptionShown(sp, "Hi.");
            if (sp.kind != c.wantKind || shown != c.wantShown) {
                std::printf("FAIL lines speaker: %s: kind %s, shown [%s] (want %s, [%s])\n", c.what, sp.kind.c_str(), shown.c_str(), c.wantKind, c.wantShown);
                ++fails;
            }
        }
    }
    return fails;
}
HC_SELFTEST("lines", SelftestLines)
