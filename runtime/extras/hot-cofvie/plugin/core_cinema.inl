// Part of hotcofvie_core.cpp: the cinematic scene flow (the Hot coffee page's "Cinematic" option, on by default).
//
// Round a scene's loop:
//   1. the screen fades to black (kCinFadeOutMs) while nothing has moved yet; behind the black the pair is placed and
//      undressed, the scene starts and the camera takes its first shot (kCinSettleMs);
//   2. the enter clip (one slow first stroke in) plays as the screen clears (kCinFadeInMs), seen from a wide shot;
//   3. the loop: the game as without this option (the player's camera choice);
//   4. on a finish, the ending clip (the strokes speeding up, a deep hold while the climax's pulses run through both,
//      the afterglow) with camera cuts: close as it builds, tight and low on the climax, high and wide after;
//   5. the exit clip (pulling back), then black again while the pair is let go (standing where they are), and the
//      screen clears.
// A scene without these clips (hotcoffee.ini: enter / ending / exit; tools/pose_builder.py STAGES) still gets the
// fades and the finish's cut; losing the mood fades out too.
//
// The black is the core's own full-screen rectangle, drawn each frame (VI's screen-fade natives are renamed and not
// known yet): it can never outlive the core, and a guard clears it once it has been fully black for kCinBlackMax ms,
// whatever the stage. Not tried in the game yet (2026-12-11).

bool g_hcCinema = true;
HC_OPTION("cinema", g_hcCinema)   // saved in hotcoffee_options.ini (core_frame.inl)

enum CinStage { kCinOff, kCinIn, kCinEnter, kCinLoop, kCinEnding, kCinExit, kCinOut };
const char* const kCinStageNames[] = {"off", "fading in", "enter", "loop", "ending", "exit", "fading out"};

// The fades are eased (smoothstep). The picture comes back only once what happened behind the black has settled: at
// the start the scene camera's first shot is up and the enter clip has blended in (kCinSettleMs), at the end the
// player's camera is back and the pair have blended out of the clip to standing (kCinStandMs); then it clears slowly
// (the owner, 2026-12-12: "easier fade to black and slower fade out, preferably after the camera already changed";
// the limbs moving and heads turning as the picture cleared were those blends).
constexpr DWORD kCinFadeOutMs = 700, kCinFadeInMs = 1700, kCinEndOutMs = 900, kCinEndInMs = 1700;
constexpr DWORD kCinSettleMs = 450, kCinStandMs = 700;
constexpr DWORD kCinBlackMax = 5000;       // fully black longer than this: cleared, whatever the stage
constexpr DWORD kCinNoClipEndMs = 3000;    // a finish without an ending clip (or the mood gone): this long, then out
// The ending clip's times (pose_builder: ENDING_BUILD, ENDING_HOLD): the deep hold and the afterglow begin
constexpr float kCinClimaxAt = 4.0f, kCinAfterAt = 6.4f;
constexpr float kCinHudEnding = 2.5f;      // the HUD (FINISHED) stays this long into the ending
// A stage clip's task ends before the clip's length (the partner's enter: status 8, then 7, at 2.36 to 2.39 s of
// 2.53: 2026-12-12), and a partner without a task is the game's to take: in the gap before the next clip began (0.1 s
// before the end) the game took Lucia, and the loop never held on her again. The next clip starts this long before.
constexpr float kCinLead = 0.4f;

// The camera's shots (CamTick, kCamCinema): round the pair's middle, as the presets; yaw from the side the camera was
// on when the flow took over (CinSideCapture: the game's camera at the start, the player's view at the ending), so the
// cuts keep to one side of the pair (2026-12-12 in the game: the ending's shots, turned from the player's heading,
// crossed to the far side of the pair, into the sun: silhouettes); the distance for the pair's size (d0 + dk * size),
// pushed in (push < 0) or pulled out over the shot.
struct CinShotDef {
    const char* name;
    float yaw, pitch, d0, dk, fov, push;
    bool faces;   // aimed at the two faces (else the pair's middle)
};
enum { kShotOpen, kShotClose, kShotClimax, kShotAfter };
const CinShotDef kCinShots[] = {
    // close in with wide lenses: indoors a far camera ends up in the walls (the owner, 2026-12-11, the apartment)
    // and low: the game's cutscenes shoot at eye level (camgrab 2026-12-11: pitch 0, a slow drift, letterboxed)
    {"open", 60.0f, 12.0f, 1.0f, 0.9f, 75.0f, -0.12f, false},        // the enter: wide, slowly in
    {"close", -30.0f, 8.0f, 0.6f, 0.6f, 62.0f, -0.10f, false},       // the ending's build: close, slowly in
    {"climax", 10.0f, 4.0f, 0.75f, 0.1f, 50.0f, -0.05f, true},       // the climax: the faces, eye level
    {"afterglow", 40.0f, 26.0f, 1.0f, 0.9f, 72.0f, 0.15f, false},    // the afterglow and the exit: a little high, out
};

