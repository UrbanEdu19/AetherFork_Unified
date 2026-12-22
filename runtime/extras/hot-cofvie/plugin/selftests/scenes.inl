// Core selftest: scene places and scene options (core_hotcoffee.inl, core_places.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestScenes() {
    int fails = 0;
    {
        // edge scenes: the origin out in front of the furniture's near long side, facing it; the edge key
        Vec3f pos;
        float h = -1.0f;
        // a bed 2 m long along x, 1.6 m across, its middle at (10, 20), the floor 0.55 m under its top; the player south
        HcEdgeOrigin({10.0f, 20.0f, 1.55f}, 1.0f, 1.0f, 0.0f, 1.6f, {10.5f, 17.0f, 2.0f}, false, 0.5f, pos, h);
        if (std::fabs(pos.x - 10.0f) > 1e-3f || std::fabs(pos.y - 18.7f) > 1e-3f || std::fabs(pos.z - 2.0f) > 1e-3f ||
            std::fabs(h - 0.0f) > 1e-2f && std::fabs(h - 360.0f) > 1e-2f) {
            std::printf("FAIL edge origin south: %.3f %.3f %.3f heading %.2f\n", pos.x, pos.y, pos.z, h);
            ++fails;
        }
        // the player east of a bed long along y: the origin east of its east side, facing west (heading 90)
        HcEdgeOrigin({0.0f, 0.0f, 0.5f}, 0.0f, 0.0f, 1.0f, 1.0f, {3.0f, 0.2f, 1.0f}, false, 0.5f, pos, h);
        if (std::fabs(pos.x - 1.0f) > 1e-3f || std::fabs(pos.y) > 1e-3f || std::fabs(h - 90.0f) > 1e-2f) {
            std::printf("FAIL edge origin east: %.3f %.3f heading %.2f\n", pos.x, pos.y, h);
            ++fails;
        }
        // furniture on the player's floor only (feet at 7.10, the apartment of 2026-12-13): its bed (surface 7.76) and a
        // sofa (7.55) count, the player standing on the bed too (feet 7.76); the sofa in the room below (surface 3.90)
        // and a bed on the floor above (10.9) do not
        if (!PlaceOnFloor(7.76f, 7.10f) || !PlaceOnFloor(7.55f, 7.10f) || !PlaceOnFloor(7.76f, 7.76f) || PlaceOnFloor(3.90f, 7.10f) ||
            PlaceOnFloor(10.9f, 7.10f)) {
            std::printf("FAIL furniture on the player's floor\n");
            ++fails;
        }
        // lying on a sofa long along x, its open front south (-y): the pair turned so the near side (-forward) is
        // south, the middle 0.145 m south of the box's (depth 1.04 m)
        {
            Vec3f mid{0.0f, 0.0f, 0.5f};
            float ux = 1.0f, uy = 0.0f;   // forward (uy, -ux) = (0, -1): south, at the front
            HcLieOnBacked(0.0f, -1.0f, 1.04f, mid, ux, uy);
            if (std::fabs(ux + 1.0f) > 1e-4f || std::fabs(uy) > 1e-4f || std::fabs(mid.y + 0.145f) > 1e-3f || std::fabs(mid.x) > 1e-4f) {
                std::printf("FAIL lie on backed: u %.3f %.3f mid %.3f %.3f\n", ux, uy, mid.x, mid.y);
                ++fails;
            }
            ux = -1.0f, uy = 0.0f;        // forward (0, 1): north, at the back already: kept
            mid = {0.0f, 0.0f, 0.5f};
            HcLieOnBacked(0.0f, -1.0f, 0.7f, mid, ux, uy);
            if (std::fabs(ux + 1.0f) > 1e-4f || std::fabs(mid.y) > 1e-4f) {
                std::printf("FAIL lie on backed (kept): u %.3f %.3f mid %.3f\n", ux, uy, mid.y);
                ++fails;
            }
            Place one, three, bench, bed;
            one.kind = three.kind = "sofa", bench.kind = "bench", bed.kind = "bed";
            float b1[6] = {-0.63f, -1.02f, 0.0f, 0.63f, 0.09f, 0.96f}, b3[6] = {-1.31f, -1.02f, 0.0f, 1.31f, 0.02f, 0.98f},
                  bb[6] = {-0.91f, -0.29f, 0.0f, 0.91f, 0.30f, 1.01f}, bd[6] = {-0.92f, -2.55f, 0.0f, 0.92f, 0.01f, 1.15f};
            for (int k = 0; k < 3; ++k) {
                one.min[k] = b1[k], one.max[k] = b1[3 + k], three.min[k] = b3[k], three.max[k] = b3[3 + k];
                bench.min[k] = bb[k], bench.max[k] = bb[3 + k], bed.min[k] = bd[k], bed.max[k] = bd[3 + k];
            }
            if (HcFitsLying(one) || !HcFitsLying(three) || HcFitsLying(bench) || !HcFitsLying(bed)) {
                std::printf("FAIL fits lying: 1s %d 3s %d bench %d bed %d\n", HcFitsLying(one), HcFitsLying(three), HcFitsLying(bench), HcFitsLying(bed));
                ++fails;
            }
            const char* how = nullptr;
            float fx = 0, fy = 0;
            three.heading = 0.0f;
            HcFrontOf(three, {0.0f, -0.5f, 0.0f}, {0.0f, 5.0f, 0.0f}, fx, fy, how);   // the player behind it: still the pivot's rule
            if (std::fabs(fx) > 1e-4f || std::fabs(fy + 1.0f) > 1e-4f) {
                std::printf("FAIL front of the 3-seat sofa: %.3f %.3f (%s)\n", fx, fy, how);
                ++fails;
            }
        }
        std::FILE* f = std::fopen((g_dir + "hc_edge_test.ini").c_str(), "wb");
        const char* ini = "[Good]\r\nedge = 0.45 0.50\r\n[Bad]\r\nedge = 0.45\r\n[Plain]\r\nseconds = 4\r\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_edge_test.ini");
        if (g_hcScenes.size() != 3 || !g_hcScenes[0].edge || g_hcScenes[0].edgeTop != 0.45f || g_hcScenes[0].edgeY != 0.50f ||
            g_hcScenes[1].edge || g_hcScenes[2].edge) {
            std::printf("FAIL edge key\n");
            ++fails;
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_edge_test.ini").c_str());
        // (Order 25) car = front: a scene in a car; another word is left out; car scenes swap only among themselves
        f = std::fopen((g_dir + "hc_car_test.ini").c_str(), "wb");
        const char* cars = "[CarA]\ncar = front\n[CarB]\ncar = Front\n[Bad]\ncar = back\n[Floor]\nfloor = on\n";
        std::fwrite(cars, 1, std::strlen(cars), f);
        std::fclose(f);
        ReadSceneFile("hc_car_test.ini");
        if (g_hcScenes.size() != 4 || !g_hcScenes[0].car || !g_hcScenes[1].car || g_hcScenes[2].car || g_hcScenes[3].car) {
            std::printf("FAIL car key\n");
            ++fails;
        } else {
            g_hcScenes[0].beats = g_hcScenes[1].beats = g_hcScenes[2].beats = g_hcScenes[3].beats = {0.0f, 0.5f};
            if (!HcSwapFits(g_hcScenes[0], g_hcScenes[1]) || HcSwapFits(g_hcScenes[0], g_hcScenes[2]) ||
                HcSwapFits(g_hcScenes[3], g_hcScenes[0])) {
                std::printf("FAIL car scenes swap only among themselves\n");
                ++fails;
            }
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_car_test.ini").c_str());
        // (Order 30) car = front <model>: a variant for that car; the start takes it in that car, the scene itself in any
        // other, and the scene itself for a variant asked for in another car; builds for one car swap among themselves
        f = std::fopen((g_dir + "hc_car_test.ini").c_str(), "wb");
        const char* variants = "[Lap]\ncar = front\n[Oral]\ncar = front\naim = hand\n[Lap]\ncar = front E35F4C932B2E9C3F\n[Oral]\ncar = front E35F4C932B2E9C3F\n";
        std::fwrite(variants, 1, std::strlen(variants), f);
        std::fclose(f);
        ReadSceneFile("hc_car_test.ini");
        HcVariantsInherit();
        // (Order 34) aim = hand on the scene; its build for one car takes it; none given: -1 (the nearest)
        if (g_hcScenes.size() == 4 && (g_hcScenes[1].aimAt != kAimAtHand || g_hcScenes[3].aimAt != kAimAtHand || g_hcScenes[0].aimAt != -1 ||
                                       g_hcScenes[2].aimAt != -1)) {
            std::printf("FAIL aim =: %d %d %d %d\n", g_hcScenes[0].aimAt, g_hcScenes[1].aimAt, g_hcScenes[2].aimAt, g_hcScenes[3].aimAt);
            ++fails;
        }
        const std::uint64_t windsor = 0xE35F4C932B2E9C3Full, other = 0x3E06C57806FDECD2ull;
        if (g_hcScenes.size() != 4 || g_hcScenes[0].carModel || g_hcScenes[2].carModel != windsor || !g_hcScenes[2].car) {
            std::printf("FAIL car = front <model>\n");
            ++fails;
        } else {
            for (auto& sc : g_hcScenes) sc.beats = {0.0f, 0.5f};
            if (HcCarVariant(0, windsor) != 2 || HcCarVariant(0, other) != 0 || HcCarVariant(2, other) != 0 || HcCarVariant(2, windsor) != 2 ||
                HcCarVariant(1, windsor) != 3 || !HcSwapFits(g_hcScenes[2], g_hcScenes[3]) || HcSwapFits(g_hcScenes[0], g_hcScenes[3])) {
                std::printf("FAIL car variants: %d %d %d %d %d\n", HcCarVariant(0, windsor), HcCarVariant(0, other), HcCarVariant(2, other),
                            HcCarVariant(2, windsor), HcCarVariant(1, windsor));
                ++fails;
            }
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_car_test.ini").c_str());
    }
    {
        // (1.3.2) service = hand|oral|sex: read by the scene reader (none given or an unknown word: offered for none), and the
        // pick by service takes only a scene of that service that plays standing on level ground (floor = on, not an edge or
        // car scene, with its beats and both halves); none installed: no choice
        std::FILE* f = std::fopen((g_dir + "hc_service_test.ini").c_str(), "wb");
        const char* ini = "[Hand]\nservice = hand\nfloor = on\n[Oral]\nservice = ORAL\nfloor = on\n[Oral lying]\nservice = oral\n"
                          "[Stand]\nfloor = on\n[Explicit]\nservice = sex\nfloor = on\n[Edge]\nservice = hand\nfloor = on\nedge = 0.45 0.50\n"
                          "[Odd]\nservice = walk\nfloor = on\n[Car]\nservice = hand\nfloor = on\ncar = front\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_service_test.ini");
        DeleteFileA((g_dir + "hc_service_test.ini").c_str());
        for (auto& sc : g_hcScenes) sc.beats = {0.0f, 0.5f}, sc.part[0].dict = "a", sc.part[1].dict = "b";
        const std::vector<int> hand = HcServiceChoices(kServiceHand), oral = HcServiceChoices(kServiceOral), sex = HcServiceChoices(kServiceSex);
        const bool ok = g_hcScenes.size() == 8 && g_hcScenes[0].service == kServiceHand && g_hcScenes[1].service == kServiceOral &&
                        g_hcScenes[3].service == kServiceNone && g_hcScenes[6].service == kServiceNone && hand == std::vector<int>{0} &&
                        oral == std::vector<int>{1} && sex == std::vector<int>{4} && HcServiceFromWord("Hand") == kServiceHand &&
                        HcServiceFromWord("oral") == kServiceOral && HcServiceFromWord("sex") == kServiceSex && HcServiceFromWord("x") == -1;
        if (!ok) {
            std::printf("FAIL service =: %zu scene(s), hand %zu oral %zu sex %zu\n", g_hcScenes.size(), hand.size(), oral.size(), sex.size());
            ++fails;
        }
        for (auto& sc : g_hcScenes) sc.floor = false;
        if (!HcServiceChoices(kServiceHand).empty()) {
            std::printf("FAIL service =: a scene off the floor was offered\n");
            ++fails;
        }
        g_hcScenes.clear();
    }
    {
        // Oral faces: face lucia|jason = <dict> <clip> [seconds]; a pair that is not one is left out
        std::FILE* f = std::fopen((g_dir + "hc_face_test.ini").c_str(), "wb");
        const char* ini = "[Oral]\nface lucia = d_a c_a 1.8\nface jason = d_b c_b\n[Bad]\nface lucia = onlyone\nface jason = d c 99\n[Plain]\nseconds = 4\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_face_test.ini");
        if (g_hcScenes.size() != 3 || g_hcScenes[0].faceDict[0] != "d_a" || g_hcScenes[0].faceClip[0] != "c_a" ||
            std::fabs(g_hcScenes[0].faceSecs[0] - 1.8f) > 1e-4f || g_hcScenes[0].faceClip[1] != "c_b" || g_hcScenes[0].faceSecs[1] != 4.0f ||
            !g_hcScenes[1].faceDict[0].empty() || g_hcScenes[1].faceClip[1] != "c" || g_hcScenes[1].faceSecs[1] != 4.0f ||
            !g_hcScenes[2].faceDict[1].empty()) {
            std::printf("FAIL face lucia|jason key\n");
            ++fails;
        }
        if (g_hcScenes.size() == 3) {
            // the decision: the loop only, the option on, the pair given; the other person and the unlisted scene keep the usual faces
            const HcScene& o = g_hcScenes[0];
            if (!HcOralFaceFor(o, 0, 0, true) || !HcOralFaceFor(o, 1, 0, true) || HcOralFaceFor(o, 0, 1, true) ||
                HcOralFaceFor(o, 0, 0, false) || HcOralFaceFor(o, -1, 0, true) || HcOralFaceFor(g_hcScenes[1], 0, 0, true) ||
                HcOralFaceFor(g_hcScenes[2], 1, 0, true)) {
                std::printf("FAIL oral face decision\n");
                ++fails;
            }
            // held: only the person with the override, in the loop, with the option on (the hit faces skip the held one)
            const bool wasOn = g_hcOralFaces;
            const int wasState = g_hc.state;
            HcFace held, usual;
            held.ov = true;
            g_hcOralFaces = true;
            g_hc.state = 0;
            const bool a = HcFaceHeld(held), b = HcFaceHeld(usual);
            g_hc.state = 1;
            const bool c = HcFaceHeld(held);
            g_hc.state = 0;
            g_hcOralFaces = false;
            const bool d = HcFaceHeld(held);
            g_hcOralFaces = wasOn;
            g_hc.state = wasState;
            if (!a || b || c || d) {
                std::printf("FAIL oral face held: %d %d %d %d\n", a, b, c, d);
                ++fails;
            }
        }
        g_hcScenes.clear();
        DeleteFileA((g_dir + "hc_face_test.ini").c_str());
    }
    {
        // (1.3.3) receiver = jason|lucia|both: whose voice plays; not given: from aim (head, hand: jason), else both; an
        // unknown word is left out; a car scene's build for one car takes its scene's; the one performing is not heard
        std::FILE* f = std::fopen((g_dir + "hc_receiver_test.ini").c_str(), "wb");
        const char* ini = "[Lick]\nreceiver = Lucia\n[Suck]\naim = head\n[Hand]\naim = hand\n[Plain]\n[Odd]\nreceiver = him\n"
                          "[Both]\naim = head\nreceiver = both\n[Car: oral]\ncar = front\nreceiver = jason\n"
                          "[Car: oral]\ncar = front 0123456789ABCDEF\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        g_hcScenes.clear();
        ReadSceneFile("hc_receiver_test.ini");
        DeleteFileA((g_dir + "hc_receiver_test.ini").c_str());
        HcVariantsInherit();
        int got[8] = {-9, -9, -9, -9, -9, -9, -9, -9};
        for (std::size_t i = 0; i < g_hcScenes.size() && i < 8; ++i) got[i] = HcReceiverOf(g_hcScenes[i]);
        const bool read = g_hcScenes.size() == 8 && got[0] == kRecvLucia && got[1] == kRecvJason && got[2] == kRecvJason &&
                          got[3] == kRecvBoth && got[4] == kRecvBoth && got[5] == kRecvBoth && got[6] == kRecvJason && got[7] == kRecvJason;
        const bool heard = HcVoiceHeard(kRecvJason, 1) && !HcVoiceHeard(kRecvJason, 0) && HcVoiceHeard(kRecvLucia, 0) &&
                           !HcVoiceHeard(kRecvLucia, 1) && HcVoiceHeard(kRecvBoth, 0) && HcVoiceHeard(kRecvBoth, 1) && !HcVoiceHeard(kRecvBoth, -1);
        if (!read || !heard) {
            std::printf("FAIL receiver =: %zu scene(s), %d %d %d %d %d %d %d %d, heard %d\n", g_hcScenes.size(), got[0], got[1], got[2],
                        got[3], got[4], got[5], got[6], got[7], heard);
            ++fails;
        }
        g_hcScenes.clear();
    }
    return fails;
}
HC_SELFTEST("scenes", SelftestScenes)
