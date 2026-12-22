// Part of hotcofvie_core.cpp: clothing. Category and slot names (categories.ini), putting a look on a ped,
// outfits.ini, and the clothing catalogue from the game's item database.

// ---------------------------------------------------------------- names (categories.ini)
//
// Category and slot names, found 2026-12-07 by putting three items of every category on Jason from undressed and
// looking at the screenshots. The file is written with these on first use; edit it to rename (Reload reads it).
// [categories] lines are also the order of Browse.
std::map<std::uint32_t, std::string> g_catName, g_slotName;
std::vector<std::uint32_t> g_catOrder;
std::string g_dir;  // set by init (declared here for the names file)

const char* const kNamesDefault =
    "; Names for clothing categories and body slots (hotcofvie.asi). Found 2026-12-07 by putting items on Jason\r\n"
    "; and looking at screenshots. Rename freely; the [categories] order is the order of Browse.\r\n"
    "[categories]\r\n"
    "851EBBD3 = Hats & caps\r\n47D7C9DA = Helmets\r\n3D13303B = Glasses & face\r\n04D4C7F4 = Masks\r\n"
    "84C9A47F = Headphones\r\n0C1E65EE = Earrings\r\nD6F7C02E = Necklaces\r\nE1452659 = T-shirts & shirts\r\n"
    "341EAB3C = Undershirts & tanks\r\n290B0496 = Overshirts (open)\r\nDBA10E76 = Sweatshirts\r\n5E5F46BD = Hoodies\r\n"
    "6F58734F = Jackets\r\n74F87004 = Vests\r\n1D2C5001 = Body armour\r\n4A82D6BD = Watches & bracelets\r\n"
    "2FC8935F = Rings\r\n9989398B = Hand items\r\n53215604 = Pants & jeans\r\n192CC69E = Shorts\r\n782A5093 = Skirts\r\n"
    "983D1002 = Dresses\r\n918A2899 = Swimwear\r\nCBD6DCE3 = Jumpsuits\r\n857A36BB = Towels\r\nF49EA382 = Underwear\r\n"
    "EB0A5F65 = Socks\r\nCE9D7306 = Shoes\r\n1385E609 = Unknown (nothing visible)\r\n"
    "\r\n[slots]\r\n"
    "A037E99F = Head\r\n54C8D2BE = Helmet\r\n671DF70D = Face\r\n31EF8D0C = Mask\r\n1078A25F = Headphones\r\n5F8D7725 = Ears\r\n"
    "A94CDCC3 = Neck\r\n025DD593 = Shirt\r\n3EDC3C10 = Undershirt\r\nF3C4B861 = Overshirt\r\n106D71BA = Sweater\r\n"
    "022BD537 = Jacket\r\nF3D6B88D = Vest\r\n9FD13851 = Armour\r\n01ADD2EE = Wrist\r\n0C065C44 = Fingers\r\nF5DA1B9E = Hand\r\n"
    "7B3AF719 = Legs\r\n2D09B655 = Body (swimwear)\r\n1023711E = Full body\r\n1F96FF02 = Towel\r\n75EB6957 = Underwear\r\n"
    "74B680FB = Socks\r\n85FC2386 = Feet\r\n259C49AF = Unknown\r\n";

void LoadNames() {
    std::string path = g_dir + "categories.ini";
    FILE* f = std::fopen(path.c_str(), "rb");
    std::string text;
    if (f) {
        char b[4096];
        for (std::size_t n; (n = std::fread(b, 1, sizeof(b), f)) > 0;) text.append(b, n);
        std::fclose(f);
    } else {
        text = kNamesDefault;
        if (FILE* w = std::fopen(path.c_str(), "wb")) {
            std::fwrite(text.data(), 1, text.size(), w);
            std::fclose(w);
        }
    }
    g_catName.clear();
    g_slotName.clear();
    g_catOrder.clear();
    std::string section;
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t j = text.find('\n', i);
        std::string line = text.substr(i, j == std::string::npos ? std::string::npos : j - i);
        i = j == std::string::npos ? text.size() : j + 1;
        std::size_t c = line.find(';');
        if (c != std::string::npos) line = line.substr(0, c);
        std::size_t a = line.find_first_not_of(" \t\r"), z = line.find_last_not_of(" \t\r");
        if (a == std::string::npos) continue;
        line = line.substr(a, z - a + 1);
        if (line.front() == '[') { section = line; continue; }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::uint32_t h = static_cast<std::uint32_t>(std::strtoul(line.substr(0, eq).c_str(), nullptr, 16));
        std::string name = line.substr(eq + 1);
        std::size_t na = name.find_first_not_of(" \t");
        name = na == std::string::npos ? "" : name.substr(na);
        if (!h || name.empty()) continue;
        if (section == "[categories]") { g_catName[h] = name; g_catOrder.push_back(h); }
        else if (section == "[slots]") g_slotName[h] = name;
    }
    Log("categories.ini: %zu category and %zu slot names", g_catName.size(), g_slotName.size());
}

