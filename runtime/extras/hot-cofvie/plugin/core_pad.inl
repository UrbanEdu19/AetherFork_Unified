// Part of hotcofvie_core.cpp: the mod's buttons as the runner's keys and the game's own pad controls.
//
// The owner, 2026-12-13: "using the in game key presses (and icons) are best bet", so that the runner's keybinds
// (vodka / Larp: the keyboard is a stand-in gamepad, bindings.ini) and a real pad drive the mod as they drive the
// game. Measured that day with `ctlwatch` / `padlog` and real key presses:
//   * each pad button reaches the game as a FRONTEND_* control (A FRONTEND_RDOWN, B _RRIGHT, X _RLEFT, Y _RUP, LB / RB,
//     LS / RS, View _SELECT, the d-pad _NAV_*, RT / LT); the game's INPUT_SCRIPT_* controls never fire (a pad could not
//     play a scene: its beat read SCRIPT_RT);
//   * but which button a KEY becomes depends on where the player is: vodka routes keys to the game's current layout
//     (in a scene Shift was A and Backspace B; on foot with the menu open Shift was LS and Backspace X), and on foot
//     the pad buttons are the game's (the d-pad's up is the phone, LB held the weapon wheel, Menu the pause menu).
// So: KEYS are read as keys, the ones the runner's bindings.ini gives each pad button (Shift / Enter for A, ...;
// rebinding there carries over), plus the mod's own; a real PAD is read as the game's FRONTEND_* controls, which are
// left alone while a key is down or just was (vodka's echo of that key). The prompts name the keys, or the pad's
// buttons once a pad was used.

enum class Pad : int { A, B, X, Y, LB, RB, LS, RS, View, Menu, Up, Down, Left, Right, RT, LT, Count };
constexpr int kPadCount = static_cast<int>(Pad::Count);
const char* const kPadControl[kPadCount] = {
    "INPUT_FRONTEND_RDOWN", "INPUT_FRONTEND_RRIGHT", "INPUT_FRONTEND_RLEFT",    "INPUT_FRONTEND_RUP",
    "INPUT_FRONTEND_LB",    "INPUT_FRONTEND_RB",     "INPUT_FRONTEND_LS",       "INPUT_FRONTEND_RS",
    "INPUT_FRONTEND_SELECT", "INPUT_FRONTEND_PAUSE", "INPUT_FRONTEND_NAV_UP",   "INPUT_FRONTEND_NAV_DOWN",
    "INPUT_FRONTEND_NAV_LEFT", "INPUT_FRONTEND_NAV_RIGHT", "INPUT_FRONTEND_RT", "INPUT_FRONTEND_LT"};
const char* const kPadName[kPadCount] = {"A", "B", "X", "Y", "LB", "RB", "LS", "RS", "VIEW", "MENU",
                                         "UP", "DOWN", "LEFT", "RIGHT", "RT", "LT"};
