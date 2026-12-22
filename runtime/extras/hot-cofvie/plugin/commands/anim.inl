// Commands (cmd.txt and the scripts' bridge): animations (core_anim.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// animplay: moved from RunCommand (core_commands.inl) as it was
void Cmd_animplay([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // animplay <text>: the first library entry whose "category · group · label" contains text (as the menu plays it)
    if (!g_animLibTried) LoadAnimLib();
    std::string want = Lower(arg);
    for (const AnimEntry& e : g_animLib)
        if (Lower(e.cat + " · " + e.group + " · " + e.label).find(want) != std::string::npos) {
            Log("animplay: %s · %s · %s (%s %s / %s %s)", e.cat.c_str(), e.group.c_str(), e.label.c_str(), e.dict.c_str(), e.clip.c_str(),
                e.dict2.c_str(), e.clip2.c_str());
            PlayEntry(e);
            return;
        }
    Log("animplay: nothing matches \"%s\"", arg.c_str());
}
HC_COMMAND("animplay", "animplay <text>: the first library entry whose \"category · group · label\" contains text (as the menu plays it)", Cmd_animplay)

// animstop: moved from RunCommand (core_commands.inl) as it was
void Cmd_animstop([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    StopAnimsMenu();
    Log("animstop: done");
}
HC_COMMAND("animstop", "", Cmd_animstop)

// anim: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_anim([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    AnimCommand(arg);
    return true;
}
void Cmd_anim([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_anim(c, arg); }
HC_COMMAND("anim", "", Cmd_anim)

// anim2: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_anim2([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    Anim2Command(arg);
    return true;
}
void Cmd_anim2([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_anim2(c, arg); }
HC_COMMAND("anim2", "", Cmd_anim2)

// animon: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animon([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    g_animOn = std::atoi(arg.c_str()) & 3;
    Log("animon: %d", g_animOn);
    return true;
}
void Cmd_animon([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animon(c, arg); }
HC_COMMAND("animon", "", Cmd_animon)

// animloaded: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animloaded([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    LoadedAnims(arg);
    return true;
}
void Cmd_animloaded([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animloaded(c, arg); }
HC_COMMAND("animloaded", "", Cmd_animloaded)

// animinfo: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animinfo([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    AnimInfo(arg);
    return true;
}
void Cmd_animinfo([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animinfo(c, arg); }
HC_COMMAND("animinfo", "", Cmd_animinfo)

// animpatch: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animpatch([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    AnimPatch(arg, true);
    return true;
}
void Cmd_animpatch([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animpatch(c, arg); }
HC_COMMAND("animpatch", "", Cmd_animpatch)

// animunpatch: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animunpatch([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    AnimUnpatch();
    return true;
}
void Cmd_animunpatch([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animunpatch(c, arg); }
HC_COMMAND("animunpatch", "", Cmd_animunpatch)

// animcheck: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animcheck([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    for (const PlayingAnimRec& p : g_playing)
        if (p.dict) Log("animcheck: %08X/%08X status %d playing %d", p.dict, p.clip, AnimStatus(p.ped), PlayingAnim(p.ped, p.dict, p.clip) ? 1 : 0);
    return true;
}
void Cmd_animcheck([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animcheck(c, arg); }
HC_COMMAND("animcheck", "", Cmd_animcheck)

// face: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_face([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // face <lucia|jason|player> <dict> <clip> [order]: PLAY_FACIAL_ANIM (order 0: ped, clip, dict; 1: ped, dict,
    // clip), then whether the ped plays it (IS_ENTITY_PLAYING_ANIM) a moment later
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 3) { Log("face <lucia|jason|player> <dict> <clip> [order 0|1]"); return true; }
    std::string who = Lower(tok[0]);
    PedKey ped = who == "player" ? PlayerPed() : StoryPed(who == "jason" ? 1 : 0);
    std::uint32_t d = NameHash(tok[1]), cl = NameHash(tok[2]);
    int order = tok.size() > 3 ? std::atoi(tok[3].c_str()) : 0;
    if (!EnsureDict(d)) { Log("face: %s did not load", tok[1].c_str()); return true; }
    std::uint64_t r[4] = {};
    bool ok = order == 0 ? Call("PLAY_FACIAL_ANIM", {ped.first, ped.second, cl, d}, r)
                         : Call("PLAY_FACIAL_ANIM", {ped.first, ped.second, d, cl}, r);
    hcv::wait(150);
    // (2026-12-16) IS_ENTITY_PLAYING_ANIM reads the body's animations: a facial clip plays on the face's own and reads 0
    // there even while the mouth moves (the lead's look): the read is named for what it is
    Log("face: %s %08X/%08X order %d: call %d (body animation read %d: it does not see facial clips; look at the face)", who.c_str(), d, cl,
        order, ok ? 1 : 0, PlayingAnim(ped, d, cl) ? 1 : 0);
    return true;
}
void Cmd_face([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_face(c, arg); }
HC_COMMAND("face", "face <lucia|jason|player> <dict> <clip> [order]: PLAY_FACIAL_ANIM (order 0: ped, clip, dict; 1: ped, dict,", Cmd_face)
