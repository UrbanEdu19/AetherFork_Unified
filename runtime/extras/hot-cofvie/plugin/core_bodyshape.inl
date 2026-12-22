// Part of hotcofvie_core.cpp: Body shape (1.3.3, the lead's order; the bone-scale route proven 2026-12-15 on the research
// branch: `rscale` x1.35 on four breast and two butt bones of model 6DDD663E showed clearly and broke nothing).
// A preset (body_presets\*.ini in the mod's folder: `name = ...` and lines `<bone> = <sx> <sy> <sz>`, setup installs four
// modest ones) is remembered per story character and per person model (body_shapes.ini, written on a change, as
// outfits.ini is), with a strength 50 to 150 %; whenever such a person is in the world, adult and posed, the bones'
// local scales are multiplied right after the game's pose pass and the model-space transforms of those bones and of
// every bone below them recomputed (core_pose.inl's dispatcher, writer 200: after Aim's raise, before the tongue).
// Eased in and out over 0.5 s; put back when the option is off, the preset is None, or the person is gone.
// Only a whole skeleton is shaped (2026-12-16, the lead's look: a second person of the same model, far off, was shaped
// in part on her low-detail skeleton): a person on whose skeleton not all of the preset's bones are found is left as
// the game has her, looked at again every 2 s and when her skeleton changes, and shaped (eased in) once all are there.
// What is found is said once per person, preset, strength and count (the skeleton is read again silently).
// Saved option `bodyshape` (off by default: the owner switches it on). Strictly behind AdultPed, fail closed: a person
// the adult check does not pass, or cannot answer for, is never shaped. A fault in the pass turns it off for the session.
// Known: clothes are separate meshes and do not follow a scaled bone (a fuller chest can show through a top); a scene's
// contact points move with the bones (a hand on her hip lands on the hip as it was).
namespace bodyshape {

constexpr float kPresetMin = 0.7f, kPresetMax = 1.4f;   // a preset's factor, read (beyond: clamped, said once)
constexpr float kMin = 0.6f, kMax = 1.5f;               // a factor with the strength, applied
constexpr int kPeople = 6, kMaxEdits = 160, kMaxBones = 24;
constexpr float kEaseSeconds = 0.5f;

std::string WhoText(const PedKey& p) {
    char b[48];
    std::snprintf(b, sizeof b, "%016llX %016llX", static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second));
    return b;
}

bool g_on = false;   // the saved option `bodyshape`
HC_OPTION("bodyshape", g_on)   // saved in hotcoffee_options.ini (core_frame.inl)

struct BoneScale {
    std::string bone;
    std::uint32_t hash = 0;
    float f[3] = {1, 1, 1};
};
struct Preset {
    std::string file, name;
    std::vector<BoneScale> bones;
};

// One preset file's text: `name = ...`, `<bone> = <sx> <sy> <sz>` (one number: all three), `;` / `#` comments. Factors
// are clamped to [kPresetMin, kPresetMax]; `notes` says what was clamped or left out. At most kMaxBones bones.
Preset ParsePreset(const std::string& file, const std::string& text, std::string& notes) {
    Preset p;
    p.file = file;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        const std::size_t c = line.find_first_of(";#");
        if (c != std::string::npos) line.erase(c);
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = Lower(Trim(line.substr(0, eq))), v = Trim(line.substr(eq + 1));
        if (k.empty()) continue;
        if (k == "name") { p.name = v; continue; }
        std::istringstream vs(v);
        float f[3] = {0, 0, 0};
        int got = 0;
        while (got < 3 && vs >> f[got]) ++got;
        if (got == 1) f[1] = f[2] = f[0];
        if (got != 1 && got != 3) { notes += " " + k + " (not 1 or 3 numbers)"; continue; }
        if (static_cast<int>(p.bones.size()) >= kMaxBones) { notes += " " + k + " (over " + std::to_string(kMaxBones) + " bones)"; continue; }
        BoneScale b;
        b.bone = k, b.hash = static_cast<std::uint32_t>(hcv_engine_hash(k.c_str()));
        bool clamped = false;
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(f[i])) f[i] = 1.0f;
            const float c2 = std::clamp(f[i], kPresetMin, kPresetMax);
            clamped = clamped || c2 != f[i];
            b.f[i] = c2;
        }
        if (clamped) notes += " " + k + " (clamped to " + std::to_string(kPresetMin).substr(0, 3) + ".." + std::to_string(kPresetMax).substr(0, 3) + ")";
        p.bones.push_back(b);
    }
    if (p.name.empty()) p.name = file;
    return p;
}

