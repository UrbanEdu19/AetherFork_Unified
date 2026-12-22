// Part of hotcofvie_core.cpp. (1.3.4, O) THREE PEOPLE, "Take turns": a prototype on dev (DESIGN-film-group-meters.md
// section 2, steps (a) and (b)). Behind the option "Three people" (saved `three`, OFF by default).
//
// A scene may have a THIRD person, asked for by the scripts before it starts (`hcthird <lo> <hi>`: the street's "Both of
// you"). She must pass the adult check and the consent gate at the scene's start and again at every swap, fail closed:
// refused, she never joins (the pair plays on as two). Once in, she walks to a spot beside the pair (the game's own
// walk, never a teleport) and waits there with a game clip (arms crossed; or kneeling), her own meter held with a small
// warm-up climb. "Next partner" (`hcnextpartner`, or the swap key held 0.7 s) swaps who is in the pair behind the swap
// fade: the one waiting takes the partner's part in the same position (placed by the pair's clip, as every partner is),
// and the one leaving waits with the clip played from the spot (placed by that clip, not moved by us). The meters are
// per person: the active partner is always meters p[1]; the waiting one's record is kept here and swapped in. The
// Director's cameras, the contact shots, Aim, the faces and the captions follow g_hc.partner: the active pair only.
// At the scene's end her clip is stopped where she is and her reactions are given back; she is dressed again with the
// pair (g_hcBefore). Nothing here waits: the walk, the undress and the clip are asked, then polled once a frame.

// g_hcThree, the option "Three people" (saved `three`, off by default): core_hotcoffee.inl (the page's rows see it)

