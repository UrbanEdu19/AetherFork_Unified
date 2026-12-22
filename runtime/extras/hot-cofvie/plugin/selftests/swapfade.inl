// Core selftest: the quick fade round a change of position (core_swapfade.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
namespace swf_test {
struct Fake {
    DWORD tokens = 0, token = 0;   // the current fade's token
    int swaps = 0, lastDir = 0, fades = 0;
    float to = 0.0f;
    bool alive = true;
} f;
DWORD Fade(float to, DWORD) { ++f.fades; f.to = to; return f.token = ++f.tokens; }
bool Mine(DWORD t) { return t == f.token; }
void Swap(int dir) { ++f.swaps, f.lastDir = dir; }
bool Alive() { return f.alive; }
const SwfHooks hooks = {Fade, Mine, Swap, Alive};
// run the machine on a fake clock, 10 ms a step, for ms
void Run(SwfState& s, DWORD& now, DWORD ms) {
    for (DWORD t = 0; t < ms; t += 10) SwfTick(s, now += 10, hooks);
}
}  // namespace swf_test

static int SelftestSwapfade() {
    int fails = 0;
    using namespace swf_test;
    {   // one swap = exactly one callback, at black; the fade out first, the fade in after, then idle
        f = {};
        SwfState s;
        DWORD now = 1000;
        const bool ok = SwfRequest(s, now, -1, hooks);
        Run(s, now, kSwfOutMs - 20);
        const int before = f.swaps;
        Run(s, now, 40);                                  // past the fade out: black, the swap
        const int atBlack = f.swaps;
        const bool blackHeld = f.to == 1.0f && s.phase == kSwfBlack;
        Run(s, now, kSwfBlackMs + 20);                    // the hold over: fading in
        const bool inHeld = f.to == 0.0f && s.phase == kSwfIn;
        Run(s, now, kSwfInMs + 200);
        if (!ok || before != 0 || atBlack != 1 || !blackHeld || !inHeld || f.swaps != 1 || f.lastDir != -1 ||
            s.phase != kSwfIdle) {
            std::printf("FAIL swapfade: one swap (ok %d, before %d, at black %d, black %d, in %d, swaps %d, dir %d, phase %d)\n",
                        ok, before, atBlack, blackHeld, inHeld, f.swaps, f.lastDir, s.phase);
            ++fails;
        }
    }
    {   // (1.3.2) requests during a fade wait their turn, in order, up to kSwfQueueMax: each its own fade, one swap each
        f = {};
        SwfState s;
        DWORD now = 5000;
        SwfRequest(s, now, 1, hooks);
        int taken = 0;
        const DWORD steps[] = {0, 50, 50, 50, 50, 100, 100, 100, 50};   // out, black, in: 550 ms of the 620; nine asked
        for (DWORD st : steps) {
            Run(s, now, st);
            taken += SwfRequest(s, now, -1, hooks) ? 1 : 0;
        }
        const int fadesBefore = f.fades;
        Run(s, now, 8000);
        // the first swap (dir 1) and the eight that waited (dir -1); the ninth was dropped; two fades (out, in) a swap
        if (taken != kSwfQueueMax || f.swaps != 1 + kSwfQueueMax || f.lastDir != -1 || s.phase != kSwfIdle || s.queued != 0 ||
            f.fades != fadesBefore + 2 * kSwfQueueMax) {
            std::printf("FAIL swapfade: requests during the fade (taken %d, swaps %d, dir %d, phase %d, waiting %d, fades %d->%d)\n", taken,
                        f.swaps, f.lastDir, s.phase, s.queued, fadesBefore, f.fades);
            ++fails;
        }
        // and once it is idle another one is taken at once, and swaps once more
        if (!SwfRequest(s, now, 1, hooks) || s.phase != kSwfOut) { std::printf("FAIL swapfade: a request when idle\n"); ++fails; }
        Run(s, now, 1000);
        if (f.swaps != 2 + kSwfQueueMax) { std::printf("FAIL swapfade: the swap after the queue (%d)\n", f.swaps); ++fails; }
    }
    {   // (1.3.2, the lead's order: the ViceNet bridge presses the swap key every 600 ms) three presses 600 ms apart and
        // three 100 ms apart: three swaps each, each in its own fade, never two at once
        static SwfState* cur = nullptr;
        static int swapsAtBlack = 0;
        const SwfHooks watching = {Fade, Mine, [](int dir) {   // a swap only ever at black, with the screen dark
                                       swapsAtBlack += (cur->phase == kSwfBlack && f.to == 1.0f) ? 1 : 0;
                                       Swap(dir);
                                   }, Alive};
        for (DWORD gap : {600u, 100u}) {
            f = {};
            SwfState s;
            cur = &s;
            swapsAtBlack = 0;
            DWORD now = 100;
            for (int i = 0; i < 3; ++i) {
                SwfRequest(s, now, 1, watching);
                if (i < 2)
                    for (DWORD t = 0; t < gap; t += 10) SwfTick(s, now += 10, watching);
            }
            for (int t = 0; t < 400; ++t) SwfTick(s, now += 10, watching);   // 4 s more
            if (f.swaps != 3 || swapsAtBlack != 3 || s.phase != kSwfIdle || s.queued != 0) {
                std::printf("FAIL swapfade: three presses %lu ms apart (swaps %d, at black %d, phase %d, waiting %d)\n",
                            static_cast<unsigned long>(gap), f.swaps, swapsAtBlack, s.phase, s.queued);
                ++fails;
            }
        }
    }
    {   // a stop clears the waiting ones; a waiting swap that no longer fits goes at once (no fade), and the next still fades
        f = {};
        SwfState s;
        DWORD now = 100;
        SwfRequest(s, now, 1, hooks);
        SwfRequest(s, now, 1, hooks);
        SwfRequest(s, now, 1, hooks);
        Run(s, now, 100);
        SwfAbort(s);
        Run(s, now, 3000);
        const bool cleared = f.swaps == 0 && s.queued == 0 && s.phase == kSwfIdle;
        static int willCalls = 0;
        willCalls = 0;
        const SwfHooks picky = {Fade, Mine, Swap, Alive, [](int) { return ++willCalls != 1; }};   // the first waiting one no longer fits
        f = {};
        SwfRequest(s, now, 1, picky);
        SwfRequest(s, now, -1, picky);
        SwfRequest(s, now, 1, picky);
        Run(s, now, 400);
        const int afterFirst = f.swaps, fadesThen = f.fades;
        for (int t = 0; t < 100; ++t) SwfTick(s, now += 10, picky);   // the first fade ends: -1 at once, then 1 through a fade (out, in)
        for (int t = 0; t < 300; ++t) SwfTick(s, now += 10, picky);
        if (!cleared || afterFirst != 1 || f.swaps != 3 || willCalls != 2 || f.fades != fadesThen + 2 || s.phase != kSwfIdle) {
            std::printf("FAIL swapfade: a stop clears the queue %d; a waiting swap that no longer fits (first %d, swaps %d, asked %d, "
                        "fades %d->%d, phase %d)\n", cleared, afterFirst, f.swaps, willCalls, fadesThen, f.fades, s.phase);
            ++fails;
        }
    }
    {   // a stop mid-fade (before and after the swap): idle at once, no swap after, no further fade of ours
        for (int when : {60, 200, 330}) {
            f = {};
            SwfState s;
            DWORD now = 100;
            SwfRequest(s, now, 1, hooks);
            Run(s, now, static_cast<DWORD>(when));
            const int swapsThen = f.swaps, fadesThen = f.fades;
            SwfAbort(s);
            Run(s, now, 1000);
            if (s.phase != kSwfIdle || f.swaps != swapsThen || f.fades != fadesThen) {
                std::printf("FAIL swapfade: stop at %d ms (phase %d, swaps %d->%d, fades %d->%d)\n", when, s.phase, swapsThen,
                            f.swaps, fadesThen, f.fades);
                ++fails;
            }
        }
    }
    {   // the scene gone without a stop, or another fade taking the screen, or taking too long: let go, back in once
        f = {};
        SwfState s;
        DWORD now = 100;
        SwfRequest(s, now, 1, hooks);
        Run(s, now, 100);
        f.alive = false;
        Run(s, now, 30);
        if (s.phase != kSwfIdle || f.to != 0.0f || f.swaps != 0) {
            std::printf("FAIL swapfade: the scene gone (phase %d, to %.0f, swaps %d)\n", s.phase, f.to, f.swaps);
            ++fails;
        }
        f = {};
        SwfRequest(s, now, 1, hooks);
        Run(s, now, 100);
        Fade(1.0f, 700);   // the Cinematic flow's fade takes the screen
        const int fades = f.fades;
        Run(s, now, 1000);
        if (s.phase != kSwfIdle || f.fades != fades || f.swaps != 0) {
            std::printf("FAIL swapfade: another fade took the screen (phase %d, fades %d->%d, swaps %d)\n", s.phase, fades,
                        f.fades, f.swaps);
            ++fails;
        }
        f = {};
        f.alive = true;
        SwfRequest(s, now, 1, hooks);
        s.begin = now - kSwfMaxMs - 10;   // as if it had gone on too long
        Run(s, now, 20);
        if (s.phase != kSwfIdle || f.to != 0.0f) {
            std::printf("FAIL swapfade: over the time limit (phase %d, to %.0f)\n", s.phase, f.to);
            ++fails;
        }
    }
    {   // a swap that stops the scene (the next position did not start) ends the fade, and the screen is released
        static SwfState* sp = nullptr;
        f = {};
        SwfState s;
        sp = &s;
        const SwfHooks stopping = {Fade, Mine, [](int) { ++f.swaps; SwfAbort(*sp); }, Alive};
        DWORD now = 100;
        SwfRequest(s, now, 1, stopping);
        for (int i = 0; i < 100; ++i) SwfTick(s, now += 10, stopping);
        if (s.phase != kSwfIdle || f.swaps != 1) {
            std::printf("FAIL swapfade: a swap that stops the scene (phase %d, swaps %d)\n", s.phase, f.swaps);
            ++fails;
        }
    }
    {   // the option off: no fade at all (SwapFadeWanted says no), the swap is at once; the option is saved as "swapfade"
        const bool was = g_hcSwapFade;
        g_hcSwapFade = false;
        const bool off = !SwapFadeWanted();
        g_hcSwapFade = true;
        const bool cinema = SwfCinemaFading();   // no Cinematic fade runs in the test
        const bool on = SwapFadeWanted() == !cinema && g_swf.phase == kSwfIdle;
        g_hcSwapFade = was;
        const auto it = HcOptions().find("swapfade");
        if (!off || !on || it == HcOptions().end() || it->second.b == nullptr) {
            std::printf("FAIL swapfade: the option (off refuses the fade %d, on %d, saved %d)\n", off, on, it != HcOptions().end());
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("swapfade", SelftestSwapfade)
