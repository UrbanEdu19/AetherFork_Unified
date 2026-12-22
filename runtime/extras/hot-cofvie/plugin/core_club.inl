// Part of hotcofvie_core.cpp: the club's pieces in the core, small and general, no money (the club script,
// scripts/lib/hotcofvie_club.luau, pays and charges): a dancer's look, a random floor or seat scene, and the VIP
// dancer's double (Order 22: looklike, hide, show, lookitems). From Encrypted's pull request #8 (its core_club.inl: the
// choice of scene and ApplyAmbientDancerOutfit). Its private dance (`dance`) was taken out on 2026-12-14 with the Club
// visit page's own visit (Order 23): the one way in a club is the game's own VIP and our Tip for more.
//
//   dancerlook <lo> <hi> top|bottom|both|list   takes off a dancer's bra / bikini top, her pants, or both (the
//                           game's wardrobe names say which item is which); a dancer whose clothes have no names (the
//                           club's, 2026-12-13): both takes them all off, top or bottom nothing; list: what she wears
//   hotcoffee pick floor    (core_commands.inl) a random scene that plays on the floor and is not an edge scene,
//                           started at once (not through the Cinematic: a script waits for its "started" line)
//   hotcoffee pick seat     a random scene whose man sits on the furniture's edge, from the seat the player sits on
//                           (the club's booth); when he does not sit: as pick floor
// All three behind the adult gate (core_engine.inl AdultPed); the scene also behind consent (HcStartNow).

// The room a person is in (the room key of the game's interior; 0 outside)
std::uint32_t RoomOf(const PedKey& p) {
    std::uint64_t r[4] = {};
    return p.first && Call("GET_ROOM_KEY_FROM_ENTITY", {p.first, p.second}, r) ? static_cast<std::uint32_t>(r[0]) : 0;
}

