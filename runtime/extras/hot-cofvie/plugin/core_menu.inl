// Part of hotcofvie_core.cpp: the menu. Keys, menu state, the animation library and search state, the clothing
// actions, and Rebuild (the whole menu, rebuilt after changes).

// ---------------------------------------------------------------- the menu

// The menu keys (the menu library's, plugin/sdk/hcv/ui.hpp): numpad 8 / 2 or the arrows move, 4 / 6 or left / right
// change a value, 5 or Enter selects, 0 or Backspace goes back. The open key is F5, or the one setup asked for
// (keys.ini: "menu = F1".."F12").
std::uint32_t g_menuKey = 0x74;  // VK_F5
std::string g_menuKeyName = "F5";
// (Order 39) The key that opens the phone pages' launcher with the phone out (the scripts read it: `tipkey`'s second
// line): keys.ini "launcher = F1".."F12", Insert, Home or End; F8 unless set (setup writes one that is free on the
// runner: vodka's own hotkeys are F5 to F10).
std::string g_launcherKeyName = "F8";
// (2026-12-14) The button of our prompt lines (the club's Tip for more, the street's Pay for services, the car scene's
// start; Order 26): keys.ini "tip_key = <a pad button>" (A, B, X, Y, LB, RB, LS, RS, View, Menu, DpadUp, DpadDown,
// DpadLeft, DpadRight), pressed on a pad as that button and on the keyboard as the first key the runner's bindings.ini
// gives it (core_pad.inl), so a pad player can press it and the game's own icons fit it. The default is DpadDown: the
// game leaves it free in the VIP booth, on the street with a person focused and at the wheel by what is known (Y, X,
// B, RB are the game's there; the d-pad's up is the phone, its right the roof and radio in a car, its left the radio
// and vehicle menu at the wheel by Larp's notes; LB held the weapon wheel). An old key (a letter, a digit or F1..F12:
// the first version's T) is still read: then the key alone, drawn as a key. Read by the scripts (they ask `tipkey`).
std::uint32_t g_tipKey = 0;     // an old key (0: none, the button is used)
std::string g_tipKeyName;
int g_tipButton = -1;           // the pad button (Pad index, core_pad.inl), set by LoadMenuKey (DpadDown by default)
std::string g_tipButtonName = "DpadDown";
// While the tip is offered (the club's script: `tipoffer <row text>` / `tipoffer off`): the menu's root has that row
// at the top; choosing it tells the script ("club tip"). Empty: no row.
std::string g_tipOffer;

bool TipButtonNamed(const std::string& v);   // core_pad.inl

void LoadMenuKey() {
    std::ifstream f(g_dir + "keys.ini");
    std::string line;
    while (std::getline(f, line)) {
        std::size_t eq = line.find('=');
        if (eq == std::string::npos || line[0] == ';') continue;
        const std::string name = Lower(Trim(line.substr(0, eq)));
        if (name == "tip_key") {
            std::string v = Trim(line.substr(eq + 1));
            int fn = (v.size() >= 2 && (v[0] == 'F' || v[0] == 'f')) ? std::atoi(v.c_str() + 1) : 0;
            if (TipButtonNamed(v)) {
                // a pad button (Order 26)
            } else if (fn >= 1 && fn <= 12) {
                g_tipKey = 0x70 + static_cast<std::uint32_t>(fn - 1), g_tipKeyName = "F" + std::to_string(fn);
            } else if (v.size() == 1 && std::isalnum(static_cast<unsigned char>(v[0]))) {
                g_tipKey = static_cast<std::uint32_t>(std::toupper(static_cast<unsigned char>(v[0]))), g_tipKeyName = std::string(1, static_cast<char>(g_tipKey));
            } else {
                Log("keys.ini: tip_key = %s is not a pad button (A, B, X, Y, LB, RB, LS, RS, View, Menu, DpadUp, DpadDown, "
                    "DpadLeft, DpadRight), a letter, a digit or F1..F12: %s", v.c_str(), g_tipButtonName.c_str());
            }
            continue;
        }
        if (name == "launcher") {
            const std::string v = Trim(line.substr(eq + 1));
            const int fn = (v.size() >= 2 && (v[0] == 'F' || v[0] == 'f')) ? std::atoi(v.c_str() + 1) : 0;
            const std::string lv = Lower(v);
            if (fn >= 1 && fn <= 12) g_launcherKeyName = "F" + std::to_string(fn);
            else if (lv == "insert" || lv == "home" || lv == "end") g_launcherKeyName = lv == "insert" ? "Insert" : lv == "home" ? "Home" : "End";
            else Log("keys.ini: launcher = %s is not F1..F12, Insert, Home or End: %s", v.c_str(), g_launcherKeyName.c_str());
            continue;
        }
        if (name != "menu") continue;
        std::string v = Trim(line.substr(eq + 1));
        int n = (v.size() >= 2 && (v[0] == 'F' || v[0] == 'f')) ? std::atoi(v.c_str() + 1) : 0;
        if (n >= 1 && n <= 12) {
            g_menuKey = 0x70 + static_cast<std::uint32_t>(n - 1);  // VK_F1..VK_F12
            g_menuKeyName = "F" + std::to_string(n);
        } else {
            Log("keys.ini: menu = %s is not F1..F12: F5", v.c_str());
        }
    }
}