// A preset's factor with the strength (50 to 150 %), within [kMin, kMax]
float Effective(float f, int strengthPct) {
    const float s = std::clamp(strengthPct, 50, 150) / 100.0f;
    return std::clamp(1.0f + (f - 1.0f) * s, kMin, kMax);
}

// The key a person's choice is remembered by: "lucia" / "jason" for a story character, else the model (8 hex digits)
std::string KeyOf(int character, std::uint32_t model) {
    if (character == 0) return "lucia";
    if (character == 1) return "jason";
    char b[16];
    std::snprintf(b, sizeof b, "%08X", model);
    return b;
}

struct Choice {
    std::string preset;   // its file name ("" none)
    int strength = 100;
};
std::vector<Preset> g_presets;
std::map<std::string, Choice> g_chosen;   // key -> choice (body_shapes.ini)
bool g_loaded = false;

// body_shapes.ini's text <-> the choices: `<key> = <preset file> <strength %>`
std::map<std::string, Choice> ParseChosen(const std::string& text) {
    std::map<std::string, Choice> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::istringstream vs(Trim(line.substr(eq + 1)));
        Choice c;
        vs >> c.preset >> c.strength;
        c.strength = std::clamp(c.strength ? c.strength : 100, 50, 150);
        if (!key.empty() && !c.preset.empty()) out[Lower(key) == "lucia" || Lower(key) == "jason" ? Lower(key) : key] = c;
    }
    return out;
}
std::string ChosenText(const std::map<std::string, Choice>& m) {
    std::string t = "; Hot CofVIe: body shapes (the Body details page's Body shape): <lucia|jason|model> = <preset file> <strength %>\n";
    for (const auto& [k, c] : m) t += k + " = " + c.preset + " " + std::to_string(c.strength) + "\n";
    return t;
}

