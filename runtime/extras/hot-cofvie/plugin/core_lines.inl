// Part of hotcofvie_core.cpp: the lines people say (1.3.3, the lead's item I; the owner 2026-12-16: "let's look up
// appropriate dialogue to use. Stuff for in coffee scenes, and stuff for all the other character interactions going on";
// the research and the plan: DESIGN-dialogue.md).
//
// One file per language: lines\en.ini in the mod folder (config/lines/en.ini in the repository).
//   <feature>.<moment>[.<kind>] = a variant | another | ...     `;` starts a comment; [sections] are only for reading
// A lookup takes `<key>.<kind>` first, then `<key>`. A variant is picked at random, never the one picked last for that
// key. {name} {call} {price} {n} are filled from the caller's values. A key that is not there gives no line (said once
// in the log). The scripts read the same table through `lines page <n>` (hotcofvie_lines.luau) and pick the same way.
// Kinds: jason, lucia (the story pair), made (anyone else the mod plays with), paid (a paid partner), and for the
// street's levels cheap, street, upscale. Tone (CONTRIBUTING.md, "Dialogue check"): adults only, no real names or
// brands, a refusal is respected, nothing that reads as coercion; 60 characters at most.
//
// The game's own voice at social moments (VoiceLine): the ped speech native the `speech` research command calls, only
// when DOES_CONTEXT_EXIST_FOR_THIS_PED (Ped, Hash, BOOL: VISE's map, Kerosene's header and vi-natives agree) says the
// ped's voice has the line; never forced on a voice that lacks it; off for the session on a fault; the option
// "Partner voice lines". PLAY_PAIN (the scene's sounds) is not touched here.

bool g_hcCaptions = true;     // the Hot coffee page's "Scene captions": a scene's moments as a line at the top right
HC_OPTION("captions", g_hcCaptions)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcVoiceLines = true;   // the Hot coffee page's "Partner voice lines": the game's own greet / thanks / bye / cheer
HC_OPTION("voicelines", g_hcVoiceLines)
std::uint32_t UnfinishedJoaat(const std::string& s);   // core_commands.inl: a line name's hash as the speech request takes it

namespace lines {
struct Table {
    std::map<std::string, std::vector<std::string>> v;
};

std::string Trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// "key = a | b | c" lines into the table -> what it could not read (empty: all well)
std::string Parse(const std::string& text, Table& t) {
    std::string notes;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        std::string s = Trim(line);
        if (n == 1 && s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF) s = Trim(s.substr(3));   // a BOM
        if (s.empty() || s[0] == ';' || s[0] == '#' || s[0] == '[') continue;
        const std::size_t eq = s.find('=');
        const std::string key = eq == std::string::npos ? std::string() : Lower(Trim(s.substr(0, eq)));
        if (key.empty() || key.find(' ') != std::string::npos) {
            notes += " line " + std::to_string(n);
            continue;
        }
        std::vector<std::string> vars;
        std::string rest = s.substr(eq + 1);
        std::size_t at = 0;
        while (true) {
            const std::size_t bar = rest.find('|', at);
            const std::string one = Trim(rest.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
            if (!one.empty()) vars.push_back(one);
            if (bar == std::string::npos) break;
            at = bar + 1;
        }
        if (vars.empty()) notes += " line " + std::to_string(n) + " (no text)";
        else t.v[key] = vars;
    }
    return notes;
}

// The variants of `<key>.<kind>`, else of `<key>`; used: the key found
const std::vector<std::string>* Find(const Table& t, const std::string& key, const std::string& kind, std::string& used) {
    if (!kind.empty()) {
        auto it = t.v.find(key + "." + kind);
        if (it != t.v.end()) {
            used = it->first;
            return &it->second;
        }
    }
    auto it = t.v.find(key);
    if (it == t.v.end()) return nullptr;
    used = it->first;
    return &it->second;
}

// A variant's index from the roll, never `last` when there is another
int Choose(int n, int last, unsigned roll) {
    if (n <= 1) return 0;
    if (last < 0 || last >= n) return static_cast<int>(roll % static_cast<unsigned>(n));
    const int i = static_cast<int>(roll % static_cast<unsigned>(n - 1));
    return i >= last ? i + 1 : i;
}

using Vars = std::vector<std::pair<std::string, std::string>>;

std::string Fill(std::string s, const Vars& vars) {
    for (const auto& [name, value] : vars) {
        const std::string tag = "{" + name + "}";
        for (std::size_t at = s.find(tag); at != std::string::npos; at = s.find(tag, at + value.size())) s.replace(at, tag.size(), value);
    }
    return s;
}

struct Picker {
    std::map<std::string, int> last;   // the variant picked last, by the key found
    std::set<std::string> said;        // the missing keys said once
};

// The line for key (and kind), filled; "" when the key is not there (missing: set)
std::string Pick(const Table& t, Picker& p, const std::string& key, const std::string& kind, unsigned roll, const Vars& vars, bool& missing,
                 std::string* usedOut = nullptr) {
    std::string used;
    const std::vector<std::string>* v = Find(t, Lower(key), Lower(kind), used);
    missing = v == nullptr;
    if (!v) return "";
    auto it = p.last.find(used);
    const int i = Choose(static_cast<int>(v->size()), it == p.last.end() ? -1 : it->second, roll);
    p.last[used] = i;
    if (usedOut) *usedOut = used;
    return Fill((*v)[static_cast<std::size_t>(i)], vars);
}
}  // namespace lines

