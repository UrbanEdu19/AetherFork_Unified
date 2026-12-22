// Commands (cmd.txt and the scripts' bridge): Select a ped, the people near, the adult check. Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// select: moved from RunCommand (core_commands.inl) as it was
void Cmd_select([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::string w = Lower(arg);
    if (w == "look" || w.empty()) SelectLookedAt();
    else if (w == "nearest") SelectNearest();
    else if (w == "next") SelectNext();
    else if (w == "clear") SelectClear();
    else if (w == "bring") BringSelected();
    else if (w.rfind("place ", 0) == 0) {
        // select place <right m> <ahead m>: the selected ped there, relative to the player, facing the player's
        // way turned round (tests: somewhere the camera sees)
        float right = 0, ahead = 0;
        Vec3f at;
        float h = 0;
        PedKey p = Selected();
        if (std::sscanf(w.c_str() + 6, "%f %f", &right, &ahead) == 2 && p.first && PosOf(PlayerPed(), at, h)) {
            const float rad = h * 3.14159265f / 180.0f;
            Vec3f to = at;
            to.x += std::cos(rad) * right - std::sin(rad) * ahead;
            to.y += std::sin(rad) * right + std::cos(rad) * ahead;
            if (CharOf(p) < 0) {
                HoldStill(p);
                g_npcPartner = p;
            }
            MoveTo(p, to, h >= 180.0f ? h - 180.0f : h + 180.0f);
        } else {
            Log("select place <right> <ahead>");
        }
    }
    else if (w.rfind("id ", 0) == 0) {
        // select id <lo> <hi>: a ped by the two cells `select list` logs (tests)
        unsigned long long lo = 0, hi = 0;
        if (std::sscanf(w.c_str() + 3, "%llx %llx", &lo, &hi) == 2 && PedAlive({lo, hi})) SelectPed({lo, hi}, "by id");
        else Log("select id: no such ped");
    }
    else if (w == "info") {
        PedKey p = Selected();
        if (!p.first) { Log("select info: nobody selected"); return; }
        std::uint64_t r[4] = {};
        bool mission = Call("IS_ENTITY_A_MISSION_ENTITY", {p.first, p.second}, r) && (r[0] & 0xFF);
        Items game = GameLookOf(p), last = HostLook(p, 0), persistent = PersistentOf(p);
        Vec3f head = HeadOf(p);
        float sx = -1, sy = -1;
        bool onScreen = ToScreen(head, sx, sy);
        Log("select info: %s; model %08X, %s, story %d, mission entity %d; looks: game %zu, last %zu, persistent %zu, LookOf %zu; "
            "head %.2f %.2f %.2f on screen %d (%.3f, %.3f); section [%s]; %s",
            Describe(p).c_str(), ModelOf(p), IsMale(p) ? "male" : "female", CharOf(p), mission ? 1 : 0, game.size(), last.size(),
            persistent.size(), LookOf(p).size(), head.x, head.y, head.z, onScreen ? 1 : 0, sx, sy, OutfitSection(p, CharOf(p)).c_str(),
            AdultLine(p).c_str());
    } else if (w == "list") {
        // research: every human ped within 40 m, the ones the adult check refuses too (Look at and the rest never see
        // those), each with what the adult check reads (core_engine.inl)
        const hcv_api* a = hcv::api();
        std::vector<hcv_entity_ref> peds(512);
        int n = HCV_API_HAS(a, world_get_all) && a->world_get_all ? a->world_get_all(HCV_ENTITY_PED, peds.data(), static_cast<int>(peds.size())) : 0;
        n = std::min(n, static_cast<int>(peds.size()));
        const PedKey me = PlayerPed();
        Vec3f at;
        float h = 0;
        int humans = 0, adults = 0;
        // the game's nearby list leaves the player out: first in the list
        if (n >= 0 && n < static_cast<int>(peds.size()) && me.first) peds.insert(peds.begin(), hcv_entity_ref{me.first, me.second}), ++n;
        if (n > 0 && PosOf(me, at, h)) {
            for (int i = 0; i < n; ++i) {
                const PedKey p{peds[i].lo, peds[i].hi};
                if (i > 0 && p == me) continue;
                Vec3f v;
                float hh = 0;
                std::uint64_t r[4] = {};
                if (!p.first || !PosOf(p, v, hh) || !Call("IS_PED_HUMAN", {p.first, p.second}, r) || !(r[0] & 0xFF)) continue;
                const float d = std::sqrt((v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z));
                if (d > 40.0f) continue;
                ++humans;
                const AdultInfo ai = AdultCheck(p, true);
                adults += ai.adult ? 1 : 0;
                const int ch = CharOf(p);
                Log("  %016llX %016llX  %.1f m, %s, model %08X%s%s; %s", static_cast<unsigned long long>(p.first),
                    static_cast<unsigned long long>(p.second), d, IsMale(p) ? "male" : "female", ModelOf(p),
                    p == me ? ", the player" : "", ch >= 0 ? (std::string(", ") + kCharTitle[ch]).c_str() : "", AdultLine(p, &ai).c_str());
            }
        }
        Log("select list: %d human(s) within 40 m, %d adult, %d refused", humans, adults, humans - adults);
    } else Log("select what? %s", arg.c_str());
    if (g_menu && g_menu->IsOpen()) AskRebuild(MenuPath());
}
HC_COMMAND("select", "", Cmd_select)

// keepnear: moved from RunCommand (core_commands.inl) as it was
void Cmd_keepnear([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // keepnear 0|1: the Dev page's Keep partner near
    g_keepNear = std::atoi(arg.c_str()) != 0;
    Log("keepnear: %s", g_keepNear ? "on" : "off");
}
HC_COMMAND("keepnear", "keepnear 0|1: the Dev page's Keep partner near", Cmd_keepnear)

// focus: moved from RunCommand (core_commands.inl) as it was
void Cmd_focus([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // focus: the person the player faces or engages now (the game's interaction target; core_select.inl FocusTick)
    const PedKey f = FocusNow();
    Vec3f a, b;
    float h = 0.0f;
    const bool at = f.first && PosOf(f, a, h) && PosOf(PlayerPed(), b, h);
    if (!f.first) Log("focus: nobody");
    else Log("focus: %016llX %016llX model %08X, %.1f m", static_cast<unsigned long long>(f.first),
             static_cast<unsigned long long>(f.second), ModelOf(f),
             at ? std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)) : -1.0f);
}
HC_COMMAND("focus", "focus: the person the player faces or engages now (the game's interaction target; core_select.inl FocusTick)", Cmd_focus)

// nearby: moved from RunCommand (core_commands.inl) as it was
void Cmd_nearby([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // nearby [radius]: the adults within radius m (40), as Select a ped sees them (People: alive, visible, adult):
    // a count line, then one line each: lo hi, metres, sex, model, and the story character's name (Lucia, Jason). For scripts.
    float radius = arg.empty() ? 40.0f : std::clamp(static_cast<float>(std::atof(arg.c_str())), 1.0f, 200.0f);
    const std::vector<Person> ps = People(radius, false);
    Log("nearby: %zu adult(s) within %.0f m", ps.size(), radius);
    for (const Person& q : ps)
        Log("nearby: %016llX %016llX %.1f m %s %08X%s%s", static_cast<unsigned long long>(q.ped.first),
            static_cast<unsigned long long>(q.ped.second), q.dist, IsMale(q.ped) ? "male" : "female", ModelOf(q.ped),
            CharOf(q.ped) >= 0 ? " " : "", CharOf(q.ped) >= 0 ? kCharTitle[CharOf(q.ped)] : "");
}
HC_COMMAND("nearby", "nearby [radius]: the adults within radius m (40), as Select a ped sees them (People: alive, visible, adult):", Cmd_nearby)

// adultcheck: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_adultcheck([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    AdultCheckCommand(arg);
    return true;
}
void Cmd_adultcheck([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_adultcheck(c, arg); }
HC_COMMAND("adultcheck", "", Cmd_adultcheck)
