// Core selftest: what other mods rely on (docs/COMPAT.md, core_loglines.inl). One function per module; a new test for it goes at the END of the
// function (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
//
// The patterns below are copied as they are from the Hot-CofVIe ViceNet Bridge (trevaun23, MIT,
// https://github.com/trevaun23/Hot-CofVIe-ViceNet-Bridge), Hot-CofVIeNet/hotcofvie_bridge.py (_RE_STARTED ... and the
// timestamp strip in parse_log_line), as read 2026-12-16. It reads every line with re.search after stripping the log's
// "[hh:mm:ss.mmm] " (re.match for the two look patterns, which start with ^). A test that fails here means a change
// would break that bridge: tell the lead before it goes in.
namespace compat_test {
const char* const kStrip = R"(^\[\d{2}:\d{2}:\d{2}\.\d{3}\]\s*)";   // the bridge's \d\d written \d{2} (the same; the repo check)
const char* const kReStarted = R"(hotcoffee: (.+?) started \((\d+) beats a loop, ([\d.]+) s\))";
const char* const kRePartner = R"(hotcoffee: partner (.+?), model ([0-9A-Fa-f]{8}))";
const char* const kReSwapped = R"(hotcoffee: swapped to (.+?) \(pleasure ([\d.]+), intensity (\d+)\))";
const char* const kReNoSwap = R"(hotcoffee: next position: (.+))";
const char* const kReEnded = R"(hotcoffee: ended \((.+?)\): pleasure ([\d.]+), hits (\d+), misses (\d+), best combo (\d+))";
const char* const kReSelect = R"(select: ([0-9A-Fa-f]{16}) ([0-9A-Fa-f]{16}), model)";
const char* const kReLook = R"(^look of (.+?): (\d+) items \((\d+) persistent\))";
const char* const kReLookItem = R"(^0x([0-9A-Fa-f]{16})\s+(body|clothing|unnamed|underwear)\s+(.*?)\s*category ([0-9A-Fa-f]{8})(\s+\(persistent\))?$)";
const char* const kReCuddleOn = R"(cuddle: on (.+?) \((.+?)\)$)";
const char* const kReCuddleAfter = R"(cuddle: after the scene \((.+?)\)$)";
const char* const kReCuddleEnd = R"(cuddle: ended \((.+?)\)$)";

// A line as the log file has it (the host's "[hh:mm:ss.mmm] " first), as the bridge strips it
template <typename... A>
std::string Line(const char* fmt, A... a) {
    char b[512];
    std::snprintf(b, sizeof b, fmt, a...);
    return std::regex_replace(std::string("[03:12:45.123] ") + b, std::regex(kStrip), "", std::regex_constants::format_first_only);
}
// The groups of the bridge's pattern in a line (empty: no match)
std::vector<std::string> Groups(const std::string& line, const char* re) {
    std::smatch m;
    std::vector<std::string> out;
    if (!std::regex_search(line, m, std::regex(re))) return out;
    for (std::size_t i = 0; i < m.size(); ++i) out.push_back(m[i].matched ? m[i].str() : std::string());
    return out;
}
std::string Unpad(std::string s) {
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    return s;
}
}  // namespace compat_test