std::string CategoryName(std::uint32_t cat) {
    auto it = g_catName.find(cat);
    if (it != g_catName.end()) return it->second;
    char b[24];
    std::snprintf(b, sizeof(b), "Category %08X", cat);
    return b;
}

// ---------------------------------------------------------------- putting a look on a ped

std::map<PedKey, std::uint32_t> g_ownRequest;  // the request we last put on a ped (released when replaced)
std::string g_status;
DWORD g_statusAt = 0;

// (Order 41) The status line in the game's own hint box: while the scripts say they show it (`statusui on`, asked
// again every 5 s; hotcofvie.luau shows each one with VISE's GameUI.hint), a status goes to them as "status <text>"
// and our own line is not drawn; with the menu open it stays ours (the hint box sits where the menu is). Without
// the scripts, or 15 s after their last word, or after `statusui off` (the hint box failed), our line as before.
// The scene's rhythm lines (PERFECT, GOOD, Miss: HcSay) are not statuses: always ours.
DWORD g_statusUiAt = 0;
extern bool g_wasOpen;   // core_frame.inl: the menu is open
bool StatusUiOn() {
    return g_statusUiAt && GetTickCount() - g_statusUiAt < 15000 && !g_wasOpen;
}
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl

void Status(const char* fmt, ...) {
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    const DWORD now = GetTickCount();
    if (StatusUiOn() && (g_status != b || now - g_statusAt > 3000)) BridgeAppend("bridge_script", std::string("status ") + b);
    g_status = b;
    g_statusAt = now;
    Log("%s", b);
}

// (1.3.3) The same line at the top right without its log line (a caption: its own "dialogue:" line says it)
void StatusQuiet(const std::string& b) {
    const DWORD now = GetTickCount();
    if (StatusUiOn() && (g_status != b || now - g_statusAt > 3000)) BridgeAppend("bridge_script", std::string("status ") + b);
    g_status = b;
    g_statusAt = now;
}

using BuildFn = bool (*)(std::uint32_t, void*, void*, void*, bool, void*, void*);
using LockFn = void (*)(void*);
struct EngArr {
    std::uint32_t cap, count;
    void* data;
};

Items LookOf(const PedKey& ped);

// (2026-12-14) Whether an item is on a person now, from her own equipped state: IS_META_PED_USING_COMPONENT on the item's
// 32-bit hash (verified-high in VISE's sweep; it reads her outfit component, CPedECS component 7, not a copy). `lookcheck`
// on Pricilla Pace and the player: it agreed with the game's copy item by item and called every item of a control she
// did not wear not in use. 1 yes, 0 no, -1 no answer.
int ItemInUse(const PedKey& ped, std::uint64_t k) {
    std::uint64_t r[4] = {};
    if (!ped.first || !Call("IS_META_PED_USING_COMPONENT", {ped.first, ped.second, static_cast<std::uint32_t>(k)}, r)) return -1;
    return (r[0] & 0xFF) ? 1 : 0;
}

// Is this item (with its variant) on her now? Her equipped state says whether the item is in use (every variant of it
// alike); `copy` (the game's copy of her look, read once by the caller) says which variant when it lists the item; the
// copy alone when the native gives no answer.
bool ItemOn(const PedKey& ped, std::uint64_t k, const Items& copy) {
    const int u = ItemInUse(ped, k);
    if (u == 0) return false;
    bool listed = false, exact = false;
    for (std::uint64_t c : copy)
        if (static_cast<std::uint32_t>(c) == static_cast<std::uint32_t>(k)) listed = true, exact = exact || c == k;
    return u == 1 ? (!listed || exact) : exact;
}

// (2026-12-14) A person the mod may change, named to the scripts once ("candidate <lo> <hi> <why>"): they hold her
// model's own outfit (scripts/lib/hotcofvie_hold.luau, VISE::_REQUEST_MODEL_OUTFIT) so that our rebuilds do not lose the
// items of hers only that outfit keeps loaded (Pricilla Pace lost 13 for good without it, nothing with it). The scripts
// hold it, not the core: our host refuses VISE's own native ids (0x5649...), a host change for a later restart. Named:
// on select, focus, the Hot coffee page's partner, a profile, a survey, and our first change of her look (the last
// resort: then the hold comes after that change; the scripts' line says why "a first change"). Adults only, never a
// story character (their outfits are the game's own records) or the player.
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl
std::set<PedKey> g_candidates;

bool AnnounceCandidate(const PedKey& ped, const char* why) {
    if (!ped.first || ped == PlayerPed() || CharOf(ped) >= 0 || g_candidates.count(ped) || !PedAlive(ped) || !AdultPed(ped)) return false;
    g_candidates.insert(ped);
    char b[128];
    std::snprintf(b, sizeof b, "candidate %016llX %016llX %s", static_cast<unsigned long long>(ped.first),
                  static_cast<unsigned long long>(ped.second), why);
    BridgeAppend("bridge_script", b);
    return true;
}

