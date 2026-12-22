// Part of hotcofvie_core.cpp: cmd.txt (RunCommand, PollCommands).

void OptionCommand(const std::string& arg);   // core_frame.inl: option <key> [value]

// cmd.txt in the mod folder (plugins\hotcofvie) (read and deleted every 250 ms; write cmd.tmp and rename it): one command a line.
//   who player|lucia|jason|selected   remove <area>|underwear|everything (an area as the menu names it, any case:
//   shirt, legs, shoes, socks, mask, hat & helmet, jacket & sweater, ...: kAreas, core_engine.inl)   removeitem <key>
//   select look|nearest|next|clear|bring|info|list|id <lo> <hi>|place <right> <ahead> (the selected ped)
//   keeplook / dropitem <key>... (the kept look without those items, any kind) / restorelook; dressagain (the look, unchanged)
//   outfit <name>                putback [player | <lo> <hi>]      save      list (log the look, item by item)      wait <ms>
//   shot <name>                  wearitem <key>           listslot <slot>        catalogue
//   clock [<h> <m>]              keeplook / restorelook (the target's look, in memory)
//   animplay <text> (a library entry, as the menu plays it)   animstop
// and the research and test commands of core_debug.inl:
//   anim <dict> <clip> [loop=0|1 dur= rate= phase= blendin= blendout= origin +0xOFF=hex|q<hex64>|f<float>]
//   anim2 <dict> <clipJason> <clipLucia> [dictl=] [face=m|side=m|same]   animon 0-3   animcheck   animloaded [text]
//   bring [m]   pos   ncall[!] <NATIVE> [lucia|jason|player|pc:lucia|f:1.0|int]   key <hex vk>...   menustate   controls
// The game's controls (research, read only): its control table at image+0xAB77BD4 (u32 count, then a pointer to the
// 0x160-byte controls; a control's hash, joaat of its INPUT_ name, at +0x128: vodka's native_actions.rs, build 1.0.2.1).
// ctldump writes every hash (ctl_hashes.txt in the mod folder); ctlwatch [s] logs each control the game reports just
// pressed while it runs, to see which of them a key (through vodka's bindings, the keyboard's stand-in pad) or a pad
// button drives.
constexpr std::uintptr_t kRvaControls = 0xAB77BD4;
constexpr std::size_t kControlSize = 0x160;

bool ReadControlHashes(std::vector<std::uint32_t>& out) {
    out.clear();
    std::uint32_t count = 0;
    std::uint64_t ptr = 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaControls), &count, 4) ||
        !ReadOk(reinterpret_cast<const void*>(g_base + kRvaControls + 4), &ptr, 8) || !count || count > 20000 || !LooksLikePointer(ptr))
        return false;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t h = 0;
        if (!ReadOk(reinterpret_cast<const void*>(ptr + i * kControlSize + 0x128), &h, 4)) return false;
        out.push_back(h);
    }
    return true;
}

struct CtlWatch {
    DWORD until = 0;
    std::vector<std::uint32_t> hashes;
};
CtlWatch g_ctlWatch;

void CtlWatchTick() {
    if (!g_ctlWatch.until) return;
    if (static_cast<LONG>(GetTickCount() - g_ctlWatch.until) > 0) {
        g_ctlWatch.until = 0;
        Log("ctlwatch: done");
        return;
    }
    for (std::uint32_t h : g_ctlWatch.hashes) {
        std::uint64_t r[4] = {};
        if (Call("IS_CONTROL_JUST_PRESSED", {0, h}, r) && (r[0] & 0xFF)) {
            std::uint64_t k[4] = {};
            Call("IS_USING_KEYBOARD_AND_MOUSE", {0}, k);
            Log("ctlwatch: %08X just pressed (keyboard and mouse: %d)", h, static_cast<int>(k[0] & 0xFF));
        }
    }
}

void BridgeAppend(const char* key, const std::string& text);   // below

// `speech <context name | 0x<hash>> [me] [force]` (Order 29 (1), research; the othermods notes, question 7: VISF plays
// the game's intimate lines through its ped speech call: contexts moan_intimate, kiss, laugh_intimate, sigh_low,
// sigh_high in the voices LUCIA and JASON): the game's ped speech native (PLAY_PED_AMBIENT_SPEECH_NATIVE) on the
// partner (me: the player), its request filled as the game's scripts fill it (VISE docs/re-deep/ambient-speech:
// context at +0x10, +0x14 non-zero forces play over a line, variation -1 and params A7D938A5 at +0x18, 4 / 2 at
// +0x24 / +0x28, 0x0001010100000002 at +0x40). A name is tried in its two hash forms (its whole joaat, as VISF's
// values are; the unfinished one-at-a-time hash VISE found for line names) until one plays. One line each: what the
// native said and, within 1.5 s, the context playing. The native refuses contexts above the default level (VISE's
// notes): then only the engine's own submit path would play them (game functions, not a native).
std::uint32_t UnfinishedJoaat(const std::string& s) {
    std::uint32_t h = 0;
    for (const char ch : s) {
        h += static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(ch)));
        h += h << 10;
        h ^= h >> 6;
    }
    return h;
}

