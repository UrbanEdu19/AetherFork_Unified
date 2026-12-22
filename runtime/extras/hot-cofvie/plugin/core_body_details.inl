// SPDX-License-Identifier: GPL-3.0-or-later
// Catalogue layout and adult-model checks adapted from viper-mods/mod-appearance-menu.
// (Hot CofVIe: the adult-model check is the core's AdultPed now, core_engine.inl, with the game's age filter
// beside it; every use here asks it, and that the ped is alive, as this file's own check did.)
// Body styles use Hot CofVIe's existing outfit collection and restore path.
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl: "bridge_script" tells scripts
bool HcUndressedForScene(const PedKey& ped);   // core_hotcoffee.inl: undressed by a scene, dressed again at its end
namespace bodyshape { void Draw(hcv::ui::Menu& menu, hcv::ui::Page& page, const PedKey& ped); }   // core_bodyshape.inl

namespace body_details {
constexpr std::uint8_t catalogue_head[] = {0x48, 0x8b, 0x35, 0x30, 0x01, 0xd1, 0x06};
PedKey shown{};

template<typename T> bool read(std::uintptr_t at, T& value) {
    return ReadOk(reinterpret_cast<const void*>(at), &value, sizeof(value));
}

std::unordered_map<std::uint32_t, std::uintptr_t> Catalogue() {
    std::unordered_map<std::uint32_t, std::uintptr_t> result;
    if (!CodeIs(0x03E46589, catalogue_head, sizeof(catalogue_head))) return result;
    std::uintptr_t table = 0, records = 0, groups = 0;
    std::uint32_t count = 0;
    std::uint8_t ready = 0;
    if (!read(g_base + 0x0AB566C0, table) || !table || !read(table + 0x28, ready) || ready != 1 ||
        !read(table + 0x10, records) || !read(table + 0x18, count) || !read(table + 0x20, groups)) return result;
    count &= 0x0FFFFFFF;
    if (!count || count > 0x10000 || (count & (count - 1)) != 0) return result;
    std::vector<std::array<std::uint8_t, 0xD0>> slots(count);
    if (!ReadOk(reinterpret_cast<const void*>(groups), slots.data(), slots.size() * sizeof(slots.front()))) return result;
    for (const auto& group : slots) {
        for (std::size_t i = 0; i < 16; ++i) {
            if (group[i] >= 0x80) continue;
            std::uint32_t fields[2]{};
            std::memcpy(fields, group.data() + 16 + 12*i, sizeof(fields));
            if (fields[1] < count*16) result.emplace(fields[0], records + fields[1]*0x58);
        }
    }
    return result;
}

const char* Label(std::uint32_t kind) {
    switch (kind) {
    case 0x2A7A13A4: return "Penis shape";
    case 0xC8BC4E01: return "Vulva shape";
    case 0x560BFB65: return "Nipple shape";
    case 0xDC6B933B: return "Alternate nipple shape";
    case 0x0458B227: return "Areola";
    case 0x8C8F5410:
    case 0xA228CC57: return "Pubic hair";
    case 0xCEAA17C8: return "Pubic hair colour";
    default: return nullptr;
    }
}

using DetailRecords = std::unordered_map<std::uint32_t, std::uintptr_t>;

const std::map<std::uint32_t, const char*> morphKinds = {
#include "body_morph_kinds.inl"
};

std::uintptr_t DetailParent(const DetailRecords& records, std::uintptr_t record) {
    std::uint32_t parent = 0;
    if (!read(record + 4, parent) || !parent) return 0;
    const auto found = records.find(parent);
    return found == records.end() ? 0 : found->second;
}

std::uint32_t RecordKind(const DetailRecords& records, std::uintptr_t record) {
    for (int depth = 0; record && depth < 8; ++depth, record = DetailParent(records, record)) {
        std::uint32_t kind = 0;
        if (!read(record + 0x18, kind)) return 0;
        if (kind) return kind;
    }
    return 0;
}

struct BaseDetail {
    std::uint32_t item, kind;
    const char* label;
    std::uint32_t variant = 0x44E21C90;
    std::uint64_t model = 0;
};

const std::string& DrawableName(std::uint64_t hash) {
    static const auto names = [] {
        std::unordered_map<std::uint64_t, std::string> result;
        std::ifstream f(g_dir + "body_drawable_names.tsv");
        std::string line;
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.size() < 18 || line[16] != '	' || line.find_first_not_of("0123456789ABCDEFabcdef") != 16) continue;
            result.emplace(std::strtoull(line.c_str(), nullptr, 16), Trim(line.substr(17)));
        }
        return result;
    }();
    static const std::string missing;
    const auto found = names.find(hash);
    return found == names.end() ? missing : found->second;
}

