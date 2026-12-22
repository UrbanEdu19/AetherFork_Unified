// Commands (cmd.txt and the scripts' bridge): the club and its looks (core_club.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// hide | show: moved from RunCommand (core_commands.inl) as it was
void Cmd_hide([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    HideCommand(c, arg);     // hide <lo> <hi> | show <lo> <hi> | show all (core_club.inl)
}
HC_COMMAND("hide", "hide <lo> <hi> | show <lo> <hi> | show all (core_club.inl)", Cmd_hide)
HC_COMMAND("show", "", Cmd_hide)

// looklike: moved from RunCommand (core_commands.inl) as it was
void Cmd_looklike([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    LookLikeCommand(arg);    // looklike <to lo hi> <from lo hi> (core_club.inl)
}
HC_COMMAND("looklike", "looklike <to lo hi> <from lo hi> (core_club.inl)", Cmd_looklike)

// lookitems: moved from RunCommand (core_commands.inl) as it was
void Cmd_lookitems([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    LookItemsCommand(arg);   // lookitems <lo> <hi>: what she wears now, counted and hashed (core_club.inl)
}
HC_COMMAND("lookitems", "lookitems <lo> <hi>: what she wears now, counted and hashed (core_club.inl)", Cmd_lookitems)

// lookcheck: moved from RunCommand (core_commands.inl) as it was
void Cmd_lookcheck([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    LookCheckCommand(arg);   // lookcheck player|<lo> <hi>: the reads of a worn look side by side (core_club.inl, research)
}
HC_COMMAND("lookcheck", "lookcheck player|<lo> <hi>: the reads of a worn look side by side (core_club.inl, research)", Cmd_lookcheck)

// dancerlook: moved from RunCommand (core_commands.inl) as it was
void Cmd_dancerlook([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    DancerLookCommand(arg);  // dancerlook <lo> <hi> top|bottom|both (core_club.inl)
}
HC_COMMAND("dancerlook", "dancerlook <lo> <hi> top|bottom|both (core_club.inl)", Cmd_dancerlook)