void SpeechCommand(const std::string& arg) {
    std::istringstream is(arg);
    std::string name, w;
    is >> name;
    bool me = false, force = false;
    while (is >> w) me = me || Lower(w) == "me", force = force || Lower(w) == "force";
    if (name.empty()) { Log("speech <context name|0xHASH> [me] [force]"); return; }
    bool story = false;
    const PedKey p = me ? PlayerPed() : (g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story));
    if (!p.first || !PedAlive(p)) { Log("speech %s: nobody to say it", name.c_str()); return; }
    if (!me && !AdultPed(p)) { Log("speech %s: refused (the adult check)", name.c_str()); return; }
    std::vector<std::pair<std::uint32_t, const char*>> forms;
    if (name.size() > 2 && name[0] == '0' && (name[1] == 'x' || name[1] == 'X'))
        forms.push_back({static_cast<std::uint32_t>(std::strtoul(name.c_str() + 2, nullptr, 16)), "as given"});
    else
        forms = {{NameHash(name), "the name's joaat"}, {UnfinishedJoaat(name), "the line-name form"}};
    for (const auto& [ctx, what] : forms) {
        alignas(16) std::uint64_t req[9] = {0, 0, ctx | (force ? (1ull << 32) : 0ull), 0xA7D938A5FFFFFFFFull, 0x400000000ull, 2, 0, 0,
                                            0x0001010100000002ull};
        std::uint64_t r[4] = {};
        const bool called = Call("PLAY_PED_AMBIENT_SPEECH_NATIVE", {p.first, p.second, reinterpret_cast<std::uint64_t>(req)}, r);
        const bool yes = called && (r[0] & 0xFF);
        std::uint32_t playing = 0;
        for (int i = 0; i < 15 && playing != ctx; ++i) {
            hcv::wait(100);
            std::uint64_t q[4] = {};
            if (Call("_GET_PLAYING_SPEECH_CONTEXT", {p.first, p.second}, q)) playing = static_cast<std::uint32_t>(q[0]);
        }
        Log("speech %s on %s: context %08X (%s%s): the native %s; playing after: %08X%s", name.c_str(), Describe(p).c_str(), ctx, what,
            force ? ", forced" : "", !called ? "is missing" : yes ? "said yes" : "said no", playing, playing == ctx ? " (this line: heard?)" : "");
        if (playing == ctx) break;
    }
}

