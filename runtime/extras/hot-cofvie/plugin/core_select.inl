// Part of hotcofvie_core.cpp: choosing a ped ("Select a ped"). One person at a time is selected: the one in the
// middle of the screen (numpad 9 while the menu is open, or Look at), the nearest, or the next one nearby. The
// selected ped is then the partner of the pairs and of hot coffee (before the other story character or the nearest
// person), a choice of the clothing tools (Character: Selected) and of the animation player (Play on: Selected).
// A marker floats over it while the menu is open and for a few seconds after it is chosen; on the Select page a
// white one shows who Look at would take.

extern hcv::vi::EngineBackend g_backend;  // core_frame.inl

DWORD g_selAt = 0;                         // when the selection was made
const hcv::ui::Page* g_selPage = nullptr;  // the Select a ped page of the current menu

struct Person {
    PedKey ped{0, 0};
    float dist = 0.0f;  // metres from the player
    float off = 9.0f;   // from the middle of the screen, in screen heights (9: not on the screen)
};

float ScreenAspect() {
    static float aspect = 0.0f;
    if (aspect == 0.0f) {
        std::uint64_t r[4] = {};
        float ar = Call("_GET_ASPECT_RATIO", {}, r) ? hcv_u2f(r[0]) : 0.0f;
        aspect = ar > 0.8f && ar < 4.0f ? ar : 16.0f / 9.0f;
    }
    return aspect;
}

// Where a world point is on the screen (0..1 both ways); false behind the camera or off the screen.
bool ToScreen(const Vec3f& v, float& sx, float& sy) {
    alignas(8) std::uint64_t x = 0, y = 0;
    std::uint64_t r[4] = {};
    std::uint64_t xy = hcv_f2u(v.x) | (hcv_f2u(v.y) << 32);
    if (!Call("GET_SCREEN_COORD_FROM_WORLD_COORD", {xy, hcv_f2u(v.z), hcv_p2u(&x), hcv_p2u(&y)}, r) || !(r[0] & 0xFF)) return false;
    sx = hcv_u2f(x);
    sy = hcv_u2f(y);
    return sx >= 0.0f && sx <= 1.0f && sy >= 0.0f && sy <= 1.0f;
}

// Just over the top of a ped's head (SKEL_Head + 0.14 m), else its position + 0.85 m.
Vec3f HeadOf(const PedKey& p) {
    Vec3f v;
    float h = 0;
    PosOf(p, v, h);
    static const std::uint32_t kHead = static_cast<std::uint32_t>(hcv_engine_hash("skel_head"));
    std::uint64_t r[4] = {};
    if (Call("GET_ENTITY_BONE_INDEX_BY_NAME", {p.first, p.second, kHead}, r) && static_cast<std::int32_t>(r[0] & 0xFFFFFFFF) > 0) {
        std::uint64_t b[4] = {};
        Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {p.first, p.second, r[0] & 0xFFFFFFFF}, b);
        Vec3f hv{hcv_u2f(b[0]), hcv_u2f(b[0] >> 32), hcv_u2f(b[1])};
        if (std::fabs(hv.x - v.x) < 1.5f && std::fabs(hv.y - v.y) < 1.5f && hv.z > v.z + 0.2f && hv.z < v.z + 1.5f) {
            hv.z += 0.14f;
            return hv;
        }
    }
    v.z += 0.85f;
    return v;
}

