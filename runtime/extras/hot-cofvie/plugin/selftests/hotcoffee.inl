// Core selftest: option defaults, a partner's body details (core_hotcoffee.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestHotcoffee() {
    int fails = 0;
    if (g_hcBonus || !g_hcCoffeePrompt) { std::printf("FAIL option defaults (bonus off, Hot coffee prompt on)\n"); ++fails; }
    {   // (1.3.1) a partner's body details (core_hotcoffee.inl HcBodyChoice): fail closed behind the adult check, none for
        // a story character or a man, only the families she lacks; and the gate in Profile itself
        const std::string none1 = HcBodyChoice(false, false, false, false, false);   // not adult: nothing, whatever she lacks
        const std::string none2 = HcBodyChoice(true, true, false, false, false);     // a story character: her own
        const std::string man = HcBodyChoice(true, false, true, false, false);       // a man: Jason's penis
        const std::string none3 = HcBodyChoice(true, false, true, true, false);      // a man who has one: nothing
        const std::string manChild = HcBodyChoice(false, false, true, false, false);  // not adult: nothing
        const std::string none4 = HcBodyChoice(true, false, false, true, true);      // she has both
        const std::string all = HcBodyChoice(true, false, false, false, false);
        const std::string vulvaOnly = HcBodyChoice(true, false, false, false, true);
        const std::string nipplesOnly = HcBodyChoice(true, false, false, true, false);
        if (!none1.empty() || !none2.empty() || !none3.empty() || !none4.empty() || man != "7d49e472" || !manChild.empty() ||
            all != "c13281a0 7998a2d4 5ba5864b" ||
            vulvaOnly != "5ba5864b" || nipplesOnly != "c13281a0 7998a2d4") {
            std::printf("FAIL partner body: [%s] [%s] [%s] [%s] all [%s] vulva [%s] nipples [%s]\n", none1.c_str(), none2.c_str(),
                        none3.c_str(), none4.c_str(), all.c_str(), vulvaOnly.c_str(), nipplesOnly.c_str());
            ++fails;
        }
        // the chosen items are base details for a woman (Profile puts on only those, and only for her body)
        for (const char* hex : {"c13281a0", "7998a2d4", "5ba5864b", "7d49e472"}) {
            const auto item = static_cast<std::uint32_t>(std::strtoul(hex, nullptr, 16));
            bool base = false;
            for (const auto& b : body_details::base_details) base = base || b.item == item;
            if (!base) {
                std::printf("FAIL partner body: %s is not a base detail\n", hex);
                ++fails;
            }
        }
    }
    {   // (review 2026-12-15) the Dev toggle "Body parts: the game's content tag" is saved (bodytag) and `option` sets it
        bool saved = false;
        for (const auto& [key, o] : HcOptions()) saved = saved || (key == "bodytag" && o.b == &body_details::tag::g_use);
        const bool was = body_details::tag::g_use;
        OptionCommand("bodytag 0");
        const bool off = !body_details::tag::g_use;
        OptionCommand("bodytag 1");
        const bool on = body_details::tag::g_use;
        body_details::tag::g_use = was;
        if (!saved || !off || !on) {
            std::printf("FAIL options: bodytag saved %d, `option bodytag 0` %d, `option bodytag 1` %d\n", saved, off, on);
            ++fails;
        }
    }
    {   // (1.3.3) a car scene's rows: the same buttons as on foot, and the camera rows of the view it shows (the cabin's free
        // view: the free camera's; a cabin view: none, whatever mode was chosen on foot)
        auto has = [](const std::vector<HcRow>& rows, const char* what) {
            for (const HcRow& r : rows)
                if (r.what == what) return true;
            return false;
        };
        auto buttons = [](const std::vector<HcRow>& rows) {
            std::vector<int> b;
            for (const HcRow& r : rows)
                if (r.btn != Pad::Count) b.push_back(static_cast<int>(r.btn));
            return b;
        };
        bool ok = true;
        for (bool pad : {false, true}) {
            const auto foot = HcSceneRows(pad, false, 0, HcRowsCamMode(false, 1, 0), "X", false);
            const auto cabin = HcSceneRows(pad, false, 0, HcRowsCamMode(true, 1, 4), "X", false);   // free chosen on foot
            const auto free = HcSceneRows(pad, false, 0, HcRowsCamMode(true, 0, 0), "X", false);
            ok = ok && buttons(foot) == buttons(cabin) && buttons(foot) == buttons(free) && !has(cabin, "TURN THE CAMERA") &&
                 has(free, "TURN THE CAMERA") && !has(foot, "TURN THE CAMERA");
        }
        ok = ok && HcRowsCamMode(false, 0, 7) == 7 && HcRowsCamMode(true, 2, 7) == 0 && HcRowsCamMode(true, 0, 7) == 4;
        if (!ok) {
            std::printf("FAIL car rows: not the same buttons as on foot, or the camera rows of another view\n");
            ++fails;
        }
    }
    {   // (1.3.4, the lead's U2) a scene stopped during a dress wait, a new scene 60 s later: no stale line. The stop ends
        // the start getting ready with its undress (nothing of it polled later); a new undress whose time was read just
        // before it began (the start's way, 06:37:09) is not judged 49 days old
        static std::map<std::string, std::vector<std::uint8_t>> store;
        store.clear();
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
        const wardrobe_host* const hostWas = g_host;
        const hcv_api* const apiWas = hcv::api();
        g_host = &fakeHost;
        hcv::api() = &fakeApi;
        const DWORD t0 = 1000000;
        g_hcPrep = HcPrep{};
        g_hcPrep.on = true, g_hcPrep.name = "Test", g_hcPrep.at = t0;
        g_hcPrep.dress[0].state = 1, g_hcPrep.dress[0].req = 0x55, g_hcPrep.dress[0].at = t0, g_hcPrep.dress[0].what = "Hot coffee";
        const bool stopped = HcPrepStop("stopped");   // 2 s in: the test's scene stopped while its undress loads
        const std::string bridge(store["bridge_script"].begin(), store["bridge_script"].end());
        const bool ended = stopped && !HcPreparing() && g_hcPrep.dress[0].state == 0 && g_hcPrep.dress[1].state == 0 &&
                           bridge.find("hotcoffee notstarted stopped while it got ready (stopped)") != std::string::npos;
        const bool again = !HcPrepStop("stopped");   // nothing getting ready: nothing to end
        DressJob b;   // 60 s later: a new scene's undress, the time read 16 ms before it began (one tick of GetTickCount)
        b.state = 1, b.at = t0 + 62000;
        const DressWaitWords early = DressWaitStep(b, t0 + 62000 - 16);
        const DressWaitWords soon = DressWaitStep(b, t0 + 62030);
        const bool noStale = !early.sayWaiting && !early.giveUp && !soon.sayWaiting && !soon.giveUp && !b.saidWaiting && DressWaited(t0, t0 + 16) == 0;
        const DressWaitWords six = DressWaitStep(b, t0 + 62000 + 6000);   // a real wait: said once at 6 s, given up at 12 s
        const DressWaitWords sixAgain = DressWaitStep(b, t0 + 62000 + 6100);
        const DressWaitWords twelve = DressWaitStep(b, t0 + 62000 + 12000);
        const bool real = six.sayWaiting && !six.giveUp && !sixAgain.sayWaiting && !sixAgain.giveUp && twelve.giveUp && !twelve.sayWaiting;
        DressJob wrap;   // across GetTickCount's own wrap (49.7 days): still the time waited
        wrap.state = 1, wrap.at = 0xFFFFF000u;
        const bool wraps = DressWaited(0x00000100u, wrap.at) == 0x1100u && !DressWaitStep(wrap, 0x00000100u).sayWaiting &&   // 4.4 s
                           DressWaitStep(wrap, 0x00000F00u).sayWaiting;                                                          // 7.9 s
        g_hcPrep = HcPrep{};
        store.clear();
        g_host = hostWas;
        hcv::api() = apiWas;
        if (!ended || !again || !noStale || !real || !wraps) {
            std::printf("FAIL hotcoffee dress wait: the stop ended the start %d (once %d), no stale line %d, a real wait said %d, the tick wrap %d\n",
                ended, again, noStale, real, wraps);
            ++fails;
        }
    }
    {   // (1.3.4, Q) Furniture with anyone: off by default, saved as furnitureanyone, and its gate: the option, not in a car,
        // Where not Here, not a standing scene
        const auto it = HcOptions().find("furnitureanyone");
        const bool saved = it != HcOptions().end() && it->second.b == &g_hcMadeFurniture;
        const bool gate = HcPersonOnFurniture(true, false, 1, false) && HcPersonOnFurniture(true, false, 4, false) &&
                          !HcPersonOnFurniture(false, false, 1, false) && !HcPersonOnFurniture(true, true, 1, false) &&
                          !HcPersonOnFurniture(true, false, 0, false) && !HcPersonOnFurniture(true, false, 1, true);
        if (g_hcMadeFurniture || !saved || !gate) {
            std::printf("FAIL hotcoffee furniture with anyone: on by default %d, saved %d, gate %d\n", g_hcMadeFurniture ? 1 : 0, saved ? 1 : 0, gate ? 1 : 0);
            ++fails;
        }
#ifdef HOTCOFVIE_DEV
        if (bedtest::g_s.stage != bedtest::kIdle) { std::printf("FAIL hotcoffee bedtest: running at load\n"); ++fails; }
#endif
    }
    {   // (1.3.4, the lead's U2) a scene stopped during a dress wait, a new scene 60 s later: no stale line. The stop ends
        // the start getting ready with its undress (nothing of it polled later); a new undress whose time was read just
        // before it began (the start's way, 06:37:09) is not judged 49 days old
        static std::map<std::string, std::vector<std::uint8_t>> store;
        store.clear();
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
        const wardrobe_host* const hostWas = g_host;
        const hcv_api* const apiWas = hcv::api();
        g_host = &fakeHost;
        hcv::api() = &fakeApi;
        const DWORD t0 = 1000000;
        g_hcPrep = HcPrep{};
        g_hcPrep.on = true, g_hcPrep.name = "Test", g_hcPrep.at = t0;
        g_hcPrep.dress[0].state = 1, g_hcPrep.dress[0].req = 0x55, g_hcPrep.dress[0].at = t0, g_hcPrep.dress[0].what = "Hot coffee";
        const bool stopped = HcPrepStop("stopped");   // 2 s in: the test's scene stopped while its undress loads
        const std::string bridge(store["bridge_script"].begin(), store["bridge_script"].end());
        const bool ended = stopped && !HcPreparing() && g_hcPrep.dress[0].state == 0 && g_hcPrep.dress[1].state == 0 &&
                           bridge.find("hotcoffee notstarted stopped while it got ready (stopped)") != std::string::npos;
        const bool again = !HcPrepStop("stopped");   // nothing getting ready: nothing to end
        DressJob b;   // 60 s later: a new scene's undress, the time read 16 ms before it began (one tick of GetTickCount)
        b.state = 1, b.at = t0 + 62000;
        const DressWaitWords early = DressWaitStep(b, t0 + 62000 - 16);
        const DressWaitWords soon = DressWaitStep(b, t0 + 62030);
        const bool noStale = !early.sayWaiting && !early.giveUp && !soon.sayWaiting && !soon.giveUp && !b.saidWaiting && DressWaited(t0, t0 + 16) == 0;
        const DressWaitWords six = DressWaitStep(b, t0 + 62000 + 6000);   // a real wait: said once at 6 s, given up at 12 s
        const DressWaitWords sixAgain = DressWaitStep(b, t0 + 62000 + 6100);
        const DressWaitWords twelve = DressWaitStep(b, t0 + 62000 + 12000);
        const bool real = six.sayWaiting && !six.giveUp && !sixAgain.sayWaiting && !sixAgain.giveUp && twelve.giveUp && !twelve.sayWaiting;
        DressJob wrap;   // across GetTickCount's own wrap (49.7 days): still the time waited
        wrap.state = 1, wrap.at = 0xFFFFF000u;
        const bool wraps = DressWaited(0x00000100u, wrap.at) == 0x1100u && !DressWaitStep(wrap, 0x00000100u).sayWaiting &&   // 4.4 s
                           DressWaitStep(wrap, 0x00000F00u).sayWaiting;                                                          // 7.9 s
        g_hcPrep = HcPrep{};
        store.clear();
        g_host = hostWas;
        hcv::api() = apiWas;
        if (!ended || !again || !noStale || !real || !wraps) {
            std::printf("FAIL hotcoffee dress wait: the stop ended the start %d (once %d), no stale line %d, a real wait said %d, the tick wrap %d\n",
                ended, again, noStale, real, wraps);
            ++fails;
        }
    }
    {   // (1.3.4, the lead's X2) nobody selected, the story partner 66 m away: refused (nobody brought); within 15 m, selected, a
        // person (Partner takes those only within 15 m itself) or in a car: as before
        const bool farRefused = HcStoryTooFar(true, false, false, 66.6f);
        const bool nearTaken = !HcStoryTooFar(true, false, false, 14.9f) && !HcStoryTooFar(true, false, false, 15.0f);
        const bool selectedTaken = !HcStoryTooFar(true, true, false, 66.6f);
        const bool personTaken = !HcStoryTooFar(false, false, false, 66.6f);
        const bool carTaken = !HcStoryTooFar(true, false, true, 66.6f);
        const bool unread = !HcStoryTooFar(true, false, false, -1.0f);   // her place not read: Partner never gives her then
        if (!farRefused || !nearTaken || !selectedTaken || !personTaken || !carTaken || !unread || kHcStoryReach != 15.0f) {
            std::printf("FAIL hotcoffee story reach: 66 m refused %d, within 15 m %d, selected %d, a person %d, in a car %d, unread %d\n", farRefused,
                        nearTaken, selectedTaken, personTaken, carTaken, unread);
            ++fails;
        }
    }
    {   // (1.3.4, the lead's Z) the let-go's verdict 2 s on: parted at 0.3 m or more with nobody down; the switch on by default
        const bool verdict = std::string(HcApartVerdict(0.49f, false, false)) == "parted" &&
                             std::string(HcApartVerdict(0.3f, false, false)) == "parted" &&
                             std::string(HcApartVerdict(0.29f, false, false)) == "still inside each other" &&
                             std::string(HcApartVerdict(0.8f, true, false)) == "someone is down" &&
                             std::string(HcApartVerdict(0.8f, false, true)) == "someone is down";
        const bool cmd = HcCommands().count("hcapart") != 0;
        const bool pendingAtLoad = g_hcApartCheck.on;
        // (X3) a scene started within the 2 s: the read is dropped, not made against the next scene's pair
        const bool onWas = g_hc.on;
        g_hcApartCheck = {true, GetTickCount() + 60000, {0x1, 0x2}, {0x3, 0x4}};
        g_hc.on = true;
        HcApartTick();
        const bool dropped = !g_hcApartCheck.on;
        g_hc.on = onWas;
        g_hcApartCheck = {};
        if (!verdict || !g_hcApart || !cmd || pendingAtLoad || !dropped) {
            std::printf("FAIL hotcoffee apart: the verdict %d, on by default %d, the command %d, a check pending at load %d, dropped by a start %d\n",
                        verdict, g_hcApart ? 1 : 0, cmd, pendingAtLoad ? 1 : 0, dropped);
            ++fails;
        }
    }
    {   // (1.3.4, the lead's X3) a stop, a start 0.25 s later: the last scene's dress-back is taken over, each job's look (the one
        // from before the scene) kept, no "6 s" or "12 s" line; and the start does not wait on a dress-back (ready at once)
        static hcv_api fakeApi{};
        fakeApi.native_exists = [](std::uint64_t) -> int { return 0; };
        const hcv_api* const apiWas = hcv::api();
        hcv::api() = &fakeApi;
        const PedKey a{0x51, 0x52}, b{0x61, 0x62}, c{0x71, 0x72};
        DressJob j;
        j.ped = a, j.asked = {0x1111, 0x2222, 0x3333}, j.state = 1, j.req = 0x77, j.at = GetTickCount(), j.what = "Hot coffee";
        DressJob k = j;
        k.ped = b, k.asked = {0x4444};
        g_hcDressBack = {j, k};
        std::string said;
        g_logCapture = &said;
        Items first, second, none;
        const bool tookA = HcDressBackTakeOver(a, first);
        const bool stillB = HcDressingBack();
        const bool tookB = HcDressBackTakeOver(b, second);
        const bool again = HcDressBackTakeOver(a, none);
        // the start: nobody to undress (no game), nothing to load, a dress-back of someone else still loading: ready now
        DressJob other = j;
        other.ped = c;
        g_hcDressBack = {other};
        g_hcScenes.push_back(HcScene{});
        HcPrep p;
        p.idx = static_cast<int>(g_hcScenes.size()) - 1, p.at = GetTickCount();
        std::string why;
        const int ready = HcPrepPoll(p, GetTickCount(), why);
        g_hcScenes.pop_back();
        g_hcDressBack.clear();
        g_logCapture = nullptr;
        hcv::api() = apiWas;
        const bool ok = tookA && first == j.asked && stillB && tookB && second == k.asked && !again && ready == 1 && p.planned &&
                        said.find("still loading after 6 s") == std::string::npos && said.find("not accepted") == std::string::npos &&
                        said.find("taken over by the next start") != std::string::npos;
        if (!ok) {
            std::printf("FAIL hotcoffee dress-back taken over: a %d (its look %d), b still %d, b %d (its look %d), twice %d, the start ready %d\n",
                        tookA, first == j.asked, stillB, tookB, second == k.asked, again, ready);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("hotcoffee", SelftestHotcoffee)
