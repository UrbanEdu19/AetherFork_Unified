// Commands (cmd.txt and the scripts' bridge): the Cinematic flow (core_cinema.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// cinema: moved from RunCommand (core_commands.inl) as it was
void Cmd_cinema([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // cinema [0|1]: the Cinematic option (fades, the scenes' enter / ending / exit clips, camera cuts)
    if (!arg.empty()) g_hcCinema = std::atoi(arg.c_str()) != 0;
    Log("cinema: %s, stage %s", g_hcCinema ? "on" : "off", kCinStageNames[g_cin.stage]);
}
HC_COMMAND("cinema", "cinema [0|1]: the Cinematic option (fades, the scenes' enter / ending / exit clips, camera cuts)", Cmd_cinema)