hcv::ui::KeyMap Keys() {
    hcv::ui::KeyMap m;
    m.open = {g_menuKey};
    return m;
}
std::unique_ptr<hcv::ui::InputQueue> g_input = std::make_unique<hcv::ui::InputQueue>(Keys());  // fed from the host's pop_key every tick

int g_who = 0;  // 0 the player, 1 Lucia, 2 Jason, 3 the selected ped
std::unique_ptr<hcv::ui::Menu> g_menu;
// Whether the menu as built has the club's tip row on top of its root (Rebuild sets it): a path read from the open menu
// counts that row; the constant paths (kRoot*) do not
bool g_menuHasTip = false;

// A menu path in constant terms (as kRoot* count the root): one less on the root when the menu has the tip's row,
// never below zero. Rebuild adds the row back when it builds one.
std::vector<int> MenuPathConst(std::vector<int> path, bool hasTip) {
    if (hasTip && !path.empty()) path[0] = std::max(0, path[0] - 1);
    return path;
}

// The open menu's path in constant terms (for AskRebuild)
std::vector<int> MenuPath() {
    return g_menu ? MenuPathConst(g_menu->Path(), g_menuHasTip) : std::vector<int>{};
}
// Pages by context, for the quick keys: the animation pages, and the list pages where 3 plays / wears the next item.
std::vector<const hcv::ui::Page*> g_animPages, g_nextPages;
bool IsIn(const std::vector<const hcv::ui::Page*>& v, const hcv::ui::Page* p) { return std::find(v.begin(), v.end(), p) != v.end(); }
void QuickKey(int k);  // the page's quick keys 1 / 2 / 3 (numpad 1 / 7 / 3), below
bool RawKey(std::uint32_t vk, int down);  // typing, numpad /, the quick keys, numpad 9, below
std::string QuickLine();
// The menu shows the target's look and outfits, so it is rebuilt after changes, but never inside its own Handle
// (a callback replacing the menu would free it under its feet): callbacks ask, the script loop rebuilds.
// The path puts the cursor back: item index on each page, entering every page but the last.
bool g_rebuild = false;
std::vector<int> g_rebuildPath;
// The root page from the top (a menu path starts with one of these): hot coffee first, then the animation and
// clothing tools.
enum RootItem : int {
    kRootHotCoffee = 0,
    kRootSelect,
    kRootAnims,
    kRootCharacter,
    kRootRemove,
    kRootOutfits,
    kRootBrowse,
    kRootSave,
    kRootPutBack,
    kRootReload,
    kRootBodyDetails,
};

void AskRebuild(std::vector<int> path) {
    g_rebuild = true;
    g_rebuildPath = std::move(path);
}

// ---------------------------------------------------------------- animation library (animations.tsv)
// Built by vi-mods/tools/anim_library.py: category, group, label, who, mode, dict, clip, dict2, clip2, seconds.
// who: a anyone, m man, f woman, j Jason, l Lucia, p a pair (dict/clip Jason's part or person A, dict2/clip2 the
// other); for m/f, dict2/clip2 is the other gender's version.
struct AnimEntry {
    std::string cat, group, label;
    char who = 'a';
    bool loop = true;
    std::string dict, clip, dict2, clip2;
    float secs = 0.0f;
    char place = 0;  // pairs: 'f' face to face, 's' side by side, 'o' one shared spot; 0 not said
    bool hidden = false;  // found by search only (the story's one-shot scene clips)
    std::string search;   // category, group, label, dict and clip as SearchText, for the search
};
std::vector<AnimEntry> g_animLib;
bool g_animLibTried = false;
int g_animLibGen = 0;  // bumped on every load: menu buttons hold (generation, index), not copies
int g_animOn = 0;    // Play on: 0 me, 1 me + partner, 2 Lucia, 3 Jason, 4 the selected ped
int g_animMode = 0;  // 0 as listed, 1 loop, 2 once (holds the end)
bool g_moveBreaks = true;  // moving ends an animation playing on the player
int g_pairPlace = 0;        // pairs: 0 auto (as the library says), 1 face to face, 2 side by side, 3 same spot
float g_pairDist = 0.5f;    // metres between the two of a pair
float g_animBlend = 0.25f;  // seconds to blend into and out of an animation (the game takes seconds, not speeds)
DWORD g_animStartedAt = 0, g_lastMenuKey = 0;
constexpr std::uint32_t kInputMoveLR = 0x4D8FB4C1u, kInputMoveUD = 0xFDA83190u;  // INPUT_MOVE_LR / _UD (game scripts' hashes)

std::string ReadFile(const std::string& path);
std::string SearchText(const std::string& in);

