// Commands (cmd.txt and the scripts' bridge): the bonus after a finish (core_bonus.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// hcbonus: moved from RunCommand (core_commands.inl) as it was
void Cmd_hcbonus([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    BonusCommand(arg);  // hcbonus [minutes] | focus <amount> [ability] | off
}
HC_COMMAND("hcbonus", "hcbonus [minutes] | focus <amount> [ability] | off", Cmd_hcbonus)
