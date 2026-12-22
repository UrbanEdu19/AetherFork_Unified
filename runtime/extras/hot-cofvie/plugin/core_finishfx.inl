// Part of hotcofvie_core.cpp: the finish effect (1.3.3, the lead's item H; the owner's wish 2026-12-16: a visible fluid
// effect at a scene's finish). Proven in the game on research/on-dev (`rfx` / `rwet`, core_research.inl there, the lead's
// pictures board\fx2_sheet.jpg): the game's own "core" particle asset, its water jet started looped on his tip bone
// (mh_c_penistip) follows the bone, white with the colour call; scale 0.03 is a short thin stream, 0.1 an arc of about
// half a metre; live handles, clean stops, no crash in ten starts. The wet look: the game's wetness and sweat, which it
// dries by itself (put on again while it is wanted).
//
// At his finish (the scene's finish today; each man's own finish once the split meters land): 4 to 6 pulses of the jet
// from his tip, each 0.4 s falling to 0.25 s with 0.35 s gaps, the scale falling from 0.08 to 0.03, white; the jet follows
// the bone as it is posed (after the Aim): no rotation of ours. When the tip is inside her the jet is hidden by itself (no
// special case). Then the wet look on both for the afterglow: wetness and sweat 0.5, eased out over 30 s, then each put
// back as it was. One log line a finish: "finish effect: 5 pulses from Jason's tip (asset loaded), wet look 30 s".
//
// Guards: the asset is asked for at the scene's start and never waited for (not loaded at the finish: no pulses, said in
// that line); a start the game refuses ends the pulses; the pulses stop at once on a stop that is not the finish's natural
// end (B, moving, a fault: HcStop), when he is gone, after kFfxMaxMs, and when the core unloads (FfxGuard); after a
// finish they run out by themselves (under 4 s). The wet look ends at 30 s, for one who is gone, at the next scene's
// start and when the core unloads (put back). Nothing runs in the pose pass; only timers and these calls in the tick.
// The male part is the body detail's: the jet starts only on one AdultPed passes (fail closed) whose skeleton has the
// tip bone; the "core" asset is the game's own and is never released.
//
// The pulses' run takes its clock and its three hooks as arguments, so selftests/finishfx.inl drives it with a fake
// clock and fake natives.

constexpr std::uint32_t kFfxAsset = 0xC27BFEA1u;    // "core" (the engine's hash of the name)
constexpr std::uint32_t kFfxEffect = 0x7E44F582u;   // "water_cannon_jet"
constexpr const char* kFfxTip = "mh_c_penistip";
constexpr DWORD kFfxGapMs = 350, kFfxLongMs = 400, kFfxShortMs = 250;
constexpr DWORD kFfxMaxMs = 5000;                   // the pulses' own guard from the finish
constexpr float kFfxScaleFrom = 0.08f, kFfxScaleTo = 0.03f;
constexpr float kFfxWet = 0.5f, kFfxWetSeconds = 30.0f;
constexpr DWORD kFfxWetEveryMs = 500;               // the game dries it: put on again

