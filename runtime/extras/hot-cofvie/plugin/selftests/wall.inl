// Core selftest: scenes against a wall (core_wall.inl: the search over a synthetic room behind a fake probe, the choice of
// the wall, the origin and heading, the `wall = on` key of the reader, HcSwapFits). A new test for it goes at the END of the
// function (plugin/selftests/selftest.h).
namespace wall_test {
struct Plane {             // a wall or a prop: a point, the unit normal, a horizontal tangent, half the width, the height range
    Vec3f p, n, u;
    float half = 3.0f, z0 = -2.0f, z1 = 5.0f;
    int mask = 1;          // what finds it: the map (1) or an object (16)
};
// A probe in a room of planes: the nearest plane the segment crosses within its width and height, found by `flags`
inline wall::Cast RoomCast(const std::vector<Plane>& room, bool normals, int* count) {
    return [&room, normals, count](const Vec3f& from, const Vec3f& to, int flags, wall::Ray3& out) {
        if (count) ++*count;
        out = wall::Ray3{};
        out.answered = true;
        const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
        float best = 2.0f;
        for (const Plane& pl : room) {
            if (!(flags & pl.mask)) continue;
            const float denom = dx * pl.n.x + dy * pl.n.y + dz * pl.n.z;
            if (std::fabs(denom) < 1e-6f) continue;
            const float t = ((pl.p.x - from.x) * pl.n.x + (pl.p.y - from.y) * pl.n.y + (pl.p.z - from.z) * pl.n.z) / denom;
            if (t <= 0.0f || t > 1.0f || t >= best) continue;
            const Vec3f h{from.x + dx * t, from.y + dy * t, from.z + dz * t};
            const float lat = (h.x - pl.p.x) * pl.u.x + (h.y - pl.p.y) * pl.u.y;
            if (std::fabs(lat) > pl.half || h.z < pl.z0 || h.z > pl.z1) continue;
            best = t;
            out.hit = true;
            out.at = h;
            out.dist = t * std::sqrt(dx * dx + dy * dy + dz * dz);
            const float s = denom > 0.0f ? -1.0f : 1.0f;
            out.n = {pl.n.x * s, pl.n.y * s, pl.n.z * s};
            out.haveN = normals;
        }
        return true;
    };
}
// A wall facing -y (toward the player) at y = `y`, `half` wide
inline Plane WallAt(float y, float half = 3.0f) {
    Plane p;
    p.p = {0.0f, y, 0.0f}, p.n = {0.0f, -1.0f, 0.0f}, p.u = {1.0f, 0.0f, 0.0f}, p.half = half;
    return p;
}
inline wall::GroundFn Level(float z, float dropAfterY = 1e9f, float drop = 0.0f) {
    return [z, dropAfterY, drop](const Vec3f& at, float& g) {
        g = at.y > dropAfterY ? z - drop : z;
        return true;
    };
}
// Runs a search to its end, `budget` probes a step; steps counts them
inline wall::Search Run(const std::vector<Plane>& room, bool normals, wall::GroundFn ground, int& steps, int& casts, int budget = wall::kBudget) {
    wall::Search s;
    casts = 0;
    s.Begin({0.0f, 0.0f, 1.0f}, 0.0f, RoomCast(room, normals, &casts), std::move(ground), 1.0f);   // facing +y, the ground at z 0
    steps = 0;
    while (!s.Step(budget) && steps < 50) ++steps;
    ++steps;
    return s;
}
}  // namespace wall_test