namespace three {

constexpr DWORD kAskMs = 30000;           // `hcthird` holds this long for the next scene's start
constexpr DWORD kWalkMs = 10000;          // her walk to the spot: then the clip plays where she is
constexpr DWORD kHoldMs = 700;            // the swap key held this long: the next partner (a tap: the next position)
constexpr DWORD kTapMs = 650;             // the keyboard: no repeat of the key this long after the press: it was a tap
constexpr float kSpotSide = 1.9f, kSpotBack = 0.4f;   // the spot: this far to the pair's side and back from its middle
constexpr float kWarmPerS = 0.6f, kWarmCap = 35.0f;   // the waiting one's meter: a small warm-up climb, to a cap
constexpr float kArrived = 0.8f;          // m: at the spot

// The clips the third waits with (the animation library's: tools/anim_library.py): a standing idle by her sex, and the
// game's own kneeling pose (both knees down; held on its last frame)
struct Wait {
    const char* name;
    const char* dictF;
    const char* dictM;
    const char* clip;
    bool loop;
};
const Wait kWaits[2] = {
    {"arms crossed", "ambient@scenarios@stand@armscrossed@female_a@average@base", "ambient@scenarios@stand@armscrossed@male_a@average@base", "base", true},
    {"kneeling", "standard_poses@human@gen_male", "standard_poses@human@gen_male", "pose_kneel_bkneedown", false},
};
int g_wait = 0;   // `three wait arms|kneel`

enum Stage { kNone, kWalking, kWaiting, kInPair };
struct State {
    Stage stage = kNone;
    PedKey third{0, 0};          // the one waiting (or, before a swap, the one asked)
    meters::Person meter;        // her meter while she waits (the active partner's is g_hc.ms.p[1])
    bool haveMeter = false;
    Vec3f spot{};
    float spotH = 0.0f;          // facing the pair
    DWORD at = 0;                // the stage's start
    DressJob dress;              // her undress, asked when she starts to wait
    int swaps = 0;
    // the swap key: pressed with someone waiting, waiting to see whether it is held
    DWORD pressAt = 0, lastSeen = 0;
    bool pressPad = false;
};
State g_s;
PedKey g_ask{0, 0};
DWORD g_askAt = 0;

// ---- pure (the selftest)

// A person may join (or take the partner's part): an adult, and she said yes. Both asked; refused: never joins.
using Check = bool (*)(const PedKey&);
bool MayJoin(const PedKey& p, Check adult, Check consent, std::string& why) {
    if (!p.first) { why = "nobody"; return false; }
    if (!adult(p)) { why = "the adult check"; return false; }
    if (!consent(p)) { why = "she has not said yes"; return false; }
    return true;
}

// (1.3.4, the lead's U1) Why the one named by `hcthird` is not asked the checks at the scene's start ("": she is). The
// street once started its "Both of you" with the second woman as the partner AND as the third: nothing was said.
std::string WhyNotAsked(const PedKey& asked, DWORD agoMs, bool option, const PedKey& partner, const PedKey& player) {
    if (!option) return "Three people is off";
    if (agoMs > kAskMs) return "asked " + std::to_string(agoMs / 1000) + " s before the start (" + std::to_string(kAskMs / 1000) + " s at most)";
    if (asked == partner) return "she is this scene's partner, not a third";
    if (asked == player) return "that is the player";
    return "";
}

// The waiting one's meter, a frame: a small climb while she watches, to a cap (never down: she held it)
void WarmUp(meters::Person& w, float dt) {
    if (w.meter < kWarmCap) w.meter = std::min(kWarmCap, w.meter + kWarmPerS * std::max(0.0f, dt));
    w.best = std::max(w.best, w.meter);
}

// The swap of who is in the pair: the meters' records change places (each keeps her own), the people too
void SwapRecords(meters::Person& active, meters::Person& waiting, PedKey& partner, PedKey& third) {
    std::swap(active, waiting);
    std::swap(partner, third);
}

// The spot beside the pair: kSpotSide m to its right (its heading's), kSpotBack m back, facing the pair's middle
void SpotFor(const Vec3f& origin, float headingDeg, Vec3f& spot, float& faceDeg) {
    const float a = headingDeg * 3.14159265f / 180.0f;
    const float rx = std::cos(a), ry = std::sin(a);     // the right side (GTA: heading 0 faces +y)
    const float fx = -std::sin(a), fy = std::cos(a);    // forward
    spot = {origin.x + rx * kSpotSide - fx * kSpotBack, origin.y + ry * kSpotSide - fy * kSpotBack, origin.z};
    faceDeg = std::fmod(std::atan2(-(origin.x - spot.x), origin.y - spot.y) * 57.2957795f + 720.0f, 360.0f);
}

// ---- the game

bool AdultCheck(const PedKey& p) { return AdultPed(p); }
bool ConsentCheck(const PedKey& p) { return ConsentGate(p); }

const char* WaitDict(const PedKey& p) { return IsMale(p) ? kWaits[g_wait].dictM : kWaits[g_wait].dictF; }

// The game's own walk to the spot (TASK_GO_STRAIGHT_TO_COORD: its parameters as one packed by-value struct in the
// cells after the ped, VISE re-deep ped-flags-anims-tasks 5.3: the speed and the timeout share a cell). Never a teleport.
bool WalkTo(const PedKey& p, const Vec3f& at, float faceDeg) {
    struct alignas(8) Go {
        float x, y, z, pad0;
        float moveBlendRatio;
        std::int32_t timeoutMs;
        std::uint8_t stopAtEnd, pad1[3];
        float distanceToSlide, targetHeadingRad;
        std::uint8_t lookAt[16], pad2[12];
        float lookX, lookY, lookZ, pad3;
    } g{};
    static_assert(sizeof(Go) == 0x50, "VISE re-deep 5.3: 80 bytes");
    g.x = at.x, g.y = at.y, g.z = at.z, g.moveBlendRatio = 1.0f, g.timeoutMs = static_cast<std::int32_t>(kWalkMs), g.stopAtEnd = 1;
    g.distanceToSlide = 0.4f, g.targetHeadingRad = faceDeg * 3.14159265f / 180.0f;
    std::uint64_t cells[10];
    std::memcpy(cells, &g, sizeof cells);
    std::uint64_t r[4] = {};
    return Call("TASK_GO_STRAIGHT_TO_COORD", {p.first, p.second, cells[0], cells[1], cells[2], cells[3], cells[4], cells[5], cells[6], cells[7],
                                              cells[8], cells[9]},
                r);
}

// Her waiting clip: where she stands (no origin), or at the spot (a swap: placed there by the clip, as a scene places)
void PlayWait(const PedKey& p, bool atSpot) {
    const std::uint32_t dict = NameHash(WaitDict(p)), clip = NameHash(kWaits[g_wait].clip);
    if (!EnsureDict(dict)) {
        Log("three: the waiting clip's dictionary %s did not load: %s waits as she is", WaitDict(p), Describe(p).c_str());
        return;
    }
    AnimOpts o;
    o.loop = kWaits[g_wait].loop;
    o.blendIn = 0.5f, o.blendOut = 0.5f;
    if (atSpot) {
        o.origin = true;
        o.pos[0] = g_s.spot.x, o.pos[1] = g_s.spot.y, o.pos[2] = g_s.spot.z;
        o.rot[2] = g_s.spotH;
    }
    PlayOn(2, p, dict, clip, o);
}

// Her undress for the pair (asked as she starts to wait; dressed again with the pair at the scene's end)
void UndressAsk(const PedKey& p) {
    if (g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size()) || !g_hcScenes[g_hc.scene].undress) return;
    Items keep;
    if (HcUndressPlan(p, "the third", &g_hcBefore[p], keep)) DressBegin(g_s.dress, p, keep, "Hot coffee");
}

