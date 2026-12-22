// Part of hotcofvie_core.cpp: one frame. Move to break free, typing a search, quick keys, drawing the menu, Tick,
// and the state kept across reloads (Shutdown, Restore).

// The hot coffee page's options, kept in hotcoffee_options.ini so they last past a game restart (the host keeps them
// only across core reloads): read at start, written when one changes (checked once a second). (org/registries) Each is
// registered beside its variable (HC_OPTION, core_engine.inl) and written in name order.
std::string g_hcOptionsSaved;

std::string HcOptionsText() {
    std::string t = "; Hot CofVIe: the hot coffee page's options (the game writes this file when one changes)\n";
    for (const auto& [key, o] : HcOptions()) t += key + "=" + std::to_string(o.i ? *o.i : *o.b ? 1 : 0) + "\n";
    return t;
}

void HcOptionsClamp() {
    g_camMode = std::clamp(g_camMode, 0, static_cast<int>(kCamModes.size()) - 1);
    g_hcWhere = std::clamp(g_hcWhere, 0, static_cast<int>(kHcWhere.size()) - 1);
    g_hcAimAngle = std::clamp(g_hcAimAngle, 0, static_cast<int>(kAimAngles.size()) - 1);
    g_hcAimLength = std::clamp(g_hcAimLength, 80, 150), g_hcAimGirth = std::clamp(g_hcAimGirth, 80, 150);
    g_hcAimDepth = std::clamp(g_hcAimDepth, 0, 10);
    g_hcVoiceVol = std::clamp(g_hcVoiceVol, 0, static_cast<int>(kVoiceVolumes.size()) - 1);
}

void HcOptionsLoad() {
    std::ifstream f(g_dir + "hotcoffee_options.ini");
    std::string line;
    while (std::getline(f, line)) {
        std::size_t eq = line.find('=');
        if (eq == std::string::npos || line[0] == ';') continue;
        std::string k = Trim(line.substr(0, eq));
        int v = std::atoi(line.c_str() + eq + 1);
        const auto it = HcOptions().find(k);
        if (it != HcOptions().end()) {
            if (it->second.i) *it->second.i = v;
            else *it->second.b = v != 0;
        }
    }
    HcOptionsClamp();
    g_hcOptionsSaved = HcOptionsText();
}

// (review 2026-12-15) `option <key> [value]`: a saved option read or set by its saved name (tests: the battery switches
// the bonus on for its Cinematic item and puts the player's value back); the file is written as for a change in the menu
// (1.3.4, the lead's X2) The saved options that differ from their defaults, "k=v (default d)" joined, "" when none
std::string HcOptionsChanged() {
    std::string out;
    for (const auto& [name, o] : HcOptions()) {
        const int v = o.i ? *o.i : *o.b ? 1 : 0;
        if (v != o.def) out += (out.empty() ? "" : ", ") + name + "=" + std::to_string(v) + " (default " + std::to_string(o.def) + ")";
    }
    return out;
}

void OptionCommand(const std::string& arg) {
    std::istringstream is(arg);
    std::string key, value;
    is >> key >> value;
    if (key == "changed") {   // `option changed`: a runner's saved options left from looks, visible in the battery's report
        const std::string c = HcOptionsChanged();
        Log("option changed: %s", c.empty() ? "none (every saved option at its default)" : c.c_str());
        return;
    }
    for (const auto& [name, o] : HcOptions()) {
        if (key != name) continue;
        if (!value.empty()) {
            const int v = std::atoi(value.c_str());
            if (o.i) *o.i = v;
            else *o.b = v != 0;
            HcOptionsClamp();
        }
        Log("option %s=%d", o.key, o.i ? *o.i : *o.b ? 1 : 0);
        return;
    }
    std::string names;
    for (const auto& [name, o] : HcOptions()) names += " " + name;
    Log("option %s: no such option (the options:%s)", key.c_str(), names.c_str());
}

void HcOptionsTick() {
    static DWORD last = 0;
    if (GetTickCount() - last < 1000) return;
    last = GetTickCount();
    std::string t = HcOptionsText();
    if (t == g_hcOptionsSaved) return;
    std::ofstream f(g_dir + "hotcoffee_options.ini", std::ios::binary | std::ios::trunc);
    f << t;
    if (f) g_hcOptionsSaved = t;
}

// Moving ends an animation playing on the player, as the game's own interruptible animations do: the game's
// movement controls (stick, keys, whatever truekeys or a wheel feed it) are read every 50 ms after a short grace
// period, and not just after a menu key (the numpad may also drive the game).