// ---------------------------------------------------------------- a dancer's look (#8's ApplyAmbientDancerOutfit)
void DancerLookCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    const std::string which = tok.size() >= 3 ? Lower(tok[2]) : "";
    const bool top = which == "top" || which == "both", bottom = which == "bottom" || which == "both";
    if (!top && !bottom && which != "list") { Log("dancerlook <lo> <hi> top|bottom|both|list"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    if (!PedAlive(p) || p == PlayerPed()) { Log("dancerlook: no such ped"); return; }
    if (!AdultPartner(p, "dancerlook", "Dancer look")) { Log("dancerlook: refused by the adult check"); return; }
    if (HcActive()) { Log("dancerlook: not now (a scene)"); return; }
    Items look = CopyLook(p, kCopyAll);
    if (look.empty()) { Log("dancerlook: her look was not read"); return; }
    const std::size_t before = look.size();
    const Body body = BodyOf(p);
    if (which == "list") {   // what she wears: each item's kind, wardrobe name and slots (what top and bottom go by)
        for (std::uint64_t item : look) {
            const Kind k = KindOf(item, body);
            if (k == Kind::Body) continue;
            const ItemInfo& info = Info(item);
            std::string slots;
            for (std::uint32_t sl : info.slots) {
                char b[12];
                std::snprintf(b, sizeof(b), " %08X", sl);
                slots += b;
            }
            Log("dancerlook list: %016llX %s \"%s\" slots:%s", static_cast<unsigned long long>(item),
                k == Kind::Clothing ? "clothing" : k == Kind::Underwear ? "underwear" : "unnamed",
                WardrobeLabel(static_cast<std::uint32_t>(item)).c_str(), slots.empty() ? " none" : slots.c_str());
        }
        return;
    }
    look.erase(std::remove_if(look.begin(), look.end(), [&](std::uint64_t item) {
        if (KindOf(item, body) == Kind::Body) return false;
        const ItemInfo& info = Info(item);
        const std::string label = Lower(WardrobeLabel(static_cast<std::uint32_t>(item)));
        const bool bra = label.rfind("bra ", 0) == 0 || label.rfind("bras", 0) == 0 || label.find("bikini top") != std::string::npos;
        const bool pants = std::find(info.slots.begin(), info.slots.end(), 0x7B3AF719u) != info.slots.end() &&
                           (label.rfind("pants", 0) == 0 || label.rfind("trousers", 0) == 0 || label.rfind("jeans", 0) == 0 ||
                            label.rfind("shorts", 0) == 0);
        return (top && bra) || (bottom && pants);
    }), look.end());
    std::size_t off = before - look.size();
    const char* how = "by the wardrobe's names";
    if (!off) {
        // The club's dancers wear only unnamed items (no name, no slot, 2026-12-13): top and bottom cannot be told
        // apart. Both: all of them, as a scene's undress takes a person's clothes; top or bottom: nothing.
        const bool anyNamed = std::any_of(look.begin(), look.end(), [&](std::uint64_t item) {
            const Kind k = KindOf(item, body);
            return k == Kind::Clothing || k == Kind::Underwear;
        });
        if (!anyNamed && top && bottom) {
            look.erase(std::remove_if(look.begin(), look.end(), [&](std::uint64_t item) { return KindOf(item, body) == Kind::Unnamed; }),
                       look.end());
            off = before - look.size();
            how = "all her clothes (they have no names)";
        } else if (!anyNamed) {
            how = "nothing: her clothes have no names, so top and bottom cannot be told apart (both takes all)";
        }
    }
    if (off) Dress(p, look, "Dancer look");
    Log("dancerlook: %s: %zu item(s) off, %s (model %08X)", which.c_str(), off, how, ModelOf(p));
}

// ---------------------------------------------------------------- hotcoffee pick car (Order 25, 2026-12-14)
// A random scene in a car (`car = front`), started at once, when the player sits at the wheel with the partner beside
// him (HcStartNow says why not otherwise); `hotcoffee pick floor` comes here when they sit so (the scripts' scenes:
// a street pickup, a meetup's person).
void HcPickCar() {
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    std::vector<int> choices;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& sc = g_hcScenes[i];
        if (sc.car && !sc.carModel && !sc.beats.empty() && !sc.part[0].dict.empty() && !sc.part[1].dict.empty())
            choices.push_back(static_cast<int>(i));   // the scenes, not their builds for one car (HcStartNow picks those)
    }
    if (choices.empty()) { Log("hotcoffee pick car: no car scene is installed (setup builds them)"); return; }
    const int idx = choices[static_cast<std::size_t>(std::rand()) % choices.size()];
    Log("hotcoffee pick car: %s (one of %zu)", g_hcScenes[idx].name.c_str(), choices.size());
    HcStartNow(idx, false);
}

// ---------------------------------------------------------------- hotcoffee pick floor (#8's choice of scene)
void HcPickFloor() {
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    {   // (Order 25) the pair seated in a car: a car scene instead
        bool story = false;
        const PedKey pt = Partner(story);
        if (pt.first && CarPairSeated(pt, nullptr, false).first) {
            Log("hotcoffee pick floor: the pair sits in a car: a car scene");
            HcPickCar();
            return;
        }
    }
    std::vector<int> choices;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& sc = g_hcScenes[i];
        if (sc.floor && !sc.edge && !sc.car && !sc.wall && !sc.beats.empty() && !sc.part[0].dict.empty() && !sc.part[1].dict.empty())
            choices.push_back(static_cast<int>(i));
    }
    if (choices.empty()) { Log("hotcoffee pick floor: no scene plays on the floor"); return; }
    const int idx = choices[static_cast<std::size_t>(std::rand()) % choices.size()];
    Log("hotcoffee pick floor: %s (one of %zu)", g_hcScenes[idx].name.c_str(), choices.size());
    HcStartNow(idx, false);
}

