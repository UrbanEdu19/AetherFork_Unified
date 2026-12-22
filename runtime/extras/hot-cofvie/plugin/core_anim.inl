// Part of hotcofvie_core.cpp: animations. PLAY_ENTITY_SCRIPTED_ANIM's block, loading dictionaries as one of the
// game's scripts, playing on one ped or a pair, partners, and playing a library entry from the menu.

// ---------------------------------------------------------------- animations (experimental)
// PLAY_ENTITY_SCRIPTED_ANIM(entity, block*): the task ctor (0x144A4E870) reads the parameters at block+8. Layout
// read from the ctor (offsets from block+8): +0 dict hash, +4 clip hash (both joaat of the names in
// anim_catalogue.tsv), +8 phase, +0xC rate, +0x10 weight, +0x14 u32, +0x18/+0x1C blend in/out in SECONDS,
// +0x20 i32 (duration?), +0x24 u64, +0x2C u32, +0x30/+0x38/+0x40 u64 flag sets, +0x48 float (default 8),
// +0x50 position, +0x60 rotation (degrees), +0x70 u32, +0x74 u64, +0x80 byte.

alignas(16) std::uint8_t g_animBlock[3][0x200];  // one per ped of a pair, and (1.3.4, core_three.inl) the third

std::uint32_t NameHash(std::string s) {
    if (s.rfind("pack:/", 0) == 0) s = s.substr(6);
    if (s.size() > 5 && Lower(s.substr(s.size() - 5)) == ".clip") s.resize(s.size() - 5);
    // A hash given as 0x12345678 is used as it is.
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return static_cast<std::uint32_t>(std::strtoul(s.c_str() + 2, nullptr, 16));
    return static_cast<std::uint32_t>(hcv_engine_hash(s.c_str()));
}


// The engine's owner check (0x144F61E80): the id of the current script instance if it may own resources and
// entities, else 0. Script streaming requests (REQUEST_ANIM_DICT) are dropped without an owner, and the game
// thread our tick borrows changes, so requests wait for a tick that has one. -1: the code is not this build's.
int ScriptOwner() {
    static const std::uint8_t kOwner[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D, 0x7C, 0x24, 0x2C};
    constexpr std::uintptr_t kRvaOwner = 0x4F61E80;
    if (!CodeIs(kRvaOwner, kOwner, sizeof(kOwner))) return -1;
    std::uint32_t id = 0;
    reinterpret_cast<void (*)(std::uint32_t*)>(g_base + kRvaOwner)(&id);
    return static_cast<int>(id);
}

// Borrowing a game script for script-owned requests. The current script is a per-thread context: TLS block 0
// +0x1478 points at the script VM's thread object, whose +8 is the script instance (0x144F61F00; the VM run
// function 0x143DE1F10 sets and restores it around each run). The owner check only reads ctx+8, the instance's
// state (+0x344, 7 = dead), its id (+0x348) and its handler (+0x378). So a stand-in context with only +8 set lets
// a request register with that script's handler; the dictionary then lives as long as that script.
alignas(16) std::uint64_t g_fakeCtx[0x80];
constexpr std::uintptr_t kRvaCurrentId = 0x4F61F00, kRvaInstanceOf = 0x4F61F30;
constexpr std::uintptr_t kRvaScriptMapCap = 0x98C1840, kRvaScriptMapData = 0x98C1848, kRvaOwningScriptVt = 0x6308290;

// The game's TLS array, as its own code gets it at 0x144F61F00: `mov rax, gs:[0x58]` in the title, which the
// Larp/VIctory loader replaces with `call <helper>; nop4` (its helper returns gs:[0x58] + 0x90: the guest's slots).
// 0: the code is neither.
using TlsFn = std::uint64_t (*)();
TlsFn g_tlsHelper = nullptr;
int g_tlsMode = -1;  // -1 unknown, 0 neither, 1 original, 2 loader helper

bool ScriptCodeOk() {
    static const std::uint8_t kOrig[] = {0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0};
    static const std::uint8_t kTail[] = {0x48, 0x8B, 0x00, 0x48, 0x8B, 0x90, 0x78, 0x14, 0, 0};
    static const std::uint8_t kInst[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x85, 0xC9, 0x75, 0x08};
    if (!CodeIs(kRvaCurrentId + 9, kTail, sizeof(kTail)) || !CodeIs(kRvaInstanceOf, kInst, sizeof(kInst))) return false;
    if (CodeIs(kRvaCurrentId, kOrig, sizeof(kOrig))) { g_tlsMode = 1; return true; }
    std::uint8_t b[9];
    static const std::uint8_t kNop4[] = {0x0F, 0x1F, 0x40, 0x00};
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaCurrentId), b, sizeof(b)) || b[0] != 0xE8 || std::memcmp(b + 5, kNop4, 4) != 0) {
        g_tlsMode = 0;
        return false;
    }
    std::int32_t rel;
    std::memcpy(&rel, b + 1, 4);
    std::uintptr_t target = g_base + kRvaCurrentId + 5 + rel;
    // Accept only the helper shape seen: mov rax, gs:[0x58]; lea rax, [rax + imm32]; ret
    std::uint8_t h[17];
    static const std::uint8_t kHelper[] = {0x65, 0x48, 0x8B, 0x04, 0x25, 0x58, 0, 0, 0, 0x48, 0x8D, 0x80};
    if (!ReadOk(reinterpret_cast<const void*>(target), h, sizeof(h)) || std::memcmp(h, kHelper, sizeof(kHelper)) != 0 || h[16] != 0xC3) {
        g_tlsMode = 0;
        return false;
    }
    g_tlsHelper = reinterpret_cast<TlsFn>(target);
    g_tlsMode = 2;
    return true;
}