void WatchMoveBreak() {
    static DWORD lastCheck = 0, lastAlive = 0;
    if (!g_moveBreaks) return;
    int slot = -1;
    PedKey me{0, 0};
    for (int i = 0; i < 2 && slot < 0; ++i)
        if (g_playing[i].dict) {
            if (!me.first) me = PlayerPed();
            if (g_playing[i].ped == me) slot = i;
        }
    if (slot < 0) return;
    DWORD now = GetTickCount();
    if (now - g_animStartedAt < 700 || now - g_lastMenuKey < 400 || now - lastCheck < 50) return;
    lastCheck = now;
    if (now - lastAlive > 1000) {
        // a one-shot that ended by itself, or something else took over: stop watching
        lastAlive = now;
        if (!PlayingAnim(me, g_playing[slot].dict, g_playing[slot].clip)) {
            g_playing[slot] = PlayingAnimRec{};
            return;
        }
    }
    std::uint64_t r[4] = {};
    float lr = 0.0f, ud = 0.0f;
    if (Call("GET_CONTROL_NORMAL", {0, kInputMoveLR}, r)) lr = hcv_u2f(r[0]);
    r[0] = 0;
    if (Call("GET_CONTROL_NORMAL", {0, kInputMoveUD}, r)) ud = hcv_u2f(r[0]);
    if (std::fabs(lr) > 0.35f || std::fabs(ud) > 0.35f) {
        Log("move break: move LR %.2f UD %.2f", lr, ud);
        if (CuddleOn()) {   // up from a cuddle: let go where they are, never left frozen on the bed
            CuddleEnd("up (you moved)");
            return;
        }
        StopAnimsMenu();
        Status("Animation ended (you moved)");
    }
}

hcv::vi::EngineBackend g_backend;
hcv::ui::Style g_style;

// VISE told when our menu has the keys (vise_core_set_menu_open, which vise-menu calls for its own): its menu and
// Luau scripts then read is_menu_open as 1 (a teammate's review, 2026-12-13).
void ViseMenuOpen(bool open) {
    using SetOpen = void(__cdecl*)(std::int32_t);   // VISE_CALL (__cdecl)
    static SetOpen fn = [] {
        HMODULE core = GetModuleHandleW(L"vise_core.dll");
        return core ? reinterpret_cast<SetOpen>(GetProcAddress(core, "vise_core_set_menu_open")) : nullptr;
    }();
    if (fn) fn(open ? 1 : 0);
}

// While typing a search the game must not act on the letters (W walks, E enters...): its controls are blocked
// every frame (DISABLE_CONTROL_ACTION; the control hashes are joaat of the INPUT_* names).
void BlockGameControls() {
    static std::vector<std::uint32_t> hashes;
    if (hashes.empty()) {
        static const char* kNames[] = {
            "INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_MOVE_UP_ONLY", "INPUT_MOVE_DOWN_ONLY", "INPUT_MOVE_LEFT_ONLY",
            "INPUT_MOVE_RIGHT_ONLY", "INPUT_SPRINT", "INPUT_JUMP", "INPUT_DUCK", "INPUT_ENTER", "INPUT_ATTACK", "INPUT_AIM",
            "INPUT_MELEE_ATTACK", "INPUT_MELEE_GRAPPLE", "INPUT_CONTEXT_A", "INPUT_CONTEXT_B", "INPUT_CONTEXT_RT",
            "INPUT_PICKUP", "INPUT_PHONE", "INPUT_LOOK_BEHIND", "INPUT_INTERACT_LOCKON", "INPUT_DETONATE", "INPUT_RELOAD",
            "INPUT_COVER", "INPUT_SELECT_WEAPON", "INPUT_SPECIAL_ABILITY", "INPUT_CHARACTER_WHEEL", "INPUT_NEXT_CAMERA",
            "INPUT_FRONTEND_PAUSE", "INPUT_FRONTEND_PAUSE_ALTERNATE", "INPUT_GAME_MENU_CANCEL", "INPUT_GAME_MENU_ACCEPT",
            "INPUT_MINIGAME_QUIT", "INPUT_SKIP_CUTSCENE", "INPUT_VEH_ACCELERATE", "INPUT_VEH_BRAKE", "INPUT_VEH_EXIT",
            "INPUT_VEH_HORN", "INPUT_VEH_HANDBRAKE", "INPUT_VEH_MOVE_LR", "INPUT_VEH_CAR_ACCELERATE", "INPUT_VEH_CAR_BRAKE",
            "INPUT_VEH_MOVE_LEFT_ONLY", "INPUT_VEH_MOVE_RIGHT_ONLY", "INPUT_VEH_FLY_THROTTLE_UP", "INPUT_VEH_FLY_THROTTLE_DOWN",
            "INPUT_VEH_FLY_PITCH_UD", "INPUT_PARACHUTE_DEPLOY", "INPUT_FRONTEND_UP", "INPUT_FRONTEND_DOWN",
            "INPUT_FRONTEND_LEFT", "INPUT_FRONTEND_RIGHT", "INPUT_FRONTEND_ACCEPT", "INPUT_FRONTEND_CANCEL", "INPUT_MAP",
            // the scene's own buttons are the game's (core_pad.inl: X the camera, Y the next position, A the beat): what
            // the game does on them on foot is off too (2026-12-13: a sofa's "sit" prompt showed in a scene beside it;
            // X is also a light attack, RB the character switch, LB the weapon wheel)
            "INPUT_CONTEXT", "INPUT_CONTEXT_X", "INPUT_CONTEXT_Y", "INPUT_CONTEXT_ACTION", "INPUT_CONTEXT_SECONDARY",
            "INPUT_CONTEXT_SECONDARY_ACTION", "INPUT_CONTEXT_LB", "INPUT_CONTEXT_RB", "INPUT_CONTEXT_LT",
            "INPUT_INTERACT_POS", "INPUT_INTERACT_NEG", "INPUT_INTERACT_OPTION1", "INPUT_INTERACT_OPTION2",
            "INPUT_INTERACTION_MENU", "INPUT_TALK", "INPUT_DIVE", "INPUT_MELEE_ATTACK_LIGHT", "INPUT_QUICK_THROW_AIM",
            "INPUT_SWITCH_CHARACTER", "INPUT_OPEN_WHEEL_MENU", "INPUT_INTERACT_LOCKON_NEG", "INPUT_INTERACT_LOCKON_POS",
            "INPUT_INTERACT_LOCKON_ROB",
        };
        for (const char* n : kNames) hashes.push_back(static_cast<std::uint32_t>(hcv_engine_hash(n)));
    }
    // the game hides a prompt whose action is disabled: with the game's own prompts up (core_nprompt.inl) the game's
    // menu actions they are drawn for stay on (they do nothing in play)
    static const std::uint32_t kAccept = static_cast<std::uint32_t>(hcv_engine_hash("INPUT_GAME_MENU_ACCEPT")),
                               kCancel = static_cast<std::uint32_t>(hcv_engine_hash("INPUT_GAME_MENU_CANCEL"));
    const bool prompts = nprompt::Up();
    std::uint64_t r[4] = {};
    for (std::uint32_t h : hashes)
        if (!(prompts && (h == kAccept || h == kCancel))) Call("DISABLE_CONTROL_ACTION", {0, h, 1}, r);
}

