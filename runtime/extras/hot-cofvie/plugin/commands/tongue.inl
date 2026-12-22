// Commands (cmd.txt and the scripts' bridge): tongue movement (core_tongue.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

void Cmd_tongue([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) {
    std::vector<std::string> tok{"tongue"};
    {
        std::istringstream is(arg);
        for (std::string w; is >> w;) tok.push_back(w);
    }
    const std::string sub = tok.size() > 1 ? Lower(tok[1]) : "";
    using namespace tongue;
    auto numbers = [] {
        const Params c = Capped(g_p);
        char b[200];
        std::snprintf(b, sizeof b, "jaw %.1f deg (cap %.0f), out %.1f cm (cap %.0f), sweep %.1f deg (cap %.0f), curl %.1f deg (cap %.0f), %.1f licks a second for tests (cap %.0f), %.1f licks a beat in scenes (%.1f to %.0f)",
                      c.jaw, kMax.jaw, c.out, kMax.out, c.sweep, kMax.sweep, c.curl, kMax.curl, c.lps, kMax.lps, c.lpb, kLpbMin, kMax.lpb);
        return std::string(b);
    };
    if (sub.empty() || sub == "status") {
        std::string state;
        for (int w = 0; w < 2; ++w) {
            const Face& P = g_face[w];
            if (!P.live.state && !P.want && P.why.empty()) continue;
            char b[220];
            std::snprintf(b, sizeof b, " [%s: %s, ease %.2f, %llu passes written%s%s]", P.name[0] ? P.name : "nobody", P.live.state ? "posed" : "idle", P.ease,
                          static_cast<unsigned long long>(g_writes[w].load()), P.why.empty() ? "" : "; last reason: ", P.why.c_str());
            state += b;
        }
        Log("tongue: option %s, pass %s%s%s, test %s;%s numbers: %s", g_hcTongue ? "on" : "off",
            !pose::HostHas() ? "not hooked (this host has no set_pose_after)" : !g_host->pose_hook_ok ? "not hooked (the host could not hook it)" : "hooked",
            g_fault.load() ? ", FAULTED (off until the game restarts)" : "", g_hooked ? ", ours in" : "", g_testOn ? g_testWho.c_str() : "off",
            state.empty() ? " nobody posed;" : state.c_str(), numbers().c_str());
    } else if (sub == "off") {
        g_testOn = false;
        Log("tongue: test off (eased out over %.1f s)", kEaseSecs);
    } else if (sub == "proof") {
        bool any = false;
        for (int w = 0; w < 2; ++w)
            if (g_face[w].live.state && !g_face[w].proof.empty()) Log("%s", g_face[w].proof.c_str()), any = true;
        if (any) ArmReadBack(), Log("tongue: read-back armed: the verdict follows in about a second");
        else Log("tongue: proof: nobody is posed now (start a scene with a tongue key, or `tongue test jason`)");
    } else if (sub == "set") {
        if (tok.size() < 4) { Log("tongue: set <jaw|out|sweep|curl|lps|lpb> <value>; now: %s", numbers().c_str()); return; }
        char* end = nullptr;
        const float v = std::strtof(tok[3].c_str(), &end);
        const std::string n = Lower(tok[2]);
        float* p = n == "jaw" ? &g_p.jaw : n == "out" ? &g_p.out : n == "sweep" ? &g_p.sweep : n == "curl" ? &g_p.curl : n == "lps" ? &g_p.lps : n == "lpb" ? &g_p.lpb : nullptr;
        if (!p) { Log("tongue: set: no such number \"%s\" (jaw out sweep curl lps lpb)", tok[2].c_str()); return; }
        if (!end || *end || !std::isfinite(v)) { Log("tongue: set: not a number: \"%s\"", tok[3].c_str()); return; }
        *p = v;
        g_p = Capped(g_p);
        Log("tongue: set %s: now %s", n.c_str(), numbers().c_str());
    } else if (sub == "test") {
        std::string why;
        if (!Test(tok, why)) { Log("tongue: test refused: %s", why.c_str()); return; }
        Log("tongue: test on %s for 20 s: %s", g_testWho.c_str(), numbers().c_str());
    } else {
        Log("tongue: tongue | tongue test <jason|lucia|player> [jaw deg] [out cm] [sweep deg] [licks per second] | tongue off | tongue set <jaw|out|sweep|curl|lps|lpb> <value> | tongue proof (jaw: 0 by default: the lips do not follow FB_Jaw; the mouth opens with the scene's face clip)");
    }
}
HC_COMMAND("tongue", "tongue [test <jason|lucia|player> [jaw] [out] [sweep] [lps]] | off | set <name> <value> | proof: the jaw and tongue (core_tongue.inl)", Cmd_tongue)
