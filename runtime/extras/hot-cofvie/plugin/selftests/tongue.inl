// Core selftest: tongue movement (core_tongue.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestTongue() {
    int fails = 0;
    using namespace tongue;
    {   // the scene key: one name, two names (any order and case), a bad word left out with the scene still valid
        std::FILE* f = std::fopen((g_dir + "hc_tongue_test.ini").c_str(), "wb");
        const char* ini = "[A]\ntongue = jason\n[B]\ntongue = jason lucia\n[C]\ntongue = Lucia JASON\n[D]\ntongue = jason bob\n[E]\ntongue = bob\n[F]\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_tongue_test.ini");
        const int want[6] = {kTongueJason, kTongueJason | kTongueLucia, kTongueJason | kTongueLucia, kTongueJason, 0, 0};
        bool ok = g_hcScenes.size() == 6;
        for (std::size_t i = 0; ok && i < 6; ++i) ok = g_hcScenes[i].tongue == want[i];
        if (!ok) {
            std::printf("FAIL tongue key: %zu scenes", g_hcScenes.size());
            for (const HcScene& s : g_hcScenes) std::printf(" %d", s.tongue);
            std::printf("\n");
            ++fails;
        }
        // the option off disables it, the key decides whose
        if (SceneWants(kTongueJason, 0, false) || SceneWants(kTongueJason | kTongueLucia, 1, false) || !SceneWants(kTongueJason, 0, true) ||
            SceneWants(kTongueJason, 1, true) || !SceneWants(kTongueLucia, 1, true) || SceneWants(0, 0, true)) {
            std::printf("FAIL tongue: the option and the key\n");
            ++fails;
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_tongue_test.ini").c_str());
    }
    {   // the lick curve: periodic, and continuous where the loop wraps, for 1, 2 and 3 licks a beat
        const float lpbs[3] = {1.0f, 2.0f, 3.0f};
        const int beats[3] = {6, 5, 4};
        const int licks[3][3] = {{6, 12, 18}, {5, 10, 15}, {4, 8, 12}};
        bool ok = true;
        for (int b = 0; b < 3; ++b)
            for (int k = 0; k < 3; ++k) {
                if (LicksPerLoop(beats[b], lpbs[k]) != licks[b][k]) ok = false;
                const float end = Cycles(0.999999f, beats[b], lpbs[k]), start = Cycles(0.0f, beats[b], lpbs[k]);
                const Delta a = PoseFor(g_p, end, 1.0f), z = PoseFor(g_p, start, 1.0f);
                if (std::fabs(a.jaw - z.jaw) > 1e-4f || std::fabs(a.ext - z.ext) > 1e-4f) ok = false;
                for (int i = 0; i < 4; ++i)
                    if (std::fabs(a.ang[i] - z.ang[i]) > 1e-3f) ok = false;
                // and the loop's own repeat: one more cycle changes nothing
                for (float c = 0.0f; c < 1.0f; c += 0.07f) {
                    const Shape s0 = LickShape(c), s1 = LickShape(c + 1.0f), s2 = LickShape(c + 3.0f);
                    if (std::fabs(s0.up - s1.up) > 1e-4f || std::fabs(s0.io - s2.io) > 1e-4f) ok = false;
                }
                // no jump anywhere along the loop: the step between neighbouring frames (1/120 of a loop) stays small
                float prev = PoseFor(g_p, Cycles(0.0f, beats[b], lpbs[k]), 1.0f).ang[3];
                for (int i = 1; i <= 240; ++i) {
                    const float cur = PoseFor(g_p, Cycles(static_cast<float>(i % 120) / 120.0f, beats[b], lpbs[k]), 1.0f).ang[3];
                    if (std::fabs(cur - prev) > 0.12f) ok = false;   // radians
                    prev = cur;
                }
            }
        if (!ok) {
            std::printf("FAIL tongue lick curve: periodic and continuous at the wrap\n");
            ++fails;
        }
    }
    {   // the caps clamp: huge, negative and not-a-number
        Params big;
        big.jaw = big.out = big.sweep = big.curl = big.lps = big.lpb = 1e9f;
        Params neg;
        neg.jaw = neg.out = neg.sweep = neg.curl = neg.lps = neg.lpb = -5.0f;
        Params bad;
        bad.jaw = std::nanf("");
        bad.out = INFINITY;
        const Params cb = Capped(big), cn = Capped(neg), cd = Capped(bad), dflt;
        bool ok = cb.jaw == kMax.jaw && cb.out == kMax.out && cb.sweep == kMax.sweep && cb.curl == kMax.curl && cb.lps == kMax.lps && cb.lpb == kMax.lpb;
        ok = ok && cn.jaw == 0.0f && cn.out == 0.0f && cn.sweep == 0.0f && cn.curl == 0.0f && cn.lps == 0.0f && cn.lpb == kLpbMin;
        ok = ok && cd.jaw == dflt.jaw && cd.out == dflt.out;
        // at the caps, the poses stay small: the jaw 30 degrees, the tongue 65 degrees in all, 5.75 cm out at most
        for (float c = 0.0f; c < 1.0f; c += 0.05f) {
            const Delta d = PoseFor(big, c, 1.0f);
            float sum = 0.0f;
            for (float a : d.ang) sum += std::fabs(a);
            if (d.jaw > 30.01f * kDeg || sum > 65.01f * kDeg || d.ext > 0.0576f || d.ext < 0.0f) ok = false;
        }
        const Params def = Capped(Params{});
        if (def.jaw != Params{}.jaw || def.out != Params{}.out || def.sweep != Params{}.sweep) ok = false;
        if (!ok) {
            std::printf("FAIL tongue caps\n");
            ++fails;
        }
    }
    {   // the ease: 0 to 1 over 0.4 s and back; the amount is zero at 0 and whole at 1, and the pose at 0 is the game's
        float e = 0.0f;
        int up = 0, down = 0;
        while (e < 1.0f && up < 100) e = EaseStep(e, 0.1f, true), ++up;
        const bool reached = e == 1.0f && up >= 4 && up <= 5;
        while (e > 0.0f && down < 100) e = EaseStep(e, 0.1f, false), ++down;
        Params opened = g_p;
        opened.jaw = 12.0f;   // the default jaw is 0 (the lips do not follow it): the ease is checked with a jaw turn
        const Delta z = PoseFor(opened, 0.3f, 0.0f);
        const Delta w = PoseFor(opened, 0.3f, 1.0f);
        bool mono = true;
        for (float x = 0.0f; x < 1.0f; x += 0.05f)
            if (Smooth(x + 0.05f) < Smooth(x)) mono = false;
        if (!reached || e != 0.0f || down < 4 || down > 5 || z.jaw != 0.0f || z.ext != 0.0f || z.ang[0] != 0.0f || z.ang[3] != 0.0f || w.jaw <= 0.0f ||
            Smooth(0.0f) != 0.0f || Smooth(1.0f) != 1.0f || !mono) {
            std::printf("FAIL tongue ease: up %d down %d end %.3f\n", up, down, e);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("tongue", SelftestTongue)