// Each ped's look before our first change to it: "Put back" for peds the game has not dressed while the mod watched
// (people in the street are dressed when they appear, before anything records it).
std::map<PedKey, Items> g_firstLook;

// (1.3.1, the look guards) The builder's call, run under the native lock by LockedGuarded (core_engine.inl): a fault in
// it is caught and the lock let go (unguarded, a fault killed the game, or left the lock held: a hang, then the stall
// watchdog). A person whose build faulted is not built again this session (BuildRefused), never retried in a loop.
struct BuildWork {
    std::uintptr_t fn;
    std::uint32_t req;
    EngArr *arr, *none1, *none2;
    std::uint64_t *cbA, *cbB;
    bool built;
};
int BuildWorkRun(void* p) {
    BuildWork& w = *static_cast<BuildWork*>(p);
    w.built = reinterpret_cast<BuildFn>(w.fn)(w.req, w.arr, w.none1, w.none2, true, w.cbA, w.cbB);
    return 1;
}
std::set<PedKey> g_buildRefused;   // people whose build faulted: not built again this session
bool BuildRefused(const PedKey& ped) { return g_buildRefused.count(ped) != 0; }
void BuildFaulted(const PedKey& ped, const char* what) {
    if (!g_buildRefused.insert(ped).second) return;
    Log("dress %s: the game's builder faulted for %016llX %016llX: no build for this person again this session", what,
        static_cast<unsigned long long>(ped.first), static_cast<unsigned long long>(ped.second));
}

// Builds `items` as one item set into a request (the engine's builder, under the native lock); 0 if the game did not.
// key, ext: what the wear native takes for it. *faulted: the builder faulted (caught).
std::uint32_t BuildRequest(const Items& items, std::uint64_t& key, std::uint32_t& ext, bool* faulted = nullptr) {
    std::uint64_t r[4] = {};
    if (!Call(kCreate, {}, r)) return 0;
    std::uint32_t set = static_cast<std::uint32_t>(r[0]);
    for (std::uint64_t k : items) Call(kAdd, {set, k}, r);
    Call(kCreate, {}, r);
    std::uint32_t req = static_cast<std::uint32_t>(r[0]);
    std::uint32_t sets[1] = {set};
    EngArr arr{1, 1, sets}, none1{0, 0, nullptr}, none2{0, 0, nullptr};
    std::uint64_t cbA[4] = {}, cbB[4] = {};
    BuildWork work{g_base + kRvaBuilder, req, &arr, &none1, &none2, cbA, cbB, false};
    const int ran = LockedGuarded(reinterpret_cast<LockFn>(g_base + kRvaLockEnter), reinterpret_cast<LockFn>(g_base + kRvaLockLeave),
                                  reinterpret_cast<void*>(g_base + kRvaNativeLock), BuildWorkRun, &work);
    if (faulted) *faulted = ran < 0;
    const bool built = ran > 0 && work.built;
    Call(kRelease, {set}, r);
    key = 0;
    ext = 0;
    if (!built || !ReadKey(req, key, ext)) {
        Call(kRelease, {req}, r);
        return 0;
    }
    return req;
}

// Each person's look before our first change, built into a request that is held and never worn (people in the street
// only). The game frees the items nobody wears, and an item it has freed is left out of the next build (2026-12-09: a
// man's tee, trousers and beard could not be put back after a few changes); the held request keeps them loaded, and
// Put back wears it. Released when worn, or when the ped is gone.
std::map<PedKey, std::uint32_t> g_keeper;

// (1.3.1, the look guards) The wear's retries: tryOnce() until it is worn, up to `tries`, wait() between; gone() is asked
// before each try (a person who left the world or died while her items loaded was handed to the wear native, stale:
// a crash). >= 0 the try that wore it; -1 not worn in time; -2 she was gone.
template <class Try, class Gone, class Wait>
int WearTries(int tries, Try tryOnce, Gone gone, Wait wait) {
    for (int i = 0; i < tries; ++i) {
        if (gone()) return -2;
        if (tryOnce()) return i;
        wait();
    }
    return -1;
}

// (1.3.2) The first build of a session can take longer than one round (the release check's fresh folder: the player's
// first undress gave up after 6 s, the partner's passed in 7): a round that runs out is a wait, said so (`waiting`), and
// the same build gets one more round before it is given up. >= 0 the try that wore it (counted over both rounds); -1 not
// worn in either; -2 she was gone.
template <class Try, class Gone, class Wait, class Waiting>
int WearTriesTwice(int tries, Try tryOnce, Gone gone, Wait wait, Waiting waiting) {
    const int first = WearTries(tries, tryOnce, gone, wait);
    if (first != -1) return first;
    waiting();
    const int second = WearTries(tries, tryOnce, gone, wait);
    return second >= 0 ? tries + second : second;
}