void LoadAnimLib() {
    g_animLibTried = true;
    ++g_animLibGen;
    g_animLib.clear();
    std::string text = ReadFile(g_dir + "animations.tsv");
    for (std::size_t i = 0; i < text.size();) {
        std::size_t j = text.find('\n', i);
        if (j == std::string::npos) j = text.size();
        std::string line = text.substr(i, j - i);
        i = j + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        for (std::size_t a = 0;;) {
            std::size_t b = line.find('\t', a);
            f.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
            if (b == std::string::npos) break;
            a = b + 1;
        }
        if (f.size() < 7) continue;
        AnimEntry e;
        e.cat = f[0];
        e.group = f[1];
        e.label = f[2];
        e.who = f[3].empty() ? 'a' : f[3][0];
        e.loop = f[4] != "once";
        e.dict = f[5];
        e.clip = f[6];
        if (f.size() > 8) { e.dict2 = f[7]; e.clip2 = f[8]; }
        if (f.size() > 9) e.secs = static_cast<float>(std::atof(f[9].c_str()));
        if (f.size() > 10) e.place = f[10] == "face" ? 'f' : f[10] == "side" ? 's' : f[10] == "same" ? 'o' : 0;
        e.hidden = f.size() > 11 && f[11] == "1";
        e.search = SearchText(e.cat + " " + e.group + " " + e.label + " " + e.dict + " " + e.clip);
        g_animLib.push_back(std::move(e));
    }
    Log("animations.tsv: %zu animations", g_animLib.size());
}

void PlayEntry(const AnimEntry& e);  // below, with the animation engine
void StopAnimsMenu();
void BringPartnerMenu();

// ---------------------------------------------------------------- animation search (typed in the menu)
std::string g_query;   // the search the results page shows ("" = none)
std::string g_typed;   // what is being typed
bool g_typing = false;

// Lower case, anything but letters and digits as spaces: "scripted@story@bil_fun" -> "scripted story bil fun".
std::string SearchText(const std::string& in) {
    std::string out(in.size(), ' ');
    for (std::size_t i = 0; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        out[i] = std::isalnum(c) && c < 128 ? static_cast<char>(std::tolower(c)) : ' ';
    }
    return out;
}

void StartSearch() {
    g_typing = true;
    g_typed = g_query;
}

// The clothing tools' choice of ped (the player, a story character or the selected ped), unchecked: for titles only.
PedKey TargetRaw(int& character) {
    if (g_who == 0 || g_who == 3) {
        PedKey p = g_who == 0 ? PlayerPed() : Selected();
        character = p.first ? CharOf(p) : -1;
        return p;
    }
    character = g_who - 1;
    return CharPed(character);
}

// The clothing tools' target. Anyone but the player must be an adult (core_engine.inl): else nobody ({0, 0}), the
// status says so, and g_targetRefused is set (the tools then keep that status, not "... is not around").
bool g_targetRefused = false;

PedKey Target(int& character) {
    g_targetRefused = false;
    PedKey p = TargetRaw(character);
    if (p.first && !(p == PlayerPed()) && !AdultPed(p)) {
        AdultRefused(p, "clothing", "Clothing: that person is not available");
        g_targetRefused = true;
        character = -1;
        return {0, 0};
    }
    return p;
}

std::string TargetTitle() {
    int c = -1;
    PedKey p = TargetRaw(c);
    if (g_who == 3) return !p.first ? "the selected ped (none selected)" : c >= 0 ? kCharTitle[c] : "the selected ped";
    if (!p.first) return g_who == 0 ? "the player" : kCharTitle[g_who - 1];
    return c >= 0 ? kCharTitle[c] : "the player";
}

bool IsMale(const PedKey& ped);  // core_anim.inl


// (1.3.1, a diagnosis: a community report of a street woman's face gone after Remove / an outfit) The items of a person's
// look KindOf takes for unnamed clothes (not in her persistent items nor in Z-ROX's body table) that a change drops:
// one line a build, so a reproduction says whether head pieces are among them. Logged only; nothing else changes.
void LogDroppedUnnamed(const char* what, const Items& dropped) {
    if (dropped.empty()) return;
    std::string hashes;
    char b[24];
    for (std::uint64_t k : dropped)
        if (hashes.size() < 400) { std::snprintf(b, sizeof b, " %016llX", static_cast<unsigned long long>(k)); hashes += b; }
    Log("dress %s: dropping %zu unnamed item(s):%s", what, dropped.size(), hashes.c_str());
}

// Removes the clothing and underwear items `pick` selects from the target's look.
template <class Pick>
void Remove(const char* what, Pick pick, std::vector<int> path) {
    int c = -1;
    PedKey ped = Target(c);
    if (!ped.first) {
        if (!g_targetRefused) Status("%s: %s is not around", what, TargetTitle().c_str());
        return;
    }
    Items look = LookOf(ped), keep;
    for (const auto item : CopyLook(ped, kCopyAll)) {
        if (body_details::DetailKind(static_cast<std::uint32_t>(item)) && !HasItem(look, item))
            look.push_back(item);
    }
    Body persistent = BodyOf(ped);
    int removed = 0, unnamed = 0;
    Items droppedUnnamed;
    for (std::uint64_t k : look) {
        Kind kind = KindOf(k, persistent);
        if (kind == Kind::Unnamed) ++unnamed;
        if (kind != Kind::Body && pick(k, Info(k), kind)) {
            ++removed;
            if (kind == Kind::Unnamed) droppedUnnamed.push_back(k);
        } else {
            keep.push_back(k);
        }
    }
    if (removed) LogDroppedUnnamed(what, droppedUnnamed);
    if (!removed && unnamed) {
        Status("%s: this person's %d clothing item(s) have no names in the game, so no body area: use One item or Everything", what, unnamed);
        return;
    }
    if (!removed) { Status("%s: nothing worn there", what); return; }
    Dress(ped, keep, what);
    AskRebuild(std::move(path));
}

