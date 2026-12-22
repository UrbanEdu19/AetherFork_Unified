// Part of hotcofvie_core.cpp: places. Finding the furniture a scene could be played on (beds, couches and sofas,
// chairs, benches) among the objects round the player, and where its top is.
//
// The object pool is read straight from memory, all read-only, with nothing made in the game (2026-12-10, from the code
// of 1.0.2.1, each fact checked against the code that uses it before it is trusted):
//   * the pool: qword_14ABBE2E8 (stored by 0x145AD8EC0, the "Object" pool config; ScriptHook VI's pool_objects), the
//     pool layout of ScriptHook VI's vi_ecs.h (items, stride, capacity, info flags);
//   * an object's matrix: rows at +0x40 (right), +0x50 (forward), +0x70 (position: x, y, z floats inside a 32 m
//     sector, the sector as two int16 in the fourth lane; GET_ENTITY_COORDS 0x1403501B0 / 0x144DC3790);
//     heading = atan2(+0x44, +0x54) (GET_ENTITY_HEADING 0x142084FA0);
//   * its model: [+0x20] -> u32 [+0x5C] -> the model table (0x144E929D0) -> archetype; [archetype+0x60] is
//     GET_ENTITY_MODEL's 64-bit key, [+0x30] / [+0x40] the box GET_MODEL_DIMENSIONS gives (0x1420A1740).
// NOT world_get_all(HCV_ENTITY_OBJECT): it makes a script reference for every object it lists, and the game's
// reference pool is small. 4,096 objects filled it and the game stopped on its pool-full check (0x140D3BB47) 60 ms
// later (crash 2026-12-10 20:05:53). It also took 5 s of natives in one tick.
// Natives still used, for a few objects only: GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(xyz, &z, &normal) (0x1419AFE80, two
// plain buffers): the surface under a point (a bed's mattress, not its headboard, which tops the model's box).
// Not used: GET_SCENARIO_POINTS_IN_AREA (the game's sit and lie points) builds a managed script array (a GC
// allocation, 0x140AEB590) and START_*_SHAPE_TEST registers its result with a manager: natives that build script
// objects crash the game when a plugin calls them.
// Model names: hcv\hotcofvie\prop_names.tsv (hash, name), made from the player's own archives by
// tools/prop_names.py; without it objects show their model key only.

// The names load on a worker thread (337,000 of them take a moment): none until it is done. setup.py installs the file
// last (after the mod, a few minutes later), so it is looked for every 5 s until it has been loaded.
std::unordered_map<std::uint32_t, std::string> g_propNames;
std::atomic<bool> g_propNamesReady{false}, g_propLoading{false};
std::thread g_propLoader;

void LoadPropNames() {
    std::ifstream f(g_dir + "prop_names.tsv");
    std::string line;
    while (std::getline(f, line)) {
        std::size_t t = line.find('	');
        if (t == std::string::npos || line[0] == '#') continue;
        g_propNames[static_cast<std::uint32_t>(std::strtoul(line.c_str(), nullptr, 16))] = Trim(line.substr(t + 1));
    }
    Log("places: %zu model names", g_propNames.size());
}

