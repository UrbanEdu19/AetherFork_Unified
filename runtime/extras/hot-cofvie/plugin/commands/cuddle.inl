// Commands (cmd.txt and the scripts' bridge): the cuddle (core_cuddle.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// cuddle: moved from RunCommand (core_commands.inl) as it was
void Cmd_cuddle([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // cuddle [clip]: a cuddle on the nearest bed (the Dev page's Cuddle now), in <clip>_jason / <clip>_lucia of
    // the game's bed interactions (core_cuddle.inl); while cuddling it changes the clip; cuddle stop: up
    std::string a = Trim(arg);
    if (a == "stop") {
        CuddleEnd("up (command)");
    } else if (a.rfind("force", 0) == 0) {   // cuddle force 0|1: the Dev page's Force cuddle
        g_hcCuddle = a.find('1') != std::string::npos;
        Log("cuddle: force %s", g_hcCuddle ? "on" : "off");
    } else {
        if (!a.empty()) g_cuddleClip = a;
        Log("cuddle: %s", CuddleStart() ? g_cuddleClip.c_str() : "did not start");
    }
}
HC_COMMAND("cuddle", "cuddle [clip]: a cuddle on the nearest bed (the Dev page's Cuddle now), in <clip>_jason / <clip>_lucia of", Cmd_cuddle)