// vodka / Larp bindings.ini's name of each button, and its keys when there is no such file (vodka's defaults)
const char* const kPadBinding[kPadCount] = {"A", "B", "X", "Y", "LB", "RB", "LS", "RS", "View", "Menu",
                                            "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "RT", "LT"};
const char* const kPadDefaultKeys[kPadCount] = {"Shift, Enter", "R, Backspace", "Space, X", "F", "Tab", "Q", "Ctrl", "C", "V",
                                                "Esc", "Up", "Down", "Left", "E, Right", "Mouse1", "Mouse2"};
const char* const kMoveBinding[4] = {"MoveUp", "MoveDown", "MoveLeft", "MoveRight"};
const char* const kMoveDefault[4] = {"W", "S", "A", "D"};
constexpr DWORD kPadEchoMs = 150;      // a pad control this soon after a key is that key's echo through vodka
constexpr DWORD kPadRepeatWait = 380;  // a held arrow repeats after this, every kPadRepeatMs
constexpr DWORD kPadRepeatMs = 110;

// ---------------------------------------------------------------- LarpCity's controls.ini (1.3.1)
// LarpCity has no bindings.ini: its keys are its controls.ini's, by name (sprint = SPACE, ...), each name sending a
// pad button. The tables below are copied from LarpCity's source, crates/larp-hle/src/modules/gameinput/mouse.rs
// (parse_vk's key names, build_bindings' buttons and built-in defaults, CONTROLS' names, CLASSIC_PRESET), upstream
// v1.3.0, read 2026-12-15. A core selftest pins them: a change here must be deliberate.

// parse_vk: a key's name in controls.ini (case ignored) -> its virtual key; the mouse buttons 1..5 are 01 02 04 05 06;
// 0: not a key LarpCity knows
// parse_vk's names (single letters and digits, and 0xNN, besides)
const std::pair<const char*, std::uint32_t> kLarpKeyNames[] = {
    {"MOUSE1", 0x01}, {"LMB", 0x01}, {"LEFTMOUSE", 0x01}, {"MOUSE2", 0x02}, {"RMB", 0x02}, {"RIGHTMOUSE", 0x02},
    {"MOUSE3", 0x04}, {"MMB", 0x04}, {"MOUSE4", 0x05}, {"XBUTTON1", 0x05}, {"MOUSE5", 0x06}, {"XBUTTON2", 0x06},
    {"SPACE", 0x20}, {"SPACEBAR", 0x20}, {"SHIFT", 0x10}, {"LSHIFT", 0xA0}, {"LEFT_SHIFT", 0xA0}, {"LEFTSHIFT", 0xA0},
    {"RSHIFT", 0xA1}, {"RIGHT_SHIFT", 0xA1}, {"RIGHTSHIFT", 0xA1}, {"CTRL", 0x11}, {"CONTROL", 0x11}, {"LCTRL", 0xA2},
    {"LCONTROL", 0xA2}, {"LEFT_CTRL", 0xA2}, {"LEFTCTRL", 0xA2}, {"RCTRL", 0xA3}, {"RCONTROL", 0xA3}, {"RIGHT_CTRL", 0xA3},
    {"RIGHTCTRL", 0xA3}, {"ALT", 0x12}, {"MENU", 0x12}, {"LALT", 0xA4}, {"LMENU", 0xA4}, {"LEFT_ALT", 0xA4},
    {"LEFTALT", 0xA4}, {"RALT", 0xA5}, {"RMENU", 0xA5}, {"RIGHT_ALT", 0xA5}, {"RIGHTALT", 0xA5}, {"TAB", 0x09},
    {"ENTER", 0x0D}, {"RETURN", 0x0D}, {"ESC", 0x1B}, {"ESCAPE", 0x1B}, {"BACKSPACE", 0x08}, {"BACK", 0x08},
    {"UP", 0x26}, {"ARROW_UP", 0x26}, {"DOWN", 0x28}, {"ARROW_DOWN", 0x28}, {"LEFT", 0x25}, {"ARROW_LEFT", 0x25},
    {"RIGHT", 0x27}, {"ARROW_RIGHT", 0x27}, {"CAPSLOCK", 0x14}, {"CAPS", 0x14}, {"INSERT", 0x2D}, {"INS", 0x2D},
    {"DELETE", 0x2E}, {"DEL", 0x2E}, {"HOME", 0x24}, {"END", 0x23}, {"PAGEUP", 0x21}, {"PGUP", 0x21},
    {"PAGEDOWN", 0x22}, {"PGDN", 0x22}, {"F1", 0x70}, {"F2", 0x71}, {"F3", 0x72}, {"F4", 0x73}, {"F5", 0x74},
    {"F6", 0x75}, {"F7", 0x76}, {"F8", 0x77}, {"F9", 0x78}, {"F10", 0x79}, {"F11", 0x7A}, {"F12", 0x7B},
    {"NUM0", 0x60}, {"NUMPAD0", 0x60}, {"NUM1", 0x61}, {"NUMPAD1", 0x61}, {"NUM2", 0x62}, {"NUMPAD2", 0x62},
    {"NUM3", 0x63}, {"NUMPAD3", 0x63}, {"NUM4", 0x64}, {"NUMPAD4", 0x64}, {"NUM5", 0x65}, {"NUMPAD5", 0x65},
    {"NUM6", 0x66}, {"NUMPAD6", 0x66}, {"NUM7", 0x67}, {"NUMPAD7", 0x67}, {"NUM8", 0x68}, {"NUMPAD8", 0x68},
    {"NUM9", 0x69}, {"NUMPAD9", 0x69}, {"NUMMULTIPLY", 0x6A}, {"NUMPADMULTIPLY", 0x6A}, {"NUM*", 0x6A},
    {"NUMADD", 0x6B}, {"NUMPADADD", 0x6B}, {"NUMPLUS", 0x6B}, {"NUM+", 0x6B}, {"NUMSUBTRACT", 0x6D},
    {"NUMPADSUBTRACT", 0x6D}, {"NUMMINUS", 0x6D}, {"NUM-", 0x6D}, {"NUMDECIMAL", 0x6E}, {"NUMPADDECIMAL", 0x6E},
    {"NUM.", 0x6E}, {"NUMDIVIDE", 0x6F}, {"NUMPADDIVIDE", 0x6F}, {"NUM/", 0x6F}, {"MINUS", 0xBD}, {"-", 0xBD},
    {"EQUALS", 0xBB}, {"PLUS", 0xBB}, {"=", 0xBB}, {"COMMA", 0xBC}, {",", 0xBC}, {"PERIOD", 0xBE}, {"DOT", 0xBE}, {".", 0xBE},
    {"SLASH", 0xBF}, {"/", 0xBF}, {"SEMICOLON", 0xBA}, {";", 0xBA}, {"LBRACKET", 0xDB}, {"[", 0xDB}, {"RBRACKET", 0xDD},
    {"]", 0xDD}, {"BACKSLASH", 0xDC}, {"\\", 0xDC}, {"GRAVE", 0xC0}, {"TILDE", 0xC0}, {"`", 0xC0}, {"QUOTE", 0xDE},
    {"'", 0xDE}};

std::uint32_t LarpVk(std::string n) {
    for (char& ch : n) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    n = Trim(n);
    if (n.size() == 1 && std::isalnum(static_cast<unsigned char>(n[0]))) return static_cast<std::uint8_t>(n[0]);
    if (n.size() > 2 && n.compare(0, 2, "0X") == 0) {
        char* end = nullptr;
        const unsigned long v = std::strtoul(n.c_str() + 2, &end, 16);
        if (end && *end == 0 && v <= 0xFF) return static_cast<std::uint32_t>(v);
    }
    for (const auto& kv : kLarpKeyNames)
        if (n == kv.first) return kv.second;
    return 0;
}

bool LarpMouseVk(std::uint32_t vk) { return vk == 0x01 || vk == 0x02 || vk == 0x04 || vk == 0x05 || vk == 0x06; }

// A key name as bindings.ini writes it -> its virtual key (0: unknown; the mouse buttons are not keys here). (1.3.1)
// LarpCity's names too (NUM8, ARROW_UP, LSHIFT ...: LarpVk).
std::uint32_t PadVk(std::string n) {
    for (char& ch : n) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (n.size() == 1 && n[0] >= 'a' && n[0] <= 'z') return static_cast<std::uint32_t>(n[0] - 'a' + 'A');
    if (n.size() == 1 && n[0] >= '0' && n[0] <= '9') return static_cast<std::uint32_t>(n[0]);
    if (n.size() >= 2 && n[0] == 'f' && std::isdigit(static_cast<unsigned char>(n[1]))) {
        int k = std::atoi(n.c_str() + 1);
        if (k >= 1 && k <= 12) return 0x70 + static_cast<std::uint32_t>(k - 1);
    }
    static const std::pair<const char*, std::uint32_t> kNames[] = {
        {"shift", 0x10}, {"ctrl", 0x11}, {"control", 0x11}, {"alt", 0x12}, {"enter", 0x0D}, {"return", 0x0D}, {"space", 0x20},
        {"backspace", 0x08}, {"back", 0x08}, {"tab", 0x09}, {"esc", 0x1B}, {"escape", 0x1B}, {"capslock", 0x14},
        {"up", 0x26}, {"down", 0x28}, {"left", 0x25}, {"right", 0x27}, {"home", 0x24}, {"end", 0x23}, {"insert", 0x2D},
        {"delete", 0x2E}, {"pageup", 0x21}, {"pagedown", 0x22}};
    for (const auto& kv : kNames)
        if (n == kv.first) return kv.second;
    const std::uint32_t larp = LarpVk(n);
    return LarpMouseVk(larp) ? 0 : larp;
}

struct PadKeys {
    bool read = false;
    std::vector<std::string> names[kPadCount];   // as written, upper case (labels)
    std::vector<std::uint32_t> vks[kPadCount];   // the keys among them
    std::vector<std::uint32_t> move;             // MoveUp / Down / Left / Right (W S A D)
    bool fromFile = false;
    bool larp = false;          // (1.3.1) LarpCity's controls.ini (or its Classic PC layout with no file) was read
    bool larpTrusted = false;   // and it resolved with no unknown name, nor an unknown key in a binding the scene uses
};
PadKeys g_padKeys;

// build_bindings' buttons: each group's first name the file has wins (its keys; none / unbound: no key; a value with
// no key LarpCity knows: the next name, else the group's default), else the built-in default (the Modern PC layout).
// `single`: one key at most (single_key: the triggers). Then the keys 1 2 3 4 for the d-pad, always.
struct LarpGroup {
    int button;
    const char* names;
    const char* def;
    bool single;
};
const LarpGroup kLarpGroups[] = {
    {static_cast<int>(Pad::Menu), "menu,start", "ESC", false},   {static_cast<int>(Pad::Menu), "pause", "P", false},
    {static_cast<int>(Pad::View), "view,back,select", "V", false}, {static_cast<int>(Pad::Menu), "map", "M", false},
    {static_cast<int>(Pad::A), "a,sprint", "SHIFT", false},      {static_cast<int>(Pad::A), "confirm", "ENTER", false},
    {static_cast<int>(Pad::X), "x,jump", "SPACE", false},        {static_cast<int>(Pad::B), "b,reload", "R", false},
    {static_cast<int>(Pad::B), "cancel", "BACKSPACE", false},    {static_cast<int>(Pad::Y), "y,enter_vehicle", "F", false},
    {static_cast<int>(Pad::Right), "interact", "E", false},      {static_cast<int>(Pad::LB), "lb,weapon_wheel", "TAB", false},
    {static_cast<int>(Pad::RB), "rb,cover", "Q", false},         {static_cast<int>(Pad::LS), "ls,crouch", "CTRL", false},
    {static_cast<int>(Pad::RS), "rs,look_behind", "C", false},   {static_cast<int>(Pad::Up), "dpadup,dpad_up", "UP", false},
    {static_cast<int>(Pad::Down), "dpaddown,dpad_down", "DOWN", false},
    {static_cast<int>(Pad::Left), "dpadleft,dpad_left", "LEFT", false},
    {static_cast<int>(Pad::Right), "dpadright,dpad_right", "RIGHT", false},
    {static_cast<int>(Pad::X), "melee", "", false},   // more keys for X, none by default
    {static_cast<int>(Pad::LT), "lt,aim_key", "Z", true}, {static_cast<int>(Pad::RT), "rt,shoot_key", "X", true},
};
// CLASSIC_PRESET: the Classic PC layout, LarpCity's default (a controls.ini with no binding in it, or none)
const std::pair<const char*, const char*> kLarpClassic[] = {
    {"move_up", "W"}, {"move_down", "S"}, {"move_left", "A"}, {"move_right", "D"}, {"walk", "G"}, {"sprint", "SPACE"},
    {"jump", "B"}, {"crouch", "SHIFT"}, {"reload", "CTRL"}, {"enter_vehicle", "F, E"}, {"interact", "none"},
    {"weapon_wheel", "TAB"}, {"cover", "Q, MOUSE3"}, {"look_behind", "C"}, {"focus", "CAPSLOCK"}, {"confirm", "ENTER"},
    {"cancel", "BACKSPACE"}, {"view", "V, M"}, {"menu", "ESC"}, {"pause", "P"}, {"map", "none"}, {"dpad_up", "UP, T"},
    {"dpad_down", "DOWN"}, {"dpad_left", "LEFT"}, {"dpad_right", "RIGHT"}, {"aim_key", "Z"}, {"shoot_key", "X"},
    {"handbrake", "SPACE"}, {"right_stick_mouse", "ALT"}, {"horn", "G"}, {"radio_wheel", "Q"}, {"headlights", "H"},
    {"left_stick_drag", "MOUSE4"}, {"right_stick_drag", "R, MOUSE5"}, {"flight_throttle_up", "W, NUMADD"},
    {"flight_throttle_down", "S, NUMSUBTRACT"}, {"flight_yaw_left", "A, NUM7"}, {"flight_yaw_right", "D, NUM9"},
    {"flight_pitch_down", "NUM8, I"}, {"flight_pitch_up", "NUM5, K"}, {"flight_roll_left", "NUM4, J"},
    {"flight_roll_right", "NUM6, L"}, {"flight_fire", "SPACE, NUM0"}, {"flight_gear", "G"}};
// binding_key_names (CONTROLS' names and aliases, and melee, confirm, cancel, pause, map): a file naming none of them
// takes its profile's layout
const char* const kLarpBindingNames[] = {
    "move_up", "moveup", "move_down", "movedown", "move_left", "moveleft", "move_right", "moveright", "sprint", "a",
    "jump", "x", "reload", "b", "enter_vehicle", "y", "interact", "weapon_wheel", "lb", "cover", "rb", "crouch", "ls",
    "look_behind", "rs", "focus", "menu", "start", "view", "back", "select", "dpad_up", "dpadup", "dpad_down",
    "dpaddown", "dpad_left", "dpadleft", "dpad_right", "dpadright", "shoot_key", "rt", "aim_key", "lt", "handbrake",
    "right_stick_mouse", "rightstickmouse", "walk", "horn", "radio_wheel", "headlights", "left_stick_drag",
    "right_stick_drag", "flight_throttle_up", "flightthrottleup", "flight_throttle_down", "flightthrottledown",
    "flight_yaw_left", "flightyawleft", "flight_yaw_right", "flightyawright", "flight_pitch_down", "flightpitchdown",
    "flight_pitch_up", "flightpitchup", "flight_roll_left", "flightrollleft", "flight_roll_right", "flightrollright",
    "flight_fire", "flightfire", "flight_gear", "flightgear", "melee", "confirm", "cancel", "pause", "map"};
// The other names a controls.ini may hold (its options; the racing wheel's, of the owner's Larp build): known, no
// pad button. Any other name is unknown: the keys are then not trusted (it might be a newer binding of a button).
const char* const kLarpOptionNames[] = {
    "profile", "enabled", "sensitivity", "mouse_sensitivity", "ads_sensitivity", "invert_y", "wheel_invert",
    "vehicle_auto_center", "keyboard_driving", "flight_mouse", "stick_drag_range", "walk_scale", "lmb_melee",
    "smooth_steering", "soft_trigger", "racing_wheel", "racing_wheel_brake", "racing_wheel_clutch", "racing_wheel_dpad",
    "racing_wheel_keys", "racing_wheel_range"};

// The buttons a scene reads (core_hotcoffee.inl): an unknown key in their bindings leaves the keys untrusted
bool LarpSceneButton(int b) {
    return b == static_cast<int>(Pad::A) || b == static_cast<int>(Pad::B) || b == static_cast<int>(Pad::X) ||
           b == static_cast<int>(Pad::Y) || b == static_cast<int>(Pad::Up) || b == static_cast<int>(Pad::Down) ||
           b == static_cast<int>(Pad::Left) || b == static_cast<int>(Pad::LT) || b == static_cast<int>(Pad::RT);
}

void PadSplit(const std::string& v, std::vector<std::string>& out);   // below

struct LarpResolved {
    PadKeys keys;
    std::string layout;                            // "Classic PC (no controls.ini)", "custom", ...
    std::vector<std::string> unknownNames, unknownKeys;   // the keys as "<KEY> (<button>)"
    bool trusted = false;
};

// controls.ini's lines as LarpCity's parse_ini_text reads them: ; or # starts a comment anywhere, [sections] skipped,
// the name trimmed and lower case, the value trimmed; an empty name or value is left out
std::map<std::string, std::string> LarpParse(const std::string& text) {
    std::map<std::string, std::string> out;
    std::size_t at = 0;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) at = 3;
    while (at < text.size()) {
        std::size_t eol = text.find('\n', at);
        std::string line = text.substr(at, eol == std::string::npos ? std::string::npos : eol - at);
        at = eol == std::string::npos ? text.size() : eol + 1;
        const std::size_t cut = line.find_first_of(";#");
        if (cut != std::string::npos) line.resize(cut);
        line = Trim(line);
        if (line.empty() || line[0] == '[') continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = Lower(Trim(line.substr(0, eq))), v = Trim(line.substr(eq + 1));
        if (!k.empty() && !v.empty()) out[k] = v;
    }
    return out;
}

