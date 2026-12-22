// Core selftest: Aim's depth point (core_aim.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestAim() {
    int fails = 0;
    {   // (1.3.1) Aim through the opening: the depth point per target kind (core_aim.inl AimDepthPoint)
        auto closeTo = [](const Vec3f& a, float x, float y, float z) {
            return std::fabs(a.x - x) < 1e-4f && std::fabs(a.y - y) < 1e-4f && std::fabs(a.z - z) < 1e-4f;
        };
        const Vec3f base{0.0f, 0.0f, 0.0f}, opening{0.0f, 0.10f, 0.0f}, in{0.0f, 1.0f, 0.0f};
        bool d1 = false, d2 = false, d3 = false, d4 = false, d5 = false, d6 = false;
        const Vec3f vulva = AimDepthPoint(base, opening, in, 0.06f, AimKind::Opening, &d1);       // 6 cm on, through it
        const Vec3f mouth = AimDepthPoint(base, opening, in, 0.08f, AimKind::Mouth, &d2);         // the mouth: 5 cm at most
        const Vec3f hand = AimDepthPoint(base, opening, {0.0f, -1.0f, 0.0f}, 0.06f, AimKind::Hand, &d3);   // through the grip
        const Vec3f wrong = AimDepthPoint(base, opening, {0.0f, -1.0f, 0.0f}, 0.06f, AimKind::Opening, &d4);   // from inside
        const Vec3f flat = AimDepthPoint(base, opening, in, 0.0f, AimKind::Opening, &d5);         // depth 0: the opening
        // a line 60 degrees off her canal still goes in; 80 does not (kAimDeepOffDeg 75)
        const float c60 = std::cos(60.0f * 0.0174532925f), s60 = std::sin(60.0f * 0.0174532925f);
        const Vec3f slant = AimDepthPoint(base, opening, {s60, c60, 0.0f}, 0.05f, AimKind::Opening, &d6);
        bool d7 = false;
        const float c80 = std::cos(80.0f * 0.0174532925f), s80 = std::sin(80.0f * 0.0174532925f);
        (void)AimDepthPoint(base, opening, {s80, c80, 0.0f}, 0.05f, AimKind::Opening, &d7);
        if (!closeTo(vulva, 0.0f, 0.16f, 0.0f) || !d1 || !closeTo(mouth, 0.0f, 0.15f, 0.0f) || !d2 || !closeTo(hand, 0.0f, 0.13f, 0.0f) || !d3 ||
            kAimDeepStretch > 1.3f ||
            !closeTo(wrong, 0.0f, 0.10f, 0.0f) || d4 || !closeTo(flat, 0.0f, 0.10f, 0.0f) || d5 || !closeTo(slant, 0.0f, 0.15f, 0.0f) || !d6 ||
            d7) {
            std::printf("FAIL aim depth: vulva %.3f (%d) mouth %.3f (%d) hand %.3f (%d) wrong side %d depth 0 %d 60 deg %d 80 deg %d\n",
                        vulva.y, d1, mouth.y, d2, hand.y, d3, d4, d5, d6, d7);
            ++fails;
        }
    }
    {   // (review 2026-12-15) how far a chain may grow: toward her pelvis never less than g_aimStretch (what reaches her
        // opening), past it too; the mouth and the hand past their point kAimDeepStretch; anything else its own length
        const float pd = AimStretchCap(true, true), po = AimStretchCap(true, false), md = AimStretchCap(false, true),
                    none = AimStretchCap(false, false);
        if (pd < g_aimStretch || pd < kAimDeepStretch || po != g_aimStretch || md != kAimDeepStretch || none != 1.0f) {
            std::printf("FAIL aim stretch: pelvis deep %.2f, pelvis %.2f, mouth or hand deep %.2f, none %.2f\n", pd, po, md, none);
            ++fails;
        }
    }
    {   // (review 2026-12-15) the depth the log names is the one used: the mouth at most 5 cm, the hand 3, the opening as asked
        const int mouth = AimInCm(AimKind::Mouth, 6), hand = AimInCm(AimKind::Hand, 6), opening = AimInCm(AimKind::Opening, 6),
                  shallow = AimInCm(AimKind::Mouth, 2), over = AimInCm(AimKind::Opening, 14);
        if (mouth != 5 || hand != 3 || opening != 6 || shallow != 2 || over != 10) {
            std::printf("FAIL aim depth in the log: mouth %d, hand %d, opening %d, a shallow mouth %d, over the range %d\n", mouth,
                        hand, opening, shallow, over);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("aim", SelftestAim)
