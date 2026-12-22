// Core selftest: keys let go, LarpCity's controls.ini (core_pad.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestPad() {
    int fails = 0;
    {   // (1.3.1) a key whose key-up never reached the game (Alt after an alt-tab) is let go: it is not down (and this
        // test's window is not the game's), so the pad's presses are no longer taken for the keyboard's echo
        PadRawKey(0x12, 1);
        g_rawLastAt = GetTickCount() - kPadEchoMs - 1;
        (void)PadKeyboardActive();
        if (g_rawDown[0x12]) {
            std::printf("FAIL pad: Alt marked down with no key-up stays down (the pad would stay dead)\n");
            ++fails;
        }
        g_rawDown[0x12] = false;
    }
    {   // (1.3.1) LarpCity's controls.ini (core_pad.inl). The tables copied from LarpCity's source are pinned: a change
        // there must be deliberate (update this sum with it, and the tables' comment: the version and the date read).
        std::uint32_t sum = 2166136261u;
        auto mix = [&sum](const std::string& t) {
            for (unsigned char c : t) sum = (sum ^ c) * 16777619u;
            sum = (sum ^ 0xFFu) * 16777619u;
        };
        for (const auto& g : kLarpGroups) mix(std::to_string(g.button) + "|" + g.names + "|" + g.def + "|" + (g.single ? "1" : "0"));
        for (const auto& [k, v] : kLarpClassic) mix(std::string(k) + "=" + v);
        for (const char* n : kLarpBindingNames) mix(n);
        for (const char* n : kLarpOptionNames) mix(n);
        for (const auto& [k, v] : kLarpKeyNames) mix(std::string(k) + "=" + std::to_string(v));
        constexpr std::uint32_t kLarpTablesSum = 0x1F852C3Fu;   // LarpCity v1.3.0, read 2026-12-15
        if (sum != kLarpTablesSum) {
            std::printf("FAIL larp: the tables copied from LarpCity's source are not the pinned ones (sum %08X)\n", sum);
            ++fails;
        }
        auto keys = [](const LarpResolved& r, Pad p) {
            std::string t;
            for (const std::string& n : r.keys.names[static_cast<int>(p)]) t += (t.empty() ? "" : " ") + n;
            return t;
        };
        auto check = [&](const char* what, bool ok, const LarpResolved& r) {
            if (ok) return;
            std::printf("FAIL larp %s: A [%s] B [%s] X [%s] Y [%s] up [%s] down [%s] right [%s] LT [%s] trusted %d\n", what,
                        keys(r, Pad::A).c_str(), keys(r, Pad::B).c_str(), keys(r, Pad::X).c_str(), keys(r, Pad::Y).c_str(),
                        keys(r, Pad::Up).c_str(), keys(r, Pad::Down).c_str(), keys(r, Pad::Right).c_str(),
                        keys(r, Pad::LT).c_str(), r.trusted);
            ++fails;
        };
        const LarpResolved classic = LarpResolve(nullptr);
        check("no controls.ini (Classic PC)", keys(classic, Pad::A) == "SPACE ENTER" && keys(classic, Pad::B) == "CTRL BACKSPACE" &&
              keys(classic, Pad::X) == "B" && keys(classic, Pad::Y) == "F E" && keys(classic, Pad::Up) == "UP T 1" &&
              keys(classic, Pad::Down) == "DOWN 2" && keys(classic, Pad::Right) == "RIGHT 4" && keys(classic, Pad::LT) == "MOUSE2 Z" &&
              keys(classic, Pad::RT) == "MOUSE1 X" && keys(classic, Pad::Menu) == "ESC P" && classic.trusted, classic);
        const std::map<std::string, std::string> empty;
        const LarpResolved none = LarpResolve(&empty);
        check("an empty controls.ini (Classic PC)", keys(none, Pad::A) == "SPACE ENTER" && keys(none, Pad::X) == "B" && none.trusted, none);
        const std::map<std::string, std::string> modernFile{{"profile", "modern"}, {"sensitivity", "1.0"}};
        const LarpResolved modern = LarpResolve(&modernFile);
        check("profile = modern", keys(modern, Pad::A) == "SHIFT ENTER" && keys(modern, Pad::X) == "SPACE" &&
              keys(modern, Pad::B) == "R BACKSPACE" && keys(modern, Pad::Y) == "F" && keys(modern, Pad::Right) == "E RIGHT 4" &&
              modern.trusted, modern);
        const std::map<std::string, std::string> customFile{{"profile", "custom"}, {"jump", "E"}};
        const LarpResolved custom = LarpResolve(&customFile);
        check("custom jump = E", keys(custom, Pad::X) == "E" && keys(custom, Pad::A) == "SHIFT ENTER" && custom.trusted, custom);
        const std::map<std::string, std::string> vodkaNames{{"a", "Shift"}, {"dpaddown", "Down, S"}};
        const LarpResolved named = LarpResolve(&vodkaNames);
        check("vodka's button names", keys(named, Pad::A) == "SHIFT ENTER" && keys(named, Pad::Down) == "DOWN S 2" && named.trusted, named);
        const std::map<std::string, std::string> owner{{"profile", "custom"}, {"sprint", "E"}, {"jump", "Space"},
                                                      {"interact", "Right"}, {"racing_wheel", "1"}, {"racing_wheel_keys", "1"}};
        const LarpResolved owned = LarpResolve(&owner);
        check("the owner's kind of file", keys(owned, Pad::A) == "E ENTER" && keys(owned, Pad::X) == "SPACE" && owned.trusted, owned);
        const std::map<std::string, std::string> badScene{{"sprint", "FOO"}};
        const LarpResolved bad = LarpResolve(&badScene);
        check("an unknown key for A (not trusted; its default kept)", keys(bad, Pad::A) == "SHIFT ENTER" && !bad.trusted &&
              bad.unknownKeys.size() == 1 && bad.unknownKeys[0] == "FOO (A, sprint)", bad);
        const std::map<std::string, std::string> badOther{{"cover", "FOO"}};
        const LarpResolved other = LarpResolve(&badOther);
        check("an unknown key for RB only (trusted)", other.trusted && other.unknownKeys.size() == 1, other);
        const std::map<std::string, std::string> badName{{"flibber", "X"}};
        const LarpResolved unknown = LarpResolve(&badName);
        check("an unknown name (not trusted)", !unknown.trusted && unknown.unknownNames.size() == 1 && keys(unknown, Pad::A) == "SPACE ENTER",
              unknown);
        const auto parsed = LarpParse("\xEF\xBB\xBFProfile = custom ; mine\r\n[keys]\nSprint = E # by hand\njump =\n# all\n");
        if (parsed.size() != 2 || parsed.count("profile") != 1 || parsed.at("profile") != "custom" || parsed.at("sprint") != "E") {
            std::printf("FAIL larp: controls.ini read as LarpCity reads it (%zu entries)\n", parsed.size());
            ++fails;
        }
        if (!LarpModeRefuses("native") || !LarpModeRefuses(" PAD ") || LarpModeRefuses("") || LarpModeRefuses("mnk") ||
            LarpModeRefuses("auto")) {
            std::printf("FAIL larp: LARP_CONTROLS native / pad refuse its controls.ini, others do not\n");
            ++fails;
        }
        // the clash rule: an own scene key is dropped only when the runner gives it a button the scene acts on (the
        // scene's rows, every case, and the prompt line's button); the outcome per layout
        const std::uint32_t sceneMask = HcSceneButtonMask();
        std::uint32_t want = 0;
        for (Pad p : {Pad::A, Pad::B, Pad::X, Pad::Y, Pad::Up, Pad::Down, Pad::Left, Pad::RB, Pad::LB, Pad::RT, Pad::LT})
            want |= 1u << static_cast<int>(p);
        if (sceneMask != want) {
            std::printf("FAIL larp: the buttons a scene acts on are %08X, not %08X (the rows changed?)\n", sceneMask, want);
            ++fails;
        }
        auto dropped = [](const PadKeys& k) {
            g_padKeys = k;
            std::string out;
            const std::pair<std::uint32_t, const char*> own[] = {{0x45, "E"}, {0x43, "C"}, {0x1B, "Esc"}, {0x60, "num0"},
                                                                 {0x67, "num7"}, {0x68, "num8"}, {0x62, "num2"},
                                                                 {0x65, "num5"}, {0x69, "num9"}};
            for (const auto& [vk, name] : own)
                if (!PadOwnKey(vk)) out += (out.empty() ? "" : " ") + std::string(name);
            return out;
        };
        PadKeys vodka;
        g_padKeys = PadKeys{};
        g_padKeysPath.clear();
        g_padKeys.read = true;
        PadKeysApply({});            // vodka's defaults (no file read: the same on every machine), taken as a bindings.ini's
        vodka = g_padKeys;
        vodka.fromFile = true;
        const std::string vodDrop = dropped(vodka), larpDrop = dropped(classic.keys), ownerDrop = dropped(owned.keys);
        const bool savedPad = g_padUsedLast;
        g_padUsedLast = false;
        g_padKeys = owned.keys;
        const std::string ownerA = PadLabel(Pad::A);   // the beat's row names A's keys: E first
        g_padUsedLast = savedPad;
        g_padKeys = PadKeys{};
        if (!vodDrop.empty() || larpDrop != "E" || ownerDrop != "E" || ownerA != "E") {
            std::printf("FAIL larp: the clash rule's outcome: vodka's defaults [%s] (none), LarpCity Classic [%s] (E), the owner's "
                        "kind of file [%s] (E), its A row named [%s] (E)\n", vodDrop.c_str(), larpDrop.c_str(), ownerDrop.c_str(),
                        ownerA.c_str());
            ++fails;
        }
        g_padKeysPath.clear();
    }
    return fails;
}
HC_SELFTEST("pad", SelftestPad)
