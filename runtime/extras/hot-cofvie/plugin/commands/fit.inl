// Commands (cmd.txt and the scripts' bridge): the fit (core_fitscene.inl, 1.3.4). Each one registered with HC_COMMAND
// (core_engine.inl): a new command of this module goes here, nothing else to edit; `help` lists them all.

// fit: the scene's fit now (idle, finding the bones, sampling, deriving, or the once-a-second line). It starts nothing:
// a scene with fit = and the option "Fit to partner" on (`option fit 1`) starts its own
void Cmd_fit([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    fitscene::StateCommand();
}
HC_COMMAND("fit", "fit: the scene's fit (the option \"Fit to partner\", `option fit 1`, starts it in a scene with fit =)", Cmd_fit)