// LarpCity's resolution of controls.ini into pad buttons (`file`: its entries; nullptr: there is none). The profile
// as load_profile settles it for the pad buttons: a file with no binding in it takes the Classic PC layout (Modern PC's
// built-in defaults with profile = modern); any other is its own bindings over the built-in defaults.
LarpResolved LarpResolve(const std::map<std::string, std::string>* file) {
    LarpResolved r;
    std::set<std::string> bindings(std::begin(kLarpBindingNames), std::end(kLarpBindingNames));
    std::set<std::string> options(std::begin(kLarpOptionNames), std::end(kLarpOptionNames));
    std::map<std::string, std::string> custom;
    bool any = false;
    std::string profile;
    if (file) {
        for (const auto& [k, v] : *file) {
            if (bindings.count(k)) any = true;
            else if (!options.count(k)) r.unknownNames.push_back(k);
        }
        auto it = file->find("profile");
        if (it != file->end()) profile = Lower(Trim(it->second));
    }
    if (!any && (profile == "modern" || profile == "default")) {
        r.layout = "Modern PC (profile = modern, no bindings)";
    } else if (!any) {
        for (const auto& [k, v] : kLarpClassic) custom[k] = v;
        r.layout = file ? "Classic PC (a controls.ini with no bindings)" : "Classic PC (no controls.ini)";
    } else {
        custom = *file;
        r.layout = profile.empty() ? "its own bindings" : "its own bindings (profile = " + profile + ")";
    }
    auto add = [&](int b, const std::string& token, std::uint32_t vk) {
        static const char* const kMouse[] = {"", "MOUSE1", "MOUSE2", "", "MOUSE3", "MOUSE4", "MOUSE5"};
        std::string label = token;
        for (char& ch : label) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if (LarpMouseVk(vk)) label = kMouse[vk];
        r.keys.names[b].push_back(label);
        if (!LarpMouseVk(vk)) r.keys.vks[b].push_back(vk);
    };
    // the mouse's buttons are the triggers (LarpCity reads them beside the keys): first, as vodka's defaults have them
    add(static_cast<int>(Pad::RT), "MOUSE1", 0x01);
    add(static_cast<int>(Pad::LT), "MOUSE2", 0x02);
    for (const LarpGroup& g : kLarpGroups) {
        std::vector<std::string> names;
        PadSplit(g.names, names);
        std::vector<std::pair<std::string, std::uint32_t>> keys;
        bool decided = false;
        for (const std::string& n : names) {
            auto it = custom.find(n);
            if (it == custom.end()) continue;
            const std::string v = Trim(it->second);
            if (Lower(v) == "none" || Lower(v) == "unbound") {
                decided = true;
                break;
            }
            std::vector<std::string> tokens;
            std::size_t at = 0;
            while (at <= v.size()) {
                const std::size_t c = v.find(',', at);
                const std::string t = Trim(v.substr(at, c == std::string::npos ? std::string::npos : c - at));
                if (!t.empty()) tokens.push_back(t);
                if (c == std::string::npos) break;
                at = c + 1;
            }
            for (const std::string& t : tokens) {
                if (const std::uint32_t vk = LarpVk(t)) {
                    keys.push_back({t, vk});
                } else {
                    std::string up = t;
                    for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                    r.unknownKeys.push_back(up + " (" + kPadName[g.button] + ", " + n + ")");
                }
            }
            if (!keys.empty()) {
                decided = true;
                break;
            }
        }
        if (!decided && keys.empty() && *g.def) keys.push_back({g.def, LarpVk(g.def)});
        if (g.single && keys.size() > 1) keys.resize(1);
        for (const auto& [t, vk] : keys) add(g.button, t, vk);
    }
    for (int i = 0; i < 4; ++i) add(static_cast<int>(Pad::Up) + i, std::string(1, static_cast<char>('1' + i)), '1' + i);
    // the moving keys (key_list: the first name found, else W S A D)
    const char* const kMove[4][3] = {{"moveup", "move_up", "W"}, {"movedown", "move_down", "S"},
                                     {"moveleft", "move_left", "A"}, {"moveright", "move_right", "D"}};
    for (const auto& m : kMove) {
        std::vector<std::string> keys;
        auto it = custom.find(m[0]);
        if (it == custom.end()) it = custom.find(m[1]);
        PadSplit(it != custom.end() ? it->second : m[2], keys);
        for (const std::string& k : keys)
            if (const std::uint32_t vk = LarpVk(k); vk && !LarpMouseVk(vk)) r.keys.move.push_back(vk);
    }
    if (r.keys.move.empty()) r.keys.move = {'W', 'A', 'S', 'D'};
    bool sceneUnknown = false;
    for (const std::string& u : r.unknownKeys)
        for (int b = 0; b < kPadCount; ++b)
            if (LarpSceneButton(b) && u.find(std::string("(") + kPadName[b] + ",") != std::string::npos) sceneUnknown = true;
    r.trusted = r.unknownNames.empty() && !sceneUnknown;
    r.keys.read = true;
    r.keys.larp = true;
    r.keys.larpTrusted = r.trusted;
    return r;
}