// The living, visible people within `radius` metres of the player (not the player), nearest first; with `screen`,
// how far each is from the middle of the screen.
std::vector<Person> People(float radius, bool screen) {
    HC_PERF("People");   // (1.3.3) `perf`
    std::vector<Person> out;
    const hcv_api* a = hcv::api();
    if (!a || !HCV_API_HAS(a, world_get_all) || !a->world_get_all) return out;   // (no host: the core selftest)
    std::vector<hcv_entity_ref> peds(512);
    int n = std::min(a->world_get_all(HCV_ENTITY_PED, peds.data(), static_cast<int>(peds.size())), static_cast<int>(peds.size()));
    PedKey me = PlayerPed();
    Vec3f at;
    float h = 0;
    if (n <= 0 || !PosOf(me, at, h)) return out;
    const float aspect = ScreenAspect();
    for (int i = 0; i < n; ++i) {
        PedKey p{peds[i].lo, peds[i].hi};
        if (!p.first || p == me) continue;
        Vec3f v;
        float hh = 0;
        if (!PosOf(p, v, hh)) continue;
        float d = std::sqrt((v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z));
        if (d > radius) continue;
        std::uint64_t r[4] = {};
        if (!Call("IS_PED_HUMAN", {p.first, p.second}, r) || !(r[0] & 0xFF)) continue;
        r[0] = 0;
        if (Call("IS_ENTITY_DEAD", {p.first, p.second}, r) && (r[0] & 0xFF)) continue;
        if (!Visible(p)) continue;
        if (!AdultPed(p)) {   // adults only (core_engine.inl): Look at, Nearest, Next never see them
            AdultRefused(p, "people", nullptr);
            continue;
        }
        Person q;
        q.ped = p;
        q.dist = d;
        if (screen) {
            Vec3f chest = v;
            chest.z += 0.3f;
            float sx = 0, sy = 0;
            if (ToScreen(chest, sx, sy)) q.off = std::sqrt((sx - 0.5f) * (sx - 0.5f) * aspect * aspect + (sy - 0.5f) * (sy - 0.5f));
        }
        out.push_back(q);
    }
    std::sort(out.begin(), out.end(), [](const Person& x, const Person& y) { return x.dist < y.dist; });
    return out;
}

// The person nearest the middle of the screen (within 0.16 screen heights of it, 40 m away at most); {0, 0} if none.
PedKey LookedAt() {
    PedKey best{0, 0};
    float bestScore = 1e9f;
    for (const Person& q : People(40.0f, true)) {
        if (q.off > 0.16f) continue;
        float score = q.off + q.dist * 0.002f;  // the middle first; the nearer of two in line
        if (score < bestScore) { bestScore = score; best = q.ped; }
    }
    return best;
}

// How the ped feels about the player, when the game says (GET_RELATIONSHIP_BETWEEN_PEDS, GTA V numbering; strangers
// give 0, which says nothing).
const char* Feeling(const PedKey& p) {
    PedKey me = PlayerPed();
    std::uint64_t r[4] = {};
    if (!me.first || !Call("GET_RELATIONSHIP_BETWEEN_PEDS", {p.first, p.second, me.first, me.second}, r)) return "";
    switch (static_cast<std::uint32_t>(r[0] & 0xFFFFFFFF)) {
    case 1: return "respects you";
    case 2: return "likes you";
    case 4: return "dislikes you";
    case 5: return "hates you";
    default: return "";
    }
}

// "Lucia, 3 m, likes you" / "a woman, 4 m".
std::string Describe(const PedKey& p) {
    if (!p.first) return "nobody";
    int c = CharOf(p);
    std::string s = c >= 0 ? kCharTitle[c] : IsMale(p) ? "a man" : "a woman";
    Vec3f a, b;
    float h = 0;
    if (PosOf(PlayerPed(), a, h) && PosOf(p, b, h)) {
        char d[32];
        std::snprintf(d, sizeof(d), ", %.0f m", std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)));
        s += d;
    }
    const char* f = Feeling(p);
    if (*f) s += std::string(", ") + f;
    return s;
}

std::uint32_t ModelOf(const PedKey& p) {
    std::uint64_t r[4] = {};
    return p.first && Call("GET_ENTITY_MODEL", {p.first, p.second}, r) ? static_cast<std::uint32_t>(r[0] & 0xFFFFFFFF) : 0;
}

void SelectPed(const PedKey& p, const char* how) {
    if (!AdultPed(p)) {   // adults only (core_engine.inl)
        AdultRefused(p, "select", "Select: that person is not available");
        return;
    }
    g_sel = p;
    g_selAt = GetTickCount();
    AnnounceCandidate(p, "selected");   // the scripts hold her model's outfit (core_clothing.inl)
    Status("Selected %s (%s)", Describe(p).c_str(), how);
    Log(kLogSelect, static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second), ModelOf(p));
}