struct CinState {
    int stage = kCinOff, scene = -1;
    DWORD at = 0;                    // the stage began
    float secs = 0.0f;               // its clip's length
    float from = 0.0f, to = 0.0f;    // the black's alpha goes from -> to over [fadeAt, fadeAt + fadeMs]
    DWORD fadeAt = 0, fadeMs = 0, blackSince = 0;
    DWORD laterAt = 0, laterMs = 0;  // a fade to start at laterAt (CinFadeLater), to laterTo
    float laterTo = 0.0f;
    int shot = -1;                   // kCinShots, or -1: the player's camera choice
    DWORD shotAt = 0;
    float shotSecs = 1.0f;
    bool sideWanted = false;         // a cut from the player's view: CinSideCapture reads where that camera was
    float sideYaw = 0.0f;            // that camera's bearing round the pair, from the player's heading (CamFrame's yaw)
    int partnerSt = -1;              // the partner's clip status in the enter (AnimStatus), logged as it changes
    bool asked = false;              // (1.3.3, J) the start asked for under the black (it may get ready over a few ticks)
    std::string why;                 // (Order 52) the player left (CinLeave): the end's reason once black
};
CinState g_cin;
bool g_cinCamFailed = false;  // the camera could not be made: no shots until the next scene

void CinCameraFailed() {
    g_cinCamFailed = true;
    g_cin.shot = -1;
}

// The black's alpha (0 clear .. 1 black) at `now`: an eased blend (slow at both ends).
float CinAlphaAt(const CinState& c, DWORD now) {
    if (!c.fadeMs || now - c.fadeAt >= c.fadeMs) return c.to;
    float u = static_cast<float>(now - c.fadeAt) / static_cast<float>(c.fadeMs);
    u = u * u * (3.0f - 2.0f * u);
    return c.from + (c.to - c.from) * u;
}

void CinFade(float to, DWORD ms) {
    DWORD now = GetTickCount();
    g_cin.from = CinAlphaAt(g_cin, now);
    g_cin.to = to;
    g_cin.fadeAt = now;
    g_cin.fadeMs = ms;
    g_cin.laterAt = 0;   // a new fade replaces one waiting to start
}

// A fade that starts `delay` ms from now (the black holds until then).
void CinFadeLater(float to, DWORD ms, DWORD delay) {
    g_cin.laterTo = to;
    g_cin.laterMs = ms;
    g_cin.laterAt = GetTickCount() + delay;
    if (!g_cin.laterAt) g_cin.laterAt = 1;
}

bool CinFadeDone() { return GetTickCount() - g_cin.fadeAt >= g_cin.fadeMs + 60; }  // and one more frame of it

DWORD CinShotSerial() { return g_cin.shotAt; }
float CinShotPush() { return g_cin.shot >= 0 ? kCinShots[g_cin.shot].push : 0.0f; }

void CinCut(int shot, float secs) {
    if (shot != g_cin.shot) Log("cinema: cut to %s", shot < 0 ? "the player's view" : kCinShots[shot].name);
    if (shot >= 0 && g_cin.shot < 0) g_cin.sideWanted = true;
    g_cin.shot = shot;
    g_cin.shotAt = GetTickCount();
    g_cin.shotSecs = std::max(0.5f, secs);
}

void CinSet(int stage, float secs) {
    if (stage != g_cin.stage) Log("cinema: %s -> %s", kCinStageNames[g_cin.stage], kCinStageNames[stage]);
    g_cin.stage = stage;
    g_cin.at = GetTickCount();
    g_cin.secs = secs;
}

float CinStageSeconds() { return (GetTickCount() - g_cin.at) / 1000.0f; }