// A key while typing a search: letters, digits, space, Backspace; Enter or numpad 5 searches, Esc or numpad 0
// cancels (as select and back do in the menu).
void TypeKey(std::uint32_t vk) {
    g_lastMenuKey = GetTickCount();
    if (vk == 0x0D || vk == 0x65) {
        std::string q = Trim(g_typed);
        g_typing = false;
        g_query = q;
        AskRebuild(q.empty() ? std::vector<int>{kRootAnims, 0} : std::vector<int>{kRootAnims, 1, 0});  // the results page
        Status(q.empty() ? "Search cleared" : "Search: %s", q.c_str());
    } else if (vk == 0x1B || vk == 0x60) {
        g_typing = false;
        Status("Search cancelled");
    } else if (vk == 0x08) {
        if (!g_typed.empty()) g_typed.pop_back();
    } else if (g_typed.size() < 40) {
        if (vk == 0x20) g_typed += ' ';
        else if (vk >= 0x41 && vk <= 0x5A) g_typed += static_cast<char>('a' + (vk - 0x41));
        else if (vk >= 0x30 && vk <= 0x39) g_typed += static_cast<char>('0' + (vk - 0x30));
        else if (vk >= 0x61 && vk <= 0x69 && vk != 0x65) g_typed += static_cast<char>('0' + (vk - 0x60));
    }
}

// A raw key before the menu sees it; true when used up here (typing, numpad / for search, the quick keys on numpad
// 1 / 7 / 3, numpad 9 to select a ped). The menu's own keys (numpad 8 / 2 / 4 / 6 / 5 / 0) go on to it.
// Page Up / Down in the menu: a screenful of rows at a time, stopping at either end (after encrypted studios' PR #5)
void MenuPage(int dir) {
    using hcv::ui::Action;
    for (int k = 0; k < std::max(1, g_style.maxVisible); ++k) {
        int was = g_menu->Cursor();
        g_menu->Handle(dir < 0 ? Action::Up : Action::Down);
        int now = g_menu->Cursor();
        if (now == was) break;
        if ((dir > 0) != (now > was)) {   // wrapped round: back, and stop at the end
            g_menu->Handle(dir < 0 ? Action::Down : Action::Up);
            break;
        }
    }
}

bool RawKey(std::uint32_t vk, int down) {
    if (HcActive()) return HcKey(vk, down);  // the hot coffee game takes every key while it runs
    if (g_typing) {
        if (down) TypeKey(vk);
        return true;
    }
    if (!down) return false;
    if ((vk == VK_PRIOR || vk == VK_NEXT) && g_menu->IsOpen()) {
        g_lastMenuKey = GetTickCount();
        MenuPage(vk == VK_PRIOR ? -1 : 1);
        return true;
    }
    if (vk == 0x6F) {  // numpad /: search animations (opens the menu if closed)
        if (!g_menu->IsOpen()) {
            Rebuild({});
            g_menu->SetOpen(true);
        }
        StartSearch();
        return true;
    }
    if ((vk == 0x61 || vk == 0x67 || vk == 0x63) && g_menu->IsOpen()) {  // numpad 1 / 7 / 3: quick keys 1 / 2 / 3
        QuickKey(vk == 0x61 ? 1 : vk == 0x67 ? 2 : 3);
        return true;
    }
    if (vk == 0x69 && g_menu->IsOpen()) {  // numpad 9: select the person in the middle of the screen
        g_lastMenuKey = GetTickCount();
        SelectLookedAt();
        AskRebuild(MenuPath());  // the menu shows the partner and the selected ped's clothes
        return true;
    }
    return false;
}

