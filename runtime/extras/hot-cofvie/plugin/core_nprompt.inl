// Part of hotcofvie_core.cpp. The game's own prompts: a row at the bottom right that the GAME draws, in its own font and
// with the key or button art the runner shows for the game action the row is bound to (the owner, 2026-12-15: "is
// there no way we can draw reuse the same key prompts the way vodka/larp would display them?"; "i want native prompts
// in this release").
//
// How the game makes one (VISE's notes docs\ui\prompts.md and its core\src\game_ui.cpp, MIT, letilav0 and contributors:
// the knowledge only, see CREDITS.md): on a thread inside a game script,
//   _UI_PROMPT_REGISTER_BEGIN() -> handle
//   _UI_PROMPT_SET_TYPE(handle, 7) and (handle, 17)      the game's own "Leave" prompt's types: no input test, no
//                                                         global hold, and a prompt with no context shows anywhere
//   _UI_PROMPT_SET_CONTROL_ACTION(handle, action)         the game action whose key art is drawn
//   _UI_PROMPT_SET_STANDARD_MODE(handle, 0)
//   the literal words: the prompt's object from its handle (the game's pool lookup), then the builder's plain-string
//   setter (prompt, 0, text), under the scripts' UI command lock (no native takes a literal string)
//   _UI_PROMPT_END_REGISTRATION(handle)
// The action has to be set before the registration ends: set afterwards the art does not change, and a second prompt
// registered on an action another one holds does not show (both seen in the game, 2026-12-15, through VISE's
// vise.gameui.prompt, which gives every prompt the interact action).
//
// The three game functions and the lock are called by address, each one's first bytes tested before the first call
// (another game build: no native prompts, and the callers draw their own rows as before). A fault in them turns native
// prompts off until the game restarts.
bool InAnyVehicle(const PedKey& p);   // core_cars.inl

namespace nprompt {

constexpr std::uintptr_t kRvaLookup = 0x029E8D30, kRvaSetText = 0x00508D30, kRvaLock = 0x00004B40, kRvaUnlock = 0x04D9DAB0,
                         kRvaLockObject = 0x0AAD44E0;
bool g_checked = false, g_ok = false, g_faulted = false;
const char* g_why = "not tried";

bool Ready() {
    if (g_faulted) return false;
    if (g_checked) return g_ok;
    g_checked = true;
    struct Want {
        std::uintptr_t rva;
        std::vector<std::uint8_t> bytes;
        const char* what;
    };
    const Want wants[] = {
        {kRvaLookup, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8}, "the prompt lookup"},
        {kRvaSetText, {0x48, 0x85, 0xC9, 0x74, 0x12, 0x4D, 0x85, 0xC0, 0x75, 0x05, 0xE9}, "the prompt's text setter"},
        {kRvaLock, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C}, "the UI command lock"},
        {kRvaUnlock, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF}, "the UI command unlock"},
    };
    if (!g_base) { g_why = "the game's base address is not known"; return false; }
    for (const Want& w : wants) {
        std::uint8_t have[16] = {};
        if (!ReadOk(reinterpret_cast<const void*>(g_base + w.rva), have, w.bytes.size()) ||
            std::memcmp(have, w.bytes.data(), w.bytes.size()) != 0) {
            g_why = w.what;
            Log("nprompt: %s is not where this game build has it: no native prompts (the mod's own rows draw)", w.what);
            return false;
        }
    }
    g_ok = true;
    g_why = "ready";
    return true;
}

// The literal words on a prompt being registered, under the UI lock (LockedGuarded, core_engine.inl: let go even after
// a fault). 0 no prompt for the handle, 1 set, -1 a fault.
struct SetTextWork {
    std::uintptr_t base;
    int handle;
    const char* text;
};
int SetTextWorkRun(void* p) {
    const SetTextWork& w = *static_cast<const SetTextWork*>(p);
    void* const prompt = reinterpret_cast<void* (*)(std::int32_t)>(w.base + kRvaLookup)(w.handle);
    if (!prompt) return 0;
    reinterpret_cast<void (*)(void*, std::uint32_t, const char*)>(w.base + kRvaSetText)(prompt, 0u, w.text);
    return 1;
}
int SetTextGuarded(std::uintptr_t base, int handle, const char* text) {
    SetTextWork w{base, handle, text};
    return LockedGuarded(reinterpret_cast<GameLockFn>(base + kRvaLock), reinterpret_cast<GameLockFn>(base + kRvaUnlock),
                         reinterpret_cast<void*>(base + kRvaLockObject), SetTextWorkRun, &w);
}