static int SelftestWall() {
    int fails = 0;
    auto isnear = [](float a, float b, float tol = 1e-3f) { return std::fabs(a - b) < tol; };
    auto bad = [&](const char* what) {
        std::printf("FAIL wall: %s\n", what);
        ++fails;
    };
    using namespace wall_test;
    int steps = 0, casts = 0;
    {
        // the probe's own geometry: every 30 degrees to the left of the way he faces (forward is (-sin h, cos h))
        const Vec3f f = wall::DirOf(0.0f, 0), l = wall::DirOf(0.0f, 3), b = wall::DirOf(0.0f, 6), t = wall::DirOf(90.0f, 0);
        if (!isnear(f.x, 0.0f) || !isnear(f.y, 1.0f) || !isnear(l.x, -1.0f) || !isnear(l.y, 0.0f) || !isnear(b.y, -1.0f) || !isnear(t.x, -1.0f)) bad("the probes' directions");
    }
    {
        // a wall straight ahead 1.5 m: chosen, its normal toward the player, the origin 0.455 m out from it on the floor
        std::vector<Plane> room{WallAt(1.5f)};
        wall::Search s = Run(room, true, Level(0.0f), steps, casts);
        if (!s.found) bad("a wall 1.5 m ahead was not found");
        else if (!isnear(s.dist, 1.5f) || !isnear(s.normal.x, 0.0f) || !isnear(s.normal.y, -1.0f) || !isnear(s.origin.x, 0.0f) ||
                 !isnear(s.origin.y, 1.5f - 0.455f) || !isnear(s.origin.z, 1.0f) || !isnear(s.heading, 180.0f))
            std::printf("FAIL wall: the wall 1.5 m ahead: dist %.3f normal %.2f %.2f origin %.3f %.3f %.3f heading %.1f\n", s.dist, s.normal.x, s.normal.y,
                        s.origin.x, s.origin.y, s.origin.z, s.heading), ++fails;
        // a handful of probes, spread over the frames at kBudget each: 12 first, then 2 + 4 + 1 for the candidate
        if (casts != 12 + 2 + 4 || steps > (12 + 2 + 4 + 1 + wall::kBudget - 1) / wall::kBudget + 1) {
            std::printf("FAIL wall: %d probes in %d steps\n", casts, steps);
            ++fails;
        }
        // one probe at a time gives the same answer
        wall::Search one = Run(room, true, Level(0.0f), steps, casts, 1);
        if (!one.found || !isnear(one.origin.y, s.origin.y) || steps < casts) bad("the same search one probe a step");
    }
    {
        // the nearest valid wall: a narrow one (0.5 m wide) at 1.0 m is skipped, the wide one 2.0 m away behind it chosen
        std::vector<Plane> room{WallAt(1.0f, 0.25f), WallAt(2.0f)};
        wall::Search s = Run(room, true, Level(0.0f), steps, casts);
        bool skippedNarrow = false;
        for (const std::string& l : s.trace)
            if (l.find("skipped") != std::string::npos) skippedNarrow = true;
        // (the wide wall is found along the way the narrow one did not block, so 2.0 m out from the player's side: the face at y 2.0)
        if (!s.found || !isnear(s.hit.y, 2.0f) || !skippedNarrow) bad("a too narrow wall was not skipped for the wide one behind it");
        // a narrow wall alone: none found, with a reason
        std::vector<Plane> narrow{WallAt(1.0f, 0.25f)};
        wall::Search n = Run(narrow, true, Level(0.0f), steps, casts);
        if (n.found || n.why.empty()) bad("a 0.5 m wide wall alone was taken");
    }
    {
        // a sloped surface (60 degrees off vertical) is skipped, with the game's normal and without it (the vertical probes miss it)
        Plane slope;
        slope.p = {0.0f, 1.5f, 1.25f};         // through the chest probe's hit at 1.5 m, leaning back 30 degrees
        slope.n = {0.0f, -0.866f, 0.5f};
        slope.half = 0.5f;                     // narrow: the probes 30 degrees either way pass it and reach the wall behind
        slope.u = {1.0f, 0.0f, 0.0f};
        for (bool normals : {true, false}) {
            std::vector<Plane> room{slope, WallAt(2.0f)};
            wall::Search s = Run(room, normals, Level(0.0f), steps, casts);
            if (!s.found || !isnear(s.hit.y, 2.0f)) std::printf("FAIL wall: a sloped surface, game normals %s: %s %.2f\n", normals ? "given" : "absent", s.found ? "took dist" : "none", s.dist), ++fails;
        }
    }
    {
        // nothing within 2.5 m: refused; a wall at 3 m is out of reach
        std::vector<Plane> none;
        wall::Search s = Run(none, true, Level(0.0f), steps, casts);
        if (s.found || s.why.empty() || casts != 12) bad("an empty room");
        std::vector<Plane> distant{WallAt(3.0f)};
        wall::Search f = Run(distant, true, Level(0.0f), steps, casts);
        if (f.found) bad("a wall 3 m away was taken");
        std::vector<Plane> edge{WallAt(2.4f)};
        wall::Search e = Run(edge, true, Level(0.0f), steps, casts);
        if (!e.found) bad("a wall 2.4 m away was not taken");
    }
    {
        // a prop standing in the pair's place (an object 0.4 m out from the wall, on one side): the wall is not clear
        Plane prop = WallAt(1.1f, 0.3f);
        prop.p.x = 0.6f, prop.mask = 16;
        std::vector<Plane> room{WallAt(1.5f, 0.7f), prop};   // a wall 1.4 m wide: no other place along it
        wall::Search s = Run(room, true, Level(0.0f), steps, casts);
        if (s.found) bad("a wall with a prop in front of it was taken");
        // the same prop on the distant side of the player's place (beyond the 1.2 m the probes cover) does not matter
        prop.p.x = 2.0f;
        std::vector<Plane> room2{WallAt(1.5f, 0.7f), prop};
        wall::Search t = Run(room2, true, Level(0.0f), steps, casts);
        if (!t.found) bad("a prop outside the pair's width stopped the wall");
    }
    {
        // the ground at the pair's place a step lower (0.5 m): not level, the wall is skipped
        std::vector<Plane> room{WallAt(1.5f)};
        wall::Search s = Run(room, true, Level(0.0f, 1.0f, 0.5f), steps, casts);
        if (s.found) bad("a wall over a drop was taken");
    }
    {
        // the origin and heading for a wall at several angles: the scene's forward (-sin h, cos h) is the normal, the origin is
        // 0.455 m out from the face along it
        for (int deg : {0, 45, 90, 135, 180, 225, 270, 315}) {
            const float a = static_cast<float>(deg) * 0.0174532925f;
            const Vec3f n{std::cos(a), std::sin(a), 0.0f}, hit{10.0f, -4.0f, 2.0f};
            Vec3f o;
            float h = 0.0f;
            wall::PlaceOrigin(hit, n, 3.0f, o, h);
            const float fx = -std::sin(h * 0.0174532925f), fy = std::cos(h * 0.0174532925f);
            if (!isnear(fx, n.x, 2e-3f) || !isnear(fy, n.y, 2e-3f) || !isnear(o.x, hit.x + n.x * 0.455f, 2e-3f) || !isnear(o.y, hit.y + n.y * 0.455f, 2e-3f) ||
                !isnear(o.z, 3.0f) || h < 0.0f || h >= 360.0f)
                std::printf("FAIL wall: the origin for a wall facing %d degrees: heading %.2f, forward %.3f %.3f, origin %.3f %.3f %.3f\n", deg, h, fx, fy, o.x, o.y, o.z), ++fails;
        }
        // and the search finds a wall at an angle: the player at the middle of a room, a wall facing -45 degrees to him
        Plane tilted;
        tilted.p = {1.0f, 1.0f, 0.0f}, tilted.n = {-0.7071f, -0.7071f, 0.0f}, tilted.u = {0.7071f, -0.7071f, 0.0f};
        std::vector<Plane> room{tilted};
        wall::Search s = Run(room, false, Level(0.0f), steps, casts);
        if (!s.found || !isnear(s.normal.x, -0.7071f, 0.02f) || !isnear(s.normal.y, -0.7071f, 0.02f) || !isnear(s.heading, 135.0f, 2.0f))
            std::printf("FAIL wall: a wall at 45 degrees: %s normal %.3f %.3f heading %.1f\n", s.found ? "found" : s.why.c_str(), s.normal.x, s.normal.y, s.heading), ++fails;
    }
    {
        // a wall's normal from two hits 20 cm apart, toward the side the player is on
        Vec3f n;
        if (!wall::NormalFromHits({5.0f, 0.0f, 1.0f}, {5.0f, 0.2f, 1.0f}, {0.0f, 0.0f, 1.0f}, n) || !isnear(n.x, -1.0f) || !isnear(n.y, 0.0f)) bad("the normal from two hits");
        if (!wall::NormalFromHits({5.0f, 0.0f, 1.0f}, {5.0f, 0.2f, 1.0f}, {9.0f, 0.0f, 1.0f}, n) || !isnear(n.x, 1.0f)) bad("the normal faces the player");
        if (wall::NormalFromHits({5.0f, 0.0f, 1.0f}, {5.0f, 0.02f, 1.0f}, {0.0f, 0.0f, 1.0f}, n)) bad("two hits 2 cm apart gave a normal");
        if (wall::NormalFromHits({5.0f, 0.0f, 1.0f}, {5.0f, 0.2f, 1.5f}, {0.0f, 0.0f, 1.0f}, n)) bad("two hits at different heights gave a normal");
    }
    {
        // the reader takes `wall = on` (and yes, 1, true; anything else is off), and a scene without it is not a wall scene
        auto put = [&](const std::string& rel, const char* text) {
            std::FILE* f = std::fopen((g_dir + rel).c_str(), "wb");
            std::fwrite(text, 1, std::strlen(text), f);
            std::fclose(f);
        };
        put("hotcoffee.ini", "[W on]\r\npatch = w_a.viap\r\nbeats = 0 0.5\r\nwall = on\r\n[W off]\r\npatch = w_a.viap\r\nwall = off\r\n"
                             "[W none]\r\npatch = w_a.viap\r\n[W yes]\r\npatch = w_a.viap\r\nWall = Yes\r\n[W junk]\r\npatch = w_a.viap\r\nwall = maybe\r\n");
        put("w_a.viap", "x");
        LoadHotCoffee();
        if (g_hcScenes.size() != 5 || !g_hcScenes[0].wall || g_hcScenes[1].wall || g_hcScenes[2].wall || !g_hcScenes[3].wall || g_hcScenes[4].wall) {
            std::printf("FAIL wall: the reader: %zu scene(s):", g_hcScenes.size());
            for (const HcScene& sc : g_hcScenes) std::printf(" [%s] wall %d", sc.name.c_str(), sc.wall ? 1 : 0);
            std::printf("\n");
            ++fails;
        }
        // a swap keeps to the kind: a wall scene to another wall scene, never to a standing scene played where he stands
        HcScene a, b;
        a.floor = b.floor = true, a.beats = b.beats = {0.0f};
        a.wall = true, b.wall = false;
        if (HcSwapFits(a, b) || HcSwapFits(b, a)) bad("a swap between a wall scene and one without a wall");
        b.wall = true;
        if (!HcSwapFits(a, b)) bad("a swap between two wall scenes");
        DeleteFileA((g_dir + "hotcoffee.ini").c_str());
        DeleteFileA((g_dir + "w_a.viap").c_str());
        g_hcScenes.clear();
        g_hcPacks.clear();
    }
    {   // (the review) the gate an older core honours: a pack's wall scene carries `patch = needs/wall`; this core takes it as a
        // requirement met (not a patch), a need it does not know leaves the scene out
        std::FILE* f = std::fopen((g_dir + "hc_wall_gate.ini").c_str(), "wb");
        const char* ini = "[W]\nfloor = on\nwall = on\npatch = needs/wall\npatch = w_a.viap\n[X]\npatch = needs/fly\npatch = x_a.viap\n";
        std::fwrite(ini, 1, std::strlen(ini), f);
        std::fclose(f);
        const std::vector<HcScene> kept = g_hcScenes;
        g_hcScenes.clear();
        ReadSceneFile("hc_wall_gate.ini", "", -1);
        DeleteFileA((g_dir + "hc_wall_gate.ini").c_str());
        const bool ok = g_hcScenes.size() == 2 && g_hcScenes[0].wall && !g_hcScenes[0].refused && g_hcScenes[0].patches.size() == 1 &&
                        g_hcScenes[0].patches[0] == "w_a.viap" && g_hcScenes[1].refused;
        g_hcScenes = kept;
        if (!ok) { std::printf("FAIL wall gate: needs/wall not taken, or an unknown need not refused\n"); ++fails; }
    }
    {   // (1.3.4, the lead's V2) who is put at a wall: the story partner always (never asked here); a person only with
        // Furniture with anyone on (the furniture's option, off by default), never in a car; the refusal names the option
        const bool on = HcPersonAtWall(true, false), off = HcPersonAtWall(false, false), inCar = HcPersonAtWall(true, true);
        const bool named = std::string(kHcWallPersonRefused).find("Furniture with anyone") != std::string::npos;
        const bool sameOption = HcOptions().count("furnitureanyone") != 0;
        if (!on || off || inCar || !named || !sameOption || g_hcMadeFurniture) {
            std::printf("FAIL wall person gate: option on %d, off %d, in a car %d, the refusal names the option %d, the furniture's option %d, on by "
                        "default %d\n", on, off, inCar, named, sameOption, g_hcMadeFurniture ? 1 : 0);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("wall", SelftestWall)