// A request the ped now wears: it is hers (the one before it released, unless held as the keeper), the host's record of
// her look, and what the builder changed said
void WearAccepted(const PedKey& ped, std::uint32_t req, const Items& asked, const char* what) {
    std::uint64_t r[4] = {};
    auto old = g_ownRequest.find(ped);
    if (old != g_ownRequest.end() && old->second != req) {
        auto kp = g_keeper.find(ped);
        if (kp == g_keeper.end() || kp->second != old->second) Call(kRelease, {old->second}, r);
    }
    g_ownRequest[ped] = req;
    Items now = ReadItems(req);
    SetHostLook(ped, now.empty() ? asked : now);
    bool differs = false;
    for (std::uint64_t k : asked) differs = differs || !HasItem(now, k);
    for (std::uint64_t k : now) differs = differs || !HasItem(asked, k);
    if (!now.empty() && !asked.empty() && differs) {
        // the builder resolves the list (it can leave items out, and add defaults for empty slots)
        std::string out, added;
        char b[16];
        for (std::uint64_t k : asked)
            if (!HasItem(now, k) && out.size() < 200) { std::snprintf(b, sizeof(b), " %08X", static_cast<unsigned>(k)); out += b; }
        for (std::uint64_t k : now)
            if (!HasItem(asked, k) && added.size() < 200) { std::snprintf(b, sizeof(b), " %08X", static_cast<unsigned>(k)); added += b; }
        Log("dress %s: asked %zu items, the game built %zu; left out:%s; added:%s", what, asked.size(), now.size(),
            out.empty() ? " none" : out.c_str(), added.empty() ? " none" : added.c_str());
    }
    Status("%s: done", what);
}

// Puts a built request on the ped (waits up to 6 s for its items to load, then once more); on success the request is the ped's own
// (the one before it is released, unless it is held as the keeper).
bool WearRequest(const PedKey& ped, std::uint32_t req, std::uint64_t key, std::uint32_t ext, const Items& asked, const char* what) {
    std::uint64_t r[4] = {};
    const int worn = WearTriesTwice(60,
        [&] {
            std::uint64_t w[4] = {};
            return Call(kWear, {ped.first, ped.second, key, ext, 0}, w) && (w[0] & 0xFF);
        },
        [&] { return !PedAlive(ped); }, [] { hcv::wait(100); },
        [&] {
            Log("dress %s: %016llX %016llX: its items are still loading after 6 s: waiting once more (6 s at most)", what,
                static_cast<unsigned long long>(ped.first), static_cast<unsigned long long>(ped.second));
        });
    if (worn == -2) {
        Log("dress %s: %016llX %016llX left the world while it was put on: given up", what,
            static_cast<unsigned long long>(ped.first), static_cast<unsigned long long>(ped.second));
        Status("%s: not put on (that person is gone)", what);
        return false;
    }
    if (worn >= 0) {
        WearAccepted(ped, req, asked, what);
        return true;
    }
    Log("dress %s: %016llX %016llX: not accepted (its items did not load in 12 s)", what, static_cast<unsigned long long>(ped.first),
        static_cast<unsigned long long>(ped.second));
    Status("%s: not accepted (items did not load in 12 s)", what);
    return false;
}

// (2026-12-14) Her persistent body items (skin, head, hair: BodyOf) that we asked for and the builder left out. A build
// on a person the game made, once her look before ours was no longer held loaded, left out eleven such items and she
// stood without a face for good (`restorelook` after a survey's put-back). A build that would do that is never worn.
std::size_t LostBodyItems(const Items& asked, const Items& built, const Items& body) {
    if (built.empty()) return 0;   // nothing read back: WearRequest judges it
    std::size_t lost = 0;
    for (std::uint64_t k : asked)
        if (!HasItem(built, k) && HasItem(body, k)) ++lost;
    return lost;
}
bool PutBackKept(const PedKey& ped);   // core_menu.inl