void Delete(int handle) {
    std::uint64_t r[4] = {};
    if (handle) Call("_UI_PROMPT_DELETE", {static_cast<std::uint64_t>(static_cast<std::uint32_t>(handle))}, r);
}

// One prompt: `text` with the art of `action` (and of `action2` beside it, when given). Its handle, or 0.
int Make(const std::string& text, std::uint32_t action, std::uint32_t action2 = 0) {
    if (!Ready() || text.empty() || text.size() > 255) return 0;
    std::uint64_t r[4] = {};
    if (!Call("_UI_PROMPT_REGISTER_BEGIN", {}, r)) { g_why = "the game has no prompt natives"; return 0; }
    const int handle = static_cast<int>(static_cast<std::uint32_t>(r[0]));
    if (!handle) return 0;
    const std::uint64_t h = static_cast<std::uint32_t>(handle);
    Call("_UI_PROMPT_SET_TYPE", {h, 7}, r);
    Call("_UI_PROMPT_SET_TYPE", {h, 17}, r);
    Call("_UI_PROMPT_SET_CONTROL_ACTION", {h, action}, r);
    if (action2) Call("_UI_PROMPT_SET_CONTROL_ACTION", {h, action2}, r);
    Call("_UI_PROMPT_SET_STANDARD_MODE", {h, 0}, r);
    const int set = SetTextGuarded(g_base, handle, text.c_str());
    if (set < 0) {
        g_faulted = true;
        g_why = "the text setter faulted";
        Log("nprompt: the game's text setter faulted: native prompts are off until the game restarts");
        return 0;
    }
    if (set == 0) {
        Delete(handle);
        return 0;
    }
    Call("_UI_PROMPT_END_REGISTRATION", {h}, r);
    return handle;
}

bool Valid(int handle) {
    std::uint64_t r[4] = {};
    return handle && Call("_UI_PROMPT_IS_VALID", {static_cast<std::uint64_t>(static_cast<std::uint32_t>(handle))}, r) && (r[0] & 0xFF) != 0;
}

bool JustPressed(int handle) {
    std::uint64_t r[4] = {};
    return handle && Call("_UI_PROMPT_IS_JUST_PRESSED", {static_cast<std::uint64_t>(static_cast<std::uint32_t>(handle))}, r) && (r[0] & 0xFF) != 0;
}

// The game's hash of a control action's name ("INPUT_SPRINT"): Jenkins' one-at-a-time over the lower-case name
std::uint32_t ActionHash(const std::string& name) {
    std::uint32_t h = 0;
    for (char c : name) {
        h += static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(c)));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// An action as a test names it: "INPUT_..." or its hash in hex
std::uint32_t ActionOf(const std::string& word) {
    if (word.rfind("INPUT_", 0) == 0 || word.rfind("input_", 0) == 0) return ActionHash(word);
    return static_cast<std::uint32_t>(std::strtoul(word.c_str(), nullptr, 16));
}

std::vector<int> g_test;   // `nprompt add`'s prompts

// ---------------------------------------------------------------- a scene's rows and the scripts' lines, as prompts
// The game action each pad button's art is drawn for. The game's menu actions: one for every button, and they do
// nothing in play. Read in the game (2026-12-15, vodka v0.7.1, the keyboard's art in brackets): ACCEPT A [Shift],
// CANCEL B [R], OPTION X [Space], EXTRA_OPTION Y [F], TAB_LEFT LB [Tab], TAB_RIGHT RB [Q], TAB_LEFT_SECONDARY LT [RMB],
// TAB_RIGHT_SECONDARY RT [LMB], UP / DOWN / LEFT / RIGHT the D-pad. The game hides a prompt whose action is disabled:
// the mod's own block of the game's controls in a scene (core_frame.inl) leaves these alone while prompts are up.
std::uint32_t ButtonAction(Pad p) {
    switch (p) {
    case Pad::A: return ActionHash("INPUT_GAME_MENU_ACCEPT");
    case Pad::B: return ActionHash("INPUT_GAME_MENU_CANCEL");
    case Pad::X: return ActionHash("INPUT_GAME_MENU_OPTION");
    case Pad::Y: return ActionHash("INPUT_GAME_MENU_EXTRA_OPTION");
    case Pad::LB: return ActionHash("INPUT_GAME_MENU_TAB_LEFT");
    case Pad::RB: return ActionHash("INPUT_GAME_MENU_TAB_RIGHT");
    case Pad::LT: return ActionHash("INPUT_GAME_MENU_TAB_LEFT_SECONDARY");
    case Pad::RT: return ActionHash("INPUT_GAME_MENU_TAB_RIGHT_SECONDARY");
    case Pad::Up: return ActionHash("INPUT_GAME_MENU_UP");
    case Pad::Down: return ActionHash("INPUT_GAME_MENU_DOWN");
    case Pad::Left: return ActionHash("INPUT_GAME_MENU_LEFT");
    case Pad::Right: return ActionHash("INPUT_GAME_MENU_RIGHT");
    default: return 0;
    }
}

