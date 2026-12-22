// Core selftest: held people across a core reload (core_debug.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestHeld() {
    int fails = 0;
    {
        // a core reload with held people (core_debug.inl HeldShutdown, HeldRestore): one in a scene and one just out of
        // one go to the next core with the time they may be let go; the third is let go. A fake host's store; the
        // game's natives absent (Call answers false).
        if (HeldKeptUntil(false, 0, 1000) != 0 || HeldKeptUntil(true, 0, 1000) != 1000 + kJustOutMs ||
            HeldKeptUntil(false, 7000, 1000) != 8000 || HeldKeptUntil(true, 5000, 1000) != 1000 + kJustOutMs) {
            std::printf("FAIL held: kept until\n");
            ++fails;
        }
        static std::map<std::string, std::vector<std::uint8_t>> store;
        static wardrobe_host fakeHost{};
        fakeHost.log = [](const char*) {};
        fakeHost.state_get = [](const char* name, void* data, int size) -> int {
            auto it = store.find(name);
            if (it == store.end()) return 0;
            const int n = static_cast<int>(it->second.size());
            if (data && size > 0) std::memcpy(data, it->second.data(), static_cast<std::size_t>(n < size ? n : size));
            return n;
        };
        fakeHost.state_set = [](const char* name, const void* data, int size) {
            const auto* p = static_cast<const std::uint8_t*>(data);
            store[name] = std::vector<std::uint8_t>(p, p + (size > 0 ? size : 0));
        };
        static hcv_api fakeApi{};
        fakeApi.native_exists = [](std::uint64_t) -> int { return 0; };
        g_host = &fakeHost;
        hcv::api() = &fakeApi;
        const PedKey loose{0x11, 0x12}, inScene{0x21, 0x22}, justOut{0x31, 0x32}, other{0x41, 0x42};
        auto held = [](const PedKey& p, std::uint32_t level) {
            HeldPerson h;
            h.ped = p;
            h.pc[0] = p.first + 0x100, h.pc[1] = p.second + 0x100;
            h.script = 7, h.level = level;
            h.before.known = true, h.before.script = 35, h.before.level = level + 1;
            h.at = GetTickCount() - 30000;
            return h;
        };
        g_heldPeople = {held(loose, 10), held(inScene, 10), held(justOut, 9)};
        g_hc.on = true, g_hc.partner = inScene;
        NoteSceneEnd(justOut, other);
        g_outAt = GetTickCount() - 5000;   // 5 s ago: 15 s to go
        const DWORD shut = GetTickCount();
        HeldShutdown();
        const std::size_t savedBytes = store["held"].size();
        g_hc.on = false, g_hc.partner = {0, 0};   // the next core knows no scene
        g_outAt = 0, g_outPair[0] = g_outPair[1] = {0, 0};
        if (!g_heldPeople.empty() || savedBytes != 2 * sizeof(HeldSaved)) {
            std::printf("FAIL held: shutdown left %zu held, saved %zu bytes\n", g_heldPeople.size(), savedBytes);
            ++fails;
        }
        HeldRestore();
        const int a = HeldIndex(inScene), b = HeldIndex(justOut);
        if (g_heldPeople.size() != 2 || a < 0 || b < 0 || HeldIndex(loose) >= 0 || !store["held"].empty()) {
            std::printf("FAIL held: restore took %zu (scene %d, just out %d, let go %d), store %zu bytes\n", g_heldPeople.size(), a, b,
                HeldIndex(loose), store["held"].size());
            ++fails;
        } else {
            const HeldPerson& hs = g_heldPeople[static_cast<std::size_t>(a)];
            const HeldPerson& hj = g_heldPeople[static_cast<std::size_t>(b)];
            const LONG sceneLeft = static_cast<LONG>(hs.releaseAt - shut), outLeft = static_cast<LONG>(hj.releaseAt - shut);
            if (!hs.kept || !hj.kept || sceneLeft < 19000 || sceneLeft > 21000 || outLeft < 14000 || outLeft > 16000 ||
                hj.level != 9 || hj.script != 7 || hj.pc[0] != 0x131 || !hj.before.known || hj.before.script != 35 || hj.before.level != 10) {
                std::printf("FAIL held: restored wrong (scene %ld ms, just out %ld ms, level %u)\n", sceneLeft, outLeft, hj.level);
                ++fails;
            }
        }
        HeldRestore();   // the store was emptied: nothing twice
        if (g_heldPeople.size() != 2) { std::printf("FAIL held: restored twice\n"); ++fails; }
        g_heldPeople.clear();
        // whom the core hid (core_club.inl, Order 22): the list goes to the host's store on each change; a core that
        // starts after one unloaded without its Shutdown takes it and shows them on its first tick; showing them all
        // empties the list and the store (the natives absent here: each counts as no longer in the world)
        g_hidden = {inScene, justOut};
        HiddenSave();
        const std::size_t hiddenBytes = store["hidden"].size();
        g_hidden.clear();
        HiddenRestore();
        if (hiddenBytes != 4 * sizeof(std::uint64_t) || g_hidden.size() != 2 || g_hidden[1] != justOut || !g_hiddenFromLast) {
            std::printf("FAIL hidden: saved %zu bytes, restored %zu\n", hiddenBytes, g_hidden.size());
            ++fails;
        }
        HideShowAll("the selftest", false);
        if (!g_hidden.empty() || !store["hidden"].empty()) {
            std::printf("FAIL hidden: show all left %zu, store %zu bytes\n", g_hidden.size(), store["hidden"].size());
            ++fails;
        }
        g_hiddenFromLast = false;
        store.clear();
        g_host = nullptr;
        hcv::api() = nullptr;
    }
    return fails;
}
HC_SELFTEST("held", SelftestHeld)