// LARP_CONTROLS (LarpCity's environment, seen by the plugin inside larp.exe): "native" (keys go to the game's own
// actions: the owner's truekeys build) or "pad" (the keyboard is no pad): its controls.ini says nothing of pad buttons
const char* LarpModeRefuses(const std::string& mode) {
    const std::string m = Lower(Trim(mode));
    if (m == "native") return "LARP_CONTROLS=native: keys go to the game's own actions, not to pad buttons";
    if (m == "pad") return "LARP_CONTROLS=pad: the keyboard is not a pad there";
    return nullptr;
}

std::string LarpEnv(const char* name) {
    char b[1024] = {};
    const DWORD n = GetEnvironmentVariableA(name, b, sizeof b);
    return n > 0 && n < sizeof b ? std::string(b, n) : std::string();
}

bool PadRunnerIsLarp() {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string p = Lower(path);
    const std::size_t slash = p.find_last_of("\\/");
    return p.substr(slash == std::string::npos ? 0 : slash + 1) == "larp.exe";
}

// controls.ini where LarpCity looks, in its order: LARP_CONTROLS_INI, the Larp folder (larp.exe's folder's parent),
// its data\7952987A\, larp.exe's folder, the working folder, the folder of the game's settings.ini (LARP_DATA_DIR's
// 7952987A\, when it is set); the first that can be read (an empty file counts: "no custom keys"). "": none.
std::string LarpControlsPath(std::string& text) {
    std::vector<std::string> places;
    if (std::string e = Trim(LarpEnv("LARP_CONTROLS_INI")); !e.empty()) places.push_back(e);
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string bin = exe;
    bin = bin.substr(0, bin.find_last_of("\\/") == std::string::npos ? 0 : bin.find_last_of("\\/"));
    const std::size_t up = bin.find_last_of("\\/");
    if (up != std::string::npos) {
        const std::string root = bin.substr(0, up);
        places.push_back(root + "\\controls.ini");
        places.push_back(root + "\\data\\7952987A\\controls.ini");
    }
    places.push_back(bin + "\\controls.ini");
    char cwd[MAX_PATH] = {};
    if (GetCurrentDirectoryA(MAX_PATH, cwd)) places.push_back(std::string(cwd) + "\\controls.ini");
    if (std::string d = Trim(LarpEnv("LARP_DATA_DIR")); !d.empty()) places.push_back(d + "\\7952987A\\controls.ini");
    std::set<std::string> seen;
    for (const std::string& p : places) {
        std::string key = Lower(p);
        for (char& ch : key) if (ch == '/') ch = '\\';
        if (!seen.insert(key).second) continue;
        if (std::FILE* f = std::fopen(p.c_str(), "rb")) {
            char buf[4096];
            std::size_t n;
            text.clear();
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
            std::fclose(f);
            return p;
        }
    }
    return "";
}