// The quick keys while the menu is open (numpad 1 / 7 / 3 for k = 1 / 2 / 3), for the page's context (see the file
// header).
void QuickKey(int k) {
    using namespace hcv;
    g_lastMenuKey = GetTickCount();
    const ui::Page* page = &g_menu->Current();
    bool anim = IsIn(g_animPages, page);
    std::vector<int> here = MenuPath();
    if (k == 1) {
        if (anim) g_animOn = (g_animOn + 1) % 5;
        else g_who = (g_who + 1) % 4;
        AskRebuild(here);  // the lists depend on who
    } else if (k == 2) {
        if (anim) {
            g_animMode = (g_animMode + 1) % 3;
        } else {
            PutBack();
            if (g_rebuild) g_rebuildPath = here;  // stay on this page
        }
    } else if (k == 3) {
        if (IsIn(g_nextPages, page)) {
            g_menu->Handle(ui::Action::Down);
            g_menu->Handle(ui::Action::Select);
        } else {
            Status("3 plays or wears the next item on a list page");
        }
    }
    if (g_rebuild) {
        g_rebuild = false;
        Rebuild(g_rebuildPath);
    }
}

// The line under the title: what the quick keys do here, with the current choices.
std::string QuickLine() {
    static const char* kOn[] = {"Me", "Me + partner", "Lucia", "Jason", "Selected"};
    static const char* kMode[] = {"As listed", "Loop", "Once"};
    static const char* kWho[] = {"Player", "Lucia", "Jason", "Selected"};
    if (g_typing) return "Search: " + g_typed + "_    Enter/5 search    Esc/0 cancel";
    const hcv::ui::Page* page = &g_menu->Current();
    bool next = IsIn(g_nextPages, page);
    char b[160];
    if (page == g_selPage)
        std::snprintf(b, sizeof(b), "9 Select the one in the middle of the screen (white marker)");
    else if (IsIn(g_animPages, page))
        std::snprintf(b, sizeof(b), "1 On: %s   7 Mode: %s%s   / Search", kOn[g_animOn % 5], kMode[g_animMode % 3], next ? "   3 Next" : "");
    else
        std::snprintf(b, sizeof(b), "1 Who: %s    7 Put back%s    9 Select", kWho[g_who % 4], next ? "    3 Next" : "");
    return b;
}

void DrawMenu() {
    using namespace hcv;
    ui::DrawList dl = g_menu->Layout(g_style);
    // a taller header: the title moves up, the quick-key line goes under it
    for (ui::DrawCmd& d : dl)
        if (d.kind == ui::DrawCmd::Text) {
            d.y -= 0.008f;
            break;
        }
    // For an item without a hint of its own the toolkit's footer names only the keyboard's keys (Enter, Backspace,
    // Left / Right); the numpad's do the same (Keys() in core_menu.inl), so both are named
    static const std::pair<const char*, const char*> kOurKeys[] = {
        {"Enter  switch on / off", "5 / Enter  switch on / off"},
        {"Left / Right  change", "4 / 6  change"},
        {"Enter  open      Backspace  back", "5 / Enter  open      0 / Backspace  back"},
        {"Enter  run", "5 / Enter  run"},
    };
    for (ui::DrawCmd& d : dl)
        if (d.kind == ui::DrawCmd::Text)
            for (const auto& k : kOurKeys)
                if (d.text == k.first) d.text = k.second;
    ui::DrawCmd t;
    t.kind = ui::DrawCmd::Text;
    t.x = g_style.x + g_style.padX * 1.5f;
    t.y = g_style.y + 0.058f;
    t.scale = 0.24f;
    t.font = g_style.font;
    t.color = g_style.subText;
    t.text = ui::FitText(QuickLine(), g_style.width - 3 * g_style.padX, t.scale, t.font, g_style);
    dl.push_back(std::move(t));
    ui::Submit(g_backend, dl);
}

// `text` split on spaces into lines no wider than `maxW` (screen widths) at `scale`; a word wider than that gets a line
// of its own (FitText cuts it when drawn)
std::vector<std::string> WrapWords(const std::string& text, float maxW, float scale) {
    using namespace hcv;
    std::vector<std::string> lines(1);
    for (std::size_t i = 0; i < text.size();) {
        std::size_t sp = text.find(' ', i);
        const std::string word = text.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
        i = sp == std::string::npos ? text.size() : sp + 1;
        if (word.empty()) continue;
        std::string& cur = lines.back();
        const std::string joined = cur.empty() ? word : cur + " " + word;
        if (cur.empty() || ui::TextWidth(joined, scale, ui::font::Regular, g_style) <= maxW) cur = joined;
        else lines.push_back(word);
    }
    return lines;
}

