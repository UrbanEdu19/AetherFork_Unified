// Commands (cmd.txt and the scripts' bridge): the hot coffee scenes (core_hotcoffee.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// hotcoffee: moved from RunCommand (core_commands.inl) as it was
void Cmd_hotcoffee([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hotcoffee [scene number, 0 = the first]: start a hot coffee scene as the menu does; hotcoffee pick floor: a
    // random scene on the floor, not an edge one, at once (core_club.inl, the club script)
    if (Lower(arg) == "pick floor") {
        HcPickFloor();   // in a car (the player at the wheel, the partner beside him): a car scene
    } else if (Lower(arg).rfind("pick service", 0) == 0) {
        // the street's paid offers (core_club.inl): `hotcoffee pick service hand|oral|sex`
        HcPickService(Lower(arg).size() > 13 ? arg.substr(13) : "");
    } else if (Lower(arg) == "pick car") {
        HcPickCar();     // a car scene (Order 25), as the menu's; not seated so: none
    } else if (Lower(arg) == "pick seat" || Lower(arg).rfind("pick seat ", 0) == 0) {
        // from the seat the player sits on (core_club.inl); he does not sit: a floor scene. Tests: `pick seat <n>`
        // takes scene n when it is a seat scene
        HcPickSeat(Lower(arg) == "pick seat" ? -1 : std::atoi(arg.c_str() + 10));
    } else if (Lower(arg) == "focus" || Lower(arg).rfind("focus ", 0) == 0) {
        FocusStartCommand(Words(arg));   // (Order 60) the focus line's press (core_cars.inl)
    } else {
        if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
        HcStart(arg.empty() ? 0 : std::atoi(arg.c_str()));
    }
}
HC_COMMAND("hotcoffee", "hotcoffee [scene number, 0 = the first]: start a hot coffee scene as the menu does; hotcoffee pick floor: a", Cmd_hotcoffee)

// hcfocus: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcfocus([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    FocusAskCommand(arg);   // (Order 60, quiet) may the focused person be the partner (core_cars.inl)
}
HC_COMMAND("hcfocus", "(Order 60, quiet) may the focused person be the partner (core_cars.inl)", Cmd_hcfocus)

// hcwatch: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcwatch([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcwatch 0|1: the scene's partner watched (a log line each time her task, our clip, her place or heading changes)
    if (!arg.empty()) g_hcWatch = std::atoi(arg.c_str()) != 0;
    Log("hcwatch: %s", g_hcWatch ? "on" : "off");
}
HC_COMMAND("hcwatch", "hcwatch 0|1: the scene's partner watched (a log line each time her task, our clip, her place or heading changes)", Cmd_hcwatch)

// hcclear: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcclear([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcclear 0|1 (tests): a person's tasks cleared before each first play (the old way), or only out of a scenario
    if (!arg.empty()) g_holdStillClear = std::atoi(arg.c_str()) != 0;
    Log("hcclear: %s", g_holdStillClear ? "on (always cleared)" : "off (only out of a scenario)");
}
HC_COMMAND("hcclear", "hcclear 0|1 (tests): a person's tasks cleared before each first play (the old way), or only out of a scenario", Cmd_hcclear)

// hchud: moved from RunCommand (core_commands.inl) as it was
void Cmd_hchud([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    g_hcHud = std::atoi(arg.c_str()) == 1 ? 1 : 0;
    Log("hchud: %s", g_hcHud ? "dial" : "game bars");
}
HC_COMMAND("hchud", "", Cmd_hchud)

// hcdump: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcdump([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    g_hcDump = true;
}
HC_COMMAND("hcdump", "", Cmd_hcdump)

// hcstate: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcstate([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    HcState();
}
HC_COMMAND("hcstate", "", Cmd_hcstate)

// hcik: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcik([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcik 0|1: 0 turns the game's leg / head / arm IK off on the pair during scenes (the bounce test)
    g_hcNoIk = arg == "0";
    Log("hcik: %s", g_hcNoIk ? "IK off on the pair during scenes" : "IK as the game has it");
}
HC_COMMAND("hcik", "hcik 0|1: 0 turns the game's leg / head / arm IK off on the pair during scenes (the bounce test)", Cmd_hcik)

