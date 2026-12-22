// Core selftest: body details: the pick's checks, the content tag (core_body_details.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestBodyDetails() {
    int fails = 0;
    {   // (1.3.1) body details: a pick not on at the first check (1.5 s) is checked again (4 s) before it is left out for
        // the model; one on at either check holds; while one is being checked a new pick is refused
        using namespace body_details;
        if (WatchCheck(true, false) != WatchVerdict::Held || WatchCheck(false, false) != WatchVerdict::Again ||
            WatchCheck(false, true) != WatchVerdict::Dropped || WatchCheck(true, true) != WatchVerdict::Held ||
            !(kWatchFirstMs == 1500 && kWatchAgainMs == 4000)) {
            std::printf("FAIL body details: the pick's checks\n");
            ++fails;
        }
        watched.on = false;
        const bool idle = PickBusy();
        watched.on = true;
        const bool busy = PickBusy();
        watched.on = false;
        if (idle || !busy) {
            std::printf("FAIL body details: a new pick while one is checked (busy %d, idle %d)\n", busy, idle);
            ++fails;
        }
    }
    {   // (1.3.1) the game's content tag for tone parts (core_body_details.inl tag::): which parts need it, and the on/off
        // bookkeeping: on only when wanted and off, off only when this mod put it on, never touched with the option off
        namespace tg = body_details::tag;
        const bool needs = tg::Needs(0xCDA1A082) && tg::Needs(0x1EE1EFB2) && !tg::Needs(0x5BA5864B) && !tg::Needs(0x7D49E472) &&
                           !tg::Needs(0xC13281A0) && !tg::Needs(0x7998A2D4);
        struct Case { bool use, want, onNow, oursIn; int act; bool oursOut; };
        const Case cases[] = {
            {true, true, false, false, 1, true},     // wanted, off: on, ours
            {true, true, true, false, 0, false},     // wanted, on by the game or another mod: left, not ours
            {true, true, true, true, 0, true},       // wanted, ours already
            {true, false, true, true, 2, false},     // not wanted, ours: off
            {true, false, true, false, 0, false},    // not wanted, not ours: never put off
            {true, false, false, true, 0, false},    // not wanted, ours but the game cleared it: nothing to do, not ours
            {false, true, false, false, 0, false},   // option off: never on
            {false, true, true, false, 0, false},    // option off, the game's own: left
            {false, false, true, true, 2, false},    // option switched off while ours: off
        };
        int bad = -1;
        for (int i = 0; i < static_cast<int>(sizeof cases / sizeof cases[0]); ++i) {
            bool ours = cases[i].oursIn;
            const int act = tg::Decide(cases[i].use, cases[i].want, cases[i].onNow, ours);
            if (act != cases[i].act || ours != cases[i].oursOut) bad = i;
        }
        if (!needs || bad >= 0) {
            std::printf("FAIL content tag: needs %d, bookkeeping case %d\n", needs, bad);
            ++fails;
        }
    }
    {   // (review 2026-12-15) a scene's end stops the profile still being put on its partner (and only hers); a person
        // undressed for a scene is known as such until it dresses her again
        auto& w = body_details::profileWatched;
        const auto saved = w;
        w.on = true, w.ped = {0x11, 0x22};
        const bool other = body_details::ProfileCancel({0x33, 0x44}, "test"), stillOn = w.on;
        const bool hers = body_details::ProfileCancel({0x11, 0x22}, "test"), off = !w.on;
        w = saved;
        g_hcBefore[{0x11, 0x22}] = Items{};
        const bool undressed = HcUndressedForScene({0x11, 0x22}), notOther = !HcUndressedForScene({0x33, 0x44});
        g_hcBefore.clear();
        const bool dressed = !HcUndressedForScene({0x11, 0x22});
        if (other || !stillOn || !hers || !off || !undressed || !notOther || !dressed) {
            std::printf("FAIL profile at a scene's end: another's %d (on %d), hers %d (off %d), undressed %d/%d, dressed %d\n", other,
                        stillOn, hers, off, undressed, notOther, dressed);
            ++fails;
        }
    }
    {   // (review 2026-12-15) a scene's partner's profile: `try` read before the items (and only `try`); a scene's end drops
        // one still asked of the scripts
        std::istringstream withTry(" try c13281a0 7998a2d4"), without(" c13281a0");
        std::string next1, next2;
        const bool t1 = body_details::ProfileTryWord(withTry), t2 = body_details::ProfileTryWord(without);
        withTry >> next1, without >> next2;
        auto& asked = body_details::profileAsked;
        const auto saved = asked;
        asked.on = true, asked.ped = {0x11, 0x22};
        body_details::ProfileCancel({0x33, 0x44}, "test");
        const bool kept = asked.on;
        body_details::ProfileCancel({0x11, 0x22}, "test");
        const bool dropped = !asked.on;
        asked = saved;
        if (!t1 || t2 || next1 != "c13281a0" || next2 != "c13281a0" || !kept || !dropped) {
            std::printf("FAIL partner profile: try %d/%d, next %s/%s, another's kept %d, hers dropped %d\n", t1, t2, next1.c_str(),
                        next2.c_str(), kept, dropped);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("body_details", SelftestBodyDetails)