std::string StyleLabel(std::uint32_t style) {
    for (const auto* name : {"Base", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v8", "v9"}) {
        if (static_cast<std::uint32_t>(hcv_engine_hash(name)) == style) return name;
    }
    return WardrobeLabel(style);
}

// VISF's verified chest and lower-body item identifiers. These entries use the game's Base variant.
constexpr BaseDetail base_details[] = {
    {0xC4A50FF5, 0x560BFB65, "Nipples | Lucia"},
    {0x768F20FB, 0x560BFB65, "Nipples | Mandy"},
    {0xC4F3ABEA, 0x560BFB65, "Nipples | Vicki"},
    {0x42D6759A, 0x560BFB65, "Nipples | Deep brown"},
    {0xC13281A0, 0x560BFB65, "Nipples | Olive"},
    {0x1E0360B1, 0x560BFB65, "Nipples | Fair"},
    {0x5B0D65BE, 0x0458B227, "Areolas | Light"},
    {0xB6EB5CA8, 0x0458B227, "Areolas | Tan"},
    {0xB3ACD627, 0x0458B227, "Areolas | Deep brown"},
    {0xB3339615, 0x0458B227, "Areolas | Deep brown alt"},
    {0x7998A2D4, 0x0458B227, "Areolas | Warm"},
    {0x5BA5864B, 0xC8BC4E01, "Vulva | Lucia"},
    // (2026-12-14, Order 20) the five below 5BA5864B are refused by this game's build on every model (four have no
    // catalogue record): kept for their kind only; the people data no longer names them
    {0x1EE1EFB2, 0xC8BC4E01, "Vulva | Mandy"},
    {0x0D0F4C0D, 0xC8BC4E01, "Vulva | Vicki"},
    {0xCDA1A082, 0xC8BC4E01, "Vulva | Deep brown"},
    {0x2B55A578, 0xC8BC4E01, "Vulva | Olive"},
    {0xF4E0C036, 0xC8BC4E01, "Vulva | Fair"},
    {0x1058A252, 0xA228CC57, "Pubic hair | Base"},
    // (1.3.1) Jason's own penis shape: the one the game's genital whitelist allows beside Lucia's (VICBBE's notes,
    // CREDITS.md); worn by Jason and a street man in 2026-12-13's survey; a scene's man without genitals gets it
    {0x7D49E472, 0x2A7A13A4, "Penis | Jason"}
};

std::uint32_t DetailKind(std::uint32_t item) {
    for (const auto& detail : base_details)
        if (item == detail.item) return detail.kind;
    static std::unordered_map<std::uint32_t, std::uint32_t> kinds;
    static std::size_t scanned = 0;   // the catalogue's records when the kinds were read
    static DWORD nextScan = 0;
    const DWORD now = GetTickCount();
    // (Hot CofVIe) read again while the game is still filling its catalogue: read once at load (19,830 records of
    // 28,928, 2026-12-13) it left later items without a kind ("?" rows, details taken for clothing)
    if (static_cast<LONG>(now - nextScan) >= 0) {
        nextScan = now + (kinds.empty() ? 1000 : 5000);
        const auto records = Catalogue();
        if (records.size() != scanned) {
            scanned = records.size();
            kinds.clear();
        }
        if (kinds.empty()) {
            for (const auto& [id, record] : records) {
                std::uint32_t recorded = 0;
                const auto kind = RecordKind(records, record);
                if ((Label(kind) || morphKinds.count(kind)) && read(record, recorded) && recorded == id)
                    kinds.emplace(id, kind);
            }
        }
    }
    const auto found = kinds.find(item);
    return found == kinds.end() ? 0 : found->second;
}

std::uint32_t DetailFamily(std::uint32_t kind) {
    switch (kind) {
    case 0x2A7A13A4:
    case 0xC8BC4E01:
        return 0x2A7A13A4;
    case 0x560BFB65:
    case 0xDC6B933B:
        return 0x560BFB65;
    case 0x8C8F5410:
    case 0xA228CC57:
        return 0x8C8F5410;
    default:
        return kind;
    }
}


// ---------------------------------------------------------------- (Hot CofVIe) what a body can wear
// Found in the game 2026-12-13 (Jason, Lucia, a street woman and a street man, each style checked 2.5 s after it was
// put on, with pictures):
//  - sex: the items' property 3A57A0FC is 6D155A1B on every vulva, nipple and alternate nipple item and on the four fr1
//    pubic hairs, and on nothing else (1C2B2213 on the rest: penis shapes, but also areolas and hair colours, so it is
//    not "male"); a penis shape is male. Hair drawn for the other body (an mr1 hair on a woman) held but did not show.
//    So: penis shapes for men; vulva, nipple and alternate nipple shapes and items tagged 6D155A1B, or whose drawable
//    is an fr1 / fb1 / fo1 one, for women; mr1 / mb1 / mo1 drawables for men; the rest for both.
//  - whether an item can be worn at all is not in the catalogue as far as it could be read: of 22 mr1 penis shapes
//    only 7D49E472 and its variants were worn (by Jason and a street man); the others were left out of the built set
//    ("unavailable for this outfit") or built and then dropped by the game, the same on every body; one with the same
//    record and properties as 7D49E472 (F0B420A0) too. So each one put on is checked 1.5 s later: one the look does
//    not hold has the look before put back (it took the old part off first) and is left out for that model from then
//    on (this session), and says so once.
// Sex: -1 female, +1 male, 0 either.
std::uint32_t ItemTag(const DetailRecords& catalogue, std::uint32_t item) {
    const auto found = catalogue.find(item);
    for (auto rec = found == catalogue.end() ? 0 : found->second; rec; rec = DetailParent(catalogue, rec)) {
        std::uintptr_t props = 0;
        std::uint16_t np = 0;
        if (!read(rec + 0x30, props) || !props || !read(rec + 0x38, np) || np > 64) continue;
        for (std::uint16_t i = 0; i < np; ++i) {
            std::uint32_t name = 0, tag = 0;
            std::uintptr_t value = 0;
            if (read(props + i * 24, name) && name == 0x3A57A0FC && read(props + i * 24 + 16, value) && value && read(value, tag))
                return tag;
        }
    }
    return 0;
}

int DetailSex(const DetailRecords& catalogue, std::uint32_t item, std::uint32_t kind, std::uint64_t model) {
    switch (kind) {
    case 0x2A7A13A4: return 1;                                  // penis shape
    case 0xC8BC4E01: case 0x560BFB65: case 0xDC6B933B: return -1;   // vulva, nipple, alternate nipple shape
    default: break;
    }
    if (ItemTag(catalogue, item) == 0x6D155A1B) return -1;
    const std::string& name = model ? DrawableName(model) : std::string();
    for (const char* f : {"_fr1_", "_fb1_", "_fo1_"})
        if (name.find(f) != std::string::npos) return -1;
    for (const char* m : {"_mr1_", "_mb1_", "_mo1_"})
        if (name.find(m) != std::string::npos) return 1;
    return 0;
}

bool SexFits(int sex, const PedKey& ped) { return sex == 0 || (sex > 0) == IsMale(ped); }

std::set<std::pair<std::uint32_t, std::uint64_t>> failed;   // (model, item key) the game would not wear, this session

std::uint32_t PedModel(const PedKey& ped) {
    std::uint64_t m[4] = {};
    return ped.first && Call("GET_ENTITY_MODEL", {ped.first, ped.second}, m) ? static_cast<std::uint32_t>(m[0]) : 0;
}

bool Failed(const PedKey& ped, std::uint64_t key) { return failed.count({PedModel(ped), key}) != 0; }

void Fail(const PedKey& ped, std::uint64_t key, const char* why) {
    if (!failed.insert({PedModel(ped), key}).second) return;
    Log("body details: %08X:%08X %s on model %08X: left out for it this session", static_cast<std::uint32_t>(key),
        static_cast<std::uint32_t>(key >> 32), why, PedModel(ped));
}

// The one put on last, checked a moment later (Tick): the look before it, to put back.
struct Watched {
    bool on = false;
    PedKey ped{0, 0};
    std::uint64_t key = 0;
    Items before;
    DWORD at = 0;
    DWORD started = 0;    // (1.3.1) when it was put on
    bool again = false;   // (1.3.1) not on at the first check: checked again later
} watched;

// (1.3.1, a player's report: the list of shapes "all disappeared one by one when I was selecting them") A pick is
// checked 1.5 s after it, and when it is not on yet, again at 4 s before it is left out for the model (a slow build,
// or a second pick's build queued behind the first, read as "dropped" before); a new pick waits for the check.
constexpr DWORD kWatchFirstMs = 1500, kWatchAgainMs = 4000;
enum class WatchVerdict { Held, Again, Dropped };
WatchVerdict WatchCheck(bool on, bool again) { return on ? WatchVerdict::Held : again ? WatchVerdict::Dropped : WatchVerdict::Again; }

// True (and the status says so) while the last pick is still being checked: the new one is not put on
bool PickBusy() {
    if (!watched.on) return false;
    Status("Body details: one moment: the last style is still being checked (up to 4 s)");
    return true;
}

void Watch(const PedKey& ped, std::uint64_t key, const Items& before) {
    const DWORD now = GetTickCount();
    watched = {true, ped, key, before, now + kWatchFirstMs, now, false};
}

// (Hot CofVIe) a profile's items (`bodydetails profile`), put on one style a build as the survey does (2026-12-14, the
// release check: three in one build left Valeria's nipple dropped and reset Pricilla Pace's look, where the survey,
// one style a build, had the same styles hold on the same models)
struct ProfileStep {
    std::uint64_t key = 0;
    std::uint32_t kind = 0;
    std::size_t verdict = 0;   // its place in `verdicts`
    bool record = false;       // its catalogue record when the profile began (tag::Explain's line)
};
struct ProfileWatch {
    bool on = false;
    PedKey ped{0, 0};
    std::vector<ProfileStep> steps;
    std::size_t i = 0;
    int phase = 0;          // 0: the step's build at `at`; 1: its check at `at`; 2: a reset's put-back checked
    Items before;           // her look at the start
    Items stepBefore;       // her look before this step's build
    Items carry;            // her own items of a family whose style did not hold: back with the next build
    DWORD at = 0, judgeUntil = 0, backUntil = 0;
    bool built = false;     // the step's item was in her look after its build (read back up to 1.5 s)
    std::size_t asked = 0;  // the items asked for (those left out for the model before count as not held)
    std::vector<std::pair<std::uint64_t, std::string>> verdicts;   // the styles in the order given: held, native, ...
    bool remember = true;   // a refusal kept for her model this session (`try`: not: a scene's partner, review 2026-12-15)
} profileWatched;

// (review 2026-12-15) A scene's partner's body details (core_hotcoffee.inl HcPartnerBody): the scripts hold her tone's
// source model first, as a meetup's (Olive nipples were refused on a person made without them, and that refusal then
// kept them off her model for the session), and start the profile when it is loaded; when no profile for her comes
// from them in kAskScriptsMs (no scripts), it is started here as before
constexpr DWORD kAskScriptsMs = 14000;
struct ProfileAsked {
    bool on = false;
    PedKey ped{0, 0};
    std::string arg;   // the profile's own arguments
    DWORD until = 0;
} profileAsked;
// (2026-12-14) A put-back's result read back for up to kBackLongest before it is judged: "N of her own items still
// changed after the put-back" was said of 22 people in the survey, and on Vanessa all 39 were back a few seconds later
constexpr DWORD kBackLongest = 6000, kBackEvery = 500;
constexpr DWORD kProfileJudge = 6000;   // ms after a step's build: its result is read again until then
constexpr DWORD kProfileRest = 2000;    // ms from a step's build to its first check (as the survey's)

// (2026-12-14) Models whose look reset after our build (her clothes changed): the profile is left off them for the
// session (the lead: one strip and put-back on the street is one too many; not again on the same model).
// `bodydetails forget` empties this list and the failed styles' (tests: a model tried again without a restart).
std::set<std::uint64_t> resetModels;

// The profile's last word for the scripts (the meetup's test says what held, and why the rest did not):
// "bodydetails profile <lo> <hi> held N of M[: <why>]"
void ProfileSay(const PedKey& ped, std::size_t held, std::size_t of, const char* why) {
    char b[240];
    std::snprintf(b, sizeof b, "bodydetails profile %016llX %016llX held %zu of %zu%s%s", static_cast<unsigned long long>(ped.first),
                  static_cast<unsigned long long>(ped.second), held, of, why && *why ? ": " : "", why ? why : "");
    ::BridgeAppend("bridge_script", b);
}

// Her own CLOTHES of the look before that she does not wear now: not body details, not her persistent body items (skin,
// head, hair: BodyOf). Whether each is on her: her equipped state, the copy for the variant or when the native gives no
// answer (ItemOn; 2026-12-14, `lookcheck`: on Pricilla Pace the copy and her equipped state agreed: a build of ours took
// 13 of her own items off for good, the keeper did not bring them back).
std::size_t OwnChanged(const PedKey& ped, const Items& before, const Items& copy, const Body& body) {
    std::size_t changed = 0;
    for (const auto item : before)
        if (!DetailKind(static_cast<std::uint32_t>(item)) && KindOf(item, body) != Kind::Body && !ItemOn(ped, item, copy)) ++changed;
    return changed;
}

// The build's own list (the host's record of the request just worn: Dress, WearRequest) has `key`: the game's build kept
// it. Empty record (the host does not record): the copy read back up to 1.5 s, as before (2026-12-14, `looklike`: the copy
// shows a worn request some frames after the wear)
bool BuiltWith(const PedKey& ped, std::uint64_t key) {
    const Items rec = HostLook(ped, 0);
    if (!rec.empty()) return HasItem(rec, key);
    for (int i = 0; i < 15; ++i) {
        if (HasItem(CopyLook(ped, kCopyAll), key)) return true;
        hcv::wait(100);
    }
    return false;
}

std::string Hex8(std::uint64_t key) {
    char b[12];
    std::snprintf(b, sizeof b, "%08X", static_cast<std::uint32_t>(key));
    return b;
}

// ---------------------------------------------------------------- (1.3.1) the game's content tag for tone parts
// From VICBBE's and modmee's notes (CREDITS.md, knowledge; no code of theirs): the game takes a women's lower layer
// other than Lucia's own (5BA5864B) into a look only while the lower layers' content tag is on (its own list allows
// Lucia's and Jason's parts), and its look capture leaves such a part out while the tag is off: the apps' people's
// tone vulvas were refused for that (2026-12-14). So the tag is on only while a part that needs it is being built, or
// is worn by someone the body-details way put it on (checked once a second); off when nobody wears one (a scene's end,
// a build that did not hold), at the core's shutdown, and at its start when the kept state says this core's last
// copy left it on. Never switched off when the game or another mod had it on first. Each change logged. Dev's "Body
// parts: the game's content tag" off: never touched. The game's functions are called by address, their first bytes
// tested first (another game build: never), under the clothing lock, a fault caught.
namespace tag {
constexpr std::uintptr_t kRvaEnable = 0x02776A40, kRvaDisable = 0x027745D0, kRvaSet = 0x078A94D8, kRvaLockObject = 0x07895AB8,
                         kRvaLock = 0x00004B40, kRvaUnlock = 0x04D9DAB0;
constexpr std::uint64_t kLower = 0xE70F1EC058679A99ull;
constexpr std::uint32_t kPlainType = 0x44E21C90;   // the plain type: Modmee puts every bare layer on with it
constexpr std::uintptr_t kRvaItemTag = 0x03E49960;   // (item, type, 0) -> the item's entry, its content tag at +8
bool g_use = true;                // Dev: Body parts: the game's content tag
HC_OPTION("bodytag", g_use)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_ours = false;              // on by this mod (so this mod puts it off)
std::set<PedKey> g_wearers;       // people the body-details way put such a part on
int g_ok = -1;                    // the functions' bytes: -1 not tested yet, 0 not this build's, 1 tested
DWORD g_onAt = 0;                 // when this mod last switched it on

// A part that needs the tag: a vulva shape other than Lucia's own, a penis shape other than Jason's own
bool Needs(std::uint64_t key) {
    const auto item = static_cast<std::uint32_t>(key);
    const std::uint32_t family = DetailFamily(DetailKind(item));
    if (family != DetailFamily(0xC8BC4E01)) return false;
    return item != 0x5BA5864Bu && item != 0x7D49E472u;
}

// The bookkeeping (no game in it): 0 nothing, 1 switch it on, 2 switch it off; `ours` follows
int Decide(bool use, bool want, bool onNow, bool& ours) {
    if (!use || !want) {
        if (!ours) return 0;
        ours = false;
        return onNow ? 2 : 0;
    }
    if (onNow) return 0;   // on already: the game's or another mod's (not ours to put off), or ours
    ours = true;
    return 1;
}

bool Ready() {
    if (g_ok >= 0) return g_ok == 1;
    const std::pair<std::uintptr_t, std::vector<std::uint8_t>> wants[] = {
        {kRvaEnable, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48}},
        {kRvaDisable, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x35, 0x01, 0x4F, 0x13, 0x05}},
        {kRvaLock, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C}},
        {kRvaUnlock, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF}}};
    g_ok = g_base ? 1 : 0;
    for (const auto& [rva, bytes] : wants) {
        std::uint8_t have[16] = {};
        if (!g_ok || !ReadOk(reinterpret_cast<const void*>(g_base + rva), have, bytes.size()) ||
            std::memcmp(have, bytes.data(), bytes.size()) != 0)
            g_ok = 0;
    }
    if (!g_ok) Log("body details: the game's content tag functions are not where this game build has them: the tag is not touched");
    return g_ok == 1;
}