static int SelftestCompat() {
    int fails = 0;
    using namespace compat_test;
    {   // the commands it sends are all there (docs/COMPAT.md)
        std::string missing;
        for (const char* n : {"select", "hcwhere", "hotcoffee", "hcstop", "key", "hcauto", "hcpleasure", "cuddle", "who", "list", "remove",
                              "removeitem", "putback", "wearitem", "outfit", "catalogue", "animunpatch", "animpatch"})
            if (!HcCommands().count(n)) missing += std::string(" ") + n;
        if (!missing.empty() || kCmdPollMs != 250) {
            std::printf("FAIL compat: commands missing:%s; cmd.txt polled every %lu ms (250 wanted)\n", missing.c_str(),
                        static_cast<unsigned long>(kCmdPollMs));
            ++fails;
        }
    }
    {   // each line it reads, from its constant, matched by its own pattern with the values it takes
        std::string bad;
        auto want = [&bad](const char* what, bool ok) {
            if (!ok) bad += std::string(" ") + what;
        };
        auto g = Groups(Line(kLogSceneStarted, "Standing, hand", static_cast<std::size_t>(6), 4.5f, "own", 30.0f, 30.0f, ""), kReStarted);
        want("started", g.size() == 4 && g[1] == "Standing, hand" && g[2] == "6" && g[3] == "4.50");
        g = Groups(Line(kLogScenePartner, "Lucia, 2 m, calm", 0x3F959856u, "as the game has it"), kRePartner);
        want("partner", g.size() == 3 && g[1].substr(0, g[1].find(',')) == "Lucia" && g[2] == "3F959856");
        // (1.3.3, J) a start that gets ready over a few ticks: its lines are no start to the bridge; its start line comes after
        for (const char* l : {"hotcoffee: Doggy1 getting ready (14 dictionaries, the undress)", "hotcoffee: Doggy1 ready in 820 ms",
                              "hotcoffee: Doggy1 not started: not ready in 12 s (2 dictionaries still loading)"})
            want("getting ready", Groups(Line("%s", l), kReStarted).empty() && Groups(Line("%s", l), kReEnded).empty());
        // (1.3.3, the release check) a selected stranger with the feeling the core adds: the bridge's who is the first
        // comma part ("a woman"), the model the stranger's
        g = Groups(Line(kLogScenePartner, "a woman, 0 m, likes you", 0x6DDD663Eu, "off (the scene's)"), kRePartner);
        want("partner (a stranger)", g.size() == 3 && g[1].substr(0, g[1].find(',')) == "a woman" && g[2] == "6DDD663E");
        g = Groups(Line(kLogSwapped, "Doggy1", 64.0f, 3), kReSwapped);
        want("swapped", g.size() == 4 && g[1] == "Doggy1" && g[2] == "64" && g[3] == "3");
        g = Groups(Line(kLogNoSwap, "none fits here after Doggy1"), kReNoSwap);
        want("next position", g.size() == 2 && g[1] == "none fits here after Doggy1");
        // a change that waits its turn (the swap queue) is no refusal and no swap
        const std::string waits = Line(kLogSwapWaits, 2);
        want("waits", Groups(waits, kReNoSwap).empty() && Groups(waits, kReSwapped).empty());
        g = Groups(Line(kLogEnded, "finished", 92.0f, 40, 3, 12, "; you 100, Lucia 92"), kReEnded);   // the split meters' tail
        want("ended", g.size() == 6 && g[1] == "finished" && g[2] == "92" && g[3] == "40" && g[4] == "3" && g[5] == "12");
        g = Groups(Line(kLogEnded, "the mood is gone", 12.0f, 4, 9, 1, ""), kReEnded);
        want("ended (stopped)", g.size() == 6 && g[1] == "the mood is gone");
        g = Groups(Line(kLogSelect, 0x00000000000000A1ull, 0x0002000000000001ull, 0x3F959856u), kReSelect);
        want("select", g.size() == 3 && g[1] == "00000000000000A1" && g[2] == "0002000000000001");
        g = Groups(Line(kLogLook, "Lucia", static_cast<std::size_t>(12), static_cast<std::size_t>(8)), kReLook);
        want("look", g.size() == 4 && g[1] == "Lucia" && g[2] == "12" && g[3] == "8");
        g = Groups(Line(kLogLookItem, 0xC109B0FCFA934AE2ull, "clothing", "torso", 0xABCDEF01u, "  (persistent)"), kReLookItem);
        want("look item", g.size() == 6 && g[1] == "C109B0FCFA934AE2" && g[2] == "clothing" && Unpad(g[3]) == "torso" && g[4] == "ABCDEF01" && !g[5].empty());
        g = Groups(Line(kLogLookItem, 0x00000000000000A1ull, "underwear", "", 0x00000001u, ""), kReLookItem);
        want("look item (underwear)", g.size() == 6 && g[2] == "underwear" && Unpad(g[3]).empty() && g[5].empty());
        g = Groups(Line(kLogCuddleOn, "the bed", "cuddle_a"), kReCuddleOn);
        want("cuddle on", g.size() == 3 && g[1] == "the bed" && g[2] == "cuddle_a");
        g = Groups(Line(kLogCuddleAfter, "cuddle_a"), kReCuddleAfter);
        want("cuddle after", g.size() == 2 && g[1] == "cuddle_a");
        g = Groups(Line(kLogCuddleEnded, "you moved"), kReCuddleEnd);
        want("cuddle ended", g.size() == 2 && g[1] == "you moved");
        want("cmd who", Line(kLogCmd, "who player").rfind("cmd: who ", 0) == 0);
        want("character", Line(kStatusCharacter, "Lucia") == "Character: Lucia");
        if (!bad.empty()) {
            std::printf("FAIL compat: lines the bridge no longer reads:%s\n", bad.c_str());
            ++fails;
        }
    }
    {   // hotcoffee.ini: its [sections] in order are the `hotcoffee <index>` numbers; a pack's scenes come after them
        auto write = [](const char* name, const char* text) {
            std::FILE* f = std::fopen((g_dir + name).c_str(), "wb");
            if (!f) return;
            std::fwrite(text, 1, std::strlen(text), f);
            std::fclose(f);
        };
        write("hc_compat_main.ini", "[Zeta]\nfloor = on\n[Alpha]\nfloor = on\n[Mid]\nfloor = off\n");
        write("hc_compat_pack.ini", "[Packed]\nfloor = on\n");
        const std::vector<HcScene> kept = g_hcScenes;
        g_hcScenes.clear();
        ReadSceneFile("hc_compat_main.ini");
        ReadSceneFile("hc_compat_pack.ini", "", 0);
        DeleteFileA((g_dir + "hc_compat_main.ini").c_str());
        DeleteFileA((g_dir + "hc_compat_pack.ini").c_str());
        const bool order = g_hcScenes.size() == 4 && g_hcScenes[0].name == "Zeta" && g_hcScenes[1].name == "Alpha" && g_hcScenes[2].name == "Mid" &&
                           g_hcScenes[3].name == "Packed" && g_hcScenes[0].pack < 0 && g_hcScenes[3].pack == 0;
        const std::size_t n = g_hcScenes.size();
        g_hcScenes = kept;
        if (!order) {
            std::printf("FAIL compat: hotcoffee.ini's order is not the index (%zu scenes read)\n", n);
            ++fails;
        }
    }
    {   // (1.3.3, the release check) the behaviour, not only the text: `hcauto 1` + `hcpleasure 95` finishes within two
        // beats, with split meters (his and hers both set: Together) and with one meter, early in the scene (3 s: before
        // the 10 s no-finish gate). The scene's tick on a fake clock: 60 frames a second, a beat every 0.7 s; at each beat
        // Auto play's word (HcAutoWantsFinish) is the press, finished as HcFinish finishes (split: the meters' press)
        const HcGame saved = g_hc;
        const bool autoWas = g_hcAuto, askedWas = g_hcFinishAsked;
        std::string bad;
        for (int split = 0; split < 2; ++split) {
            g_hc = HcGame{};
            g_hc.on = true, g_hc.split = split == 1, g_hc.pleasure = 20.0f;
            meters::Setup(g_hc.ms, 2, kRecvBoth, 0, "Lucia");
            g_hc.ms.t = 3.0f;
            g_hcAuto = true, g_hcFinishAsked = false;
            RunCommand("hcpleasure 95");
            int beats = 0;
            bool finished = false;
            const float dt = 1.0f / 60.0f;
            for (int frame = 1; frame <= 60 * 5 && !finished; ++frame) {
                g_hc.ms.t += dt;
                if (g_hc.split) meters::Drift(g_hc.ms, dt), HcMetersSync();
                else HcPleasureSet(std::max(0.0f, g_hc.pleasure - kHcDrift * dt));
                const bool press = HcAutoWantsFinish();
                if (frame % 42 != 0) continue;   // a beat
                ++beats;
                if (!press) continue;
                if (g_hc.split) {
                    std::vector<meters::Event> events;
                    finished = meters::FinishPress(g_hc.ms, true, events) == meters::Press::Finished && g_hc.ms.ended && g_hc.ms.won &&
                               g_hc.ms.p[0].finishes == 1 && g_hc.ms.p[1].finishes == 1 && g_hc.ms.p[0].together;
                } else {
                    finished = g_hc.pleasure >= 90.0f;
                }
            }
            if (!finished || beats > 2) bad += std::string(split ? " split" : " one meter") + " (finished " + (finished ? "yes" : "no") + " after " + std::to_string(beats) + " beat(s))";
        }
        g_hc = saved;
        g_hcAuto = autoWas, g_hcFinishAsked = askedWas;
        if (!bad.empty()) {
            std::printf("FAIL compat: hcauto 1 + hcpleasure 95 does not finish on the next beat:%s\n", bad.c_str());
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("compat", SelftestCompat)
