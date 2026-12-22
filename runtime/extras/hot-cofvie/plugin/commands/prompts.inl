// Commands (cmd.txt and the scripts' bridge): the prompt lines and the game's prompts (core_nprompt.inl, core_pad.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// tipkey: moved from RunCommand (core_commands.inl) as it was
void Cmd_tipkey([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // tipkey: the button (and its key) of the scripts' prompt lines: keys.ini's tip_key (core_pad.inl TipKeyLine);
    // then (Order 39) the phone launcher's key: "launcherkey: <F1..F12|Insert|Home|End>" (keys.ini launcher)
    Log("%s", TipKeyLine().c_str());
    Log("launcherkey: %s", g_launcherKeyName.c_str());
}
HC_COMMAND("tipkey", "tipkey: the button (and its key) of the scripts' prompt lines: keys.ini's tip_key (core_pad.inl TipKeyLine);", Cmd_tipkey)

// scenerows: moved from RunCommand (core_commands.inl) as it was
void Cmd_scenerows([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // (Order 42) scenerows on|off: the scripts draw the scene's button rows in the game's look (on: for 15 s, asked
    // again every 5 s) or cannot (off: the HUD's own rows). A quiet ask: it changes only who draws the rows.
    const bool on = Lower(arg) == "on";
    g_sceneRowsAt = on ? (GetTickCount() | 1u) : 0;
    if (!on) g_sceneRowsSent.clear();
    Log("scenerows: %s", on ? "on (the scripts draw them)" : "off (the HUD's own rows)");
}
HC_COMMAND("scenerows", "(Order 42) scenerows on|off: the scripts draw the scene's button rows in the game's look (on: for 15 s, asked", Cmd_scenerows)

// statusui: moved from RunCommand (core_commands.inl) as it was
void Cmd_statusui([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // (Order 41) statusui on|off: the scripts show the status in the game's hint box (on: for 15 s, asked again
    // every 5 s) or cannot (off: our own line again). A quiet ask: it changes only who draws the status.
    const bool on = Lower(arg) == "on";
    g_statusUiAt = on ? (GetTickCount() | 1u) : 0;
    Log("statusui: %s", on ? "on (the game's hint box)" : "off (the mod's own status line)");
}
HC_COMMAND("statusui", "(Order 41) statusui on|off: the scripts show the status in the game's hint box (on: for 15 s, asked again", Cmd_statusui)

// tipoffer: moved from RunCommand (core_commands.inl) as it was
void Cmd_tipoffer([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // tipoffer <row text> | off: the club's script, while the tip is offered: the menu root's top row
    const std::string text = arg == "off" ? std::string() : arg;
    if (text != g_tipOffer) {
        g_tipOffer = text;
        if (g_menu && g_menu->IsOpen()) AskRebuild(MenuPath());   // the owner stays on the page he is on
    }
    Log("tipoffer: %s", g_tipOffer.empty() ? "off" : g_tipOffer.c_str());
}
HC_COMMAND("tipoffer", "tipoffer <row text> | off: the club's script, while the tip is offered: the menu root's top row", Cmd_tipoffer)

// nline: moved from RunCommand (core_commands.inl) as it was
void Cmd_nline([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    NLineCommand(arg);               // nline <button> <words> | off: the scripts' prompt line as a game prompt (a quiet ask)
}
HC_COMMAND("nline", "nline <button> <words> | off: the scripts' prompt line as a game prompt (a quiet ask)", Cmd_nline)

// nprompt: moved from RunCommand (core_commands.inl) as it was
void Cmd_nprompt([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    NPromptCommand(arg);             // nprompt add <action> <words> | clear | state (core_nprompt.inl: the game's own prompts)
}
HC_COMMAND("nprompt", "nprompt add <action> <words> | clear | state (core_nprompt.inl: the game's own prompts)", Cmd_nprompt)

// say: (1.3.2) a script's line to the player as the mod's own status line (top right, or the scripts' hint box when
// statusui is on), also in the log: the street's refusals ("You need $50"), never a box of the game's notifications
void Cmd_say([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    if (!arg.empty()) Status("%s", arg.substr(0, 200).c_str());
}
HC_COMMAND("say", "say <text>: a script's line as the mod's own status line (top right), and in the log", Cmd_say)