// 1 on, 0 off, -1 cannot tell (the game's set of enabled tags: a count at +4, the tags from the pointer at +8)
int On() {
    if (!Ready()) return -1;
    std::uint32_t n = 0;
    std::uintptr_t data = 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaSet + 4), &n, sizeof n) || n > 4096) return -1;
    if (n == 0) return 0;
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaSet + 8), &data, sizeof data) || data < 0x10000) return -1;
    for (std::uint32_t i = 0; i < n; ++i) {
        std::uint64_t t = 0;
        if (!ReadOk(reinterpret_cast<const void*>(data + i * 8ull), &t, sizeof t)) return -1;
        if (t == kLower) return 1;
    }
    return 0;
}

// The switch under the clothing lock (LockedGuarded, core_engine.inl: the lock let go even after a fault)
int TagWorkRun(void* fn) {
    reinterpret_cast<void (*)(std::uint64_t)>(*static_cast<std::uintptr_t*>(fn))(kLower);
    return 1;
}
int CallGuarded(std::uintptr_t base, bool on) {
    std::uintptr_t fn = base + (on ? kRvaEnable : kRvaDisable);
    return LockedGuarded(reinterpret_cast<GameLockFn>(base + kRvaLock), reinterpret_cast<GameLockFn>(base + kRvaUnlock),
                         reinterpret_cast<void*>(base + kRvaLockObject), TagWorkRun, &fn);
}

void Keep() {   // across a core reload (the host's kept state): whether this core left it on
    if (g_host && g_host->state_set) g_host->state_set("bodytag", &g_ours, sizeof g_ours);
}

void Apply(bool want, const char* why) {
    if (!g_use && !g_ours) return;
    const int on = On();
    if (on < 0) return;
    const int act = Decide(g_use, want, on == 1, g_ours);
    if (act == 0) return;
    if (CallGuarded(g_base, act == 1) < 0) {
        g_ok = 0, g_ours = false;
        Log("body details: the game's content tag faulted: not touched again until the game restarts");
        return;
    }
    Keep();
    if (act == 1) g_onAt = GetTickCount();
    Log("body details: the game's content tag %s (%s)", act == 1 ? "on" : "off", why);
}

// (2026-12-15, the lead's look: the tag on, the olive, deep brown and fair vulvas still refused on Valeria's model) what
// else must be true when such a part is built, in one log line a build: (1) its catalogue record (none: no model whose
// wardrobe holds it is in memory; Modmee's notes: a layer exists for the game only while such a model is loaded, and
// Order 20 found four of the five without a record); (2) the game's own content-tag lookup for the item and the type
// asked, and for the plain type 44E21C90 (Modmee puts every bare layer on with that one; none: the game knows no such
// item and type now); (3) the tag now, and how long before the build it went on. Read only: nothing is changed by it.
std::uintptr_t ItemTagEntryGuarded(std::uintptr_t base, std::uint32_t item, std::uint32_t type) {   // plain data only
    __try {
        return reinterpret_cast<std::uintptr_t (*)(std::uint32_t, std::uint32_t, std::uint32_t)>(base + kRvaItemTag)(item, type, 0u);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ~std::uintptr_t{0};
    }
}

std::string GameTagOf(std::uint32_t item, std::uint32_t type) {
    static int ok = -1;
    if (ok < 0) {
        const std::uint8_t want[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x89, 0xD6, 0x89, 0xCA, 0x44, 0x89, 0xC3};
        std::uint8_t have[sizeof want] = {};
        ok = g_base && ReadOk(reinterpret_cast<const void*>(g_base + kRvaItemTag), have, sizeof have) &&
             std::memcmp(have, want, sizeof want) == 0;
    }
    if (!ok) return "not this game build's lookup";
    const std::uintptr_t entry = ItemTagEntryGuarded(g_base, item, type);
    if (entry == ~std::uintptr_t{0}) { ok = 0; return "the lookup faulted (not asked again)"; }
    if (entry < 0x10000) return "none";
    std::uint64_t t = 0;
    if (!ReadOk(reinterpret_cast<const void*>(entry + 8), &t, sizeof t)) return "unreadable";
    char text[40];
    std::snprintf(text, sizeof text, "%016llX%s", static_cast<unsigned long long>(t), t == kLower ? " (the lower layers')" : t ? "" : " (no tag)");
    return text;
}

void Explain(std::uint64_t key, bool record) {   // record: read by Profile() from its one catalogue read
    const auto item = static_cast<std::uint32_t>(key), type = static_cast<std::uint32_t>(key >> 32);
    const int on = On();
    char since[48] = "";
    if (on == 1 && g_ours && g_onAt) std::snprintf(since, sizeof since, ", switched on %lu ms before the build", GetTickCount() - g_onAt);
    const std::string asked = GameTagOf(item, type);
    const std::string plain = type == kPlainType ? std::string("(the same)") : GameTagOf(item, kPlainType);
    Log("body details: building %08X:%08X: catalogue record %s; the game's content tag for it %s, for %08X:%08X %s; the tag %s%s",
        item, type, record ? "yes" : "NONE (no model whose wardrobe holds it is in memory)", asked.c_str(), item, kPlainType,
        plain.c_str(), on == 1 ? (g_ours ? "on (ours)" : "on (not ours)") : on == 0 ? "OFF" : "unreadable", since);
}

// Once a second: on while someone the body-details way gave such a part still wears it
void Tick() {
    static DWORD at = 0;
    const DWORD now = GetTickCount();
    if (now - at < 1000 || (!g_ours && g_wearers.empty())) return;
    if (profileWatched.on) return;   // a build of ours is still being judged: the part may not read back yet
    at = now;
    bool worn = false;
    for (auto it = g_wearers.begin(); it != g_wearers.end();) {
        bool wears = false;
        if (PedAlive(*it))
            for (std::uint64_t k : CopyLook(*it, kCopyAll)) wears = wears || Needs(k);
        if (wears) worn = true, ++it;
        else it = g_wearers.erase(it);
    }
    Apply(worn, worn ? "worn" : "nobody wears a part that needs it");
}
}  // namespace tag

// `bodydetails outfits <model, 16 hex>` (2026-12-15, tests and the people data's source_outfits): the game's own list of a
// model's outfits, read only. A body part exists for the game only while a model whose wardrobe holds it is in memory
// (Modmee's notes, ideas only), and a model's parts may sit in different outfits of it: the scripts hold a source
// model's outfits (hotcofvie_hold.luau) from this list. Its outfit-list function (game+0xFB4C70: model -> list, a count
// at +4, entries of 0x20 from the pointer at +8, the outfit at +0, the game's own pick at +0x18) is tested byte by byte
// first; a fault is caught. Adult models only (the archetype part of the adult check).
// NOT TRUSTED YET (2026-12-15, the lead's look): the three nudist owner models gave the same 30 outfits, every one
// "picked", among them Pricilla Pace's 3F4D392B and the nudist's 13B56228, but not Pricilla's 31979DC0 nor Vicki's
// C9754ACF: either the game's answer for any model (a miss) or one wardrobe the nudist models share. The line gives the
// list's address so two answers can be told apart; nothing reads it into the data until a non-nudist model (cs_vicki
// 63073D1EE4A0783A, her C9754ACF) answers its own.
std::uintptr_t OutfitListGuarded(std::uintptr_t base, std::uint64_t model) {   // plain data only
    __try {
        return reinterpret_cast<std::uintptr_t (*)(std::uint64_t)>(base + 0x00FB4C70)(model);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ~std::uintptr_t{0};
    }
}

void ModelOutfits(const std::string& arg) {
    const std::uint64_t model = std::strtoull(arg.c_str(), nullptr, 16);
    const unsigned long long m = model;
    if (!model) { Log("bodydetails outfits %s: not a model (16 hex digits)", arg.c_str()); return; }
    const char* refused = ArchetypeRefusal(ModelArchetype(model));
    if (*refused) { Log("bodydetails outfits %016llX: refused (the adult check: %s)", m, refused); return; }
    static int ok = -1;
    if (ok < 0) {
        const std::uint8_t want[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x3D,
                                     0xC2, 0x49, 0x8F, 0x06, 0x48, 0x85, 0xFF, 0x0F, 0x94, 0xC0};
        std::uint8_t have[sizeof want] = {};
        ok = g_base && ReadOk(reinterpret_cast<const void*>(g_base + 0x00FB4C70), have, sizeof have) &&
             std::memcmp(have, want, sizeof want) == 0;
    }
    if (!ok) { Log("bodydetails outfits %016llX: the outfit list's function is not this game build's (not asked)", m); return; }
    const std::uintptr_t list = OutfitListGuarded(g_base, model);
    if (list == ~std::uintptr_t{0}) { ok = 0; Log("bodydetails outfits %016llX: the lookup faulted (not asked again)", m); return; }
    std::uint32_t n = 0;
    std::uintptr_t data = 0;
    if (list < 0x10000 || !ReadOk(reinterpret_cast<const void*>(list + 4), &n, sizeof n) ||
        !ReadOk(reinterpret_cast<const void*>(list + 8), &data, sizeof data) || data < 0x10000 || n == 0 || n > 1024) {
        Log("bodydetails outfits %016llX: none (the game has no outfit list for it now)", m);
        return;
    }
    std::string text;
    std::uint32_t listed = 0;
    for (std::uint32_t i = 0; i < n; ++i) {
        std::uint32_t outfit = 0;
        std::uint8_t pick = 0;
        if (!ReadOk(reinterpret_cast<const void*>(data + 0x20ull * i), &outfit, sizeof outfit)) break;
        ReadOk(reinterpret_cast<const void*>(data + 0x20ull * i + 0x18), &pick, sizeof pick);
        if (!outfit) continue;
        char one[16];
        std::snprintf(one, sizeof one, " %08X%s", outfit, pick ? "*" : "");
        text += one, ++listed;
    }
    Log("bodydetails outfits %016llX: %u outfit(s):%s (* the game's own pick; the list at +%llX)", m, listed, text.c_str(),
        static_cast<unsigned long long>(list - g_base));
}

// The last word: every style's verdict (one a held or native style no longer worn now: "lost", a later build took it
// off); her own items of a family that did not hold, put back in one last build when they are still missing
// (review 2026-12-15) A scene's end (HcDressAgain) stops the profile still being put on its partner: what it put on goes
// with the look she is dressed in again, and nothing more is built on her dressed (a street person kept them for good)
bool ProfileCancel(const PedKey& ped, const char* why) {
    if (profileAsked.on && profileAsked.ped == ped) profileAsked.on = false;   // asked of the scripts, not started yet
    auto& w = profileWatched;
    if (!w.on || w.ped != ped) return false;
    w.on = false;
    Log("bodydetails profile: %016llX %016llX: stopped (%s): what it put on goes with her look", static_cast<unsigned long long>(ped.first),
        static_cast<unsigned long long>(ped.second), why);
    return true;
}

