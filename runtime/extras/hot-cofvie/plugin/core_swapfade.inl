// Part of hotcofvie_core.cpp: the quick fade round a change of position (1.3.2; the Hot coffee page's "Fade between
// positions", on by default). The owner, 2026-12-15: "For now I think maybe a quick fade might work. Just so that going
// from one position to the other isn't just a quick jump."
//
//   Idle -> FadingOut (kSwfOutMs) -> Black (the swap, once; held kSwfBlackMs for the new pose to settle)
//        -> FadingIn (kSwfInMs) -> Idle
//
// The black is the Cinematic flow's own (CinFade, core_cinema.inl, drawn by CinDraw): there is no second way to darken
// the screen, and the same guard (kCinBlackMax) and the same end of the core clear it. One fade holds one swap, so two
// swaps in one fade and a stuck black are not possible. (1.3.2, the lead's order: a mod that drives ours, the ViceNet
// bridge, presses the swap key every 600 ms to walk to a position, and one fade takes about 620 ms) A request while a
// swap fade is in flight is QUEUED, in order, up to kSwfQueueMax: each plays through its own fade as the one before
// ends; a stop, the scene gone, another fade taking the screen or the time guard clear the queue. Before, such a
// request swapped at once, a jump under the black.
// The fade comes back in when: the scene stops (HcStop -> SwapFadeStop here, CinStopped releases the screen), the
// scene is gone without a stop (SwfTick: alive), another fade took the screen (the Cinematic flow's: ours lets it go
// and does not touch it), the whole thing takes over kSwfMaxMs (its own guard), and a core reload (the state is lost
// with the core, and so is the black: a fresh core draws none). A swap that is refused fades not at all (HcSwap), and
// while a Cinematic fade runs there is no swap fade (SwapFadeWanted). Only timers and CinFade calls run in the tick.
//
// The state machine takes its clock and its four hooks as arguments, so selftests/swapfade.inl drives it with a fake
// clock and a fake swap.

enum SwfPhase { kSwfIdle, kSwfOut, kSwfBlack, kSwfIn };
constexpr DWORD kSwfOutMs = 180, kSwfBlackMs = 120, kSwfInMs = 260;
constexpr DWORD kSwfMaxMs = 1500;   // a swap fade still going after this: let go, and the screen cleared
constexpr int kSwfQueueMax = 8;     // swaps asked during a fade, waiting their turn

struct SwfState {
    int phase = kSwfIdle;
    DWORD begin = 0, at = 0;   // the request, and the phase's start
    DWORD token = 0;           // the fade it started last (hooks.fade's answer): the screen is ours while it is the current one
    int dir = 1;
    int queue[kSwfQueueMax] = {};   // the directions asked during a fade, oldest first
    int queued = 0;
};
struct SwfHooks {
    DWORD (*fade)(float to, DWORD ms);   // start a fade of the screen's black; answers its token
    bool (*mine)(DWORD token);           // the screen's fade is still that one
    void (*swap)(int dir);               // do the swap
    bool (*alive)();                     // the scene is still on
    bool (*will)(int dir) = nullptr;     // a queued swap will happen now (nullptr: always): one that will not goes to swap at
                                         // once, without a fade (HcSwapNow says why)
};

void SwfBegin(SwfState& s, DWORD now, int dir, const SwfHooks& h) {
    s.phase = kSwfOut, s.begin = s.at = now, s.dir = dir;
    s.token = h.fade(1.0f, kSwfOutMs);
}

// A request: from Idle it starts the fade; during a fade it waits its turn (false: the queue is full, dropped).
bool SwfRequest(SwfState& s, DWORD now, int dir, const SwfHooks& h) {
    if (s.phase == kSwfIdle) {
        SwfBegin(s, now, dir, h);
        return true;
    }
    if (s.queued >= kSwfQueueMax) return false;
    s.queue[s.queued++] = dir;
    return true;
}