void PutOn(const Outfit& o, std::vector<int> path) {
    int c = -1;
    PedKey ped = Target(c);
    if (!ped.first) {
        if (!g_targetRefused) Status("%s: %s is not around", o.name.c_str(), TargetTitle().c_str());
        return;
    }
    Items items, droppedUnnamed;
    Body persistent = BodyOf(ped);
    for (std::uint64_t k : LookOf(ped)) {
        const Kind kind = KindOf(k, persistent);
        if (kind == Kind::Body) items.push_back(k);  // the body stays
        else if (kind == Kind::Unnamed) droppedUnnamed.push_back(k);
    }
    LogDroppedUnnamed(o.name.c_str(), droppedUnnamed);
    for (std::uint64_t k : o.keys)
        if (!HasItem(items, k)) items.push_back(k);
    Dress(ped, items, o.name.c_str());
    AskRebuild(std::move(path));
}

void SaveLook() {
    int c = -1;
    PedKey ped = Target(c);
    if (g_targetRefused) return;
    std::string section = OutfitSection(ped, c);
    if (section.empty()) { Status("Save: %s is not around", TargetTitle().c_str()); return; }
    Items clothes;
    Body persistent = BodyOf(ped);
    for (std::uint64_t k : LookOf(ped))
        if (KindOf(k, persistent) != Kind::Body) clothes.push_back(k);
    if (clothes.empty()) { Status("Save: %s wears no clothes", TargetTitle().c_str()); return; }
    SYSTEMTIME st;
    GetLocalTime(&st);
    char name[64];
    std::snprintf(name, sizeof(name), "Saved %04u-%02u-%02u %02u:%02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    if (AppendOutfit(section, name, clothes)) {
        LoadOutfits();
        Status("Saved as \"%s\" (%zu items) in outfits.ini [%s]", name, clothes.size(), section.c_str());
    } else {
        Status("Save: outfits.ini could not be written");
    }
    AskRebuild({kRootSave});
}

// A person's look as it was before our first change, worn again from the request held for it (see g_keeper). The
// keeper stays held while she is in the world (2026-12-14): it was used up here, and once the next change released it
// the game no longer held her own body items loaded, so a later build could leave them out (a made person without a
// face). Now Put back can be used again, and ForgetGonePeds lets it go when she is gone.
bool PutBackKept(const PedKey& ped) {
    auto kp = g_keeper.find(ped);
    if (kp == g_keeper.end()) return false;
    std::uint64_t key = 0;
    std::uint32_t ext = 0;
    std::uint32_t req = kp->second;
    if (!ReadKey(req, key, ext) || !WearRequest(ped, req, key, ext, g_firstLook.count(ped) ? g_firstLook[ped] : Items{}, "Put back"))
        return false;
    return true;   // worn: her own request now, and still the keeper (WearRequest never releases the keeper's)
}

// Put back on one person: the look held from before the mod's first change to them, else the game's outfit, else the
// look first seen. False when there was nothing to put back (said in the status line).
bool PutBackOn(const PedKey& ped, const std::string& title) {
    if (PutBackKept(ped)) return true;
    Items v = GameLookOf(ped);
    if (v.empty()) {
        // a person the game dressed before the mod watched: the look before our first change
        auto it = g_firstLook.find(ped);
        if (it != g_firstLook.end()) v = it->second;
    }
    if (v.empty()) { Status("Put back: no outfit from the game recorded for %s yet", title.c_str()); return false; }
    Dress(ped, v, "Put back");
    return true;
}

void PutBack() {
    int c = -1;
    PedKey ped = Target(c);
    if (g_targetRefused) return;
    if (!ped.first || !PedAlive(ped)) {   // (1.3.1, the look guards) never a Put back on someone gone
        Status("Put back: %s is not around", TargetTitle().c_str());
        return;
    }
    if (PutBackOn(ped, TargetTitle())) AskRebuild({kRootPutBack});
}

// `putback player` / `putback <lo> <hi>` (the scripts: the club's VIP puts both back after its scene, 2026-12-14): Put
// back on that person without the menu's Who; adults only, as the clothing tools.
void PutBackPed(const PedKey& ped, const char* title) {
    if (!ped.first || !PedAlive(ped)) { Status("Put back: %s is not around", title); return; }
    if (!(ped == PlayerPed()) && !AdultPed(ped)) {
        AdultRefused(ped, "clothing", "Clothing: that person is not available");
        return;
    }
    PutBackOn(ped, title);
}