void PadSplit(const std::string& v, std::vector<std::string>& out) {
    std::size_t at = 0;
    while (at <= v.size()) {
        std::size_t c = v.find(',', at);
        std::string k = Trim(v.substr(at, c == std::string::npos ? std::string::npos : c - at));
        if (!k.empty() && Lower(k) != "none") out.push_back(k);
        if (c == std::string::npos) break;
        at = c + 1;
    }
}

std::string g_padKeysPath;      // the bindings.ini read (empty: vodka's defaults)
FILETIME g_padKeysTime{};

FILETIME PadFileTime(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (path.empty() || !GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d)) return FILETIME{};
    return d.ftLastWriteTime;
}

// (Order 26) bindings.ini read again when it changed (the runner's file, saved while playing): asked by `tipkey`
void PadKeysRefresh() {
    if (!g_padKeys.read) return;
    if (g_padKeysPath.empty()) {   // (review 2026-12-15) LarpCity read with no controls.ini: one made since is read now
        std::string text;
        if (!g_padKeys.fromFile && PadRunnerIsLarp() && !LarpModeRefuses(LarpEnv("LARP_CONTROLS")) && !LarpControlsPath(text).empty()) {
            g_padKeys = PadKeys{};
            Log("pad: LarpCity's controls.ini is there now: read");
        }
        return;
    }
    const FILETIME t = PadFileTime(g_padKeysPath);
    if (CompareFileTime(&t, &g_padKeysTime) == 0) return;
    g_padKeys = PadKeys{};
    Log("pad: %s changed: read again", g_padKeysPath.c_str());
}

// (1.3.1) On LarpCity (larp.exe, no bindings.ini): its controls.ini as LarpCity resolves it, so the mod reads the keys
// LarpCity gives each pad button and, when that resolved with nothing unknown, the game's own prompts (which show
// LarpCity's keys) are used on its keyboard too (PadKeysTrusted). Not with LARP_CONTROLS=native or =pad.
void PadKeysReadLarp() {
    if (const char* why = LarpModeRefuses(LarpEnv("LARP_CONTROLS"))) {
        Log("pad: LarpCity: %s: its controls.ini is not read (the mod's own rows on its keyboard)", why);
        return;
    }
    std::string text;
    const std::string path = LarpControlsPath(text);
    std::map<std::string, std::string> file;
    if (!path.empty()) file = LarpParse(text);
    LarpResolved r = LarpResolve(path.empty() ? nullptr : &file);
    g_padKeys = r.keys;
    g_padKeysPath = path, g_padKeysTime = PadFileTime(path);
    Log("pad: LarpCity's keys from %s: %s, %zu name(s)%s", path.empty() ? "no controls.ini" : path.c_str(), r.layout.c_str(),
        file.size(), r.trusted ? "" : ": NOT trusted (the mod's own rows on its keyboard)");
    if (!r.unknownNames.empty() || !r.unknownKeys.empty()) {
        std::string names, keys;
        for (const std::string& n : r.unknownNames) names += (names.empty() ? "" : ", ") + n;
        for (const std::string& k : r.unknownKeys) keys += (keys.empty() ? "" : ", ") + k;
        Log("pad: LarpCity's controls.ini: unknown name(s): %s; unknown key(s): %s", names.empty() ? "none" : names.c_str(),
            keys.empty() ? "none" : keys.c_str());
    }
}