void PropNamesStart() {
    static DWORD lastLook = 0;
    if (g_propNamesReady || g_propLoading) return;
    if (lastLook && GetTickCount() - lastLook < 5000) return;
    lastLook = GetTickCount();
    if (g_propLoader.joinable()) g_propLoader.join();  // the last try, done (it found nothing)
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA((g_dir + "prop_names.tsv").c_str(), GetFileExInfoStandard, &a)) return;  // not made yet
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    auto ticks = [](const FILETIME& f) { return (static_cast<std::uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    // made or written in the last 3 s: maybe still being copied (setup's copy keeps the source's write time)
    if (ticks(now) - std::max(ticks(a.ftLastWriteTime), ticks(a.ftCreationTime)) < 30'000'000ull) return;
    g_propLoading = true;
    g_propLoader = std::thread([] {
        g_propNames.clear();
        LoadPropNames();
        g_propNamesReady = !g_propNames.empty();
        g_propLoading = false;
    });
}
bool PropNamesReady() { return g_propNamesReady; }
void PropNamesStop() {
    if (g_propLoader.joinable()) g_propLoader.join();
}

std::string PropName(std::uint32_t model) {
    if (!g_propNamesReady) return std::string();
    auto it = g_propNames.find(model);
    return it == g_propNames.end() ? std::string() : it->second;
}

// What kind of furniture a model name is: bed, sofa, bench, chair, or "": by the words of the name (split at '_'
// and digits), a word that is one of these or ends in one (armchair, sofabed), not one of the exceptions (as
// tools/prop_names.py counts them).
const char* FurnitureKind(const std::string& name) {
    static const char* const kNot[] = {"flowerbed", "seabed", "riverbed", "hotbed", "roadbed", "bedside", "bedroll", "bedroom", "bedding", "truckbed", "truckbeds", "flatbed", "flatbeds"};
    static const std::pair<const char*, std::vector<std::string>> kKinds[] = {
        {"bed", {"bed", "beds", "mattress", "futon"}}, {"sofa", {"sofa", "couch", "loveseat", "settee", "sectional"}},
        {"bench", {"bench", "pew"}}, {"chair", {"chair", "stool", "recliner", "lounger"}}};
    std::string n = Lower(name), word;
    for (std::size_t i = 0; i <= n.size(); ++i) {
        char ch = i < n.size() ? n[i] : '_';
        if (ch >= 'a' && ch <= 'z') { word += ch; continue; }
        if (!word.empty() && std::find(std::begin(kNot), std::end(kNot), word) == std::end(kNot))
            for (const auto& k : kKinds)
                for (const std::string& e : k.second)
                    if (word.size() >= e.size() && word.compare(word.size() - e.size(), e.size(), e) == 0) return k.first;
        word.clear();
    }
    return "";
}

struct Place {
    std::uintptr_t obj = 0;        // the game's object (read only)
    std::uintptr_t arch = 0;       // its model's archetype
    std::uint64_t model = 0;       // GET_ENTITY_MODEL's whole answer (the model key is 64-bit)
    std::uint32_t nameHash = 0;    // the hash its name was found by (0: none)
    std::string name, kind;
    Vec3f pos;
    float heading = 0.0f;          // degrees
    float dist = 0.0f;
    float min[3] = {}, max[3] = {};  // the model's box (its own axes)
    float top = 0.0f;              // the surface under its middle (world z), or the box's top
    bool topFound = false;
    bool marker = false;           // the game's interaction marker of a bed that is part of the room (see below)
};

namespace places {
constexpr std::uintptr_t kRvaPool = 0xABBE2E8, kRvaPoolStore = 0x5AD8F2C;  // mov [pool], rdi
constexpr std::uintptr_t kRvaModelBits = 0x76D5CC0, kRvaModelArr = 0x76D5C98, kRvaModelStride = 0x76D5CA0;
constexpr std::uintptr_t kRvaSectorConst = 0x6159C90;

template <class T> bool Rd(std::uintptr_t a, T& v) { return a && ReadOk(reinterpret_cast<const void*>(a), &v, sizeof(T)); }

// The rip-relative operand of the instruction at rva (opcode bytes op, then a disp32) points at want.
bool RipIs(std::uintptr_t rva, std::initializer_list<std::uint8_t> op, std::uintptr_t want) {
    std::uint8_t b[16];
    std::size_t n = op.size();
    if (!g_base || n + 4 > sizeof(b) || !ReadOk(reinterpret_cast<const void*>(g_base + rva), b, n + 4)) return false;
    if (!std::equal(op.begin(), op.end(), b)) return false;
    std::int32_t disp;
    std::memcpy(&disp, b + n, 4);
    return rva + n + 4 + static_cast<std::intptr_t>(disp) == want;
}

// The facts above, as this game's code has them; checked once.
bool CodeOk() {
    static int ok = -1;
    if (ok >= 0) return ok == 1;
    static const std::uint8_t kPos[] = {0xC5, 0xF8, 0x28, 0x40, 0x70};                                   // 0x1403501D6
    static const std::uint8_t kHeading[] = {0xC5, 0xFA, 0x10, 0x40, 0x44, 0xC5, 0xFA, 0x10, 0x48, 0x54};  // 0x142084FB0
    static const std::uint8_t kBox[] = {0xC5, 0xF8, 0x28, 0x40, 0x30, 0xC5, 0xF8, 0x29, 0x07, 0xC5, 0xF8, 0x28, 0x40, 0x40};  // 0x1420A175B
    static const std::uint8_t kModel[] = {0x48, 0x8B, 0x40, 0x20, 0x48, 0x85, 0xC0, 0x74, 0x16, 0x8B, 0x48, 0x5C};  // 0x140C51659
    static const std::uint8_t kModelKey[] = {0x48, 0x8B, 0x40, 0x60};                                    // 0x140C5166F
    static const std::uint8_t kModelAt[] = {0x81, 0xE1, 0xFF, 0xFF, 0x3F, 0x00, 0x81, 0xF9, 0xFF, 0xFF, 0x3F, 0x00, 0x74, 0x3B};  // 0x144E929D0
    float sector[4] = {};
    bool good = CodeIs(0x3501D6, kPos, sizeof(kPos)) && CodeIs(0x2084FB0, kHeading, sizeof(kHeading)) &&
                CodeIs(0x20A175B, kBox, sizeof(kBox)) && CodeIs(0xC51659, kModel, sizeof(kModel)) &&
                CodeIs(0xC5166F, kModelKey, sizeof(kModelKey)) && CodeIs(0x4E929D0, kModelAt, sizeof(kModelAt)) &&
                RipIs(0x5AD8F2C, {0x48, 0x89, 0x3D}, kRvaPool) &&               // mov [pool], rdi
                RipIs(0x4E929DE, {0x48, 0x8B, 0x05}, kRvaModelBits) &&          // mov rax, [bits]
                RipIs(0x4E929F6, {0x48, 0x8B, 0x05}, kRvaModelArr) &&           // mov rax, [array]
                RipIs(0x4E92A0D, {0x0F, 0xAF, 0x0D}, kRvaModelStride) &&        // imul ecx, [stride]
                RipIs(0x4DC37A6, {0xC4, 0xE2, 0x79, 0x98, 0x0D}, kRvaSectorConst) &&  // vfmadd132ps xmm1, xmm0, [(32, 32, 0, 0)]
                ReadOk(reinterpret_cast<const void*>(g_base + kRvaSectorConst), sector, sizeof(sector)) &&
                sector[0] == 32.0f && sector[1] == 32.0f && sector[2] == 0.0f;
    ok = good ? 1 : 0;
    if (!good) Log("places: the game's code is not as studied; no furniture search");
    return good;
}

// The model table (0x144E929D0): index -> archetype, or 0.
std::uintptr_t ModelAt(std::uint32_t index) {
    index &= 0x3FFFFF;
    if (index == 0x3FFFFF) return 0;
    std::uint64_t bits = 0, arr = 0, arch = 0;
    std::uint32_t stride = 0;
    std::uint8_t b = 0;
    if (!Rd(g_base + kRvaModelBits, bits) || !Rd(g_base + kRvaModelArr, arr) || !Rd(g_base + kRvaModelStride, stride)) return 0;
    if (!bits || !arr || !Rd(bits + (index >> 3), b) || !((b >> (index & 7)) & 1)) return 0;
    if (!Rd(arr + static_cast<std::uint32_t>(index * stride), arch) || !LooksLikePointer(arch)) return 0;
    return arch;
}

// An object's position (world), from its matrix's position row.
bool PositionOf(std::uintptr_t obj, Vec3f& v) {
    struct { float x, y, z; std::int16_t sx, sy; } row;
    if (!ReadOk(reinterpret_cast<const void*>(obj + 0x70), &row, sizeof(row))) return false;
    v = {row.x + 32.0f * row.sx, row.y + 32.0f * row.sy, row.z};
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// The live objects of the pool, the engine's own walk (vi_ecs.h LiveItems): every index below the capacity whose
// info has the required flags.
std::vector<std::uintptr_t> LiveObjects() {
    std::vector<std::uintptr_t> out;
    std::uint64_t pool = 0, base = 0, info = 0;
    std::uint32_t stride = 0, cap = 0, need = 0;
    if (!Rd(g_base + kRvaPool, pool) || !LooksLikePointer(pool)) return out;
    if (!Rd(pool + 0x0, base) || !Rd(pool + 0x8, stride) || !Rd(pool + 0xC, cap) || !Rd(pool + 0x28, info) || !Rd(pool + 0x30, need)) return out;
    if (!LooksLikePointer(base) || !LooksLikePointer(info) || stride < 0x80 || stride > 0x10000 || cap == 0 || cap > 200000) return out;
    std::vector<std::uint32_t> flags(cap);
    if (!ReadOk(reinterpret_cast<const void*>(info), flags.data(), 4ull * cap)) return out;
    for (std::uint32_t i = 0; i < cap; ++i)
        if ((need & ~flags[i]) == 0) out.push_back(static_cast<std::uintptr_t>(base + std::uint64_t{stride} * i));
    return out;
}
}  // namespace places

// The objects within `radius` m of the player, nearest first (at most `most`; furniture only: those with a kind):
// read from the pool, no natives but the surface probe (one per object kept).
std::vector<Place> ScanPlaces(float radius, int most = 64, bool furnitureOnly = false) {
    std::vector<Place> out;
    if (!places::CodeOk()) return out;
    Vec3f me;
    float h = 0;
    if (!PosOf(PlayerPed(), me, h)) return out;
    const float d2r = 0.0174532925f;
    for (std::uintptr_t obj : places::LiveObjects()) {
        Place p;
        if (!places::PositionOf(obj, p.pos)) continue;
        float dx = p.pos.x - me.x, dy = p.pos.y - me.y, dz = p.pos.z - me.z;
        p.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!(p.dist <= radius)) continue;
        p.obj = obj;
        std::uint64_t comp = 0;
        std::uint32_t index = 0x3FFFFF;
        if (places::Rd(p.obj + 0x20, comp) && LooksLikePointer(comp) && places::Rd(comp + 0x5C, index)) p.arch = places::ModelAt(index);
        if (p.arch && places::Rd(p.arch + 0x68, p.nameHash)) p.name = PropName(p.nameHash);  // the name's hash
        p.kind = FurnitureKind(p.name);
        if (furnitureOnly && p.kind.empty()) continue;
        out.push_back(p);
    }
    std::sort(out.begin(), out.end(), [](const Place& x, const Place& y) { return x.dist < y.dist; });
    if (static_cast<int>(out.size()) > most) out.resize(static_cast<std::size_t>(most));
    for (Place& p : out) {
        float m44 = 0, m54 = 1;
        places::Rd(p.obj + 0x44, m44), places::Rd(p.obj + 0x54, m54);
        float hr = std::atan2(m44, m54);
        p.heading = std::fmod(hr / d2r + 720.0f, 360.0f);
        if (p.arch) {
            alignas(16) float box[8] = {};
            places::Rd(p.arch + 0x60, p.model);
            if (ReadOk(reinterpret_cast<const void*>(p.arch + 0x30), box, sizeof(box)))
                for (int k = 0; k < 3; ++k)
                    p.min[k] = std::isfinite(box[k]) ? box[k] : 0.0f, p.max[k] = std::isfinite(box[4 + k]) ? box[4 + k] : 0.0f;
        }
        if (p.name.find("_code_ib_bed") != std::string::npos) {
            // prop_am_code_ib_bed_*: a bed built into the room (the map, not an object) has an 8 cm marker at the
            // middle of its mattress, its forward toward the pillows (2026-12-10, the apartment's bed: pillows 1 m
            // along it). Taken as a 1.6 x 2 m bed whose surface is the marker.
            p.marker = true;
            p.min[0] = -0.8f, p.max[0] = 0.8f, p.min[1] = -1.0f, p.max[1] = 1.0f, p.min[2] = 0.0f, p.max[2] = 0.0f;
            p.top = p.pos.z;
            p.topFound = true;
            continue;
        }
        p.top = p.pos.z + p.max[2];
        // the surface under the box's middle, from just over its top
        float lx = (p.min[0] + p.max[0]) / 2, ly = (p.min[1] + p.max[1]) / 2;
        float c = std::cos(p.heading * d2r), s = std::sin(p.heading * d2r);
        Vec3f mid{p.pos.x + lx * c - ly * s, p.pos.y + lx * s + ly * c, p.top + 0.3f};
        alignas(16) float z[4] = {}, nrm[8] = {};
        std::uint64_t r[4] = {};
        std::uint64_t xy = hcv_f2u(mid.x) | (static_cast<std::uint64_t>(hcv_f2u(mid.y)) << 32);
        if (Call("GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", {xy, hcv_f2u(mid.z), reinterpret_cast<std::uint64_t>(z), reinterpret_cast<std::uint64_t>(nrm)}, r) &&
            (r[0] & 0xFF) && std::isfinite(z[0]) && z[0] > p.pos.z + p.min[2] + 0.15f && z[0] < p.top + 0.31f) {
            p.top = z[0];
            p.topFound = true;
        } else if (!p.kind.empty()) {
            // the probe sees the map, not props: it gave the floor under it. Seats are about 0.45 m up, a bed's
            // mattress about 0.55 m (the box's top is its back or headboard).
            float seat = p.kind == "bed" ? 0.55f : 0.45f;
            p.top = p.pos.z + std::min(p.max[2], seat);
        }
    }
    return out;
}

// Where a model's name sits in its archetype: every u32 of the first 0x200 bytes looked up in the name table (a
// study aid for objscan: the model key's halves are not the names' hashes in this build).
void ProbeArchetypeNames(const std::vector<Place>& list) {
    std::map<int, int> hits;
    std::map<int, std::string> example;
    int looked = 0;
    for (const Place& p : list) {
        if (!p.arch) continue;
        std::uint32_t w[0x80] = {};
        if (!ReadOk(reinterpret_cast<const void*>(p.arch), w, sizeof(w))) continue;
        ++looked;
        for (int i = 0; i < 0x80; ++i) {
            std::string n = w[i] ? PropName(w[i]) : std::string();
            if (n.empty()) continue;
            ++hits[i * 4];
            if (!example.count(i * 4)) example[i * 4] = n;
            if (looked <= 8) Log("objscan names: %016llX +0x%03X %s", static_cast<unsigned long long>(p.model), i * 4, n.c_str());
        }
    }
    Log("objscan names: %d archetype(s) looked through; %zu offset(s) hold a known name hash", looked, hits.size());
    for (const auto& h : hits) Log("objscan names: +0x%03X in %d of %d (e.g. %s)", h.first, h.second, looked, example[h.first].c_str());
}

// objscan [radius] [text]: log the objects round the player (furniture first when names are known)
void ObjScanCommand(const std::string& arg) {
    std::istringstream is(arg);
    float radius = 6.0f;
    std::string filter;
    is >> radius >> filter;
    filter = Lower(filter);
    std::vector<Place> list = ScanPlaces(std::clamp(radius, 0.5f, 60.0f), 60);
    int shown = 0;
    Vec3f me;
    float myH = 0;
    PosOf(PlayerPed(), me, myH);
    Log("objscan: %zu object(s) within %.1f m (player at %.2f %.2f %.2f, heading %.0f)", list.size(), radius, me.x, me.y, me.z, myH);
    for (const Place& p : list) {
        if (!filter.empty() && Lower(p.name + " " + p.kind).find(filter) == std::string::npos) continue;
        Log("objscan: %5.2f m  %016llX %-40s %-5s at %.2f %.2f %.2f  heading %5.1f  box %.2f..%.2f x %.2f..%.2f x %.2f..%.2f  top %.2f (%s)",
            p.dist, static_cast<unsigned long long>(p.model), p.name.empty() ? "?" : p.name.c_str(), p.kind.c_str(), p.pos.x, p.pos.y, p.pos.z, p.heading, p.min[0], p.max[0],
            p.min[1], p.max[1], p.min[2], p.max[2], p.top, p.topFound ? "surface" : p.kind.empty() ? "box" : "usual seat");
        if (++shown >= 60) break;
    }
    ProbeArchetypeNames(list);
}

// The origin a built scene plays from to lie on the nearest furniture of a kind (where: 1 bed, 2 sofa, 3 bench, 4 any):
// its middle (the scene's middle is 0.75 m in front of the origin) on the furniture's middle, the bodies' line (the
// origin's left-right; heads to its left) along the furniture's long side, heads toward its +x / +y end (flip: the
// other), the floor (1 m under the origin) at its surface.
float g_placeLift = 1.0f;  // the origin's height over the furniture's surface (the scene's floor is 1 m under it)

// A room's bed marker is one sleeper's spot, not the bed's middle (the apartment's: the pillows 0.35 m to its left).
// The pillows (objects named *pillow*) 0.2..1.5 m ahead of it give the middle across the bed: their mean sideways
// offset (along its right, (cos h, sin h)), or 0 when there are none.
float PillowsSideways(const Place& p) {
    const float d2r = 0.0174532925f;
    float c = std::cos(p.heading * d2r), s = std::sin(p.heading * d2r), sum = 0.0f;
    int n = 0;
    for (std::uintptr_t obj : places::LiveObjects()) {
        Vec3f v;
        if (!places::PositionOf(obj, v)) continue;
        float dx = v.x - p.pos.x, dy = v.y - p.pos.y;
        if (dx * dx + dy * dy > 2.25f || std::fabs(v.z - p.pos.z) > 0.8f) continue;
        float ahead = -dx * s + dy * c, side = dx * c + dy * s;  // along forward (-sin h, cos h) and right
        if (ahead < 0.2f || ahead > 1.5f || std::fabs(side) > 1.0f) continue;
        std::uint64_t comp = 0;
        std::uint32_t index = 0x3FFFFF, hash = 0;
        std::uintptr_t arch = 0;
        if (places::Rd(obj + 0x20, comp) && LooksLikePointer(comp) && places::Rd(comp + 0x5C, index)) arch = places::ModelAt(index);
        if (!arch || !places::Rd(arch + 0x68, hash) || Lower(PropName(hash)).find("pillow") == std::string::npos) continue;
        sum += side;
        ++n;
    }
    return n ? std::clamp(sum / n, -0.5f, 0.5f) : 0.0f;
}

// The objects within `radius` of a point as boxes (position, heading, model box): the camera's sight lines. Memory
// reads only (no probes): cheap enough once a shot.
std::vector<ObjBox> NearbyBoxes(const Vec3f& at, float radius) {
    std::vector<ObjBox> out;
    if (!places::CodeOk()) return out;
    for (std::uintptr_t obj : places::LiveObjects()) {
        ObjBox b;
        if (!places::PositionOf(obj, b.pos)) continue;
        float dx = b.pos.x - at.x, dy = b.pos.y - at.y, dz = b.pos.z - at.z;
        if (!(dx * dx + dy * dy + dz * dz <= radius * radius)) continue;
        float m44 = 0, m54 = 1;
        places::Rd(obj + 0x44, m44), places::Rd(obj + 0x54, m54);
        float hr = std::atan2(m44, m54);
        b.c = std::cos(hr), b.s = std::sin(hr);
        std::uint64_t comp = 0;
        std::uint32_t index = 0x3FFFFF;
        std::uintptr_t arch = 0;
        if (places::Rd(obj + 0x20, comp) && LooksLikePointer(comp) && places::Rd(comp + 0x5C, index)) arch = places::ModelAt(index);
        alignas(16) float box[8] = {};
        if (!arch || !ReadOk(reinterpret_cast<const void*>(arch + 0x30), box, sizeof(box))) continue;
        bool ok = true;
        for (int k = 0; k < 3; ++k) {
            if (!std::isfinite(box[k]) || !std::isfinite(box[4 + k]) || box[4 + k] < box[k]) ok = false;
            b.min[k] = box[k], b.max[k] = box[4 + k];
        }
        if (ok) out.push_back(b);
        if (out.size() >= 200) break;
    }
    return out;
}

// Lying on it (a scene that is not an edge scene): long enough for the pair along it and, with a back, deep enough for
// them in front of it. 2026-12-12 in the pool lobby: a one-seat sofa (prop_am_sofa_02a_1s, 1.26 m long) put his head
// in its armrest; a bench with a back against the wall (prop_am_bench_wood_03a, 1.82 x 0.59 m, 1.01 m high) put the
// pair in the wall behind it. A room bed's marker has no size: it fits.
constexpr float kLieLongSofa = 2.0f;    // between a sofa's armrests
constexpr float kLieLong = 1.75f;       // a bench, a bed
constexpr float kLieDeepBacked = 0.75f; // in front of a back: the seat a lying pair needs
constexpr float kBackedHeight = 0.7f;   // a box this high over its seat's floor has a back (a bench's; sofas all have one)

bool HcBacked(const Place& p) {
    return !p.marker && p.kind != "bed" && (p.kind == "sofa" || p.max[2] - p.min[2] > kBackedHeight);
}

bool HcFitsLying(const Place& p) {
    if (p.marker) return true;
    float a = p.max[0] - p.min[0], b = p.max[1] - p.min[1];
    if (std::max(a, b) < (p.kind == "sofa" ? kLieLongSofa : kLieLong)) return false;
    return !HcBacked(p) || std::min(a, b) >= kLieDeepBacked;
}

// Something standing on a sofa's or bench's seat where a lying pair would be (2026-12-13, the pool lobby: a side table,
// prop_am_table_side_13a, stands on the left of the 3-seat sofa and the pair lay through it): another object whose
// box reaches 0.3 m over the seat inside its ends, 10 cm in from its edges and ends. Cushions and small things (under
// 12 cm across) are left out, and so is anything over 1.5 m tall: a lamp, a plant, a curtain or a frame standing
// behind or beside it (2026-12-13, the apartment's 3-seat sofa: a 2.34 m object over its back sent the scene to the
// floor). Beds are not checked (their pillows are props). -> what it is, or "".
std::string HcSeatBlocked(const Place& p) {
    if (p.marker || p.kind == "bed") return "";
    const float d2r = 0.0174532925f;
    float c = std::cos(p.heading * d2r), s = std::sin(p.heading * d2r);
    float x0 = p.min[0] + 0.1f, x1 = p.max[0] - 0.1f, y0 = p.min[1] + 0.1f, y1 = p.max[1] - 0.1f;
    float reach = std::max(p.max[0] - p.min[0], p.max[1] - p.min[1]);
    for (const ObjBox& b : NearbyBoxes(p.pos, reach)) {
        if (std::fabs(b.pos.x - p.pos.x) < 0.05f && std::fabs(b.pos.y - p.pos.y) < 0.05f && std::fabs(b.max[0] - p.max[0]) < 0.01f)
            continue;   // the furniture itself
        if (b.max[0] - b.min[0] < 0.12f && b.max[1] - b.min[1] < 0.12f) continue;
        float top = b.pos.z + b.max[2], bottom = b.pos.z + b.min[2];
        if (top < p.top + 0.3f || bottom > p.top + 0.6f) continue;   // under the seat's top, or above the lying pair
        if (top - bottom > 1.5f) continue;                           // standing on the floor beside or behind it
        float lx0 = 1e9f, lx1 = -1e9f, ly0 = 1e9f, ly1 = -1e9f;
        for (int k = 0; k < 4; ++k) {
            float ox = (k & 1) ? b.max[0] : b.min[0], oy = (k & 2) ? b.max[1] : b.min[1];
            float wx = b.pos.x + ox * b.c - oy * b.s, wy = b.pos.y + ox * b.s + oy * b.c;   // the corner in the world
            float dx = wx - p.pos.x, dy = wy - p.pos.y;
            float lx = dx * c + dy * s, ly = -dx * s + dy * c;                              // in the furniture's axes
            lx0 = std::min(lx0, lx), lx1 = std::max(lx1, lx), ly0 = std::min(ly0, ly), ly1 = std::max(ly1, ly);
        }
        if (std::min(lx1, x1) - std::max(lx0, x0) < 0.1f || std::min(ly1, y1) - std::max(ly0, y0) < 0.1f) continue;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "an object %.2f m high at %.2f %.2f", top - bottom, b.pos.x, b.pos.y);
        return buf;
    }
    return "";
}