void Clear(const char* why) {
    if (g_s.stage == kNone) return;
    const PedKey p = g_s.third;
    if (p.first && PedAlive(p)) {
        std::uint64_t r[4] = {};
        if (g_playing[2].dict) Call("STOP_ANIM_TASK", {p.first, p.second, g_playing[2].dict, g_playing[2].clip, hcv_f2u(0.5f)}, r);
        Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {p.first, p.second, 0}, r);   // her reactions back (as ReleaseNpcPartner)
    }
    g_playing[2] = PlayingAnimRec{};
    if (g_s.dress.state == 1) {
        std::uint64_t r[4] = {};
        Call(kRelease, {g_s.dress.req}, r);
    }
    Log("three: %s %s (%s; %d swap(s); her meter %.0f)", p.first ? Describe(p).c_str() : "nobody", "is let go where she is", why, g_s.swaps,
        g_s.haveMeter ? g_s.meter.meter : 0.0f);
    g_s = State{};
}

}  // namespace three

// ---- the hooks (core_hotcoffee.inl, core_swapfade.inl, core_frame.inl)

// A scene started (g_hc.on): the third asked for within kAskMs joins when she may (fail closed)
void ThreeSceneStarted() {
    using namespace three;
    const PedKey asked = g_ask;
    const DWORD askedAt = g_askAt;
    g_ask = {0, 0};
    if (!asked.first) return;   // nobody named: a scene for two, nothing to say
    std::string why = WhyNotAsked(asked, GetTickCount() - askedAt, g_hcThree, g_hc.partner, PlayerPed());
    if (!why.empty()) {   // (U1) said, every time: a named third who does not join
        Log("three: %s does not join (%s): the pair plays as two", Describe(asked).c_str(), why.c_str());
        return;
    }
    if (!MayJoin(asked, AdultCheck, ConsentCheck, why)) {
        Log("three: %s does not join (%s): the pair plays as two", Describe(asked).c_str(), why.c_str());
        return;
    }
    g_s = State{};
    g_s.third = asked;
    g_s.meter = g_hc.ms.n > 1 ? g_hc.ms.p[1] : meters::Person{};   // her own record, from the scene's start values
    g_s.meter.name = Describe(asked).substr(0, Describe(asked).find(','));
    g_s.haveMeter = g_hc.split && g_hc.ms.n > 1;
    SpotFor(g_hc.origin, g_hc.originH, g_s.spot, g_s.spotH);
    std::uint64_t r[4] = {};
    Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {asked.first, asked.second, 1}, r);   // she keeps still (as HoldStill)
    const bool walks = WalkTo(asked, g_s.spot, g_s.spotH);
    g_s.stage = kWalking, g_s.at = GetTickCount();
    Log("three: %s joins the scene: she walks to her spot %.2f %.2f %.2f (%s), then waits (%s)", Describe(asked).c_str(), g_s.spot.x, g_s.spot.y,
        g_s.spot.z, walks ? "the game's walk" : "the walk was not taken: she waits where she is", kWaits[g_wait].name);
}

void ThreeSceneEnded(const char* why) { three::Clear(why); }

// Someone waits who may take the partner's part now
bool ThreeSwapWill() {
    using namespace three;
    return g_hcThree && g_hc.on && g_hc.state == 0 && !CinHolds() && g_s.stage == kWaiting && PedAlive(g_s.third) && PedAlive(g_hc.partner);
}

// Behind the swap fade's black: the one waiting takes the partner's part (checked again: adult, consent), the one
// leaving waits at the spot with the clip played from there
void ThreeSwapNow() {
    using namespace three;
    if (!ThreeSwapWill()) { Log("three: next partner: not now (nobody waiting, or the scene is not playing its loop)"); return; }
    std::string why;
    if (!MayJoin(g_s.third, AdultCheck, ConsentCheck, why)) {   // a no ends it for her: let go where she is
        Log("three: next partner: %s does not take the part (%s)", Describe(g_s.third).c_str(), why.c_str());
        Clear("a refusal at the swap: she leaves the scene");
        return;
    }
    const PedKey leaving = g_hc.partner, coming = g_s.third;
    if (g_s.haveMeter && g_hc.ms.n > 1) SwapRecords(g_hc.ms.p[1], g_s.meter, g_hc.partner, g_s.third);   // each keeps her own meter
    else std::swap(g_hc.partner, g_s.third);
    g_sel = coming;   // the pair's clip takes the selected person (Partner)
    g_npcPartner = coming;
    if (g_hc.split) HcMetersSync();
    // the pair: the same position, from the same phase, the new partner placed by the clip as every partner is
    const float ph = g_hc.phase;
    const bool played = HcPlay(ph, 0.2f);
    PlayWait(leaving, true);   // the one leaving: placed at the spot by her waiting clip
    UndressAsk(coming);
    ++g_s.swaps;
    Log("three: next partner: %s takes the part, %s waits at the spot (swap %d%s)", Describe(coming).c_str(), Describe(leaving).c_str(), g_s.swaps,
        played ? "" : "; the pair's clip did not start");
}