// hcwhere: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcwhere([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcwhere <0 here | 1 bed | 2 sofa | 3 bench | 4 any> [flip 0|1]: the menu's Where, for tests
    std::istringstream is(arg);
    int w = 0, f = 0;
    is >> w >> f;
    g_hcWhere = std::clamp(w, 0, static_cast<int>(kHcWhere.size()) - 1);
    g_hcFlip = f != 0;
    Log("hcwhere: %s%s", kHcWhere[g_hcWhere].c_str(), g_hcFlip ? ", heads the other way" : "");
}
HC_COMMAND("hcwhere", "hcwhere <0 here | 1 bed | 2 sofa | 3 bench | 4 any> [flip 0|1]: the menu's Where, for tests", Cmd_hcwhere)

// hcreload: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcreload([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcreload: hotcoffee.ini read again (the Dev page's Reload hotcoffee.ini; not while a scene plays)
    if (HcActive()) Log("hcreload: not while a scene plays");
    else { LoadHotCoffee(); Log("hcreload: %zu scene(s)", g_hcScenes.size()); }
}
HC_COMMAND("hcreload", "hcreload: hotcoffee.ini read again (the Dev page's Reload hotcoffee.ini; not while a scene plays)", Cmd_hcreload)

// hcstop: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcstop([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    HcStop("stopped");
}
HC_COMMAND("hcstop", "", Cmd_hcstop)

// hcapart (1.3.4, the lead's Z): the pair parted by the game at the let-go (their no-collision cleared), on or off
void Cmd_hcapart([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    const std::string a = Lower(Trim(arg));
    if (a == "0" || a == "1") g_hcApart = a == "1";
    else if (!a.empty()) { Log("hcapart 0|1 (now %d)", g_hcApart ? 1 : 0); return; }
    Log("hcapart: %s", g_hcApart ? "on: at the let-go the pair's no-collision is cleared and the game parts them" : "off: as before (they may stand inside each other)");
}
HC_COMMAND("hcapart", "hcapart 0|1: at a scene's let-go the game parts the pair (their no-collision cleared; on by default)", Cmd_hcapart)

// hcfloat: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcfloat([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcfloat <flags, hex> [lift]: tests: the animation flags a pair on furniture gets, and the origin's height
    // over the surface
    std::istringstream is(arg);
    std::string f;
    float lift = g_placeLift;
    is >> f >> lift;
    if (!f.empty()) g_pairOriginFlags = std::strtoull(f.c_str(), nullptr, 16);
    g_placeLift = lift;
    Log("hcfloat: flags %llX, lift %.2f m", static_cast<unsigned long long>(g_pairOriginFlags), g_placeLift);
}
HC_COMMAND("hcfloat", "hcfloat <flags, hex> [lift]: tests: the animation flags a pair on furniture gets, and the origin's height", Cmd_hcfloat)

// hcfade: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcfade([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcfade <0..1> [ms]: tests the black (the guard clears a full black after a few seconds)
    std::istringstream is(arg);
    float to = 0.0f;
    int ms = 500;
    is >> to >> ms;
    CinFade(std::clamp(to, 0.0f, 1.0f), static_cast<DWORD>(std::clamp(ms, 0, 10000)));
    Log("hcfade: to %.2f over %d ms", to, ms);
}
HC_COMMAND("hcfade", "hcfade <0..1> [ms]: tests the black (the guard clears a full black after a few seconds)", Cmd_hcfade)

// hcedge: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcedge([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcedge <half a room bed's width> [<in>]: tests: edge scenes at a room bed (whose marker has no size), and
    // the edge line moved <in> m into the furniture (core_places.inl, HcPlaceEdge)
    std::istringstream is(arg);
    float half = g_edgeHalfBed, in = g_edgeIn;
    is >> half >> in;
    g_edgeHalfBed = std::clamp(half, 0.2f, 1.5f);
    g_edgeIn = std::clamp(in, -0.5f, 0.5f);
    Log("hcedge: a room bed's half width %.2f m, the edge line %.2f m in", g_edgeHalfBed, g_edgeIn);
}
HC_COMMAND("hcedge", "hcedge <half a room bed's width> [<in>]: tests: edge scenes at a room bed (whose marker has no size), and", Cmd_hcedge)

