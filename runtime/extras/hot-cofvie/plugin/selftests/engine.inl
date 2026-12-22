// Core selftest: the game's locks around a guarded call (core_engine.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int g_stLocks = 0, g_stUnlocks = 0;
static void StLock(void*) { ++g_stLocks; }
static void StUnlock(void*) { ++g_stUnlocks; }
static int StWorkOk(void*) { return 1; }
static int StWorkFault(void*) {
    volatile int* nowhere = nullptr;
    *nowhere = 1;   // an access violation, as a game function that faults
    return 1;
}
static int SelftestEngine() {
    int fails = 0;
    {   // (review 2026-12-15) LockedGuarded: the lock let go after the work, also when the work faults (core_body_details.inl's
        // content tag switch and core_nprompt.inl's prompt text run under the game's locks)
        const int ok = LockedGuarded(StLock, StUnlock, nullptr, StWorkOk, nullptr);
        const int bad = LockedGuarded(StLock, StUnlock, nullptr, StWorkFault, nullptr);
        if (ok != 1 || bad != -1 || g_stLocks != 2 || g_stUnlocks != 2) {
            std::printf("FAIL locked call: work %d, faulting work %d, locks %d, unlocks %d\n", ok, bad, g_stLocks, g_stUnlocks);
            ++fails;
        }
    }
    {   // (1.3.3) the adult check's archetype part: the refused list by key (whatever the archetype says), the flag, a
        // child's rig, no archetype; an adult archetype passes
        ArchetypeRead adult;
        adult.ok = true, adult.rig = 0xB0ECE884u, adult.flags = 0x02, adult.key = 0x862A1F6FA33996DFull;
        ArchetypeRead listed = adult;
        listed.key = 0x1E0657D18FECFD68ull;   // cs_kats_kid: on the list, though this stand-in archetype reads adult
        ArchetypeRead flagged = adult;
        flagged.flags = 0x03, flagged.key = 0xC109B0FCFA934AE2ull;   // cs_kat
        ArchetypeRead childRig = adult;
        childRig.rig = 0x4B814698u, childRig.flags = 0x00;
        ArchetypeRead missing;
        missing.key = 0x6F31987FFD4073CAull;   // cs_rafa: no archetype in this build, and on the list
        int listedAll = 0;
        for (std::uint64_t k : kRefusedModels) {
            ArchetypeRead r = adult;
            r.key = k;
            listedAll += std::strcmp(ArchetypeRefusal(r), "the refused list (a child's model name)") == 0 ? 1 : 0;
        }
        const bool ok = *ArchetypeRefusal(adult) == 0 && std::strcmp(ArchetypeRefusal(listed), "the refused list (a child's model name)") == 0 &&
                        std::strcmp(ArchetypeRefusal(flagged), "the flag") == 0 && std::strcmp(ArchetypeRefusal(childRig), "a child's rig") == 0 &&
                        std::strcmp(ArchetypeRefusal(missing), "the refused list (a child's model name)") == 0 &&
                        listedAll == static_cast<int>(std::size(kRefusedModels)) && std::size(kRefusedModels) == 9;
        if (!ok) {
            std::printf("FAIL adult check, archetype part: adult [%s], listed [%s], flagged [%s], child's rig [%s], missing [%s], %d listed\n",
                        ArchetypeRefusal(adult), ArchetypeRefusal(listed), ArchetypeRefusal(flagged), ArchetypeRefusal(childRig),
                        ArchetypeRefusal(missing), listedAll);
            ++fails;
        }
    }
    {   // (1.3.3) the adult check's 10 s memory: by handle AND model; the same handle with another model inside the window
        // is checked anew (and refused when that model is refused); a handle gone or no longer a human ped: refused
        std::map<PedKey, AdultSeen> seen;
        const PedKey p{0x1111, 0x2222};
        std::uint64_t model = 0xB0ECE884B0ECE884ull;
        bool exists = true;
        int checks = 0;
        auto read = [&](const PedKey&, std::uint64_t& m) {
            m = model;
            return exists;
        };
        auto check = [&](const PedKey&) {
            ++checks;
            return model != 0x0C35475BA077197Dull;   // a stand-in: cs_tomas_kid's key refused
        };
        const bool first = AdultCached(seen, p, 1000, read, check);
        const bool again = AdultCached(seen, p, 5000, read, check);   // within 10 s, the same model: kept
        const int afterTwo = checks;
        model = 0x0C35475BA077197Dull;                                // the handle now another (refused) model
        const bool other = AdultCached(seen, p, 6000, read, check);
        model = 0xB0ECE884B0ECE884ull;
        const bool back = AdultCached(seen, p, 7000, read, check);    // the first model again: checked anew
        exists = false;
        const bool gone = AdultCached(seen, p, 7500, read, check);
        exists = true;
        const bool late = AdultCached(seen, p, 30000, read, check);   // after 10 s: checked anew
        if (!first || !again || afterTwo != 1 || other || !back || gone || !late || checks != 4) {
            std::printf("FAIL adult check memory: first %d, kept %d (%d checks), other model %d, back %d, gone %d, late %d, %d checks\n",
                        first, again, afterTwo, other, back, gone, late, checks);
            ++fails;
        }
    }
    {   // (1.3.3) `perf`: off, a slot counts nothing; on, each slot its calls and time, ended early by End(); reset clears
        const bool was = perf::g_on;
        perf::Reset();
        perf::g_on = false;
        { HC_PERF("selftest slot"); }
        const bool off = perf::g_slots.empty();
        perf::g_on = true;
        { HC_PERF("selftest slot"); }
        {
            perf::Scope s("selftest slot");
            s.End();   // ended here: the scope's end adds nothing more
        }
        const bool on = perf::g_slots.count("selftest slot") && perf::g_slots["selftest slot"].calls == 2;
        perf::Reset();
        const bool reset = perf::g_slots.empty() && perf::g_frames == 0;
        // (1.3.3) the frame time: two ticks give one interval; off forgets the last tick; reset clears it and the states
        perf::g_on = true;
        perf::Reset();
        perf::Frame();
        perf::Frame();
        const bool frame = perf::g_frame.calls == 1 && perf::g_frame.ms >= 0.0;
        perf::g_states |= 4;
        perf::g_poseCalls = 70;
        perf::Reset();
        perf::g_on = false;
        perf::Frame();
        const bool cleared = perf::g_frame.calls == 0 && perf::g_states == 0 && perf::g_poseCalls == 0 && perf::g_frameAt == 0;
        perf::g_on = was;
        if (!off || !on || !reset || !frame || !cleared) {
            std::printf("FAIL perf: off %d, on %d, reset %d, frame time %d, cleared %d\n", off, on, reset, frame, cleared);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("engine", SelftestEngine)