struct Row {
    std::string text;
    std::uint32_t action = 0, action2 = 0;
    Pad btn = Pad::Count;   // the pad button a one-action row stands for (its press is read from the prompt)
    bool operator==(const Row& o) const { return text == o.text && action == o.action && action2 == o.action2 && btn == o.btn; }
};

// A set of rows kept as prompts: made again when the words, the actions or their number change, and when the game
// dropped one (a prompt belongs to the game script it was made in, and goes with it)
struct Set {
    std::vector<Row> rows;
    std::vector<int> handles;
    DWORD checked = 0, failedAt = 0;

    void Clear() {
        for (int h : handles) Delete(h);
        handles.clear();
        rows.clear();
    }
    // The prompt of button `p` is held now
    bool Down(Pad p) const {
        for (std::size_t i = 0; i < handles.size() && i < rows.size(); ++i) {
            if (rows[i].btn != p || rows[i].action2) continue;
            std::uint64_t r[4] = {};
            if (Call("_UI_PROMPT_IS_PRESSED", {static_cast<std::uint64_t>(static_cast<std::uint32_t>(handles[i]))}, r) && (r[0] & 0xFF)) return true;
        }
        return false;
    }
    // True when the game draws `want` now
    bool Show(const std::vector<Row>& want) {
        if (want.empty()) { Clear(); return false; }
        if (!Ready()) return false;
        const DWORD now = GetTickCount();
        bool same = want == rows && handles.size() == want.size();
        if (same && now - checked >= 1000) {
            checked = now;
            for (int h : handles) same = same && Valid(h);
        }
        if (same) return true;
        Clear();
        if (failedAt && now - failedAt < 5000) return false;   // not every frame after a failure
        for (const Row& r : want) {
            const int h = r.action ? Make(r.text, r.action, r.action2) : 0;
            if (!h) {
                Clear();
                failedAt = now | 1u;
                Log("nprompt: \"%s\" was not made (%s): the mod's own rows draw", r.text.c_str(), g_why);
                return false;
            }
            handles.push_back(h);
        }
        failedAt = 0;
        rows = want;
        checked = now;
        return true;
    }
};

Set g_scene;   // a scene's button rows (core_hotcoffee.inl)
Set g_line;    // the scripts' one prompt line (Tip for more, Pay for services, Hot coffee): `nline`
DWORD g_lineAt = 0;
bool g_on = true;   // `nprompt on|off`: the game's own prompts, or the mod's rows as before
HC_OPTION("gameprompts", g_on)   // saved in hotcoffee_options.ini (core_frame.inl)

bool Up() { return !g_scene.handles.empty() || !g_line.handles.empty(); }

bool ButtonDown(Pad p) { return g_scene.Down(p); }

// Every frame: the scripts' line goes when they stopped saying it (they say it every half second while it shows)
void Tick() {
    if (!g_line.handles.empty() && GetTickCount() - g_lineAt > 1500) g_line.Clear();
}

}  // namespace nprompt