// The stages that play a clip of their own: the loop's game (beats, drift, buttons) waits, as does bringing the
// partner back (which replays the loop).
bool CinHolds() { return g_cin.stage == kCinEnter || g_cin.stage == kCinEnding || g_cin.stage == kCinExit || g_cin.stage == kCinOut; }

// The ending of a scene (after a finish or the mood gone) is this flow's while it runs.
bool CinOwnsEnd() { return g_hcCinema && g_cin.stage >= kCinLoop; }

bool CinHideHud() {
    return g_cin.stage == kCinIn || g_cin.stage == kCinEnter || g_cin.stage == kCinExit || g_cin.stage == kCinOut ||
           (g_cin.stage == kCinEnding && CinStageSeconds() > kCinHudEnding);
}

bool HcStartNow(int idx, bool cinematic);
bool HcPlay(float phase, float blend);
void HcStop(const char* why);
void HcAfterglow();

// A stage's clip on the pair, once (a one-shot holds its last frame), from the scene's origin as the loop.
bool HcPlayStage(const HcStage& st, float blendIn) {
    AnimOpts o;
    o.loop = false;
    o.rate = 1.0f;
    o.phase = 0.0f;
    o.blendIn = blendIn;
    o.blendOut = 0.25f;
    std::uint32_t d = NameHash(st.dict);
    return PlayPair(d, NameHash(st.clipJ), d, NameHash(st.clipL), o, 2, 0.5f);
}

// HcStart with the option on: the fade first; the scene starts behind the black (CinTick).
void CinBegin(int idx) {
    // from nothing, or from a scene's loop (another scene picked: it fades into that one); not mid-stage
    if (g_cin.stage != kCinOff && g_cin.stage != kCinLoop) return;
    g_cin.scene = idx;
    g_cin.partnerSt = -1;
    g_cin.asked = false;
    g_cinCamFailed = false;
    if (g_menu && g_menu->IsOpen()) g_menu->SetOpen(false);
    CinSet(kCinIn, 0.0f);
    CinFade(1.0f, kCinFadeOutMs);
}

// HcFinish's win with the option on and an ending clip: it plays instead of the library's finish. True when it did.
bool CinEnding(const HcScene& sc) {
    if (!g_hcCinema || g_cin.stage != kCinLoop || !sc.stage[kStageEnding].ok()) return false;
    if (!HcPlayStage(sc.stage[kStageEnding], 0.35f)) return false;
    CinSet(kCinEnding, sc.stage[kStageEnding].seconds);
    CinCut(kShotClose, kCinClimaxAt);
    return true;
}

// HcStop: whatever the stage, back to off, the screen clearing and the player's view back.
void CinStopped() {
    g_cin.why.clear();
    if (g_cin.stage != kCinOff) CinSet(kCinOff, 0.0f);
    g_cin.shot = -1;
    DWORD now = GetTickCount();
    if (CinAlphaAt(g_cin, now) >= 0.99f && g_cin.to >= 0.99f) CinFadeLater(0.0f, kCinEndInMs, kCinStandMs);  // the end
    else if (CinAlphaAt(g_cin, now) > 0.0f || g_cin.to > 0.0f) CinFade(0.0f, kCinEndInMs);
}

// (Order 52) The player leaves a scene (the stop keys, the pad's Y, Leave after the end): the same way out as a finish
// (black, the pair stood up and dressed behind it, then clear) from the loop or any of its clips. False when the flow
// is not running (off, or still fading in): the caller stops at once.
bool CinLeave(const char* why) {
    if (!g_hcCinema || g_cin.stage == kCinOff || g_cin.stage == kCinIn) return false;
    if (g_cin.stage != kCinOut) {
        CinSet(kCinOut, 0.0f);
        CinFade(1.0f, kCinEndOutMs);
        Log("cinema: the player left (%s): out through the black", why);
    }
    g_cin.why = why;
    return true;
}

