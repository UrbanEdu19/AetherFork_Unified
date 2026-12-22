// Core selftest: the speech contexts' hashes (core_hotcoffee.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestVoice() {
    int fails = 0;
    {   // (Order 29) the speech contexts' two hash forms: VISF's moan_intimate is the name's whole joaat; VISE's greet is
        // the unfinished one-at-a-time hash of the line name generic_greet
        if (NameHash("moan_intimate") != 0x07FBCDF1u || NameHash("kiss") != 0x7C110FCAu || UnfinishedJoaat("generic_greet") != 0x9C023ECAu) {
            std::printf("FAIL speech hashes: %08X %08X %08X\n", NameHash("moan_intimate"), NameHash("kiss"), UnfinishedJoaat("generic_greet"));
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("voice", SelftestVoice)
