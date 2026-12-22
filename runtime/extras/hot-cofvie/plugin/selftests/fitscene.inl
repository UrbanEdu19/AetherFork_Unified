// Core selftest: the fit's scene driver (core_fitscene.inl, 1.3.4) and the contact shot's phase wait (core_contact.inl).
// One function per module; a new test for it goes at the END of the function (plugin/selftests/selftest.h; the list of
// files: plugin/selftests/all.inl). The pass itself: selftests/fit.inl.

static int SelftestFitscene() {
    int fails = 0;
    {   // fit = hand-on-chain | auto | off: parsed; anything else left out (the scene keeps none)
        std::FILE* f = std::fopen((g_dir + "hc_fit_key_test.ini").c_str(), "wb");
        const char* ini = "[H]\nfit = hand-on-chain\n[A]\nfit = Auto\n[O]\nfit = off\n[N]\naim = hand\n[Odd]\nfit = hand\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_fit_key_test.ini");
        DeleteFileA((g_dir + "hc_fit_key_test.ini").c_str());
        const std::size_t n = g_hcScenes.size();
        const bool parse = n == 5 && g_hcScenes[0].fit == kHcFitHandOnChain && g_hcScenes[1].fit == kHcFitAuto &&
                           g_hcScenes[2].fit == kHcFitNone && g_hcScenes[3].fit == kHcFitNone && g_hcScenes[4].fit == kHcFitNone;
        g_hcScenes.clear();
        if (!parse) {
            std::printf("FAIL fitscene key: %zu scene(s) parsed\n", n);
            ++fails;
        }
    }
    {   // the option "Fit to partner" is off until the player turns it on, and saved under "fit"
        const auto it = HcOptions().find("fit");
        const bool listed = it != HcOptions().end() && it->second.b == &g_hcFit;
        if (g_hcFit || !listed) {
            std::printf("FAIL fitscene option: on by default %d, saved as fit %d\n", g_hcFit, listed);
            ++fails;
        }
    }
    {   // no scene: nothing starts, the option on or off; the Aim hook says no; Begin refuses
        const bool was = g_hcFit;
        const bool hcOn = g_hc.on;
        const unsigned long long writes = fit::g_writes.load();   // (the pass's own test writes: counted from here)
        g_hc.on = false;
        bool idle = true;
        for (int i = 0; i < 2; ++i) {
            g_hcFit = i == 1;
            fitscene::SceneTick(100000u + static_cast<DWORD>(i) * 16u);
            idle = idle && fitscene::g_s.stage == fitscene::kIdle;
        }
        Vec3f out;
        const bool aim = FitAuthoredHand(PedKey{1, 2}, out);
        const bool begin = fitscene::BeginScene(kHcFitHandOnChain);
        g_hcFit = was, g_hc.on = hcOn;
        const unsigned long long wrote = fit::g_writes.load() - writes;
        if (!idle || aim || begin || wrote != 0) {
            std::printf("FAIL fitscene outside a scene: idle %d, Aim's hook %d, a session begun %d, writes %llu\n", idle, aim, begin,
                        wrote);
            ++fails;
        }
    }
    {   // contact shot at <phase>: the crossing, with the loop's wrap
        struct Case {
            float prev, cur, p;
            bool crossed;
        };
        const Case cases[] = {{0.10f, 0.20f, 0.15f, true},  {0.10f, 0.20f, 0.25f, false}, {0.10f, 0.20f, 0.10f, false},
                              {0.10f, 0.20f, 0.20f, true},  {0.95f, 0.05f, 0.00f, true},  {0.95f, 0.05f, 0.97f, true},
                              {0.95f, 0.05f, 0.50f, false}, {0.30f, 0.30f, 0.30f, false}};
        for (const Case& c : cases)
            if (contact::PhaseCrossed(c.prev, c.cur, c.p) != c.crossed) {
                std::printf("FAIL fitscene shot phase: %.2f to %.2f, %.2f: crossed %d\n", c.prev, c.cur, c.p, !c.crossed);
                ++fails;
            }
    }
    return fails;
}
HC_SELFTEST("fitscene", SelftestFitscene)
