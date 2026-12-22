// Core selftest: the saved options (core_engine.inl HC_OPTION, core_frame.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestOptions() {
    int fails = 0;
    {   // (org/registries) every saved name of hotcoffee_options.ini before the registry (2026-12-15) is still saved, under
        // the same name and kind (int or bool), none registered twice; the file is written in name order. A new option
        // needs no line here: the list only says none of these was lost or renamed.
        const std::pair<const char*, bool> kept[] = {
            {"aim", false}, {"aimangle", true}, {"aimdepth", true}, {"aimgirth", true}, {"aimlength", true}, {"auto", false},
            {"blur", false}, {"bodytag", false}, {"bonus", false}, {"camera", true}, {"cinema", false}, {"coffeeprompt", false},
            {"consent", false}, {"cuddle", false}, {"flip", false}, {"gameprompts", false}, {"hookers", false}, {"lights", false},
            {"onfocus", false}, {"oralfaces", false},{"voice", false}, {"voicevol", true}, {"where", true}};
        std::string wrong;
        for (const auto& [name, isInt] : kept) {
            const auto it = HcOptions().find(name);
            if (it == HcOptions().end() || (it->second.i != nullptr) != isInt) wrong += std::string(" ") + name;
        }
        std::string twice;
        for (const std::string& n : HcOptionTwice()) twice += " " + n;
        const std::string text = HcOptionsText();
        const bool sorted = text.find("\naim=") < text.find("\nbodytag=") && text.find("\nbodytag=") < text.find("\nwhere=");
        if (!wrong.empty() || !twice.empty() || !sorted) {
            std::printf("FAIL options: lost or of another kind [%s], registered twice [%s], in name order %d\n", wrong.c_str(),
                        twice.c_str(), sorted);
            ++fails;
        }
    }
    {   // (1.3.4, the lead's X2) `option changed`: an option set away from its default is listed with it, and not once put back
        const auto it = HcOptions().find("hookers");
        bool ok = it != HcOptions().end() && it->second.b && it->second.def == 1;
        if (ok) {
            const bool was = *it->second.b;
            *it->second.b = false;
            const std::string off = HcOptionsChanged();
            *it->second.b = true;
            const std::string on = HcOptionsChanged();
            *it->second.b = was;
            ok = off.find("hookers=0 (default 1)") != std::string::npos && on.find("hookers=") == std::string::npos;
        }
        if (!ok) {
            std::printf("FAIL options changed: hookers off not listed with its default, or listed at its default\n");
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("options", SelftestOptions)
