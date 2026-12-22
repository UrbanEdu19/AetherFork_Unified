// Part of hotcofvie_core.cpp (one translation unit, inside its anonymous namespace): the log, the facts of the
// game build, appearance requests and their item lists, the looks the host records, and native calls.

// ---------------------------------------------------------------- log

const wardrobe_host* g_host = nullptr;
extern std::string g_dir;  // <game>/hcv/hotcofvie/ (defined with the names)

// While a script's command runs (the bridge, core_frame.inl BridgeTick): what is logged, kept for its answer (4 KB)
std::string* g_logCapture = nullptr;
constexpr std::size_t kLogCaptureMax = 4096;
bool g_logQuiet = false;   // a script's `quiet <command>`: its lines go to the script only, not to the log file

// ---------------------------------------------------------------- perf (1.3.3)
// `perf [on | off | dump | reset]` (commands/perf.inl; the performance review: measure first, then change): while on,
// each slot (a module's call in the core's tick, a costly function) adds its time, its calls and its worst; every native
// call its name's count and time; every log line a count. Off (the default), a slot costs one test of a bool.
namespace perf {
bool g_on = false;
struct Acc {
    double ms = 0.0, max = 0.0;
    long long calls = 0;
};
std::map<std::string, Acc> g_slots;
std::map<std::string, Acc> g_natives;
long long g_frames = 0, g_logLines = 0;
DWORD g_windowAt = 0;
// (1.3.3, the lead's J (2): to see the dips) the frame time: the time between two ticks (its average and worst), and
// the scene's states seen in the window (bits: 1 idle, 2 starting, 4 playing, 8 finishing)
Acc g_frame;
long long g_frameAt = 0;
int g_states = 0;
// the pose pass's writers (core_pose.inl PassAll, on the game's pose threads): every skeleton counted, one in 64 timed
// (atomics only: nothing else of perf is touched from those threads)
std::atomic<long long> g_poseCalls{0}, g_poseTimed{0}, g_poseNs{0}, g_poseMaxNs{0};
inline long long Now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
inline double Ms(long long a, long long b) {
    static const double perMs = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart) / 1000.0;
    }();
    return static_cast<double>(b - a) / perMs;
}
inline void Add(std::map<std::string, Acc>& to, const char* name, double ms) {
    Acc& a = to[name];
    a.ms += ms, a.calls += 1;
    if (ms > a.max) a.max = ms;
}
struct Scope {
    const char* name;
    long long t0;
    explicit Scope(const char* n) : name(n), t0(g_on ? Now() : 0) {}
    void End() {   // ends the slot here (else at the scope's end)
        if (g_on && t0) Add(g_slots, name, Ms(t0, Now()));
        t0 = 0;
    }
    ~Scope() { End(); }
};
void Reset() {
    g_slots.clear(), g_natives.clear();
    g_frames = 0, g_logLines = 0;
    g_windowAt = GetTickCount();
    g_frame = {}, g_states = 0;
    g_poseCalls = 0, g_poseTimed = 0, g_poseNs = 0, g_poseMaxNs = 0;
}
// Tick() at its start: the time since the last tick (not across a pause of perf: g_frameAt 0 after off)
void Frame() {
    if (!g_on) {
        g_frameAt = 0;
        return;
    }
    const long long t = Now();
    if (g_frameAt) {
        const double ms = Ms(g_frameAt, t);
        g_frame.ms += ms, g_frame.calls += 1;
        if (ms > g_frame.max) g_frame.max = ms;
    }
    g_frameAt = t;
}
}  // namespace perf
#define HC_PERF_CAT2(a, b) a##b
#define HC_PERF_CAT(a, b) HC_PERF_CAT2(a, b)
#define HC_PERF(name) perf::Scope HC_PERF_CAT(hcPerfScope_, __LINE__)(name)

void Log(const char* fmt, ...) {
    if (perf::g_on) ++perf::g_logLines;
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    if (g_host && !g_logQuiet) g_host->log(b);
    if (g_logCapture && g_logCapture->size() < kLogCaptureMax) {
        g_logCapture->append(b, std::min(std::strlen(b), kLogCaptureMax - g_logCapture->size()));
        if (g_logCapture->size() < kLogCaptureMax) g_logCapture->push_back('\n');
    }
#ifdef WARDROBE_SELFTEST
    std::printf("log: %s\n", b);
#endif
}

