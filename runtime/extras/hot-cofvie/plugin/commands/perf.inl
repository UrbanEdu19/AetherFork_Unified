// Commands (cmd.txt and the scripts' bridge): `perf` (1.3.3; the performance review of 2026-12-16: measure first, then
// change). Registered with HC_COMMAND (core_engine.inl).
//   perf on       counting from now: every 10 s one report (then counting afresh), until `perf off`
//   perf off      stops (no report)
//   perf dump     the report now (the counts go on)
//   perf reset    the counts afresh
// The report, in the mod's log: "perf: <frames> frames in <s> s (<fps> a second); log lines <n>"; one line per slot,
// the costliest first: "perf: <slot>: <ms> ms a frame, worst <ms> ms, <calls> calls a frame"; the natives: their count a
// frame and their time, the 15 most called and the 15 costliest by name.
namespace perf {
void Report() {
    const double secs = std::max(0.001, (GetTickCount() - g_windowAt) / 1000.0);
    const double frames = static_cast<double>(std::max<long long>(1, g_frames));
    // (the log lines this report writes are not counted: perf off while it writes)
    const bool was = g_on;
    g_on = false;
    Log("perf: %lld frames in %.1f s (%.0f a second); log lines %lld", g_frames, secs, g_frames / secs, g_logLines);
    // (1.3.3, the lead's J (2)) the frame time and the scene's states in the window; the pose pass's writers
    std::string states;
    const char* const kState[4] = {"idle", "starting", "playing", "finishing"};
    for (int i = 0; i < 4; ++i)
        if (g_states & (1 << i)) states += std::string(states.empty() ? "" : ", ") + kState[i];
    Log("perf: frame time: average %.1f ms (%.0f a second), worst %.1f ms; the scene: %s", g_frame.calls ? g_frame.ms / g_frame.calls : 0.0,
        g_frame.calls && g_frame.ms > 0 ? 1000.0 * g_frame.calls / g_frame.ms : 0.0, g_frame.max, states.empty() ? "?" : states.c_str());
    const long long poses = g_poseCalls.load(), timed = g_poseTimed.load();
    const double each = timed ? g_poseNs.load() / 1e6 / static_cast<double>(timed) : 0.0;
    Log("perf: the pose pass's writers: %.1f skeletons a frame; timed 1 in 64: %.4f ms a skeleton (worst %.3f ms), about %.3f ms a frame",
        poses / frames, each, g_poseMaxNs.load() / 1e6, each * poses / frames);
    std::vector<std::pair<std::string, Acc>> slots(g_slots.begin(), g_slots.end());
    std::sort(slots.begin(), slots.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
    for (const auto& [name, a] : slots)
        Log("perf: %s: %.3f ms a frame, worst %.2f ms, %.1f calls a frame", name.c_str(), a.ms / frames, a.max, a.calls / frames);
    long long calls = 0;
    double ms = 0.0;
    for (const auto& [name, a] : g_natives) calls += a.calls, ms += a.ms;
    Log("perf: natives: %.1f a frame, %.3f ms a frame (%zu names)", calls / frames, ms / frames, g_natives.size());
    std::vector<std::pair<std::string, Acc>> nat(g_natives.begin(), g_natives.end());
    std::sort(nat.begin(), nat.end(), [](const auto& a, const auto& b) { return a.second.calls > b.second.calls; });
    std::string top;
    for (std::size_t i = 0; i < nat.size() && i < 15; ++i) {
        char b[96];
        std::snprintf(b, sizeof b, "%s%s %.1f", i ? ", " : "", nat[i].first.c_str(), nat[i].second.calls / frames);
        top += b;
    }
    Log("perf: natives by count (a frame): %s", top.c_str());
    std::sort(nat.begin(), nat.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
    top.clear();
    for (std::size_t i = 0; i < nat.size() && i < 15; ++i) {
        char b[96];
        std::snprintf(b, sizeof b, "%s%s %.3f ms", i ? ", " : "", nat[i].first.c_str(), nat[i].second.ms / frames);
        top += b;
    }
    Log("perf: natives by time (a frame): %s", top.c_str());
    g_on = was;
}

// Tick() (core_frame.inl): the report every 10 s while on, then counting afresh
void Window() {
    if (g_on && GetTickCount() - g_windowAt >= 10000) {
        Report();
        Reset();
    }
}
}  // namespace perf

void Cmd_perf([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    const std::string a = Lower(Trim(arg));
    if (a == "on") {
        perf::Reset();
        perf::g_on = true;
        Log("perf: on (a report every 10 s, `perf off` stops)");
    } else if (a == "off") {
        perf::g_on = false;
        Log("perf: off");
    } else if (a == "dump") {
        perf::Report();
    } else if (a == "reset") {
        perf::Reset();
        Log("perf: counting afresh");
    } else {
        Log("perf: %s; perf on | off | dump | reset", perf::g_on ? "on" : "off");
    }
}
HC_COMMAND("perf", "perf [on | off | dump | reset]: time each part of the core's tick and count the natives, a report every 10 s", Cmd_perf)