// Puts one catalogue item on the target, replacing the clothes worn in the same slots.
void WearItem(const CatItem& c, std::vector<int> path) {
    int ch = -1;
    PedKey ped = Target(ch);
    if (!ped.first) {
        if (!g_targetRefused) Status("%s is not around", TargetTitle().c_str());
        return;
    }
    Items keep;
    Body persistent = BodyOf(ped);
    int replaced = 0;
    for (std::uint64_t k : LookOf(ped)) {
        if (KindOf(k, persistent) == Kind::Clothing) {
            bool clash = false;
            for (std::uint32_t s : Info(k).slots)
                if (s != kSlotClothing && std::find(c.slots.begin(), c.slots.end(), s) != c.slots.end()) clash = true;
            if (clash) { ++replaced; continue; }
        }
        keep.push_back(k);
    }
    std::uint64_t key = (0x44E21C90ull << 32) | c.item;
    if (!HasItem(keep, key)) keep.push_back(key);
    char what[64];
    std::snprintf(what, sizeof(what), "%s %08X", CategoryName(c.category).c_str(), c.item);
    Dress(ped, keep, what);
    AskRebuild(std::move(path));
}

void HcMenu(hcv::ui::Menu& menu, hcv::ui::Page& page, hcv::ui::Page& select, hcv::ui::Page& dev);  // core_hotcoffee.inl
void SelMenu(hcv::ui::Page& page);                           // core_select.inl

#include "core_body_details.inl"