void CinTick() {
    DWORD now = GetTickCount();
    // the guard: never black for long (but while a start gets ready or a dress-back loads under it: each has its own
    // limit, 12 s, and clears or goes on after it)
    if (CinAlphaAt(g_cin, now) >= 0.999f && !HcPreparing() && !HcDressingBack()) {
        if (!g_cin.blackSince) g_cin.blackSince = now;
        else if (now - g_cin.blackSince > kCinBlackMax) {
            Log("cinema: black for %u ms in stage %s: cleared", static_cast<unsigned>(now - g_cin.blackSince), kCinStageNames[g_cin.stage]);
            g_cin.blackSince = 0;
            if (g_cin.stage == kCinIn) CinSet(kCinOff, 0.0f);
            CinFade(0.0f, 600);
        }
    } else {
        g_cin.blackSince = 0;
    }
    if (g_cin.laterAt && static_cast<int>(now - g_cin.laterAt) >= 0 && !HcDressingBack()) {   // (J) dressed first
        float to = g_cin.laterTo;
        DWORD ms = g_cin.laterMs;
        CinFade(to, ms);
    }
    if (g_cin.stage == kCinOff) return;
    if (g_cin.stage != kCinIn && !HcActive()) {  // stopped some other way
        CinStopped();
        return;
    }
    const HcScene* sc = g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) ? &g_hcScenes[g_hc.scene] : nullptr;
    switch (g_cin.stage) {
    case kCinIn:
        if (!CinFadeDone()) break;
        if (!g_cin.asked) {
            g_cin.asked = true;
            if (!HcStartNow(g_cin.scene, true)) {
                CinSet(kCinOff, 0.0f);
                CinFade(0.0f, 400);
                break;
            }
        }
        if (HcPreparing()) break;   // (1.3.3, J) getting ready behind the black
        if (!HcActive()) {          // it was refused while getting ready (said): back to the picture
            CinSet(kCinOff, 0.0f);
            CinFade(0.0f, 400);
            break;
        }
        sc = &g_hcScenes[g_hc.scene];
        if (g_cinClips && sc->stage[kStageEnter].ok()) {
            CinSet(kCinEnter, sc->stage[kStageEnter].seconds);
            CinCut(kShotOpen, sc->stage[kStageEnter].seconds + 0.5f);
        } else {
            CinSet(kCinLoop, 0.0f);
        }
        CinFadeLater(0.0f, kCinFadeInMs, kCinSettleMs);   // the camera's first shot up, the clip blended in: then clear
        break;
    case kCinEnter: {
        // the partner's clip through the enter, logged as it changes (2026-12-12 on the bed: gone before the loop
        // began, and the loop then never held on her)
        int st = g_hc.partner.first ? AnimStatus(g_hc.partner) : -1;
        if (st != g_cin.partnerSt) Log("cinema: the partner's clip: status %d at %.2f s of the enter", st, CinStageSeconds());
        g_cin.partnerSt = st;
        if (CinStageSeconds() >= g_cin.secs - kCinLead) {
            if (!HcPlay(0.0f, 0.35f)) {
                HcStop("the animation stopped");
                break;
            }
            g_hc.startedAt = g_hc.lastTick = now;  // the loop's grace periods start with it
            CinSet(kCinLoop, 0.0f);
            CinCut(-1, 1.0f);
        }
        break;
    }
    case kCinLoop:
        // a finish without an ending clip, or the mood gone: the result shows a while, then out
        if (g_hc.state != 0 && now - g_hc.endAt > kCinNoClipEndMs) {
            CinSet(kCinOut, 0.0f);
            CinFade(1.0f, kCinEndOutMs);
        }
        break;
    case kCinEnding: {
        float t = CinStageSeconds();
        if (t >= kCinAfterAt && g_cin.shot != kShotAfter) CinCut(kShotAfter, g_cin.secs - kCinAfterAt + 5.0f);
        else if (t >= kCinClimaxAt && t < kCinAfterAt && g_cin.shot != kShotClimax) CinCut(kShotClimax, kCinAfterAt - kCinClimaxAt);
        if (t >= g_cin.secs - kCinLead) {
            if (g_cinClips && sc && sc->stage[kStageExit].ok() && HcPlayStage(sc->stage[kStageExit], 0.3f)) {
                CinSet(kCinExit, sc->stage[kStageExit].seconds);
            } else {
                CinSet(kCinOut, 0.0f);
                CinFade(1.0f, kCinEndOutMs);
            }
        }
        break;
    }
    case kCinExit:
        if (CinStageSeconds() >= g_cin.secs - kCinEndOutMs / 1000.0f - kCinLead) {
            CinSet(kCinOut, 0.0f);
            CinFade(1.0f, kCinEndOutMs);
        }
        break;
    case kCinOut:
        if (CinFadeDone()) {
            bool won = g_hc.state == 1;
            std::string why = !g_cin.why.empty() ? g_cin.why : won ? "finished" : "the mood is gone";
            HcStop(why.c_str());  // CinStopped: the screen clears as the pair stands
            if (won) HcAfterglow();
        }
        break;
    }
}