// The status line at `x`, `y` (top), `maxW` wide: two lines at the usual size, else up to three smaller ones (the
// third ends "..." if more is left), all above the menu's header (y 0.085) when it is open.
void StatusLines(const std::string& text, float x, float y, float maxW) {
    using namespace hcv;
    // (2026-12-15, the owner: "Smaller text maybe") 0.30 and 0.26; they were 0.36 and 0.30
    float scale = 0.30f, step = 0.0195f;
    std::vector<std::string> lines = WrapWords(text, maxW, scale);
    if (lines.size() > 2) {
        scale = 0.26f, step = 0.017f;
        lines = WrapWords(text, maxW, scale);
        if (lines.size() > 3) {
            std::string rest = lines[2];
            for (std::size_t i = 3; i < lines.size(); ++i) rest += " " + lines[i];
            lines.resize(3);
            lines[2] = rest;
        }
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        ui::DrawCmd t;
        t.kind = ui::DrawCmd::Text;
        t.x = x;
        t.y = y + step * static_cast<float>(i);
        t.scale = scale;
        t.color = {255, 255, 255, 255};
        t.text = ui::FitText(lines[i], maxW, scale, ui::font::Regular, g_style);
        g_backend.Draw(t);
    }
}

// One frame of the menu (the host calls it on its script fiber).
bool g_started = false, g_wasOpen = false;
DWORD g_lastPoll = 0;

// (1.3.3, `perf`) The scene's state for the perf window: 1 idle, 2 starting (the Cinematic fade and enter, or the first
// 3 s of a scene), 4 playing, 8 finishing (won or lost, the Cinematic ending and exit)
int PerfSceneState() {
    if (g_cin.stage == kCinIn || g_cin.stage == kCinEnter) return 2;
    if (g_cin.stage == kCinEnding || g_cin.stage == kCinExit || g_cin.stage == kCinOut) return 8;
    if (!g_hc.on) return 1;
    if (g_hc.state != 0) return 8;
    return GetTickCount() - g_hc.startedAt < 3000 ? 2 : 4;
}