void Rebuild(const std::vector<int>& path_) {
    HC_PERF("Rebuild (the menu)");   // (1.3.3) `perf`
    using namespace hcv::ui;
    std::vector<int> path = path_;   // the tip's row on top shifts the root's items one down (paths come in constant terms)
    if (!g_tipOffer.empty() && !path.empty()) path[0] += 1;
    g_menuHasTip = !g_tipOffer.empty();
    int c = -1;
    PedKey ped = Target(c);
    LARGE_INTEGER rbStart, rbFreq;
    QueryPerformanceCounter(&rbStart);
    auto m = std::make_unique<Menu>("Hot CofVIe");
    g_animPages.clear();
    g_nextPages.clear();
    Page& remove = m->AddPage("REMOVE");
    Page& single = m->AddPage("ONE ITEM");
    Page& outfits = m->AddPage("OUTFITS");
    Page& browse = m->AddPage("BROWSE");
    Page& details = m->AddPage("BODY DETAILS");
    Page& anims = m->AddPage("ANIMATIONS");
    Page& hotCoffee = m->AddPage("HOT COFFEE");
    Page& select = m->AddPage("SELECT A PED");
    Page& hcDev = m->AddPage("HOT COFFEE: DEV");
    g_animPages.push_back(&anims);
    g_nextPages.push_back(&outfits);
    std::vector<std::string> who{"Player", "Lucia", "Jason", "Selected"};
    // the club's Tip for more on top while it is offered (the game's VIP), then hot coffee first; choosing a ped, the
    // animation player and the clothing tools after it (same order as RootItem)
    if (!g_tipOffer.empty())
        m->Root().Button(g_tipOffer, [] { BridgeAppend("bridge_script", "club tip"); Status("Tip for more: asked"); })
            .Hint("The game's VIP: a scene with her here, paid (the club's script)");
    m->Root()
        .Submenu("Hot coffee", hotCoffee)
        .Hint("Interactive: keep the rhythm, build it up, finish on the beat. With the other story character or the selected ped")
        .Submenu("Select a ped", select)
        .Hint("Choose a person (numpad 9: the one in the middle of the screen) as the partner, or to dress")
        .Submenu("Animations", anims)
        .Hint("Play an animation on the player, Lucia, Jason or the selected ped, alone or with a partner")
        .Choice("Character", &g_who, who, [] { AskRebuild({kRootCharacter}); })
        .Hint("Clothing tools: 4/6 to choose the player, Lucia or Jason wherever they are, or the selected ped")
        .Submenu("Remove", remove)
        .Submenu("Outfits", outfits)
        .Submenu("Browse all clothing", browse)
        .Hint("Every clothing item in the game that fits this character, by category")
        .Button("Save current look", [] { SaveLook(); })
        .Hint("Append the clothes worn now to outfits.ini")
        .Button("Put back the game's outfit", [] { PutBack(); })
        .Hint("The outfit the game last put on this character")
        .Button("Reload outfits.ini and names", [] { LoadOutfits(); LoadNames(); LoadAnimLib(); Status("outfits.ini, categories.ini and animations.tsv reloaded"); AskRebuild({kRootReload}); })
        .Hint("Also reloads animations.tsv")
        .Submenu("Body details", details)
        .Hint("Choose compatible body parts and styles for an adult character");
    body_details::Draw(*m, details, ped);
    HcMenu(*m, hotCoffee, select, hcDev);
    SelMenu(select);
    for (std::size_t i = 0; i < std::size(kAreas); ++i) {
        const Area* area = &kAreas[i];
        int idx = static_cast<int>(i);
        remove.Button(area->name, [area, idx] {
            Remove(area->name, [area](std::uint64_t, const ItemInfo& inf, Kind kind) { return kind == Kind::Clothing && InArea(inf, *area); }, {kRootRemove, idx});
        });
    }
    const int nAreas = static_cast<int>(std::size(kAreas));
    remove.Button("Underwear", [nAreas] {
              Remove("Underwear", [](std::uint64_t, const ItemInfo& inf, Kind kind) {
                  return kind == Kind::Underwear || (kind == Kind::Clothing && std::find(inf.slots.begin(), inf.slots.end(), kSlotUnderwear) != inf.slots.end());
              }, {kRootRemove, nAreas});
          })
        .Hint("Briefs and thongs, and items with no shop entry that are not body (e.g. Jason's own briefs)")
        .Button("Everything", [nAreas] { Remove("Everything", [](std::uint64_t, const ItemInfo&, Kind) { return true; }, {kRootRemove, nAreas + 1}); })
        .Hint("All clothing and underwear")
        .Submenu("One item", single);
    int n = 0;
    if (ped.first) {
        Body persistent = BodyOf(ped);
        for (std::uint64_t k : LookOf(ped)) {
            Kind kind = KindOf(k, persistent);
            if (kind == Kind::Body) continue;
            const ItemInfo& inf = Info(k);
            const auto& original = WardrobeName(static_cast<std::uint32_t>(k));
            std::string label = original.empty() ? AreaName(inf) + "  " + WardrobeLabel(static_cast<std::uint32_t>(k)) : original;
            int pos = n++;
            single.Button(label, [k, pos] {
                Remove("One item", [k](std::uint64_t x, const ItemInfo&, Kind) { return x == k; },
                       {kRootRemove, static_cast<int>(std::size(kAreas)) + 2, pos > 0 ? pos - 1 : 0});
            });
            char hint[96];
            std::snprintf(hint, sizeof(hint), "Item 0x%016llX, category %08X", static_cast<unsigned long long>(k), inf.category);
            single.Hint(hint);
        }
    }
    if (!n) single.Button("(no clothes worn)", [] {}).Dim();
    // Outfits: the character's section; for anyone else their model's, then the outfits of the story character of
    // their gender (items made for that body).
    std::string section = OutfitSection(ped, c);
    int outfitRows = 0;
    auto it = g_outfits.find(section);
    if (it != g_outfits.end())
        for (const Outfit& o : it->second) {
            Outfit copy = o;
            int at = outfitRows++;
            outfits.Button(o.name, [copy, at] { PutOn(copy, {kRootOutfits, at}); });
        }
    if (!outfitRows) {
        outfits.Button(ped.first ? "(none in outfits.ini yet: Save current look adds one)" : "(nobody to dress)", [] {}).Dim();
        ++outfitRows;
    }
    if (ped.first && c < 0) {
        int like = IsMale(ped) ? 1 : 0;
        auto lit = g_outfits.find(kCharName[like]);
        if (lit != g_outfits.end() && !lit->second.empty()) {
            Page& lp = m->AddPage(std::string(kCharTitle[like]) + "'S OUTFITS");
            outfits.Submenu(std::string(kCharTitle[like]) + "'s outfits", lp)
                .Hint("Made for the story character's body: they may not fit this person");
            g_nextPages.push_back(&lp);
            int sub = outfitRows, idx = 0;
            for (const Outfit& o : lit->second) {
                Outfit copy = o;
                int at = idx++;
                lp.Button(o.name, [copy, sub, at] { PutOn(copy, {kRootOutfits, sub, at}); });
            }
        }
    }
    if (const auto& stock = StockOutfitNames(); !stock.empty()) {
        Page& names = m->AddPage("GAME OUTFIT NAMES");
        outfits.Submenu("Game outfit names", names).Hint("Original names from the game catalogue");
        for (const auto& [name, hash] : stock) names.Button(name, [] {}).Hint("Outfit " + hash);
        g_nextPages.push_back(&names);
    }
    // Browse: the catalogue items that fit the character, by slot; slots with more than 40 in pages of 40. Anyone
    // else: the items made for the story character of their gender.
    if (!LoadCatalogue()) {
        browse.Button("(the item database was not found)", [] {}).Dim();
    } else {
        std::map<std::uint32_t, std::vector<const CatItem*>> byCat;
        int fit = c >= 0 ? c : ped.first ? (IsMale(ped) ? 1 : 0) : -1;
        for (const CatItem& ci : g_catalogue)
            if (fit < 0 || ci.fits[fit]) byCat[ci.category].push_back(&ci);
        // the names file's order first, then the rest by size
        std::vector<std::uint32_t> order;
        for (std::uint32_t cat : g_catOrder)
            if (byCat.count(cat)) order.push_back(cat);
        std::vector<std::pair<std::size_t, std::uint32_t>> rest;
        for (const auto& kv : byCat)
            if (std::find(order.begin(), order.end(), kv.first) == order.end()) rest.push_back({kv.second.size(), kv.first});
        std::sort(rest.rbegin(), rest.rend());
        for (const auto& r : rest) order.push_back(r.second);
        int catIdx = 0;
        for (std::uint32_t cat : order) {
            const auto& list = byCat[cat];
            std::string name = CategoryName(cat);
            char label[80];
            std::snprintf(label, sizeof(label), "%s  (%zu)", name.c_str(), list.size());
            Page& cp0 = m->AddPage(name);
            browse.Submenu(label, cp0);
            int ci0 = catIdx++;
            const std::size_t kPer = 40;
            auto addItems = [&](Page& page, std::size_t from, std::size_t to, std::vector<int> base) {
                for (std::size_t i = from; i < to; ++i) {
                    const CatItem* ci = list[i];
                    std::string il = WardrobeLabel(ci->item);
                    std::vector<int> path = base;
                    path.push_back(static_cast<int>(i - from));
                    page.Button(il, [ci, path] { WearItem(*ci, path); });
                    char hint[96];
                    std::snprintf(hint, sizeof(hint), "Put on 0x44E21C90%08X: %s", ci->item, name.c_str());
                    page.Hint(hint);
                }
            };
            if (list.size() <= kPer) {
                addItems(cp0, 0, list.size(), {kRootBrowse, ci0});
                g_nextPages.push_back(&cp0);
            } else {
                for (std::size_t from = 0, chunk = 0; from < list.size(); from += kPer, ++chunk) {
                    std::size_t to = std::min(list.size(), from + kPer);
                    char cl[32];
                    std::snprintf(cl, sizeof(cl), "%zu-%zu", from + 1, to);
                    Page& cp = m->AddPage(name + " " + cl);
                    cp0.Submenu(cl, cp);
                    addItems(cp, from, to, {kRootBrowse, ci0, static_cast<int>(chunk)});
                    g_nextPages.push_back(&cp);
                }
            }
        }
    }
    // Animations (root item 7): who and how, then the library by category and group (pages of 40).
    {
        if (!g_animLibTried) LoadAnimLib();
        // the character the list is for: the player's (or the chosen story character's)
        int ac = g_animOn == 2 ? 0 : g_animOn == 3 ? 1 : g_animOn == 4 ? CharOf(Selected()) : CharOf(PlayerPed());
        auto fits = [ac](const AnimEntry& e) {
            switch (e.who) {
                case 'm': return ac != 0;
                case 'f': return ac != 1;
                case 'j': return ac == 1 || ac < 0;
                case 'l': return ac == 0 || ac < 0;
                default: return true;
            }
        };
        // entry buttons for list[from, to) on page
        auto addEntryButtons = [&](Page& page, const std::vector<const AnimEntry*>& list, std::size_t from, std::size_t to) {
            for (std::size_t i = from; i < to; ++i) {
                const AnimEntry* e = list[i];
                // (generation, index): the library may be reloaded before the menu is rebuilt
                int gen = g_animLibGen, idx = static_cast<int>(e - g_animLib.data());
                page.Button(e->label, [gen, idx] {
                    if (gen == g_animLibGen && idx < static_cast<int>(g_animLib.size())) PlayEntry(g_animLib[static_cast<std::size_t>(idx)]);
                    else Status("The animation list changed: pick it again");
                });
                char hint[200];
                std::snprintf(hint, sizeof(hint), "%s%.1f s, %s.  %s / %s", e->who == 'p' ? "Two people. " : "", e->secs,
                              e->loop ? "loops" : "plays once", e->dict.c_str(), e->clip.c_str());
                page.Hint(hint);
            }
        };
        // a list on page gp, in pages of 40 when longer
        auto addList = [&](Page& gp, const std::string& title, const std::vector<const AnimEntry*>& list) {
            const std::size_t kPer = 40;
            if (list.size() <= kPer) {
                addEntryButtons(gp, list, 0, list.size());
                g_nextPages.push_back(&gp);
                return;
            }
            for (std::size_t from = 0; from < list.size(); from += kPer) {
                std::size_t to = std::min(list.size(), from + kPer);
                char pl[32];
                std::snprintf(pl, sizeof(pl), "%zu-%zu", from + 1, to);
                Page& pp = m->AddPage(title + " " + pl);
                gp.Submenu(pl, pp);
                addEntryButtons(pp, list, from, to);
                g_animPages.push_back(&pp);
                g_nextPages.push_back(&pp);
            }
        };
        // search: numpad / (or this item) types words; the results page lists what has all of them
        anims.Button(g_query.empty() ? "Search..." : "Search again...", [] { StartSearch(); })
            .Hint("Numpad / anywhere: type words (a mission like bil fun, a person, an action like dance), Enter");
        if (!g_query.empty()) {
            std::vector<std::string> words;
            {
                std::string q = SearchText(g_query);
                for (std::size_t i = 0; i < q.size();) {
                    std::size_t j = q.find(' ', i);
                    if (j == std::string::npos) j = q.size();
                    if (j > i) words.push_back(q.substr(i, j - i));
                    i = j + 1;
                }
            }
            // the matches are kept until the query, the character or the library changes (rebuilds are frequent)
            static std::string cachedQuery;
            static int cachedAc = -9, cachedGen = -1;
            static std::vector<std::size_t> cachedHits;
            if (cachedQuery != g_query || cachedAc != ac || cachedGen != g_animLibGen) {
                cachedQuery = g_query;
                cachedAc = ac;
                cachedGen = g_animLibGen;
                cachedHits.clear();
                for (std::size_t i = 0; i < g_animLib.size() && cachedHits.size() < 600; ++i) {
                    const AnimEntry& e = g_animLib[i];
                    if (!fits(e)) continue;
                    bool all = true;
                    for (const std::string& w : words)
                        if (e.search.find(w) == std::string::npos) { all = false; break; }
                    if (all) cachedHits.push_back(i);
                }
            }
            std::vector<const AnimEntry*> hits;
            for (std::size_t i : cachedHits) hits.push_back(&g_animLib[i]);
            char rl[120];
            std::snprintf(rl, sizeof(rl), "Results for \"%s\"  (%zu%s)", g_query.c_str(), hits.size(), hits.size() >= 600 ? "+" : "");
            Page& rp = m->AddPage("Search: " + g_query);
            g_animPages.push_back(&rp);
            anims.Submenu(rl, rp).Hint("The first 600 matches; 3 plays them one after another");
            if (hits.empty()) rp.Button("(nothing matches: try fewer or shorter words)", [] {}).Dim();
            else {
                addEntryButtons(rp, hits, 0, hits.size());  // one scrolling list, so 3 runs straight through
                g_nextPages.push_back(&rp);
            }
            anims.Button("Clear search", [] { g_query.clear(); AskRebuild({kRootAnims, 0}); });
        }
        std::vector<std::string> on{"Me", "Me + partner", "Lucia", "Jason", "Selected"};
        std::vector<std::string> modes{"As listed", "Loop", "Once (hold the end)"};
        anims.Choice("Play on", &g_animOn, on, [] { AskRebuild(MenuPath()); })
            .Hint("Partner: the selected ped, else the other story character when out, else the nearest person")
            .Choice("Mode", &g_animMode, modes)
            .Hint("As listed: loops and one-shots as the game made them")
            .Button("Stop", [] { StopAnimsMenu(); })
            .Hint("Stops what this menu started (both people of a pair)")
            .Button("Bring partner here", [] { BringPartnerMenu(); })
            .Hint("The selected ped, else the other story character if out, else the nearest person, in front of you")
            .Choice("Pair placement", &g_pairPlace, std::vector<std::string>{"Auto", "Face to face", "Side by side", "Same spot"})
            .Hint("Auto: kisses and hugs face to face, selfies side by side, mission scenes on one spot")
            .Float("Pair distance", &g_pairDist, 0.0f, 1.5f, 0.05f, 2)
            .Hint("Metres between the two (0 = same spot; 0.5 suits a kiss)")
            .Float("Transition (seconds)", &g_animBlend, 0.0f, 2.0f, 0.05f, 2)
            .Hint("How long the blend into and out of an animation takes (0 = snap)")
            .Toggle("Move to break free", &g_moveBreaks)
            .Hint("Moving (stick or movement keys) ends an animation playing on you, as the game's own do");
        if (g_animLib.empty()) anims.Button("(the animation library is not installed: run setup.cmd again)", [] {}).Dim();
        std::vector<std::string> cats;
        std::map<std::string, std::vector<std::string>> groupsOf;
        std::map<std::pair<std::string, std::string>, std::vector<const AnimEntry*>> entries;
        for (const AnimEntry& e : g_animLib) {
            if (!fits(e) || e.hidden) continue;  // search-only entries are not browsed
            if (std::find(cats.begin(), cats.end(), e.cat) == cats.end()) cats.push_back(e.cat);
            auto& gl = groupsOf[e.cat];
            if (std::find(gl.begin(), gl.end(), e.group) == gl.end()) gl.push_back(e.group);
            entries[{e.cat, e.group}].push_back(&e);
        }
        int catIdx = 0;
        for (const std::string& cat : cats) {
            std::size_t total = 0;
            for (const std::string& g : groupsOf[cat]) total += entries[{cat, g}].size();
            char cl[96];
            std::snprintf(cl, sizeof(cl), "%s  (%zu)", cat.c_str(), total);
            Page& cp = m->AddPage(cat);
            anims.Submenu(cl, cp);
            g_animPages.push_back(&cp);
            int ci = catIdx++;
            int gi = 0;
            for (const std::string& g : groupsOf[cat]) {
                const auto& list = entries[{cat, g}];
                char gl[96];
                std::snprintf(gl, sizeof(gl), "%s  (%zu)", g.c_str(), list.size());
                Page& gp = m->AddPage(g);
                cp.Submenu(gl, gp);
                g_animPages.push_back(&gp);
                (void)ci;
                ++gi;
                addList(gp, g, list);
            }
        }
    }
    m->SetOpen(g_menu ? g_menu->IsOpen() : false);
    g_menu = std::move(m);
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&rbFreq);
        double ms = 1000.0 * static_cast<double>(now.QuadPart - rbStart.QuadPart) / static_cast<double>(rbFreq.QuadPart);
        if (ms > 15.0) Log("menu rebuilt in %.0f ms (%zu animations in the library)", ms, g_animLib.size());
    }
    // Put the cursor back (only while open: a closed menu ignores keys).
    if (g_menu->IsOpen())
        for (std::size_t level = 0; level < path.size(); ++level) {
            for (int i = 0; i < path[level]; ++i) g_menu->Handle(Action::Down);
            if (level + 1 < path.size()) g_menu->Handle(Action::Select);
        }
}

Items g_keptLook;  // keeplook / restorelook
PedKey g_keptPed{0, 0};