// hchd: moved from RunCommand (core_commands.inl) as it was
void Cmd_hchd([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hchd 0|1: the high-detail area round a scene's pair (SET_HD_AREA) off / on, to see what it changes
    g_hcHdWant = std::atoi(arg.c_str()) != 0;
    Log("hchd: %d", g_hcHdWant ? 1 : 0);
}
HC_COMMAND("hchd", "hchd 0|1: the high-detail area round a scene's pair (SET_HD_AREA) off / on, to see what it changes", Cmd_hchd)

// speech: moved from RunCommand (core_commands.inl) as it was
void Cmd_speech([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    SpeechCommand(arg);   // speech <context name|0xHASH> [me] [force] (Order 29 (1), research)
}
HC_COMMAND("speech", "speech <context name|0xHASH> [me] [force] (Order 29 (1), research)", Cmd_speech)

// voicecheck: moved from RunCommand (core_commands.inl) as it was
void Cmd_voicecheck([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, std::string /*line: its own below*/) {
    // voicecheck <n> [amount] [flag] [me]: research: a vocal sound, then the game's speech flags for that ped every
    // 50 ms for 1.5 s (does the game say it is playing: a scan could then find the numbers that make a sound)
    std::istringstream is(arg);
    int id = 0, flag = 0;
    float amount = 0.0f;
    std::string who;
    is >> id >> amount >> flag >> who;
    bool story = false;
    PedKey p = Lower(who) == "me" ? PlayerPed() : (g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story));
    HcVoicePlay(p, id, false, amount, flag != 0);
    std::string line;
    for (int i = 0; i < 30; ++i) {
        std::uint64_t a1[4] = {}, a2[4] = {}, a3[4] = {};
        Call("IS_ANY_SPEECH_PLAYING", {p.first, p.second}, a1);
        Call("IS_AMBIENT_SPEECH_PLAYING", {p.first, p.second}, a2);
        Call("IS_SCRIPTED_SPEECH_PLAYING", {p.first, p.second}, a3);
        line += (a1[0] & 0xFF) ? "A" : ".";
        line += (a2[0] & 0xFF) ? "b" : ".";
        line += (a3[0] & 0xFF) ? "s " : ". ";
        hcv::wait(50);
    }
    std::uint64_t lp[4] = {};
    Call("_GET_LAST_PLAYED_SPEECH_FOR_PED", {p.first, p.second}, lp);
    Log("voicecheck %d: %s| last speech %08X", id, line.c_str(), static_cast<unsigned>(lp[0]));
}
HC_COMMAND("voicecheck", "voicecheck <n> [amount] [flag] [me]: research: a vocal sound, then the game's speech flags for that ped every", Cmd_voicecheck)

// voiceaudition: moved from RunCommand (core_commands.inl) as it was
void Cmd_voiceaudition([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    VoiceAuditionStart(Lower(Trim(arg)) == "me");   // the Dev page's Voice audition (partner / me)
}
HC_COMMAND("voiceaudition", "the Dev page's Voice audition (partner / me)", Cmd_voiceaudition)

// voice: moved from RunCommand (core_commands.inl) as it was
void Cmd_voice([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // voice <n> [amount] [flag] [me]: one of the game's vocal sounds (PLAY_PAIN, 0-13) on the partner (me: the
    // player), to listen
    std::istringstream is(arg);
    int id = 0, flag = 0;
    float amount = 0.0f;
    std::string who;
    is >> id >> amount >> flag >> who;
    bool story = false;
    HcVoicePlay(Lower(who) == "me" ? PlayerPed() : (g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story)), id, true,
                amount, flag != 0);
}
HC_COMMAND("voice", "voice <n> [amount] [flag] [me]: one of the game's vocal sounds (PLAY_PAIN, 0-13) on the partner (me: the", Cmd_voice)

// hcflags | hcflag | hcdecision: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcflags([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // the partner's behaviour, for finding what calls them away (the game's own events at home):
    //   hcflags                  the config flags (0..511) set on the partner, logged
    //   hcflag <n> <0|1>         sets one
    //   hcdecision empty|default the partner's decision maker: "EMPTY" (no reactions to events) or the default
    bool story = false;
    PedKey p = g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story);
    std::uint64_t r[4] = {};
    if (!p.first) {
        Log("%s: no partner", c.c_str());
    } else if (c == "hcflags") {
        std::string on;
        for (std::uint32_t n = 0; n < 512; ++n) {
            r[0] = 0;
            if (Call("GET_PED_CONFIG_FLAG", {p.first, p.second, n}, r) && (r[0] & 0xFF)) on += " " + std::to_string(n);
        }
        std::uint64_t q[4] = {};
        bool scen = Call("IS_PED_USING_ANY_SCENARIO", {p.first, p.second, 0}, q) && (q[0] & 0xFF);
        Log("hcflags: %s (anim task %d, scenario %d): set:%s", Describe(p).c_str(), AnimStatus(p), scen, on.c_str());
    } else if (c == "hcflag") {
        std::istringstream is(arg);
        int n = -1, v = 1;
        is >> n >> v;
        if (n >= 0 && n < 1024) Call("SET_PED_CONFIG_FLAG", {p.first, p.second, static_cast<std::uint32_t>(n), v ? 1u : 0u}, r);
        Log("hcflag: %d = %d on %s", n, v, Describe(p).c_str());
    } else {
        if (Lower(arg) == "empty") Call("SET_DECISION_MAKER", {p.first, p.second, static_cast<std::uint32_t>(hcv_engine_hash("EMPTY"))}, r);
        else Call("SET_DECISION_MAKER_TO_DEFAULT", {p.first, p.second}, r);
        Log("hcdecision: %s on %s", Lower(arg) == "empty" ? "EMPTY" : "the default", Describe(p).c_str());
    }
}
HC_COMMAND("hcflags", "the partner's behaviour, for finding what calls them away (the game's own events at home):", Cmd_hcflags)
HC_COMMAND("hcflag", "", Cmd_hcflags)
HC_COMMAND("hcdecision", "", Cmd_hcflags)

// hcpleasure: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcpleasure([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcpleasure <0..100>: tests: the scene's pleasure (with hcauto 1 at 90 or more it finishes on the next beat); split
    // meters: every meter that can finish (1.3.3, HcForcePleasure)
    if (g_hc.on) HcForcePleasure(static_cast<float>(std::atof(arg.c_str())));
    Log("hcpleasure: %.0f%s%s", g_hc.pleasure, g_hc.on ? "" : " (no scene)", g_hc.on && g_hc.split ? " (every meter that can finish)" : "");
}
HC_COMMAND("hcpleasure", "hcpleasure <0..100>: tests: the scene's pleasure, every meter that can finish (with hcauto 1 at 90 or more it finishes on the next beat)", Cmd_hcpleasure)

// hcconsent: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcconsent([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // hcconsent 0|1: the Hot coffee option "People can say no" (core_anim.inl ConsentGate); hcconsent: what it is
    // (scripts: relationships apply their trust rule only with it on)
    if (!arg.empty()) g_hcConsent = arg == "1";
    Log("hcconsent: %s", g_hcConsent ? "on (people from the street say yes first)" : "off");
}
HC_COMMAND("hcconsent", "hcconsent 0|1: the Hot coffee option \"People can say no\" (core_anim.inl ConsentGate); hcconsent: what it is", Cmd_hcconsent)

// hcauto: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcauto([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    g_hcAuto = arg != "0";
    Log("hcauto: %s", g_hcAuto ? "on (the game plays itself)" : "off");
}
HC_COMMAND("hcauto", "", Cmd_hcauto)

// partner: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_partner([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    PartnerCommand(arg);
    return true;
}
void Cmd_partner([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_partner(c, arg); }
HC_COMMAND("partner", "", Cmd_partner)

// bring: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_bring([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    BringPartner(arg.empty() ? 1.0f : static_cast<float>(std::atof(arg.c_str())), nullptr);
    return true;
}
void Cmd_bring([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_bring(c, arg); }
HC_COMMAND("bring", "", Cmd_bring)
