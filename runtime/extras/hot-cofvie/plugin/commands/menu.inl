// Commands (cmd.txt and the scripts' bridge): the menu (core_menu.inl, core_frame.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// menustate: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_menustate([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    if (!g_menu) { Log("menustate: no menu"); return true; }
    Log("menustate: open %d, page \"%s\", cursor %d, quick line \"%s\"", g_menu->IsOpen() ? 1 : 0, g_menu->Breadcrumb(" / ").c_str(),
        g_menu->Cursor(), QuickLine().c_str());
    return true;
}
void Cmd_menustate([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_menustate(c, arg); }
HC_COMMAND("menustate", "", Cmd_menustate)
