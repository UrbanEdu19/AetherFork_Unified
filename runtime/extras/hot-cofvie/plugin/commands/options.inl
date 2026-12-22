// Commands (cmd.txt and the scripts' bridge): the saved options (core_frame.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// option: moved from RunCommand (core_commands.inl) as it was
void Cmd_option([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    OptionCommand(arg);  // option <key> [value]: a saved option (hotcoffee_options.ini's names) read or set
}
HC_COMMAND("option", "option <key> [value]: a saved option (hotcoffee_options.ini's names) read or set", Cmd_option)