lines::Table g_lines;
lines::Picker g_linesPick;
constexpr const char* kLinesFile = "lines\\en.ini";

void LinesLoad() {
    g_lines = {};
    g_linesPick = {};
    std::ifstream f(g_dir + kLinesFile, std::ios::binary);
    if (!f) {
        Log("lines: %s is not there: no lines (setup installs it)", kLinesFile);
        return;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string notes = lines::Parse(ss.str(), g_lines);
    Log("lines: %zu keys from %s%s%s", g_lines.v.size(), kLinesFile, notes.empty() ? "" : "; not read:", notes.c_str());
}

// The line for key (and kind), filled; "" when there is none (said once in the log)
std::string LineText(const std::string& key, const std::string& kind = "", const lines::Vars& vars = {}, std::string* used = nullptr) {
    bool missing = false;
    const std::string s = lines::Pick(g_lines, g_linesPick, key, kind, static_cast<unsigned>(std::rand()), vars, missing, used);
    if (missing && g_linesPick.said.insert(key + "." + kind).second)
        Log("lines: no line for %s%s%s", key.c_str(), kind.empty() ? "" : " / ", kind.c_str());
    return s;
}

// ---- the game's own voice at social moments ----
bool g_voiceLinesFault = false;

// The person's name for a line (the lead's look 2026-12-16: "Lucia, 0 m, likes you's voice" read wrong): a story
// character's name, else the description's first part
std::string LineName(const PedKey& p) {
    const int ch = CharOf(p);
    if (ch >= 0) return kCharTitle[ch];
    const std::string d = Describe(p);
    return d.substr(0, d.find(','));
}

// The ped says the game's line `context` (greet_friendly, thanks, bye, cheer ...) when its voice has it; false: silent
bool VoiceLine(const PedKey& p, const char* context, const char* why) {
    if (!g_hcVoiceLines || g_voiceLinesFault || !p.first || !PedAlive(p) || !AdultPed(p)) return false;
    const std::uint32_t forms[2] = {UnfinishedJoaat(context), NameHash(context)};
    std::uint32_t ctx = 0;
    for (std::uint32_t h : forms) {
        std::uint64_t r[4] = {};
        if (!Call("DOES_CONTEXT_EXIST_FOR_THIS_PED", {p.first, p.second, h, 0}, r)) {
            g_voiceLinesFault = true;
            Log("voice lines: off for this session (DOES_CONTEXT_EXIST_FOR_THIS_PED is not there to ask)");
            return false;
        }
        if (r[0] & 0xFF) {
            ctx = h;
            break;
        }
    }
    if (!ctx) {
        static DWORD saidAt = 0;   // at most one such line in 10 s
        if (GetTickCount() - saidAt > 10000) {
            saidAt = GetTickCount();
            Log("dialogue: %s's voice has no %s (%s): silent", LineName(p).c_str(), context, why);
        }
        return false;
    }
    // the request as the game's scripts fill it (`speech`, core_commands.inl): forced, a variation of the game's choice
    alignas(16) std::uint64_t req[9] = {0, 0, ctx | (1ull << 32), 0xA7D938A5FFFFFFFFull, 0x400000000ull, 2, 0, 0, 0x0001010100000002ull};
    std::uint64_t r[4] = {};
    if (!Call("PLAY_PED_AMBIENT_SPEECH_NATIVE", {p.first, p.second, reinterpret_cast<std::uint64_t>(req)}, r)) {
        g_voiceLinesFault = true;
        Log("voice lines: off for this session (the speech native is not there)");
        return false;
    }
    Log("dialogue: voice %s on %s (%s): %s", context, LineName(p).c_str(), why, (r[0] & 0xFF) ? "played" : "the game said no");
    return true;
}