void PadKeysApply(const std::map<std::string, std::string>& file);

void PadKeysRead() {
    if (g_padKeys.read) return;
    g_padKeys.read = true;
    std::map<std::string, std::string> file;
    std::string dir = g_dir;   // <runner>\plugins\hotcofvie\ (VISE): bindings.ini is beside the runner, two up
    for (int up = 0; up < 3 && !dir.empty(); ++up) {
        std::string path = dir + "bindings.ini";
        if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
            g_padKeysPath = path, g_padKeysTime = PadFileTime(path);
            char line[256];
            while (std::fgets(line, sizeof line, f)) {
                std::string l = Trim(line);
                if (l.empty() || l[0] == '#' || l[0] == ';') continue;
                std::size_t eq = l.find('=');
                if (eq != std::string::npos) file[Trim(l.substr(0, eq))] = Trim(l.substr(eq + 1));
            }
            std::fclose(f);
            g_padKeys.fromFile = true;
            Log("pad: the runner's keys from %s (%zu lines)", path.c_str(), file.size());
            break;
        }
        if (dir.size() > 1 && (dir.back() == '\\' || dir.back() == '/')) dir.pop_back();
        std::size_t cut = dir.find_last_of("\\/");
        dir = cut == std::string::npos ? "" : dir.substr(0, cut + 1);
    }
    PadKeysApply(file);
    if (!g_padKeys.fromFile && PadRunnerIsLarp()) PadKeysReadLarp();
}

// The keys from a bindings.ini's lines (`file`; an empty one: vodka's defaults) into g_padKeys. No file is read (the
// selftest uses it: the same on every machine).
void PadKeysApply(const std::map<std::string, std::string>& file) {
    for (int i = 0; i < kPadCount; ++i) {
        auto it = file.find(kPadBinding[i]);
        std::vector<std::string> keys;
        PadSplit(it != file.end() ? it->second : kPadDefaultKeys[i], keys);
        for (const std::string& k : keys) {
            std::string up = k;
            for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            g_padKeys.names[i].push_back(up);
            if (std::uint32_t vk = PadVk(k)) g_padKeys.vks[i].push_back(vk);
        }
    }
    for (int m = 0; m < 4; ++m) {
        auto it = file.find(kMoveBinding[m]);
        std::vector<std::string> keys;
        PadSplit(it != file.end() ? it->second : kMoveDefault[m], keys);
        for (const std::string& k : keys)
            if (std::uint32_t vk = PadVk(k)) g_padKeys.move.push_back(vk);
    }
    if (g_padKeys.move.empty()) g_padKeys.move = {'W', 'A', 'S', 'D'};
}

// Is the key one the runner binds to button p?
bool PadIsKey(Pad p, std::uint32_t vk) {
    PadKeysRead();
    const auto& v = g_padKeys.vks[static_cast<int>(p)];
    return std::find(v.begin(), v.end(), vk) != v.end();
}

// (Order 26) keys.ini's tip_key as a pad button (core_menu.inl LoadMenuKey): one of the buttons by bindings.ini's names
// (the triggers are the game's aim and attack: not offered)
bool TipButtonNamed(const std::string& v) {
    for (int i = 0; i < kPadCount; ++i) {
        if (i == static_cast<int>(Pad::RT) || i == static_cast<int>(Pad::LT)) continue;
        if (Lower(v) == Lower(kPadBinding[i])) {
            g_tipButton = i, g_tipButtonName = kPadBinding[i], g_tipKey = 0, g_tipKeyName.clear();
            return true;
        }
    }
    return false;
}

// `tipkey`'s answer (the scripts' prompt lines, hotcofvie_prompt.luau): "tipkey: button <name> key <label> <vk>" (the
// first key the runner's bindings.ini gives that button that is a key, "none 0" when it gives only a mouse button or
// nothing; bindings.ini read again when it changed), or "tipkey: key <name> <vk>" for an old key.
std::string TipKeyLine() {
    char b[160];
    if (g_tipKey) {
        std::snprintf(b, sizeof b, "tipkey: key %s %u", g_tipKeyName.c_str(), g_tipKey);
        return b;
    }
    PadKeysRefresh();
    PadKeysRead();
    const int i = g_tipButton >= 0 ? g_tipButton : static_cast<int>(Pad::Down);
    std::string key = "none";
    std::uint32_t vk = 0;
    for (const std::string& n : g_padKeys.names[i])
        if (const std::uint32_t v = PadVk(n)) {
            key = n, vk = v;
            break;
        }
    std::snprintf(b, sizeof b, "tipkey: button %s key %s %u", kPadBinding[i], key.c_str(), vk);
    return b;
}

// The keys held (the window's key messages: VISE register_key) and the last key event.
bool g_rawDown[256] = {};
DWORD g_rawLastAt = 0;
bool g_padUsedLast = false;   // the last press was a pad's (the prompts then name its buttons)

// Every key event (core_frame.inl, before anything handles it): true when it is a fresh press (not the window's
// repeat of a key already down).
bool g_padLog = false;   // `padlog 0|1` (tests)
bool g_padKeysAsPad = false;   // `padkeys 0|1` (tests): vodka's echoes of keys count as a pad's presses

bool PadRawKey(std::uint32_t vk, int down) {
    g_rawLastAt = GetTickCount();
    if (g_padLog) Log("pad: key %02X %s", vk, down ? "down" : "up");
    if (vk >= 256) return down != 0;
    const bool fresh = down && !g_rawDown[vk];
    g_rawDown[vk] = down != 0;
    if (fresh) g_padUsedLast = false;
    return fresh;
}

// A key is down, or just was: vodka's stand-in pad is then the keyboard's echo, not a pad. vodka reads the keys' live
// state (GetAsyncKeyState), so its echo can reach the game before the key's message reaches us (Shift: 32 ms,
// 2026-12-13): the live state is read here too (keys only: the mouse buttons are the triggers, not an echo to drop).
// (1.3.1, a player's report: "after alt-tabbing outside of the game, controller support stopped working") A key's
// key-up goes to the window that has the focus: Alt's, after an alt-tab, never reached the game, so the key stayed
// "down" here and every pad press was taken for the keyboard's echo. A key marked down counts only while it really
// is down (GetAsyncKeyState) and the game is in front; else it is let go (`padlog 1` says which and why). Only the
// keys marked down are asked, and the window only when one is.
bool PadGameInFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