// The side the shots keep to: the camera shown before the flow's first shot (the game's at the start; the player's
// view, the director's or the game's, at the ending), as a yaw round the pair from the player's heading. CamTick
// calls it with the pair's middle known, before CinShotView.
void CinSideCapture(const Vec3f& mid, float heading) {
    if (!g_cin.sideWanted) return;
    g_cin.sideWanted = false;
    std::uint64_t r[4] = {};
    if (!Call("GET_FINAL_RENDERED_CAM_COORD", {}, r)) return;
    float vx = hcv_u2f(r[0]) - mid.x, vy = hcv_u2f(r[0] >> 32) - mid.y;
    if (!std::isfinite(vx) || !std::isfinite(vy) || vx * vx + vy * vy < 0.04f || vx * vx + vy * vy > 400.0f) return;
    // CamFrame: the camera at yaw y is behind (sin H, -cos H), H = heading + y
    float y = std::atan2(vx, -vy) / 0.0174532925f - heading;
    g_cin.sideYaw = std::remainder(y, 360.0f);
    Log("cinema: the shots keep to the side the camera was on (%.0f degrees from the player's back)", g_cin.sideYaw);
}

float CinSideYaw() { return g_cin.stage == kCinOff ? 0.0f : g_cin.sideYaw; }

// The camera's view for a cinematic shot: false when none (the player's choice).
bool CinShotView(float size, float& yaw, float& pitch, float& dist, float& fov, bool* faces) {
    if (g_cin.shot < 0 || g_cinCamFailed || !HcActive()) return false;
    const CinShotDef& s = kCinShots[g_cin.shot];
    float u = std::clamp((GetTickCount() - g_cin.shotAt) / (1000.0f * g_cin.shotSecs), 0.0f, 1.0f);
    yaw = s.yaw + g_cin.sideYaw;
    pitch = s.pitch;
    dist = (s.d0 + s.dk * size) * (1.0f + s.push * u);
    fov = s.fov;
    if (faces) *faces = s.faces;
    return true;
}

void HcEmit(const hcv::ui::DrawCmd& d);

// The letterbox of the game's cutscenes (camgrab 2026-12-11: black bars top and bottom, each about 5.5 % of the
// screen): slid in over kCinBarsMs while a stage plays its own clip (enter, ending, exit), out after.
constexpr float kCinBarH = 0.055f;
constexpr DWORD kCinBarsMs = 450;
float g_cinBars = 0.0f;   // 0 none .. 1 full
DWORD g_cinBarsAt = 0;

// Drawn last, over everything of the mod's (the menu is closed while it fades).
void CinDraw() {
    DWORD now = GetTickCount();
    bool want = g_hcCinema && (g_cin.stage == kCinEnter || g_cin.stage == kCinEnding || g_cin.stage == kCinExit ||
                               g_cin.stage == kCinOut);
    float step = g_cinBarsAt ? std::min(1.0f, (now - g_cinBarsAt) / static_cast<float>(kCinBarsMs)) : 0.0f;
    g_cinBarsAt = now;
    g_cinBars = want ? std::min(1.0f, g_cinBars + step) : std::max(0.0f, g_cinBars - step);
    if (g_cinBars > 0.0f) {
        float h = kCinBarH * (g_cinBars * g_cinBars * (3.0f - 2.0f * g_cinBars));
        hcv::ui::DrawCmd b;
        b.kind = hcv::ui::DrawCmd::Rect;
        b.color = {0, 0, 0, 255};
        b.x = 0.0f, b.w = 1.0f, b.h = h;
        b.y = 0.0f;
        HcEmit(b);
        b.y = 1.0f - h;
        HcEmit(b);
    }
    float a = CinAlphaAt(g_cin, now);
    if (a <= 0.004f) return;
    hcv::ui::DrawCmd d;
    d.kind = hcv::ui::DrawCmd::Rect;
    d.x = 0.0f, d.y = 0.0f, d.w = 1.0f, d.h = 1.0f;
    d.color = {0, 0, 0, static_cast<std::uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f)};
    HcEmit(d);
}