// ---------------------------------------------------------------- the focus (2026-12-14)
// The person the player faces or engages, as the game's own interaction prompts (Greet, Taunt) see them:
// PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY(player 0, out entity in two cells, false, false) -> bool (VISE's research:
// docs/re-deep/ambient-speech-1.0.2.1.md, "the NPC the player faces or engages", called there; scripts cannot pass its
// out-cells from Luau). Asked every 0.25 s; each change is logged and told to the scripts (hotcofvie.script
// "focus <lo> <hi> <model>" / "focus none"): the street pickups' Pay for services shows while the player focuses her.
// Our option is not put into the game's own interaction set (its structs are not known): it shows beside them.
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl: "bridge_script" tells scripts
PedKey g_focus{0, 0};
DWORD g_focusAt = 0;
bool g_focusSaid = false;

// (1.3.2) Focus hold (Dev, saved as `focushold`, on by default): the game's interaction target counts as the focused
// person only while the player holds the focus / aim key (PLAYER::_IS_PLAYER_INTERACTIVE_FOCUSING(0): the lead's run of
// 2026-12-15 read 0 standing among people and 1 exactly while the key was held, free aiming unarmed too) and has no
// weapon in hand (WEAPON::IS_PED_ARMED(ped, 7): GTA V's flags, 1 melee, 2 explosives, 4 the rest: any; it read 0
// unarmed); else the Hot coffee and Pay for services lines came up on whoever the player passed. Off: as 1.3.0.
bool g_focusHold = true;
HC_OPTION("focushold", g_focusHold)   // saved in hotcoffee_options.ini (core_frame.inl)
// (1.3.2) Street hookers (saved as `hookers`, on by default; the Hot coffee page's row): the scripts make the night spots'
// hookers (scripts/lib/hotcofvie_street.luau) only while it is on; told to them as "hookers option 0|1" on a change and
// every 10 s (a script that loads later hears it too).
bool g_hookers = true;
HC_OPTION("hookers", g_hookers)   // saved in hotcoffee_options.ini (core_frame.inl)
// (1.3.3) Hookers round the map (saved as `hookersmap`, OFF by default: the lead, until the indoor check is seen in the
// game): the scripts make hookers of the area's level round the player (not only at the six spots) while it is on; told
// to them as "hookers map 0|1" with the option above
bool g_hookersMap = false;
HC_OPTION("hookersmap", g_hookersMap)
constexpr std::uint64_t kArmedAny = 7;
bool FocusCounts(bool hold, bool focusing, bool armed) { return !hold || (focusing && !armed); }

PedKey FocusNow() {
    alignas(16) std::uint64_t cells[2] = {0, 0};
    std::uint64_t r[4] = {};
    if (!Call("GET_PLAYER_INTERACTION_TARGET_ENTITY", {0, reinterpret_cast<std::uint64_t>(cells), 0, 0}, r) || !(r[0] & 0xFF))
        return {0, 0};
    const PedKey p{cells[0], cells[1]};
    if (!p.first || !PedAlive(p) || p == PlayerPed()) return {0, 0};
    if (g_focusHold) {
        const PedKey me = PlayerPed();
        const bool focusing = Call("_IS_PLAYER_INTERACTIVE_FOCUSING", {0}, r) && (r[0] & 0xFF);
        const bool armed = focusing && me.first && Call("IS_PED_ARMED", {me.first, me.second, kArmedAny}, r) && (r[0] & 0xFF);
        if (!FocusCounts(true, focusing, armed)) return {0, 0};
    }
    return p;
}

void FocusStartTick();   // core_cars.inl (Order 60)