bool ReadOk(const void* p, void* out, std::size_t n) {
    __try {
        std::memcpy(out, p, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool LooksLikePointer(std::uint64_t v) { return v >= 0x1'0000'0000ull && v < 0x7FFF'FFFF'0000ull && (v & 7) == 0; }

// ---------------------------------------------------------------- the build's facts

constexpr std::uint32_t kBuild = 1794606036u;
constexpr std::uintptr_t kRequestTable = 0x78A34D0;  // u32, u32 count; 0x80-byte entries from +8
constexpr std::uintptr_t kRvaBuilder = 0x27A4E60, kRvaLockEnter = 0x4B40, kRvaLockLeave = 0x4D9DAB0, kRvaNativeLock = 0xAAD44E0;
constexpr std::uint8_t kBuilderHead[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xA8};
constexpr std::uint8_t kEnterHead[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28};
constexpr std::uint8_t kLeaveHead[] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A};
constexpr std::uint32_t kGroupClothing = 0xC2286F01u;
constexpr std::uint32_t kCharHash[2] = {0xD058819Fu, 0x072B3FF4u};  // player_lucia, player_jason
const char* const kCharName[2] = {"lucia", "jason"};
const char* const kCharTitle[2] = {"Lucia", "Jason"};

// Body areas: an item's category fits slots; one of them names where it is worn.
struct Area {
    const char* name;
    std::vector<std::uint32_t> slots;
};
const Area kAreas[] = {
    {"Hat & helmet", {0xA037E99Fu, 0x54C8D2BEu}},
    {"Glasses & face", {0x671DF70Du}},
    {"Mask", {0x31EF8D0Cu}},
    {"Headphones", {0x1078A25Fu}},
    {"Jacket & sweater", {0x022BD537u, 0xF3D6B88Du, 0xF3C4B861u, 0x106D71BAu}},
    {"Shirt", {0x025DD593u, 0x3EDC3C10u}},
    {"Legs", {0x7B3AF719u}},
    {"Swimwear & full body", {0x2D09B655u, 0x1023711Eu, 0x1F96FF02u, 0x9FD13851u}},
    {"Socks", {0x74B680FBu}},
    {"Shoes", {0x85FC2386u}},
    {"Jewellery & watch", {0xA94CDCC3u, 0x5F8D7725u, 0x01ADD2EEu, 0x0C065C44u}},
};
constexpr std::uint32_t kSlotUnderwear = 0x75EB6957u;  // the underwear category's slot (briefs, thongs)

std::uintptr_t g_base = 0;
std::uint32_t g_imageSize = 0;

bool CodeIs(std::uintptr_t rva, const std::uint8_t* bytes, std::size_t n) {
    std::uint8_t b[32];
    return g_base && n <= sizeof(b) && ReadOk(reinterpret_cast<const void*>(g_base + rva), b, n) && std::memcmp(b, bytes, n) == 0;
}

// ---------------------------------------------------------------- requests and item lists

using Items = std::vector<std::uint64_t>;  // keys: type << 32 | item

// An entry's item list (u32 count at +0x4C, pointer at +0x50 to {u32 item, u32 type}); empty if the handle's
// generation does not match.
Items ReadItems(std::uint32_t handle) {
    Items out;
    if (!g_base) return out;
    std::uint32_t hdr[2];
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRequestTable), hdr, sizeof(hdr))) return out;
    std::uint32_t idx = handle & 0xFFFF;
    if (hdr[1] == 0 || hdr[1] > 65536 || idx >= hdr[1]) return out;
    std::uintptr_t e = g_base + kRequestTable + 8 + std::uintptr_t(idx) * 0x80;
    std::uint16_t gen = 0;
    std::uint32_t count = 0;
    std::uint64_t ptr = 0;
    if (!ReadOk(reinterpret_cast<const void*>(e + 0x78), &gen, 2) || gen != (handle >> 16)) return out;
    if (!ReadOk(reinterpret_cast<const void*>(e + 0x4C), &count, 4) || !ReadOk(reinterpret_cast<const void*>(e + 0x50), &ptr, 8) ||
        count == 0 || count > 512 || !LooksLikePointer(ptr))
        return out;
    std::vector<std::uint32_t> raw(count * 2);
    if (!ReadOk(reinterpret_cast<const void*>(ptr), raw.data(), count * 8)) return out;
    for (std::uint32_t i = 0; i < count; ++i) out.push_back((std::uint64_t(raw[2 * i + 1]) << 32) | raw[2 * i]);
    return out;
}

bool ReadKey(std::uint32_t handle, std::uint64_t& key, std::uint32_t& ext) {
    std::uint32_t hdr[2];
    std::uint32_t idx = handle & 0xFFFF;
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + kRequestTable), hdr, sizeof(hdr)) || idx >= hdr[1]) return false;
    std::uintptr_t e = g_base + kRequestTable + 8 + std::uintptr_t(idx) * 0x80;
    std::uint16_t gen = 0;
    std::uint8_t flags[2] = {};
    return ReadOk(reinterpret_cast<const void*>(e + 0x78), &gen, 2) && gen == (handle >> 16) &&
           ReadOk(reinterpret_cast<const void*>(e), &key, 8) && ReadOk(reinterpret_cast<const void*>(e + 8), &ext, 4) &&
           ReadOk(reinterpret_cast<const void*>(e + 0x7C), flags, 2) && flags[0] && flags[1];
}

bool HasItem(const Items& v, std::uint64_t key) {
    for (std::uint64_t k : v)
        if (static_cast<std::uint32_t>(k) == static_cast<std::uint32_t>(key)) return true;
    return false;
}

using PedKey = std::pair<std::uint64_t, std::uint64_t>;

// ---------------------------------------------------------------- looks (recorded by the host)

Items HostLook(const PedKey& ped, int game) {
    Items v(256);
    int n = g_host ? g_host->get_look(ped.first, ped.second, game, v.data(), static_cast<int>(v.size())) : 0;
    if (n > static_cast<int>(v.size())) {
        v.resize(static_cast<std::size_t>(n));
        n = g_host->get_look(ped.first, ped.second, game, v.data(), n);
    }
    v.resize(static_cast<std::size_t>(n < 0 ? 0 : n));
    return v;
}

void SetHostLook(const PedKey& ped, const Items& items) {
    if (g_host) g_host->set_look(ped.first, ped.second, items.data(), static_cast<int>(items.size()));
}

// ---------------------------------------------------------------- natives


