// Core selftest: body components and persistent body items (core_clothing.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestClothing() {
    int fails = 0;
    {
        // a body component stays on even where it looks like clothing or an unnamed item (Z-ROX's tables)
        const std::uint64_t body = hcv_components::body[0];
        g_info[static_cast<std::uint32_t>(body)] = ItemInfo{};
        if (KindOf(body, Body{{0xFFFFFFFFull}, false}) != Kind::Body || KindOf(body, Body{{0xFFFFFFFFull}, true}) != Kind::Body) {
            std::printf("FAIL body component protection\n");
            ++fails;
        }
        g_info.clear();
    }
    {   // (2026-12-14) a build that would leave a person without her persistent body items is never worn (core_clothing.inl)
        const Items body = {0x361A228F, 0x2D3E5BE9, 0xB5EE380E};               // skin, head, hair (her persistent items)
        const Items asked = {0x361A228F, 0x2D3E5BE9, 0xB5EE380E, 0x11, 0x5BA5864B};
        struct Case { Items built; std::size_t want; const char* what; };
        const Case cases[] = {
            {{0x361A228F, 0x2D3E5BE9, 0xB5EE380E, 0x11, 0x5BA5864B}, 0, "all built"},
            {{0x361A228F, 0x2D3E5BE9, 0xB5EE380E, 0x11}, 0, "a body detail refused (not one of her own): worn"},
            {{0x11, 0x5BA5864B}, 3, "her skin, head and hair left out: not worn"},
            {{0x361A228F, 0x11}, 2, "two of her own left out"},
            {{}, 0, "nothing read back: WearRequest judges it"},
        };
        for (const Case& k : cases) {
            if (LostBodyItems(asked, k.built, body) != k.want) {
                std::printf("FAIL lost body items: %s: %zu\n", k.what, LostBodyItems(asked, k.built, body));
                ++fails;
            }
        }
    }
    {   // (1.3.1, the look guards) a wear's retries stop when the person is gone (never the wear native on her stale
        // handle), and a person whose build faulted is not built again this session
        int tries = 0, waits = 0;
        const int worn = WearTries(60, [&] { return ++tries == 3; }, [] { return false; }, [&] { ++waits; });
        int tries2 = 0, asked = 0;
        const int gone = WearTries(60, [&] { ++tries2; return false; }, [&] { return ++asked > 3; }, [] {});
        int tries3 = 0;
        const int never = WearTries(5, [&] { ++tries3; return false; }, [] { return false; }, [] {});
        const PedKey p{0x51, 0x52};
        const bool before = BuildRefused(p);
        BuildFaulted(p, "test");
        BuildFaulted(p, "test");   // logged once
        const bool after = BuildRefused(p), other = BuildRefused({0x53, 0x54});
        g_buildRefused.erase(p);
        if (worn != 2 || tries != 3 || waits != 2 || gone != -2 || tries2 != 3 || never != -1 || tries3 != 5 || before || !after || other) {
            std::printf("FAIL look guards: worn at %d (%d tries, %d waits), gone %d after %d tries, never %d (%d), refused %d/%d/%d\n",
                        worn, tries, waits, gone, tries2, never, tries3, before, after, other);
            ++fails;
        }
    }
    {   // (1.3.2) a first build that takes more than one round: said as a wait, one more round, worn then; given up only
        // after both; she gone in the second round: -2
        int tries = 0, said = 0;
        const int late = WearTriesTwice(60, [&] { return ++tries == 70; }, [] { return false; }, [] {}, [&] { ++said; });
        int tries2 = 0, said2 = 0;
        const int never = WearTriesTwice(60, [&] { ++tries2; return false; }, [] { return false; }, [] {}, [&] { ++said2; });
        int asked = 0, said3 = 0;
        const int gone = WearTriesTwice(60, [] { return false; }, [&] { return ++asked > 65; }, [] {}, [&] { ++said3; });
        int said4 = 0;
        const int quick = WearTriesTwice(60, [] { return true; }, [] { return false; }, [] {}, [&] { ++said4; });
        if (late != 69 || said != 1 || never != -1 || tries2 != 120 || said2 != 1 || gone != -2 || said3 != 1 || quick != 0 || said4 != 0) {
            std::printf("FAIL wear wait: late %d (said %d), never %d after %d (said %d), gone %d (said %d), quick %d (said %d)\n", late,
                        said, never, tries2, said2, gone, said3, quick, said4);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("clothing", SelftestClothing)
