// Commands (cmd.txt and the scripts' bridge): the scene cameras (core_camera.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// interior | camint: moved from RunCommand (core_commands.inl) as it was
void Cmd_interior([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // interior: the player's interior and room key, and the interiors 3 m round them (GET_INTERIOR_*: the camera's
    // wall check); camint 0|1: that check off / on
    if (c == "camint") { g_camInteriorCheck = std::atoi(arg.c_str()) != 0; Log("camint: %d", g_camInteriorCheck ? 1 : 0); return; }
    Vec3f at;
    float h = 0;
    if (!PosOf(PlayerPed(), at, h)) return;
    Log("interior: player %08X room %08X; at the player %08X; 3 m N %08X E %08X S %08X W %08X; 4 m up %08X", InteriorOfPlayer(),
        RoomOf(PlayerPed()), InteriorAt(at),
        InteriorAt({at.x, at.y + 3, at.z}), InteriorAt({at.x + 3, at.y, at.z}), InteriorAt({at.x, at.y - 3, at.z}),
        InteriorAt({at.x - 3, at.y, at.z}), InteriorAt({at.x, at.y, at.z + 4}));
}
HC_COMMAND("interior", "interior: the player's interior and room key, and the interiors 3 m round them (GET_INTERIOR_*: the camera's", Cmd_interior)
HC_COMMAND("camint", "", Cmd_interior)

// camfit: moved from RunCommand (core_commands.inl) as it was
void Cmd_camfit([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    g_camFit = std::atoi(arg.c_str()) != 0;   // camfit 0|1: Close, Wide and Orbit kept out of the bodies (tests)
    g_bodyFit = BodyFit{};
    Log("camfit: %d", g_camFit ? 1 : 0);
}
HC_COMMAND("camfit", "camfit 0|1: Close, Wide and Orbit kept out of the bodies (tests)", Cmd_camfit)

// camsig: moved from RunCommand (core_commands.inl) as it was
void Cmd_camsig([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    g_camSigOnly = std::atoi(arg.c_str()) != 0;   // camsig 0|1: the Director's signature shots only (tests)
    Log("camsig: %d", g_camSigOnly ? 1 : 0);
}
HC_COMMAND("camsig", "camsig 0|1: the Director's signature shots only (tests)", Cmd_camsig)

// cam: moved from RunCommand (core_commands.inl) as it was
void Cmd_cam([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // cam <0-4>: the scene camera's view (0 the game's, 1 close, 2 wide, 3 orbit, 4 free); cam light 0|1; cam state;
    // cam view <yaw> <pitch> <dist> [right up]: the free view set; cam lens <f0..f5> <flags>: the lens settings;
    // cam blur 0|1
    std::istringstream is(arg);
    std::string sub;
    is >> sub;
    if (sub == "view") {
        float v[5] = {g_camS.curYaw, g_camS.curPitch, g_camS.curDist, 0.0f, 0.0f};
        for (float& x : v) if (!(is >> x)) break;
        g_camMode = 4;
        g_camPrevMode = 4;
        g_camS.yaw = v[0], g_camS.pitch = v[1], g_camS.dist = v[2], g_camS.panR = v[3], g_camS.panU = v[4];
    } else if (sub == "lens") {
        for (float& x : g_camLens) if (!(is >> x)) break;
        g_camS.lensSet = false;
        Log("cam lens: %.2f %.2f %.2f %.2f %.2f %.2f flags %d", g_camLens[0], g_camLens[1], g_camLens[2], g_camLens[3], g_camLens[4],
            g_camLens[5], static_cast<int>(g_camLens[6]));
    } else if (sub == "blur") {
        g_camDof = arg.find('1') != std::string::npos;
        g_camS.lensSet = false;
    } else if (arg.rfind("light", 0) == 0) g_camLight = arg.find('1') != std::string::npos;
    else if (arg == "state") Log("cam: mode %d light %d, camera %d shown %d alive %d, script %u live %d", g_camMode, g_camLight ? 1 : 0,
                                 g_camS.cam, g_camS.shown ? 1 : 0, CamAlive() ? 1 : 0, g_camS.script, CamScriptLive() ? 1 : 0);
    else g_camMode = std::clamp(std::atoi(arg.c_str()), 0, static_cast<int>(kCamModes.size()) - 1);
    Log("cam: %s, lights %s", kCamModes[g_camMode].c_str(), g_camLight ? "on" : "off");
}
HC_COMMAND("cam", "cam <0-4>: the scene camera's view (0 the game's, 1 close, 2 wide, 3 orbit, 4 free); cam light 0|1; cam state;", Cmd_cam)

// camlos: moved from RunCommand (core_commands.inl) as it was
void Cmd_camlos([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // camlos [dist] [up] [flag...]: research, read only: the game's line of sight from the player to 12 points round
    // them (dist m away, up m over the root; the first ahead, then every 30 degrees to the left), for each setting of
    // the native's two flags, or for each first flag given (with the second 0: is it a trace-type mask, glass 64?).
    // "." clear, "X" blocked, "?" the call failed.
    std::istringstream is(arg);
    float dist = 2.0f, up = 0.3f;
    is >> dist >> up;
    std::vector<std::uint32_t> firsts;
    for (std::uint32_t v; is >> v;) firsts.push_back(v);
    const PedKey me = PlayerPed();
    Vec3f at;
    float h = 0.0f;
    if (!PosOf(me, at, h)) {
        Log("camlos: no player");
    } else {
        const std::size_t n = firsts.empty() ? 4 : firsts.size();
        for (std::size_t f = 0; f < n; ++f) {
            const std::uint32_t f1 = firsts.empty() ? static_cast<std::uint32_t>(f & 1u) : firsts[f];
            const std::uint32_t f2 = firsts.empty() ? static_cast<std::uint32_t>(f >> 1) : 0u;
            std::string row;
            for (int k = 0; k < 12; ++k) {
                float a = (h + 30.0f * k) * 0.0174532925f;
                Vec3f p{at.x - std::sin(a) * dist, at.y + std::cos(a) * dist, at.z + up};
                std::uint64_t r[4] = {};
                bool ok = Call("HAS_ENTITY_CLEAR_LOS_TO_COORD", {me.first, me.second, Xy(p), hcv_f2u(p.z), f1, f2}, r);
                row += !ok ? " ?" : (r[0] & 0xFF) ? " ." : " X";
            }
            Log("camlos: flags %u %u, %.1f m, +%.1f m:%s", f1, f2, dist, up, row.c_str());
        }
    }
}
HC_COMMAND("camlos", "camlos [dist] [up] [flag...]: research, read only: the game's line of sight from the player to 12 points round", Cmd_camlos)

// camglass: moved from RunCommand (core_commands.inl) as it was
void Cmd_camglass([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // camglass 0|1: the camera's wall check through glass (the game's line probe, WallBetween) off / on
    g_camGlassCheck = std::atoi(arg.c_str()) != 0;
    Log("camglass: %d", g_camGlassCheck ? 1 : 0);
}
HC_COMMAND("camglass", "camglass 0|1: the camera's wall check through glass (the game's line probe, WallBetween) off / on", Cmd_camglass)

// camray: moved from RunCommand (core_commands.inl) as it was
void Cmd_camray([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // camray [dist] [up] [flags] [options]: research, read only: the game's shape test (the synchronous line probe
    // VISE's own SDK and menu use, World::raycast) from the player's head height to 12 points round them, as
    // camlos; flags -1 = all, options 4 = VISE's (glass counted). "." clear, "X" hit (and how far), "?" failed.
    std::istringstream is(arg);
    float dist = 2.0f, up = 0.3f;
    long long flags = -1, options = 4;
    is >> dist >> up >> flags >> options;
    const PedKey me = PlayerPed();
    Vec3f at;
    float h = 0.0f;
    if (!PosOf(me, at, h)) {
        Log("camray: no player");
    } else {
        std::string row;
        for (int k = 0; k < 12; ++k) {
            float a = (h + 30.0f * k) * 0.0174532925f;
            Vec3f from{at.x, at.y, at.z + up};
            Vec3f p{at.x - std::sin(a) * dist, at.y + std::cos(a) * dist, at.z + up};
            RayHit hit;
            if (!Ray(from, p, static_cast<std::int32_t>(flags), static_cast<std::int32_t>(options), me, hit)) row += "  ?";
            else if (!hit.hit) row += "  .";
            else {
                char b[16];
                std::snprintf(b, sizeof(b), " X%.1f", hit.dist);
                row += b;
            }
        }
        Log("camray: flags %lld options %lld, %.1f m, +%.1f m:%s", flags, options, dist, up, row.c_str());
    }
}
HC_COMMAND("camray", "camray [dist] [up] [flags] [options]: research, read only: the game's shape test (the synchronous line probe", Cmd_camray)

// camgrab: moved from RunCommand (core_commands.inl) as it was
void Cmd_camgrab([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // camgrab [label]: the camera the game shows now (a cutscene's, or ours), for copying its look: its place and
    // angle, field of view, how far it is from the player's head, the gameplay camera's view, the colour grade
    // (timecycle modifier index) and the player's draw distance. Reads only.
    std::uint64_t r[4] = {};
    Vec3f cam{}, rot{}, head{};
    bool okC = Call("GET_FINAL_RENDERED_CAM_COORD", {}, r);
    if (okC) cam = {hcv_u2f(r[0]), hcv_u2f(r[0] >> 32), hcv_u2f(r[1])};
    bool okR = Call("GET_FINAL_RENDERED_CAM_ROT", {2}, r);
    if (okR) rot = {hcv_u2f(r[0]) * 57.2957795f, hcv_u2f(r[0] >> 32) * 57.2957795f, hcv_u2f(r[1]) * 57.2957795f};  // radians in VI
    float fov = Call("GET_FINAL_RENDERED_CAM_FOV", {}, r) ? hcv_u2f(r[0]) : -1.0f;
    float gfov = Call("GET_GAMEPLAY_CAM_FOV", {}, r) ? hcv_u2f(r[0]) : -1.0f;
    int tc = Call("GET_TIMECYCLE_MODIFIER_INDEX", {}, r) ? static_cast<int>(static_cast<std::int32_t>(r[0])) : -2;
    PedKey me = PlayerPed();
    int lod = Call("GET_ENTITY_LOD_DIST", {me.first, me.second}, r) ? static_cast<int>(r[0]) : -1;
    bool okH = false;
    head = BoneAt(me, "skel_head", okH);
    float dx = head.x - cam.x, dy = head.y - cam.y, dz = head.z - cam.z;
    Log("camgrab %s: camera at %.2f %.2f %.2f, pitch %.1f roll %.1f heading %.1f, fov %.1f (the gameplay camera's %.1f); "
        "%.2f m from the player's head; colour grade (timecycle modifier) %d; player draw distance %d",
        arg.c_str(), cam.x, cam.y, cam.z, rot.x, rot.y, rot.z, fov, gfov,
        okC && okH ? std::sqrt(dx * dx + dy * dy + dz * dz) : -1.0f, tc, lod);
}
HC_COMMAND("camgrab", "camgrab [label]: the camera the game shows now (a cutscene's, or ours), for copying its look: its place and", Cmd_camgrab)

// camside: moved from RunCommand (core_commands.inl) as it was
void Cmd_camside([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // camside <lo> <hi> [degrees]: tests' pictures: the player turned to face 90 degrees (or as given) off the line to
    // that ped, and the game's camera put behind the player (_RESET_GAMEPLAY_CAM_HEADING_AND_PITCH takes no heading)
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("camside <lo> <hi> [degrees]"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    const float off = tok.size() >= 3 ? static_cast<float>(std::atof(tok[2].c_str())) : 90.0f;
    Vec3f me, at;
    float h = 0.0f, mine = 0.0f;
    const PedKey player = PlayerPed();
    if (!PedAlive(p) || !PosOf(player, me, mine) || !PosOf(p, at, h)) { Log("camside: no such ped"); return; }
    // the game's heading: forward is (-sin h, cos h)
    const float toHer = std::atan2(-(at.x - me.x), at.y - me.y) * 57.2957795f;
    const float heading = std::fmod(toHer + off + 720.0f, 360.0f);
    std::uint64_t r[4] = {};
    Call("SET_ENTITY_HEADING", {player.first, player.second, hcv_f2u(heading / 57.2957795f)}, r);   // radians
    Call("_RESET_GAMEPLAY_CAM_HEADING_AND_PITCH", {}, r);   // it takes no heading (tried 2026-12-13): behind the player
    PosOf(player, me, mine);
    Log("camside: the player turned to %.0f (now %.0f; %.0f off the line to the ped), the camera behind", heading, mine, off);
}
HC_COMMAND("camside", "camside <lo> <hi> [degrees]: tests' pictures: the player turned to face 90 degrees (or as given) off the line to", Cmd_camside)

// onscreen: moved from RunCommand (core_commands.inl) as it was
void Cmd_onscreen([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // onscreen <lo> <hi>: tests' pictures: where that ped's head and the player's are on the screen now (0..1 from
    // the top left, as the game's camera shows them), or "off" (behind the camera or off the screen). Read only.
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("onscreen <lo> <hi>"); return; }
    const PedKey p{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
    if (!PedAlive(p)) { Log("onscreen: no such ped"); return; }
    float hx = 0.0f, hy = 0.0f, px = 0.0f, py = 0.0f;
    const bool her = ToScreen(HeadOf(p), hx, hy), me = ToScreen(HeadOf(PlayerPed()), px, py);
    char a[40] = "off", b[40] = "off";
    if (her) std::snprintf(a, sizeof(a), "%.2f %.2f", hx, hy);
    if (me) std::snprintf(b, sizeof(b), "%.2f %.2f", px, py);
    Log("onscreen: ped %s; player %s", a, b);
}
HC_COMMAND("onscreen", "onscreen <lo> <hi>: tests' pictures: where that ped's head and the player's are on the screen now (0..1 from", Cmd_onscreen)
