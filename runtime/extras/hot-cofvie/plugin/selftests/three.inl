// Core selftest: three people, take turns (core_three.inl, 1.3.4, O). One function per module; a new test for it goes at
// the END of the function (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
namespace three_test {
bool Yes(const PedKey&) { return true; }
bool No(const PedKey&) { return false; }
}  // namespace three_test

static int SelftestThree() {
    int fails = 0;
    using namespace three_test;
    {   // each person: the adult check AND her yes, fail closed
        std::string why;
        const PedKey p{0x11, 0x22};
        const bool both = three::MayJoin(p, Yes, Yes, why);
        const bool notAdult = three::MayJoin(p, No, Yes, why) || why != "the adult check";
        const bool noYes = three::MayJoin(p, Yes, No, why) || why != "she has not said yes";
        const bool nobody = three::MayJoin(PedKey{0, 0}, Yes, Yes, why);
        if (!both || notAdult || noYes || nobody) {
            std::printf("FAIL three may join: both %d, a child let in %d, no yes let in %d, nobody let in %d\n", both, notAdult, noYes, nobody);
            ++fails;
        }
    }
    {   // a refused third never joins: the option on, asked, a scene playing, no game (the adult check cannot pass)
        static hcv_api fakeApi{};   // every native "does not exist": the check fails, as for a child (held.inl's way)
        fakeApi.native_exists = [](std::uint64_t) -> int { return 0; };
        const hcv_api* const apiWas = hcv::api();
        hcv::api() = &fakeApi;
        const bool optWas = g_hcThree, onWas = g_hc.on;
        const PedKey partnerWas = g_hc.partner;
        g_hcThree = true, g_hc.on = true, g_hc.partner = {0x55, 0x66};
        three::g_s = three::State{};
        three::g_ask = {0x77, 0x88}, three::g_askAt = GetTickCount();
        ThreeSceneStarted();
        const bool joined = three::g_s.stage != three::kNone || three::g_s.third.first != 0;
        const bool will = ThreeSwapWill();
        ThreeAskCommand("0000000000000077 0000000000000088");   // asked again: refused at once
        const bool askedAgain = three::g_ask.first != 0;
        g_hcThree = optWas, g_hc.on = onWas, g_hc.partner = partnerWas;
        three::g_s = three::State{}, three::g_ask = {0, 0};
        hcv::api() = apiWas;
        if (joined || will || askedAgain) {
            std::printf("FAIL three refused: joined %d, a swap offered %d, kept as asked %d\n", joined, will, askedAgain);
            ++fails;
        }
    }
    {   // the option off: nothing joins, nothing is asked
        const bool optWas = g_hcThree;
        g_hcThree = false;
        ThreeAskCommand("0000000000000011 0000000000000022");
        const bool asked = three::g_ask.first != 0;
        g_hcThree = optWas;
        three::g_ask = {0, 0};
        if (asked || g_hcThree) { std::printf("FAIL three off: asked %d, on by default %d\n", asked, g_hcThree); ++fails; }
    }
    {   // the turns: each keeps her own meter across swaps; the waiting one warms up slowly to a cap, never down
        meters::Person active, waiting;
        active.name = "A", active.meter = 70.0f, active.finishes = 1;
        waiting.name = "B", waiting.meter = 10.0f;
        PedKey partner{1, 1}, third{2, 2};
        three::SwapRecords(active, waiting, partner, third);
        const bool swapped = active.name == "B" && active.meter == 10.0f && waiting.name == "A" && waiting.meter == 70.0f && waiting.finishes == 1 &&
                             partner.first == 2 && third.first == 1;
        three::SwapRecords(active, waiting, partner, third);
        const bool back = active.name == "A" && active.meter == 70.0f && partner.first == 1;
        meters::Person w;
        w.meter = 10.0f;
        for (int i = 0; i < 600; ++i) three::WarmUp(w, 0.1f);   // a minute waiting
        const bool capped = std::fabs(w.meter - three::kWarmCap) < 0.01f;
        meters::Person hot;
        hot.meter = 80.0f;
        three::WarmUp(hot, 1.0f);
        const bool held = hot.meter == 80.0f;   // above the cap: held, never pulled down
        meters::Person slow;
        slow.meter = 0.0f;
        three::WarmUp(slow, 5.0f);
        const bool climbs = std::fabs(slow.meter - 5.0f * three::kWarmPerS) < 0.01f;
        if (!swapped || !back || !capped || !held || !climbs) {
            std::printf("FAIL three turns: swapped %d, back %d, capped %d (%.1f), held %d, climbs %d\n", swapped, back, capped, w.meter, held, climbs);
            ++fails;
        }
    }
    {   // the spot: 1.6 to 2.2 m from the pair's middle, facing it, at its height
        bool ok = true;
        for (float h : {0.0f, 90.0f, 200.0f, 359.0f}) {
            Vec3f spot;
            float face = 0.0f;
            const Vec3f origin{100.0f, -50.0f, 3.0f};
            three::SpotFor(origin, h, spot, face);
            const float d = std::hypot(spot.x - origin.x, spot.y - origin.y);
            const float a = face * 3.14159265f / 180.0f;
            const float lookX = -std::sin(a), lookY = std::cos(a);   // where she faces (heading 0: +y)
            const float toX = (origin.x - spot.x) / d, toY = (origin.y - spot.y) / d;
            ok = ok && d >= 1.6f && d <= 2.2f && lookX * toX + lookY * toY > 0.99f && spot.z == origin.z;
        }
        if (!ok) { std::printf("FAIL three spot: not 1.6 to 2.2 m from the pair, facing it\n"); ++fails; }
    }
    {   // (1.3.4, the lead's U1) the third is the partner: refused, and said ("three: ... does not join"); every other
        // reason a named third is not asked is said too; `hcthird` refuses the one selected (the next scene's partner)
        static hcv_api fakeApi{};
        fakeApi.native_exists = [](std::uint64_t) -> int { return 0; };
        const hcv_api* const apiWas = hcv::api();
        hcv::api() = &fakeApi;
        const bool optWas = g_hcThree, onWas = g_hc.on;
        const PedKey partnerWas = g_hc.partner, selWas = g_sel;
        const PedKey her{0x000203D06B22A1DCull, 0x2};
        g_hcThree = true, g_hc.on = true, g_hc.partner = her;
        three::g_s = three::State{};
        three::g_ask = her, three::g_askAt = GetTickCount();
        std::string said;
        g_logCapture = &said;
        ThreeSceneStarted();
        g_logCapture = nullptr;
        const bool joined = three::g_s.stage != three::kNone || three::g_s.third.first != 0;
        const bool line = said.find("three: ") != std::string::npos && said.find("is this scene's partner, not a third") != std::string::npos;
        const PedKey other{0x77, 0x88}, me{0x99, 0x9A};
        const bool reasons = three::WhyNotAsked(other, 1000, false, her, me) == "Three people is off" &&
                             three::WhyNotAsked(other, three::kAskMs + 1000, true, her, me).find("31 s before the start") != std::string::npos &&
                             three::WhyNotAsked(me, 1000, true, her, me) == "that is the player" && three::WhyNotAsked(other, 1000, true, her, me).empty();
        g_sel = her;
        ThreeAskCommand("000203D06B22A1DC 0000000000000002");   // the one selected named the third: refused at the ask
        const bool askedSelected = three::g_ask.first != 0;
        g_hcThree = optWas, g_hc.on = onWas, g_hc.partner = partnerWas, g_sel = selWas;
        three::g_s = three::State{}, three::g_ask = {0, 0};
        hcv::api() = apiWas;
        if (joined || !line || !reasons || askedSelected) {
            std::printf("FAIL three the partner as the third: joined %d, said %d, the reasons %d, the selected one asked %d\n", joined, line, reasons,
                askedSelected);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("three", SelftestThree)
