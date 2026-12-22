// Commands (cmd.txt and the scripts' bridge): the phone pages drawn by the game (core_rphone.inl, 1.3.4). The scripts use
// native / open / model / exit / closed / suspend / resume / where / call with their option on; status reads only.
void Cmd_rphone([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    rphone::Command(arg);
}
HC_COMMAND("rphone", "rphone status|native on|off|open|exit|closed|where|call ringing|idle|suspend|resume|model ..: our pages as a phone app screen the game draws (the scripts' option `script phone native on`)", Cmd_rphone)