// nline <button> <words> | nline off (a quiet ask of the scripts): their prompt line as one of the game's prompts on
// that pad button's action; "nline: game" when the game draws it, "nline: own" when the scripts have to
void NLineCommand(const std::string& arg) {
    const std::vector<std::string> tok = Words(arg);
    // not at a wheel or in a seat: the game hides its prompts for most buttons in a vehicle (seen in a car scene), and
    // a hidden line would be no line at all; (1.3.4, the lead's look) but an action named by its hash (8 hex digits: the
    // phone's own Back, 308588E6) is the phone's, drawn in a car too: in the car the BACK prompt was missing
    // nor on the keyboard of a runner whose keys the mod does not know (PadKeysTrusted, core_pad.inl)
    if (tok.size() < 2 || !nprompt::g_on || (InAnyVehicle(PlayerPed()) && !(tok[0].size() == 8 && tok[0].find_first_not_of("0123456789abcdefABCDEF") == std::string::npos)) ||
        !(g_padUsedLast || PadKeysTrusted())) {
        nprompt::g_line.Clear();
        Log("nline: own");
        return;
    }
    static const std::pair<const char*, Pad> kButtons[] = {
        {"A", Pad::A}, {"B", Pad::B}, {"X", Pad::X}, {"Y", Pad::Y}, {"LB", Pad::LB}, {"RB", Pad::RB}, {"LT", Pad::LT}, {"RT", Pad::RT},
        {"DPADUP", Pad::Up}, {"DPADDOWN", Pad::Down}, {"DPADLEFT", Pad::Left}, {"DPADRIGHT", Pad::Right},
        {"UP", Pad::Up}, {"DOWN", Pad::Down}, {"LEFT", Pad::Left}, {"RIGHT", Pad::Right}};
    std::string name = tok[0];
    for (char& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    std::uint32_t action = 0;
    for (const auto& [n, p] : kButtons)
        if (name == n) action = nprompt::ButtonAction(p);
    if (!action) action = nprompt::ActionOf(tok[0]);   // (1.3.4, R) an action itself: INPUT_<NAME> or its hash in hex (the phone's Back)
    std::string text;
    for (std::size_t i = 1; i < tok.size(); ++i) text += (i > 1 ? " " : "") + tok[i];
    const bool ok = action != 0 && nprompt::g_line.Show({{text, action, 0}});
    if (ok) nprompt::g_lineAt = GetTickCount();
    Log("nline: %s", ok ? "game" : "own");
}

// nprompt add <action>[+<action2>] <words> | clear | state     (tests: an action is INPUT_<NAME> or its hash in hex)
void NPromptCommand(const std::string& arg) {
    const std::vector<std::string> tok = Words(arg);
    const std::string sub = tok.empty() ? "" : Lower(tok[0]);
    if (sub == "add" && tok.size() >= 3) {
        std::string a = tok[1], b;
        if (const std::size_t plus = a.find('+'); plus != std::string::npos) b = a.substr(plus + 1), a = a.substr(0, plus);
        std::string text;
        for (std::size_t i = 2; i < tok.size(); ++i) text += (i > 2 ? " " : "") + tok[i];
        const std::uint32_t act = nprompt::ActionOf(a), act2 = b.empty() ? 0 : nprompt::ActionOf(b);
        const int h = nprompt::Make(text, act, act2);
        if (h) nprompt::g_test.push_back(h);
        Log("nprompt add: \"%s\" on %s (%08X%s%s): %s", text.c_str(), tok[1].c_str(), act, act2 ? " + " : "",
            act2 ? std::to_string(act2).c_str() : "", h ? ("handle " + std::to_string(h)).c_str() : nprompt::g_why);
    } else if (sub == "clear") {
        for (int h : nprompt::g_test) nprompt::Delete(h);
        Log("nprompt clear: %d prompt(s)", static_cast<int>(nprompt::g_test.size()));
        nprompt::g_test.clear();
    } else if (sub == "state") {
        std::string s;
        for (int h : nprompt::g_test) s += " " + std::to_string(h) + (nprompt::Valid(h) ? ":valid" : ":gone");
        Log("nprompt state: %s;%s", nprompt::Ready() ? "ready" : nprompt::g_why, s.empty() ? " none" : s.c_str());
    } else if (sub == "on" || sub == "off") {
        nprompt::g_on = sub == "on";
        if (!nprompt::g_on) nprompt::g_scene.Clear(), nprompt::g_line.Clear();
        Log("nprompt: %s", nprompt::g_on ? "on (the game's own prompts)" : "off (the mod's rows)");
    } else {
        Log("nprompt add <INPUT_NAME|hash>[+<second>] <words> | clear | state | on | off");
    }
}