#include "core_native_ids.inl"

// The key a native is called by, for a name the plugin calls: the host binds the names of its own copy of
// core_native_ids.inl (each name a native has had) to their ids, so the name as given, or one of "NEW|OLD"; a name the
// running host does not bind (a native added to the core since the host was built) goes by its id from the core's
// copy, which the host passes to VISE as it is. A name with no id is logged once (tools/native_ids.py adds it).
std::uint64_t NativeHash(const char* name) {
    const hcv_api* a = hcv::api();
    auto bound = [a](std::uint64_t h) { return a && a->native_exists && a->native_exists(h); };
    if (!std::strchr(name, '|')) {
        std::uint64_t h = hcv_engine_hash(name);
        if (bound(h)) return h;
    }
    static std::unordered_map<std::string, std::uint64_t> resolved;
    static std::set<std::string> lost;
    std::string all(name);
    if (auto it = resolved.find(all); it != resolved.end()) return it->second;
    std::vector<std::string> names;
    for (std::size_t at = 0;;) {
        std::size_t bar = all.find('|', at);
        names.push_back(all.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (bar == std::string::npos) break;
        at = bar + 1;
    }
    for (const std::string& n : names)
        if (std::uint64_t h = hcv_engine_hash(n.c_str()); bound(h)) return resolved[all] = h;
    for (const std::string& n : names)
        for (const NativeIdRow& row : kNativeIds)
            if (n == row.name && bound(row.id)) return resolved[all] = row.id;
    if (lost.insert(all).second)
        Log("natives: %s has no id (core_native_ids.inl: run tools/native_ids.py): what uses it will not work", name);
    return hcv_engine_hash(names[0].c_str());
}

bool Call(const char* name, const std::vector<std::uint64_t>& cells, std::uint64_t out[4]) {
    // (1.3.3) `perf`: each native's count and time by name
    struct NativeScope {
        const char* name;
        long long t0;
        explicit NativeScope(const char* n) : name(n), t0(perf::g_on ? perf::Now() : 0) {}
        ~NativeScope() {
            if (perf::g_on && t0) perf::Add(perf::g_natives, name, perf::Ms(t0, perf::Now()));
        }
    } scope(name);
    const hcv_api* a = hcv::api();
    std::uint64_t hash = NativeHash(name);
    if (!a->native_exists || !a->native_exists(hash)) return false;
    a->native_init(hash);
    for (std::uint64_t c : cells) a->native_push64(c);
    const std::uint64_t* r = a->native_call();
    for (int i = 0; i < 4; ++i) out[i] = r[i];
    return true;
}

// The names native tables have used for these, newest first (all bound by id: core_native_ids.inl).
constexpr const char* kCreate = "_REQUEST_OUTFIT_COLLECTION|_0xF3C87E2F9F2FF6B1";   // () -> handle
constexpr const char* kAdd = "_0x702229C7017811F7";      // (handle, key) -> bool
constexpr const char* kRelease = "_RELEASE_OUTFIT_COLLECTION|_0x8D7FC24751107432";  // (handle)
constexpr const char* kWear = "_0x33E80177B03DA5B6";     // (ped, key, ext, bool) -> bool
// The game's look copier (0x141AD8E10, found 2026-12-09) puts a ped's worn items into a set, by mode: 0 the
// persistent ones (its body: skin, head, hair, and a story character's saved clothes), 1 the rest (what it wears),
// 2 both. People in the street are dressed with items the item database does not know, so mode 1 is how their clothes
// are told from their body.
constexpr const char* kCopyWorn = "_0xC4A66B60B1AB2291"; // (ped, handle) -> bool: mode 0, the persistent items
constexpr const char* kCopyAll = "_COPY_PED_OUTFIT_TO_COLLECTION|_0xB50C7619AE6B8700";  // (ped, handle) -> bool: mode 2, every worn item

PedKey PlayerPed() {
    HC_PERF("PlayerPed");   // (1.3.3) `perf`
    std::uint64_t r[4] = {};
    Call("PLAYER_PED_ID", {}, r);
    return {r[0], r[1]};
}

// The story character's ped, checked against the character's hash (a refused call can leave old cells).
PedKey CharPed(int c) {
    std::uint64_t r[4] = {}, p[4] = {}, i[4] = {}, h[4] = {};
    if (!Call("VI_GET_PERSISTENT_CHARACTER", {kCharHash[c]}, r) || !(r[0] || r[1])) return {0, 0};
    if (!Call("_GET_PERSCHAR_PED_INDEX", {r[0], r[1]}, p) || !(p[0] || p[1])) return {0, 0};
    if (!Call("_GET_PERSCHAR_INDEX_FROM_PED_INDEX", {p[0], p[1]}, i) || !(i[0] || i[1])) return {0, 0};
    if (!Call("VI_GET_PERSCHAR_CHARACTER_HASH", {i[0], i[1]}, h) || static_cast<std::uint32_t>(h[0]) != kCharHash[c]) return {0, 0};
    return {p[0], p[1]};
}

int CharOf(const PedKey& ped) {
    for (int c = 0; c < 2; ++c)
        if (ped.first && CharPed(c) == ped) return c;
    return -1;
}

// A ped that is still in the world and alive.
bool PedExists(const PedKey& p) {
    std::uint64_t r[4] = {};
    return p.first && Call("DOES_ENTITY_EXIST", {p.first, p.second}, r) && (r[0] & 0xFF);
}

bool PedAlive(const PedKey& p) {
    if (!PedExists(p)) return false;
    std::uint64_t r[4] = {};
    return !(Call("IS_ENTITY_DEAD", {p.first, p.second}, r) && (r[0] & 0xFF));
}

// ---------------------------------------------------------------- adults only
// The mod pairs, undresses and animates adults only. AdultPed is true only when all of these say so, and false when
// any of them cannot be asked (fail closed):
//  (a) IS_PED_HUMAN;
//  (b) the model's archetype: the game's model lookup (RVA 0xBF810, called only when its first bytes are the ones
//      expected) gives the archetype; a rig at +0x128 and bit 0 of the flags at +0x296 clear mark an adult model.
//      Adult-model check from Encrypted's pull request #8, adapted from viper-mods/mod-appearance-menu,
//      GPL-3.0-or-later. The flag is set on 9 of the game's 2,714 ped models (2026-12-13), named by VISE's ped
//      catalogue (VISE plugins/vise-menu/src/ped_catalog_data.hpp, from ACDevkit/Kerosene, MIT): rig 4B814698:
//      cs_tomas_kid, cs_tomas_toddler, cs_tomas_cousin_00, _01, _02, cs_rafanavarro; rig 26C2DCED: cs_tomas_baby;
//      and cs_kat_baby (FF2C0BAFF73F3582) and cs_kat (C109B0FCFA934AE2, a woman's rig, flags 03): the game's
//      children, and Kat. A second test, independent of the flag: those two children's rigs are refused by value
//      (kChildRigs), whatever the flag says. It can only refuse more;
//  (c) the game's own age filter, as pull request #8's hotcofvie_relationships.luau adult() asks it:
//      _DOES_VARIATION_FILTER_MATCH_PED(ped, filter), a 0x30-byte filter with i32 -1 at +0x08 and +0x10 and the age
//      class at +0x0C, matches a class from 2 to 5. A story character (Jason, Lucia) counts as passing (c).
//      What the game's code does with it (1.0.2.1, read 2026-12-13; no source names the classes): the native
//      (0x144BECCC0) turns +0x0C = 1..5 into one bit each (0x01..0x10, by its jump table at 0x14677149C) and any other
//      value into no constraint at all (so 0 and 6..9 match every ped); +0x08 is 0 / 1 (the ped's sex: bit 3 of its
//      byte +0x2B), +0x10 0..4. The ped's side (0x144EF63D0) is the u32 at +0x148 of the ped's component entry
//      (0x144E59150 on the ped's id at +0x9C), mapped by 0x144EF3290 to class v for v = 1..5 and to class 3 for any
//      other value. So the 2..5 test refuses only a ped whose value is 1, and a ped with no value in 1..5 passes it:
//      (b) carries the check for those. 40 adults seen 2026-12-13: classes 2, 3 and 4.
// When (b) and (c) disagree the answer is no, logged once per model. A model's archetype is kept for the session, a
// ped's answer for 10 s.
constexpr std::uintptr_t kRvaModelLookup = 0xBF810;
constexpr std::uint8_t kModelLookupHead[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xc9, 0x74,
                                             0x4b, 0x44, 0x8b, 0x15, 0xb4, 0x64, 0x61, 0x07};

struct AdultInfo {
    bool human = false;               // (a)
    bool archOk = false, archAdult = false;   // (b): the archetype was read; it says adult
    const char* archWhy = "";         // (b): what refused ("the flag", "a child's rig", ...; "" when it says adult)
    std::uint32_t rig = 0;
    std::uint8_t flags = 0;
    bool ageOk = false, ageAdult = false;     // (c): the filter answered every class asked; a class 2..5 matched
    int ageClass = -1;                // the class matched in 1..5, else the first that matched (-1: none)
    std::string classes;              // every class that matched, of those asked ("2", "2,3")
    bool story = false;               // Jason or Lucia: (c) counts as passed
    std::uint32_t model = 0;          // the model key's low 32 bits (as logged elsewhere)
    bool denied = false;              // `adultcheck deny` (tests): not an adult, whatever the checks say
    bool adult = false;
};

// `adultcheck deny` (core_debug.inl, tests): peds that answer not-adult until cleared, whatever the checks say, story
// characters included. It can only add refusals: the release check uses it to see every gate refuse.
std::set<PedKey> g_adultDenied;
std::set<std::uint32_t> g_adultDeniedModels;   // `adultcheck deny model <key>`: every ped of that model (a person not
                                               // made yet: the phone apps' meetups)

struct ArchetypeRead {
    std::uint64_t key = 0;   // the model it was read for (the refused list below)
    bool ok = false;
    std::uint32_t rig = 0;
    std::uint8_t flags = 0;
    std::uintptr_t arch = 0;   // the archetype (research: `adultcheck models` takes its class from it)
};
std::map<std::uint64_t, ArchetypeRead> g_archetypes;   // by model key

// The children's rigs (above, (b)): refused by value, whatever the archetype's flag says.
constexpr std::uint32_t kChildRigs[] = {0x4B814698u, 0x26C2DCEDu};

bool ChildRig(std::uint32_t rig) {
    for (std::uint32_t c : kChildRigs)
        if (rig == c) return true;
    return false;
}

// Which test of (b) refuses the archetype: "" when it says adult.
// (1.3.3, defence in depth; the lead's cross-check of 2026-12-16) Models refused by key whatever the game's data says:
// children's model names another mod's gate lists (modmee-character-editor's CHILD_MODELS, read as data) that are NOT in
// this game build (no archetype in 1.0.2.1: refused today as "the archetype was not read"), and cs_rauls_son, also not in
// it: should a later build add any of them without the children's flag or rig, it is still refused. The nine the game
// flags (cs_tomas_*, cs_rafanavarro, cs_kat, cs_kat_baby) are refused by the flag and the rig as before.
constexpr std::uint64_t kRefusedModels[] = {
    0xEA64BD339FBED457ull,   // cs_cousin_00
    0xABF0779886518A80ull,   // cs_cousin_01
    0x180F4A1FCBA671D1ull,   // cs_cousin_02
    0x1E0657D18FECFD68ull,   // cs_kats_kid
    0x6203A0911EC9ED9Full,   // cs_thomas_kid
    0x7A7C358777E165ACull,   // cs_thomas_toddler
    0xD10733BEEE09DDD1ull,   // cs_thomas_baby
    0x6F31987FFD4073CAull,   // cs_rafa
    0xEE4624AD49E2A916ull,   // cs_rauls_son
};
bool RefusedModel(std::uint64_t key) {
    for (std::uint64_t k : kRefusedModels)
        if (k == key) return true;
    return false;
}

const char* ArchetypeRefusal(const ArchetypeRead& a) {
    if (RefusedModel(a.key)) return "the refused list (a child's model name)";
    if (!a.ok) return "the archetype was not read";
    if (!a.rig) return "no rig";
    const bool flag = (a.flags & 1) != 0, child = ChildRig(a.rig);
    if (flag && child) return "the flag and a child's rig";
    if (flag) return "the flag";
    if (child) return "a child's rig";
    return "";
}

ArchetypeRead ModelArchetype(std::uint64_t model) {
    auto it = g_archetypes.find(model);
    if (it != g_archetypes.end()) return it->second;
    ArchetypeRead a;
    a.key = model;
    if (model && CodeIs(kRvaModelLookup, kModelLookupHead, sizeof(kModelLookupHead))) {
        using Lookup = std::uintptr_t (*)(std::uint64_t, std::uint32_t*, std::uint8_t);
        std::uint32_t id = 0;
        const std::uintptr_t arch = reinterpret_cast<Lookup>(g_base + kRvaModelLookup)(model, &id, 0);
        std::uint8_t flags = 1;
        a.ok = arch && ReadOk(reinterpret_cast<const void*>(arch + 0x128), &a.rig, sizeof(a.rig)) &&
               ReadOk(reinterpret_cast<const void*>(arch + 0x296), &flags, sizeof(flags));
        a.flags = flags;
        a.arch = arch;
    }
    if (g_archetypes.size() > 4096) g_archetypes.clear();
    g_archetypes[model] = a;
    return a;
}

// Every check for `p`; `allClasses`: ask the age filter classes 0..9 (the research lists), else 2..5 until one matches.
AdultInfo AdultCheck(const PedKey& p, bool allClasses) {
    HC_PERF("AdultCheck (a whole check)");   // (1.3.3) `perf`
    AdultInfo i;
    std::uint64_t r[4] = {};
    if (!p.first || !Call("IS_PED_HUMAN", {p.first, p.second}, r)) return i;
    i.human = (r[0] & 0xFF) != 0;
    if (!i.human) return i;
    std::uint64_t m[4] = {};
    if (!Call("GET_ENTITY_MODEL", {p.first, p.second}, m) || !m[0]) return i;
    i.model = static_cast<std::uint32_t>(m[0] & 0xFFFFFFFF);
    const ArchetypeRead a = ModelArchetype(m[0]);
    i.archOk = a.ok, i.rig = a.rig, i.flags = a.flags;
    i.archWhy = ArchetypeRefusal(a);
    i.archAdult = !*i.archWhy;
    i.story = CharOf(p) >= 0;
    i.ageOk = true;
    for (int cls = allClasses ? 0 : 2; cls <= (allClasses ? 9 : 5); ++cls) {
        alignas(16) std::uint8_t filter[0x30] = {};
        const std::int32_t any = -1;
        std::memcpy(filter + 0x08, &any, 4);
        std::memcpy(filter + 0x10, &any, 4);
        std::memcpy(filter + 0x0C, &cls, 4);
        std::uint64_t f[4] = {};
        if (!Call("_DOES_VARIATION_FILTER_MATCH_PED", {p.first, p.second, reinterpret_cast<std::uint64_t>(filter)}, f)) {
            i.ageOk = false;
            break;
        }
        if (!(f[0] & 0xFF)) continue;
        // every ped seen matches 0 and 6..9 as well (2026-12-13, 33 adults): the age class is the one matched in 1..5
        const bool inner = cls >= 1 && cls <= 5, haveInner = i.ageClass >= 1 && i.ageClass <= 5;
        if (i.ageClass < 0 || (inner && !haveInner)) i.ageClass = cls;
        i.classes += (i.classes.empty() ? "" : ",") + std::to_string(cls);
        if (cls >= 2 && cls <= 5) {
            i.ageAdult = true;
            if (!allClasses) break;
        }
    }
    const bool agePass = i.story || (i.ageOk && i.ageAdult);
    i.denied = g_adultDenied.count(p) != 0 || g_adultDeniedModels.count(i.model) != 0;
    i.adult = i.human && i.archOk && i.archAdult && agePass && !i.denied;
    if (i.archOk && i.ageOk && !i.story && i.archAdult != i.ageAdult) {   // (b) and (c) disagree: no, logged once per model
        static std::set<std::uint32_t> said;
        if (said.insert(i.model).second)
            Log("adult check: model %08X: the archetype says %s%s%s (flags %02X, rig %08X), the age filter %s (class %s): refused",
                i.model, i.archAdult ? "adult" : "not adult", i.archAdult ? "" : ": ", i.archWhy, i.flags, i.rig,
                i.ageAdult ? "adult" : "not adult", i.classes.empty() ? "none" : i.classes.c_str());
    }
    return i;
}

// (1.3.3, the performance review's safety point) A check is kept 10 s for the handle AND the model it was made for: on
// every ask the entity must still exist, be a human ped and have that model, else the whole check runs again (a handle
// the game hands to someone else within the 10 s is never taken for the person checked before)
struct AdultSeen {
    bool adult = false;
    DWORD at = 0;
    std::uint64_t model = 0;
};
std::map<PedKey, AdultSeen> g_adultSeen;
constexpr DWORD kAdultSeenMs = 10000;

// The cache's rule (pure): read(p, model) -> false when the entity is gone or not a human ped; check(p) the whole check
template <class Read, class Check>
bool AdultCached(std::map<PedKey, AdultSeen>& seen, const PedKey& p, DWORD now, Read read, Check check) {
    std::uint64_t model = 0;
    if (!read(p, model)) {
        seen.erase(p);
        return false;
    }
    auto it = seen.find(p);
    if (it != seen.end() && it->second.model == model && now - it->second.at < kAdultSeenMs) return it->second.adult;
    if (seen.size() > 1024) seen.clear();
    const bool adult = check(p);
    seen[p] = {adult, now, model};
    return adult;
}

bool AdultPed(const PedKey& p) {
    if (!p.first || g_adultDenied.count(p)) return false;
    auto read = [](const PedKey& q, std::uint64_t& model) {
        std::uint64_t m[4] = {}, h[4] = {};
        if (!PedExists(q) || !Call("GET_ENTITY_MODEL", {q.first, q.second}, m) || !m[0]) return false;
        if (!Call("IS_PED_HUMAN", {q.first, q.second}, h) || !(h[0] & 0xFF)) return false;
        model = m[0];
        return !g_adultDeniedModels.count(static_cast<std::uint32_t>(model));   // `adultcheck deny model`: refused
    };
    return AdultCached(g_adultSeen, p, GetTickCount(), read, [](const PedKey& q) { return AdultCheck(q, false).adult; });
}

// Research (`select list`, `select info`): "adult 1 (archetype flags 00, age class 3)", then what lies behind it: the
// rig, every age class 0..9 the filter matched, a story character, and a disagreement of (b) and (c).
std::string AdultLine(const PedKey& p, const AdultInfo* given = nullptr) {
    const AdultInfo i = given ? *given : AdultCheck(p, true);
    char flags[8] = "??", cls[16] = "?";
    if (i.archOk) std::snprintf(flags, sizeof flags, "%02X", i.flags);
    if (i.ageOk) std::snprintf(cls, sizeof cls, "%s", i.ageClass >= 0 ? std::to_string(i.ageClass).c_str() : "none");
    const bool disagree = i.archOk && i.ageOk && !i.story && i.archAdult != i.ageAdult;
    char b[320];
    if (i.denied) {
        std::snprintf(b, sizeof b, "adult 0 (denied by test) [archetype flags %s, age class %s]", flags, cls);
        return b;
    }
    const std::string arch = !i.archOk ? "unread" : i.archAdult ? "adult" : std::string("not adult (") + i.archWhy + ")";
    std::snprintf(b, sizeof b, "adult %d (archetype flags %s, age class %s) [rig %08X, archetype %s, age filter %s, classes %s%s%s]",
                  i.adult ? 1 : 0, flags, cls, i.rig, arch.c_str(),
                  !i.ageOk ? "failed" : i.ageAdult ? "adult" : "not adult", i.classes.empty() ? "none" : i.classes.c_str(),
                  i.story ? ", story character" : "", disagree ? ", DISAGREE" : "");
    return b;
}

void Status(const char* fmt, ...);   // core_clothing.inl

// A gate's refusal: `status` on the status line (at most once a second: some gates are asked every frame) and
// "adult check: refused model XXXXXXXX (<gate>): <which test>" in the log (once per model and gate in 30 s).
void AdultRefused(const PedKey& p, const char* gate, const char* status) {
    static DWORD lastStatus = 0;
    static std::map<std::pair<std::uint32_t, std::string>, DWORD> logged;
    const DWORD now = GetTickCount();
    std::uint64_t m[4] = {};
    const std::uint32_t model = p.first && Call("GET_ENTITY_MODEL", {p.first, p.second}, m) ? static_cast<std::uint32_t>(m[0]) : 0;
    auto key = std::make_pair(model, std::string(gate));
    auto it = logged.find(key);
    if (it == logged.end() || now - it->second > 30000) {
        logged[key] = now;
        const AdultInfo i = AdultCheck(p, false);
        const std::string why = i.denied ? "denied by test" : !i.human ? "not human (or not asked)" : !i.archAdult
            ? std::string("the archetype: ") + i.archWhy : !(i.story || (i.ageOk && i.ageAdult)) ? "the age filter" : "?";
        Log("adult check: refused model %08X (%s): %s", model, gate, why.c_str());
    }
    if (status && now - lastStatus > 1000) {
        lastStatus = now;
        Status("%s", status);
    }
}

// The ped chosen with "Select a ped" (core_select.inl): the partner of pairs and hot coffee, a target of the clothing
// tools and the animation player. {0, 0} when none, or when it has left the world or died, or is not an adult (a
// selection kept from before the adult check, or a reload's).
PedKey g_sel{0, 0};

PedKey Selected() {
    if (g_sel.first && !PedAlive(g_sel)) g_sel = {0, 0};
    if (g_sel.first && !AdultPed(g_sel)) {
        AdultRefused(g_sel, "selected", "Select: that person is not available");
        g_sel = {0, 0};
    }
    return g_sel;
}

// Clothing or body, and where it is worn: ITEMDATABASE_FILLOUT_ITEM_INFO (category = high half of the first
// qword, group = the u32 after it) and the category's slots. Cached per item.
struct ItemInfo {
    bool known = false, clothing = false;
    std::uint32_t category = 0;
    std::vector<std::uint32_t> slots;
};
std::unordered_map<std::uint32_t, ItemInfo> g_info;

const ItemInfo& Info(std::uint64_t key) {
    std::uint32_t item = static_cast<std::uint32_t>(key);
    auto it = g_info.find(item);
    if (it != g_info.end()) return it->second;
    ItemInfo inf;
    std::vector<std::uint8_t> buf(512, 0);
    std::uint64_t r[4] = {};
    if (Call("ITEMDATABASE_FILLOUT_ITEM_INFO", {item, reinterpret_cast<std::uint64_t>(buf.data()), 0}, r) && (r[0] & 0xFF)) {
        std::uint64_t q0;
        std::uint32_t group;
        std::memcpy(&q0, buf.data(), 8);
        std::memcpy(&group, buf.data() + 8, 4);
        inf.known = true;
        inf.category = static_cast<std::uint32_t>(q0 >> 32);
        inf.clothing = group == kGroupClothing;
        std::uint64_t n[4] = {};
        if (inf.clothing && Call("_ITEMDATABASE_GET_FITS_SLOT_COUNT", {inf.category, 0}, n) && n[0] > 0 && n[0] < 8) {
            for (std::uint64_t i = 0; i < n[0]; ++i) {
                std::vector<std::uint8_t> slot(256, 0);
                std::uint64_t ok[4] = {};
                if (Call("_ITEMDATABASE_GET_FITS_SLOT_INFO", {inf.category, i, reinterpret_cast<std::uint64_t>(slot.data()), 0}, ok) && (ok[0] & 0xFF)) {
                    std::uint32_t s;
                    std::memcpy(&s, slot.data(), 4);
                    inf.slots.push_back(s);
                }
            }
        }
    }
    return g_info[item] = inf;
}

bool InArea(const ItemInfo& inf, const Area& area) {
    for (std::uint32_t s : inf.slots)
        if (std::find(area.slots.begin(), area.slots.end(), s) != area.slots.end()) return true;
    return false;
}

std::string CategoryName(std::uint32_t cat);
std::string AreaName(const ItemInfo& inf) { return CategoryName(inf.category); }

// A ped's worn items as the look copier gives them in `native`'s mode (empty if it refuses).
Items CopyLook(const PedKey& ped, const char* native) {
    std::uint64_t r[4] = {}, ok[4] = {};
    if (!ped.first || !Call(kCreate, {}, r)) return {};
    std::uint32_t set = static_cast<std::uint32_t>(r[0]);
    Call(native, {ped.first, ped.second, set}, ok);
    Items v = ReadItems(set);
    Call(kRelease, {set}, r);
    return v;
}

// What the game keeps as the character's own items (mode 0): skin, hair, tattoos and the clothes the character was
// saved in. An item with no ITEMDATABASE entry is body when it is in there; else underwear on a story character
// (Jason's briefs, 0x44E21C90D2933533, are such an item), and on anyone else one of their clothes, unnamed (people
// in the street wear only such items).
Items PersistentOf(const PedKey& ped) { return CopyLook(ped, kCopyWorn); }

struct Body {
    Items items;        // the persistent items
    bool story = true;  // a story character
};

// Each ped's persistent items before our first change. After the mod has rebuilt a person's look, the game can stop
// counting some of their body items as persistent (2026-12-09: a woman's face broke when hot coffee took off two
// items "Everything" had kept), so those stay body for good.
std::map<PedKey, Items> g_firstBody;

Body BodyOf(const PedKey& ped) {
    Body b{PersistentOf(ped), CharOf(ped) >= 0};
    auto it = g_firstBody.find(ped);
    if (it != g_firstBody.end())
        for (std::uint64_t k : it->second)
            if (!HasItem(b.items, k)) b.items.push_back(k);
    return b;
}

enum class Kind { Body, Clothing, Underwear, Unnamed };

// Body components (skin, head, hair, tattoos and the like) by KLVS and Z-ROX's tables (third_party/zrox, GPL-3.0 with
// their attribution term): never taken off, whatever else is known of them (after encrypted studios' PR #5, which
// brought the tables over; its narrower test for unknown items is left out: the tables do not list every piece of a
// street person's clothes).
namespace body_details { std::uint32_t DetailKind(std::uint32_t item); }

Kind KindOf(std::uint64_t key, const Body& body) {
    if (body_details::DetailKind(static_cast<std::uint32_t>(key))) return Kind::Body;
    if (hcv_components::is_body(static_cast<std::uint32_t>(key))) return Kind::Body;
    const ItemInfo& inf = Info(key);
    if (inf.clothing) return Kind::Clothing;
    if (!inf.known && !body.items.empty() && !HasItem(body.items, key)) return body.story ? Kind::Underwear : Kind::Unnamed;
    return Kind::Body;
}

// (review 2026-12-15) A game function run under one of the game's locks, each step under its own guard: a fault in the
// work still lets the lock go (left held, the game's own code waiting on it would hang until the stall watchdog ends the
// game). A fault while taking the lock: the work is not run and nothing is let go. -1 a fault, else the work's result.
// Plain data only in here (a structured exception is caught).
using GameLockFn = void (*)(void*);
int LockedGuarded(GameLockFn lock, GameLockFn unlock, void* object, int (*work)(void*), void* ctx) {
    __try {
        lock(object);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    int result = -1;
    __try {
        result = work(ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = -1;
    }
    __try {
        unlock(object);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = -1;
    }
    return result;
}

// (org/registries) The commands (cmd.txt and the scripts' bridge): each registered by the module that owns it with
// HC_COMMAND("name", "its first line of use", handler) (plugin/commands/<module>.inl, or the module's own file);
// RunCommand (core_commands.inl) looks the name up, `help` lists the table. A name registered twice keeps the first
// (as the old if-else chain took the first match) and is kept in HcCommandTwice for the selftest.
using HcCommandFn = void (*)(std::string c, std::string arg, std::string line);
struct HcCommandEntry {
    HcCommandFn fn;
    const char* usage;
};
std::map<std::string, HcCommandEntry>& HcCommands() {
    static std::map<std::string, HcCommandEntry> all;
    return all;
}
std::vector<std::string>& HcCommandTwice() {
    static std::vector<std::string> twice;
    return twice;
}
struct HcCommandAdd {
    HcCommandAdd(const char* name, const char* usage, HcCommandFn fn) {
        if (!HcCommands().emplace(name, HcCommandEntry{fn, usage}).second) HcCommandTwice().push_back(name);
    }
};
#define HC_COMMAND_CAT2(a, b) a##b
#define HC_COMMAND_CAT(a, b) HC_COMMAND_CAT2(a, b)
#define HC_COMMAND(name, usage, fn) static const HcCommandAdd HC_COMMAND_CAT(kHcCommandAdd_, __COUNTER__){name, usage, fn};

// (org/registries) The saved options (hotcoffee_options.ini, core_frame.inl): each registered beside its variable with
// HC_OPTION("saved name", variable) (an int or a bool), kept by name (so written in name order). A name registered twice
// keeps the first and is kept in HcOptionTwice for the selftest.
struct HcOptionRef {
    const char* key;
    int* i;
    bool* b;
    int def = 0;   // (1.3.4, the lead's X2) its value at registration: the default (`option changed` lists those that differ)
};
std::map<std::string, HcOptionRef>& HcOptions() {
    static std::map<std::string, HcOptionRef> all;
    return all;
}
std::vector<std::string>& HcOptionTwice() {
    static std::vector<std::string> twice;
    return twice;
}
struct HcOptionAdd {
    HcOptionAdd(const char* key, int& v) { Add({key, &v, nullptr, v}); }
    HcOptionAdd(const char* key, bool& v) { Add({key, nullptr, &v, v ? 1 : 0}); }
    static void Add(const HcOptionRef& o) {
        if (!HcOptions().emplace(o.key, o).second) HcOptionTwice().push_back(o.key);
    }
};
#define HC_OPTION(key, var) static const HcOptionAdd HC_COMMAND_CAT(kHcOptionAdd_, __COUNTER__){key, var};

// (org/registries) The Hot coffee page's option rows and its Dev page's rows: each registered by the module that owns
// it with HC_PAGE_ROW(page, place, "label", [](hcv::ui::Page& page) { ... }) (plugin/rows/<module>.inl); HcMenu
// (core_hotcoffee.inl) adds them in the order of their places (today's rows 100, 200, ...: a new row takes a place
// between two). The row's code may hold commas anywhere (the macro takes it whole).
enum HcRowsPage { kHcRowsOptions = 0, kHcRowsDev = 1 };
using HcRowFn = void (*)(hcv::ui::Page& page);
struct HcRowEntry {
    int place;
    const char* label;
    HcRowFn fn;
};
std::vector<HcRowEntry>& HcRows(int page) {
    static std::vector<HcRowEntry> rows[2];
    return rows[page == kHcRowsDev ? 1 : 0];
}
struct HcRowAdd {
    HcRowAdd(int page, int place, const char* label, HcRowFn fn) {
        std::vector<HcRowEntry>& v = HcRows(page);
        const auto at = std::upper_bound(v.begin(), v.end(), place, [](int p, const HcRowEntry& e) { return p < e.place; });
        v.insert(at, HcRowEntry{place, label, fn});
    }
};
#define HC_PAGE_ROW(page, place, label, ...) static const HcRowAdd HC_COMMAND_CAT(kHcRowAdd_, __COUNTER__){page, place, label, __VA_ARGS__};
void HcAddRows(int page, hcv::ui::Page& to) {
    for (const HcRowEntry& r : HcRows(page)) r.fn(to);
}