std::uint64_t* GameTls() {
    if (g_tlsMode == 2 && g_tlsHelper) return reinterpret_cast<std::uint64_t*>(g_tlsHelper());
    return reinterpret_cast<std::uint64_t*>(__readgsqword(0x58));
}

// A live script instance that may own resources (the game's own scripts with a handler); 0 if none.
std::uintptr_t OwningScript(std::uint32_t* idOut) {
    if (!ScriptCodeOk()) return 0;
    std::uint32_t cap = 0;
    std::uint64_t data = 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaScriptMapCap), &cap, 4) ||
        !ReadOk(reinterpret_cast<const void*>(g_base + kRvaScriptMapData), &data, 8) || !cap || cap > 4096 || !LooksLikePointer(data))
        return 0;
    auto instanceOf = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(g_base + kRvaInstanceOf);
    std::uint32_t best = 0;
    std::uintptr_t bestInst = 0;
    for (std::uint32_t i = 0; i < cap; ++i) {
        std::uint32_t id = 0;
        if (!ReadOk(reinterpret_cast<const void*>(data + i * 16), &id, 4) || !id) continue;
        std::uintptr_t inst = instanceOf(id);  // takes the map's lock
        std::uint64_t vt = 0, handler = 0;
        std::uint8_t state = 7;
        if (!inst || !ReadOk(reinterpret_cast<const void*>(inst), &vt, 8) || vt != g_base + kRvaOwningScriptVt) continue;
        if (!ReadOk(reinterpret_cast<const void*>(inst + 0x344), &state, 1) || state == 7) continue;
        if (!ReadOk(reinterpret_cast<const void*>(inst + 0x378), &handler, 8) || !LooksLikePointer(handler)) continue;
        if (!best || id < best) { best = id; bestInst = inst; }
    }
    if (idOut) *idOut = best;
    return bestInst;
}

// Runs fn(arg) with the thread's current script set to `inst`; the old context is always put back.
void AsScriptV(std::uintptr_t inst, void (*fn)(void*), void* ctx) {
    std::uint64_t* tls = GameTls();
    std::uint64_t* slot = reinterpret_cast<std::uint64_t*>(tls[0] + 0x1478);
    std::uint64_t saved = *slot;
    std::memset(g_fakeCtx, 0, sizeof(g_fakeCtx));
    g_fakeCtx[1] = inst;
    *slot = reinterpret_cast<std::uint64_t>(g_fakeCtx);
    __try {
        fn(ctx);
    } __finally {
        *slot = saved;
    }
}

void AsScript(std::uintptr_t inst, void (*fn)(std::uint32_t), std::uint32_t arg) {
    struct Box {
        void (*fn)(std::uint32_t);
        std::uint32_t arg;
    } box{fn, arg};
    AsScriptV(inst, [](void* c) { auto* b = static_cast<Box*>(c); b->fn(b->arg); }, &box);
}

void RequestAnimDictRaw(std::uint32_t dict) {
    std::uint64_t r[4] = {};
    Call("REQUEST_ANIM_DICT", {dict}, r);
}

std::uint64_t CurrentCtx() {
    if (g_tlsMode < 1 && !ScriptCodeOk()) return 0;
    std::uint64_t* tls = GameTls();
    return *reinterpret_cast<std::uint64_t*>(tls[0] + 0x1478);
}

bool PlayingAnim(const PedKey& ped, std::uint32_t dict, std::uint32_t clip) {
    std::uint64_t r[4] = {};
    return Call("IS_ENTITY_PLAYING_ANIM", {ped.first, ped.second, dict, clip, 3}, r) && (r[0] & 0xFF) != 0;
}

// The status of the ped's scripted-animation task (script command 0x97): 0 starting, 1 running, 7 none.
int AnimStatus(const PedKey& ped) {
    std::uint64_t r[4] = {};
    Call("GET_SCRIPT_TASK_STATUS", {ped.first, ped.second, 0x97, 0}, r);
    return static_cast<int>(r[0]);
}

struct Vec3f {
    float x = 0, y = 0, z = 0;
};

bool PosOf(const PedKey& ped, Vec3f& v, float& heading) {
    std::uint64_t r[4] = {}, h[4] = {};
    if (!ped.first || !Call("GET_ENTITY_COORDS", {ped.first, ped.second, 1}, r)) return false;
    v.x = hcv_u2f(r[0]);
    v.y = hcv_u2f(r[0] >> 32);
    v.z = hcv_u2f(r[1]);
    Call("GET_ENTITY_HEADING", {ped.first, ped.second}, h);
    heading = hcv_u2f(h[0]) * 57.2957795f;  // the game gives radians; degrees here (the anim block takes degrees)
    if (heading < 0.0f) heading += 360.0f;
    return true;
}

void MoveTo(const PedKey& ped, const Vec3f& v, float heading) {
    std::uint64_t r[4] = {};
    std::uint64_t xy = hcv_f2u(v.x) | (hcv_f2u(v.y) << 32);
    Call("SET_ENTITY_COORDS", {ped.first, ped.second, xy, hcv_f2u(v.z), 0, 0, 0, 0, hcv_f2u(-1.0f)}, r);
    Call("SET_ENTITY_HEADING", {ped.first, ped.second, hcv_f2u(heading / 57.2957795f)}, r);  // the game takes radians
}

