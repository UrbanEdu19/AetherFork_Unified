// Part of hotcofvie_core.cpp: Cuddle (the Hot coffee page's Dev options). The pair lies together on the bed, spooning,
// held still with slow breaths (setup.py's cuddle1, built as the scenes are and patched into the scenes' loop clip),
// the story partner held there and calm, so she does not wander off (the owner, 2026-12-12: Lucia left on her own
// between scenes), until the player moves or presses Backspace, or starts a scene. Built in the scenes' own frame: the
// game's own bed loops (am_loop and the like) need the pair held a metre lower than a scene holds them, and played
// from a scene's hold they floated a metre over the bed (the owner saw it; `where`: pelvises 8.8-8.9 m, the mattress
// 7.76). With Force cuddle on, a finished or stopped scene on the bed goes straight into it: the same spot and hold,
// nobody moved (moving a ped just out of a scene froze the game: HcLiftState); a lying scene started from it takes
// the pair as they are.

bool g_hcCuddle = false;  // Force cuddle (Dev): a scene on the bed ends in a cuddle
HC_OPTION("cuddle", g_hcCuddle)   // saved in hotcoffee_options.ini (core_frame.inl)
constexpr const char* kCuddleDict = "scripted@safehouse@partner_interactions@ch1@bed@jason";
constexpr const char* kCuddleOwn = "b_makeout_loop";   // the scenes' loop clip, the cuddle's pose patched into it
const char* const kCuddlePatches[] = {"cuddle1_a.viap", "cuddle1_b.viap"};
std::string g_cuddleClip = kCuddleOwn;  // <clip>_jason / <clip>_lucia in kCuddleDict (cuddle <clip>: the game's own, tests)

// The cuddle's pose into the loop clip (a scene started from it puts its own back: HcStartNow)
void CuddlePatch() {
    if (g_cuddleClip != kCuddleOwn) return;
    AnimUnpatch();
    for (const char* p : kCuddlePatches) AnimPatch(p);
}

struct CuddleState {
    bool on = false;
    DWORD at = 0, checked = 0;
    PedKey partner{0, 0};
    std::deque<DWORD> pulls;
};
CuddleState g_cud;

bool CuddleOn() { return g_cud.on; }

bool CuddlePlay(float blendIn) {
    AnimOpts o;
    o.loop = true;
    o.rate = 1.0f;
    o.phase = 0.0f;
    o.blendIn = blendIn;
    o.blendOut = 0.5f;
    std::uint32_t d = NameHash(kCuddleDict);
    return PlayPair(d, NameHash(g_cuddleClip + "_jason"), d, NameHash(g_cuddleClip + "_lucia"), o, 2, 0.5f);
}

// Let go: as a scene's end (unfrozen where they are, never moved), the partner's calm put back.
void CuddleEnd(const char* why) {
    if (!g_cud.on) return;
    g_cud.on = false;
    g_pairOrigin.on = false;
    HcLiftDown();
    HcUncalm();
    StopAnims();
    NoteSceneEnd(PlayerPed(), g_cud.partner);
    HcDressAgain(why);   // (Order 56) after a scene that undressed them: as they were before it
    Log(kLogCuddleEnded, why);
    Status("Cuddle: %s", why);
}

// From a scene that ended on the bed (HcStop): the origin and the hold are the scene's.
bool CuddleCanFollow(const HcScene& sc, const char* why) {
    if (!g_hcCuddle || !g_pairOrigin.on || !g_hcLift.done || g_hcLift.dz < 0.05f || sc.edge || sc.floor) return false;
    if (std::strcmp(why, "finished") != 0 && std::strcmp(why, "stopped") != 0) return false;
    bool story = false;
    PedKey p = Partner(story);
    return story && p.first && p == g_hc.partner;
}

void CuddleFollow() {
    CuddlePatch();
    if (!CuddlePlay(1.2f)) {
        CuddleEnd("the cuddle did not start");
        return;
    }
    g_cud.on = true;
    g_cud.at = g_cud.checked = GetTickCount();
    g_cud.partner = g_hc.partner;
    g_cud.pulls.clear();
    Log(kLogCuddleAfter, g_cuddleClip.c_str());
    Status("Cuddle: move or Backspace to get up");
}

// A cuddle on the nearest bed, from standing: placed as a scene is (the move before any clip plays, as every scene's).
bool CuddleStart() {
    if (HcActive()) return false;
    if (g_cud.on) {
        CuddlePatch();
        return CuddlePlay(0.6f);
    }
    bool story = false;
    PedKey p = Partner(story);
    if (!p.first && PartnerRefused("cuddle", "Cuddle")) return false;   // adults only (core_engine.inl)
    if (!p.first || !story) {
        Status("Cuddle: with the other story character only (Lucia or Jason), near you");
        return false;
    }
    if (!AdultPartner(p, "cuddle", "Cuddle")) return false;   // adults only (core_engine.inl)
    if (!ConsentGate(p)) return false;   // then consent (core_anim.inl; the cuddle takes a story character only)
    Vec3f at;
    float hd = 0.0f;
    std::string what;
    if (!HcPlaceOrigin(1, g_hcFlip, at, hd, what)) {
        Status("Cuddle: no bed near");
        return false;
    }
    g_pairOrigin = {true, at, hd};
    g_hcLift = {};
    g_hcLift.want = g_placeRise > 0.05f;
    g_hcLift.dz = g_placeRise;
    HcLiftUp(at);
    std::uint64_t r[4] = {};
    Call("CLEAR_PED_TASKS", {p.first, p.second, 0, 0}, r);
    CuddlePatch();
    if (!CuddlePlay(0.6f)) {
        g_pairOrigin.on = false;
        HcLiftDown();
        Status("Cuddle: the pair did not start");
        return false;
    }
    HcCalm(p);
    g_hc.partner = p;   // the scene camera frames the pair from it (CamTick)
    HcFacesStart();
    g_cud.on = true;
    g_cud.at = g_cud.checked = GetTickCount();
    g_cud.partner = p;
    g_cud.pulls.clear();
    Log(kLogCuddleOn, what.c_str(), g_cuddleClip.c_str());
    Status("Cuddle: move or Backspace to get up");
    return true;
}