// ---------------------------------------------------------------- hotcoffee pick service (1.3.2, the street's paid offers)
// A scene of the service the scripts' paid offer names (scene key `service = hand|oral|sex`; none: never) that plays on
// level ground (`floor = on`, not an edge or car scene), started at once through the same path as every start
// (HcStartNow: the partner, the adult check, consent). The partner is the selected person (the scripts select them once
// they have paid for: `select id`); within kServiceReach, as the focus line's start. Hand and oral are the street_services
// pack's scenes: without the pack none is installed and the line says so.
constexpr float kServiceReach = 5.0f;

int HcServiceFromWord(const std::string& w) {
    const std::string l = Lower(w);
    return l == "hand" ? kServiceHand : l == "oral" ? kServiceOral : l == "sex" ? kServiceSex : -1;
}

// The scenes that fit `service` standing on level ground, by index
std::vector<int> HcServiceChoices(int service) {
    std::vector<int> choices;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& sc = g_hcScenes[i];
        if (sc.service == service && sc.floor && !sc.edge && !sc.car && !sc.wall && !sc.beats.empty() && !sc.part[0].dict.empty() &&
            !sc.part[1].dict.empty())
            choices.push_back(static_cast<int>(i));
    }
    return choices;
}

void HcPickService(const std::string& word) {
    const int service = HcServiceFromWord(word);
    if (service < 0) { Log("hotcoffee pick service: hand | oral | sex (not \"%s\")", word.c_str()); return; }
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    const std::vector<int> choices = HcServiceChoices(service);
    if (choices.empty()) {
        Log("hotcoffee pick service %s: no scene of that service is installed%s", word.c_str(),
            service == kServiceSex ? "" : " (the street_services pack: setup builds it)");
        Status("Hot coffee: no %s scene is installed", Lower(word).c_str());
        return;
    }
    bool story = false;
    const PedKey pt = Partner(story);
    if (pt.first) {
        Vec3f a, c;
        float h = 0;
        if (!PosOf(PlayerPed(), a, h) || !PosOf(pt, c, h)) { Log("hotcoffee pick service %s: not started (their place was not read)", word.c_str()); return; }
        const float d = std::sqrt((a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y) + (a.z - c.z) * (a.z - c.z));
        if (d > kServiceReach) {
            Log("hotcoffee pick service %s: not started (%.1f m away, within %.0f m)", word.c_str(), d, kServiceReach);
            Status("Hot coffee: step closer (within %.0f m)", kServiceReach);
            return;
        }
    }
    const int idx = choices[static_cast<std::size_t>(std::rand()) % choices.size()];
    Log("hotcoffee pick service %s: %s (one of %zu)", word.c_str(), g_hcScenes[idx].name.c_str(), choices.size());
    HcStartNow(idx, false);
}

// ---------------------------------------------------------------- hotcoffee pick seat (the club's booth, 2026-12-14)
// A scene from the seat the player sits on (core_hotcoffee.inl: ReadSeat, HcSeatOrigin): a random one of the scenes
// whose man sits on the furniture's edge (HcSeatScene), started at once, its edge on his seat. When he does not sit,
// or no such scene is installed: a floor scene, as `hotcoffee pick floor`. `seat` says what was read (tests).
void HcPickSeat(int want) {
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    const SeatRead s = ReadSeat();
    Log("hotcoffee pick seat: %s", SeatText(s).c_str());
    std::vector<int> choices;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& sc = g_hcScenes[i];
        if (HcSeatScene(sc) && !sc.beats.empty() && !sc.part[0].dict.empty() && !sc.part[1].dict.empty())
            choices.push_back(static_cast<int>(i));
    }
    if (!s.ok || !s.seated || choices.empty()) {
        Log("hotcoffee pick seat: %s: a floor scene", choices.empty() ? "no scene sits on an edge" : "the player does not sit");
        HcPickFloor();
        return;
    }
    int idx = choices[static_cast<std::size_t>(std::rand()) % choices.size()];
    if (want >= 0 && std::find(choices.begin(), choices.end(), want) != choices.end()) idx = want;
    else if (want >= 0) Log("hotcoffee pick seat: scene %d is not a seat scene: one of them at random", want);
    Log("hotcoffee pick seat: %s (one of %zu)", g_hcScenes[idx].name.c_str(), choices.size());
    g_hcSeatAsk = true;
    HcStartNow(idx, false);
    g_hcSeatAsk = false;
}