// Loads a clip dictionary: with the tick's own script if it may own one, else as one of the game's scripts.
bool EnsureDict(std::uint32_t dict) {
    std::uint64_t r[4] = {};
    Call("HAS_ANIM_DICT_LOADED", {dict}, r);
    if (r[0] & 0xFF) return true;
    r[0] = 0;
    Call("DOES_ANIM_DICT_EXIST", {dict}, r);
    if (!(r[0] & 0xFF)) { Log("anim: dictionary %08X does not exist", dict); return false; }
    DWORD start = GetTickCount(), lastBorrow = 0;
    while (GetTickCount() - start < 10000) {
        if (ScriptOwner() > 0) {
            Call("REQUEST_ANIM_DICT", {dict}, r);
        } else if (!lastBorrow || GetTickCount() - lastBorrow > 1000) {
            lastBorrow = GetTickCount();
            std::uint32_t id = 0;
            std::uintptr_t inst = OwningScript(&id);
            if (inst) AsScript(inst, &RequestAnimDictRaw, dict);
            else Log("anim: no game script to request %08X with (code check %d)", dict, ScriptCodeOk() ? 1 : 0);
        }
        r[0] = 0;
        Call("HAS_ANIM_DICT_LOADED", {dict}, r);
        if (r[0] & 0xFF) {
            Log("anim: dictionary %08X loaded in %lu ms", dict, static_cast<unsigned long>(GetTickCount() - start));
            return true;
        }
        hcv::wait(0);
    }
    Log("anim: dictionary %08X did not load in 10 s", dict);
    return false;
}

// (1.3.3, the lead's J: no long waits on the fiber at a scene's start) EnsureDict without the wait: 1 loaded, 0 asked for
// (ask again next tick), -1 the game has no such dictionary. borrowAt: a game script borrowed to ask at most once a second
int DictPoll(std::uint32_t dict, DWORD& borrowAt) {
    std::uint64_t r[4] = {};
    Call("HAS_ANIM_DICT_LOADED", {dict}, r);
    if (r[0] & 0xFF) return 1;
    r[0] = 0;
    Call("DOES_ANIM_DICT_EXIST", {dict}, r);
    if (!(r[0] & 0xFF)) return -1;
    if (ScriptOwner() > 0) {
        Call("REQUEST_ANIM_DICT", {dict}, r);
    } else if (!borrowAt || GetTickCount() - borrowAt > 1000) {
        borrowAt = GetTickCount();
        std::uint32_t id = 0;
        if (std::uintptr_t inst = OwningScript(&id)) AsScript(inst, &RequestAnimDictRaw, dict);
    }
    return 0;
}

constexpr std::size_t kRaw64 = std::size_t(1) << 31;  // AnimOpts::raw: an 8-byte patch

struct AnimOpts {
    bool loop = true;
    float rate = 1.0f, phase = 0.0f, blendIn = g_animBlend, blendOut = g_animBlend;  // blends in seconds
    int dur = -1;
    bool origin = false;  // play from a scene origin: +0x50 position, +0x60 rotation (degrees)
    float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0};
    std::vector<std::pair<std::size_t, std::uint64_t>> raw;  // +0xOFF patches (kRaw64 set: 8 bytes)
    std::uint64_t flags = 0;  // more +0x30 flags (GTA V numbering: 0x200 no collision while it plays)
};

void BuildBlock(std::uint8_t* b, std::uint32_t dict, std::uint32_t clip, const AnimOpts& o) {
    std::memset(b, 0, 0x200);
    auto put = [b](std::size_t off, auto v) { std::memcpy(b + 8 + off, &v, sizeof(v)); };
    put(0x00, dict);
    put(0x04, clip);
    put(0x08, o.phase);
    put(0x0C, o.rate);
    put(0x10, 1.0f);  // weight
    put(0x18, o.blendIn);
    put(0x1C, o.blendOut);
    put(0x20, static_cast<std::int32_t>(o.dur));
    put(0x30, static_cast<std::uint64_t>(o.loop ? 1 : 2) | o.flags);  // bit 0 loop, bit 1 hold the last frame (with neither the task ends at once)
    put(0x48, o.blendOut);  // a third blend time (the ctor defaults all three to the same value)
    if (o.origin) {
        for (int i = 0; i < 3; ++i) put(0x50 + 4 * i, o.pos[i]);
        for (int i = 0; i < 3; ++i) put(0x60 + 4 * i, o.rot[i]);
    }
    for (const auto& kv : o.raw) {
        std::size_t off = kv.first & ~kRaw64;
        if (off + 8 > 0x200 - 8) continue;
        if (kv.first & kRaw64) put(off, kv.second);
        else put(off, static_cast<std::uint32_t>(kv.second));
    }
}

// What each slot played last (slot 0: the target or Jason in a pair; slot 1: the partner).
struct PlayingAnimRec {
    PedKey ped{0, 0};
    std::uint32_t dict = 0, clip = 0;
};
PlayingAnimRec g_playing[3];   // [2]: (1.3.4) the third person waiting (core_three.inl)

void PlayOn(int slot, const PedKey& ped, std::uint32_t dict, std::uint32_t clip, const AnimOpts& o) {
    BuildBlock(g_animBlock[slot], dict, clip, o);
    std::uint64_t r[4] = {};
    Call("PLAY_ENTITY_SCRIPTED_ANIM", {ped.first, ped.second, hcv_p2u(g_animBlock[slot])}, r);
    g_playing[slot].ped = ped;
    g_playing[slot].dict = dict;
    g_playing[slot].clip = clip;
    g_animStartedAt = GetTickCount();
}