void ProfileFinish() {
    auto& w = profileWatched;
    w.on = false;
    const PedKey ped = w.ped;
    if (!PedAlive(ped)) return;
    Items look = CopyLook(ped, kCopyAll);
    if (!w.carry.empty()) {
        std::size_t added = 0;
        for (const auto item : w.carry)
            if (!HasItem(look, item)) look.push_back(item), ++added;
        if (added && Dress(ped, look, "Body details")) look = CopyLook(ped, kCopyAll);
        w.carry.clear();
    }
    std::string text;
    std::size_t held = 0, lost = 0;
    for (auto& [key, verdict] : w.verdicts) {
        if ((verdict == "held" || verdict == "native") && !ItemOn(ped, key, look)) verdict = "lost", ++lost;
        if (verdict == "held" || verdict == "native") ++held;
        text += " " + Hex8(key) + " " + verdict;
    }
    Log("bodydetails profile: %016llX %016llX:%s", static_cast<unsigned long long>(ped.first),
        static_cast<unsigned long long>(ped.second), text.c_str());
    char why[160] = "";
    if (lost) std::snprintf(why, sizeof why, "%zu taken off by a later build", lost);
    else if (held < w.asked) std::snprintf(why, sizeof why, "the rest refused by the game's build or left out for her model");
    ProfileSay(ped, held, w.asked, why);
}

// Every frame: a step's build, its check (2 s after it, then every 0.5 s up to 6 s while it is not on her or her
// clothes are changed), the reset rule per step, a reset's put-back checked
void ProfileTick() {
    auto& w = profileWatched;
    if (!w.on || static_cast<LONG>(GetTickCount() - w.at) < 0) return;
    const PedKey ped = w.ped;
    const DWORD now = GetTickCount();
    if (!PedAlive(ped)) {
        w.on = false;
        Log("bodydetails profile: %016llX %016llX: she is gone", static_cast<unsigned long long>(ped.first),
            static_cast<unsigned long long>(ped.second));
        return;
    }
    if (w.phase == 2) {   // after a reset's put-back: her clothes back? (read again up to 6 s)
        const std::size_t still = OwnChanged(ped, w.before, CopyLook(ped, kCopyAll), BodyOf(ped));
        if (still && static_cast<LONG>(now - w.backUntil) < 0) {
            w.at = now + kBackEvery;
            return;
        }
        char why[140];
        if (still) std::snprintf(why, sizeof why, "the look reset after ours: %zu of her clothes still changed after the put-back", still);
        else std::snprintf(why, sizeof why, "the look reset after ours: put back as she was");
        Log("bodydetails profile: %016llX %016llX: %s", static_cast<unsigned long long>(ped.first),
            static_cast<unsigned long long>(ped.second), why);
        w.on = false;
        ProfileSay(ped, 0, w.asked, why);
        return;
    }
    if (w.i >= w.steps.size()) { ProfileFinish(); return; }
    const ProfileStep step = w.steps[w.i];
    auto sameFamily = [&step](std::uint64_t item) {
        return DetailFamily(DetailKind(static_cast<std::uint32_t>(item))) == DetailFamily(step.kind);
    };
    auto carryFamily = [&]() {   // her own of this family (before the step) back with the next build
        for (const auto item : w.stepBefore)
            if (sameFamily(item) && item != step.key) w.carry.push_back(item);
    };
    if (w.phase == 0) {
        Items look = CopyLook(ped, kCopyAll);
        w.stepBefore = look;
        look.erase(std::remove_if(look.begin(), look.end(), sameFamily), look.end());
        for (const auto item : w.carry)
            if (!sameFamily(item) && !HasItem(look, item)) look.push_back(item);
        w.carry.clear();
        look.push_back(step.key);
        if (tag::Needs(step.key)) {   // (1.3.1) the game takes it only while its content tag is on
            tag::g_wearers.insert(ped);
            tag::Apply(true, "building a part that needs it");
            tag::Explain(step.key, step.record);
        }
        const bool ok = Dress(ped, look, "Body details");
        w.built = ok && BuiltWith(ped, step.key);   // the build's own list
        if (!ok) {
            w.verdicts[step.verdict].second = "not built";
            ++w.i;
            w.at = GetTickCount() + 300;
            return;
        }
        w.phase = 1, w.at = GetTickCount() + kProfileRest, w.judgeUntil = GetTickCount() + kProfileJudge;
        return;
    }
    // phase 1: the step's check
    const Items look = CopyLook(ped, kCopyAll);
    const bool held = ItemOn(ped, step.key, look);
    const std::size_t changed = OwnChanged(ped, w.stepBefore, look, BodyOf(ped));
    if (w.built && (!held || changed) && static_cast<LONG>(now - w.judgeUntil) < 0) {
        w.at = now + 500;
        return;
    }
    if (w.built && changed) {
        // her clothes changed after our build: on a person the game made, the look reset (Pricilla Pace: fishnet
        // sleeves and thigh boots gone). She is put back as she was (her keeper), the profile left off her model.
        const std::uint64_t model = PedModel(ped);
        if (resetModels.insert(model).second)
            Log("bodydetails profile: model %08X resets the look after ours: the profile is left off it this session",
                static_cast<std::uint32_t>(model));
        w.verdicts[step.verdict].second = "reset";
        // (review 2026-12-15) undressed for a scene: back to the look before this style (her own items, still
        // undressed; the scene's end dresses her), never her clothes mid-scene (the scene would undress her again)
        const bool scene = HcUndressedForScene(ped);
        const bool back = scene ? Dress(ped, w.stepBefore, "Body details") : PutBackKept(ped);
        Log("bodydetails profile: %016llX %016llX: %s: %zu of her clothes changed after ours: %s", static_cast<unsigned long long>(ped.first),
            static_cast<unsigned long long>(ped.second), Hex8(step.key).c_str(), changed,
            !back ? "her look before could not be put back"
                  : scene ? "put back as she was before this style (undressed for a scene: dressed at its end)"
                          : "put back as she was (her look before the mod's first change)");
        if (!back) {
            w.on = false;
            ProfileSay(ped, 0, w.asked, "the look reset after ours: her look before could not be put back");
            return;
        }
        w.phase = 2, w.at = now + 1500, w.backUntil = now + kBackLongest;
        return;
    }
    if (!w.built) {
        if (w.remember) Fail(ped, step.key, "refused by the game's build (a profile)");
        else Log("bodydetails profile: %s refused (a scene's partner: not kept for her model)", Hex8(step.key).c_str());
        w.verdicts[step.verdict].second = "refused";
        carryFamily();
    } else if (held) {
        w.verdicts[step.verdict].second = "held";
    } else {
        Fail(ped, step.key, "dropped by the game (a profile)");
        w.verdicts[step.verdict].second = "dropped";
        carryFamily();
    }
    ++w.i, w.phase = 0, w.at = now + 300;
}

// `bodydetails profile <lo> <hi> <item hex>...` (the meetup, hotcofvie_meet.luau, when she has joined): a profile's
// body items (the people data's `body`: nipples, areolas, vulva) on that person, ONE STYLE A BUILD in the order given,
// each read back as the survey reads it (ProfileTick). Only on a living adult (the core's AdultPed); only the base
// details the core knows (base_details; "item:variant" names a variant); only what fits her sex (DetailSex) and was
// not refused or dropped on her model before; a style she wears already is not rebuilt (it counts as held); each
// replaces what she wears of its family. An undress keeps them (they are body items, KindOf). Logged: "put on ...
// (one a build)", then one line with each style's verdict (held, native, refused, dropped, reset, lost: a later
// build took it off); the scripts' last word "bodydetails profile <lo> <hi> held N of M[: why]".
// `try` before a profile's items (a scene's partner): a refusal is not kept for her model (other people of it still
// try). True (and the word read) when it is there; else nothing is read.
bool ProfileTryWord(std::istringstream& is) {
    const auto at = is.tellg();
    std::string word;
    if (is >> word && word == "try") return true;
    is.clear(), is.seekg(at);
    return false;
}

void Profile(const std::string& arg) {
    std::istringstream is(arg);
    std::string lo, hi;
    is >> lo >> hi;
    const PedKey ped{std::strtoull(lo.c_str(), nullptr, 16), std::strtoull(hi.c_str(), nullptr, 16)};
    if (profileAsked.on && profileAsked.ped == ped) profileAsked.on = false;   // the scripts started hers
    const bool remember = !ProfileTryWord(is);
    if (!ped.first || !PedAlive(ped)) { Log("bodydetails profile: %s %s: no such person", lo.c_str(), hi.c_str()); return; }
    if (!AdultPed(ped)) { Log("bodydetails profile: %s %s: refused (the adult check)", lo.c_str(), hi.c_str()); return; }
    if (profileWatched.on) { Log("bodydetails profile: %s %s: not now (one is being put on)", lo.c_str(), hi.c_str()); return; }
    if (resetModels.count(PedModel(ped))) {
        std::size_t n = 0;
        for (std::string w; is >> w;) ++n;
        Log("bodydetails profile: %s %s: left off: her model %08X reset the look after ours before (this session)", lo.c_str(),
            hi.c_str(), static_cast<std::uint32_t>(PedModel(ped)));
        ProfileSay(ped, 0, n, "left off: her model resets the look after ours");
        return;
    }
    const Items look = CopyLook(ped, kCopyAll);
    if (look.empty()) { Log("bodydetails profile: %s %s: the look could not be read", lo.c_str(), hi.c_str()); return; }
    const auto catalogue = Catalogue();
    ProfileWatch w;
    std::string put, left, native;
    for (std::string hex; is >> hex;) {
        ++w.asked;
        const auto item = static_cast<std::uint32_t>(std::strtoul(hex.c_str(), nullptr, 16));
        // "item:variant" names a variant (2026-12-14: the game's one vulva item 5BA5864B has Base, v2, v3, v4)
        const auto colon = hex.find(':');
        const auto variant = colon == std::string::npos ? 0u : static_cast<std::uint32_t>(std::strtoul(hex.c_str() + colon + 1, nullptr, 16));
        const BaseDetail* d = nullptr;
        for (const auto& b : base_details)
            if (b.item == item) d = &b;
        const auto key = d ? (static_cast<std::uint64_t>(variant ? variant : d->variant) << 32) | d->item : 0;
        const char* why = !d ? "not a base detail" : !SexFits(DetailSex(catalogue, d->item, d->kind, d->model), ped)
            ? "not for her body" : Failed(ped, key) ? "the game does not hold it on this model" : nullptr;
        if (why) {
            left += " " + hex + " (" + why + ")";
            continue;
        }
        w.verdicts.push_back({key, "native"});
        if (ItemOn(ped, key, look)) {   // she wears it already: not rebuilt
            native += std::string(native.empty() ? "" : ", ") + d->label;
            continue;
        }
        w.verdicts.back().second = "pending";
        ProfileStep step;
        step.key = key, step.kind = d->kind, step.verdict = w.verdicts.size() - 1;
        step.record = catalogue.count(d->item) != 0;
        w.steps.push_back(step);
        put += std::string(put.empty() ? "" : ", ") + d->label;
    }
    if (w.steps.empty()) {
        Log("bodydetails profile: %s %s: nothing to build;%s%s%s", lo.c_str(), hi.c_str(), native.empty() ? "" : " she wears ",
            native.c_str(), left.c_str());
        ProfileSay(ped, w.verdicts.size(), w.asked, w.verdicts.size() < w.asked ? "the rest left out for her model before" : "");
        return;
    }
    // the scripts hold her model's outfit before our first build (core_clothing.inl): the first step a moment later
    AnnounceCandidate(ped, "a profile");
    w.on = true, w.ped = ped, w.before = look, w.at = GetTickCount() + 300, w.remember = remember;
    profileWatched = w;
    Log("bodydetails profile: %s %s: put on %s (one a build)%s%s%s%s", lo.c_str(), hi.c_str(), put.c_str(),
        native.empty() ? "" : "; worn already: ", native.c_str(), left.empty() ? "" : "; left out:", left.c_str());
}