void FocusTick() {
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(now - g_focusAt) < 0) return;
    g_focusAt = now + 250;
    FocusStartTick();
    static int holdSaid = -1;   // (1.3.2) the scripts told Focus hold (the street's offer follows it): "focus hold 0|1"
    if (holdSaid != (g_focusHold ? 1 : 0)) {
        holdSaid = g_focusHold ? 1 : 0;
        BridgeAppend("bridge_script", g_focusHold ? "focus hold 1" : "focus hold 0");
    }
    static int hookersSaid = -1, mapSaid = -1;
    static DWORD hookersAt = 0;
    if (hookersSaid != (g_hookers ? 1 : 0) || mapSaid != (g_hookersMap ? 1 : 0) || static_cast<LONG>(now - hookersAt) >= 10000) {
        hookersSaid = g_hookers ? 1 : 0;
        mapSaid = g_hookersMap ? 1 : 0;
        hookersAt = now;
        BridgeAppend("bridge_script", g_hookers ? "hookers option 1" : "hookers option 0");
        BridgeAppend("bridge_script", g_hookersMap ? "hookers map 1" : "hookers map 0");
    }
    const PedKey got = FocusNow();
    if (got == g_focus && g_focusSaid) return;
    g_focus = got;
    g_focusSaid = true;
    char b[96];
    if (!got.first) {
        std::snprintf(b, sizeof b, "focus none");
    } else {
        std::snprintf(b, sizeof b, "focus %016llX %016llX %08X", static_cast<unsigned long long>(got.first),
                      static_cast<unsigned long long>(got.second), ModelOf(got));
    }
    Log("%s", b);
    BridgeAppend("bridge_script", b);
    AnnounceCandidate(got, "focused");   // the scripts hold her model's outfit (core_clothing.inl)
}

void SelectLookedAt() {
    PedKey p = LookedAt();
    if (!p.first) { Status("Select: nobody in the middle of the screen (turn the camera on a person within 40 m)"); return; }
    SelectPed(p, "looked at");
}

void SelectNearest() {
    std::vector<Person> ps = People(40.0f, false);
    if (ps.empty()) { Status("Select: nobody within 40 m"); return; }
    SelectPed(ps.front().ped, "the nearest");
}

// The people within 25 m one after another, nearest first.
void SelectNext() {
    std::vector<Person> ps = People(25.0f, false);
    if (ps.empty()) { Status("Select: nobody within 25 m"); return; }
    std::size_t next = 0;
    for (std::size_t i = 0; i < ps.size(); ++i)
        if (ps[i].ped == g_sel) next = (i + 1) % ps.size();
    char how[32];
    std::snprintf(how, sizeof(how), "%zu of %zu nearby", next + 1, ps.size());
    SelectPed(ps[next].ped, how);
}

void SelectClear() {
    g_sel = {0, 0};
    Status("Nobody selected: pairs and hot coffee take the other story character, else the nearest person");
}

void BringSelected() {
    PedKey p = Selected();
    if (!p.first) { Status("Bring: nobody selected"); return; }
    if (p == PlayerPed()) { Status("Bring: the selected ped is you now"); return; }
    if (!AdultPed(p)) {
        AdultRefused(p, "bring selected", "Bring: that person is not available");
        return;
    }
    if (DWORD left = JustOutLeft(p)) {
        Log("bring: not now: the ped was in the scene that just ended (%lu s to go)", (left + 999) / 1000);
        Status("Bring: they just got up from the scene: in %lu s", (left + 999) / 1000);
        return;
    }
    if (CharOf(p) < 0) {
        // a person stops what they do (and gets their reactions back on Stop)
        if (g_npcPartner.first && !(g_npcPartner == p)) ReleaseNpcPartner();
        HoldStill(p);
        g_npcPartner = p;
    }
    BringTo(p, 1.0f);
    Status("The selected ped is in front of you");
}