namespace ffx {
struct Pulse {
    DWORD at = 0, ms = 0;   // from the finish
    float scale = 0.0f;
};

// The pulses for a finish: 4 to 6 (by the seed), each kFfxLongMs falling to kFfxShortMs with kFfxGapMs between,
// the scale falling from kFfxScaleFrom to kFfxScaleTo
std::vector<Pulse> Schedule(unsigned seed) {
    const int n = 4 + static_cast<int>(seed % 3);
    std::vector<Pulse> out;
    DWORD at = 0;
    for (int i = 0; i < n; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(n - 1);
        Pulse p;
        p.at = at;
        p.ms = static_cast<DWORD>(static_cast<float>(kFfxLongMs) - static_cast<float>(kFfxLongMs - kFfxShortMs) * k + 0.5f);
        p.scale = kFfxScaleFrom + (kFfxScaleTo - kFfxScaleFrom) * k;
        out.push_back(p);
        at += p.ms + kFfxGapMs;
    }
    return out;
}

struct Hooks {
    bool (*alive)();            // he is still there
    int (*start)(float scale);  // one pulse started: its handle (0 or less: refused)
    void (*stop)(int handle);   // a pulse stopped and removed
    bool (*hold)() = nullptr;   // (1.3.4, the lead's Z) true: a pulse due now is skipped (he is being undressed again)
};

struct Run {
    bool on = false;
    DWORD t0 = 0;
    std::vector<Pulse> p;
    int next = 0;               // the next pulse
    int handle = 0;             // the pulse running (0: none)
    DWORD until = 0;            // its end
    int played = 0;
    int skipped = 0;            // (Z) pulses skipped while he was being undressed again
    std::string ended;          // why it ended ("done": all played)
};

void Begin(Run& r, DWORD now, unsigned seed) {
    r = Run{};
    r.on = true;
    r.t0 = now;
    r.p = Schedule(seed);
}

void Stop(Run& r, const Hooks& h, const char* why) {
    if (r.handle > 0) h.stop(r.handle);
    r.handle = 0;
    if (r.on) r.ended = why;
    r.on = false;
}

// One step: the running pulse ends at its time, the next starts at its own; he gone, a refused start or kFfxMaxMs: stopped
void Step(Run& r, DWORD now, const Hooks& h) {
    if (!r.on) return;
    if (!h.alive()) { Stop(r, h, "he is gone"); return; }
    if (now - r.t0 > kFfxMaxMs) { Stop(r, h, "its time is up"); return; }
    if (r.handle > 0 && now >= r.until) {
        h.stop(r.handle);
        r.handle = 0;
    }
    if (r.handle == 0 && r.next < static_cast<int>(r.p.size()) && now - r.t0 >= r.p[r.next].at) {
        const Pulse& q = r.p[r.next++];
        if (h.hold && h.hold()) {   // (Z) never from a body the game has just dressed: this one is skipped
            ++r.skipped;
        } else {
            const int handle = h.start(q.scale);
            if (handle <= 0) { Stop(r, h, "the game refused the effect"); return; }
            r.handle = handle;
            r.until = now + q.ms;
            ++r.played;
        }
    }
    if (r.handle == 0 && r.next >= static_cast<int>(r.p.size())) {
        r.on = false;
        r.ended = "done";
    }
}

// What the finish does about the pulses: 0 none (the text says why), 1 play them
int Decide(bool optionOn, bool haveHim, bool loaded, const char*& why) {
    if (!optionOn) { why = "the effect is off"; return 0; }
    if (!haveHim) { why = "no tip bone on either"; return 0; }
    if (!loaded) { why = "no pulses: the asset was not loaded yet"; return 0; }
    why = "asset loaded";
    return 1;
}

// The wet look's amount t s after the finish: the peak, eased out to 0 over secs (a half cosine)
float WetAt(float t, float peak, float secs) {
    if (t <= 0.0f) return peak;
    if (t >= secs) return 0.0f;
    return peak * 0.5f * (1.0f + std::cos(3.14159265f * t / secs));
}
}  // namespace ffx

struct FfxWas {
    PedKey ped{};
    float wet = 0.0f, sweat = 0.0f;
};
struct FfxGame {
    ffx::Run run;
    PedKey him{};
    int bone = -1;
    std::string who;
    bool wetOn = false;
    DWORD wetAt = 0, wetNext = 0;
    std::vector<FfxWas> was;
};
FfxGame g_ffx;

bool FfxAlive() { return PedAlive(g_ffx.him); }
bool HcRedressing(const PedKey& p);   // core_hotcoffee.inl: an undress again of p in flight (the game dressed p during the scene)
bool FfxHold() { return HcRedressing(g_ffx.him); }

int FfxStartPulse(float scale) {
    std::uint64_t r[4] = {};
    Call("USE_PARTICLE_FX_ASSET", {kFfxAsset}, r);
    // effect, the ped, its bone, the offset (0) and the rotation (0: along the bone as posed), the scale, three axes
    // flips (none), one ignored and one unknown (0, as the research's starts)
    const std::vector<std::uint64_t> cells = {kFfxEffect, g_ffx.him.first, g_ffx.him.second, static_cast<std::uint32_t>(g_ffx.bone), 0, 0, 0, 0,
                                              hcv_f2u(scale), 0, 0, 0, 0, 0};
    if (!Call("_START_PTFX_LOOPED_ON_ENTITY_BONE", cells, r)) return 0;
    const int handle = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    if (handle > 0) Call("SET_PARTICLE_FX_LOOPED_COLOUR", {static_cast<std::uint32_t>(handle), hcv_f2u(1.0f), hcv_f2u(1.0f), hcv_f2u(1.0f), 0}, r);
    return handle;
}

