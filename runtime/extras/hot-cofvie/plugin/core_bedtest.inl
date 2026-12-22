// Part of hotcofvie_core.cpp. (1.3.4, N) THE BED TEST, dev builds only (HOTCOFVIE_DEV): whether a scene with a made
// person may use the furniture as one with the story partner does (the design's E20: the gate for the film job and for
// threesomes). Today a person plays where the player stands, never on furniture: a person raised onto it took the game
// down twice on 2026-12-12. `madefurniture 1` (core_hotcoffee.inl g_hcMadeFurniture; since Q the option "Furniture with
// anyone", every build) lifts that, said in the log at every use; `bedtest <n>` runs n rounds with the selected person: a lying scene on the nearest bed,
// 12 s of play, the stop, 25 s of rest (over the 20 s rule), one line a round. A state machine in the tick: no waits.
#ifdef HOTCOFVIE_DEV

namespace bedtest {

constexpr DWORD kPlayMs = 12000, kRestMs = 25000, kStartMs = 20000, kSampleMs = 2000;
enum Stage { kIdle, kStarting, kPlaying, kResting };
struct State {
    Stage stage = kIdle;
    int total = 0, round = 0;
    DWORD at = 0;
    PedKey her{0, 0};
    std::string scene;
    int task = -1;   // her clip's task state 2 s into the scene (1: our clip plays)
    bool sampled = false;
    // what the test changed, put back at its end
    int whereWas = 4;
    bool cinemaWas = true, switchWas = false;
    int placed = 0, here = 0, notStarted = 0, early = 0;
};
State g_s;

void Restore() {
    g_hcWhere = g_s.whereWas, g_hcCinema = g_s.cinemaWas, g_hcMadeFurniture = g_s.switchWas;
}

void End(const char* why) {
    if (g_s.stage == kIdle) return;
    if (g_s.stage == kPlaying && HcActive()) HcStop("the bed test ended");
    Restore();
    Log("bedtest: %s after %d of %d round(s): placed on furniture %d, played here %d, not started %d, ended early %d "
        "(Where, Cinematic and madefurniture as they were)", why, g_s.round, g_s.total, g_s.placed, g_s.here, g_s.notStarted, g_s.early);
    g_s.stage = kIdle;
}

// The next round: the selected person (not a story character, an adult), a lying scene, the nearest bed
void Next(DWORD now) {
    if (g_s.round >= g_s.total) { End("done"); return; }
    const PedKey her = Selected();
    if (!her.first || CharOf(her) >= 0 || !AdultPed(her)) { End("stopped: select the made person first (not a story character)"); return; }
    const int idx = FocusScene();
    if (idx < 0) { End("stopped: no lying scene in hotcoffee.ini"); return; }
    ++g_s.round;
    g_s.her = her, g_s.scene = g_hcScenes[static_cast<std::size_t>(idx)].name, g_s.task = -1, g_s.sampled = false;
    g_hcWhere = 1, g_hcCinema = false, g_hcMadeFurniture = true;   // the nearest bed, no Cinematic, the switch on
    g_hcPlacedWhat.clear();
    Log("bedtest %d of %d: %s with %s on the nearest bed (madefurniture on for the test)", g_s.round, g_s.total, g_s.scene.c_str(),
        Describe(her).c_str());
    g_s.stage = kStarting, g_s.at = now;
    HcStart(idx);
}

void Round(DWORD now, const char* how) {
    const bool onFurniture = !g_hcPlacedWhat.empty() && g_hcPlacedWhat != "here";
    if (onFurniture) ++g_s.placed;
    else ++g_s.here;
    Log("bedtest %d of %d: placed %s; her task state at 2 s %d (1: our clip plays); %s", g_s.round, g_s.total,
        onFurniture ? ("on " + g_hcPlacedWhat).c_str() : g_hcPlacedWhat.empty() ? "nowhere (no placement line)" : "here (not on furniture)",
        g_s.task, how);
    g_s.stage = kResting, g_s.at = now;
}

// Every frame (core_frame.inl)
void Tick() {
    if (g_s.stage == kIdle) return;
    const DWORD now = GetTickCount();
    switch (g_s.stage) {
    case kStarting:
        if (HcActive()) {
            g_s.stage = kPlaying, g_s.at = now;
        } else if ((!HcPreparing() && now - g_s.at > 1500) || now - g_s.at > kStartMs) {   // refused, or never ready
            ++g_s.notStarted;
            Log("bedtest %d of %d: not started (%s)", g_s.round, g_s.total, g_status.c_str());
            g_s.stage = kResting, g_s.at = now;
        }
        break;
    case kPlaying:
        if (!HcActive()) {
            ++g_s.early;
            char how[200];
            std::snprintf(how, sizeof how, "the scene ended by itself after %.1f s (%s)", (now - g_s.at) / 1000.0f, g_status.c_str());
            Round(now, how);
        } else if (!g_s.sampled && now - g_s.at >= kSampleMs) {
            g_s.sampled = true;
            g_s.task = AnimStatus(g_hc.partner);
        } else if (now - g_s.at >= kPlayMs) {
            HcStop("the bed test's round");
            Round(now, "played 12 s, stopped");
        }
        break;
    case kResting:
        if (now - g_s.at >= kRestMs) Next(now);
        break;
    default:
        break;
    }
}

void Command(const std::string& arg) {
    const std::string a = Lower(Trim(arg));
    if (a == "off" || a == "stop") {
        if (g_s.stage == kIdle) Log("bedtest: not running");
        else End("stopped");
        return;
    }
    const int n = a.empty() ? 10 : std::atoi(a.c_str());
    if (n < 1 || n > 50) { Log("bedtest <1-50> | off: n rounds with the selected made person on the nearest bed"); return; }
    if (g_s.stage != kIdle) { Log("bedtest: already running (%d of %d): `bedtest off` first", g_s.round, g_s.total); return; }
    if (HcActive() || HcPreparing()) { Log("bedtest: not now (a scene plays)"); return; }
    g_s = State{};
    g_s.total = n, g_s.whereWas = g_hcWhere, g_s.cinemaWas = g_hcCinema, g_s.switchWas = g_hcMadeFurniture;
    g_s.stage = kResting, g_s.at = GetTickCount() - kRestMs;   // the first round at once
    Log("bedtest: %d round(s): a lying scene on the nearest bed with the selected person, 12 s, stop, 25 s rest; `bedtest off` ends it", n);
}

}  // namespace bedtest

void Cmd_bedtest(std::string, std::string arg, std::string) { bedtest::Command(arg); }
HC_COMMAND("bedtest", "bedtest <n> | off: (dev) n rounds of a scene with the selected made person on the nearest bed (the bed test)", Cmd_bedtest)

#endif  // HOTCOFVIE_DEV

// madefurniture [0|1]: (1.3.4, Q, every build) the option "Furniture with anyone" (saved `furnitureanyone`)
void Cmd_madefurniture(std::string, std::string arg, std::string) {
    const std::string a = Trim(arg);
    if (!a.empty()) g_hcMadeFurniture = a != "0";
    Log("madefurniture: Furniture with anyone %s (a scene with a person who is not a story character %s)", g_hcMadeFurniture ? "ON" : "off",
        g_hcMadeFurniture ? "uses the bed, sofa or bench as the story partner does" : "plays where the player stands");
}
HC_COMMAND("madefurniture", "madefurniture [0|1]: the option Furniture with anyone (a scene with a made person may use the bed, sofa or bench)", Cmd_madefurniture)