// Builds `items` as one item set into a request for `ped` (Dress's checks first): the request (0: not built, said).
// required: the item that must be in the built set (else nothing is built; *missing says so when given).
std::uint32_t DressBuild(const PedKey& ped, const Items& items, const char* what, std::uint64_t required, bool* missing,
                         std::uint64_t& key, std::uint32_t& ext) {
    if (!ped.first || items.empty()) { Status("%s: nothing to put on", what); return 0; }
    if (BuildRefused(ped)) { Status("%s: not built (the game's builder faulted for this person earlier)", what); return 0; }
    if (!CodeIs(kRvaBuilder, kBuilderHead, sizeof(kBuilderHead)) || !CodeIs(kRvaLockEnter, kEnterHead, sizeof(kEnterHead)) ||
        !CodeIs(kRvaLockLeave, kLeaveHead, sizeof(kLeaveHead))) {
        Status("%s: the game code is not what this build has; refused", what);
        return 0;
    }
    if (!g_firstBody.count(ped)) {
        Items body = PersistentOf(ped);
        if (!body.empty()) g_firstBody[ped] = body;
    }
    if (!g_firstLook.count(ped)) AnnounceCandidate(ped, "a first change");   // the last resort (above)
    if (!g_firstLook.count(ped)) {
        Items before = LookOf(ped);
        if (!before.empty()) {
            g_firstLook[ped] = before;
            if (CharOf(ped) < 0 && !g_keeper.count(ped)) {
                std::uint64_t kk = 0;
                std::uint32_t ke = 0;
                bool faulted = false;
                if (std::uint32_t kr = BuildRequest(before, kk, ke, &faulted)) g_keeper[ped] = kr;
                else if (faulted) { BuildFaulted(ped, what); return 0; }
                else Log("dress %s: the look before could not be held (%zu items)", what, before.size());
            }
        }
    }
    std::uint64_t r[4] = {};
    bool faulted = false;
    std::uint32_t req = BuildRequest(items, key, ext, &faulted);
    if (faulted) { BuildFaulted(ped, what); Status("%s: the game's builder faulted (not built)", what); return 0; }
    if (!req) { Status("%s: the game did not build it", what); return 0; }
    if (required && !HasItem(ReadItems(req), required)) {
        if (missing) *missing = true;
        Call(kRelease, {req}, r);
        Status("%s: that part is unavailable for this outfit", what);
        return 0;
    }
    if (const std::size_t lost = LostBodyItems(items, ReadItems(req), BodyOf(ped).items)) {
        Call(kRelease, {req}, r);
        const bool back = PutBackKept(ped);   // her look before the mod's first change, when it is held
        Log("dress %s: not worn: the build would leave her without %zu body item(s)%s", what, lost,
            back ? "; put back as she was (her keeper)" : "; left as she is");
        Status("%s: not worn: the build would leave her without %zu body item(s)%s", what, lost, back ? "; put back as she was" : "");
        return 0;
    }
    return req;
}

// Builds `items` as one item set into a request and puts it on `ped` (waits for its items: DressJob below does not).
bool Dress(const PedKey& ped, const Items& items, const char* what, std::uint64_t required = 0, bool* missing = nullptr) {
    std::uint64_t key = 0, r[4] = {};
    std::uint32_t ext = 0;
    const std::uint32_t req = DressBuild(ped, items, what, required, missing, key, ext);
    if (!req) return false;
    if (WearRequest(ped, req, key, ext, items, what)) return true;
    Call(kRelease, {req}, r);
    return false;
}

// (1.3.3, the lead's J: no long waits on the fiber at a scene's start or end) A dress that does not wait: built now
// (DressBegin), the wear tried once a tick (DressPoll) as WearRequest's rounds do: 6 s, said, then 6 s more.
struct DressJob {
    PedKey ped{};
    std::uint32_t req = 0;
    std::uint64_t key = 0;
    std::uint32_t ext = 0;
    Items asked;
    std::string what;
    DWORD at = 0;
    bool saidWaiting = false;
    int state = 0;   // 0 nothing asked, 1 wearing, 2 worn, -1 not worn (said)
};

bool DressBegin(DressJob& j, const PedKey& ped, const Items& items, const char* what) {
    j = DressJob{};
    j.ped = ped, j.asked = items, j.what = what, j.at = GetTickCount();
    j.req = DressBuild(ped, items, what, 0, nullptr, j.key, j.ext);
    j.state = j.req ? 1 : -1;
    return j.req != 0;
}

// (1.3.4, the lead's U2) How long a job has waited at `now`: 0 when `now` was read before the job began. The start read
// the time, then asked the undress: `now - at` wrapped to 49 days, and both lines ("still loading after 6 s", "not
// accepted (12 s)") came at the very instant of the undress, for the player and the partner (2026-12-16, 06:37:09).
DWORD DressWaited(DWORD now, DWORD at) { return static_cast<std::int32_t>(now - at) > 0 ? now - at : 0; }

// The wait's words at `now` (pure, the selftest): the 6 s line once, then given up at 12 s
struct DressWaitWords {
    bool sayWaiting = false, giveUp = false;
};
DressWaitWords DressWaitStep(DressJob& j, DWORD now) {
    DressWaitWords w;
    const DWORD waited = DressWaited(now, j.at);
    if (!j.saidWaiting && waited >= 6000) j.saidWaiting = w.sayWaiting = true;
    w.giveUp = waited >= 12000;
    return w;
}

