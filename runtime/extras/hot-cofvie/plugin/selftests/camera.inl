// Core selftest: the camera's sight lines (core_camera.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestCamera() {
    int fails = 0;
    {
        // the camera's sight lines: a 1 x 0.2 x 2 m box (a parking meter's size) at (0, 1, 0)
        ObjBox b;
        b.pos = {0.0f, 1.0f, 0.0f};
        b.min[0] = -0.5f, b.min[1] = -0.1f, b.min[2] = 0.0f, b.max[0] = 0.5f, b.max[1] = 0.1f, b.max[2] = 2.0f;
        std::vector<ObjBox> boxes{b};
        bool through = SightBlocked({0.0f, 0.0f, 1.0f}, {0.0f, 3.0f, 1.0f}, boxes);
        bool beside = SightBlocked({2.0f, 0.0f, 1.0f}, {2.0f, 3.0f, 1.0f}, boxes);
        bool holds = SightBlocked({0.0f, -2.0f, 1.0f}, {0.0f, 1.0f, 1.0f}, boxes);   // the target in it: its furniture
        boxes[0].c = 0.0f, boxes[0].s = 1.0f;   // turned 90 degrees: 0.2 wide along x now, 1 m along y
        bool turned = SightBlocked({0.3f, 0.0f, 1.0f}, {0.3f, 3.0f, 1.0f}, boxes);
        if (!through || beside || holds || turned) {
            std::printf("FAIL sight lines: through %d beside %d holds %d turned %d\n", through, beside, holds, turned);
            ++fails;
        }
    }
    {   // (1.3.3) the contact's stand-in pair (no chain): the nearest pelvis-pelvis or pelvis-head pair (never the two
        // heads), a hand scene's pelvis and hand; the shot line's `contact` look
        const Vec3f him[3] = {{0, 0, 1.0f}, {0, 0, 1.7f}, {0.3f, 0, 1.0f}};   // pelvis, head, left hand
        const bool all[3] = {true, true, true};
        Vec3f p, q;
        auto mid = [&p, &q]() { return Vec3f{(p.x + q.x) / 2, (p.y + q.y) / 2, (p.z + q.z) / 2}; };
        const Vec3f sex[3] = {{0.2f, 0, 1.0f}, {1.2f, 0, 1.0f}, {0.6f, 0, 1.0f}};
        const bool a = HcContactPick(him, all, sex, all, false, p, q) && std::fabs(mid().x - 0.1f) < 1e-4f && std::fabs(mid().z - 1.0f) < 1e-4f;
        const Vec3f oral[3] = {{0.9f, 0, 0.4f}, {0.15f, 0, 1.0f}, {0.5f, 0, 0.9f}};
        const bool b = HcContactPick(him, all, oral, all, false, p, q) && std::fabs(mid().x - 0.075f) < 1e-4f && std::fabs(q.z - 1.0f) < 1e-4f;
        const Vec3f kiss[3] = {{0.6f, 0, 1.0f}, {0.05f, 0, 1.7f}, {0.4f, 0, 1.2f}};
        const bool d = HcContactPick(him, all, kiss, all, false, p, q) && std::fabs(mid().x - 0.3f) < 1e-4f && std::fabs(mid().z - 1.0f) < 1e-4f;
        const Vec3f hand[3] = {{0.1f, 0, 1.0f}, {0.4f, 0, 1.7f}, {0.0f, 0.2f, 1.0f}};
        const bool e = HcContactPick(him, all, hand, all, true, p, q) && std::fabs(mid().y - 0.1f) < 1e-4f && std::fabs(mid().x) < 1e-4f;
        const bool none[3] = {false, false, false};
        const bool f = !HcContactPick(him, all, sex, none, false, p, q);
        std::FILE* fp = std::fopen((g_dir + "hc_contact_test.ini").c_str(), "wb");
        const char* ini = "[Shots]\nshot = 95 10 1.1 48 contact push 5\nshot = 90 20 1.5 60 him\ncontact = chain-mouth Mouth-Opening odd\n";
        std::fwrite(ini, 1, std::strlen(ini), fp);
        std::fclose(fp);
        g_hcScenes.clear();
        ReadSceneFile("hc_contact_test.ini");
        DeleteFileA((g_dir + "hc_contact_test.ini").c_str());
        const bool g = g_hcScenes.size() == 1 && g_hcScenes[0].shots.size() == 2 && g_hcScenes[0].shots[0].look == 4 &&
                       g_hcScenes[0].shots[1].look == 3 && g_hcScenes[0].contactPairs == std::vector<int>{kPairChainMouth, kPairMouthOpening};
        g_hcScenes.clear();
        if (!a || !b || !d || !e || !f || !g) {
            std::printf("FAIL contact pair: sex %d, oral %d, kiss %d, hand %d, none %d, shot line %d\n", a, b, d, e, f, g);
            ++fails;
        }
    }
    {   // (1.3.3, the lead's look) the contact view's choice, with fake bodies: his part and hers at the middle of two
        // bodies lying along x; the near side preferred; 1.1 m first; the from-below ring; a wall of bodies on the near
        // side: another side; a HAND just in front of her part blocks the line to it all the way (the old 20 cm skip let
        // it pass); walls everywhere but one place: that one; a body all round: none; what a view sees, by level
        using namespace contact;
        const Vec3f base{-0.05f, 0, 0.5f}, target{0.05f, 0, 0.5f};
        std::vector<BodySeg> bodies = {{{-0.9f, 0.0f, 0.35f}, {-0.15f, 0.0f, 0.35f}, 0.15f},   // him, lying, up to his pelvis
                                       {{0.15f, 0.0f, 0.35f}, {0.9f, 0.0f, 0.35f}, 0.15f}};    // her
        auto noWalls = [](const Vec3f&) { return false; };
        std::vector<Cand> open = Places(base, target, bodies, 0.0f, 90.0f, 10.0f, 0.0f);
        const int o = Choose(open, noWalls);
        const bool nearSide = o == 0 && open[0].pos.y < -0.3f && open[0].level == 3 && open[0].dist == 1.1f;
        int belows = 0;
        for (const Cand& q : open) belows += q.below ? 1 : 0;
        const bool rings = open.size() == 180 && belows == 36 && Places(base, target, bodies, 0.0f, 90.0f, 10.0f, NAN).size() == 144;
        std::vector<BodySeg> walled = bodies;
        for (float x = -1.8f; x <= 1.81f; x += 0.3f)   // a wall of bodies along the near side, 0.45 m out, 2 m high
            walled.push_back({{x, -0.45f, 0.0f}, {x, -0.45f, 2.0f}, 0.2f});
        std::vector<Cand> other = Places(base, target, walled, 0.0f, 90.0f, 10.0f, 0.0f);
        const int fi = Choose(other, noWalls);
        const bool otherSide = fi >= 0 && other[static_cast<std::size_t>(fi)].pos.y > -0.25f && other[static_cast<std::size_t>(fi)].level == 3;
        // a hand (r 5 cm) 9 cm in front of her part on the near side: the near line blocked, the far one clear
        std::vector<BodySeg> hand = bodies;
        hand.push_back({{0.02f, -0.09f, 0.45f}, {0.08f, -0.09f, 0.56f}, 0.05f});
        const bool limb = !LineClear({0.05f, -1.1f, 0.5f}, target, hand) && LineClear({0.05f, 1.1f, 0.5f}, target, hand) &&
                          LineClear({0.05f, -1.1f, 0.5f}, target, bodies);
        std::vector<Cand> some = Places(base, target, bodies, 0.0f, 90.0f, 10.0f, NAN);
        const int si = Choose(some, [](const Vec3f& p) { return !(p.y > 0.5f && p.z < 0.7f && std::fabs(p.x) < 0.1f); }, 200);
        const bool oneLeft = si >= 0 && some[static_cast<std::size_t>(si)].pos.y > 0.5f && some[static_cast<std::size_t>(si)].wallKnown;
        std::vector<BodySeg> ball = {{{0, 0, 0.5f}, {0, 0, 0.5f}, 1.9f}};
        std::vector<Cand> none2 = Places(base, target, ball, 0.0f, 90.0f, 10.0f, 0.0f);
        const bool noneClear = Choose(none2, noWalls) < 0;
        const bool levels = LevelOf(true, true, true, true, true) == 3 && LevelOf(true, false, true, true, true) == 2 &&
                            LevelOf(true, false, false, true, false) == 1 && LevelOf(true, true, true, false, true) == 0 &&
                            LevelOf(false, true, true, true, true) == 0;
        // a wide pair (60 cm apart) does not fit 0.8 m: that ring left out
        const bool fit = Places({-0.3f, 0, 0.5f}, {0.3f, 0, 0.5f}, {}, 0.0f, 90.0f, 10.0f, NAN).size() == 96;
        if (!nearSide || !rings || !otherSide || !limb || !oneLeft || !noneClear || !levels || !fit) {
            std::printf("FAIL contact view: near %d, rings %d, other side %d, a hand in front %d, one place left %d, none %d, levels %d, fit %d\n",
                        nearSide, rings, otherSide, limb, oneLeft, noneClear, levels, fit);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("camera", SelftestCamera)