// A scene started while cuddling: a lying scene takes the pair as they are (true: no placing); a standing or edge
// scene first needs them up (false, the cuddle ended: start it again).
bool CuddleHandOver(const HcScene& sc, bool& refuse) {
    refuse = false;
    if (!g_cud.on) return false;
    if (sc.floor || sc.edge) {
        CuddleEnd("up for a standing scene: start it again");
        refuse = true;
        return false;
    }
    g_cud.on = false;   // the scene goes on from the same place and hold, the partner still calm
    Log("cuddle: the scene goes on from the cuddle");
    return true;
}

void CuddleTick() {
    if (!g_cud.on) return;
    if (HcActive()) {
        g_cud.on = false;
        return;
    }
    DWORD now = GetTickCount();
    for (HcFace& f : g_hcFaces)   // contented faces while they lie together
        if (f.ch >= 0 && now >= f.until) HcFacePlay(f, kFaceMood[f.ch][4], false, now);
    bool back = GameInFront() && (GetAsyncKeyState(VK_BACK) & 1);   // read every tick: the press that stopped a scene is spent
    if (back && now - g_cud.at > 600) {
        CuddleEnd("up");
        return;
    }
    if (now - g_cud.checked < 500 || now - g_cud.at < 1500) return;
    g_cud.checked = now;
    // the partner kept in it: the clip alone puts her back nearby (never moved: HcKeepPartner); called away again and
    // again, or taken off, it ends
    const PedKey p = g_cud.partner;
    Vec3f at;
    float h = 0.0f;
    if (!p.first || !PosOf(p, at, h)) {
        CuddleEnd("the partner is gone");
        return;
    }
    float dx = at.x - g_pairOrigin.pos.x, dy = at.y - g_pairOrigin.pos.y;
    int st = AnimStatus(p);
    if ((st == 0 || st == 1) && dx * dx + dy * dy < 1.5f * 1.5f) return;
    if (dx * dx + dy * dy >= 1.5f * 1.5f) {
        CuddleEnd("the game took your partner away");
        return;
    }
    g_cud.pulls.push_back(now);
    while (!g_cud.pulls.empty() && now - g_cud.pulls.front() > 6000) g_cud.pulls.pop_front();
    if (g_cud.pulls.size() >= 6) {
        CuddleEnd("the game keeps calling your partner away");
        return;
    }
    Log("cuddle: the partner was pulled off (task %d): the clip again", st);
    CuddlePlay(0.3f);
}

// ---------------------------------------------------------------- keep the partner near (Dev, for tests)
// Between scenes the game sends the other story character off (her errands, a phone call's "I'll come to you"), and
// a scene with her then needs her found again. With "Keep partner near" on: once she is more than 6 m away (and no
// scene or cuddle runs, nor has for kJustOutMs and 2 s: she is never moved just out of one, JustOutLeft, after the
// freezes noted there; it waited 15 s before, 2026-12-13), she is brought in front of the player (BringTo, as Bring does), at most
// every 10 s, and stands waiting there (an idle loop, the game's events blocked) until a scene takes her. Off: her
// events are hers again. The owner, 2026-12-12: "keep her busy and periodically interact ... to keep her nearby".
void KeepNearTick() {
    static DWORD lastCheck = 0, lastBring = 0, lastScene = 0;
    static bool held = false;
    static PedKey heldPed{0, 0};
    const DWORD now = GetTickCount();
    if (HcActive() || CuddleOn()) {
        lastScene = now;
        return;
    }
    std::uint64_t r[4] = {};
    if (!g_keepNear) {
        if (held && heldPed.first) Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {heldPed.first, heldPed.second, 0}, r);
        held = false;
        return;
    }
    if (now - lastCheck < 1000 || now - lastScene < kJustOutMs + 2000) return;
    lastCheck = now;
    PedKey me = PlayerPed();
    int pc = CharOf(me);
    if (pc < 0) return;
    PedKey p = CharPed(1 - pc);
    Vec3f a, b;
    float ha = 0, hb = 0;
    if (!p.first || !PosOf(me, a, ha) || !PosOf(p, b, hb)) return;
    if (!held || !(heldPed == p)) {
        Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {p.first, p.second, 1}, r);
        held = true;
        heldPed = p;
    }
    float d = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    if (d <= 6.0f || now - lastBring < 10000 || JustOutLeft(p)) return;
    r[0] = 0;
    if (Call("IS_PED_IN_ANY_VEHICLE", {p.first, p.second, 0}, r) && (r[0] & 0xFF)) return;
    lastBring = now;
    Call("CLEAR_PED_TASKS", {p.first, p.second, 0, 0}, r);
    BringTo(p, 1.2f);
    // standing and waiting: an idle loop on her (the Animations page's way), so the game does not walk her off again
    if (!g_animLibTried) LoadAnimLib();
    for (const AnimEntry& e : g_animLib)
        if (Lower(e.cat + " · " + e.label).find("standing · arms crossed · woman a") != std::string::npos) {
            AnimOpts o;
            o.loop = true;
            PlayOn(1, p, NameHash(e.dict), NameHash(e.clip), o);
            break;
        }
    Log("keepnear: %s was %.1f m away: brought back, waiting", CharOf(p) == 0 ? "Lucia" : "Jason", d);
}