// One try (call it once a tick): 2 worn, 1 still loading, -1 not worn (said; the request released)
int DressPoll(DressJob& j, DWORD now) {
    if (j.state != 1) return j.state;
    std::uint64_t r[4] = {};
    if (!PedAlive(j.ped)) {
        Log("dress %s: %016llX %016llX left the world while it was put on: given up", j.what.c_str(), static_cast<unsigned long long>(j.ped.first),
            static_cast<unsigned long long>(j.ped.second));
        Call(kRelease, {j.req}, r);
        return j.state = -1;
    }
    std::uint64_t w[4] = {};
    if (Call(kWear, {j.ped.first, j.ped.second, j.key, j.ext, 0}, w) && (w[0] & 0xFF)) {
        WearAccepted(j.ped, j.req, j.asked, j.what.c_str());
        return j.state = 2;
    }
    const DressWaitWords said = DressWaitStep(j, now);
    if (said.sayWaiting)
        Log("dress %s: %016llX %016llX: its items are still loading after 6 s: waiting once more (6 s at most)", j.what.c_str(),
            static_cast<unsigned long long>(j.ped.first), static_cast<unsigned long long>(j.ped.second));
    if (said.giveUp) {
        Log("dress %s: %016llX %016llX: not accepted (its items did not load in 12 s)", j.what.c_str(), static_cast<unsigned long long>(j.ped.first),
            static_cast<unsigned long long>(j.ped.second));
        Status("%s: not accepted (items did not load in 12 s)", j.what.c_str());
        Call(kRelease, {j.req}, r);
        return j.state = -1;
    }
    return 1;
}


// Releases what is held for peds that have left the world (their own requests, the looks kept for Put back).
void ForgetGonePeds() {
    std::uint64_t r[4] = {};
    std::size_t n = 0;
    for (auto it = g_keeper.begin(); it != g_keeper.end();) {
        if (PedAlive(it->first)) { ++it; continue; }
        auto own = g_ownRequest.find(it->first);
        if (own == g_ownRequest.end() || own->second != it->second) Call(kRelease, {it->second}, r);
        it = g_keeper.erase(it);
        ++n;
    }
    for (auto it = g_ownRequest.begin(); it != g_ownRequest.end();) {
        if (PedAlive(it->first)) { ++it; continue; }
        Call(kRelease, {it->second}, r);
        g_firstLook.erase(it->first);
        g_firstBody.erase(it->first);
        g_candidates.erase(it->first);
        it = g_ownRequest.erase(it);
        ++n;
    }
    if (n) Log("forgot %zu look(s) of peds no longer in the world", n);
}

// What the ped wears now: the last look the game or we put on it; else everything it wears as the game says
// (people in the street, dressed before anything recorded it); else its persistent items.
Items LookOf(const PedKey& ped) {
    Items v = HostLook(ped, 0);
    if (!v.empty()) return v;
    v = CopyLook(ped, kCopyAll);
    if (!v.empty()) return v;
    return CopyLook(ped, kCopyWorn);
}

Items GameLookOf(const PedKey& ped) { return HostLook(ped, 1); }

// ---------------------------------------------------------------- outfits.ini

struct Outfit {
    std::string name;
    Items keys;
};
std::map<std::string, std::vector<Outfit>> g_outfits;  // section (lucia, jason, model_<hash>) -> outfits

// The outfits.ini section of a ped: the story character's name, else its model ("model_1a2b3c4d"); "" for none.
std::string OutfitSection(const PedKey& ped, int character) {
    if (character >= 0) return kCharName[character];
    if (!ped.first) return "";
    std::uint64_t r[4] = {};
    if (!Call("GET_ENTITY_MODEL", {ped.first, ped.second}, r) || !static_cast<std::uint32_t>(r[0])) return "";
    char b[24];
    std::snprintf(b, sizeof(b), "model_%08x", static_cast<std::uint32_t>(r[0]));
    return b;
}

std::string Trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The optional name index contains only names verified against their game hashes.
const std::string& WardrobeName(std::uint32_t hash) {
    static const auto names = [] {
        std::unordered_map<std::uint32_t, std::string> result;
        std::ifstream f(g_dir + "catalogue_names.tsv");
        std::string line;
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.size() < 10 || line[8] != '	' || line.find_first_not_of("0123456789ABCDEFabcdef") != 8) continue;
            result.emplace(static_cast<std::uint32_t>(std::strtoul(line.c_str(), nullptr, 16)), Trim(line.substr(9)));
        }
        return result;
    }();
    static const std::string missing;
    const auto found = names.find(hash);
    return found == names.end() ? missing : found->second;
}

std::string WardrobeLabel(std::uint32_t key) {
    const auto& name = WardrobeName(key);
    if (!name.empty()) return name;
    char label[9];
    std::snprintf(label, sizeof(label), "%08X", key);
    return label;
}

const std::vector<std::pair<std::string, std::string>>& StockOutfitNames() {
    static const auto names = [] {
        std::vector<std::pair<std::string, std::string>> result;
        std::ifstream f(g_dir + "named_outfits.tsv");
        std::string line;
        std::getline(f, line);
        while (std::getline(f, line)) {
            const auto end = line.find('	', 9);
            if (line.size() < 11 || line[8] != '	' || end == std::string::npos) continue;
            result.emplace_back(line.substr(9, end - 9), line.substr(0, 8));
        }
        std::sort(result.begin(), result.end());
        return result;
    }();
    return names;
}