// The page (the cursor paths below are its rows).
void SelMenu(hcv::ui::Page& page) {
    g_selPage = &page;
    PedKey sel = Selected();
    page.Button(sel.first ? "Selected: " + Describe(sel) : std::string("Nobody selected"), [] {})
        .Dim()
        .Hint(sel.first ? "The partner of hot coffee and the pairs, and Character: Selected / Play on: Selected"
                        : "Without one, hot coffee and the pairs take the other story character, else the nearest person");
    page.Button("Look at  (numpad 9)", [] { SelectLookedAt(); AskRebuild({kRootSelect, 1}); })
        .Hint("The person in the middle of the screen (the white marker), within 40 m. Numpad 9 works on any page");
    page.Button("Nearest", [] { SelectNearest(); AskRebuild({kRootSelect, 2}); }).Hint("The nearest person within 40 m");
    page.Button("Next nearby", [] { SelectNext(); AskRebuild({kRootSelect, 3}); })
        .Hint("The people within 25 m one after another, nearest first");
    page.Button("Bring in front of you", [] { BringSelected(); AskRebuild({kRootSelect, 4}); })
        .Hint("A metre in front of you, facing you; a person stops what they are doing");
    page.Button("Dress them", [] {
            g_who = 3;
            AskRebuild({kRootRemove});
        })
        .Hint("Character: Selected for the clothing tools (Remove, Outfits, Browse, Save, Put back)");
    page.Button("Hot coffee with them", [] { AskRebuild({kRootHotCoffee, 1}); }).Hint("To the scenes");
    page.Button("Clear the selection", [] { SelectClear(); AskRebuild({kRootSelect, 7}); });
}

// A marker over a head: a downward triangle (pink, filled: the selection; a white outline: who Look at would take,
// not selected yet: 1.3.1, a player took the white one, filled as the selection was, for a selection).
void DrawMarker(const Vec3f& top, bool selected) {
    float sx = 0, sy = 0;
    if (!ToScreen(top, sx, sy)) return;
    const float ar = ScreenAspect(), H = selected ? 0.022f : 0.016f, W = H * 0.9f, step = 0.0015f;
    auto rect = [](float x, float y, float w, float h, hcv::ui::Color c) {
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Rect;
        d.x = x;
        d.y = y;
        d.w = w;
        d.h = h;
        d.color = c;
        g_backend.Draw(d);
    };
    // bob a little so it reads as a marker, not a texture
    float bob = 0.003f * std::sin(static_cast<float>(GetTickCount() % 100000) / 220.0f);
    float y0 = sy - H - 0.004f + bob;
    hcv::ui::Color edge{20, 10, 20, 200}, fill = selected ? hcv::ui::Color{255, 92, 172, 240} : hcv::ui::Color{255, 255, 255, 230};
    // the outline's stroke: across (in screen widths) and along the top edge
    const float side = 0.0026f / ar, topRows = 0.0026f;
    for (int pass = 0; pass < 2; ++pass) {
        float grow = pass == 0 ? 0.003f : 0.0f;
        for (float y = 0; y < H + grow; y += step) {
            float half = (W + grow) * 0.5f * (1.0f - y / (H + grow)) / ar;
            const float yy = y0 - grow * 0.5f + y, hh = step + 0.0003f;
            const hcv::ui::Color c = pass == 0 ? edge : fill;
            if (selected || y < topRows + grow || 2 * half <= 2 * (side + grow / ar)) {
                rect(sx - half, yy, 2 * half, hh, c);   // filled: the selection; the outline's top and its tip
            } else {
                const float s = side + (pass == 0 ? grow * 0.5f / ar : 0.0f);
                rect(sx - half, yy, s, hh, c);          // the outline's two sides
                rect(sx + half - s, yy, s, hh, c);
            }
        }
    }
}

// Each frame (not during hot coffee): the selection's marker, and on the Select page who Look at would take.
void SelDraw(bool menuOpen) {
    DWORD now = GetTickCount();
    static DWORD lastCheck = 0, hoverAt = 0;
    static PedKey hover{0, 0};
    if (now - lastCheck > 500) {
        lastCheck = now;
        Selected();  // drops a ped that left the world or died
    }
    if (g_sel.first && (menuOpen || now - g_selAt < 4000)) DrawMarker(HeadOf(g_sel), true);
    if (menuOpen && g_menu && g_selPage && &g_menu->Current() == g_selPage) {
        if (now - hoverAt > 250) {
            hoverAt = now;
            hover = LookedAt();
        }
        if (hover.first && !(hover == g_sel)) DrawMarker(HeadOf(hover), false);
    }
}