// Furniture counts only on the player's own floor: its surface from kPlaceBelow under to kPlaceAbove over the player's
// feet (a standing ped's root is 1.03 m up; on a bed, or lying on it, the player is still inside that band). By
// distance alone the nearest sofa from a bedroom was the one in the room below (6.0 m off, 4.2 m lower, 2026-12-13:
// the scene played downstairs), and from that room the nearest bed was the bedroom's above.
constexpr float kPlaceBelow = 0.6f, kPlaceAbove = 1.8f;

bool PlaceOnFloor(float top, float feet) { return top >= feet - kPlaceBelow && top <= feet + kPlaceAbove; }

// The nearest furniture of a kind (where: 1 bed, 2 sofa, 3 bench, 4 any) within kPlaceRadius m, on the player's floor
// (PlaceOnFloor); `lying`: only what a lying pair fits on (HcFitsLying, nothing on its seat), the next one when the
// nearest does not do.
bool HcNearestPlace(int where, Place& out, bool lying = false) {
    static const char* const kKind[] = {"", "bed", "sofa", "bench", ""};
    std::vector<Place> list = ScanPlaces(kPlaceRadius, 16, true);  // furniture only: a room's clutter would crowd it out
    Vec3f me;
    float mh = 0;
    const bool haveMe = PosOf(PlayerPed(), me, mh);
    const float feet = me.z - 1.03f;
    for (const Place& p : list) {
        bool fits = where == 4 ? (p.kind == "bed" || p.kind == "sofa" || p.kind == "bench") : p.kind == kKind[where];
        if (!fits) continue;
        if (haveMe && !PlaceOnFloor(p.top, feet)) {
            Log("places: %s %s, %.1f m away, is on another floor (its surface %.1f m %s the player's feet): passed over", p.kind.c_str(),
                p.name.c_str(), p.dist, std::fabs(p.top - feet), p.top > feet ? "over" : "under");
            continue;
        }
        if (lying && !HcFitsLying(p)) {
            Log("places: %s %s (%.2f x %.2f m) is too small to lie on: passed over", p.kind.c_str(), p.name.c_str(),
                std::max(p.max[0] - p.min[0], p.max[1] - p.min[1]), std::min(p.max[0] - p.min[0], p.max[1] - p.min[1]));
            continue;
        }
        if (lying) {
            std::string on = HcSeatBlocked(p);
            if (!on.empty()) {
                Log("places: %s %s has %s on its seat: passed over", p.kind.c_str(), p.name.c_str(), on.c_str());
                continue;
            }
        }
        out = p;
        return true;  // nearest first
    }
    return false;
}