// Keys: 0x + 16 hex digits, or 0x + 8 (an item of the common clothing type 0x44E21C90).
bool ParseKey(const std::string& t, std::uint64_t& key) {
    if (t.size() < 3 || t[0] != '0' || (t[1] != 'x' && t[1] != 'X')) return false;
    char* end = nullptr;
    std::uint64_t v = std::strtoull(t.c_str() + 2, &end, 16);
    if (!end || *end) return false;
    if (t.size() <= 10) v |= 0x44E21C9000000000ull;
    key = v;
    return true;
}

std::map<std::string, std::vector<Outfit>> ParseOutfits(const std::string& text) {
    std::map<std::string, std::vector<Outfit>> out;
    std::string section, line;
    std::size_t i = 0;
    while (i <= text.size()) {
        std::size_t j = text.find('\n', i);
        line = text.substr(i, j == std::string::npos ? std::string::npos : j - i);
        i = j == std::string::npos ? text.size() + 1 : j + 1;
        std::size_t c = line.find(';');
        if (c != std::string::npos) line = line.substr(0, c);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') { section = Lower(Trim(line.substr(1, line.size() - 2))); continue; }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos || section.empty()) continue;
        Outfit o;
        o.name = Trim(line.substr(0, eq));
        std::string rest = line.substr(eq + 1);
        std::size_t p = 0;
        while (p < rest.size()) {
            while (p < rest.size() && std::isspace(static_cast<unsigned char>(rest[p]))) ++p;
            std::size_t q = p;
            while (q < rest.size() && !std::isspace(static_cast<unsigned char>(rest[q]))) ++q;
            std::uint64_t k;
            if (q > p && ParseKey(rest.substr(p, q - p), k)) o.keys.push_back(k);
            p = q;
        }
        if (!o.name.empty() && !o.keys.empty()) out[section].push_back(std::move(o));
    }
    return out;
}

std::string ReadFile(const std::string& path) {
    std::string s;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return s;
    char b[4096];
    for (std::size_t n; (n = std::fread(b, 1, sizeof(b), f)) > 0;) s.append(b, n);
    std::fclose(f);
    return s;
}

const char* const kOutfitsHeader =
    "; Hot CofVIe outfits (the menu > Outfits). One section per character: [lucia] and [jason]; other people by their\r\n"
    "; model, [model_<hash>] (saved from Character: Selected).\r\n"
    "; Each line: a name = the item keys of the clothes (0x + 16 hex digits). Only clothes are stored: putting an\r\n"
    "; outfit on keeps the character's own body items (skin, hair, tattoos). Lines starting with ; are notes.\r\n"
    "; \"Save current look\" in the menu appends here; rename the lines as you like.\r\n";

void LoadOutfits() {
    std::string path = g_dir + "outfits.ini";
    std::string text = ReadFile(path);
    if (text.empty()) {
        // First run: empty, as config/outfits.ini ("Save current look" fills it).
        text = std::string(kOutfitsHeader) + "\r\n[lucia]\r\n\r\n[jason]\r\n";
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
            std::fwrite(text.data(), 1, text.size(), f);
            std::fclose(f);
        }
    }
    g_outfits = ParseOutfits(text);
    std::size_t n = 0;
    for (auto& s : g_outfits) n += s.second.size();
    Log("outfits.ini: %zu outfit(s)", n);
}

// Appends "name = keys" at the end of the character's section (adding the section at the end if missing).
bool AppendOutfit(const std::string& section, const std::string& name, const Items& keys) {
    std::string path = g_dir + "outfits.ini";
    std::string text = ReadFile(path);
    if (text.empty()) text = kOutfitsHeader;
    std::vector<std::string> lines;
    for (std::size_t i = 0; i <= text.size();) {
        std::size_t j = text.find('\n', i);
        std::string l = text.substr(i, j == std::string::npos ? std::string::npos : j - i);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        lines.push_back(l);
        if (j == std::string::npos) break;
        i = j + 1;
    }
    while (!lines.empty() && Trim(lines.back()).empty()) lines.pop_back();
    std::string line = name + " =";
    char b[24];
    for (std::uint64_t k : keys) {
        std::snprintf(b, sizeof(b), " 0x%016llX", static_cast<unsigned long long>(k));
        line += b;
    }
    std::size_t head = lines.size();
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (Lower(Trim(lines[i])) == "[" + section + "]") { head = i; break; }
    if (head == lines.size()) {
        lines.push_back("");
        lines.push_back("[" + section + "]");
        lines.push_back(line);
    } else {
        std::size_t end = head + 1;
        while (end < lines.size() && !(Trim(lines[end]).size() > 1 && Trim(lines[end]).front() == '[')) ++end;
        std::size_t at = end;
        while (at > head + 1 && Trim(lines[at - 1]).empty()) --at;  // before the blank lines ahead of the next section
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(at), line);
    }
    std::string out;
    for (const std::string& l : lines) out += l + "\r\n";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fwrite(out.data(), 1, out.size(), f);
    std::fclose(f);
    return true;
}