void StopAnims() {
    std::uint64_t r[4] = {};
    for (PlayingAnimRec& p : g_playing)
        if (p.dict && p.ped.first) {
            Call("STOP_ANIM_TASK", {p.ped.first, p.ped.second, p.dict, p.clip, hcv_f2u(g_animBlend)}, r);  // blend-out seconds
            p = PlayingAnimRec{};
        }
}

// The story characters' peds wherever they are (the player's own ped for the one being played).
PedKey StoryPed(int c) {
    PedKey p = PlayerPed();
    if (CharOf(p) == c) return p;
    return CharPed(c);
}

bool Visible(const PedKey& ped) {
    std::uint64_t r[4] = {};
    return ped.first && Call("IS_ENTITY_VISIBLE", {ped.first, ped.second}, r) && (r[0] & 0xFF) != 0;
}

// The nearest visible, living human within `radius` metres of the player, other than the player and the story
// characters; {0, 0} if none.
PedKey NearestPerson(float radius) {
    const hcv_api* a = hcv::api();
    if (!a || !HCV_API_HAS(a, world_get_all) || !a->world_get_all) return {0, 0};
    std::vector<hcv_entity_ref> peds(512);
    int n = a->world_get_all(HCV_ENTITY_PED, peds.data(), static_cast<int>(peds.size()));
    if (n <= 0) return {0, 0};
    if (n > static_cast<int>(peds.size())) n = static_cast<int>(peds.size());
    PedKey me = PlayerPed(), s0 = CharPed(0), s1 = CharPed(1);
    Vec3f at;
    float h = 0;
    if (!PosOf(me, at, h)) return {0, 0};
    PedKey best{0, 0};
    float bestD = radius * radius;
    for (int i = 0; i < n; ++i) {
        PedKey p{peds[i].lo, peds[i].hi};
        if (!p.first || p == me || p == s0 || p == s1) continue;
        std::uint64_t r[4] = {};
        if (!Call("IS_PED_HUMAN", {p.first, p.second}, r) || !(r[0] & 0xFF)) continue;
        r[0] = 0;
        if (Call("IS_ENTITY_DEAD", {p.first, p.second}, r) && (r[0] & 0xFF)) continue;
        if (!Visible(p)) continue;
        Vec3f v;
        float hh = 0;
        if (!PosOf(p, v, hh)) continue;
        float d = (v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z);
        if (d >= bestD) continue;
        if (!AdultPed(p)) {   // adults only (core_engine.inl)
            AdultRefused(p, "nearest person", nullptr);
            continue;
        }
        bestD = d, best = p;
    }
    return best;
}

// The partner for a pair: the selected ped (Select a ped), else the other story character when the game has them out
// in the world, else the nearest person; adults only (core_engine.inl: Selected and NearestPerson leave others out,
// and a story character is checked too). A story character out in the world that the check refuses means no partner
// at all (not a stranger in their place): g_partnerRefused keeps who it was, for the gates' status (PartnerRefused).
// story: whether it is a story character (they keep their own reactions).
PedKey g_partnerRefused{0, 0};
// (1.3.3, the release check) A scene's start asks for the partner many times (the gates, the undress, the bring, the
// pair's clips, the scene's record): pinned to who it began with, so a selected person who leaves mid-start (the game
// took her away: her clip never started) fails the start instead of the other story character taking her place from
// across the map, undressed beside her (rc/1.3.3: a selected woman, then Lucia 67 m away). Set by HcStartNow only.
PedKey g_partnerPin{0, 0};