void Load() {
    g_loaded = true;
    g_presets.clear();
    WIN32_FIND_DATAA fd;
    const std::string dir = g_dir + "body_presets\\";
    HANDLE h = FindFirstFileA((dir + "*.ini").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::ifstream f(dir + fd.cFileName, std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            std::string notes, file = fd.cFileName;
            file = file.substr(0, file.size() - 4);
            Preset p = ParsePreset(Lower(file), ss.str(), notes);
            if (!notes.empty()) Log("body shape: %s.ini:%s", file.c_str(), notes.c_str());
            if (!p.bones.empty()) g_presets.push_back(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(g_presets.begin(), g_presets.end(), [](const Preset& a, const Preset& b) { return a.file < b.file; });
    std::ifstream c(g_dir + "body_shapes.ini", std::ios::binary);
    std::stringstream cs;
    cs << c.rdbuf();
    g_chosen = ParseChosen(cs.str());
    Log("body shape: %zu preset(s) in body_presets, %zu remembered choice(s)", g_presets.size(), g_chosen.size());
}

void SaveChosen() {
    std::ofstream f(g_dir + "body_shapes.ini", std::ios::binary | std::ios::trunc);
    f << ChosenText(g_chosen);
}

const Preset* PresetOf(const std::string& file) {
    for (const Preset& p : g_presets)
        if (p.file == file) return &p;
    return nullptr;
}

// ---------------------------------------------------------------- the pass
struct Edit {
    std::int32_t slot = -1, parent = -1, bone = -1;   // bone -1: a bone below, recomputed only
    float f[3] = {1, 1, 1};
};
struct Shaped {
    void* state = nullptr;
    std::uint32_t posed = 0;
    int n = 0;
    Edit e[kMaxEdits];
};
struct Snap {
    Shaped p[kPeople];
};
Snap g_snaps[8];                                 // published whole, round robin; a reader holds one for microseconds
std::atomic<const Snap*> g_snap{nullptr};
std::atomic<float> g_ease[kPeople];              // per person slot: 0 the game's shape .. 1 the preset's
std::atomic<bool> g_fault{false};
std::atomic<std::uint64_t> g_writes{0};
unsigned g_snapAt = 0;

bool Apply(void* state, const Shaped& P, float ease) {
    __try {
        const std::uint32_t posed = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(state) + 0x1D8);
        pose::Xf* bones = *reinterpret_cast<pose::Xf**>(state);
        if (!bones || posed != P.posed || posed == 0 || posed > 4096) return true;
        const std::int16_t* table = reinterpret_cast<const std::int16_t*>(reinterpret_cast<const char*>(bones) + static_cast<std::size_t>(posed) * 0x60 + 0x30);
        for (int i = 0; i < P.n; ++i)
            if (P.e[i].bone >= 0 && (P.e[i].bone >= 4096 || table[P.e[i].bone] != P.e[i].slot)) return true;   // renumbered: nothing written
        pose::Xf* model = bones + posed + 1;
        for (int i = 0; i < P.n; ++i) {
            const Edit& e = P.e[i];
            if (e.slot < 0 || static_cast<std::uint32_t>(e.slot) >= posed) return true;
            pose::Xf local = bones[e.slot], parent;
            if (e.parent >= 0) parent = model[e.parent];
            else pose::ParentOf(model[e.slot], bones[e.slot], parent);
            if (e.bone >= 0)
                for (int k = 0; k < 3; ++k) local.s[k] *= 1.0f + (e.f[k] - 1.0f) * ease;
            pose::Xf m;
            pose::Compose(parent, local, m);
            bones[e.slot] = local;
            model[e.slot] = m;
        }
        g_writes.fetch_add(1, std::memory_order_relaxed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_fault.store(true);
        g_snap.store(nullptr);
        return false;
    }
    return true;
}

// On the game's worker threads, for every skeleton (core_pose.inl's dispatcher, 200): only those of the people we shape
void ShapePass(void* state) {
    const Snap* s = g_snap.load(std::memory_order_acquire);
    if (!s || !state) return;
    for (int i = 0; i < kPeople; ++i) {
        if (s->p[i].state != state || s->p[i].n <= 0) continue;
        const float ease = g_ease[i].load(std::memory_order_relaxed);
        if (ease > 0.0f) Apply(state, s->p[i], ease);
        return;
    }
}
HC_AFTER_PASS(200, "body shape", ShapePass)

// ---------------------------------------------------------------- the tick
struct Tracked {
    PedKey ped{0, 0};
    std::string key;
    Choice choice;
    float ease = 0.0f;
    bool leaving = false;       // easing out (the option off, None, no longer adult), then dropped
    Shaped live;
    std::uint32_t derivedFor = 0;
    void* derivedState = nullptr;
    std::string derivedPreset;
    int derivedStrength = 0;
    DWORD derivedAt = 0;
    bool partial = false;       // not all of the preset's bones on her skeleton (a low-detail one): nothing written
    int rereads = 0;            // her skeleton read again since the first (it changed): for `bodyshape`
};
Tracked g_people[kPeople];
DWORD g_lastAt = 0, g_resolvedAt = 0;
std::string g_why;
std::map<PedKey, std::string> g_said;   // what was last said for a person: said again only when it changes

// true when `what` is new for this person (and remembered); a small memory, cleared when it grows
bool SayOnce(std::map<PedKey, std::string>& said, const PedKey& p, const std::string& what) {
    auto it = said.find(p);
    if (it != said.end() && it->second == what) return false;
    if (said.size() >= 64) said.clear();
    said[p] = what;
    return true;
}

// a preset is shaped only on a skeleton with all of its bones (none: nothing to shape; some: a low-detail skeleton)
bool Whole(int found, std::size_t bones) { return found > 0 && static_cast<std::size_t>(found) == bones; }

bool SlotOf(void* state, std::uint32_t posed, int bone, int& slot) {
    std::uintptr_t arr = 0;
    std::int16_t s = -1;
    if (!state || bone < 0 || !ReadOk(state, &arr, 8) || !arr) return false;
    if (!ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(posed) * 0x60 + 0x30 + static_cast<std::uintptr_t>(bone) * 2), &s, 2)) return false;
    if (s < 0 || static_cast<std::uint32_t>(s) >= posed) return false;
    slot = s;
    return true;
}

bool MatchesParent(const pose::Xf& P, const pose::Xf& L, const pose::Xf& M) {
    pose::Xf c;
    pose::Compose(P, L, c);
    const float dx = c.p[0] - M.p[0], dy = c.p[1] - M.p[1], dz = c.p[2] - M.p[2];
    const float dot = std::fabs(c.r[0] * M.r[0] + c.r[1] * M.r[1] + c.r[2] * M.r[2] + c.r[3] * M.r[3]);
    return dx * dx + dy * dy + dz * dz < 0.002f * 0.002f && dot > 0.9995f;
}

// The edit list for one person: the preset's bones found on her skeleton, with the strength, and the bones below them
// (found by matching parent * local = model-space), parents before children. 0: none of its bones is on her skeleton.
int Derive(const PedKey& ped, void* state, std::uint32_t posed, const Preset& preset, int strength, Shaped& out) {
    std::vector<pose::Xf> v;
    if (!pose::ReadBones(state, posed, v)) return 0;
    struct Root { int slot, bone; float f[3]; };
    std::vector<Root> roots;
    for (const BoneScale& b : preset.bones) {
        std::uint64_t r[4] = {};
        if (!Call("GET_ENTITY_BONE_INDEX_BY_NAME", {ped.first, ped.second, b.hash}, r)) continue;
        const std::int32_t bone = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
        int slot = -1;
        if (bone <= 0 || bone >= 4096 || !SlotOf(state, posed, bone, slot)) continue;
        roots.push_back({slot, bone, {Effective(b.f[0], strength), Effective(b.f[1], strength), Effective(b.f[2], strength)}});
    }
    out = Shaped{};
    if (roots.empty()) return 0;
    std::sort(roots.begin(), roots.end(), [](const Root& a, const Root& b) { return a.slot < b.slot; });
    out.state = state, out.posed = posed;
    std::size_t next = 0;
    for (int j = roots.front().slot; j < static_cast<int>(posed) && out.n < kMaxEdits; ++j) {
        const bool isRoot = next < roots.size() && roots[next].slot == j;
        int parent = -1;
        for (int i = 0; i < out.n; ++i)
            if (MatchesParent(v[posed + 1 + out.e[i].slot], v[j], v[posed + 1 + j])) { parent = out.e[i].slot; break; }
        if (!isRoot && parent < 0) continue;
        Edit& e = out.e[out.n++];
        e.slot = j, e.parent = parent, e.bone = isRoot ? roots[next].bone : -1;
        for (int k = 0; k < 3; ++k) e.f[k] = isRoot ? roots[next].f[k] : 1.0f;
        if (isRoot) ++next;
    }
    return static_cast<int>(roots.size());
}

void Publish() {
    Snap& s = g_snaps[++g_snapAt & 7];
    for (int i = 0; i < kPeople; ++i) s.p[i] = g_people[i].ped.first ? g_people[i].live : Shaped{};
    g_snap.store(&s, std::memory_order_release);
}

// The people to shape now: the story characters and the adults near (40 m) whose key has a choice, at most kPeople
std::vector<std::pair<PedKey, std::string>> Wanted() {
    std::vector<std::pair<PedKey, std::string>> out;
    auto want = [&out](const PedKey& p) {
        if (!p.first || static_cast<int>(out.size()) >= kPeople) return;
        for (const auto& [q, k] : out)
            if (q == p) return;
        const std::string key = KeyOf(CharOf(p), ModelOf(p));
        auto it = g_chosen.find(key);
        if (it != g_chosen.end() && !it->second.preset.empty()) out.push_back({p, key});
    };
    want(CharPed(0));
    want(CharPed(1));
    for (const ::Person& q : People(40.0f, false)) want(q.ped);
    return out;
}

void Drop(int i, const char* why) {
    Tracked& t = g_people[i];
    if (t.ped.first) Log("body shape: %s off (%s)", WhoText(t.ped).c_str(), why);
    g_said.erase(t.ped);   // shaped again later: said again
    g_ease[i].store(0.0f, std::memory_order_relaxed);
    t = Tracked{};
}

void Tick(DWORD now) {
    const float dt = g_lastAt ? std::clamp((now - g_lastAt) / 1000.0f, 0.0f, 0.1f) : 0.0f;
    g_lastAt = now;
    if (g_fault.load()) {
        static bool said = false;
        if (!said) { said = true; Log("body shape: the pass faulted: off until the game restarts"); }
        return;
    }
    bool any = false;
    for (int i = 0; i < kPeople; ++i) {   // every frame: gone at once (a skeleton may be reused by someone else)
        Tracked& t = g_people[i];
        if (!t.ped.first) continue;
        if (!PedAlive(t.ped)) { Drop(i, "gone"); Publish(); continue; }
        const bool out = t.leaving || !g_on;
        const bool idle = t.live.n <= 0;   // a partial skeleton: kept, nothing written, eased in from 0 once whole
        t.ease = std::clamp(t.ease + (out || idle ? -dt : dt) / kEaseSeconds, 0.0f, 1.0f);
        g_ease[i].store(t.ease, std::memory_order_relaxed);
        if (out && t.ease <= 0.0f) { Drop(i, g_on ? "its shape put back" : "Body shape is off"); Publish(); continue; }
        any = true;
    }
    if (!g_on && !any) return;
    if (static_cast<LONG>(now - g_resolvedAt) < 250) return;
    g_resolvedAt = now;
    if (!g_loaded) Load();
    if (!g_on) return;
    if (!pose::Ready()) {
        if (g_why != "hook") { g_why = "hook"; Log("body shape: not possible: the pose pass is not hooked (VISE 0.6 with its pose hook)"); }
        return;
    }
    const auto wanted = Wanted();
    bool changed = false;
    for (int i = 0; i < kPeople; ++i) {   // no longer wanted: eased out
        Tracked& t = g_people[i];
        if (!t.ped.first || t.leaving) continue;
        bool still = false;
        for (const auto& [p, k] : wanted) still = still || p == t.ped;
        if (!still) t.leaving = true;
    }
    for (const auto& [p, key] : wanted) {
        int i = -1;
        for (int j = 0; j < kPeople && i < 0; ++j)
            if (g_people[j].ped == p) i = j;
        if (i < 0)
            for (int j = 0; j < kPeople && i < 0; ++j)
                if (!g_people[j].ped.first) i = j;
        if (i < 0) break;
        Tracked& t = g_people[i];
        if (!AdultPed(p)) {   // fail closed: never shaped (refused or no answer)
            if (t.ped.first) t.leaving = true;
            continue;
        }
        const Choice c = g_chosen[key];
        const Preset* preset = PresetOf(c.preset);
        if (!preset) {
            if (t.ped.first) t.leaving = true;
            continue;
        }
        void* st = pose::SkeletonOf(p);
        std::uint32_t posed = 0;
        std::uintptr_t arr = 0;
        if (!st || !ReadOk(static_cast<const char*>(st) + 0x1D8, &posed, 4) || !ReadOk(st, &arr, 8) || !arr || posed == 0 || posed > 4096) continue;
        if (t.ped != p) t = Tracked{}, t.ped = p, t.key = key;
        t.leaving = false;
        const bool skeleton = t.derivedState != st || t.derivedFor != posed;
        const bool stale = skeleton || t.derivedPreset != c.preset || t.derivedStrength != c.strength;
        if (stale || (t.partial && static_cast<LONG>(now - t.derivedAt) >= 2000)) {
            Shaped fresh;
            const int found = Derive(p, st, posed, *preset, c.strength, fresh);
            const bool whole = Whole(found, preset->bones.size());
            if (skeleton && t.derivedState) ++t.rereads;
            t.live = whole ? fresh : Shaped{};
            t.partial = !whole;
            t.derivedState = st, t.derivedFor = posed, t.derivedPreset = c.preset, t.derivedStrength = c.strength, t.derivedAt = now;
            t.choice = c;
            changed = true;
            char what[96];
            std::snprintf(what, sizeof what, "%s %d %d", c.preset.c_str(), c.strength, found);
            if (!SayOnce(g_said, p, what)) continue;
            if (whole)
                Log("body shape: %s (%s): %s at %d %%: %d of %zu bone(s) found, %d below them recomputed", WhoText(p).c_str(), key.c_str(),
                    preset->name.c_str(), c.strength, found, preset->bones.size(), fresh.n - found);
            else if (!found)
                Log("body shape: %s (%s): none of %s's bones is on this skeleton: not shaped", WhoText(p).c_str(), key.c_str(), preset->name.c_str());
            else
                Log("body shape: %s (%s): %s: only %d of %zu bone(s) on this skeleton (a low-detail one, far off): not shaped until all are there",
                    WhoText(p).c_str(), key.c_str(), preset->name.c_str(), found, preset->bones.size());
        }
    }
    if (changed) {
        pose::InstallPass();
        Publish();
    }
}

// ---------------------------------------------------------------- the menu and the command
// The Body details page's "Body shape" for the person the menu works on (the clothing tools' Who)
// The choice for a key, only for a person the adult check passed (fail closed); false: refused, nothing kept
bool ChooseKey(const std::string& key, bool adult, const std::string& preset, int strength) {
    if (!adult || key.empty()) return false;
    if (preset.empty()) g_chosen.erase(key);
    else g_chosen[key] = Choice{preset, std::clamp(strength, 50, 150)};
    SaveChosen();
    return true;
}

void Choose(const PedKey& ped, const std::string& preset, int strength) {
    if (!g_loaded) Load();
    const bool adult = ped.first && AdultPed(ped);
    const std::string key = adult ? KeyOf(CharOf(ped), ModelOf(ped)) : "";
    if (!ChooseKey(key, adult, preset, strength)) { Status("Body shape: that person is not available"); return; }
    Status("Body shape: %s: %s%s", key.c_str(), preset.empty() ? "None" : preset.c_str(), g_on ? "" : " (Body shape is off: switch it on)");
}

void Draw(hcv::ui::Menu& menu, hcv::ui::Page& page, const PedKey& ped) {
    if (!g_loaded) Load();
    hcv::ui::Page& sub = menu.AddPage("BODY SHAPE");
    page.Submenu("Body shape", sub).Hint("Fuller or slimmer proportions for this character, kept for every person of this model");
    sub.Toggle("Body shape", &g_on).Hint("Off by default. On: the shapes chosen here are shown on everyone they are kept for");
    const std::string key = ped.first ? KeyOf(CharOf(ped), ModelOf(ped)) : "";
    auto it = g_chosen.find(key);
    // (the owner: "a way to save body shape changes") what is kept, said plainly: a choice is saved at once, for good
    const std::string who = key == "lucia" ? "Lucia" : key == "jason" ? "Jason" : "every person of model " + key;
    const Preset* kept = it != g_chosen.end() ? PresetOf(it->second.preset) : nullptr;
    sub.Button(it == g_chosen.end() ? "Saved for " + who + ": none (the game's own shape)"
                                    : "Saved for " + who + ": " + (kept ? kept->name : it->second.preset) + " at " +
                                          std::to_string(it->second.strength) + " %",
               [] {})
        .Hint("A choice here is saved at once and kept across game restarts (body_shapes.ini in the mod's folder): it is "
              "this person's default from now on. `bodyshape saved` lists every saved one")
        .Dim();
    static int strengthAt = 10;   // 50 .. 150 % in steps of 5
    strengthAt = it != g_chosen.end() ? (it->second.strength - 50) / 5 : 10;
    const PedKey p = ped;
    sub.Button(std::string(it == g_chosen.end() ? "> " : "  ") + "None", [p] { Choose(p, "", 100); }).Hint("The game's own shape");
    for (const Preset& pr : g_presets) {
        const std::string file = pr.file;
        const bool on = it != g_chosen.end() && it->second.preset == file;
        sub.Button(std::string(on ? "> " : "  ") + pr.name, [p, file] { Choose(p, file, 50 + 5 * strengthAt); })
            .Hint("Clothes do not follow a scaled body (it can show through a top); a scene's hands meet the body as it was");
    }
    static const std::vector<std::string> kStrengths = [] {
        std::vector<std::string> v;
        for (int s = 50; s <= 150; s += 5) v.push_back(std::to_string(s) + " %");
        return v;
    }();
    sub.Choice("Strength", &strengthAt, kStrengths, [p, key] {
        auto c = g_chosen.find(key);
        if (c != g_chosen.end()) Choose(p, c->second.preset, 50 + 5 * strengthAt);
    }).Hint("How much of the preset: 50 to 150 % (no bone beyond 0.6 to 1.5 of its own size)");
}

void Command(std::string, std::string arg, std::string) {
    // bodyshape [list | set <preset|none> [strength %] (the menu's Who) | on | off]: tests and the release check
    std::istringstream is(arg);
    std::string sub, a;
    int strength = 100;
    is >> sub >> a >> strength;
    if (!g_loaded || sub == "reload") Load();
    if (sub == "on" || sub == "off") { g_on = sub == "on"; Log("body shape: %s", g_on ? "on" : "off"); return; }
    if (sub == "saved") {   // every saved choice, one line each (the owner: what is saved)
        for (const auto& [k, c] : g_chosen) {
            const Preset* p = PresetOf(c.preset);
            Log("body shape saved: %s = %s (%s) at %d %%", k.c_str(), c.preset.c_str(), p ? p->name.c_str() : "no such preset now", c.strength);
        }
        Log("body shape saved: %zu choice(s) in body_shapes.ini", g_chosen.size());
        return;
    }
    if (sub == "set") {
        int c = -1;
        const PedKey ped = Target(c);
        Choose(ped, Lower(a) == "none" ? "" : Lower(a), strength);
        Log("body shape: set %s %d %% on %s", a.c_str(), strength, WhoText(ped).c_str());
        return;
    }
    std::string t;
    for (const Preset& p : g_presets) t += " " + p.file;
    int shaped = 0, partial = 0, rereads = 0;
    for (const Tracked& p : g_people) {
        shaped += p.ped.first && p.live.n > 0 ? 1 : 0;
        partial += p.ped.first && p.partial ? 1 : 0;
        rereads += p.rereads;
    }
    Log("body shape: %s; presets:%s; %zu remembered; %d shaped now, %d waiting for a whole skeleton; %d skeleton re-read(s); %llu write(s)%s",
        g_on ? "on" : "off", t.empty() ? " none" : t.c_str(), g_chosen.size(), shaped, partial, rereads,
        static_cast<unsigned long long>(g_writes.load()), g_fault.load() ? "; the pass faulted" : "");
}
HC_COMMAND("bodyshape", "bodyshape [list | saved | set <preset|none> [strength %] | on | off | reload]: body shapes (the menu's Who)", Command)

}  // namespace bodyshape
