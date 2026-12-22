// Commands (cmd.txt and the scripts' bridge): three people, take turns (core_three.inl, 1.3.4, O). Each one registered with
// HC_COMMAND (core_engine.inl): a new command of this module goes here, nothing else to edit; `help` lists them all.

void Cmd_three([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) { ThreeCommand(arg); }
HC_COMMAND("three", "three [wait arms|kneel]: three people (the option Three people): who waits, her meter, the waiting clip", Cmd_three)

void Cmd_hcthird([[maybe_unused]] std::string c, std::string arg, [[maybe_unused]] std::string line) { ThreeAskCommand(arg); }
HC_COMMAND("hcthird", "hcthird <lo> <hi> | clear: the third person for the next scene (the adult check and her yes first)", Cmd_hcthird)

void Cmd_hcnextpartner([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { ThreeNextPartner(); }
HC_COMMAND("hcnextpartner", "hcnextpartner: the one waiting takes the partner's part (behind the swap fade; the swap key held does the same)", Cmd_hcnextpartner)
