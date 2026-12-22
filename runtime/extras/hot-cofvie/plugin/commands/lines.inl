// Commands (cmd.txt and the scripts' bridge): the lines people say and the game's voice at social moments
// (core_lines.inl). Each one registered with HC_COMMAND (core_engine.inl): a new command of this module goes here,
// nothing else to edit; `help` lists them all.

constexpr std::size_t kLinesPageBytes = 3000;   // a page's text (the bridge answers 4 KB at most)

// The keys of page n (pages cut by size, in key order) -> the page count
std::size_t LinesPage(std::size_t n, std::vector<std::string>* keys) {
    std::size_t page = 0, bytes = 0;
    for (const auto& [key, vars] : g_lines.v) {
        std::size_t size = key.size() + 12;
        for (const std::string& v : vars) size += v.size() + 3;
        if (bytes > 0 && bytes + size > kLinesPageBytes) ++page, bytes = 0;
        bytes += size;
        if (page == n && keys) keys->push_back(key);
    }
    return g_lines.v.empty() ? 0 : page + 1;
}

// lines: how many; reload; page <n> (the scripts); say <key> [kind] (a caption now); partner <made|paid|clear> [name]
void Cmd_lines([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    std::istringstream is(arg);
    std::string sub;
    is >> sub;
    sub = Lower(sub);
    if (sub.empty()) {
        Log("lines: %zu keys from %s", g_lines.v.size(), kLinesFile);
    } else if (sub == "reload") {
        LinesLoad();
    } else if (sub == "page") {
        std::string w;
        is >> w;
        char* end = nullptr;
        const long n = w.empty() ? -1 : std::strtol(w.c_str(), &end, 10);
        if (n < 0 || !end || *end != '\0') { Log("lines: refused: lines page <n>"); return; }
        std::vector<std::string> keys;
        const std::size_t pages = LinesPage(static_cast<std::size_t>(n), &keys);
        Log("lines: page %ld of %zu", n, pages);
        for (const std::string& k : keys) {
            std::string all;
            for (const std::string& v : g_lines.v[k]) all += (all.empty() ? "" : " | ") + v;
            Log("lines: %s = %s", k.c_str(), all.c_str());
        }
    } else if (sub == "say") {
        std::string key, kind;
        is >> key >> kind;
        std::string used;
        const std::string text = LineText(key, kind, {{"name", "Lucia"}, {"call", "babe"}, {"price", "$60"}, {"n", "2"}}, &used);
        if (text.empty()) return;
        StatusQuiet(text);
        Log("dialogue: %s -> \"%s\" voice=none", used.c_str(), text.c_str());
    } else if (sub == "partner") {
        std::string kind;
        is >> kind;
        kind = Lower(kind);
        std::string name;
        std::getline(is, name);
        name = lines::Trim(name);
        if (kind == "clear") {
            g_hcLinesAsk = {};
            Log("lines: partner cleared");
        } else if (kind == "made" || kind == "paid") {
            g_hcLinesAsk = {kind, name, GetTickCount()};
            Log("lines: the next scene's partner speaks as %s%s%s", kind.c_str(), name.empty() ? "" : ", ", name.c_str());
        } else {
            Log("lines: refused: lines partner <made|paid|clear> [name]");
        }
    } else {
        Log("lines: refused: lines [reload | page <n> | say <key> [kind] | partner <made|paid|clear> [name]]");
    }
}
HC_COMMAND("lines", "lines [reload | page <n> | say <key> [kind] | partner <made|paid|clear> [name]]", Cmd_lines)

// voiceline <context> <lo> <hi> [why] | <context> partner|me [why]: the game's own line (greet_friendly, thanks, bye,
// cheer ...) when that person's voice has it (core_lines.inl VoiceLine); silent otherwise
void Cmd_voiceline([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    std::istringstream is(arg);
    std::string ctx, a, b;
    is >> ctx >> a;
    const bool name = !ctx.empty() && ctx.size() <= 48 &&
                      std::all_of(ctx.begin(), ctx.end(), [](char ch) { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_'; });
    if (!name || a.empty()) { Log("voiceline: refused: voiceline <context> <lo> <hi> | partner | me [why]"); return; }
    PedKey p{};
    if (Lower(a) == "me") p = PlayerPed();
    else if (Lower(a) == "partner") p = g_hc.on ? g_hc.partner : PedKey{};
    else {
        is >> b;
        p = {std::strtoull(a.c_str(), nullptr, 16), std::strtoull(b.c_str(), nullptr, 16)};
    }
    std::string why;
    std::getline(is, why);
    why = lines::Trim(why);
    if (!VoiceLine(p, ctx.c_str(), why.empty() ? "asked" : why.c_str()) && !g_hcVoiceLines) Log("voiceline: off (Partner voice lines)");
}
HC_COMMAND("voiceline", "voiceline <context> <lo> <hi> | partner | me [why]", Cmd_voiceline)