void Tick() {
    using namespace hcv;
    perf::Window();   // (1.3.3) `perf`: the 10 s report when due
    perf::Frame();    // the time since the last tick
    HC_PERF("the whole tick");
    if (perf::g_on) ++perf::g_frames;
    if (!g_started) {
        g_started = true;
        g_style.x = 0.70f;
        g_style.headerHeight = 0.084f;  // room for the quick-key line under the title
        LoadMenuKey();  // the menu key setup asked for
        g_input = std::make_unique<ui::InputQueue>(Keys());
        Log("menu key: %s", g_menuKeyName.c_str());
        LoadOutfits();
        LoadNames();
        bool open = false;
        g_host->state_get("open", &open, sizeof(open));
        Rebuild({});
        g_menu->SetOpen(open);
        if (open) Rebuild({});
        HcOptionsLoad();  // then the host's copy, if a core before this one ran (the same, or newer)
        CamRestore();
        BonusLoad();
        PropNamesStart();
        Status("Hot CofVIe " HOTCOFVIE_VERSION " loaded (build " __DATE__ " " __TIME__ ")%s", g_host->hook_ok ? "" : "; outfit tracking is OFF");
    }
    if (GetTickCount() - g_lastPoll > kCmdPollMs) {   // (docs/COMPAT.md: other mods rely on it)
        g_lastPoll = GetTickCount();
        HC_PERF("PollCommands");
        PollCommands();
    }
    { HC_PERF("BridgeTick"); BridgeTick(); }   // a VISE Luau script's command, through the bridge (core_commands.inl): one a frame
    { HC_PERF("rphone::Tick"); rphone::Tick(); }   // the phone pages in the phone (core_rphone.inl): nothing until its option is on
    {
        static DWORD lastForget = 0;
        if (GetTickCount() - lastForget > 5000) {
            lastForget = GetTickCount();
            ForgetGonePeds();
        }
    }
    std::uint32_t vk;
    int down;
    std::vector<ui::Action> keyActs;   // the runner's keys for A / B in the menu (Shift, R: core_pad.inl)
    perf::Scope perfKeys("the key loop");
    while (g_host->pop_key(&vk, &down)) {
        g_rawFresh = PadRawKey(vk, down);   // held keys, and the keyboard's echo through the pad (core_pad.inl)
        if (g_rawFresh && g_menu->IsOpen() && !g_typing && !HcActive() && Keys().Map(vk) == ui::Action::None) {
            if (PadIsKey(Pad::A, vk)) { keyActs.push_back(ui::Action::Select); continue; }
            if (PadIsKey(Pad::B, vk)) { keyActs.push_back(ui::Action::Back); continue; }
        }
        if (RawKey(vk, down)) {
            if (g_rebuild) {
                g_rebuild = false;
                Rebuild(g_rebuildPath);
            }
            continue;
        }
        ui::InputQueue::OnKey(vk, down, g_input.get());
    }
    // the game's pad controls this tick (core_pad.inl), after this tick's keys (so vodka's echo of them is known), and
    // the stick before a scene blocks the game's movement for the next frame
    { HC_PERF("PadRead"); PadRead(); }
    { HC_PERF("PadLogTick"); PadLogTick(); }
    { HC_PERF("PadReadMove"); PadReadMove(); }
    if (g_typing || HcActive()) { HC_PERF("BlockGameControls"); BlockGameControls(); }
    { HC_PERF("nprompt::Tick"); nprompt::Tick(); }
    { HC_PERF("HcPrepTick"); HcPrepTick(); }          // (1.3.3, J) a start getting ready, without waiting
    { HC_PERF("HcDressBackTick"); HcDressBackTick(); }  // a scene's dress-back still loading
    { HC_PERF("HcApartTick"); HcApartTick(); }  // (1.3.4, Z) 2 s after a let-go: how far apart the pair stands
    { HC_PERF("HcTick"); HcTick(); }
    if (perf::g_on) perf::g_states |= PerfSceneState();
    { HC_PERF("WallTick"); WallTick(); }    // (1.3.4) a wall scene's search for its wall, a few probes a frame (core_wall.inl)
    { HC_PERF("CuddleTick"); CuddleTick(); }
    { HC_PERF("HideTick"); HideTick(); }    // whom the core hid (core_club.inl, Order 22): nobody left hidden
    { HC_PERF("CarSceneTick"); CarSceneTick(); }
#ifdef HOTCOFVIE_DEV
    { HC_PERF("bedtest::Tick"); bedtest::Tick(); }   // (1.3.4, N) the bed test's rounds (core_bedtest.inl)
#endif   // a car scene's check and its 20 s (core_cars.inl, Order 25 test)
    { HC_PERF("CarMenuTick"); CarMenuTick(); }    // the Hot coffee page built again when the pair's seating in a car changes (Order 25)
    { HC_PERF("HeldTick"); HeldTick(); }    // people held from a game script (core_debug.inl `partner hold <lo> <hi>`)
    { HC_PERF("FocusTick"); FocusTick(); }   // the person the player faces or engages: the scripts hear a change (core_select.inl)
    { HC_PERF("KeepNearTick"); KeepNearTick(); }
    { HC_PERF("VoiceAuditionTick"); VoiceAuditionTick(); }
    { HC_PERF("CinTick"); CinTick(); }
    { HC_PERF("SwapFadeTick"); SwapFadeTick(); }   // the quick fade round a change of position (core_swapfade.inl)
    { HC_PERF("ThreeTick"); ThreeTick(); }   // (1.3.4, O) the third person: her walk, her wait, the held swap key (core_three.inl)
    { HC_PERF("FinishFxTick"); FinishFxTick(); }   // (1.3.3) the finish effect's pulses and the wet look after (core_finishfx.inl)
    { HC_PERF("CamTick"); CamTick(); }
    { HC_PERF("AimTick"); AimTick(); }
    { HC_PERF("TongueTick"); TongueTick(); }   // the jaw and tongue of a scene's person (core_tongue.inl)
    { HC_PERF("body_details::Tick"); body_details::Tick(); }   // the check of the body detail put on last (core_body_details.inl)
    { HC_PERF("bodyshape::Tick"); bodyshape::Tick(GetTickCount()); }   // (1.3.3) the body shapes of the people near (core_bodyshape.inl)
    { HC_PERF("fitscene::SceneTick"); fitscene::SceneTick(GetTickCount()); }   // (1.3.4) a scene's fit = with "Fit to partner" on (core_fitscene.inl)
    { HC_PERF("body_details::tag::Tick"); body_details::tag::Tick(); }   // (1.3.1) the game's content tag, on only while a part that needs it is worn
    { HC_PERF("BonusTick"); BonusTick(); }
    { HC_PERF("HcOptionsTick"); HcOptionsTick(); }
    { HC_PERF("PropNamesStart"); PropNamesStart(); }  // once the names file is there (setup installs it last)
    // the game's pad controls (core_pad.inl): the menu opens with LB + RB + Menu (F5 too), and is driven by the d-pad,
    // A and B (the arrows, Enter and Backspace with vodka's keys, which also arrive raw: PadFire counts one)
    std::vector<ui::Action> padActs;
    if (!HcActive()) {
        if (PadMenuCombo()) padActs.push_back(ui::Action::Open);
        if (g_menu->IsOpen() && !g_typing) {
            if (PadRepeat(Pad::Up)) padActs.push_back(ui::Action::Up);
            if (PadRepeat(Pad::Down)) padActs.push_back(ui::Action::Down);
            if (PadRepeat(Pad::Left)) padActs.push_back(ui::Action::Left);
            if (PadRepeat(Pad::Right)) padActs.push_back(ui::Action::Right);
            if (PadPressed(Pad::A)) padActs.push_back(ui::Action::Select);
            if (PadPressed(Pad::B)) padActs.push_back(ui::Action::Back);
        }
    }
    std::size_t padNext = 0, keyNext = 0;
    for (;;) {
        ui::Action a = g_input->Pop();
        bool fromPad = false;
        if (a == ui::Action::None && keyNext < keyActs.size()) a = keyActs[keyNext++];
        if (a == ui::Action::None) {
            if (padNext >= padActs.size()) break;
            a = padActs[padNext++];
            fromPad = true;
        }
        // one press of a key that came both raw and as the game's pad control
        const PadAct pa = a == ui::Action::Up ? PadAct::Up : a == ui::Action::Down ? PadAct::Down : a == ui::Action::Left ? PadAct::Left
                          : a == ui::Action::Right ? PadAct::Right : a == ui::Action::Select ? PadAct::Select
                          : a == ui::Action::Back ? PadAct::Back : PadAct::Open;
        if (!PadFire(pa, fromPad)) continue;
        g_lastMenuKey = GetTickCount();
        if (a == ui::Action::Open && !g_menu->IsOpen()) {
            Rebuild({});  // fresh lists on every open
            g_menu->SetOpen(true);
            continue;
        }
        g_menu->Handle(a);
        if (g_rebuild) {
            g_rebuild = false;
            Rebuild(g_rebuildPath);
        }
    }
    perfKeys.End();   // (the key loop's slot ends with the menu's input)
    if (!HcActive()) { HC_PERF("WatchMoveBreak"); WatchMoveBreak(); }
    bool open = g_menu->IsOpen();
    if (!HcActive()) { HC_PERF("SelDraw"); SelDraw(open); }
    if (open) { HC_PERF("DrawMenu"); DrawMenu(); }
    // The game's controls the menu's keys and buttons overlap stay off while it is open, and 400 ms after it closes:
    // the key that closed it is still down then, and vodka's echo of it would act in the game (Backspace's X: a light
    // attack, 2026-12-13)
    static DWORD closedAt = 0;
    if (!open && g_wasOpen) closedAt = GetTickCount();
    if (open || GetTickCount() - closedAt < 400) {
        vi::DisableMenuControls();
        // and Jump and Sprint while the menu is open (after encrypted studios' PR #5)
        std::uint64_t r[4] = {};
        for (const char* c : {"INPUT_JUMP", "INPUT_SPRINT"})
            Call("DISABLE_CONTROL_ACTION", {0, static_cast<std::uint32_t>(hcv_engine_hash(c)), 0}, r);
    }
    { HC_PERF("HcDraw"); HcDraw(); }
    { HC_PERF("CtlWatchTick"); CtlWatchTick(); }   // research (core_commands.inl): the game's controls just pressed
    bool showStatus = !g_status.empty() && GetTickCount() - g_statusAt < 5000 && !StatusUiOn();   // (Order 41) the hint box
    if (showStatus) {
        // the hot coffee page's own messages start with "Hot coffee": shown as they are ("Hot CofVIe: Hot coffee: ..."
        // read as a stutter, the owner 2026-12-13); the rest get the mod's name
        const std::string text = g_status.rfind("Hot coffee", 0) == 0 ? g_status : "Hot CofVIe: " + g_status;
        // from the menu's left edge to the screen's right, wrapped on spaces (long lines ran off the screen, 2026-12-13):
        // two lines at the usual size, else up to three smaller ones, the last cut with "..."; above the menu's header
        StatusLines(text, g_style.x, 0.02f, 0.985f - g_style.x);
    }
    { HC_PERF("CinDraw"); CinDraw(); }  // the Cinematic flow's black, over everything
    if (open != g_wasOpen) {
        Log("menu %s", open ? "opened" : "closed");
        ViseMenuOpen(open);
        BridgeAppend("bridge_script", open ? "menu opened" : "menu closed");   // the club's tip line hides under it
    }
    g_wasOpen = open;
}