// ---------------------------------------------------------------- the VIP dancer's double (Order 22, 2026-12-14)
// The game's VIP gives its dancer a new dance task about every 8 s and wins for about 2 s each time (Order 21 round 2):
// for the tip's scene the club's script makes a double of her (VISE's npc_director), dresses the double as her
// (`looklike`), hides her (`hide`) and plays the scene with the double; the game's script goes on with its dancer
// unseen. The one rule: nobody is left hidden. The core keeps whom it hid and shows them all again when a scene ends
// (any way: HcStop), on `show all`, when the core shuts down, and when the next core starts after one unloaded without
// its Shutdown (the list is kept in the host's store); and anyone hidden while no scene plays for kHideAlone is shown
// again by itself, except a double waiting in a VIP (`hide <lo> <hi> wait`: the club makes the double when the tip is
// offered and keeps her hidden at the seat's front until the press; the script removes her when the VIP ends), and
// she only for kHideWaitLongest. `hide` and `looklike` are behind AdultPed on the person they hide or dress; `show`
// shows only those this list holds (they passed it when hidden).
std::vector<PedKey> g_hidden;
std::map<PedKey, DWORD> g_hiddenWait;   // doubles waiting in a VIP: when hidden (not shown by the 30 s net)
constexpr DWORD kHideWaitLongest = 16 * 60000;   // the VIP's 15 minutes and one
bool g_hiddenFromLast = false;   // the list came from the last core's store: shown on the first tick
DWORD g_hiddenAlone = 0;         // since when someone is hidden while no scene plays (0: not so)
constexpr DWORD kHideAlone = 30000;

void HiddenSave() {
    std::vector<std::uint64_t> v;
    for (const PedKey& p : g_hidden) v.push_back(p.first), v.push_back(p.second);
    g_host->state_set("hidden", v.data(), static_cast<int>(v.size() * sizeof(std::uint64_t)));
}

// From Restore: whom the last core hid (it is shown on the first tick: natives from the tick only)
void HiddenRestore() {
    const int bytes = g_host->state_get("hidden", nullptr, 0);
    if (bytes <= 0) return;
    std::vector<std::uint64_t> v(static_cast<std::size_t>(bytes) / sizeof(std::uint64_t));
    if (!v.empty()) g_host->state_get("hidden", v.data(), static_cast<int>(v.size() * sizeof(std::uint64_t)));
    for (std::size_t i = 0; i + 1 < v.size(); i += 2) {
        const PedKey p{v[i], v[i + 1]};
        if (std::find(g_hidden.begin(), g_hidden.end(), p) == g_hidden.end()) g_hidden.push_back(p);
    }
    g_hiddenFromLast = !g_hidden.empty();
}

bool SetVisible(const PedKey& p, bool on) {
    std::uint64_t r[4] = {};
    return PedExists(p) && Call("SET_ENTITY_VISIBLE", {p.first, p.second, on ? 1ull : 0ull, 0}, r);
}

// Everyone on the list shown again (those gone from the world just leave it). answer: `show all` asked (a line even
// when nobody is hidden).
void HideShowAll(const char* why, bool answer) {
    g_hiddenAlone = 0;
    g_hiddenWait.clear();
    // those gone from the world just leave the list (a double the script removed while hidden)
    const std::size_t had = g_hidden.size();
    g_hidden.erase(std::remove_if(g_hidden.begin(), g_hidden.end(), [](const PedKey& p) { return !PedExists(p); }), g_hidden.end());
    if (g_hidden.size() != had) HiddenSave();
    if (g_hidden.empty()) {
        if (answer) Log("show all: nobody hidden");
        return;
    }
    std::size_t shown = 0, gone = 0;
    std::string who;
    for (const PedKey& p : g_hidden) {
        if (SetVisible(p, true)) ++shown, who += " " + HandleText(p);
        else ++gone;
    }
    g_hidden.clear();
    HiddenSave();
    Log("show all: %zu shown%s%s (%s)%s", shown, who.empty() ? "" : ":", who.c_str(), why,
        gone ? (", " + std::to_string(gone) + " no longer in the world").c_str() : "");
}