// `bodydetails forget` (tests): the session's lists of models that reset the look after ours and of styles a model
// refused or dropped, emptied: a model tried again without a restart
void Forget() {
    Log("bodydetails forget: %zu model(s) that reset the look and %zu refused or dropped style(s) forgotten", resetModels.size(),
        failed.size());
    resetModels.clear();
    failed.clear();
}

// (2026-12-14, Order 20 A) `bodydetails survey <lo> <hi> [<her profile's item hex>...]`: what body details hold on that
// person. One block in the log: her model and sex; the body details she wears natively (item:variant); then, for each
// family the profiles use (nipples, areolas, vulva), one build with her profile's own style (the items given) and one
// with the style Lucia wears; each said as refused by the game's build / built and held after 2 s / built and the look
// reset (her own items changed) / built, then dropped (her look otherwise kept). At most 8 look builds on her, 2 s
// apart (the lead's limits); a reset ends it at once (the model resets: no more builds on her); she is put back as she
// was at the end, checked 2 s later. One at a time, adults only, not while a profile is being checked.
struct SurveyStep {
    const char* family;
    std::uint32_t kind;
    std::uint64_t key;
    std::string source;
};
struct Survey {
    bool on = false;
    PedKey ped{0, 0};
    std::string who;
    std::vector<SurveyStep> steps;
    std::size_t i = 0;
    int builds = 0;
    int phase = 0;       // 0: the next build at `at`; 1: its check at `at`; 2: the put-back's check at `at`
    DWORD at = 0;
    Items before;        // her look when the survey began
    Items stepBefore;    // her look before this step's build
    bool built = false;  // the step's item was in her look right after the build
    DWORD backUntil = 0; // the put-back's check reads again until then (kBackLongest)
    std::vector<std::size_t> held;   // the steps that held: checked again after each later build of another family
} survey;
constexpr int kSurveyBuilds = 8;   // all builds on one person, the put-back included
constexpr DWORD kSurveyRest = 2000;

std::string DetailText(const DetailRecords& catalogue, std::uint64_t key);   // below

bool SameFamily(std::uint64_t item, std::uint32_t kind) {
    return DetailFamily(DetailKind(static_cast<std::uint32_t>(item))) == DetailFamily(kind);
}

void SurveyEnd(const char* why) {
    const PedKey ped = survey.ped;
    std::string tail = why;
    if (PedAlive(ped)) {
        bool back = PutBackKept(ped);   // the look before the mod's first change (people from the street)
        if (!back) back = Dress(ped, survey.before, "Body survey: put back");   // the story characters: her look at the start
        ++survey.builds;
        if (back) {
            survey.phase = 2, survey.at = GetTickCount() + kSurveyRest, survey.backUntil = GetTickCount() + kBackLongest;
            Log("bodydetails survey %s: %s; put back (%d build(s))", survey.who.c_str(), why, survey.builds);
            return;
        }
        tail += "; her look could not be put back";
    }
    Log("bodydetails survey %s: done: %d build(s); %s", survey.who.c_str(), survey.builds, tail.c_str());
    survey.on = false;
}

void SurveyTick() {
    if (!survey.on || static_cast<LONG>(GetTickCount() - survey.at) < 0) return;
    const PedKey ped = survey.ped;
    if (!PedAlive(ped)) {
        Log("bodydetails survey %s: done: she is gone (%d build(s))", survey.who.c_str(), survey.builds);
        survey.on = false;
        return;
    }
    const auto catalogue = Catalogue();
    if (survey.phase == 2) {   // 2 s after the put-back, then every 0.5 s up to 6 s while any of her own is not back
        const std::size_t still = OwnChanged(ped, survey.before, CopyLook(ped, kCopyAll), BodyOf(ped));
        if (still && static_cast<LONG>(GetTickCount() - survey.backUntil) < 0) {
            survey.at = GetTickCount() + kBackEvery;
            return;
        }
        if (still) Log("bodydetails survey %s: done: %d build(s); %zu of her clothes still changed after the put-back", survey.who.c_str(), survey.builds, still);
        else Log("bodydetails survey %s: done: %d build(s); put back as she was", survey.who.c_str(), survey.builds);
        survey.on = false;
        return;
    }
    const SurveyStep& step = survey.steps[survey.i];
    if (survey.phase == 0) {
        Items look = CopyLook(ped, kCopyAll);
        survey.stepBefore = look;
        look.erase(std::remove_if(look.begin(), look.end(), [&step](std::uint64_t item) { return SameFamily(item, step.kind); }), look.end());
        look.push_back(step.key);
        ++survey.builds;
        const bool ok = Dress(ped, look, "Body survey");
        survey.built = ok && BuiltWith(ped, step.key);   // the build's own list
        if (!ok) {
            Log("bodydetails survey: %s, %s %s: the look was not built", step.family, step.source.c_str(), DetailText(catalogue, step.key).c_str());
            if (++survey.i >= survey.steps.size()) { SurveyEnd("every style tried"); return; }
            survey.at = GetTickCount() + kSurveyRest;
            return;
        }
        survey.phase = 1, survey.at = GetTickCount() + kSurveyRest;
        return;
    }
    // phase 1: 2 s after the build
    const Items now = CopyLook(ped, kCopyAll);
    const bool held = ItemOn(ped, step.key, now);
    const std::size_t changed = OwnChanged(ped, survey.stepBefore, now, BodyOf(ped));
    const std::string text = DetailText(catalogue, step.key);
    // (2026-12-14, the lead) an earlier style that held, of another family, still on her after this build? (a profile
    // puts three on; the survey only read the one it had just built)
    for (auto it = survey.held.begin(); it != survey.held.end();) {
        const SurveyStep& was = survey.steps[*it];
        if (DetailFamily(was.kind) != DetailFamily(step.kind) && !ItemOn(ped, was.key, now)) {
            Log("bodydetails survey: %s, %s %s: taken off by a later build (%s)", was.family, was.source.c_str(),
                DetailText(catalogue, was.key).c_str(), step.family);
            it = survey.held.erase(it);
        } else {
            ++it;
        }
    }
    if (!survey.built) {
        Log("bodydetails survey: %s, %s %s: refused by the game's build", step.family, step.source.c_str(), text.c_str());
    } else if (held) {
        Log("bodydetails survey: %s, %s %s: built and held after 2 s", step.family, step.source.c_str(), text.c_str());
        // the same family's later style replaces this one by design: only other families' are checked again
        survey.held.erase(std::remove_if(survey.held.begin(), survey.held.end(), [&](std::size_t k) {
            return DetailFamily(survey.steps[k].kind) == DetailFamily(step.kind);
        }), survey.held.end());
        survey.held.push_back(survey.i);
    } else if (changed) {
        Log("bodydetails survey: %s, %s %s: built and the look reset (%zu of her clothes changed)", step.family,
            step.source.c_str(), text.c_str(), changed);
        SurveyEnd("her look reset: no more builds on her");
        return;
    } else {
        Log("bodydetails survey: %s, %s %s: built, then dropped (her look otherwise kept)", step.family, step.source.c_str(), text.c_str());
    }
    if (++survey.i >= survey.steps.size()) { SurveyEnd("every style tried"); return; }
    survey.phase = 0, survey.at = GetTickCount() + kSurveyRest;
}

// (2026-12-14, the lead) No build on a person before her own look has settled: a person just made is still getting her
// look from the game, and what is put on her in her first second or two is overwritten when it lands (the club's
// double, Pricilla at noon). The survey first waits for three reads of her look 0.5 s apart that are the same, and at
// least 3 s; at most 12 s (then it begins anyway, and says so).
struct SurveySettle {
    bool on = false;
    PedKey ped{0, 0};
    std::string who, rest;   // rest: the items given after <lo> <hi>
    DWORD start = 0, at = 0;
    std::uint32_t last = 0;
    int same = 0, reads = 0;
} settle;
constexpr DWORD kSettleEvery = 500, kSettleLeast = 3000, kSettleLongest = 12000;
constexpr int kSettleSame = 3;

std::uint32_t LookHash(Items v) {
    std::sort(v.begin(), v.end());
    std::uint32_t h = 2166136261u;
    for (std::uint64_t k : v)
        for (int i = 0; i < 8; ++i) h = (h ^ static_cast<std::uint8_t>(k >> (8 * i))) * 16777619u;
    return h ^ static_cast<std::uint32_t>(v.size());
}

void SurveyBegin(const PedKey& ped, const std::string& who, const std::string& rest);

void SurveyStart(const std::string& arg) {
    std::istringstream is(arg);
    std::string lo, hi;
    is >> lo >> hi;
    const PedKey ped{std::strtoull(lo.c_str(), nullptr, 16), std::strtoull(hi.c_str(), nullptr, 16)};
    const std::string who = lo + " " + hi;
    if (!ped.first || !PedAlive(ped)) { Log("bodydetails survey %s: no such person", who.c_str()); return; }
    if (!AdultPed(ped)) { Log("bodydetails survey %s: refused (the adult check)", who.c_str()); return; }
    if (survey.on || settle.on || profileWatched.on) { Log("bodydetails survey %s: not now (one is running)", who.c_str()); return; }
    std::string rest;
    std::getline(is, rest);
    settle = SurveySettle{};
    settle.on = true, settle.ped = ped, settle.who = who, settle.rest = rest, settle.start = settle.at = GetTickCount();
    AnnounceCandidate(ped, "a survey");   // her model's outfit held before its first build (core_clothing.inl)
}

// Every frame: the wait for her look to settle, then the survey begins
void SettleTick() {
    if (!settle.on || static_cast<LONG>(GetTickCount() - settle.at) < 0) return;
    if (!PedAlive(settle.ped)) {
        Log("bodydetails survey %s: done: she is gone (0 build(s)) before her look settled", settle.who.c_str());
        settle.on = false;
        return;
    }
    const DWORD now = GetTickCount();
    const std::uint32_t h = LookHash(CopyLook(settle.ped, kCopyAll));
    ++settle.reads;
    settle.same = h == settle.last ? settle.same + 1 : 1;
    settle.last = h;
    const DWORD waited = now - settle.start;
    const bool settled = settle.same >= kSettleSame && waited >= kSettleLeast;
    if (!settled && waited < kSettleLongest) {
        settle.at = now + kSettleEvery;
        return;
    }
    settle.on = false;
    Log("bodydetails survey %s: her look %s after %.1f s (%d reads)", settle.who.c_str(), settled ? "settled" : "still changing",
        waited / 1000.0f, settle.reads);
    SurveyBegin(settle.ped, settle.who, settle.rest);
}