// The open front of furniture with a back, as a way across it (world, unit): away from the model's pivot when its box
// sits to one side of it (the sofas' pivot is at the back: prop_am_sofa_02a_3s's box is -1.02..0.02 deep), else
// toward the player (who stands in front of it, as the edge scenes take it).
void HcFrontOf(const Place& p, const Vec3f& mid, const Vec3f& me, float& fx, float& fy, const char*& how) {
    const float d2r = 0.0174532925f;
    float c = std::cos(p.heading * d2r), s = std::sin(p.heading * d2r);
    bool alongX = p.max[0] - p.min[0] >= p.max[1] - p.min[1];
    int k = alongX ? 1 : 0;   // the axis across it
    float lo = p.min[k], hi = p.max[k], m = (lo + hi) / 2.0f;
    float ax = alongX ? -s : c, ay = alongX ? c : s;   // that axis in the world (the object's forward, or right)
    if (std::fabs(m) > 0.3f * (hi - lo)) {
        fx = m > 0 ? ax : -ax, fy = m > 0 ? ay : -ay;
        how = "away from its back";
    } else {
        fx = ax, fy = ay;
        if ((me.x - mid.x) * fx + (me.y - mid.y) * fy < 0.0f) fx = -fx, fy = -fy;
        how = "toward the player";
    }
}