void FfxStopPulse(int handle) {
    std::uint64_t r[4] = {};
    Call("STOP_PARTICLE_FX_LOOPED", {static_cast<std::uint32_t>(handle), 0}, r);
    Call("REMOVE_PARTICLE_FX", {static_cast<std::uint32_t>(handle), 0}, r);
}

const ffx::Hooks kFfxHooks = {FfxAlive, FfxStartPulse, FfxStopPulse, FfxHold};

float FfxRead(const char* native, const PedKey& p) {
    std::uint64_t r[4] = {};
    return Call(native, {p.first, p.second}, r) ? hcv_u2f(r[0]) : 0.0f;
}

void FfxWetPut(const PedKey& p, float wet, float sweat) {
    std::uint64_t r[4] = {};
    if (wet < 0.01f) Call("CLEAR_PED_WETNESS", {p.first, p.second}, r);
    else Call("_SET_PED_WETNESS_AMOUNT", {p.first, p.second, hcv_f2u(wet)}, r);
    if (sweat < 0.01f) Call("_CLEAR_PED_SWEAT", {p.first, p.second}, r);
    else Call("SET_PED_SWEAT", {p.first, p.second, hcv_f2u(sweat)}, r);
}

// The wet look over: each one still there put back as before
void FfxWetEnd(const char* why) {
    if (!g_ffx.wetOn) return;
    int n = 0;
    for (const FfxWas& w : g_ffx.was)
        if (PedAlive(w.ped)) {
            FfxWetPut(w.ped, w.wet, w.sweat);
            ++n;
        }
    g_ffx.wetOn = false;
    g_ffx.was.clear();
    Log("finish effect: the wet look ended (%s): %d put back as before", why, n);
}

void FfxWetBegin(DWORD now, const std::vector<PedKey>& peds) {
    FfxWetEnd("a new one");
    for (const PedKey& p : peds)
        if (p.first && PedAlive(p)) g_ffx.was.push_back({p, FfxRead("_GET_PED_WETNESS_AMOUNT", p), FfxRead("_GET_PED_SWEAT", p)});
    g_ffx.wetOn = !g_ffx.was.empty();
    g_ffx.wetAt = now;
    g_ffx.wetNext = now;
}

// An unloading core: a pulse left would run on, a wet look would stay
struct FfxGuard {
    ~FfxGuard() {
        if (g_ffx.run.handle > 0) FfxStopPulse(g_ffx.run.handle);
        for (const FfxWas& w : g_ffx.was)
            if (w.ped.first) FfxWetPut(w.ped, w.wet, w.sweat);
    }
};
FfxGuard g_ffxGuard;

// A scene starts: the asset asked for (no wait: the finish looks whether it loaded); a wet look still on is put back
void FinishFxSceneStart() {
    FfxWetEnd("a new scene");
    if (g_ffx.run.on) ffx::Stop(g_ffx.run, kFfxHooks, "a new scene");
    if (!g_hcFinishFx) return;
    std::uint64_t r[4] = {};
    Call("REQUEST_NAMED_PTFX_ASSET", {kFfxAsset}, r);
}

// Him: the player, else the partner, whose skeleton has the tip bone and whom the adult check passes (fail closed)
bool FfxFindHim(const PedKey& player, const PedKey& partner) {
    for (const PedKey& p : {player, partner}) {
        if (!p.first || !PedAlive(p) || !AdultPed(p)) continue;
        const int bi = pose::BoneIndex(p, kFfxTip);   // (a plain native read, in the tick: nothing in the pose pass)
        if (bi > 0) {
            g_ffx.him = p;
            g_ffx.bone = bi;
            const int ch = CharOf(p);
            g_ffx.who = ch >= 0 ? std::string(kCharTitle[ch]) + "'s" : std::string("his");
            return true;
        }
    }
    return false;
}

// The one who finished is a man with the tip the effect plays from (the split meters ask before his own finish's pulses)
bool FinishFxIsHim(const PedKey& p) {
    return p.first && PedAlive(p) && AdultPed(p) && pose::BoneIndex(p, kFfxTip) > 0;
}

