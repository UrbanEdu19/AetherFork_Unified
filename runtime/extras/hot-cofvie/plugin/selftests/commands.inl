// Core selftest: the command table (core_engine.inl HC_COMMAND, core_commands.inl RunCommand). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestCommands() {
    int fails = 0;
    {   // (org/registries) every command of the old if-else chains (RunCommand and DebugCommand, 2026-12-15) is still in the
        // table, none registered twice, and `help` is there. A new command needs no line here: the list only says none
        // of these was lost (dev builds' research commands only in a dev build).
        const char* const kept[] = {
            "adultcheck", "aimdepth", "aimdump", "aimframe", "aimlevel", "aimmeasure", "aimoff", "aimsize",
            "aimway", "anim", "anim2", "animcheck", "animinfo", "animloaded", "animon", "animpatch", "animplay",
            "animstop", "animunpatch", "bodydetails", "bonerel", "bonescan", "bonetrace", "bring", "cam",
            "camfit", "camglass", "camgrab", "camint", "camlos", "camray", "camside", "camsig", "carclip",
            "carenter", "carleave", "carnear", "carpair", "carroof", "carscene", "carseats", "catalogue",
            "cinema", "clock", "controls", "ctldump", "ctlheld", "ctlwatch", "cuddle", "dancerlook",
            "dressagain", "dropitem", "face", "focus", "goto", "hcauto", "hcbonus", "hcclear", "hcconsent",
            "hcdecision", "hcdump", "hcedge", "hcfade", "hcflag", "hcflags", "hcfloat", "hcfocus", "hchd",
            "hchud", "hcik", "hcpleasure", "hcreload", "hcstate", "hcstop", "hcwatch", "hcwhere", "hide",
            "hotcoffee", "interior", "keeplook", "keepnear", "key", "legs", "list", "listslot", "log",
            "lookcheck", "lookitems", "looklike", "menustate", "nearby", "nline", "nprompt", "objscan",
            "onscreen", "option", "outfit", "padkeys", "padlog", "pairbones", "pairinfo", "pairmeasure",
            "pairnocol", "pairturn", "partner", "pedrel", "peekrva", "pos", "pose", "posof", "putback",
            "remove", "removeitem", "restorelook", "ride", "save", "say", "scenerows", "script", "seat", "select",
            "shot", "show", "speech", "statusui", "tipkey", "tipoffer", "voice", "voiceaudition", "voicecheck",
            "wait", "wearitem", "where", "who",
#ifdef HOTCOFVIE_DEV
            "animtracks", "lookfind", "ncall", "ncall!", "peek", "poke", "trackrename", "trackunrename",
            "wornlist",
#endif
            "help"};
        std::string missing;
        for (const char* n : kept)
            if (!HcCommands().count(n)) missing += std::string(" ") + n;
        std::string twice;
        for (const std::string& n : HcCommandTwice()) twice += " " + n;
        if (!missing.empty() || !twice.empty()) {
            std::printf("FAIL commands: missing [%s], registered twice [%s]\n", missing.c_str(), twice.c_str());
            ++fails;
        }
    }
    {   // (2026-12-16, the lead) a bare `who` reads the clothing tools' person; only a person's word sets it
        const bool ok = WhoOf("") == -1 && WhoOf("player") == 0 && WhoOf("lucia") == 1 && WhoOf("jason") == 2 &&
                        WhoOf("selected") == 3 && WhoOf("bob") == -1;
        if (!ok) {
            std::printf("FAIL who: a bare who or an unknown word sets the person\n");
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("commands", SelftestCommands)
