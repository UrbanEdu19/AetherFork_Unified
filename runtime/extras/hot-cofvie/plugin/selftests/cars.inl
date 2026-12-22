// Core selftest: a point in a car's own axes (core_cars.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestCars() {
    int fails = 0;
    {   // a point in a car's own axes (core_cars.inl, Order 19): x right, y forward, z up; the game's heading convention
        struct Case { Vec3f p, c; float h; Vec3f want; };
        const Case cases[] = {
            {{0, 1, 0}, {0, 0, 0}, 0.0f, {0, 1, 0}},       // heading 0: forward is +y
            {{1, 0, 0}, {0, 0, 0}, 0.0f, {1, 0, 0}},       // its right is +x
            {{-1, 0, 0}, {0, 0, 0}, 90.0f, {0, 1, 0}},     // heading 90: forward is -x
            {{0, 1, 0}, {0, 0, 0}, 90.0f, {1, 0, 0}},      // and its right +y
            {{10, 12, 3.5f}, {10, 10, 3}, 180.0f, {0, -2, 0.5f}},   // heading 180: +y is behind it
        };
        for (const Case& k : cases) {
            const Vec3f got = ToCarAxes(k.p, k.c, k.h);
            if (std::fabs(got.x - k.want.x) > 1e-4f || std::fabs(got.y - k.want.y) > 1e-4f || std::fabs(got.z - k.want.z) > 1e-4f) {
                std::printf("FAIL car axes: heading %.0f: got %.2f %.2f %.2f\n", k.h, got.x, got.y, got.z);
                ++fails;
            }
            const Vec3f back = FromCarAxes(k.want, k.c, k.h);   // the camera's way back (its fallback math)
            if (std::fabs(back.x - k.p.x) > 1e-4f || std::fabs(back.y - k.p.y) > 1e-4f || std::fabs(back.z - k.p.z) > 1e-4f) {
                std::printf("FAIL car axes back: heading %.0f: got %.2f %.2f %.2f\n", k.h, back.x, back.y, back.z);
                ++fails;
            }
        }
        if (std::fabs(AngleDiff(10, 350) - 20) > 1e-3f || std::fabs(AngleDiff(350, 10) + 20) > 1e-3f || std::fabs(AngleDiff(90, 90)) > 1e-3f) {
            std::printf("FAIL car heading difference\n");
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("cars", SelftestCars)