bool PadKeyboardActive() {
    if (GetTickCount() - g_rawLastAt < kPadEchoMs) return true;
    bool held = false, asked = false, front = true;
    for (int vk = 0; vk < 256; ++vk) {
        if (!g_rawDown[vk]) continue;
        if (!asked) asked = true, front = PadGameInFront();
        if (front && (GetAsyncKeyState(vk) & 0x8000)) {
            held = true;
            continue;
        }
        g_rawDown[vk] = false;
        if (g_padLog) Log("pad: key %02X let go (%s)", vk, front ? "no longer down: its key-up was missed" : "the game is not in front");
    }
    if (held) return true;
    // (1.3.3, the performance review's 2) the sweep of every key (247 GetAsyncKeyState) at most every 30 ms, its answer
    // kept between: it ran every frame while no key came in
    static DWORD sweptAt = 0;
    static bool sweptAny = false;
    const DWORD now = GetTickCount();
    if (sweptAt && now - sweptAt < 30) return sweptAny;
    sweptAt = now, sweptAny = false;
    for (int vk = 0x08; vk < 0xFF; ++vk)
        if (GetAsyncKeyState(vk) & 0x8000) {
            sweptAny = true;
            break;
        }
    return sweptAny;
}

bool g_rawFresh = false;       // the key event being handled is a fresh press (not the window's repeat)
DWORD g_padKeyMoveSince = 0;   // the moving keys (W A S D, or the runner's) held since (0: none held)

struct PadState {
    bool down[kPadCount] = {};
    bool pressed[kPadCount] = {};   // went down this tick
    bool repeat[kPadCount] = {};    // went down, or held long enough to repeat, this tick
    DWORD downAt[kPadCount] = {};
    DWORD repeatAt[kPadCount] = {};
    std::uint32_t hash[kPadCount] = {};
};
PadState g_pad;
float g_padMove = 0.0f;   // the stick's push (0..1), the last tick it was read

// (2026-12-15) A row that is one of the game's own prompts (core_nprompt.inl) holds its button: the game then gives the
// press to the prompt, and the button's FRONTEND control above no longer fires (the owner's pad: the rows showed, the
// buttons did nothing). The prompt itself says whether it is held.
namespace nprompt {
bool ButtonDown(Pad p);
bool Up();
}

bool HcActive();   // core_hotcoffee.inl
bool CuddleOn();   // core_cuddle.inl
// (1.3.3, the performance review's 3) Something of ours reads the pad now: the menu, a scene, a cuddle, typing, a game
// prompt of ours. Else (idle) only the menu's combo (LB, RB, Menu) and the prompt line's button are read every frame,
// the other buttons in turn every fourth frame (enough to tell a pad was used: its prompts' art), the stick not at all
bool PadBusy() {
    return (g_menu && g_menu->IsOpen()) || g_typing || HcActive() || CuddleOn() || nprompt::Up();
}
void PadRead() {
    PadKeysRead();
    DWORD now = GetTickCount();
    const bool keys = PadKeyboardActive();   // vodka's echo of a key: not a pad's press
    const bool busy = PadBusy();
    static unsigned frame = 0;
    ++frame;
    bool any = false;
    for (int i = 0; i < kPadCount; ++i) {
        const bool always = busy || i == static_cast<int>(Pad::LB) || i == static_cast<int>(Pad::RB) || i == static_cast<int>(Pad::Menu) ||
                            i == (g_tipButton >= 0 ? g_tipButton : static_cast<int>(Pad::Down));
        if (!always && (frame & 3u) != (static_cast<unsigned>(i) & 3u)) {   // idle: not this button's frame
            g_pad.pressed[i] = g_pad.repeat[i] = false;
            continue;
        }
        if (!g_pad.hash[i]) g_pad.hash[i] = static_cast<std::uint32_t>(hcv_engine_hash(kPadControl[i]));
        std::uint64_t r[4] = {};
        bool d = Call("IS_CONTROL_PRESSED", {0, g_pad.hash[i]}, r) && (r[0] & 0xFF);
        const bool control = d;
        if (!d && nprompt::ButtonDown(static_cast<Pad>(i))) d = true;   // held on its prompt
        if (g_padLog && d && !g_pad.down[i]) Log("pad: %s down (%s)", kPadName[i], control ? kPadControl[i] : "its prompt");
        if (keys && !g_padKeysAsPad) d = false;
        // the stick also drives the d-pad's controls (NAV_*): not a press while it is pushed
        const bool nav = i >= static_cast<int>(Pad::Up) && i <= static_cast<int>(Pad::Right);
        if (nav && g_padMove > 0.3f) d = false;
        if (g_padLog && !d && g_pad.down[i]) Log("pad: %s let go (%s)", kPadName[i], kPadControl[i]);
        g_pad.pressed[i] = d && !g_pad.down[i];
        g_pad.repeat[i] = g_pad.pressed[i];
        if (g_pad.pressed[i]) {
            g_pad.downAt[i] = g_pad.repeatAt[i] = now;
            any = true;
        } else if (d && now - g_pad.downAt[i] > kPadRepeatWait && now - g_pad.repeatAt[i] > kPadRepeatMs) {
            g_pad.repeat[i] = true;
            g_pad.repeatAt[i] = now;
        }
        g_pad.down[i] = d;
    }
    if (any) g_padUsedLast = true;
    bool moving = false;
    for (std::uint32_t vk : g_padKeys.move)
        if (vk < 256 && g_rawDown[vk]) moving = true;
    if (!moving) g_padKeyMoveSince = 0;
    else if (!g_padKeyMoveSince) g_padKeyMoveSince = now;
}

// The keys the mod reads for the pad's buttons are the runner's own: its bindings.ini was read, or the runner is vodka
// (whose defaults the mod carries). On LarpCity there is no bindings.ini (its keys are controls.ini's, by action): the
// game would name LarpCity's key on one of its own prompts while the mod listens for vodka's default (the general
// session's read-through, 2026-12-15: Space is sprint there and the camera here). So on the keyboard the game's own
// prompts are used only when this is true; a controller's buttons are the same everywhere.
bool PadKeysTrusted() {
    PadKeysRead();
    if (g_padKeys.fromFile) return true;
    if (g_padKeys.larp) return g_padKeys.larpTrusted;   // (1.3.1) LarpCity's controls.ini, resolved with nothing unknown
    static int vodka = -1;
    if (vodka < 0) {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        std::string p = path;
        for (char& c : p) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const std::size_t slash = p.find_last_of("\\/");
        vodka = p.find("vodka", slash == std::string::npos ? 0 : slash) != std::string::npos ? 1 : 0;
    }
    return vodka == 1;
}