void HideTick() {
    if (g_hidden.empty()) {
        g_hiddenAlone = 0;
        return;
    }
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (now - last < 500) return;
    last = now;
    if (g_hiddenFromLast) {
        g_hiddenFromLast = false;
        HideShowAll("the last core hid them", false);
        return;
    }
    const std::size_t before = g_hidden.size();
    g_hidden.erase(std::remove_if(g_hidden.begin(), g_hidden.end(), [](const PedKey& p) {
        if (PedExists(p)) return false;
        Log("hide: %s is no longer in the world: off the list", HandleText(p).c_str());
        return true;
    }), g_hidden.end());
    if (g_hidden.size() != before) HiddenSave();
    for (auto it = g_hiddenWait.begin(); it != g_hiddenWait.end();) {   // a waiting double: not longer than a VIP
        const bool listed = std::find(g_hidden.begin(), g_hidden.end(), it->first) != g_hidden.end();
        if (listed && now - it->second <= kHideWaitLongest) { ++it; continue; }
        if (listed) Log("hide: %s waited hidden %u minutes: no longer kept from the 30 s rule", HandleText(it->first).c_str(),
                        kHideWaitLongest / 60000);
        it = g_hiddenWait.erase(it);
    }
    const bool others = std::any_of(g_hidden.begin(), g_hidden.end(), [](const PedKey& p) { return !g_hiddenWait.count(p); });
    if (!others || HcActive()) {
        g_hiddenAlone = 0;
        return;
    }
    if (!g_hiddenAlone) {
        g_hiddenAlone = now;
    } else if (now - g_hiddenAlone > kHideAlone) {   // everyone but a waiting double shown
        std::string who;
        for (auto it = g_hidden.begin(); it != g_hidden.end();) {
            if (g_hiddenWait.count(*it)) { ++it; continue; }
            if (SetVisible(*it, true)) who += " " + HandleText(*it);
            it = g_hidden.erase(it);
        }
        HiddenSave();
        g_hiddenAlone = 0;
        Log("show all: shown:%s (hidden 30 s while no scene plays)%s", who.empty() ? " nobody in the world" : who.c_str(),
            g_hidden.empty() ? "" : "; a double waiting in a VIP stays hidden");
    }
}