// State that outlives a reload: the character choice, whether the menu is open, the selected ped, each ped's look
// before our first change, and the requests we put on peds (released when replaced).
struct OwnRequest {
    std::uint64_t lo, hi;
    std::uint32_t request;
};

// The animation page's settings, kept across reloads.
struct AnimSettings {
    int on, mode, place;
    float dist, blend;
    bool moveBreaks;
};

void Shutdown() {
    rphone::Shutdown();   // the phone pages: the drawer finished, their state kept for the next core
    if (g_wasOpen) ViseMenuOpen(false);   // our menu goes with this core: VISE's flag too
    body_details::tag::Apply(false, "the core shuts down");   // (1.3.1) never left on by a core that is gone
    g_host->state_set("who", &g_who, sizeof(g_who));
    AnimSettings as{g_animOn, g_animMode, g_pairPlace, g_pairDist, g_animBlend, g_moveBreaks};
    g_host->state_set("anim", &as, sizeof(as));
    bool open = g_menu && g_menu->IsOpen();
    g_host->state_set("open", &open, sizeof(open));
    std::vector<OwnRequest> own;
    for (const auto& r : g_ownRequest) own.push_back({r.first.first, r.first.second, r.second});
    g_host->state_set("own", own.data(), static_cast<int>(own.size() * sizeof(OwnRequest)));
    g_host->state_set("sel", &g_sel, sizeof(g_sel));
    std::vector<OwnRequest> keep;
    for (const auto& r : g_keeper) keep.push_back({r.first.first, r.first.second, r.second});
    g_host->state_set("keep", keep.data(), static_cast<int>(keep.size() * sizeof(OwnRequest)));
    // first looks: lo, hi, count, then the keys, for each ped
    std::vector<std::uint64_t> first;
    for (const auto& f : g_firstLook) {
        first.push_back(f.first.first);
        first.push_back(f.first.second);
        first.push_back(f.second.size());
        first.insert(first.end(), f.second.begin(), f.second.end());
    }
    g_host->state_set("first", first.data(), static_cast<int>(first.size() * sizeof(std::uint64_t)));
    std::vector<std::uint64_t> body;
    for (const auto& f : g_firstBody) {
        body.push_back(f.first.first);
        body.push_back(f.first.second);
        body.push_back(f.second.size());
        body.insert(body.end(), f.second.begin(), f.second.end());
    }
    g_host->state_set("firstbody", body.data(), static_cast<int>(body.size() * sizeof(std::uint64_t)));
    g_menu.reset();
    CamDrop(0);
    AimShutdown();
    CuddleEnd("the core reloaded");   // its clip is unpatched below and the next core does not know it: they get up
    HideShowAll("the core shut down", false);   // nobody left hidden (Order 22)
    CarSceneStop("the core reloaded");
    HeldShutdown();   // claims on people from game scripts go back; one in or just out of a scene goes to the next core
    HcLiftDown();
    HcUncalm();
    PropNamesStop();
    BonusSave();
    int camOpts[6] = {g_camMode, g_camLight ? 1 : 0, g_camDof ? 1 : 0, g_hcAuto ? 1 : 0, g_hcAim ? 1 : 0, g_hcBonus ? 1 : 0};
    g_host->state_set("camopts", camOpts, sizeof(camOpts));
    StopShots();
    // animation patches go back with the core that made them (the next core would not know the originals)
    if (!g_patchUndo.empty()) AnimUnpatch();
    Log("core shut down");
}