PedKey Partner(bool& story) {
    story = false;
    g_partnerRefused = {0, 0};
    if (g_partnerPin.first) {
        if (!PedAlive(g_partnerPin) || !AdultPed(g_partnerPin)) return {0, 0};
        story = CharOf(g_partnerPin) >= 0;
        return g_partnerPin;
    }
    PedKey me = PlayerPed();
    PedKey sel = Selected();
    if (sel.first && !(sel == me) && AdultPed(sel)) {
        story = CharOf(sel) >= 0;
        return sel;
    }
    // (2026-12-14, seen in the game) The person in the seat beside the player in his car comes before the other story
    // character: with Lucia somewhere in the world (the game had put her back, her place not even readable) a companion
    // riding along was not the partner, and the car's line said no.
    {
        std::uint64_t r[4] = {};
        if (Call("IS_PED_IN_ANY_VEHICLE", {me.first, me.second, 0, 0, 0}, r) && (r[0] & 0xFF)) {
            std::uint64_t v[4] = {};
            if (Call("GET_VEHICLE_PED_IS_USING", {me.first, me.second, 0}, v) && v[0]) {
                for (int seat : {0, -1}) {   // beside the driver; or the driver, when the player rides
                    std::uint64_t o[4] = {};
                    if (!Call("GET_PED_IN_VEHICLE_SEAT", {v[0], v[1], static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, o)) continue;
                    const PedKey beside{o[0], o[1]};
                    if (!beside.first || beside == me || !PedAlive(beside)) continue;
                    std::uint64_t hm[4] = {};
                    if (!Call("IS_PED_HUMAN", {beside.first, beside.second}, hm) || !(hm[0] & 0xFF)) continue;
                    if (!AdultPed(beside)) {
                        AdultRefused(beside, "partner", nullptr);
                        g_partnerRefused = beside;
                        return {0, 0};
                    }
                    story = CharOf(beside) >= 0;
                    return beside;
                }
            }
        }
    }
    // The other story character wherever she is in the world (the menu's Bring and the battery fetch her from far off:
    // a 50 m limit here, tried 2026-12-14, made `bring` take a passer-by instead and the release check's camera and
    // position items were not tried); but not when her place does not read (parked by the game: seen that evening,
    // visible yet at 0 0 0): then the nearest person.
    int pc = CharOf(me);
    if (pc >= 0) {
        PedKey other = CharPed(1 - pc);
        if (Visible(other)) {
            if (!AdultPed(other)) {
                AdultRefused(other, "partner", nullptr);
                g_partnerRefused = other;
                return {0, 0};
            }
            Vec3f b;
            float hb = 0.0f;
            if (PosOf(other, b, hb) && (b.x != 0.0f || b.y != 0.0f)) { story = true; return other; }
        }
    }
    return NearestPerson(15.0f);
}

// A gate before a partner is moved or played with: false (and the status says so) unless `partner` is an adult.
bool AdultPartner(const PedKey& partner, const char* gate, const char* what) {
    if (AdultPed(partner)) return true;
    AdultRefused(partner, gate, (std::string(what) + ": that person is not available").c_str());
    return false;
}

// ---------------------------------------------------------------- consent (the Hot coffee option "People can say no")
// The owner's rules (2026-12-13): Jason and Lucia always say yes; anyone else, with the option on, only once they have
// said yes: `partner agree <lo> <hi> [minutes]` (a script's relationships, scripts/lib/hotcofvie_relationships.luau,
// decides who has and sends it), kept here by handle until the time is up or the ped is gone. Off (the default):
// nothing changes. The adult check always comes first.
bool g_hcConsent = false;           // hcconsent 0|1; saved with the hot coffee options (core_frame.inl)
HC_OPTION("consent", g_hcConsent)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcCoffeePrompt = true;       // "Hot coffee prompt" (Dev page, saved as `coffeeprompt`): off, the scripts show no Hot coffee line (focus or car)
HC_OPTION("coffeeprompt", g_hcCoffeePrompt)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcOnFocus = true;            // (Order 60) "Hot coffee on focus": the scripts' line on the focused person (core_cars.inl)
HC_OPTION("onfocus", g_hcOnFocus)   // saved in hotcoffee_options.ini (core_frame.inl)
std::map<PedKey, DWORD> g_agreed;   // who said yes, until when (GetTickCount)

std::uint32_t ModelOf(const PedKey& p);   // core_select.inl

bool Agreed(const PedKey& p) {
    const auto it = g_agreed.find(p);
    if (it == g_agreed.end()) return false;
    if (static_cast<LONG>(GetTickCount() - it->second) >= 0 || !PedAlive(p)) {
        g_agreed.erase(it);
        return false;
    }
    return true;
}

// After the adult gate: true unless the option is on and `partner` is a person who has not said yes (then the status
// and "consent: refused model XXXXXXXX" in the log).
bool ConsentGate(const PedKey& partner) {
    if (!g_hcConsent || !partner.first || CharOf(partner) >= 0 || Agreed(partner)) return true;
    Status("Hot coffee: they have not said yes (talk to them first)");
    Log("consent: refused model %08X", ModelOf(partner));
    return false;
}

// After Partner() gave nobody: true (and the gate's status) when that was the adult check refusing the story partner.
bool PartnerRefused(const char* gate, const char* what) {
    if (!g_partnerRefused.first) return false;
    AdultRefused(g_partnerRefused, gate, (std::string(what) + ": that person is not available").c_str());
    return true;
}

// The pair of the last scene or cuddle and when it ended (HcStop, CuddleEnd): neither is moved by Bring, nor brought by
// a scene's start, for kJustOutMs after. Moving a ped just out of a scene froze the game four times (2026-12-12 at
// hcstop, 00:45 and 01:08; 2026-12-13 00:01:34, Bring on a street woman 11 s after her scene: the game's scripts
// stopped there and it died 30 s later, a GPU device removed).
constexpr DWORD kJustOutMs = 20000;
PedKey g_outPair[2] = {{0, 0}, {0, 0}};
DWORD g_outAt = 0;

void NoteSceneEnd(const PedKey& a, const PedKey& b) {
    g_outPair[0] = a, g_outPair[1] = b;
    g_outAt = GetTickCount();
}

// ms before `ped` may be moved (0: now)
DWORD JustOutLeft(const PedKey& ped) {
    if (!ped.first || !g_outAt) return 0;
    DWORD gone = GetTickCount() - g_outAt;
    if (gone >= kJustOutMs || !(ped == g_outPair[0] || ped == g_outPair[1])) return 0;
    return kJustOutMs - gone;
}

// Puts `ped` `dist` metres in front of the player, facing the player.
bool BringTo(const PedKey& ped, float dist) {
    PedKey player = PlayerPed();
    Vec3f at;
    float h = 0;
    if (!ped.first || !PosOf(player, at, h)) return false;
    const float kPi = 3.14159265f;
    Vec3f to = at;
    to.x += -std::sin(h * kPi / 180.0f) * dist;
    to.y += std::cos(h * kPi / 180.0f) * dist;
    float face = h + 180.0f;
    if (face >= 360.0f) face -= 360.0f;
    MoveTo(ped, to, face);
    Log("bring: ped to %.2f %.2f %.2f facing %.0f (player at %.2f %.2f %.2f facing %.0f)", to.x, to.y, to.z, face, at.x, at.y, at.z, h);
    return true;
}

bool g_holdStillClear = false;
// An NPC partner stops what it does and ignores the world while it plays.
void HoldStill(const PedKey& ped) {
    std::uint64_t r[4] = {};
    Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {ped.first, ped.second, 1}, r);
    // a person the game has at a scenario (a porch chair) leaves it at once, as a story partner does (HcCalm): else the
    // scenario held them where they were and the scene's clip played there, metres away (2026-12-12, a street woman)
    const bool scenario = Call("IS_PED_USING_ANY_SCENARIO", {ped.first, ped.second, 0}, r) && (r[0] & 0xFF);
    if (scenario) Call("SET_PED_SHOULD_PLAY_IMMEDIATE_SCENARIO_EXIT", {ped.first, ped.second}, r);
    // (2026-12-14, Order 24) Her tasks are cleared only when she was at a scenario, or when asked (g_holdStillClear,
    // `hcclear 0|1`, tests): a clip played right after a clear waits 1.3 s for it (seen with the watch at every scene's
    // start on a made person: 1.3 s in her own idle before our clip took). The clip's own task takes her over.
    if (scenario || g_holdStillClear) Call("CLEAR_PED_TASKS", {ped.first, ped.second, 0, 0}, r);
}