// hide <lo> <hi> [wait] | show <lo> <hi> | show all
void HideCommand(const std::string& c, const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (c == "show" && tok.size() == 1 && Lower(tok[0]) == "all") {
        HideShowAll("asked", true);
        return;
    }
    if (tok.size() < 2) { Log("hide <lo> <hi> [wait] | show <lo> <hi> | show all"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    const std::string who = HandleText(p);
    auto it = std::find(g_hidden.begin(), g_hidden.end(), p);
    if (c == "show") {
        if (it == g_hidden.end()) { Log("show %s: not hidden by us (left as it is)", who.c_str()); return; }
        g_hidden.erase(it);
        g_hiddenWait.erase(p);
        HiddenSave();
        const bool shown = SetVisible(p, true);
        Log("show %s: %s (%zu hidden)", who.c_str(), shown ? "shown" : "no longer in the world (off the list)", g_hidden.size());
        return;
    }
    if (!PedAlive(p) || p == PlayerPed()) { Log("hide %s: no such person", who.c_str()); return; }
    if (HcActive() && p == g_hc.partner) { Log("hide %s: not the scene's partner", who.c_str()); return; }
    if (!AdultPed(p)) { Log("hide %s: refused (the adult check)", who.c_str()); return; }
    const bool wait = tok.size() >= 3 && Lower(tok[2]) == "wait";   // a double waiting in a VIP (the club's script)
    if (it != g_hidden.end()) {
        if (wait) g_hiddenWait[p] = GetTickCount();
        else g_hiddenWait.erase(p);
        Log("hide %s: hidden already%s", who.c_str(), wait ? " (waiting)" : "");
        return;
    }
    if (!SetVisible(p, false)) { Log("hide %s: not hidden (the native did not answer)", who.c_str()); return; }
    g_hidden.push_back(p);
    if (wait) g_hiddenWait[p] = GetTickCount();
    HiddenSave();
    Log("hide %s: hidden%s (model %08X; %zu hidden)", who.c_str(), wait ? ", a double waiting in a VIP" : "", ModelOf(p), g_hidden.size());
}

// looklike <to lo> <to hi> <from lo> <from hi>: the look of one person (every item she wears, her body's too) put on
// another in one rebuild; the look the other had is kept for Put back (Dress). One answer line with the counts.
void LookLikeCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 4) { Log("looklike <to lo> <to hi> <from lo> <from hi>"); return; }
    const PedKey to{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    const PedKey from{std::strtoull(tok[2].c_str(), nullptr, 16), std::strtoull(tok[3].c_str(), nullptr, 16)};
    const std::string who = HandleText(to);
    const PedKey me = PlayerPed();
    if (!PedAlive(to) || !PedAlive(from) || to == me || from == me || to == from) { Log("looklike %s: no such pair", who.c_str()); return; }
    if (!AdultPed(to) || !AdultPed(from)) { Log("looklike %s: refused (the adult check)", who.c_str()); return; }
    if (HcActive() && (to == g_hc.partner || from == g_hc.partner)) { Log("looklike %s: not now (a scene)", who.c_str()); return; }
    const Items look = CopyLook(from, kCopyAll);
    if (look.empty()) { Log("looklike %s: her look was not read", who.c_str()); return; }
    const bool on = Dress(to, look, "Look like");
    // the game's copy of her look shows the worn request some frames after the wear (2026-12-14: read at once, 9 of
    // 37): read again every 100 ms, up to 1.5 s, until every item is there
    std::size_t built = 0;
    for (int i = 0; i < 15; ++i) {
        const Items now = CopyLook(to, kCopyAll);
        built = 0;
        for (std::uint64_t k : look) built += HasItem(now, k) ? 1 : 0;
        if (!on || built == look.size()) break;
        hcv::wait(100);
    }
    Log("looklike %s: %zu asked, %zu built, %zu left out (from %s; models %08X %08X)%s", who.c_str(), look.size(), built,
        look.size() - built, HandleText(from).c_str(), ModelOf(to), ModelOf(from), on ? "" : "; the look was not put on");
}

// The double's place for `seat` (Order 22): where a seat scene's origin would be on the seat the player sits on (the
// first seat scene's edge), else 0.8 m in front of him; the floor's height there; the heading that faces him.
std::string SeatPlaceText(const SeatRead& s) {
    if (!s.ok) return "";
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    bool edge = false;
    float edgeY = 0.0f;
    for (const HcScene& sc : g_hcScenes)
        if (HcSeatScene(sc)) { edge = true, edgeY = sc.edgeY; break; }
    float x, y, z;
    const char* kind;
    if (s.seated && edge) {
        const float out = kSeatHips + edgeY;
        x = s.hips.x + s.fx * out, y = s.hips.y + s.fy * out, z = s.floor, kind = "seat";
    } else {
        x = s.me.x + s.fx * 0.8f, y = s.me.y + s.fy * 0.8f, kind = "stand";
        float g = 0.0f;
        if (GroundUnder({x, y, s.me.z + 0.3f}, g) && g > s.me.z - 1.5f) z = g;
        else z = s.underOk ? s.under : s.me.z - 1.0f;
    }
    char b[96];
    std::snprintf(b, sizeof b, "; place %.2f %.2f %.2f %.0f %s", x, y, z, std::fmod(s.heading + 180.0f, 360.0f), kind);
    return b;
}

// lookitems <lo> <hi> (read-only): what the game's copy says a person wears now, as one line: the count, a hash of the
// sorted items (FNV-1a) and the items. The club's double waits for her own first look to settle by it (Order 22,
// 2026-12-14: a person just made is still getting her look from the game; what is put on her in her first second or
// two is overwritten when it lands).
void LookItemsCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("lookitems <lo> <hi>"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    const std::string who = HandleText(p);
    if (!PedAlive(p)) { Log("lookitems %s: gone", who.c_str()); return; }
    if (!AdultPed(p)) { Log("lookitems %s: refused (the adult check)", who.c_str()); return; }
    Items v = CopyLook(p, kCopyAll);
    std::sort(v.begin(), v.end());
    std::uint32_t hash = 2166136261u;
    for (std::uint64_t k : v)
        for (int i = 0; i < 8; ++i) hash = (hash ^ static_cast<std::uint8_t>(k >> (8 * i))) * 16777619u;
    // 40 items a line (a log line holds 1024 characters): the first with the count and the hash, then "more:"
    std::string list;
    char b[20];
    bool first = true;
    for (std::size_t i = 0; i < v.size() || first; ++i) {
        if (i < v.size()) {
            std::snprintf(b, sizeof b, " %016llX", static_cast<unsigned long long>(v[i]));
            list += b;
        }
        if (i + 1 >= v.size() || (i + 1) % 40 == 0) {
            if (first) Log("lookitems %s: %zu items, hash %08X:%s", who.c_str(), v.size(), hash, list.c_str());
            else Log("lookitems %s: more:%s", who.c_str(), list.c_str());
            first = false;
            list.clear();
        }
        if (i + 1 >= v.size()) break;
    }
}

// lookcheck player|<lo> <hi> (research, read-only; 2026-12-14, the lead): which read of a worn look tells the truth. The
// game's copy (_COPY_PED_OUTFIT_TO_COLLECTION, what every check reads: CopyLook) left items out after our builds and a
// keeper's put-back on some models, clothes too, while she stood there dressed as before and the host's record (the
// last wear, ours or the game scripts', hooked) listed the same 41 items before and after (Pricilla Pace). Here side by
// side: the host's record, the copy, and per item the ped's own equipped state, IS_META_PED_USING_COMPONENT on the
// item's 32-bit hash (verified-high in VISE's sweep; it reads her outfit component, not a copy), with items she surely
// does not wear (the base body details she has not on) as its control; her appearance hash (_GET_ENTITY_APPEARANCE_HASH,
// medium), the equipped outfit's hash and whether she is ready to render. Lines:
//   lookcheck <who>: host N (game M), copy C: K of the host's not in the copy, J of the copy's not in the host; in use:
//     the host's A of N, the copy's B of C, the control's X of Y; ready yes|no; appearance XXXXXXXX; outfit XXXXXXXX
//   lookcheck <who>: not in the copy: <item:variant> <kind> <in use yes|no|?> ...      (the first 16)
//   lookcheck <who>: not in the host: ...
//   lookcheck <who>: the host's not in use: ...
std::string LookCheckKind(std::uint64_t k, const Body& body) {
    if (body_details::DetailKind(static_cast<std::uint32_t>(k))) return "detail";
    switch (KindOf(k, body)) {
    case Kind::Body: return "body";
    case Kind::Clothing: return "clothing";
    case Kind::Underwear: return "underwear";
    default: return "unnamed";
    }
}

int LookInUse(const PedKey& p, std::uint64_t k) { return ItemInUse(p, k); }   // 1 yes, 0 no, -1 not read (core_clothing.inl)

void LookCheckCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    PedKey p{0, 0};
    if (!tok.empty() && Lower(tok[0]) == "player") p = PlayerPed();
    else if (tok.size() >= 2) p = {std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    if (!p.first) { Log("lookcheck player|<lo> <hi>"); return; }
    const std::string who = p == PlayerPed() ? "player" : HandleText(p);
    if (!PedAlive(p)) { Log("lookcheck %s: gone", who.c_str()); return; }
    if (!(p == PlayerPed()) && !AdultPed(p)) { Log("lookcheck %s: refused (the adult check)", who.c_str()); return; }
    const Items host = HostLook(p, 0), game = HostLook(p, 1), copy = CopyLook(p, kCopyAll);
    const Body body = BodyOf(p);
    Items control;
    for (const auto& d : body_details::base_details) {
        const std::uint64_t k = (static_cast<std::uint64_t>(d.variant) << 32) | d.item;
        bool worn = false;
        for (std::uint64_t h : host) worn = worn || static_cast<std::uint32_t>(h) == d.item;
        for (std::uint64_t c : copy) worn = worn || static_cast<std::uint32_t>(c) == d.item;
        if (!worn && control.size() < 8) control.push_back(k);
    }
    auto count = [&p](const Items& v, int& unread) {
        int n = 0;
        for (std::uint64_t k : v) {
            const int u = LookInUse(p, k);
            if (u < 0) ++unread;
            else n += u;
        }
        return n;
    };
    int unread = 0;
    const int hostUse = count(host, unread), copyUse = count(copy, unread), ctlUse = count(control, unread);
    Items notInCopy, notInHost, hostIdle;
    for (std::uint64_t k : host) if (!HasItem(copy, k)) notInCopy.push_back(k);
    for (std::uint64_t k : copy) if (!HasItem(host, k)) notInHost.push_back(k);
    for (std::uint64_t k : host) if (LookInUse(p, k) == 0) hostIdle.push_back(k);
    std::uint64_t r[4] = {};
    const bool ready = Call("IS_PED_READY_TO_RENDER", {p.first, p.second}, r) && (r[0] & 0xFF);
    r[0] = 0;
    const std::uint32_t appearance = Call("_GET_ENTITY_APPEARANCE_HASH", {p.first, p.second}, r) ? static_cast<std::uint32_t>(r[0]) : 0;
    r[0] = 0;
    const std::uint32_t outfit = Call("_GET_EQUIPPED_OUTFIT_FOR_PED", {p.first, p.second}, r) ? static_cast<std::uint32_t>(r[0]) : 0;
    Log("lookcheck %s: host %zu (game %zu), copy %zu: %zu of the host's not in the copy, %zu of the copy's not in the host; in use: "
        "the host's %d of %zu, the copy's %d of %zu, the control's %d of %zu%s; ready %s; appearance %08X; outfit %08X", who.c_str(),
        host.size(), game.size(), copy.size(), notInCopy.size(), notInHost.size(), hostUse, host.size(), copyUse, copy.size(), ctlUse,
        control.size(), unread ? " (some not read: the native did not answer)" : "", ready ? "yes" : "no", appearance, outfit);
    auto list = [&](const char* what, const Items& v) {
        if (v.empty()) return;
        std::string line;
        char b[64];
        for (std::size_t i = 0; i < v.size() && i < 16; ++i) {
            const int u = LookInUse(p, v[i]);
            std::snprintf(b, sizeof b, " %08X:%08X %s %s;", static_cast<std::uint32_t>(v[i]), static_cast<std::uint32_t>(v[i] >> 32),
                          LookCheckKind(v[i], body).c_str(), u < 0 ? "?" : u ? "in use" : "not in use");
            line += b;
        }
        Log("lookcheck %s: %s (%zu):%s%s", who.c_str(), what, v.size(), line.c_str(), v.size() > 16 ? " ..." : "");
    };
    list("not in the copy", notInCopy);
    list("not in the host", notInHost);
    list("the host's not in use", hostIdle);
}
