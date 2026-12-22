// Commands (cmd.txt and the scripts' bridge): the finish effect (core_finishfx.inl). Each one registered with HC_COMMAND
// (core_engine.inl): a new command of this module goes here, nothing else to edit; `help` lists them all.

// finishfx: the state; play: the finish's effect now (the scene's pair, or the player alone), as at a finish; off: all stopped
void Cmd_finishfx([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    FinishFxCommand(arg);
}
HC_COMMAND("finishfx", "finishfx [play | off]", Cmd_finishfx)
