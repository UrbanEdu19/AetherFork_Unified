// Core selftest: nobody to pair with (core_select.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestSelect() {
    int fails = 0;
    {   // (1.3.1) "nobody to pair with": nobody in the middle of the screen (no game here), the message as before; the
        // person there is never taken as the partner (Partner() is unchanged: the selection, the story partner, the
        // nearest within 15 m)
        if (NoPartner() != kNoPartner) {
            std::printf("FAIL no partner: \"%s\" with nobody in the middle of the screen\n", NoPartner().c_str());
            ++fails;
        }
    }
    {   // (1.3.2) Focus hold: with it on a focused person counts only while the focus key is held and no weapon is in hand;
        // off, as 1.3.0 (always); saved as `focushold`, on by default
        const bool held = FocusCounts(true, true, false), loose = FocusCounts(true, false, false), armed = FocusCounts(true, true, true),
                   offLoose = FocusCounts(false, false, false), offArmed = FocusCounts(false, true, true);
        const auto it = HcOptions().find("focushold");
        const bool saved = it != HcOptions().end() && it->second.b == &g_focusHold;
        if (!held || loose || armed || !offLoose || !offArmed || !saved || !g_focusHold) {
            std::printf("FAIL focus hold: held %d, not held %d, armed %d, off %d/%d, saved %d, default %d\n", held, loose, armed,
                        offLoose, offArmed, saved, g_focusHold);
            ++fails;
        }
    }
    {   // (1.3.2) Street hookers: saved as `hookers`, on by default
        const auto it = HcOptions().find("hookers");
        if (it == HcOptions().end() || it->second.b != &g_hookers || !g_hookers) {
            std::printf("FAIL hookers option: saved %d, default %d\n", it != HcOptions().end(), g_hookers);
            ++fails;
        }
        // (1.3.3) Hookers round the map: saved as `hookersmap`, OFF by default (the lead: until the indoor check is seen)
        const auto map = HcOptions().find("hookersmap");
        if (map == HcOptions().end() || map->second.b != &g_hookersMap || g_hookersMap) {
            std::printf("FAIL hookers round the map: saved %d, default %d\n", map != HcOptions().end(), g_hookersMap);
            ++fails;
        }
    }
    {   // (1.3.3) `adultcheck list`: a verdict per model in order (the archetype part, here a stand-in: cs_kat's model, one of
        // the nine the game flags, refused; an unknown model refused as the archetype check refuses it), a key that is not
        // one answered "?", an empty list, a list longer than kAdultListMax: the rest left out (the scripts refuse them)
        const std::uint64_t kat = 0xC109B0FCFA934AE2ull, unknown = 0x0123456789ABCDEFull;
        auto verdict = [&](std::uint64_t k) { return k != kat && k != unknown; };
        const std::string one = AdultListLine({"1855814DDC316D73", "0xc109b0fcfa934ae2", "0123456789ABCDEF", "zz!", "42"}, verdict);
        const bool a = one == "adultcheck list: 5 model(s): 1855814DDC316D73:1 C109B0FCFA934AE2:0 0123456789ABCDEF:0 zz!:? 0000000000000042:1";
        const bool b = AdultListLine({}, verdict) == "adultcheck list: 0 model(s):";
        std::vector<std::string> many;
        for (int i = 1; i <= 70; ++i) {
            char k[24];
            std::snprintf(k, sizeof k, "%016X", i);
            many.push_back(k);
        }
        const std::string lots = AdultListLine(many, verdict);
        int verdicts = 0;
        for (std::size_t at = 0; (at = lots.find(":1", at)) != std::string::npos; ++at) ++verdicts;
        const bool c = verdicts == 64 && lots.find("; 6 left out (at most 64 a list)") != std::string::npos &&
                       lots.find("0000000000000041") == std::string::npos;
        if (!a || !b || !c) {
            std::printf("FAIL adultcheck list: in order %d, empty %d, too long %d [%s]\n", a, b, c, one.c_str());
            ++fails;
        }
    }
    {   // (1.3.3, the release check) a start's pinned partner: once she is gone, Partner() gives nobody, never the
        // selection or another story character (here no ped exists: the pinned one reads as gone)
        static hcv_api fakeApi{};   // no game: every native "does not exist", so every ped reads as gone (as in held.inl)
        fakeApi.native_exists = [](std::uint64_t) -> int { return 0; };
        const hcv_api* const apiWas = hcv::api();
        hcv::api() = &fakeApi;
        const PedKey selWas = g_sel, pinWas = g_partnerPin;
        g_sel = {0x11, 0x22};
        g_partnerPin = {0x33, 0x44};
        bool story = true;
        const PedKey got = Partner(story);
        g_partnerPin = pinWas, g_sel = selWas;
        hcv::api() = apiWas;
        if (got.first || story) {
            std::printf("FAIL select: a pinned partner who is gone gave %llX (story %d), not nobody\n", static_cast<unsigned long long>(got.first), story);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("select", SelftestSelect)