void Restore() {
    g_host->state_get("who", &g_who, sizeof(g_who));
    {   // (1.3.1) the content tag a last copy of this core left on (it went without its shutdown): off
        bool left = false;
        if (g_host->state_get("bodytag", &left, sizeof left) == static_cast<int>(sizeof left) && left) {
            body_details::tag::g_ours = true;
            body_details::tag::Apply(false, "the last core left it on");
        }
    }
    AnimSettings as{};
    if (g_host->state_get("anim", &as, sizeof(as)) == static_cast<int>(sizeof(as))) {
        g_animOn = (as.on % 5 + 5) % 5;
        g_animMode = as.mode % 3;
        g_pairPlace = as.place % 4;
        g_pairDist = (std::max)(0.0f, (std::min)(1.5f, as.dist));
        g_animBlend = (std::max)(0.0f, (std::min)(2.0f, as.blend));
        g_moveBreaks = as.moveBreaks;
    }
    std::vector<OwnRequest> own(512);
    int bytes = g_host->state_get("own", own.data(), static_cast<int>(own.size() * sizeof(OwnRequest)));
    own.resize(static_cast<std::size_t>(bytes) / sizeof(OwnRequest));
    for (const OwnRequest& r : own) g_ownRequest[{r.lo, r.hi}] = r.request;
    g_host->state_get("sel", &g_sel, sizeof(g_sel));
    {
        int kb = g_host->state_get("keep", nullptr, 0);
        std::vector<OwnRequest> keep(kb > 0 ? static_cast<std::size_t>(kb) / sizeof(OwnRequest) : 0);
        if (!keep.empty()) g_host->state_get("keep", keep.data(), static_cast<int>(keep.size() * sizeof(OwnRequest)));
        for (const OwnRequest& r : keep) g_keeper[{r.lo, r.hi}] = r.request;
    }
    int fb = g_host->state_get("first", nullptr, 0);
    std::vector<std::uint64_t> first(fb > 0 ? static_cast<std::size_t>(fb) / sizeof(std::uint64_t) : 0);
    if (!first.empty()) g_host->state_get("first", first.data(), static_cast<int>(first.size() * sizeof(std::uint64_t)));
    for (std::size_t i = 0; i + 3 <= first.size();) {
        PedKey p{first[i], first[i + 1]};
        std::size_t n = static_cast<std::size_t>(first[i + 2]);
        i += 3;
        if (n > first.size() - i) break;
        g_firstLook[p] = Items(first.begin() + static_cast<std::ptrdiff_t>(i), first.begin() + static_cast<std::ptrdiff_t>(i + n));
        i += n;
    }
    int bb = g_host->state_get("firstbody", nullptr, 0);
    std::vector<std::uint64_t> body(bb > 0 ? static_cast<std::size_t>(bb) / sizeof(std::uint64_t) : 0);
    if (!body.empty()) g_host->state_get("firstbody", body.data(), static_cast<int>(body.size() * sizeof(std::uint64_t)));
    for (std::size_t i = 0; i + 3 <= body.size();) {
        PedKey p{body[i], body[i + 1]};
        std::size_t n = static_cast<std::size_t>(body[i + 2]);
        i += 3;
        if (n > body.size() - i) break;
        g_firstBody[p] = Items(body.begin() + static_cast<std::ptrdiff_t>(i), body.begin() + static_cast<std::ptrdiff_t>(i + n));
        i += n;
    }
    HeldRestore();   // people the last core held in or just out of a scene (core_debug.inl HeldShutdown)
    HiddenRestore();   // whom a core unloaded without its Shutdown hid: shown on the first tick (core_club.inl)
}
