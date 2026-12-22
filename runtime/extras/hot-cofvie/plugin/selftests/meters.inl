// Core selftest: the split pleasure meters (core_meters.inl; DESIGN-film-group-meters 1.7). One function per module; a new
// test for it goes at the END of the function (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).

// A scene as today's code plays it, at 60 steps a second (the design's simulation, meters_sim2.py, in its lasting form):
// a loop of 4.2333 s with `beats` beats, a perfect stroke on every beat, the game's stamina (61.2 units: Jason), Auto
// play's ramp (`fixed` < 0) or one fixed intensity in manual play; `classic` follows today's one meter beside it
namespace meters_sim {
struct Out {
    float her90 = -1.0f, own90 = -1.0f, end = -1.0f, early = -1.0f, maxDiff = 0.0f;
    bool won = false, together = false, tooEarly = false;
};
Out Run(int beats, int fixed, float stamMax = 61.2f, float seconds = 4.2333f, float T = 90.0f) {
    Out o;
    meters::Scene s;
    meters::Setup(s, 2, 3 /* both */, 0, "Lucia");
    const float dt = 1.0f / 60.0f;
    float t = 0.0f, ph = 0.0f, stam = stamMax, last = -10.0f, classic = 10.0f;
    int level = fixed >= 0 ? fixed : 1, combo = 0, idx = 0, loop = 0;
    bool classicDone = false;
    while (t < T && !s.ended) {
        ph += dt * kHcRate[level] / seconds;
        bool beat = false;
        while (ph >= static_cast<float>(idx) / beats + loop) {
            beat = true;
            if (++idx >= beats) idx = 0, ++loop;
        }
        meters::Advance(s, t);
        std::vector<meters::Event> ev;
        if (beat) {
            const float interval = seconds / beats / kHcRate[level], pace = std::max(1.0f, interval / 0.7f);
            const float gain = meters::StrokeGain(level, true, combo, 1.0f, pace);
            // Auto play presses when AutoPress says; a player in manual play presses as soon as their own meter is ready
            const bool press = fixed < 0 ? meters::AutoPress(s) : s.p[0].meter >= meters::g_cfg.ready;
            if (press) meters::FinishPress(s, true, ev);
            else meters::Stroke(s, gain, level, fixed < 0, true);
            if (!classicDone) classic = std::min(100.0f, classic + gain);
            ++combo;
        } else if (fixed < 0) {
            meters::AutoPress(s);   // the hold, every tick (as the core's tick does)
        }
        meters::Beat(s, beat, ev);
        meters::Drift(s, dt);
        classic = std::max(0.0f, classic - 0.8f * dt);
        stam = std::clamp(stam + kHcStaminaUnits[level] * dt, 0.0f, stamMax);
        if (stam <= 0.0f && level > 0) {
            meters::Lose(s, 10.0f);
            classic = std::max(0.0f, classic - 10.0f);
            level = 0;
        } else if (fixed >= 0 && stam > 0.0f) {
            level = fixed;   // manual play back at its intensity once there is stamina (the design's script)
        }
        if (fixed < 0) {   // Auto play's ramp from the lead partner's meter (the core's tick, today's numbers)
            const float lead = s.p[1].meter, sp = 100.0f * stam / stamMax;
            int want = std::min(4, 1 + static_cast<int>(lead / 22.0f));
            if (sp < 25.0f) want = std::min(want, level - 1);
            else if (sp < 45.0f) want = std::min(want, level);
            want = std::max(0, want);
            if (want != level && t - last > 3.5f) last = t, level += want > level ? 1 : -1;
        }
        if (o.her90 < 0.0f && s.p[1].meter >= 90.0f) o.her90 = t;
        if (o.own90 < 0.0f && s.p[0].meter >= 90.0f) o.own90 = t;
        if (s.p[1].finishes == 0 && !s.ended) o.maxDiff = std::max(o.maxDiff, std::fabs(s.p[1].meter - classic));
        else classicDone = true;
        if (o.early < 0.0f && s.p[0].tooEarly) o.early = t;
        t += dt;
    }
    o.end = s.ended ? t : -1.0f;
    o.won = s.won, o.together = s.p[1].together, o.tooEarly = s.p[0].tooEarly;
    return o;
}
}  // namespace meters_sim