void SurveyBegin(const PedKey& ped, const std::string& who, const std::string& rest) {
    std::istringstream is(rest);
    if (!PedAlive(ped)) { Log("bodydetails survey %s: no such person", who.c_str()); return; }
    const Items look = CopyLook(ped, kCopyAll);
    if (look.empty()) { Log("bodydetails survey %s: her look could not be read", who.c_str()); return; }
    const auto catalogue = Catalogue();
    const int ch = CharOf(ped);
    Log("bodydetails survey %s: model %08X%s, %s, %zu item(s)", who.c_str(), PedModel(ped), ch == 0 ? " (Lucia)" : ch == 1 ? " (Jason)" : "",
        IsMale(ped) ? "male" : "female", look.size());
    int natively = 0;
    for (const auto key : look)
        if (DetailKind(static_cast<std::uint32_t>(key))) {
            Log("bodydetails survey: worn natively: %s", DetailText(catalogue, key).c_str());
            ++natively;
        }
    if (!natively) Log("bodydetails survey: worn natively: no body details");
    struct Fam { const char* name; std::uint32_t kind; };
    static const Fam fams[] = {{"nipples", 0x560BFB65}, {"areolas", 0x0458B227}, {"vulva", 0xC8BC4E01}};
    // her profile's styles (the items given), and Lucia's (what she wears of each family)
    std::vector<std::uint64_t> given;
    for (std::string hex; is >> hex;) {
        const auto item = static_cast<std::uint32_t>(std::strtoul(hex.c_str(), nullptr, 16));
        const auto colon = hex.find(':');   // "item:variant" names a variant
        const auto variant = colon == std::string::npos ? 0u : static_cast<std::uint32_t>(std::strtoul(hex.c_str() + colon + 1, nullptr, 16));
        const BaseDetail* d = nullptr;
        for (const auto& b : base_details)
            if (b.item == item) d = &b;
        if (d) given.push_back((static_cast<std::uint64_t>(variant ? variant : d->variant) << 32) | d->item);
        else Log("bodydetails survey: %s is not a base detail: left out", hex.c_str());
    }
    const PedKey lucia = CharPed(0);
    Items luciaLook;
    if (lucia.first && !(lucia == ped)) luciaLook = CopyLook(lucia, kCopyAll);
    survey = Survey{};
    for (const Fam& f : fams) {
        for (int source = 0; source < 2; ++source) {
            std::uint64_t key = 0;
            for (const auto k : source == 0 ? given : luciaLook)
                if (DetailKind(static_cast<std::uint32_t>(k)) && SameFamily(k, f.kind)) { key = k; break; }
            if (!key) {
                Log("bodydetails survey: %s, %s: none to try", f.name, source == 0 ? "her profile's" : ch == 0 ? "Lucia's (she is Lucia)" : "Lucia's");
                continue;
            }
            if (ItemOn(ped, key, look)) {
                Log("bodydetails survey: %s, %s %s: worn natively (not built)", f.name, source == 0 ? "her profile's" : "Lucia's", DetailText(catalogue, key).c_str());
                continue;
            }
            bool twice = false;
            for (const auto& s2 : survey.steps) twice = twice || s2.key == key;
            if (twice) continue;
            survey.steps.push_back({f.name, f.kind, key, source == 0 ? "her profile's" : "Lucia's"});
        }
    }
    if (survey.steps.size() > static_cast<std::size_t>(kSurveyBuilds - 1)) {
        Log("bodydetails survey %s: %zu style(s) to try, %d kept (the build limit)", who.c_str(), survey.steps.size(), kSurveyBuilds - 1);
        survey.steps.resize(static_cast<std::size_t>(kSurveyBuilds - 1));
    }
    if (survey.steps.empty()) { Log("bodydetails survey %s: done: 0 build(s); nothing to try", who.c_str()); return; }
    survey.on = true, survey.ped = ped, survey.who = who, survey.before = look, survey.at = GetTickCount();
}

// Every frame (core_frame.inl): the check of the one put on last, and a survey's next step.
// A scene's partner's profile asked of the scripts: started here when they did not start it in time
void ProfileAskedTick() {
    if (!profileAsked.on || static_cast<LONG>(GetTickCount() - profileAsked.until) < 0) return;
    profileAsked.on = false;
    Log("bodydetails profile: %016llX %016llX: the scripts did not start it in %lu s: started here (her tone's source not held)",
        static_cast<unsigned long long>(profileAsked.ped.first), static_cast<unsigned long long>(profileAsked.ped.second),
        kAskScriptsMs / 1000);
    Profile(profileAsked.arg);
}

// The scripts asked to hold `tone`'s source models for her and then start her profile (`bodydetails profile <lo> <hi>
// try <items>`); started here after kAskScriptsMs when they do not
void ProfileAskScripts(const PedKey& ped, const char* tone, const std::string& items) {
    char head[96];
    std::snprintf(head, sizeof head, "%016llX %016llX", static_cast<unsigned long long>(ped.first), static_cast<unsigned long long>(ped.second));
    ::BridgeAppend("bridge_script", std::string("partner body ") + head + " " + tone + " " + items);
    profileAsked.on = true, profileAsked.ped = ped, profileAsked.arg = std::string(head) + " try " + items;
    profileAsked.until = GetTickCount() + kAskScriptsMs;
}

void Tick() {
    SettleTick();
    SurveyTick();
    ProfileAskedTick();
    ProfileTick();
    if (!watched.on || static_cast<LONG>(GetTickCount() - watched.at) < 0) return;
    if (!PedAlive(watched.ped)) {
        watched.on = false;
        return;
    }
    const WatchVerdict v = WatchCheck(ItemOn(watched.ped, watched.key, CopyLook(watched.ped, kCopyAll)), watched.again);
    if (v == WatchVerdict::Held) {
        watched.on = false;
        Log("body details: %08X:%08X held%s", static_cast<std::uint32_t>(watched.key), static_cast<std::uint32_t>(watched.key >> 32),
            watched.again ? " (at the second check)" : "");
        return;
    }
    if (v == WatchVerdict::Again) {
        watched.again = true;
        watched.at = watched.started + kWatchAgainMs;
        Log("body details: %08X:%08X not on yet at %.1f s: checked again at %.1f s", static_cast<std::uint32_t>(watched.key),
            static_cast<std::uint32_t>(watched.key >> 32), kWatchFirstMs / 1000.0, kWatchAgainMs / 1000.0);
        return;
    }
    watched.on = false;
    Fail(watched.ped, watched.key, "dropped by the game");
    Dress(watched.ped, watched.before, "Body details");
    Status("Body details: that style does not fit this character: the look is put back, and it is left out for them");
    AskRebuild({kRootBodyDetails});
}

void PreviewRaisedState();

void Equip(const PedKey& ped, const BaseDetail& detail, const std::vector<int>& path) {
    if (PickBusy()) return;
    int character = -1;
    if (Target(character) != ped || !(PedAlive(ped) && AdultPed(ped))) return;
    Items items = CopyLook(ped, kCopyAll);
    if (items.empty()) { Status("Body details: the current look could not be read"); return; }
    const auto family = DetailFamily(detail.kind);
    items.erase(std::remove_if(items.begin(), items.end(), [family](std::uint64_t item) {
        return DetailFamily(DetailKind(static_cast<std::uint32_t>(item))) == family;
    }), items.end());
    const auto key = (static_cast<std::uint64_t>(detail.variant) << 32) | detail.item;
    const Items before = CopyLook(ped, kCopyAll);
    items.push_back(key);
    // (Hot CofVIe) checked a moment later (Tick): the look right after Dress is the old one still, which read "did not
    // apply" for styles that did (2026-12-13)
    bool missing = false;
    if (Dress(ped, items, "Body details", key, &missing)) Watch(ped, key, before);
    else if (missing) Fail(ped, key, "left out of the built set");
    AskRebuild(path);
}

std::vector<BaseDetail> CatalogueStyles(const DetailRecords& catalogue) {
    std::vector<BaseDetail> choices;
    for (const auto& [item, record] : catalogue) {
        const auto kind = RecordKind(catalogue, record);
        const char* label = Label(kind);
        std::uint32_t recorded = 0;
        if (!label || !read(record, recorded) || item != recorded) continue;
        std::map<std::uint32_t, std::uint64_t> own, inherited;
        auto current = record;
        for (int depth = 0; current && depth < 8; ++depth, current = DetailParent(catalogue, current)) {
            std::uint32_t count = 0;
            std::uintptr_t variants = 0;
            if (!read(current + 0x0C, count) || count > 256 || !read(current + 0x10, variants)) continue;
            auto& styles = RecordKind(catalogue, current) == kind ? own : inherited;
            for (std::uint32_t i = 0; i < count; ++i) {
                std::uint32_t style = 0;
                std::uint64_t model = 0;
                if (!read(variants + i * 0xB8, style) || !read(variants + i * 0xB8 + 8, model)) break;
                if (!style || style == 0x6E40CCF6 || style == 0x6E40CCF7 || model == 0x1A49A1C5BB7DA0A2ull) continue;
                styles.try_emplace(style, model);
            }
        }
        const auto& styles = own.empty() ? inherited : own;
        for (const auto& [style, model] : styles) choices.push_back({item, kind, label, style, model});
    }
    std::sort(choices.begin(), choices.end(), [](const BaseDetail& a, const BaseDetail& b) {
        if (a.kind != b.kind) return a.kind < b.kind;
        if (a.item != b.item) return a.item < b.item;
        return a.variant < b.variant;
    });
    return choices;
}

std::map<std::string, std::vector<BaseDetail>> CatalogueMorphs(const DetailRecords& catalogue) {
    std::map<std::string, std::vector<BaseDetail>> result;
    for (const auto& [item, record] : catalogue) {
        const auto kind = RecordKind(catalogue, record);
        const auto type = morphKinds.find(kind);
        std::uint32_t recorded = 0;
        if (type == morphKinds.end() || !read(record, recorded) || recorded != item) continue;
        BaseDetail preset{item, kind, type->second};
        auto current = record;
        bool found = false;
        for (int depth = 0; current && depth < 8 && !found; ++depth, current = DetailParent(catalogue, current)) {
            std::uintptr_t properties = 0;
            std::uint16_t count = 0;
            if (!read(current + 0x30, properties) || !properties || !read(current + 0x38, count) || count > 64) continue;
            for (std::uint16_t i = 0; i < count; ++i) {
                const auto property = properties + i * 24;
                std::uint32_t name = 0, size = 0, variant = 0;
                std::uintptr_t value = 0;
                if (read(property, name) && name == 0x1C65C1AA && read(property + 12, size) && size &&
                    read(property + 16, value) && value && read(value, variant) && variant) {
                    preset.variant = variant;
                    found = true;
                    break;
                }
            }
        }
        result[type->second].push_back(preset);
    }
    for (auto& [name, entries] : result) {
        std::sort(entries.begin(), entries.end(), [](const BaseDetail& a, const BaseDetail& b) { return a.item < b.item; });
    }
    return result;
}

void Apply(const PedKey& ped, std::uint64_t old_item, std::uint64_t new_item, int row) {
    if (PickBusy()) return;
    int character = -1;
    if (Target(character) != ped || !(PedAlive(ped) && AdultPed(ped))) {
        Status("Body details: the selected adult character changed");
        return;
    }
    Items items = CopyLook(ped, kCopyAll);
    const auto found = std::find(items.begin(), items.end(), old_item);
    if (found == items.end()) {
        Status("Body details: refresh the current outfit first");
        return;
    }
    const Items before = items;
    *found = new_item;
    bool missing = false;
    if (Dress(ped, items, "Body details", new_item, &missing)) Watch(ped, new_item, before);   // (Hot CofVIe) as Equip
    else if (missing) Fail(ped, new_item, "left out of the built set");
    AskRebuild({kRootBodyDetails, row});
}