// The commands no module owns (the bridge, the log, the test's pause, pictures, the image's bytes): moved from
// RunCommand as they were
// shot: moved from RunCommand (core_commands.inl) as it was
void Cmd_shot([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    TakeShot(arg);
}
HC_COMMAND("shot", "", Cmd_shot)

// peekrva: moved from RunCommand (core_commands.inl) as it was
void Cmd_peekrva([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // peekrva <hex rva> [bytes]: the bytes at that place of the game image (read only; the pose hook's guard bytes)
    std::istringstream is(arg);
    std::string r;
    int n = 16;
    is >> r >> n;
    n = std::clamp(n, 1, 64);
    std::uint8_t b[64] = {};
    const std::uintptr_t rva = static_cast<std::uintptr_t>(std::strtoull(r.c_str(), nullptr, 16));
    if (r.empty() || !ReadOk(reinterpret_cast<const void*>(g_base + rva), b, static_cast<std::size_t>(n))) {
        Log("peekrva %s: not readable", r.c_str());
    } else {
        std::string text;
        char h[4];
        for (int i = 0; i < n; ++i) std::snprintf(h, sizeof h, "%02X ", b[i]), text += h;
        Log("peekrva %llX: %s", static_cast<unsigned long long>(rva), text.c_str());
    }
}
HC_COMMAND("peekrva", "peekrva <hex rva> [bytes]: the bytes at that place of the game image (read only; the pose hook's guard bytes)", Cmd_peekrva)

// wait: moved from RunCommand (core_commands.inl) as it was
void Cmd_wait([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    hcv::wait(static_cast<std::uint32_t>(std::atoi(arg.c_str())));
}
HC_COMMAND("wait", "", Cmd_wait)

// script: moved from RunCommand (core_commands.inl) as it was
void Cmd_script([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // script <text>: to the VISE Luau scripts, as event hotcofvie.script (the bridge: bridge_host.inl); tests and the
    // release check (`script selftest`)
    if (arg.empty()) { Log("script <text>"); return; }
    BridgeAppend("bridge_script", arg);
    Log("script: sent \"%s\"", arg.c_str());
}
HC_COMMAND("script", "script <text>: to the VISE Luau scripts, as event hotcofvie.script (the bridge: bridge_host.inl); tests and the", Cmd_script)

// log: moved from RunCommand (core_commands.inl) as it was
void Cmd_log([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // log <text>: a script's line into the mod's log (through the bridge)
    Log("%s", arg.c_str());
}
HC_COMMAND("log", "log <text>: a script's line into the mod's log (through the bridge)", Cmd_log)

#include "commands/all.inl"

// help [text]: every command (the HC_COMMAND table), each with its first line of use; with text: those naming it
void Cmd_help([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    const std::string want = Lower(arg);
    std::size_t n = 0;
    for (const auto& [name, e] : HcCommands()) {
        if (!want.empty() && name.find(want) == std::string::npos && Lower(e.usage).find(want) == std::string::npos) continue;
        ++n;
        if (e.usage[0] && std::string(e.usage).rfind(name, 0) == 0) Log("help: %s", e.usage);
        else Log("help: %s%s%s", name.c_str(), e.usage[0] ? ": " : "", e.usage);
    }
    Log("help: %zu command(s)%s%s", n, want.empty() ? "" : " naming ", want.c_str());
}
HC_COMMAND("help", "help [text]: every command, each with its first line of use; with text: those naming it", Cmd_help)

void RunCommand(const std::string& raw) {
    std::string line = Trim(raw);
    if (line.empty() || line[0] == ';' || line[0] == '#') return;
    std::size_t sp = line.find(' ');
    std::string c = Lower(line.substr(0, sp)), arg = sp == std::string::npos ? "" : Trim(line.substr(sp + 1));
    // the phone pages (core_rphone.inl): a page model comes at each change: its size, not its text
    if (c == "rphone" && arg.rfind("model ", 0) == 0) Log("cmd: rphone model (%zu bytes)", arg.size());
    else if (c != "log") Log(kLogCmd, line.c_str());   // a script's `log` line stands alone
    // (org/registries) one table of commands (HC_COMMAND): each registered by the module that owns it
    const auto it = HcCommands().find(c);
    if (it != HcCommands().end()) it->second.fn(c, arg, line);
    else Log("unknown command: %s", line.c_str());
}

// The bridge (bridge_host.inl): `text` appended to the host's state `key` ("\x1e"-separated), emitted after the tick.
void BridgeAppend(const char* key, const std::string& text) {
    const int n = g_host->state_get(key, nullptr, 0);
    std::string all(n > 0 ? static_cast<std::size_t>(n) : 0, '\0');
    if (n > 0) g_host->state_get(key, all.data(), n);
    if (!all.empty()) all += '\x1e';
    all += text;
    g_host->state_set(key, all.data(), static_cast<int>(all.size()));
}

// The bridge, once a frame: a script's command (the host's state "bridge_in", "<id>|<line>"), run as cmd.txt's are,
// and what the mod logged while it ran (without the "cmd:" line) as the answer "<id>|<lines>" (4 KB at most).
// "quiet <command>": the same, its lines kept out of the log file (a script that asks often: the club's scan). Only
// for a command that asks and changes nothing (QuietAsk): anything a script does stays in the log.
bool QuietAsk(const std::string& command) {
    static const char* const kAsks[] = {"nearby", "where", "interior", "hcstate", "partner of", "onscreen", "tipkey", "carnear",
                                        "carpair", "statusui", "scenerows", "hcfocus", "nline",
                                        "lines page", "safecoord", "option three"};   // (1.3.3) the lines at load; the street's place test; (1.3.4) the street's Three people   // these two: only who draws (Orders 41, 42)
    const std::string c = Lower(command);
    for (const char* a : kAsks) {
        const std::size_t n = std::strlen(a);
        if (c.compare(0, n, a) == 0 && (c.size() == n || c[n] == ' ')) return true;
    }
    return false;
}

void BridgeTick() {
    const int n = g_host->state_get("bridge_in", nullptr, 0);
    if (n <= 0) return;
    std::string in(static_cast<std::size_t>(n), '\0');
    g_host->state_get("bridge_in", in.data(), n);
    g_host->state_set("bridge_in", nullptr, 0);
    const std::size_t bar = in.find('|');
    const std::string id = in.substr(0, bar), line = bar == std::string::npos ? std::string() : in.substr(bar + 1);
    const bool asked = line.rfind("quiet ", 0) == 0;
    const std::string command = asked ? line.substr(6) : line;
    const bool quiet = asked && QuietAsk(command);
    std::string captured;
    g_logCapture = &captured;
    g_logQuiet = quiet;
    RunCommand(command);
    g_logQuiet = false;
    g_logCapture = nullptr;
    if (captured.rfind("cmd: ", 0) == 0) captured.erase(0, captured.find('\n') == std::string::npos ? captured.size() : captured.find('\n') + 1);
    while (!captured.empty() && captured.back() == '\n') captured.pop_back();
    BridgeAppend("bridge_out", id + "|" + captured);
}

void PollCommands() {
    std::string path = g_dir + "cmd.txt";
    std::string text = ReadFile(path);
    if (text.empty()) return;
    std::remove(path.c_str());
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t j = text.find('\n', i);
        RunCommand(text.substr(i, j == std::string::npos ? std::string::npos : j - i));
        if (j == std::string::npos) break;
        i = j + 1;
    }
    if (g_rebuild) {
        g_rebuild = false;
        Rebuild({});
    }
}