static int SelftestMeters() {
    int fails = 0;
    {   // Auto play on the ramp: the partner's meter is today's single meter until she finishes; she reaches 90 % within
        // 36 to 42 s and the scene ends Together (6 beats and 5 a loop)
        const meters_sim::Out six = meters_sim::Run(6, -1), five = meters_sim::Run(5, -1);
        const bool ok = six.maxDiff < 0.01f && five.maxDiff < 0.01f && six.her90 >= 36.0f && six.her90 <= 42.0f && five.her90 >= 36.0f &&
                        five.her90 <= 43.0f && six.won && six.together && five.won && five.together && six.end - six.her90 < 2.0f;
        if (!ok) {
            std::printf("FAIL meters auto: 6 beats her 90 %% at %.1f s, end %.1f, together %d, won %d, classic diff %.3f; 5 beats %.1f s, together %d, diff %.3f\n",
                        six.her90, six.end, six.together, six.won, six.maxDiff, five.her90, five.together, five.maxDiff);
            ++fails;
        }
    }
    {   // manual, intensity 5 from the start: the player finishes too early before 12 s (a pause by default)
        const meters_sim::Out o = meters_sim::Run(6, 4, 61.2f, 4.2333f, 20.0f);
        if (!(o.tooEarly && o.early > 0.0f && o.early < 12.0f)) {
            std::printf("FAIL meters too early: early %d at %.1f s\n", o.tooEarly, o.early);
            ++fails;
        }
    }
    {   // a partner at 100 % peaks on the next beat and restarts at 35 %; three finishes at most
        meters::Scene s;
        meters::Setup(s, 2, 3, 0, "Lucia");
        meters::Advance(s, 20.0f);
        std::vector<meters::Event> ev;
        s.p[1].meter = 100.0f;
        meters::Beat(s, false, ev);
        const bool waits = ev.empty() && s.p[1].peakWaiting;
        meters::Beat(s, true, ev);
        const bool peaked = ev.size() == 1 && s.p[1].finishes == 1 && s.p[1].meter == 35.0f && std::strcmp(ev[0].how, "peak") == 0;
        for (int k = 0; k < 4; ++k) {
            s.p[1].meter = 100.0f;
            meters::Beat(s, true, ev);
        }
        const bool three = s.p[1].finishes == 3;
        if (!waits || !peaked || !three) {
            std::printf("FAIL meters peak: waits %d, peaked %d, three at most %d (%d)\n", waits, peaked, three, s.p[1].finishes);
            ++fails;
        }
    }
    {   // the one who only gives stops at 70 %: Jason receives (oral on him), the player is Lucia (part b)
        meters::Scene s;
        meters::Setup(s, 2, 1, 1, "Jason");
        for (int k = 0; k < 400; ++k) meters::Stroke(s, 2.0f, 2, false);
        const bool ok = s.p[0].meter == 70.0f && !s.p[0].canFinish && s.p[1].canFinish && s.p[1].receives && s.p[1].meter == 100.0f;
        if (!ok) {
            std::printf("FAIL meters giving cap: the giver %.1f (can finish %d), the receiver %.1f\n", s.p[0].meter, s.p[0].canFinish, s.p[1].meter);
            ++fails;
        }
    }
    {   // Together inside the window (1.0 s apart) and outside it (2.0 s); then the end: everyone who can has finished
        meters::Scene s;
        meters::Setup(s, 2, 3, 0, "Lucia");
        meters::Advance(s, 20.0f);
        std::vector<meters::Event> ev;
        s.p[1].meter = 95.0f;
        meters::FinishPress(s, true, ev);          // she finishes on the press
        meters::Advance(s, 21.0f);
        s.p[0].meter = 100.0f;
        meters::Beat(s, false, ev);                // you at 100 %: at once, 1.0 s after her
        const bool inside = ev.size() == 2 && ev[1].together && s.p[0].together && s.p[1].together && s.ended && s.won;
        meters::Scene s2;
        meters::Setup(s2, 2, 3, 0, "Lucia");
        meters::Advance(s2, 20.0f);
        s2.p[1].meter = 95.0f;
        std::vector<meters::Event> ev2;
        meters::FinishPress(s2, true, ev2);
        meters::Advance(s2, 22.0f);
        s2.p[0].meter = 100.0f;
        meters::Beat(s2, false, ev2);
        const bool outside = ev2.size() == 2 && !ev2[1].together && !s2.p[0].together && s2.ended && s2.won;
        if (!inside || !outside) {
            std::printf("FAIL meters together: inside %d, outside %d\n", inside, outside);
            ++fails;
        }
    }
    {   // the end rule with three people: you finish after one of two partners: too early (a pause); the second finishes,
        // then you again: it ends. NOT YET with nobody ready costs the receiving partners 12; none in the first 10 s
        meters::Scene s;
        meters::Setup(s, 3, 3, 0, "Lucia");
        s.p[2].name = "Valeria";
        std::vector<meters::Event> ev;
        meters::Advance(s, 5.0f);
        s.p[0].meter = s.p[1].meter = 95.0f;
        const bool tooSoon = meters::FinishPress(s, true, ev) == meters::Press::TooSoon && ev.empty();
        meters::Advance(s, 20.0f);
        s.p[2].meter = 40.0f;
        meters::FinishPress(s, true, ev);   // Lucia and you
        const bool early = s.p[0].tooEarly && s.pause && !s.ended && s.p[0].meter == 0.0f && s.p[1].finishes == 1;
        meters::Advance(s, 31.0f);          // the pause over (10 s)
        const bool over = !s.pause;
        s.p[2].meter = 100.0f;
        meters::Beat(s, true, ev);          // Valeria peaks: everyone has finished now (you too, early): it ends
        const bool ended = s.ended && s.won && s.p[2].finishes == 1 && s.p[0].finishes == 1;
        meters::Scene n;
        meters::Setup(n, 2, 3, 0, "Lucia");
        meters::Advance(n, 20.0f);
        n.p[1].meter = 50.0f;
        const bool notYet = meters::FinishPress(n, true, ev) == meters::Press::NotYet && n.p[1].meter == 38.0f;
        if (!tooSoon || !early || !over || !ended || !notYet) {
            std::printf("FAIL meters end rule: too soon %d, too early %d, pause over %d, ended %d, not yet %d\n", tooSoon, early, over, ended, notYet);
            ++fails;
        }
    }
    {   // satisfaction samples (1.5): finished, Together, clean, 60 s = 80; not finished, best 60, clean = 39; you too early
        // and she did not finish = 39 - 20; a partner who only gave, you finished, clean = 95
        meters::Scene s;
        meters::Setup(s, 2, 3, 0, "Lucia");
        s.t = 65.0f;
        s.p[1].finishes = 1, s.p[1].together = true, s.p[1].strokes = s.p[1].goodStrokes = 40;
        const int a = meters::Satisfaction(s, 1, false);
        s.t = 30.0f;
        s.p[1].finishes = 0, s.p[1].together = false, s.p[1].best = 60.0f;
        const int b = meters::Satisfaction(s, 1, false);
        s.p[0].tooEarly = true;
        const int c = meters::Satisfaction(s, 1, false);
        meters::Scene g;
        meters::Setup(g, 2, 1, 1, "Jason");   // the player (Lucia) gives; Jason receives
        g.p[0].finishes = 0, g.p[1].finishes = 1;
        meters::Scene gv;
        meters::Setup(gv, 2, 2, 0, "Lucia");   // Lucia receives; the player (Jason) gives: her result as a receiver
        const bool ok = a == 80 && b == 39 && c == 19 && std::strcmp(meters::Band(a), "loved it") == 0 && std::strcmp(meters::Band(c), "disappointed") == 0;
        if (!ok) {
            std::printf("FAIL meters satisfaction: %d %d %d\n", a, b, c);
            ++fails;
        }
    }
    {   // receiver = a / b / jason / lucia / both; the bridge line; meters.ini
        std::FILE* f = std::fopen((g_dir + "hc_recv_ab_test.ini").c_str(), "wb");
        const char* ini = "[A]\nreceiver = a\n[B]\nreceiver = B\n[J]\nreceiver = jason\n[L]\nreceiver = lucia\n[Both]\nreceiver = both\n[Odd]\nreceiver = c\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_recv_ab_test.ini");
        DeleteFileA((g_dir + "hc_recv_ab_test.ini").c_str());
        const bool parse = g_hcScenes.size() == 6 && g_hcScenes[0].receiver == kRecvJason && g_hcScenes[1].receiver == kRecvLucia &&
                           g_hcScenes[2].receiver == kRecvJason && g_hcScenes[3].receiver == kRecvLucia && g_hcScenes[4].receiver == kRecvBoth &&
                           g_hcScenes[5].receiver == -1;
        g_hcScenes.clear();
        const std::string line = meters::PersonLine("00000000000000A1", "0002000000000001", 0x3F959856u, 82, 1, true, false, true, 44, "Missionary 1", "Lucia", false);
        const std::string none = meters::PersonLine("A", "B", 1u, 30, 0, false, true, false, 12, "Doggy1", nullptr, true);
        const bool bridge = line == "hotcoffee person 00000000000000A1 0002000000000001 3F959856 sat 82 fin 1 tog 1 early 0 auto 1 forced 0 secs 44 story Lucia scene Missionary 1" &&
                            none == "hotcoffee person A B 00000001 sat 30 fin 0 tog 0 early 1 auto 0 forced 1 secs 12 story - scene Doggy1";
        meters::Config cfg;
        const std::string notes = meters::ParseConfig("[fill]\nself_by_intensity = 0.5 0.6 0.7 0.8 0.9 ; mine\npartner = 1.2\n[finish]\nready = 85\n"
                                                      "too_early = end\n[auto]\nhold_behind = 7\nodd = 1\n", cfg);
        const bool config = cfg.self[0] == 0.5f && cfg.self[4] == 0.9f && cfg.partner == 1.2f && cfg.ready == 85.0f && cfg.holdBehind == 7.0f &&
                            notes == " [auto] odd";
        if (!parse || !bridge || !config) {
            std::printf("FAIL meters keys: receiver parse %d, bridge line %d [%s], config %d [%s]\n", parse, bridge, line.c_str(), config, notes.c_str());
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("meters", SelftestMeters)