// His finish: the pulses from his tip and the wet look on both; one log line. pulses / wet: which of the two (the split
// meters play the pulses at his own finish and the wet look at the scene's; one meter: both at the scene's finish)
void FinishFxAtFinish(DWORD now, const PedKey& player, const PedKey& partner, bool pulses, bool wet) {
    std::string line;
    if (pulses) {
        if (g_ffx.run.on) ffx::Stop(g_ffx.run, kFfxHooks, "another finish");
        const bool him = g_hcFinishFx && FfxFindHim(player, partner);
        bool loaded = false;
        if (him) {
            std::uint64_t r[4] = {};
            loaded = Call("HAS_NAMED_PTFX_ASSET_LOADED", {kFfxAsset}, r) && (r[0] & 0xFF) != 0;
            if (!loaded) Call("REQUEST_NAMED_PTFX_ASSET", {kFfxAsset}, r);   // for the next finish
        }
        const char* why = "";
        char fx[96];
        if (ffx::Decide(g_hcFinishFx, him, loaded, why)) {
            ffx::Begin(g_ffx.run, now, static_cast<unsigned>(now / 7));
            std::snprintf(fx, sizeof fx, "%zu pulses from %s tip (%s)", g_ffx.run.p.size(), g_ffx.who.c_str(), why);
            ffx::Step(g_ffx.run, now, kFfxHooks);   // the first pulse at once
        } else {
            std::snprintf(fx, sizeof fx, "%s", why);
        }
        line = fx;
    }
    if (wet) {
        if (g_hcWetAfter) FfxWetBegin(now, {player, partner});
        line += line.empty() ? "" : ", ";
        line += g_hcWetAfter ? (g_ffx.wetOn ? "wet look 30 s" : "no wet look (nobody there)") : "the wet look is off";
    }
    if (!line.empty()) Log("finish effect: %s", line.c_str());
}

// A scene ends: finished (its natural end after the finish): the pulses run out by themselves; any other stop: at once
void FinishFxStop(const char* why, bool finished) {
    if (!finished && g_ffx.run.on) {
        ffx::Stop(g_ffx.run, kFfxHooks, why);
        Log("finish effect: the pulses stopped (%s) after %d", why, g_ffx.run.played);
    }
}

void FinishFxTick() {
    const DWORD now = GetTickCount();
    if (g_ffx.run.on) {
        const int skippedWas = g_ffx.run.skipped;
        ffx::Step(g_ffx.run, now, kFfxHooks);
        if (g_ffx.run.skipped != skippedWas)
            Log("finish effect: a pulse skipped: he is being undressed again (the game dressed him; %d skipped)", g_ffx.run.skipped);
        if (!g_ffx.run.on && g_ffx.run.ended != "done")
            Log("finish effect: the pulses ended (%s) after %d of %zu", g_ffx.run.ended.c_str(), g_ffx.run.played, g_ffx.run.p.size());
    }
    if (g_ffx.wetOn && now >= g_ffx.wetNext) {
        g_ffx.wetNext = now + kFfxWetEveryMs;
        const float t = (now - g_ffx.wetAt) / 1000.0f;
        if (t >= kFfxWetSeconds) {
            FfxWetEnd("its 30 s are up");
            return;
        }
        const float v = ffx::WetAt(t, kFfxWet, kFfxWetSeconds);
        for (const FfxWas& w : g_ffx.was)
            if (PedAlive(w.ped)) FfxWetPut(w.ped, std::max(v, w.wet), std::max(v, w.sweat));
    }
}

// `finishfx`: the state; `finishfx play`: the finish's effect now on the scene's pair (or the player alone), as at a
// finish; `finishfx off`: the pulses stopped and the wet look put back
void FinishFxCommand(const std::string& arg) {
    const std::string a = Lower(arg);
    if (a == "play") {
        FinishFxAtFinish(GetTickCount(), PlayerPed(), g_hc.on ? g_hc.partner : PedKey{}, true, true);
        return;
    }
    if (a == "off") {
        if (g_ffx.run.on) ffx::Stop(g_ffx.run, kFfxHooks, "asked");
        FfxWetEnd("asked");
        Log("finish effect: off (nothing runs)");
        return;
    }
    if (!a.empty()) {
        Log("finishfx: refused: finishfx [play | off]");
        return;
    }
    std::uint64_t r[4] = {};
    const bool loaded = Call("HAS_NAMED_PTFX_ASSET_LOADED", {kFfxAsset}, r) && (r[0] & 0xFF) != 0;
    Log("finish effect: the option %s, the wet look %s; the asset %s; pulses %s (%d played); wet look %s", g_hcFinishFx ? "on" : "off",
        g_hcWetAfter ? "on" : "off", loaded ? "loaded" : "not loaded", g_ffx.run.on ? "running" : "not running", g_ffx.run.played,
        g_ffx.wetOn ? "on" : "off");
}