constexpr const char* kNoPartner = "nobody to pair with: select a ped (numpad 9 in the menu), or have someone within 15 m";
PedKey LookedAt();   // core_select.inl: the person in the middle of the screen, whom numpad 9 selects

// (1.3.1, a player's report: "nobody to pair with" while a marker stood over a person) The person in the middle of the
// screen is never a partner by being there (a partner is someone the player selected, or the story partner); when
// there is one, the message says how to select them. Asked only when no partner was found.
std::string NoPartner() {
    const PedKey looked = LookedAt();
    if (looked.first && AdultPed(looked))
        return "nobody selected: to play with the person in the middle of the screen, press numpad 9 with the menu open "
               "(Select a ped, Look at), or have someone within 15 m";
    return kNoPartner;
}

bool BringPartner(float dist, PedKey* partnerOut) {
    bool story = false;
    PedKey other = Partner(story);
    if (!other.first) {
        if (!PartnerRefused("bring partner", "Bring")) Status("Together: %s", NoPartner().c_str());
        return false;
    }
    if (!AdultPartner(other, "bring partner", "Bring")) return false;
    if (DWORD left = JustOutLeft(other)) {
        Status("Together: your partner just got up from the scene: in %lu s", (left + 999) / 1000);
        return false;
    }
    if (!story) HoldStill(other);
    BringTo(other, dist);
    if (partnerOut) *partnerOut = other;
    return true;
}

// One animation on one ped; returns the task status a tick later.
int PlaySolo(const PedKey& ped, std::uint32_t dict, std::uint32_t clip, const AnimOpts& o) {
    if (!ped.first) return -1;
    if (!EnsureDict(dict)) { Status("Animation: the dictionary did not load"); return -1; }
    PlayOn(0, ped, dict, clip, o);
    g_playing[1] = PlayingAnimRec{};
    // 0 (waiting) and 8 (changing over) come before 1 (running) or 7 (none): wait up to 0.25 s for one of those
    int st = 0;
    DWORD t0 = GetTickCount();
    do {
        hcv::wait(0);
        st = AnimStatus(ped);
    } while ((st == 0 || st == 8) && GetTickCount() - t0 < 250);
    return st;
}

// A pair: Jason's part (dictJ, clipJ) and Lucia's part (dictL, clipL), started in the same tick. The player plays
// their own character's part (Jason's if the player is neither); the partner (the other story character if out, else
// the nearest person) plays the other. Each plays from an origin the task puts the ped on (no teleport needed):
// place 0 face to face (the partner `dist` in front of the player, turned round: the game's "0" interactions are
// played that way), 1 side by side (`dist` to the player's right), 2 the same spot (for clips that carry their own
// offsets).
bool g_pairNoCollide = true;  // pairnocol 0|1 (debug): no collision between the two while a pair starts
float g_pairTurn = 0.0f;      // pairturn <degrees> (tests): a pair plays turned this much from the player's heading
// A scene's own place (hot coffee on a bed or a sofa, core_places.inl): pairs play from here, not the player's place.
struct PairOrigin {
    bool on = false;
    Vec3f pos;
    float heading = 0.0f;  // degrees
};
PairOrigin g_pairOrigin;
// Flags added when a pair plays from a set origin (on furniture), for tests (hcfloat). None by default: GTA V's 0x400
// (override physics) stops the clip here and 0x800 (ignore gravity) drops the partner's; neither lifts the peds
// (2026-12-10). The lift is HcLiftTick's.
std::uint64_t g_pairOriginFlags = 0;
bool g_pairFromCam = false;   // pairturn cam <degrees>: ... from the gameplay camera's heading instead (side views)

// The way the gameplay camera looks, as a heading in degrees (0..360, the game's convention: forward is
// (-sin h, cos h)): from the camera to the player (GET_GAMEPLAY_CAM_ROT gives radians; this needs no convention).
float CamHeading() {
    std::uint64_t r[4] = {};
    Vec3f at;
    float h = 0;
    if (!Call("GET_GAMEPLAY_CAM_COORD", {}, r) || !PosOf(PlayerPed(), at, h)) return h;
    float dx = at.x - hcv_u2f(r[0]), dy = at.y - hcv_u2f(r[0] >> 32);
    if (dx * dx + dy * dy < 0.01f) return h;
    return std::fmod(std::atan2(-dx, dy) * 57.2957795f + 720.0f, 360.0f);
}