// (1.3.1) One press, one meaning: while the runner's keys are trusted, a key the runner gives a pad button that a
// scene acts on (HcSceneButtonMask: the scene's rows, the one source, and the prompt line's button) is that button's
// only, not also one of the mod's own scene keys (E finish, C camera, Esc stop, the numpad's). Buttons no scene acts
// on (Menu, View, the stick clicks, the d-pad's right) take nothing away: with vodka's default keys E (the d-pad's
// right), C (RS) and Esc (Menu) stay the mod's; with LarpCity's Classic layout E is its Y, so E's finish goes there.
// Said once a key. False: the key is the runner's.
std::uint32_t HcSceneButtonMask();   // core_hotcoffee.inl

bool PadOwnKey(std::uint32_t vk) {
    if (!PadKeysTrusted()) return true;
    const std::uint32_t scene = HcSceneButtonMask();
    for (int i = 0; i < kPadCount; ++i) {
        if (!(scene & (1u << i))) continue;
        const auto& v = g_padKeys.vks[i];
        if (std::find(v.begin(), v.end(), vk) == v.end()) continue;
        static std::set<std::uint32_t> said;
        if (said.insert(vk).second)
            Log("pad: key %02X is the runner's key for %s, which the scene acts on: not read as one of the mod's own scene "
                "keys", vk, kPadName[i]);
        return false;
    }
    return true;
}

bool PadDown(Pad p) { return g_pad.down[static_cast<int>(p)]; }
bool PadPressed(Pad p) { return g_pad.pressed[static_cast<int>(p)]; }
bool PadRepeat(Pad p) { return g_pad.repeat[static_cast<int>(p)]; }

// padlog: each pad button's press logged (the keyboard's echoes are not presses), the keys, and the stick
void PadLogTick() {
    if (!g_padLog) return;
    for (int i = 0; i < kPadCount; ++i)
        if (g_pad.pressed[i]) Log("pad: %s pressed (%s)", kPadName[i], kPadControl[i]);
}

// What the prompts call button p: its first key in the runner's bindings (upper case; the mouse buttons spelled out),
// or the pad's own name once a pad was used (or no key is bound).
std::string PadLabel(Pad p) {
    PadKeysRead();
    const auto& names = g_padKeys.names[static_cast<int>(p)];
    if (g_padUsedLast || names.empty()) return kPadName[static_cast<int>(p)];
    std::string k = names.front();
    if (k == "MOUSE1") return "LEFT MOUSE";
    if (k == "MOUSE2") return "RIGHT MOUSE";
    if (k == "MOUSE3") return "MIDDLE MOUSE";
    return k;
}

// A pad's way to the menu (F5 is the keyboard's): LB and RB held, then Menu (the owner's combo). Not on foot: LB held
// there is the game's weapon wheel, and the game then reports neither LB nor RB (2026-12-13); the owner: players use
// F5 for now. The game's pause controls are off while LB and RB are both held.
bool PadMenuCombo() {
    if (!(PadDown(Pad::LB) && PadDown(Pad::RB))) return false;
    std::uint64_t r[4] = {};
    for (const char* c : {"INPUT_FRONTEND_PAUSE", "INPUT_FRONTEND_PAUSE_ALTERNATE"})
        Call("DISABLE_CONTROL_ACTION", {0, static_cast<std::uint32_t>(hcv_engine_hash(c)), 1}, r);
    return PadPressed(Pad::Menu);
}

// The stick pushed for a while: the scene ends (the owner: "another esc mechanism (moving/etc)"). Read before the
// scene blocks the game's movement for the next frame (BlockGameControls); a tick that reads 0 (blocked) is not
// letting go: 200 ms are.
DWORD g_padMoveSince = 0, g_padMoveLast = 0;
void PadReadMove() {
    std::uint64_t r[4] = {};
    float lr = 0.0f, ud = 0.0f;
    // (1.3.3, the performance review's 3) the stick only while something of ours reads it (a scene's or a cuddle's
    // "you moved", the menu's d-pad), the names hashed once
    static const std::uint32_t kLr = static_cast<std::uint32_t>(hcv_engine_hash("INPUT_MOVE_LR")),
                               kUd = static_cast<std::uint32_t>(hcv_engine_hash("INPUT_MOVE_UD"));
    if (!PadBusy()) {
        g_padMove = 0.0f, g_padMoveSince = 0;
        return;
    }
    if (Call("GET_CONTROL_NORMAL", {0, kLr}, r)) lr = hcv_u2f(r[0]);
    if (Call("GET_CONTROL_NORMAL", {0, kUd}, r)) ud = hcv_u2f(r[0]);
    if (!std::isfinite(lr)) lr = 0.0f;
    if (!std::isfinite(ud)) ud = 0.0f;
    g_padMove = std::sqrt(lr * lr + ud * ud);
    DWORD now = GetTickCount();
    static DWORD logged = 0;
    if (g_padLog && g_padMove > 0.05f && now - logged > 300) logged = now, Log("pad: stick %.2f %.2f", lr, ud);
    if (g_padMove >= 0.6f) {
        if (!g_padMoveSince) g_padMoveSince = now;
        g_padMoveLast = now;
    } else if (g_padMoveSince && now - g_padMoveLast > 200) {
        g_padMoveSince = 0;
    }
}

// Moved for holdMs: the moving keys held (keys are read as keys), or the stick (a pad; with keys down it is vodka's
// echo of them).
bool PadMovedAway(DWORD holdMs) {
    DWORD now = GetTickCount();
    if (g_padKeyMoveSince && now - g_padKeyMoveSince >= holdMs) return true;
    return !PadKeyboardActive() && g_padMoveSince && now - g_padMoveSince >= holdMs;
}

// One press of an action from the pad's control (`pad`) or a key: false when the other way brought the same action
// within kPadEchoMs (a safety net: the echo filter above keeps them apart). Presses the same way are never merged.
enum class PadAct : int { Up, Down, Left, Right, Select, Back, Stroke, Level, Camera, Swap, Finish, Stop, Open, Count };
DWORD g_padActAt[2][static_cast<int>(PadAct::Count)] = {};   // [0] keys, [1] the pad's controls
bool PadFire(PadAct a, bool pad) {
    DWORD now = GetTickCount();
    const int i = static_cast<int>(a);
    DWORD other = g_padActAt[pad ? 0 : 1][i];
    if (other && now - other < kPadEchoMs) return false;
    g_padActAt[pad ? 1 : 0][i] = now;
    return true;
}