// `hcnextpartner` and the held swap key: through the swap fade when it is wanted
void ThreeNextPartner() {
    if (!ThreeSwapWill()) { Log("three: next partner: nobody waits (Three people %s)", g_hcThree ? "on" : "off"); return; }
    if (SwapFadeWanted()) SwapFadeRequest(kSwapPartnerDir);
    else ThreeSwapNow();
}

// The swap key pressed in a scene: true when someone waits (then it is a tap or a hold: decided in ThreeTick)
bool ThreeSwapPress(bool pad) {
    using namespace three;
    if (!ThreeSwapWill()) return false;
    g_s.pressAt = g_s.lastSeen = GetTickCount();
    g_s.pressPad = pad;
    return true;
}
void ThreeSwapRepeat() {   // the keyboard's repeat of the held key
    if (three::g_s.pressAt) three::g_s.lastSeen = GetTickCount();
}

// Every frame
void ThreeTick() {
    using namespace three;
    if (g_s.stage == kNone) return;
    const DWORD now = GetTickCount();
    static DWORD last = now;
    const float dt = std::clamp((now - last) / 1000.0f, 0.0f, 0.1f);
    last = now;
    if (!g_hc.on) { Clear("the scene ended"); return; }
    if (!PedAlive(g_s.third)) { Clear("she is gone"); return; }
    if (g_s.pressAt) {   // the swap key: held, or a tap
        const bool held = g_s.pressPad ? PadDown(Pad::X) : now - g_s.lastSeen < kTapMs;
        if (held && now - g_s.pressAt >= kHoldMs) {
            g_s.pressAt = 0;
            ThreeNextPartner();
        } else if (!held) {
            g_s.pressAt = 0;
            HcSwap();   // a tap: the next position, as without a third
        }
    }
    if (g_s.stage == kWalking) {
        Vec3f at;
        float h = 0.0f;
        const bool there = PosOf(g_s.third, at, h) && std::hypot(at.x - g_s.spot.x, at.y - g_s.spot.y) < kArrived;
        if (there || now - g_s.at > kWalkMs) {
            PlayWait(g_s.third, false);   // where she stands: no move of ours
            UndressAsk(g_s.third);
            g_s.stage = kWaiting, g_s.at = now;
            Log("three: %s waits %s (%s)", Describe(g_s.third).c_str(), there ? "at her spot" : "where her walk ended", kWaits[g_wait].name);
        }
    }
    if (g_s.dress.state == 1) DressPoll(g_s.dress, now);
    if (g_s.stage == kWaiting && g_s.haveMeter) WarmUp(g_s.meter, dt);
}

// `three`: the state; `three wait arms|kneel`: the waiting clip
void ThreeCommand(const std::string& arg) {
    using namespace three;
    const std::string a = Lower(Trim(arg));
    if (a == "wait arms" || a == "wait kneel") {
        g_wait = a == "wait kneel" ? 1 : 0;
        Log("three: the one waiting %s", kWaits[g_wait].name);
        return;
    }
    Log("three: Three people %s; %s%s; asked: %s; the waiting clip: %s", g_hcThree ? "on" : "off",
        g_s.stage == kNone ? "nobody waits" : (Describe(g_s.third) + (g_s.stage == kWalking ? " walks to her spot" : " waits")).c_str(),
        g_s.haveMeter ? (", her meter " + std::to_string(static_cast<int>(g_s.meter.meter))).c_str() : "",
        g_ask.first && GetTickCount() - g_askAt < kAskMs ? Describe(g_ask).c_str() : "nobody", kWaits[g_wait].name);
}

// `hcthird <lo> <hi> | clear`: the third for the next scene (the scripts, before the start; held kAskMs)
void ThreeAskCommand(const std::string& arg) {
    using namespace three;
    std::istringstream is(arg);
    std::string lo, hi;
    is >> lo >> hi;
    if (Lower(lo) == "clear") { g_ask = {0, 0}; Log("hcthird: cleared"); return; }
    const PedKey p{std::strtoull(lo.c_str(), nullptr, 16), std::strtoull(hi.c_str(), nullptr, 16)};
    if (!g_hcThree) { Log("hcthird: refused (Three people is off)"); return; }
    if (p.first && p == g_sel) { Log("hcthird: refused (she is the one selected: the next scene's partner, not a third)"); return; }   // (U1)
    std::string why;
    if (!MayJoin(p, AdultCheck, ConsentCheck, why)) { Log("hcthird: refused (%s)", why.c_str()); return; }
    g_ask = p, g_askAt = GetTickCount();
    Log("hcthird: %s joins the next scene (asked within %lu s)", Describe(p).c_str(), static_cast<unsigned long>(kAskMs / 1000));
}