// Per-character timing for PlayPair ([0] Jason's part, [1] Lucia's): a rate multiplier and a start phase (< 0: the
// options' own), for halves of different lengths (e.g. Jason's clip holding three loops of Lucia's one).
struct PairTiming {
    float rate[2] = {1.0f, 1.0f};
    float phase[2] = {-1.0f, -1.0f};
};

bool PlayerTakesHerPart(const PedKey& player, const PedKey& partner);   // (Order 45) below
bool g_pairQuiet = false;   // (1.5.0) the Active mode's short replays (12 a second) leave out the "together:" line
bool PlayPair(std::uint32_t dictJ, std::uint32_t clipJ, std::uint32_t dictL, std::uint32_t clipL, AnimOpts o, int place, float dist,
              const PairTiming* timing = nullptr) {
    PedKey player = PlayerPed();
    bool story = false;
    PedKey partner = Partner(story);
    if (!player.first || !partner.first) {
        if (!PartnerRefused("together", "Together")) Status("Together: %s", NoPartner().c_str());
        return false;
    }
    if (!AdultPartner(partner, "together", "Together")) return false;
    if (!ConsentGate(partner)) return false;   // after the adult gate (above)
    if (!story) {
        // (2026-12-14, Order 24) Not when she already plays our clip (a speed change, a pull's replay over it): HoldStill
        // clears her tasks, which ended the clip and left the new one waiting 0.7 to 1.4 s, she in her own idle turned
        // away, at every level change (seen with the watch on a made person; a story partner, never cleared, has no gap).
        bool onOurs = false;
        for (const PlayingAnimRec& rec : g_playing)
            if (rec.ped == partner && rec.dict && PlayingAnim(partner, rec.dict, rec.clip)) onOurs = true;
        if (!onOurs) HoldStill(partner);
    }
    bool playerIsLucia = PlayerTakesHerPart(player, partner);   // (Order 45) by the pair's sexes, not only Lucia
    std::uint32_t dP = playerIsLucia ? dictL : dictJ, cP = playerIsLucia ? clipL : clipJ;
    std::uint32_t dO = playerIsLucia ? dictJ : dictL, cO = playerIsLucia ? clipJ : clipL;
    if (!EnsureDict(dP) || (dO != dP && !EnsureDict(dO))) { Status("Together: the dictionary did not load"); return false; }
    Vec3f at;
    float h = 0;
    PosOf(player, at, h);
    h = std::fmod((g_pairFromCam ? CamHeading() : h) + g_pairTurn + 720.0f, 360.0f);
    if (g_pairOrigin.on) at = g_pairOrigin.pos, h = g_pairOrigin.heading;
    const float kPi = 3.14159265f, rad = h * kPi / 180.0f;
    AnimOpts oP = o, oO = o;
    oP.flags |= 0x200;  // no collision while it plays: hugs and kisses need the two bodies close
    oO.flags |= 0x200;
    if (g_pairOrigin.on) oP.flags |= g_pairOriginFlags, oO.flags |= g_pairOriginFlags;
    if (timing) {
        int iP = playerIsLucia ? 1 : 0, iO = 1 - iP;
        oP.rate *= timing->rate[iP];
        oO.rate *= timing->rate[iO];
        if (timing->phase[iP] >= 0.0f) oP.phase = timing->phase[iP];
        if (timing->phase[iO] >= 0.0f) oO.phase = timing->phase[iO];
    }
    oP.origin = oO.origin = true;
    oP.pos[0] = oO.pos[0] = at.x;
    oP.pos[1] = oO.pos[1] = at.y;
    oP.pos[2] = oO.pos[2] = at.z;
    oP.rot[2] = oO.rot[2] = h;
    if (place == 0) {
        oO.pos[0] = at.x - std::sin(rad) * dist;
        oO.pos[1] = at.y + std::cos(rad) * dist;
        oO.rot[2] = h >= 180.0f ? h - 180.0f : h + 180.0f;
    } else if (place == 1) {
        oO.pos[0] = at.x + std::cos(rad) * dist;
        oO.pos[1] = at.y + std::sin(rad) * dist;
    }
    if (g_pairNoCollide) {
        // The two capsules overlap on one origin and the game pushes the peds 0.49 m apart along the line between
        // where they stood (2026-12-08: the pair's order flipped from start to start; flag 0x200 does not stop it).
        std::uint64_t r[4] = {};
        Call("SET_ENTITY_NO_COLLISION_ENTITY", {player.first, player.second, partner.first, partner.second, 0}, r);
        Call("SET_ENTITY_NO_COLLISION_ENTITY", {partner.first, partner.second, player.first, player.second, 0}, r);
    }
    PlayOn(0, player, dP, cP, oP);
    PlayOn(1, partner, dO, cO, oO);
    hcv::wait(0);
    if (!g_pairQuiet)
        Log("together: player %08X/%08X status %d, %s %08X/%08X status %d (%s, %.2f m, heading %.0f)", dP, cP, AnimStatus(player),
            story ? "partner (story)" : "partner (person)", dO, cO, AnimStatus(partner),
            place == 0 ? "face to face" : place == 1 ? "side by side" : "same spot", dist, h);
    return true;
}

// Partner bookkeeping: an NPC partner gets its reactions back when stopped.
PedKey g_npcPartner{0, 0};

void ReleaseNpcPartner() {
    if (!g_npcPartner.first) return;
    std::uint64_t r[4] = {};
    Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {g_npcPartner.first, g_npcPartner.second, 0}, r);
    g_npcPartner = {0, 0};
}