// Lying on furniture with a back (the geometry alone, selftested): the pair's line (ux, uy) turned so the scene's near
// side (the origin's back, -forward = (-uy, ux); its camera's 90 degrees, Spooning's faces) is the open front (fx, fy)
// (it was the backrest: the camera had to mirror, Spooning faced the back), and the middle moved onto the seat, off
// the back: half of the depth past kLieDeepBacked.
void HcLieOnBacked(float fx, float fy, float depth, Vec3f& mid, float& ux, float& uy) {
    if (uy * fx - ux * fy > 0.0f) ux = -ux, uy = -uy;   // forward = (uy, -ux) pointed at the front: the other end
    float shift = std::max(0.0f, depth - kLieDeepBacked) / 2.0f;
    mid.x += fx * shift, mid.y += fy * shift;
}

// Its surface's middle (world, at the surface; a room bed's across by its pillows), its long side's way toward its
// head end (ux, uy) and its depth across (0 for a room bed's marker, which has no size).
void HcPlaceAxes(const Place& p, Vec3f& mid, float& ux, float& uy, float& depth, float& across) {
    const float d2r = 0.0174532925f;
    float c = std::cos(p.heading * d2r), s = std::sin(p.heading * d2r);
    float lx = (p.min[0] + p.max[0]) / 2, ly = (p.min[1] + p.max[1]) / 2;
    across = p.marker ? PillowsSideways(p) : 0.0f;
    lx += across;
    mid = {p.pos.x + lx * c - ly * s, p.pos.y + lx * s + ly * c, p.top};
    bool alongX = p.max[0] - p.min[0] >= p.max[1] - p.min[1];
    ux = alongX ? c : -s, uy = alongX ? s : c;
    depth = p.marker ? 0.0f : alongX ? p.max[1] - p.min[1] : p.max[0] - p.min[0];
}

