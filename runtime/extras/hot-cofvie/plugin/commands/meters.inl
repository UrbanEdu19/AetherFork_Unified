// Commands (cmd.txt and the scripts' bridge): the split pleasure meters (1.3.3, core_meters.inl; DESIGN-film-group-meters
// 1.7). Registered with HC_COMMAND (core_engine.inl). Every line starts "meters:".
//   meters                       every meter now (or, with no scene, the options)
//   meters set <you|1|2|name> <n> one meter to n (the scene is then "forced": said in its result)
//   meters classic 0|1           1: one meter (today's game) from the next scene; 0: split (the saved option `meters`)
//   meters early pause|end       finishing too early: a pause or the end (the saved option `tooearly`)
//   meters trace 0|1             every stroke's gain in the log
void Cmd_meters([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    std::istringstream is(Lower(Trim(arg)));
    std::string w, a, b;
    is >> w >> a >> b;
    if (w == "classic") {
        if (!a.empty()) g_hcSplit = a == "0";
        Log("meters: %s (from the next scene)", g_hcSplit ? "split" : "one meter (classic)");
        return;
    }
    if (w == "early") {
        if (a == "pause" || a == "end") g_hcTooEarly = a == "end" ? 1 : 0;
        Log("meters: finishing too early: %s", g_hcTooEarly ? "the scene ends" : "a pause");
        return;
    }
    if (w == "trace") {
        if (!a.empty()) g_hcMetersTrace = a != "0";
        Log("meters: trace %s", g_hcMetersTrace ? "on" : "off");
        return;
    }
    if (!g_hc.on || !g_hc.split) {
        Log("meters: %s; options: %s, too early %s, partner peaks %s, the pad's A forces %s", !g_hc.on ? "no scene plays" : "one meter in this scene",
            g_hcSplit ? "split" : "one meter", g_hcTooEarly ? "ends the scene" : "a pause", g_hcPeaks ? "on" : "off", g_hcPadForce ? "on" : "off");
        return;
    }
    meters::Scene& ms = g_hc.ms;
    if (w == "set") {
        int who = a == "you" ? 0 : std::isdigit(static_cast<unsigned char>(a.empty() ? 'x' : a[0])) ? std::atoi(a.c_str()) : -1;
        for (int i = 1; i < ms.n && who < 0; ++i)
            if (Lower(ms.p[i].name) == a) who = i;
        if (who < 0 || who >= ms.n || b.empty()) { Log("meters: meters set <you|1|2|name> <0-100>"); return; }
        ms.p[who].meter = std::clamp(static_cast<float>(std::atof(b.c_str())), 0.0f, 100.0f);
        g_hc.forced = true;
        HcMetersSync();
        Log("meters: %s set to %.0f (the scene is forced now: said in its result)", ms.p[who].name.c_str(), ms.p[who].meter);
        return;
    }
    const int mch = CharOf(PlayerPed()), lead = meters::Lead(ms);
    std::string out;
    char head[96];
    std::snprintf(head, sizeof head, "meters: %.1f s | you (%s) %.1f%s%s", ms.t, mch >= 0 ? kCharTitle[mch] : "the player", ms.p[0].meter,
                  ms.pause ? " pause" : "", ms.p[0].finishes ? (" fin " + std::to_string(ms.p[0].finishes)).c_str() : "");
    out = head;
    for (int i = 1; i < ms.n; ++i) {
        char b2[128];
        std::snprintf(b2, sizeof b2, " | %s %.1f fin %d ready %d%s", ms.p[i].name.c_str(), ms.p[i].meter, ms.p[i].finishes,
                      ms.p[i].canFinish && ms.p[i].meter >= meters::g_cfg.ready ? 1 : 0, ms.p[i].receives ? "" : " gives");
        out += b2;
    }
    char tail[128];
    std::snprintf(tail, sizeof tail, " | lead %s | intensity %d | auto %d | split", lead >= 0 ? ms.p[lead].name.c_str() : "none", g_hc.level + 1,
                  g_hcAuto ? 1 : 0);
    Log("%s%s", out.c_str(), tail);
}
HC_COMMAND("meters", "meters [set <you|1|2|name> <n> | classic 0|1 | early pause|end | trace 0|1]: the split pleasure meters", Cmd_meters)