// The scene stopped: forgotten, the waiting swaps too. The screen is released by whoever stopped it (CinStopped), not here.
void SwfAbort(SwfState& s) {
    s.phase = kSwfIdle;
    s.queued = 0;
}

// The fade over: the next waiting swap, through its own fade (one that will not happen: at once, and the next)
void SwfNext(SwfState& s, DWORD now, const SwfHooks& h) {
    while (s.phase == kSwfIdle && s.queued > 0) {
        const int dir = s.queue[0];
        for (int i = 1; i < s.queued; ++i) s.queue[i - 1] = s.queue[i];
        --s.queued;
        if (!h.will || h.will(dir)) SwfBegin(s, now, dir, h);
        else h.swap(dir);
    }
}

void SwfTick(SwfState& s, DWORD now, const SwfHooks& h) {
    if (s.phase == kSwfIdle) return;
    if (!h.alive() || now - s.begin > kSwfMaxMs) {   // gone, or taking too long: back in, if the screen is still ours
        if (h.mine(s.token)) h.fade(0.0f, kSwfInMs);
        SwfAbort(s);
        return;
    }
    if (!h.mine(s.token)) {   // another fade (the Cinematic flow's) took the screen: not ours to bring back
        SwfAbort(s);
        return;
    }
    switch (s.phase) {
    case kSwfOut:
        if (now - s.at < kSwfOutMs) return;
        s.phase = kSwfBlack, s.at = now;   // before the swap: a swap that stops the scene (SwfAbort) ends it here
        h.swap(s.dir);                     // the one swap of this fade
        return;
    case kSwfBlack:
        if (now - s.at < kSwfBlackMs) return;
        s.token = h.fade(0.0f, kSwfInMs);
        s.phase = kSwfIn, s.at = now;
        return;
    case kSwfIn:
        if (now - s.at >= kSwfInMs + 60) {   // and one more frame of it
            s.phase = kSwfIdle;
            SwfNext(s, now, h);
        }
        return;
    }
}

SwfState g_swf;

DWORD SwfHookFade(float to, DWORD ms) {
    CinFade(to, ms);
    return g_cin.fadeAt;
}
bool SwfHookMine(DWORD token) { return g_cin.fadeAt == token && !g_cin.laterAt; }
// (1.3.4, core_three.inl) "Next partner" rides the same fade: its own direction code
constexpr int kSwapPartnerDir = 100;
void ThreeSwapNow();
bool ThreeSwapWill();
void SwfHookSwap(int dir) {
    if (dir == kSwapPartnerDir) ThreeSwapNow();
    else HcSwapNow(dir);
}
bool SwfHookAlive() { return HcActive(); }
bool SwfHookWill(int dir) { return dir == kSwapPartnerDir ? ThreeSwapWill() : HcSwapWill(dir); }
const SwfHooks kSwfHooks = {SwfHookFade, SwfHookMine, SwfHookSwap, SwfHookAlive, SwfHookWill};

// The Cinematic flow's black is in use: shown, fading, or one waiting to start.
bool SwfCinemaFading() {
    const DWORD now = GetTickCount();
    return g_cin.laterAt || g_cin.to > 0.004f || CinAlphaAt(g_cin, now) > 0.004f || !CinFadeDone();
}

bool SwapFadeWanted() { return g_hcSwapFade && g_swf.phase == kSwfIdle && !SwfCinemaFading(); }
bool SwapFadeBusy() { return g_swf.phase != kSwfIdle; }
void SwapFadeRequest(int dir) {
    const bool waits = g_swf.phase != kSwfIdle;
    if (!SwfRequest(g_swf, GetTickCount(), dir, kSwfHooks))
        Log(kLogNoSwap, (std::to_string(kSwfQueueMax) + " changes already wait their turn: this one is dropped").c_str());
    else if (waits)
        Log(kLogSwapWaits, g_swf.queued);   // (not "next position:": a reader takes that for a refusal)
}
void SwapFadeStop() { SwfAbort(g_swf); }
void SwapFadeTick() { SwfTick(g_swf, GetTickCount(), kSwfHooks); }