// The surface's height over the floor under it: the box's for an object, the map's floor under the player for a
// room bed (who stands by it).
// A room bed's rise as measured with the player beside it, by its place (10 cm): a scene that ended on it leaves the
// player standing on it (HcLiftState), where the ground under them is the mattress.
std::map<std::pair<long, long>, float> g_placeRiseKnown;
constexpr float kRoomBedRise = 0.62f;  // a room bed not measured yet, the player on it (the apartment's: 0.66 m)

float HcPlaceRise(const Place& p) {
    if (!p.marker) return p.top - (p.pos.z + p.min[2]);
    Vec3f me;
    float mh = 0;
    alignas(16) float z[4] = {}, nrm[8] = {};
    std::uint64_t r[4] = {};
    if (!PosOf(PlayerPed(), me, mh)) return 0.0f;
    const auto key = std::make_pair(std::lround(p.pos.x * 10.0f), std::lround(p.pos.y * 10.0f));
    std::uint64_t xy = hcv_f2u(me.x) | (static_cast<std::uint64_t>(hcv_f2u(me.y)) << 32);
    if (Call("GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", {xy, hcv_f2u(me.z), reinterpret_cast<std::uint64_t>(z), reinterpret_cast<std::uint64_t>(nrm)}, r) &&
        (r[0] & 0xFF) && std::isfinite(z[0]) && z[0] > p.top - 1.5f) {
        if (z[0] < p.top - 0.25f) return g_placeRiseKnown[key] = p.top - z[0];
        if (z[0] < p.top + 0.3f) {  // on it
            auto it = g_placeRiseKnown.find(key);
            float rise = it != g_placeRiseKnown.end() ? it->second : kRoomBedRise;
            Log("places: the player stands on the bed: its surface taken as %.2f m above the floor (%s)", rise,
                it != g_placeRiseKnown.end() ? "as measured beside it" : "not measured yet: a usual bed's");
            return rise;
        }
    }
    // the probe gave nothing: the player's own floor, when they stand by it (a standing ped's root is ~1.03 m up);
    // from another floor that read 1.2 m (2026-12-13: a scene started from the lobby below put the pair 0.54 m over
    // the apartment's bed), so else what was measured, or a usual bed's
    float floorRise = p.top - (me.z - 1.03f);
    if (floorRise > 0.3f && floorRise < 1.1f) return floorRise;
    auto it = g_placeRiseKnown.find(key);
    float rise = it != g_placeRiseKnown.end() ? it->second : kRoomBedRise;
    Log("places: the player is not by the bed (its top %.1f m over their floor): its surface taken as %.2f m above the floor (%s)",
        floorRise, rise, it != g_placeRiseKnown.end() ? "as measured beside it" : "a usual bed's");
    return rise;
}

std::string HcPlaceText(const Place& p, float across) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s %s (%016llX), %.1f m away, surface %.2f m above the floor (%s)", p.kind.c_str(),
                  p.name.c_str(), static_cast<unsigned long long>(p.model), p.dist, g_placeRise,
                  p.marker ? (across != 0.0f ? "the room's bed, by its marker and pillows" : "the room's bed, by its marker")
                           : p.topFound ? "measured" : "a usual seat");
    return buf;
}

