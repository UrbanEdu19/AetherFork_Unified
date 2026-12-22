// Commands (cmd.txt and the scripts' bridge): body details (core_body_details.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// bodydetails: moved from DebugCommand (core_debug.inl) as it was; `bodydetails look ...` first, as RunCommand took it
bool DebugBody_bodydetails([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // bodydetails: the body catalogue's line, and what the Body details page offers the clothing tools' target
    // (`who` picks it): tests and the release check's body item
    if (arg.empty()) body_details::Report();
    else if (arg.rfind("profile ", 0) == 0) body_details::Profile(arg.substr(8));   // a meetup's profile items
    else if (arg.rfind("survey ", 0) == 0) body_details::SurveyStart(arg.substr(7));   // Order 20: what holds on whom
    else if (arg == "forget") body_details::Forget();   // tests: the session's reset models and failed styles forgotten
    else if (arg.rfind("outfits ", 0) == 0) body_details::ModelOutfits(arg.substr(8));   // a model's outfits (read only)
    else body_details::Research(arg);
    return true;
}
void Cmd_bodydetails([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    if (arg.rfind("look", 0) == 0) {
        // bodydetails look pelvis|chest [m] [degrees round, 90 a profile] | off: the mod's camera on the clothing tools' target (core_camera.inl)
        std::istringstream is(arg.substr(4));
        std::string part;
        float dist = 0.8f, side = 0.0f;
        is >> part >> dist >> side;
        int ch = -1;
        const PedKey ped = Target(ch);
        if (part == "off" || !ped.first) {
            g_camLook.on = false;
            Log("bodydetails look: off%s", ped.first ? "" : " (no target)");
        } else {
            g_camLook = {true, ped, part != "chest", std::clamp(dist, 0.3f, 3.0f), std::clamp(side, -180.0f, 180.0f)};
            Log("bodydetails look: %s's %s from %.1f m, %.0f degrees round", TargetTitle().c_str(), part.c_str(), g_camLook.dist, side);
        }
        return;
    }
    DebugBody_bodydetails(c, arg);
}
HC_COMMAND("bodydetails", "bodydetails: the body catalogue's line, and what the Body details page offers the clothing tools' target", Cmd_bodydetails)