// ---------------------------------------------------------------- the clothing catalogue
//
// The game's item database (pointer at image+0xABB75A0): a sorted array at +0x58 with a u16 count at +0x60 of
// 0x68-byte entries: u32 item at +0, record pointer at +8, category at +0x14, group at +0x18 (0xC2286F01 =
// clothing), tags at +0x38 (pointer, u16 count; 16-byte elements holding two u32 tags at +0 and +8), slots at +0x48
// (pointer, u16 count; 16-byte elements, the slot at +8). 27,114 items, 4,859 clothing (build 1794606036).
// Tag 0x207EC4AF is on Lucia's clothes, 0xBA83522E on Jason's (both on about a thousand).
constexpr std::uintptr_t kItemDb = 0xABB75A0;
constexpr std::uint32_t kTagOf[2] = {0x207EC4AFu, 0xBA83522Eu};
constexpr std::uint32_t kSlotClothing = 0x1B69504Du;

struct CatItem {
    std::uint32_t item = 0, category = 0;
    std::vector<std::uint32_t> slots;  // where it is worn (without kSlotClothing)
    bool fits[2] = {false, false};     // Lucia, Jason
};
std::vector<CatItem> g_catalogue;

bool LoadCatalogue() {
    if (!g_catalogue.empty()) return true;
    std::uint64_t db = 0, arr = 0;
    std::uint16_t n = 0;
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + kItemDb), &db, 8) || !LooksLikePointer(db) ||
        !ReadOk(reinterpret_cast<const void*>(db + 0x58), &arr, 8) || !ReadOk(reinterpret_cast<const void*>(db + 0x60), &n, 2) ||
        !LooksLikePointer(arr) || n == 0)
        return false;
    std::vector<std::uint8_t> raw(std::size_t(n) * 0x68);
    if (!ReadOk(reinterpret_cast<const void*>(arr), raw.data(), raw.size())) return false;
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint8_t* e = raw.data() + i * 0x68;
        std::uint32_t group;
        std::memcpy(&group, e + 0x18, 4);
        if (group != kGroupClothing) continue;
        CatItem c;
        std::memcpy(&c.item, e, 4);
        std::memcpy(&c.category, e + 0x14, 4);
        std::uint64_t tp, sp;
        std::uint16_t tc, sc;
        std::memcpy(&tp, e + 0x38, 8);
        std::memcpy(&tc, e + 0x40, 2);
        std::memcpy(&sp, e + 0x48, 8);
        std::memcpy(&sc, e + 0x50, 2);
        std::vector<std::uint32_t> t(std::size_t(tc < 64 ? tc : 64) * 4), sl(std::size_t(sc < 16 ? sc : 16) * 4);
        if (!t.empty() && LooksLikePointer(tp) && ReadOk(reinterpret_cast<const void*>(tp), t.data(), t.size() * 4))
            for (std::size_t j = 0; j < t.size(); j += 2)
                for (int ch = 0; ch < 2; ++ch)
                    if (t[j] == kTagOf[ch]) c.fits[ch] = true;
        if (!sl.empty() && LooksLikePointer(sp) && ReadOk(reinterpret_cast<const void*>(sp), sl.data(), sl.size() * 4))
            for (std::size_t j = 2; j < sl.size(); j += 4)
                if (sl[j] != kSlotClothing) c.slots.push_back(sl[j]);
        g_catalogue.push_back(std::move(c));
    }
    Log("catalogue: %zu clothing items of %u in the item database", g_catalogue.size(), n);
    return !g_catalogue.empty();
}

std::string SlotLabel(std::uint32_t slot) {
    auto it = g_slotName.find(slot);
    if (it != g_slotName.end()) return it->second;
    char b[24];
    std::snprintf(b, sizeof(b), "Slot %08X", slot);
    return b;
}

bool WriteCatalogue() {
    if (!LoadCatalogue()) return false;
    FILE* f = std::fopen((g_dir + "clothing_catalogue.tsv").c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "# GTA VI clothing items (ITEMDATABASE, group 0xC2286F01), read from game memory by Hot CofVIe.\r\n"
                    "# item\tcategory\tslots (without 1B69504D)\tfits (L = Lucia, J = Jason)\tcategory name\r\n");
    for (const CatItem& c : g_catalogue) {
        std::string slots;
        char b[16];
        for (std::uint32_t sl : c.slots) {
            std::snprintf(b, sizeof(b), "%s%08X", slots.empty() ? "" : " ", sl);
            slots += b;
        }
        std::fprintf(f, "%08X\t%08X\t%s\t%s%s\t%s\r\n", c.item, c.category, slots.c_str(), c.fits[0] ? "L" : "", c.fits[1] ? "J" : "",
                     CategoryName(c.category).c_str());
    }
    std::fclose(f);
    return true;
}