void LogCatalogue() {
    const auto records = Catalogue();
    const auto styles = CatalogueStyles(records);
    const auto morphs = CatalogueMorphs(records);
    std::size_t morphCount = 0;
    for (const auto& [label, entries] : morphs) morphCount += entries.size();
    const auto genitalCount = std::count_if(styles.begin(), styles.end(), [](const BaseDetail& detail) {
        const auto family = DetailFamily(detail.kind);
        return family == 0x2A7A13A4 || family == 0x8C8F5410 || detail.kind == 0xCEAA17C8;
    });
    Log("Body catalogue: %zu records; %zu genital variants; %zu total detail variants; %zu morph presets across %zu categories",
        records.size(), static_cast<std::size_t>(genitalCount), styles.size(), morphCount, morphs.size());
}

// The styles the page offers for what `worn` already has: each worn detail's own variants and its parents' (Hot CofVIe:
// the loop of Draw, kept as it was, shared with Report). f(label, worn item, replacement, style, model).
template <class F>
void ForWornStyles(const DetailRecords& catalogue, const Items& worn, F f) {
    for (const auto item : worn) {
        const auto hash = static_cast<std::uint32_t>(item);
        auto record = catalogue.find(hash);
        std::uint32_t recorded = 0, kind = 0;
        if (record == catalogue.end() || !read(record->second, recorded) || recorded != hash ||
            !read(record->second + 0x18, kind)) continue;
        const char* label = Label(kind);
        if (!label) continue;
        std::vector<std::uint32_t> seen;
        for (int depth = 0; depth < 8 && record != catalogue.end(); ++depth) {
            std::uint32_t record_kind = 0, count = 0, parent = 0;
            std::uintptr_t variants = 0;
            if (!read(record->second + 0x18, record_kind) || (record_kind && record_kind != kind) ||
                !read(record->second + 0x0C, count) || count > 256 || !read(record->second + 0x10, variants)) break;
            for (std::uint32_t i = 0; i < count; ++i) {
                std::uint32_t style = 0;
                std::uint64_t model = 0;
                if (!read(variants + i*0xB8, style) || !read(variants + i*0xB8 + 8, model)) break;
                if (!style || style == 0x6E40CCF6 || style == 0x6E40CCF7 || model == 0x1A49A1C5BB7DA0A2ull ||
                    std::find(seen.begin(), seen.end(), style) != seen.end()) continue;
                seen.push_back(style);
                const auto replacement = (static_cast<std::uint64_t>(style) << 32) | hash;
                f(label, item, replacement, style, model);
            }
            if (!read(record->second + 4, parent) || !parent) break;
            record = catalogue.find(parent);
        }
    }
}

// `bodydetails` (core_debug.inl, tests and the release check): the catalogue line, and what the Body details page
// offers the clothing tools' target (the same counts as Draw's rows: styles on what they wear, base details, catalogue
// styles, morph presets).
std::uint64_t VariantModel(const DetailRecords& catalogue, std::uint32_t item, std::uint32_t variant);
std::vector<BaseDetail> OfferedStyles(const DetailRecords& catalogue, const PedKey& ped);
std::vector<BaseDetail> OfferedBase(const DetailRecords& catalogue, const PedKey& ped);

void Report() {
    const auto records = Catalogue();
    const auto styles = CatalogueStyles(records);
    const auto morphs = CatalogueMorphs(records);
    std::size_t morphCount = 0;
    for (const auto& [label, entries] : morphs) morphCount += entries.size();
    const auto genitalCount = std::count_if(styles.begin(), styles.end(), [](const BaseDetail& detail) {
        const auto family = DetailFamily(detail.kind);
        return family == 0x2A7A13A4 || family == 0x8C8F5410 || detail.kind == 0xCEAA17C8;
    });
    std::set<std::string> kinds;
    for (const auto& detail : styles) kinds.insert(detail.label);
    Log("bodydetails: catalogue: %zu records; %zu genital variants; %zu detail variants; %zu morph presets in %zu categories; "
        "%zu style kinds", records.size(), static_cast<std::size_t>(genitalCount), styles.size(), morphCount, morphs.size(),
        kinds.size());
    int character = -1;
    const PedKey ped = TargetRaw(character);
    const std::string who = TargetTitle();
    if (!ped.first) { Log("bodydetails: %s: not around", who.c_str()); return; }
    if (!(PedAlive(ped) && AdultPed(ped))) { Log("bodydetails: %s: not an adult: the page offers nothing", who.c_str()); return; }
    std::size_t wornStyles = 0;
    ForWornStyles(records, CopyLook(ped, kCopyAll), [&](const char*, std::uint64_t, std::uint64_t replacement, std::uint32_t,
                                                        std::uint64_t) {
        if (!Failed(ped, replacement)) ++wornStyles;
    });
    const std::size_t base = OfferedBase(records, ped).size(), offered = OfferedStyles(records, ped).size();
    std::size_t morphOffered = 0;
    for (const auto& [label, entries] : morphs)
        for (const auto& entry : entries)
            if (!Failed(ped, (static_cast<std::uint64_t>(entry.variant) << 32) | entry.item)) ++morphOffered;
    Log("bodydetails: %s: %zu style(s) on what they wear, %zu base detail(s), %zu catalogue style(s), %zu morph preset(s): "
        "%zu in all", who.c_str(), wornStyles, base, offered, morphOffered, wornStyles + base + offered + morphOffered);
    std::set<std::string> offeredKinds;
    for (const auto& detail : OfferedStyles(records, ped)) offeredKinds.insert(detail.label);
    const std::size_t rows = 1 + (ped == PlayerPed() && IsMale(ped) ? 1 : 0) + wornStyles + base + (morphOffered ? 1 : 0) +
                             offeredKinds.size();
    std::string kindList;
    for (const auto& k : offeredKinds) kindList += (kindList.empty() ? "" : ", ") + k;
    Log("bodydetails: %s: the page's rows: %zu (kinds: %s)", who.c_str(), rows, kindList.empty() ? "none" : kindList.c_str());
}


// The model (drawable) a catalogue item has for one variant (style), as the page reads it: the item's record and its
// parents' variant lists. 0 when not found.
std::uint64_t VariantModel(const DetailRecords& catalogue, std::uint32_t item, std::uint32_t variant) {
    auto record = catalogue.find(item);
    for (int depth = 0; depth < 8 && record != catalogue.end(); ++depth) {
        std::uint32_t count = 0, parent = 0;
        std::uintptr_t variants = 0;
        if (!read(record->second + 0x0C, count) || count > 256 || !read(record->second + 0x10, variants)) break;
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint32_t style = 0;
            std::uint64_t model = 0;
            if (!read(variants + i * 0xB8, style) || !read(variants + i * 0xB8 + 8, model)) break;
            if (style == variant) return model;
        }
        if (!read(record->second + 4, parent) || !parent) break;
        record = catalogue.find(parent);
    }
    return 0;
}

// (Hot CofVIe) What the page offers `ped` (Draw's rows, Report's counts): the catalogue styles and base details for its
// sex (DetailSex), without those the game would not wear for its model this session (Failed); morphs and the
// alternatives of what it wears without those too.
std::vector<BaseDetail> OfferedStyles(const DetailRecords& catalogue, const PedKey& ped) {
    std::vector<BaseDetail> out;
    for (const auto& detail : CatalogueStyles(catalogue))
        if (SexFits(DetailSex(catalogue, detail.item, detail.kind, detail.model), ped) &&
            !Failed(ped, (static_cast<std::uint64_t>(detail.variant) << 32) | detail.item))
            out.push_back(detail);
    return out;
}

std::vector<BaseDetail> OfferedBase(const DetailRecords& catalogue, const PedKey& ped) {
    std::vector<BaseDetail> out;
    for (const auto& detail : base_details)
        if (catalogue.count(detail.item) &&
            SexFits(DetailSex(catalogue, detail.item, detail.kind, VariantModel(catalogue, detail.item, detail.variant)), ped) &&
            !Failed(ped, (static_cast<std::uint64_t>(detail.variant) << 32) | detail.item))
            out.push_back(detail);
    return out;
}

// One detail as the research lines write it: "Pubic hair 8C8F5410:E9F4717C v2 (genitalhairfull_fr1_000_...)"
std::string DetailText(const DetailRecords& catalogue, std::uint64_t key) {
    const auto item = static_cast<std::uint32_t>(key), variant = static_cast<std::uint32_t>(key >> 32);
    const char* label = Label(DetailKind(item));
    auto m = morphKinds.find(DetailKind(item));
    const std::string& name = DrawableName(VariantModel(catalogue, item, variant));
    char b[200];
    std::snprintf(b, sizeof b, "%s %08X:%08X %s (%s)", label ? label : m != morphKinds.end() ? m->second : "?", item, variant,
                  StyleLabel(variant).c_str(), name.empty() ? "no drawable name" : name.c_str());
    return b;
}