bool HcPlaceOrigin(int where, bool flip, Vec3f& pos, float& heading, std::string& what) {
    Place p;
    if (!HcNearestPlace(where, p, true)) return false;
    const float d2r = 0.0174532925f;
    Vec3f mid;
    float ux, uy, depth, across;
    HcPlaceAxes(p, mid, ux, uy, depth, across);
    const char* front = nullptr;
    if (HcBacked(p)) {
        Vec3f me;
        float mh = 0.0f;
        PosOf(PlayerPed(), me, mh);
        float fx = 0.0f, fy = 0.0f;
        HcFrontOf(p, mid, me, fx, fy, front);
        HcLieOnBacked(fx, fy, depth, mid, ux, uy);
    }
    if (flip) ux = -ux, uy = -uy;
    // the origin's left, (-cos h, -sin h), along the long side
    float h = std::atan2(-uy, -ux);
    heading = std::fmod(h / d2r + 720.0f, 360.0f);
    g_placeRise = HcPlaceRise(p);
    pos = {mid.x + std::sin(h) * 0.75f, mid.y - std::cos(h) * 0.75f, p.top + g_placeLift};
    what = HcPlaceText(p, across);
    if (front) what += std::string(", facing its open front (") + front + ")";
    return true;
}

// Edge scenes (hotcoffee.ini: edge = <top> <y>; sitting on the edge, lying across it with the hips at it, bent over
// it): the pair stays on the floor in front of the furniture. The scene's edge line, y m in front of its origin, goes
// on the furniture's front edge (its long side nearest the player; flip: the other one), at the side's middle; the
// origin stands on the floor y m out from it, facing the furniture. A room bed's marker has no size: its half width
// is g_edgeHalfBed. `hcedge <half bed width> [<in>]` changes it and moves the edge line `in` m into the furniture.
float g_edgeHalfBed = 0.78f, g_edgeIn = 0.0f;

// The geometry alone (selftested): the furniture's surface middle `mid` (its floor at `floor`), long side (ux, uy),
// depth across it (0: a room bed), the player at `me`; -> the origin (on the floor, plus g_placeLift) and heading.
void HcEdgeOrigin(const Vec3f& mid, float floor, float ux, float uy, float depth, const Vec3f& me, bool flip, float edgeY,
                  Vec3f& pos, float& heading) {
    const float d2r = 0.0174532925f;
    float nx = -uy, ny = ux;  // across the long side: toward the player (or, flipped, away)
    if ((me.x - mid.x) * nx + (me.y - mid.y) * ny < 0.0f) nx = -nx, ny = -ny;
    if (flip) nx = -nx, ny = -ny;
    float half = (depth > 0.0f ? depth / 2.0f : g_edgeHalfBed) - g_edgeIn;
    float ex = mid.x + nx * half, ey = mid.y + ny * half;
    float h = std::atan2(nx, -ny);  // facing the furniture: forward (-sin h, cos h) = (-nx, -ny)
    heading = std::fmod(h / d2r + 720.0f, 360.0f);
    pos = {ex + nx * edgeY, ey + ny * edgeY, floor + g_placeLift};
}

// Which build of an edge scene to play at furniture of a measured height (the geometry alone, selftested). An edge scene
// is built for one surface height; a bed's is 0.45 .. 0.75 m (the apartment's 0.66, the scene built for 0.55 sank the
// body on it 11 cm, 2026-12-15), so a scene has several builds (hotcoffee.ini `variant =`). The nearest build wins; on a
// tie the lower one (a body sinking into a soft top reads better than one floating over it).
constexpr float kEdgeCloseEnough = 0.02f;   // a build this near the surface is played as it is
constexpr float kEdgeSplitMax = 0.04f;      // the pair is raised or lowered at most this much to share a difference
constexpr float kEdgeOutside = 0.08f;       // a surface this far past the last build is out of the builds' range

// The pair's shift (m, + up) for a surface `diff` m above the build's top: nothing under kEdgeCloseEnough, else half of
// it (at most kEdgeSplitMax), so the body on the furniture sinks half and the one on the floor floats half, not one of
// them all of it.
float HcEdgeSplit(float diff) {
    if (std::fabs(diff) <= kEdgeCloseEnough + 1e-4f) return 0.0f;
    return std::clamp(diff / 2.0f, -kEdgeSplitMax, kEdgeSplitMax);
}

HcEdgePick HcEdgePickBuild(const std::vector<HcEdgeBuildAt>& builds, float rise) {
    HcEdgePick pick;
    pick.rise = rise;
    if (builds.empty() || !(rise > 0.0f)) return pick;   // none measured: the scene's own build
    int best = 0;
    for (int i = 1; i < static_cast<int>(builds.size()); ++i) {
        const float d = std::fabs(rise - builds[static_cast<std::size_t>(i)].top), bd = std::fabs(rise - builds[static_cast<std::size_t>(best)].top);
        if (d < bd - 1e-4f || (std::fabs(d - bd) <= 1e-4f && builds[static_cast<std::size_t>(i)].top < builds[static_cast<std::size_t>(best)].top))
            best = i;
    }
    pick.index = best;
    pick.diff = rise - builds[static_cast<std::size_t>(best)].top;
    pick.lift = HcEdgeSplit(pick.diff);
    float lo = builds[0].top, hi = lo;
    for (const HcEdgeBuildAt& b : builds) lo = std::min(lo, b.top), hi = std::max(hi, b.top);
    pick.outside = rise < lo - kEdgeOutside || rise > hi + kEdgeOutside;
    return pick;
}

// How far out from the furniture's front edge the origin stands (the geometry alone, selftested): the build's edge y
// (the edge line is y m in front of the origin) plus the scene's `clear =`, at most 0.3 m (a standing partner's legs
// keep that much more off the furniture's side; her hips then stand that far short of the edge).
float HcEdgeStand(float edgeY, float clear) { return edgeY + std::clamp(clear, 0.0f, 0.3f); }

