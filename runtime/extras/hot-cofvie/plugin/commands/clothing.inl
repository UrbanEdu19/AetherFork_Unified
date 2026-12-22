// Commands (cmd.txt and the scripts' bridge): the clothing tools (core_clothing.inl, core_menu.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// who: the clothing tools' person. Bare `who` (and an unknown word) only reads it (2026-12-16, the lead: a bare `who`
// set it back to the player without a word); `who player` sets the player as before
int WhoOf(const std::string& w) {   // -1: not a person's word (nothing set)
    return w == "player" ? 0 : w == "lucia" ? 1 : w == "jason" ? 2 : w == "selected" ? 3 : -1;
}
void Cmd_who([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::string w = Lower(Trim(arg));
    const int who = WhoOf(w);
    if (who >= 0) g_who = who;
    else if (!w.empty()) Log("who: '%s' is not player, lucia, jason or selected: nothing set", w.c_str());
    Status(kStatusCharacter, TargetTitle().c_str());
}
HC_COMMAND("who", "who [player | lucia | jason | selected]: the clothing tools' person; bare `who` reads it", Cmd_who)

// remove: moved from RunCommand (core_commands.inl) as it was
void Cmd_remove([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::string w = Lower(arg);
    for (std::size_t i = 0; i < std::size(kAreas); ++i)
        if (w == Lower(kAreas[i].name)) {
            const Area* area = &kAreas[i];
            Remove(area->name, [area](std::uint64_t, const ItemInfo& inf, Kind kind) { return kind == Kind::Clothing && InArea(inf, *area); }, {});
            return;
        }
    if (w == "underwear")
        Remove("Underwear", [](std::uint64_t, const ItemInfo& inf, Kind kind) {
            return kind == Kind::Underwear || (kind == Kind::Clothing && std::find(inf.slots.begin(), inf.slots.end(), kSlotUnderwear) != inf.slots.end());
        }, {});
    else if (w == "everything") Remove("Everything", [](std::uint64_t, const ItemInfo&, Kind) { return true; }, {});
    else Log("remove what? %s", arg.c_str());
}
HC_COMMAND("remove", "", Cmd_remove)

// removeitem: moved from RunCommand (core_commands.inl) as it was
void Cmd_removeitem([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::uint64_t k = 0;
    if (ParseKey(arg, k)) Remove("One item", [k](std::uint64_t x, const ItemInfo&, Kind) { return x == k; }, {});
}
HC_COMMAND("removeitem", "", Cmd_removeitem)

// outfit: moved from RunCommand (core_commands.inl) as it was
void Cmd_outfit([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    int ch = -1;
    PedKey ped = Target(ch);
    auto it = g_outfits.find(OutfitSection(ped, ch));
    if (it != g_outfits.end())
        for (std::size_t i = 0; i < it->second.size(); ++i)
            if (Lower(it->second[i].name) == Lower(arg)) { PutOn(it->second[i], {kRootOutfits, static_cast<int>(i)}); return; }
    Log("no outfit \"%s\" for %s", arg.c_str(), TargetTitle().c_str());
}
HC_COMMAND("outfit", "", Cmd_outfit)

// putback: moved from RunCommand (core_commands.inl) as it was
void Cmd_putback([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // putback: the menu's Who; putback player; putback <lo> <hi> (a person, as `nearby` writes them)
    std::istringstream in(arg);
    std::string a, b;
    in >> a >> b;
    if (a.empty()) PutBack();
    else if (a == "player") PutBackPed(PlayerPed(), "the player");
    else if (!b.empty()) PutBackPed(PedKey{std::strtoull(a.c_str(), nullptr, 16), std::strtoull(b.c_str(), nullptr, 16)}, "that person");
    else Log("putback what? %s (player, or <lo> <hi>)", arg.c_str());
}
HC_COMMAND("putback", "putback: the menu's Who; putback player; putback <lo> <hi> (a person, as `nearby` writes them)", Cmd_putback)

// save: moved from RunCommand (core_commands.inl) as it was
void Cmd_save([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    SaveLook();
}
HC_COMMAND("save", "", Cmd_save)

// keeplook: moved from RunCommand (core_commands.inl) as it was
void Cmd_keeplook([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    int ch = -1;
    PedKey ped = Target(ch);
    g_keptLook = LookOf(ped);
    g_keptPed = ped;
    {   // on disk too: a core swap forgets what is kept in memory (2026-12-14: the player was left undressed)
        std::ofstream f(g_dir + "runtime\\keptlook.txt", std::ios::trunc);
        f << std::hex << ped.first << ' ' << ped.second;
        for (std::uint64_t k : g_keptLook) f << ' ' << k;
        f << '\n';
    }
    Log("keeplook: %zu items of %s kept", g_keptLook.size(), TargetTitle().c_str());
}
HC_COMMAND("keeplook", "", Cmd_keeplook)

// dressagain: moved from RunCommand (core_commands.inl) as it was
void Cmd_dressagain([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // dressagain: the target's look put on it again, unchanged (does the game build the same list?)
    int ch = -1;
    PedKey ped = Target(ch);
    Items v = LookOf(ped);
    Log("dressagain: %zu items", v.size());
    Dress(ped, v, "Dress again");
}
HC_COMMAND("dressagain", "dressagain: the target's look put on it again, unchanged (does the game build the same list?)", Cmd_dressagain)

// dropitem: moved from RunCommand (core_commands.inl) as it was
void Cmd_dropitem([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // dropitem <key> [<key>...]: the look kept with keeplook without those items, on the kept ped (any item, body
    // ones too: for finding out what a person's items are when the item database does not know them; several at
    // once to halve a search)
    Items drop;
    for (const std::string& w : Words(arg)) {
        std::uint64_t k = 0;
        if (ParseKey(w, k)) drop.push_back(k);
    }
    if (drop.empty() || !g_keptPed.first) { Log("dropitem <key>..., after keeplook"); return; }
    Items v;
    for (std::uint64_t x : g_keptLook)
        if (!HasItem(drop, x)) v.push_back(x);
    if (v.size() + drop.size() != g_keptLook.size()) Log("dropitem: %zu of the %zu keys are not in the kept look", drop.size() - (g_keptLook.size() - v.size()), drop.size());
    if (v.size() == g_keptLook.size()) return;
    Dress(g_keptPed, v, "Drop item");
}
HC_COMMAND("dropitem", "dropitem <key> [<key>...]: the look kept with keeplook without those items, on the kept ped (any item, body", Cmd_dropitem)

// restorelook: moved from RunCommand (core_commands.inl) as it was
void Cmd_restorelook([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    if (g_keptLook.empty() || !g_keptPed.first) {   // forgotten in a core swap: the copy on disk, if that ped is still there
        std::ifstream f(g_dir + "runtime\\keptlook.txt");
        PedKey ped{0, 0};
        Items v;
        std::uint64_t k = 0;
        if (f >> std::hex >> ped.first >> ped.second)
            while (f >> std::hex >> k) v.push_back(k);
        if (ped.first && !v.empty() && PedAlive(ped) && (ped == PlayerPed() || AdultPed(ped))) g_keptPed = ped, g_keptLook = v;
    }
    if (g_keptLook.empty() || !g_keptPed.first) Log("restorelook: nothing kept");
    else Dress(g_keptPed, g_keptLook, "Restore look");
}
HC_COMMAND("restorelook", "forgotten in a core swap: the copy on disk, if that ped is still there", Cmd_restorelook)

// wearitem: moved from RunCommand (core_commands.inl) as it was
void Cmd_wearitem([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::uint64_t k = 0;
    if (!ParseKey(arg, k) || !LoadCatalogue()) { Log("wearitem: %s?", arg.c_str()); return; }
    for (const CatItem& ci : g_catalogue)
        if (ci.item == static_cast<std::uint32_t>(k)) { WearItem(ci, {}); return; }
    Log("wearitem: %08X is not a clothing item in the catalogue", static_cast<unsigned>(k));
}
HC_COMMAND("wearitem", "", Cmd_wearitem)

// listslot: moved from RunCommand (core_commands.inl) as it was
void Cmd_listslot([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // listslot <slot hex>: the slot's catalogue items that fit the target, one log line each
    int ch = -1;
    Target(ch);
    std::uint32_t slot = static_cast<std::uint32_t>(std::strtoul(arg.c_str(), nullptr, 16));
    if (!LoadCatalogue()) return;
    int n = 0;
    for (const CatItem& ci : g_catalogue)
        if ((ch < 0 || ci.fits[ch]) && std::find(ci.slots.begin(), ci.slots.end(), slot) != ci.slots.end()) {
            Log("  slot %08X item %08X category %08X", slot, ci.item, ci.category);
            ++n;
        }
    Log("listslot %08X: %d item(s) for %s", slot, n, TargetTitle().c_str());
}
HC_COMMAND("listslot", "listslot <slot hex>: the slot's catalogue items that fit the target, one log line each", Cmd_listslot)

// catalogue: moved from RunCommand (core_commands.inl) as it was
void Cmd_catalogue([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    Status(WriteCatalogue() ? "catalogue written: clothing_catalogue.tsv (%zu items)" : "catalogue: the item database was not found",
           g_catalogue.size());
}
HC_COMMAND("catalogue", "", Cmd_catalogue)

// list: moved from RunCommand (core_commands.inl) as it was
void Cmd_list([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    int ch = -1;
    PedKey ped = Target(ch);
    Items look = LookOf(ped);
    Body persistent = BodyOf(ped);
    Log(kLogLook, TargetTitle().c_str(), look.size(), persistent.items.size());
    for (std::uint64_t k : look) {
        Kind kind = KindOf(k, persistent);
        const ItemInfo& inf = Info(k);
        Log(kLogLookItem, static_cast<unsigned long long>(k),
            kind == Kind::Body ? "body" : kind == Kind::Clothing ? "clothing" : kind == Kind::Unnamed ? "unnamed" : "underwear",
            kind == Kind::Clothing ? AreaName(inf).c_str() : "", inf.category, HasItem(persistent.items, k) ? "  (persistent)" : "");
    }
}
HC_COMMAND("list", "", Cmd_list)