// `bodydetails worn | list <kind> | try <kind> <n> | tryworn <n> | trybase <text>` (tests, research): for the clothing
// tools' target (`who`). worn: the details in their look; list: the catalogue's styles of a kind (as the page lists
// them, numbered); try / tryworn / trybase: put one on as the page's row would (a category's n-th style, the n-th
// alternative of what they wear, a base detail). Whether it held: `bodydetails worn` a moment later (the game puts a
// look on over a few frames).
void Research(const std::string& arg) {
    std::istringstream is(arg);
    std::string what;
    is >> what;
    int character = -1;
    const PedKey ped = Target(character);
    if (!ped.first) { Log("bodydetails %s: no target (who: %s)", what.c_str(), TargetTitle().c_str()); return; }
    const auto catalogue = Catalogue();
    const std::string who = TargetTitle();
    if (what == "worn") {
        const Items look = CopyLook(ped, kCopyAll);
        int n = 0;
        for (const auto key : look)
            if (DetailKind(static_cast<std::uint32_t>(key))) {
                Log("bodydetails worn: %s: %s", who.c_str(), DetailText(catalogue, key).c_str());
                ++n;
            }
        Log("bodydetails worn: %s: %d detail(s) of %zu item(s)", who.c_str(), n, look.size());
        return;
    }
    std::string rest;
    std::getline(is, rest);
    rest = Lower(Trim(rest));
    if (what == "list" || what == "try") {
        int pick = -1;
        if (what == "try") {
            const auto sp = rest.find_last_of(' ');
            if (sp == std::string::npos) { Log("bodydetails try <kind> <n>"); return; }
            pick = std::atoi(rest.c_str() + sp + 1);
            rest = Trim(rest.substr(0, sp));
        }
        int n = 0;
        for (const auto& detail : CatalogueStyles(catalogue)) {
            if (Lower(detail.label) != rest) continue;
            const std::uint64_t key = (static_cast<std::uint64_t>(detail.variant) << 32) | detail.item;
            if (what == "list") {
                Log("bodydetails list: %d: %s", n, DetailText(catalogue, key).c_str());
            } else if (n == pick) {
                Log("bodydetails try: %s: %s", who.c_str(), DetailText(catalogue, key).c_str());
                Equip(ped, detail, {kRootBodyDetails});
                return;
            }
            ++n;
        }
        Log(what == "list" ? "bodydetails list: %d style(s) of \"%s\"" : "bodydetails try: no style %d of \"%s\"",
            what == "list" ? n : pick, rest.c_str());
        return;
    }
    if (what == "tryworn") {
        // tryworn <n> | any: any: the first alternative of what they wear that is not worn (nor failed): their own
        // item in another variant, what the game wears every time (2026-12-13); the release check's body item
        const bool any = rest == "any";
        int pick = any ? -1 : std::atoi(rest.c_str()), n = 0;
        bool done = false;
        ForWornStyles(catalogue, CopyLook(ped, kCopyAll), [&](const char*, std::uint64_t item, std::uint64_t replacement,
                                                               std::uint32_t, std::uint64_t) {
            if (done) return;
            if (any) {
                if (item == replacement || Failed(ped, replacement)) return;
                const auto family = DetailFamily(DetailKind(static_cast<std::uint32_t>(item)));
                Log("bodydetails tryworn: part %s", family == 0x2A7A13A4 || family == 0x8C8F5410 || family == 0xCEAA17C8
                                                        ? "pelvis" : "chest");
            } else if (n++ != pick) {
                return;
            }
            done = true;
            Log("bodydetails tryworn: %s: %s -> %s", who.c_str(), DetailText(catalogue, item).c_str(),
                DetailText(catalogue, replacement).c_str());
            if (item != replacement) Apply(ped, item, replacement, 0);
            else Log("bodydetails tryworn: that one is what they wear");
        });
        if (!done) Log("bodydetails tryworn: no alternative %d (%d)", pick, n);
        return;
    }
#ifdef HOTCOFVIE_DEV   // research only (tags, info): read-only reads of the catalogue
    if (what == "tags") {
        // tags: research: per kind, the values of the items' property 3A57A0FC (and how many have none)
        std::map<std::string, std::map<std::uint32_t, int>> seen;
        for (const auto& detail : CatalogueStyles(catalogue)) {
            const auto found = catalogue.find(detail.item);
            std::uint32_t tag = 0;
            std::uintptr_t props = 0;
            std::uint16_t np = 0;
            for (auto rec = found == catalogue.end() ? 0 : found->second; rec && !tag; rec = DetailParent(catalogue, rec))
                if (read(rec + 0x30, props) && props && read(rec + 0x38, np) && np <= 64)
                    for (std::uint16_t i = 0; i < np && !tag; ++i) {
                        std::uint32_t name = 0;
                        std::uintptr_t value = 0;
                        if (read(props + i * 24, name) && name == 0x3A57A0FC && read(props + i * 24 + 16, value) && value) read(value, tag);
                    }
            ++seen[detail.label][tag];
        }
        for (const auto& [label, tags] : seen) {
            std::string s;
            for (const auto& [tag, n] : tags) {
                char b[32];
                std::snprintf(b, sizeof b, " %08X x%d", tag, n);
                s += b;
            }
            Log("bodydetails tags: %s:%s", label.c_str(), s.c_str());
        }
        return;
    }
    if (what == "info") {
        // info <item hex>...: research: the catalogue record of each item (parent, kind, own variants, children, raw)
        std::istringstream items(rest);
        std::string hex;
        while (items >> hex) {
            const auto item = static_cast<std::uint32_t>(std::strtoul(hex.c_str(), nullptr, 16));
            const auto found = catalogue.find(item);
            if (found == catalogue.end()) { Log("bodydetails info: %08X: not in the catalogue", item); continue; }
            std::uint8_t raw[0x58] = {};
            ReadOk(reinterpret_cast<const void*>(found->second), raw, sizeof raw);
            std::uint32_t recorded = 0, parent = 0, count = 0, kind = 0;
            read(found->second, recorded), read(found->second + 4, parent), read(found->second + 0x0C, count),
                read(found->second + 0x18, kind);
            int children = 0;
            for (const auto& [other, record] : catalogue) {
                std::uint32_t p = 0;
                if (read(record + 4, p) && p == item) ++children;
            }
            std::string styles;
            std::uintptr_t variants = 0;
            if (count <= 256 && read(found->second + 0x10, variants))
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::uint32_t style = 0;
                    std::uint64_t model = 0;
                    if (!read(variants + i * 0xB8, style) || !read(variants + i * 0xB8 + 8, model)) break;
                    const std::string& dn = DrawableName(model);
                    styles += " " + StyleLabel(style) + "=" + (dn.empty() ? WardrobeLabel(static_cast<std::uint32_t>(model)) : dn);
                }
            std::string bytes;
            for (std::size_t i = 0; i < sizeof raw; ++i) {
                char b[4];
                std::snprintf(b, sizeof b, "%02X", raw[i]);
                bytes += b;
                if (i % 8 == 7) bytes += ' ';
            }
            Log("bodydetails info: %08X parent %08X kind %08X (%s) variants %u; children %d", item, parent, kind,
                Label(RecordKind(catalogue, found->second)) ? Label(RecordKind(catalogue, found->second)) : "-", count, children);
            Log("bodydetails info: %08X raw %s", item, bytes.c_str());
            std::uintptr_t props = 0;
            std::uint16_t np = 0;
            std::string pl;
            if (read(found->second + 0x30, props) && props && read(found->second + 0x38, np) && np <= 64)
                for (std::uint16_t i = 0; i < np; ++i) {
                    std::uint32_t name = 0, size = 0, v0 = 0, v1 = 0;
                    std::uintptr_t value = 0;
                    read(props + i * 24, name), read(props + i * 24 + 12, size), read(props + i * 24 + 16, value);
                    if (value) read(value, v0), read(value + 4, v1);
                    char b2[64];
                    std::snprintf(b2, sizeof b2, " %08X[%u]=%08X,%08X", name, size, v0, v1);
                    pl += b2;
                }
            Log("bodydetails info: %08X props %u:%s", item, np, pl.c_str());
            (void)recorded;
            (void)styles;
        }
        return;
    }
#endif
    if (what == "trybase") {
        for (const auto& detail : base_details)
            if (Lower(detail.label).find(rest) != std::string::npos && catalogue.count(detail.item)) {
                Log("bodydetails trybase: %s: %s", who.c_str(),
                    DetailText(catalogue, (static_cast<std::uint64_t>(detail.variant) << 32) | detail.item).c_str());
                Equip(ped, detail, {kRootBodyDetails});
                return;
            }
        Log("bodydetails trybase: no base detail \"%s\" in the catalogue", rest.c_str());
        return;
    }
    Log("bodydetails [worn | list <kind> | try <kind> <n> | tryworn <n> | trybase <text> | look pelvis|chest|off]");
}

void Draw(hcv::ui::Menu& menu, hcv::ui::Page& page, const PedKey& ped) {
    page.Button("Refresh available styles", [ped] {
        static bool logged = false;   // (Hot CofVIe) the catalogue line when the page is first used: at load the game
        if (!logged) {                // is still filling the catalogue (19,830 of 28,928 records, 2026-12-13)
            logged = true;
            LogCatalogue();
        }
        shown = PedAlive(ped) && AdultPed(ped) ? ped : PedKey{};
        if (!shown.first) Status("Body details: choose a supported adult character first");
        AskRebuild({kRootBodyDetails, 0});
    }).Hint("Shows compatible body parts and styles for the chosen adult character");
    if (!shown.first || shown != ped || !(PedAlive(ped) && AdultPed(ped))) return;
    // (1.3.1) the styles left out for a model this session (refused, or did not hold), offered again (`bodydetails forget`)
    page.Button("Try all styles again", [] {
        Forget();
        Status("Body details: every style is offered again, the ones left out this session too");
        AskRebuild({kRootBodyDetails, 1});
    }).Hint("Styles left out for this character this session (refused by the game, or did not hold) are offered again");
    if (ped == PlayerPed() && IsMale(ped))
        page.Button("Preview raised state", [] { PreviewRaisedState(); })
            .Hint("Preview on the current player for up to 90 seconds");
    const auto catalogue = Catalogue();
    const auto worn = CopyLook(ped, kCopyAll);
    const int firstRow = ped == PlayerPed() && IsMale(ped) ? 3 : 2;   // after Refresh, Try all styles again (and Preview)
    int row = firstRow;
    ForWornStyles(catalogue, worn, [&](const char* label, std::uint64_t item, std::uint64_t replacement, std::uint32_t style,
                                       std::uint64_t model) {
        if (Failed(ped, replacement)) return;   // (Hot CofVIe) not worn by this model before
        const auto& drawable = DrawableName(model);
        const std::string name = std::string(label) + " | " + (drawable.empty() ? StyleLabel(style) : drawable)
            + (replacement == item ? " (current)" : "");
        page.Button(name, [ped, item, replacement, row] {
            if (item != replacement) Apply(ped, item, replacement, row);
        });
        ++row;
    });
    for (const auto& detail : OfferedBase(catalogue, ped)) {   // (Hot CofVIe) for its sex, not failed before
        page.Button(detail.label, [ped, detail, row] { Equip(ped, detail, {kRootBodyDetails, row}); });
        ++row;
    }
    const auto styles = OfferedStyles(catalogue, ped);   // (Hot CofVIe) for its sex, not failed before
    auto morphs = CatalogueMorphs(catalogue);
    for (auto it = morphs.begin(); it != morphs.end();) {
        auto& entries = it->second;
        entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const BaseDetail& e) {
            return Failed(ped, (static_cast<std::uint64_t>(e.variant) << 32) | e.item);
        }), entries.end());
        it = entries.empty() ? morphs.erase(it) : std::next(it);
    }
    std::size_t morphCount = 0;
    for (const auto& [label, entries] : morphs) morphCount += entries.size();
    if (!morphs.empty()) {
        auto& morphPage = menu.AddPage("BODY MORPHS");
        const int morphRow = row++;
        page.Submenu("Body morphs (" + std::to_string(morphCount) + ")", morphPage);
        int groupRow = 0;
        for (const auto& [label, entries] : morphs) {
            auto& kindPage = menu.AddPage(label);
            const int group = groupRow++;
            morphPage.Submenu(label + " (" + std::to_string(entries.size()) + ")", kindPage);
            int index = 0;
            for (const auto& entry : entries) {
                const int item = index++;
                const auto available = HasItem(worn, (static_cast<std::uint64_t>(entry.variant) << 32) | entry.item);
                kindPage.Button(WardrobeLabel(entry.item) + (available ? " (current)" : ""), [ped, entry, morphRow, group, item] {
                    Equip(ped, entry, {kRootBodyDetails, morphRow, group, item});
                });
            }
        }
    }
    std::map<std::string, std::vector<BaseDetail>> stylesByName;
    for (const auto& detail : styles) stylesByName[detail.label].push_back(detail);
    for (const auto& [label, entries] : stylesByName) {
        auto& category = menu.AddPage(label);
        const int categoryRow = row++;
        page.Submenu(label + " (" + std::to_string(entries.size()) + ")", category);
        int entryRow = 0;
        for (const auto& detail : entries) {
            const auto& drawable = DrawableName(detail.model);
            const std::string name = (drawable.empty() ? WardrobeLabel(detail.item) : drawable)
                + " / " + StyleLabel(detail.variant);
            category.Button(name, [ped, detail, categoryRow, index = entryRow++] {
                Equip(ped, detail, {kRootBodyDetails, categoryRow, index});
            });
        }
    }
    if (row == firstRow) {
        page.Button("No compatible styles", [] {}).Hint("No supported body detail is available for this model");
    }
    bodyshape::Draw(menu, page, ped);   // (1.3.3) Body shape: a sub-page, last (the rows above keep their numbers)
}
}  // namespace body_details
