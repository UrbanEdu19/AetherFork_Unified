// Core selftest: the finish effect (core_finishfx.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
namespace ffx_test {
struct Fake {
    bool alive = true;
    int refuseAt = -1;           // the start that is refused (0-based), -1: none
    int starts = 0, stops = 0, running = 0, most = 0, nextHandle = 100;
    std::vector<float> scales;
    std::vector<int> stopped;
} f;
bool Alive() { return f.alive; }
int Start(float scale) {
    if (f.starts++ == f.refuseAt) return 0;
    f.scales.push_back(scale);
    f.most = std::max(f.most, ++f.running);
    return f.nextHandle++;
}
void Stop(int handle) {
    ++f.stops;
    --f.running;
    f.stopped.push_back(handle);
}
const ffx::Hooks hooks = {Alive, Start, Stop};
// the run on a fake clock, 10 ms a step, for ms
void Run(ffx::Run& r, DWORD& now, DWORD ms) {
    for (DWORD t = 0; t < ms; t += 10) ffx::Step(r, now += 10, hooks);
}
}  // namespace ffx_test

static int SelftestFinishfx() {
    int fails = 0;
    using namespace ffx_test;
    {   // the schedule: 4 to 6 pulses by the seed, 0.4 s falling to 0.25 s, 0.35 s gaps, the scale 0.08 falling to 0.03, under 4 s
        bool ok = true;
        std::string what;
        for (unsigned seed : {0u, 1u, 2u, 3u}) {
            const std::vector<ffx::Pulse> p = ffx::Schedule(seed);
            const int n = 4 + static_cast<int>(seed % 3);
            ok = ok && static_cast<int>(p.size()) == n && p.front().ms == kFfxLongMs && p.back().ms == kFfxShortMs &&
                 std::fabs(p.front().scale - kFfxScaleFrom) < 1e-6f && std::fabs(p.back().scale - kFfxScaleTo) < 1e-6f && p.front().at == 0;
            for (std::size_t i = 1; i < p.size(); ++i)
                ok = ok && p[i].at == p[i - 1].at + p[i - 1].ms + kFfxGapMs && p[i].ms <= p[i - 1].ms && p[i].scale < p[i - 1].scale;
            ok = ok && p.back().at + p.back().ms < 4000;
            if (!ok && what.empty()) what = "seed " + std::to_string(seed);
        }
        if (!ok) {
            std::printf("FAIL finishfx: the schedule (%s)\n", what.c_str());
            ++fails;
        }
    }
    {   // a whole run: every pulse started and stopped, never two at once, each stopped after its time, then done
        f = {};
        ffx::Run r;
        DWORD now = 1000;
        ffx::Begin(r, now, 1);   // 5 pulses
        ffx::Step(r, now, hooks);
        const bool first = f.starts == 1 && f.running == 1;
        Run(r, now, 400 - 10);
        const bool held = f.running == 1;   // the first pulse is still on just before its 0.4 s
        Run(r, now, 20);
        const bool gap = f.running == 0;    // and off in the gap
        Run(r, now, 5000);
        if (!first || !held || !gap || f.starts != 5 || f.stops != 5 || f.most != 1 || r.on || r.ended != "done" || r.played != 5 ||
            f.scales.size() != 5 || f.scales.front() != kFfxScaleFrom) {
            std::printf("FAIL finishfx: a run (first %d, held %d, gap %d, starts %d, stops %d, most at once %d, on %d, ended %s, played %d)\n", first,
                        held, gap, f.starts, f.stops, f.most, r.on, r.ended.c_str(), r.played);
            ++fails;
        }
    }
    {   // the guards: he gone mid-pulse, a stop mid-pulse, a refused start, the time guard: the running pulse stopped, no more
        f = {};
        ffx::Run r;
        DWORD now = 1000;
        ffx::Begin(r, now, 2);
        Run(r, now, 900);   // the second pulse runs
        f.alive = false;
        const int startsThen = f.starts;
        Run(r, now, 3000);
        const bool gone = !r.on && r.ended == "he is gone" && f.running == 0 && f.starts == startsThen;
        f = {};
        ffx::Begin(r, now, 2);
        Run(r, now, 100);
        ffx::Stop(r, hooks, "the scene stopped");
        Run(r, now, 3000);
        const bool stopped = !r.on && r.ended == "the scene stopped" && f.running == 0 && f.starts == 1 && f.stops == 1;
        f = {};
        f.refuseAt = 2;
        ffx::Begin(r, now, 2);
        Run(r, now, 4000);
        const bool refused = !r.on && r.ended == "the game refused the effect" && f.running == 0 && f.starts == 3;
        f = {};
        ffx::Begin(r, now, 2);
        Run(r, now, 100);
        now += kFfxMaxMs + 10;   // a long stall
        ffx::Step(r, now, hooks);
        const bool timeUp = !r.on && r.ended == "its time is up" && f.running == 0;
        if (!gone || !stopped || !refused || !timeUp) {
            std::printf("FAIL finishfx: the guards (he gone %d, a stop %d, a refused start %d, the time guard %d)\n", gone, stopped, refused, timeUp);
            ++fails;
        }
    }
    {   // what a finish does: the option off, nobody with the tip bone, the asset not loaded: no pulses, said; else played
        const char* why = "";
        const bool off = ffx::Decide(false, true, true, why) == 0 && std::strstr(why, "off") != nullptr;
        const bool nobody = ffx::Decide(true, false, true, why) == 0 && std::strstr(why, "tip bone") != nullptr;
        const bool notLoaded = ffx::Decide(true, true, false, why) == 0 && std::strstr(why, "not loaded") != nullptr;
        const bool play = ffx::Decide(true, true, true, why) == 1 && std::strstr(why, "loaded") != nullptr;
        if (!off || !nobody || !notLoaded || !play) {
            std::printf("FAIL finishfx: the decision (off %d, nobody %d, not loaded %d, play %d)\n", off, nobody, notLoaded, play);
            ++fails;
        }
    }
    {   // the wet look: 0.5 at the finish, half at 15 s, nothing at 30 s, never rising; the hashes are the names'; the options
        bool falling = true;
        for (float t = 0.5f; t <= 30.0f; t += 0.5f) falling = falling && ffx::WetAt(t, kFfxWet, kFfxWetSeconds) <= ffx::WetAt(t - 0.5f, kFfxWet, kFfxWetSeconds);
        const bool wet = std::fabs(ffx::WetAt(0, kFfxWet, kFfxWetSeconds) - 0.5f) < 1e-6f &&
                         std::fabs(ffx::WetAt(15, kFfxWet, kFfxWetSeconds) - 0.25f) < 1e-3f && ffx::WetAt(30, kFfxWet, kFfxWetSeconds) == 0.0f && falling;
        const bool hashes = static_cast<std::uint32_t>(hcv_engine_hash("core")) == kFfxAsset &&
                            static_cast<std::uint32_t>(hcv_engine_hash("water_cannon_jet")) == kFfxEffect;
        const auto a = HcOptions().find("finishfx"), b = HcOptions().find("wetafter");
        const bool options = a != HcOptions().end() && a->second.b == &g_hcFinishFx && b != HcOptions().end() && b->second.b == &g_hcWetAfter &&
                             HcCommands().count("finishfx") == 1;
        if (!wet || !hashes || !options) {
            std::printf("FAIL finishfx: the wet look %d, the hashes %d (core %08X, jet %08X), the options and command %d\n", wet, hashes,
                        static_cast<std::uint32_t>(hcv_engine_hash("core")), static_cast<std::uint32_t>(hcv_engine_hash("water_cannon_jet")), options);
            ++fails;
        }
    }
    {   // (1.3.4, the lead's Z) a pulse due while he is being undressed again is skipped, the rest play; no hold: all play
        f = {};
        static bool holding = false;
        const ffx::Hooks held = {Alive, Start, Stop, [] { return holding; }};
        ffx::Run r;
        DWORD now = 1000;
        ffx::Begin(r, now, 1);   // 5 pulses
        holding = true;
        ffx::Step(r, now, held);   // the first is due now: skipped
        const bool skippedFirst = r.skipped == 1 && f.starts == 0 && r.on;
        holding = false;
        for (DWORD t = 0; t < 5000 && r.on; t += 10) ffx::Step(r, now += 10, held);
        const bool rest = r.played == 4 && r.skipped == 1 && f.starts == 4 && f.running == 0 && r.ended == "done";
        if (!skippedFirst || !rest) {
            std::printf("FAIL finishfx hold: the first skipped %d, the rest played %d (played %d, skipped %d, starts %d)\n", skippedFirst, rest,
                        r.played, r.skipped, f.starts);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("finishfx", SelftestFinishfx)
