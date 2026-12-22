// Commands (cmd.txt and the scripts' bridge): places, the clock, furniture (core_places.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// clock: moved from RunCommand (core_commands.inl) as it was
void Cmd_clock([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // clock: log the time; clock <h> <m>: set it (SET_CLOCK_TIME, as the trainer does)
    std::uint64_t r[4] = {};
    if (!arg.empty()) {
        int hh = 0, mm = 0;
        std::sscanf(arg.c_str(), "%d %d", &hh, &mm);
        Call("SET_CLOCK_TIME", {static_cast<std::uint64_t>(hh), static_cast<std::uint64_t>(mm), 0, 0}, r);
    }
    std::uint64_t h[4] = {}, m[4] = {};
    Call("GET_CLOCK_HOURS", {}, h);
    Call("GET_CLOCK_MINUTES", {}, m);
    Log("clock: %02d:%02d", static_cast<int>(h[0]), static_cast<int>(m[0]));
}
HC_COMMAND("clock", "clock: log the time; clock <h> <m>: set it (SET_CLOCK_TIME, as the trainer does)", Cmd_clock)

// posof: moved from RunCommand (core_commands.inl) as it was
void Cmd_posof([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // posof <lo> <hi> (read-only): where a person stands and faces, and the ground under her (a goto next to her)
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("posof <lo> <hi>"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    Vec3f at;
    float hd = 0.0f, g = 0.0f;
    if (!PedAlive(p) || !PosOf(p, at, hd)) { Log("posof %s: gone", HandleText(p).c_str()); return; }
    const bool ground = GroundUnder({at.x, at.y, at.z + 0.3f}, g);
    Log("posof %s: %.2f %.2f %.2f heading %.0f, the ground under her %s%.2f, room %08X", HandleText(p).c_str(), at.x, at.y,
        at.z, hd, ground ? "" : "not found, ", g, RoomOf(p));
}
HC_COMMAND("posof", "posof <lo> <hi> (read-only): where a person stands and faces, and the ground under her (a goto next to her)", Cmd_posof)

// objscan: moved from RunCommand (core_commands.inl) as it was
void Cmd_objscan([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    ObjScanCommand(arg);  // objscan [radius] [text]: the objects round the player (furniture, where its top is)
}
HC_COMMAND("objscan", "objscan [radius] [text]: the objects round the player (furniture, where its top is)", Cmd_objscan)

// goto: moved from RunCommand (core_commands.inl) as it was
void Cmd_goto([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // goto <x> <y> <z> [heading]: tests: the player to a spot (free roam only: never while a scene plays)
    std::istringstream is(arg);
    Vec3f to{};
    float h = -1000.0f;
    if (!(is >> to.x >> to.y >> to.z)) { Log("goto <x> <y> <z> [heading]"); return; }
    is >> h;
    Vec3f at;
    float cur = 0.0f;
    if (HcActive() || !PosOf(PlayerPed(), at, cur)) { Log("goto: not now (a scene plays, or no player)"); return; }
    MoveTo(PlayerPed(), to, h > -999.0f ? h : cur);
    Log("goto: the player from %.2f %.2f %.2f to %.2f %.2f %.2f", at.x, at.y, at.z, to.x, to.y, to.z);
}
HC_COMMAND("goto", "goto <x> <y> <z> [heading]: tests: the player to a spot (free roam only: never while a scene plays)", Cmd_goto)

// where: moved from RunCommand (core_commands.inl) as it was
void Cmd_where([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, std::string /*line: its own below*/) {
    // where: research, read only: the player's and the partner's places, the ground under each, the pair's origin
    bool story = false;
    PedKey who[2] = {PlayerPed(), g_hc.partner.first ? g_hc.partner : Partner(story)};
    std::string line;
    for (int i = 0; i < 2; ++i) {
        Vec3f v;
        float h = 0.0f, g = 0.0f;
        char t[120];
        if (!who[i].first || !PosOf(who[i], v, h)) continue;
        bool gok = GroundUnder(v, g), pok = false, hok = false;
        Vec3f pel = BoneAt(who[i], "skel_pelvis", pok), head = BoneAt(who[i], "skel_head", hok);
        std::snprintf(t, sizeof(t), " %s %.2f %.2f %.2f (ground %s%.2f, pelvis z %.2f, head z %.2f);", i == 0 ? "player" : "partner",
                      v.x, v.y, v.z, gok ? "" : "? ", gok ? g : 0.0f, pok ? pel.z : 0.0f, hok ? head.z : 0.0f);
        line += t;
    }
    Log("where:%s origin %s %.2f %.2f %.2f, lift %s %.2f", line.c_str(), g_pairOrigin.on ? "on" : "off", g_pairOrigin.pos.x,
        g_pairOrigin.pos.y, g_pairOrigin.pos.z, g_hcLift.done ? "held" : "not held", g_hcLift.dz);
}
HC_COMMAND("where", "where: research, read only: the player's and the partner's places, the ground under each, the pair's origin", Cmd_where)

// safecoord <x> <y> <z>: what the game says of a place for a ped (1.3.3, the lead's fault 2: a street hooker made behind a
// tower's planting, a point off the road not being a pavement). One line, nothing made or moved:
//   the point: on a road (PATH::IS_POINT_ON_ROAD: the packed v3, 2 cells), its interior (GET_INTERIOR_AT_COORDS), the
//   ground under it (GroundUnder, from 2 m above);
//   PATH::GET_SAFE_COORD_FOR_PED for flags 0 (any), 1 (a pavement only) and 13 (a pavement, not an interior, not
//   water), each with onGround 1: (the packed v3 in 2 cells, BOOL, a 16-byte aligned Vector3* the game writes, i32) ->
//   BOOL, per VISE's re-deep table (zones-pathfind-scripts-1.0.2.1.md: it searches the navmesh 25 m round the point);
//   yes: the place, how far it moved the point, and that place's road and interior.
// `script street place test [n]` asks this for its ring's points.
// (1.3.4, the street's place finder) `safecoord <x> <y> <z> pick`: the safe place for flags 1 (a pavement) only, as one
// line the scripts read: "safecoord pick <x> <y> <z>: yes <sx> <sy> <sz> moved <m> road <yes|no|?>" or "...: no" (the
// place test of 2026-12-16: flags 0, 1 and 13 gave the same point almost every time; the interior at a coord is a coarse
// area id, not an indoor test, so it is not said here).
void Cmd_safecoord([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    std::istringstream is(arg);
    Vec3f p{};
    std::string mode;
    if (!(is >> p.x >> p.y >> p.z) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
        Log("safecoord: refused: safecoord <x> <y> <z> [pick]");
        return;
    }
    is >> mode;
    auto onRoad = [](const Vec3f& v) {
        std::uint64_t r[4] = {};
        if (!Call("IS_POINT_ON_ROAD", {Xy(v), hcv_f2u(v.z)}, r)) return -1;
        return (r[0] & 0xFF) ? 1 : 0;
    };
    auto yn = [](int v) { return v < 0 ? "?" : v ? "yes" : "no"; };
    if (mode == "pick") {
        alignas(16) float q[4] = {0, 0, 0, 0};
        std::uint64_t r[4] = {};
        const bool called = Call("GET_SAFE_COORD_FOR_PED", {Xy(p), hcv_f2u(p.z), 1, reinterpret_cast<std::uint64_t>(q), 1}, r);
        if (!called || !(r[0] & 0xFF) || !std::isfinite(q[0]) || !std::isfinite(q[1]) || !std::isfinite(q[2])) {
            Log("safecoord pick %.1f %.1f %.1f: no", p.x, p.y, p.z);
            return;
        }
        const Vec3f s{q[0], q[1], q[2]};
        const float moved = std::sqrt((s.x - p.x) * (s.x - p.x) + (s.y - p.y) * (s.y - p.y) + (s.z - p.z) * (s.z - p.z));
        Log("safecoord pick %.1f %.1f %.1f: yes %.2f %.2f %.2f moved %.1f road %s", p.x, p.y, p.z, s.x, s.y, s.z, moved, yn(onRoad(s)));
        return;
    }
    float gz = 0.0f;
    const bool ground = GroundUnder({p.x, p.y, p.z + 2.0f}, gz);
    char head[200];
    std::snprintf(head, sizeof head, "safecoord %.1f %.1f %.1f: road %s, interior %u, ground %s", p.x, p.y, p.z, yn(onRoad(p)),
                  InteriorAt(p), ground ? std::to_string(gz).substr(0, std::to_string(gz).find('.') + 3).c_str() : "none");
    std::string out = head;
    for (const int flags : {0, 1, 13}) {
        alignas(16) float q[4] = {0, 0, 0, 0};
        std::uint64_t r[4] = {};
        const bool called = Call("GET_SAFE_COORD_FOR_PED", {Xy(p), hcv_f2u(p.z), 1, reinterpret_cast<std::uint64_t>(q), static_cast<std::uint64_t>(flags)}, r);
        char b[200];
        if (!called) {
            std::snprintf(b, sizeof b, "; safe (flags %d): the native is not there", flags);
        } else if (!(r[0] & 0xFF) || !std::isfinite(q[0]) || !std::isfinite(q[1]) || !std::isfinite(q[2])) {
            std::snprintf(b, sizeof b, "; safe (flags %d): no", flags);
        } else {
            const Vec3f s{q[0], q[1], q[2]};
            const float moved = std::sqrt((s.x - p.x) * (s.x - p.x) + (s.y - p.y) * (s.y - p.y) + (s.z - p.z) * (s.z - p.z));
            std::snprintf(b, sizeof b, "; safe (flags %d): %.1f %.1f %.1f (moved %.1f m, road %s, interior %u)", flags, s.x, s.y, s.z, moved,
                          yn(onRoad(s)), InteriorAt(s));
        }
        out += b;
    }
    Log("%s", out.c_str());
}
HC_COMMAND("safecoord", "safecoord <x> <y> <z> [pick]: a place's road, interior, ground and the game's safe place for a ped (nothing made); pick: the street finder's one line", Cmd_safecoord)