// builds: the scene's own build first, then its variants'; the surface measured here picks one (`pick`), whose edge y
// (plus `clear`) puts the origin and whose lift shares a height difference between the bodies.
bool HcPlaceEdge(int where, bool flip, const std::vector<HcEdgeBuildAt>& builds, float clear, Vec3f& pos, float& heading,
                 std::string& what, HcEdgePick& pick) {
    Place p;
    if (!HcNearestPlace(where, p)) return false;
    Vec3f mid, me;
    float ux, uy, depth, across, mh = 0;
    HcPlaceAxes(p, mid, ux, uy, depth, across);
    if (!PosOf(PlayerPed(), me, mh)) me = mid;
    g_placeRise = HcPlaceRise(p);
    pick = HcEdgePickBuild(builds, g_placeRise);
    const HcEdgeBuildAt& b = builds[static_cast<std::size_t>(pick.index)];
    HcEdgeOrigin(mid, p.top - g_placeRise, ux, uy, depth, me, flip, HcEdgeStand(b.y, clear), pos, heading);
    pos.z += pick.lift;
    what = HcPlaceText(p, across) + (std::fabs(g_placeRise - b.top) > 0.03f ? " (the nearest build is for a top " +
                                     std::to_string(static_cast<int>(b.top * 100.0f + 0.5f)) + " cm up)" : "");
    return true;
}

#ifdef HOTCOFVIE_DEV   // dev builds only: the walk takes the model table in one tick (30 s on 2026-12-13)
// ---------------------------------------------------------------- research: the ped archetypes (adultcheck models)
// Read only, nothing made or spawned: which ped models the game knows and their archetype flags (+0x296; bit 0 set =
// not an adult model for the adult check, core_engine.inl). The ped archetypes are told by their class (the vtable at
// +0x00) as the archetypes of the peds around have it (the player and everyone within reach, by the game's model
// lookup); then every used index of the model table (ModelAt) whose archetype has one of those classes. Written to
// ped_archetypes.tsv in the mod's folder (index, model key, low 32 bits, class, flags, bit 0, rig), a summary logged.
void AdultModels() {
    if (!places::CodeOk()) { Log("adultcheck models: the model table's code is not as studied"); return; }
    std::map<std::uint64_t, int> classes;   // vtable -> how many peds around had it
    std::vector<PedKey> peds{PlayerPed()};
    const hcv_api* a = hcv::api();
    if (HCV_API_HAS(a, world_get_all) && a->world_get_all) {
        std::vector<hcv_entity_ref> got(512);
        int n = std::min(a->world_get_all(HCV_ENTITY_PED, got.data(), static_cast<int>(got.size())), static_cast<int>(got.size()));
        for (int i = 0; i < n; ++i) peds.push_back({got[i].lo, got[i].hi});
    }
    for (const PedKey& p : peds) {
        std::uint64_t m[4] = {};
        if (!p.first || !Call("GET_ENTITY_MODEL", {p.first, p.second}, m) || !m[0]) continue;
        const ArchetypeRead ar = ModelArchetype(m[0]);
        std::uint64_t vt = 0;
        if (ar.arch && places::Rd(ar.arch, vt)) ++classes[vt];
    }
    if (classes.empty()) { Log("adultcheck models: no ped around gave its archetype class"); return; }
    std::uint64_t bitsAt = 0;
    if (!places::Rd(g_base + places::kRvaModelBits, bitsAt) || !bitsAt) { Log("adultcheck models: no model table"); return; }
    std::vector<std::uint8_t> bits(0x400000 / 8);
    if (!ReadOk(reinterpret_cast<const void*>(bitsAt), bits.data(), bits.size())) { Log("adultcheck models: the table's bits are not readable"); return; }
    std::ofstream f(g_dir + "ped_archetypes.tsv", std::ios::binary);
    f << "# index\tmodel key\tlow 32\tclass (vtable rva)\tflags +0x296\tbit 0\trig +0x128\n";
    int total = 0, ped = 0, set = 0, clear = 0;
    std::map<std::uint64_t, int> found;   // class -> ped archetypes of it
    std::vector<std::string> setKeys;
    for (std::uint32_t idx = 0; idx < 0x3FFFFF; ++idx) {
        if (!((bits[idx >> 3] >> (idx & 7)) & 1)) continue;
        const std::uintptr_t arch = places::ModelAt(idx);
        std::uint64_t vt = 0;
        if (!arch || !places::Rd(arch, vt)) continue;
        ++total;
        if (!classes.count(vt)) continue;
        std::uint64_t key = 0;
        std::uint32_t rig = 0;
        std::uint8_t flags = 0;
        places::Rd(arch + 0x60, key);
        places::Rd(arch + 0x128, rig);
        const bool ok = places::Rd(arch + 0x296, flags);
        ++ped;
        ++found[vt];
        if (!ok) continue;
        char line[160];
        std::snprintf(line, sizeof line, "%u\t%016llX\t%08X\t%llX\t%02X\t%d\t%08X\n", idx, static_cast<unsigned long long>(key),
                      static_cast<std::uint32_t>(key), static_cast<unsigned long long>(vt - g_base), flags, flags & 1, rig);
        f << line;
        if (flags & 1) {
            ++set;
            char k[16];
            std::snprintf(k, sizeof k, "%08X", static_cast<std::uint32_t>(key));
            setKeys.push_back(k);
        } else {
            ++clear;
        }
    }
    std::string cls;
    for (const auto& c : classes)
        cls += (cls.empty() ? "" : "; ") + std::string("class ") + [&] { char b[24]; std::snprintf(b, sizeof b, "%llX", static_cast<unsigned long long>(c.first - g_base)); return std::string(b); }() +
               ": " + std::to_string(c.second) + " ped(s) around, " + std::to_string(found[c.first]) + " archetype(s)";
    Log("adultcheck models: %d used archetype(s) in the table; %d ped archetype(s) (%s); flag bit 0 set: %d, clear: %d; "
        "written to ped_archetypes.tsv", total, ped, cls.c_str(), set, clear);
    std::string first;
    for (std::size_t i = 0; i < setKeys.size() && i < 40; ++i) first += (i ? " " : "") + setKeys[i];
    if (!setKeys.empty()) Log("adultcheck models: bit 0 set (first %zu): %s", std::min<std::size_t>(40, setKeys.size()), first.c_str());
}
#endif  // HOTCOFVIE_DEV