void StopAnimsMenu() {
    StopAnims();
    ReleaseNpcPartner();
    Status("Animation stopped");
}

void BringPartnerMenu() {
    PedKey p{0, 0};
    bool story = false;
    PedKey who = Partner(story);
    if (BringPartner(1.0f, &p)) {
        if (!story) g_npcPartner = p;
        Status("%s is in front of you", g_sel.first && p == g_sel ? "The selected ped" : story ? "The other character" : "The nearest person");
    }
    (void)who;
}

bool IsMale(const PedKey& ped) {
    std::uint64_t r[4] = {};
    return Call("IS_PED_MALE", {ped.first, ped.second}, r) && (r[0] & 0xFF) != 0;
}

// (Order 45) The player takes the woman's part of a pair (the second: Lucia's clips): as Lucia (story character 0), or
// as a woman who is no story character with a man as the partner (a model a trainer gave the player). Jason, a man,
// or a woman with a woman as the partner plays the first part.
bool PlayerTakesHerPart(const PedKey& player, const PedKey& partner) {
    const int c = CharOf(player);
    if (c >= 0) return c == 0;
    return player.first && !IsMale(player) && partner.first && IsMale(partner);
}

// The entry's version for this ped: the twin (dict2/clip2) when the entry is for the other gender.
void VersionFor(const AnimEntry& e, const PedKey& ped, std::uint32_t& dict, std::uint32_t& clip) {
    dict = NameHash(e.dict);
    clip = NameHash(e.clip);
    if ((e.who == 'm' || e.who == 'f') && !e.dict2.empty()) {
        int c = CharOf(ped);
        bool male = c == 1 ? true : c == 0 ? false : IsMale(ped);
        if ((e.who == 'm') != male) {
            dict = NameHash(e.dict2);
            clip = NameHash(e.clip2);
        }
    }
}

void PlayEntry(const AnimEntry& e) {
    AnimOpts o;
    o.loop = g_animMode == 0 ? e.loop : g_animMode == 1;
    if (e.who == 'p') {
        // a pair: placed as the menu says (face to face by default)
        PedKey before = g_npcPartner;
        bool story = false;
        PedKey partner = Partner(story);
        int place = g_pairPlace == 0 ? (e.place == 's' ? 1 : e.place == 'o' ? 2 : 0) : g_pairPlace - 1;
        if (PlayPair(NameHash(e.dict), NameHash(e.clip), NameHash(e.dict2), NameHash(e.clip2), o, place, g_pairDist)) {
            if (!story) {
                if (before.first && !(before == partner)) ReleaseNpcPartner();
                g_npcPartner = partner;
            }
            Status("Together: %s · %s", e.group.c_str(), e.label.c_str());
        }
        return;
    }
    if (g_animOn == 1) {
        // me + partner, side by side (the partner a metre to my right, facing the same way)
        PedKey me = PlayerPed();
        bool story = false;
        PedKey partner = Partner(story);
        if (!partner.first) { Status("Me + partner: %s", NoPartner().c_str()); return; }
        if (!story) { HoldStill(partner); g_npcPartner = partner; }
        std::uint32_t d0, c0, d1, c1;
        VersionFor(e, me, d0, c0);
        VersionFor(e, partner, d1, c1);
        if (!EnsureDict(d0) || (d1 != d0 && !EnsureDict(d1))) { Status("Animation: the dictionary did not load"); return; }
        // Each plays from its own origin (the task places the ped; teleporting it first cancels the new task):
        // me where I stand, the partner a metre to my right, both facing my way.
        Vec3f at;
        float h = 0;
        AnimOpts o0 = o, o1 = o;
        if (PosOf(me, at, h)) {
            const float kPi = 3.14159265f;
            o0.origin = o1.origin = true;
            o0.pos[0] = at.x;
            o0.pos[1] = at.y;
            o0.pos[2] = at.z;
            o1.pos[0] = at.x + std::cos(h * kPi / 180.0f) * 1.0f;
            o1.pos[1] = at.y + std::sin(h * kPi / 180.0f) * 1.0f;
            o1.pos[2] = at.z;
            o0.rot[2] = o1.rot[2] = h;
        }
        PlayOn(0, me, d0, c0, o0);
        PlayOn(1, partner, d1, c1, o1);
        Status("Playing on you and %s: %s · %s", story ? "the other character" : "the nearest person", e.group.c_str(), e.label.c_str());
        return;
    }
    PedKey ped = g_animOn == 0 ? PlayerPed() : g_animOn == 4 ? Selected() : StoryPed(g_animOn == 2 ? 0 : 1);
    if (!ped.first) {
        Status("Animation: %s", g_animOn == 4 ? "no ped selected (Select a ped, or numpad 9 in the menu)"
                                : g_animOn == 2 ? "Lucia was not found" : g_animOn == 3 ? "Jason was not found" : "the player was not found");
        return;
    }
    if (g_animOn == 4 && CharOf(ped) < 0 && !(ped == PlayerPed())) {
        // a person keeps still for it (and gets their reactions back on Stop)
        if (g_npcPartner.first && !(g_npcPartner == ped)) ReleaseNpcPartner();
        HoldStill(ped);
        g_npcPartner = ped;
    }
    std::uint32_t d, c;
    VersionFor(e, ped, d, c);
    int st = PlaySolo(ped, d, c, o);
    if (st >= 0) Status("Playing: %s · %s%s", e.group.c_str(), e.label.c_str(), st == 7 ? " (ended at once)" : "");
}
