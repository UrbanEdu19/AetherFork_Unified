// core_wall.inl: scenes against a wall (scene key `wall = on`, hotcoffee.ini and a pack's scenes.ini; the pack
// packs/wall_positions; poses tools/poses/wallback.py, wallface.py, walllift.py). A wall scene is built against a wall plane
// in its own frame (tools/poses/common_wall.py): the plane y = -0.45 m, facing +y, the pair on its +y side, the origin
// 0.45 m out from it. At the scene's start the core finds a real wall near the player and puts the scene's origin 0.45 m out
// from its face, heading so that the scene's +y is the wall's outward normal; both are then put on that origin and held
// there like an edge scene's (HcLiftUp: the same placement path, never a new teleport).
//
// Finding the wall (wall::Search, the line probes of core_camera.inl's Ray: the game's synchronous shape test, the map):
//   1. 12 horizontal probes from the player's chest, every 30 degrees from the way he faces, 2.5 m out: the first hit
//      gives a distance, a point and (when the game answers) the surface normal;
//   2. the nearest hits, in turn (at most 3): a surface whose normal leans (|n.z| over 0.25) is skipped; two more probes
//      20 cm apart along the wall give its direction, so its normal (the game's own is only the first look); four probes
//      from 0.9 m out toward the wall (the map, vehicles and objects: anything in the pair's place is hit short of the
//      wall) must reach it where it should be: 0.6 m to either side at chest height (the wall is 1.2 m wide) and 0.1 m and
//      1.9 m over the ground (1.8 m high and upright); the ground at the pair's place within 0.25 m of the player's;
//   3. the first candidate that passes: the origin and heading from its point and normal.
// It is a handful of probes, at most kBudget a frame (WallTick), the start going on when the search is done (HcStart
// -> WallBegin). Nothing found: the scene is refused with one line on the status line. `wallfind` runs the same search
// at once and only logs it. Selftest: plugin/selftests/wall.inl (a synthetic room behind a fake probe).
//
// A ped is never put on the wall on its own: HcStartRest places the pair as an edge scene's (HcLiftUp), refuses a person
// from the street (only the story partner is moved, as for furniture) and a partner just out of the last scene (JustOutLeft).

namespace wall {

constexpr int kDirs = 12;                // the first probes round the player
constexpr float kReach = 2.5f;           // how far a wall may be (m)
constexpr float kChest = 0.25f;          // the probes' height over the player's root (his chest)
constexpr float kStand = 0.45f;          // the origin's distance from the wall's face (tools/poses/common_wall.py WALL_STAND)
constexpr float kMargin = 0.005f;        // and 5 mm more: the pose's wall plane is that much in front of the real face
constexpr float kWidth = 1.2f;           // the wall's width that must be clear (m): probes 0.6 m to each side
constexpr float kBottom = 0.1f, kTop = 1.9f;   // the ground-relative heights of the vertical probes (1.8 m of wall)
constexpr float kOut = 0.9f;             // the four probes start this far out from the wall (the pair's depth)
constexpr float kPlaneTol = 0.06f;       // a probe reaches the wall where it should within this (m)
constexpr float kSlope = 0.25f;          // a surface normal's |z| at most (a near vertical surface)
constexpr float kLevel = 0.25f;          // the ground at the pair's place within this of the player's (m)
constexpr float kTangent = 0.2f;         // the two probes that give the wall's direction are this far apart (m)
constexpr int kBudget = 8;               // probes a frame (WallTick)
constexpr int kCandidates = 3;           // the nearest hits examined
constexpr int kMapFlag = 1;                    // the probes' mask: the map
constexpr int kPropFlags = 1 | 2 | 16;         // the four probes: the map, vehicles and objects
constexpr float kPlanFresh = 30.0f;      // a plan is used within this many seconds (the Cinematic fade is the start's wait)
constexpr float kPlanMoved = 1.5f;       // and while the player is within this of where it was made (m)

struct Ray3 {            // one probe's answer
    bool answered = false, hit = false;
    float dist = 0.0f;
    Vec3f at, n;         // the point hit; the surface normal when the game gives one
    bool haveN = false;
};
using Cast = std::function<bool(const Vec3f& from, const Vec3f& to, int flags, Ray3& out)>;
using GroundFn = std::function<bool(const Vec3f& at, float& z)>;

// ---- the geometry alone (selftested)
inline Vec3f Unit2(float x, float y) {   // the horizontal unit vector of (x, y); (0, 0) when it has no length
    const float l = std::sqrt(x * x + y * y);
    return l > 1e-6f ? Vec3f{x / l, y / l, 0.0f} : Vec3f{};
}

// Probe i of kDirs: the way the player faces (heading in degrees: forward is (-sin h, cos h)) turned i * 30 degrees to the left
inline Vec3f DirOf(float headingDeg, int i) {
    const float a = (headingDeg + 30.0f * static_cast<float>(i)) * 0.0174532925f;
    return {-std::sin(a), std::cos(a), 0.0f};
}

// A wall's horizontal normal (unit, toward `from`) from two hits on it at the same height: false when they are not
// apart enough or not level (a slanting or a rough surface)
inline bool NormalFromHits(const Vec3f& a, const Vec3f& b, const Vec3f& from, Vec3f& n) {
    const float tx = b.x - a.x, ty = b.y - a.y;
    if (std::sqrt(tx * tx + ty * ty) < 0.08f || std::fabs(b.z - a.z) > 0.12f) return false;
    n = Unit2(-ty, tx);
    if ((from.x - a.x) * n.x + (from.y - a.y) * n.y < 0.0f) n.x = -n.x, n.y = -n.y;
    return true;
}

// The scene's origin and heading for a wall whose face is at `hit` with the normal `n` (horizontal unit, outward), on the
// ground at floorZ: `kStand` out from the face (and a hair more), heading so that the scene's forward (-sin h, cos h) is n
inline void PlaceOrigin(const Vec3f& hit, const Vec3f& n, float originZ, Vec3f& origin, float& heading) {
    origin = {hit.x + n.x * (kStand + kMargin), hit.y + n.y * (kStand + kMargin), originZ};
    heading = std::fmod(std::atan2(-n.x, n.y) * 57.2957795f + 720.0f, 360.0f);
}

// ---- the search, a few probes at a time
class Search {
public:
    // The player at `me` (root), facing `headingDeg`; cast: the probe; ground: the ground under a place (z of it)
    void Begin(const Vec3f& me, float headingDeg, Cast cast, GroundFn ground, float originLift) {
        me_ = me, heading_ = headingDeg, cast_ = std::move(cast), ground_ = std::move(ground), lift_ = originLift;
        from_ = {me.x, me.y, me.z + kChest};
        stage_ = kProbe, i_ = 0, examined_ = 0, finished = found = false;
        rejected_.clear();
        probes.assign(kDirs, Ray3{});
        order_.clear();
        float g = 0.0f;
        groundZ_ = ground_ && ground_({me.x, me.y, me.z + 0.3f}, g) ? g : me.z - 1.0f;
        Note("player %.2f %.2f %.2f heading %.0f; probes from %.2f m over the root, the ground %.2f m under it", me.x, me.y, me.z, headingDeg,
             kChest, me.z - groundZ_);
    }

    // Up to `budget` probes. True when finished (found, or not)
    bool Step(int budget) {
        while (!finished && budget > 0) {
            if (stage_ == kProbe) {
                Ray3& r = probes[static_cast<std::size_t>(i_)];
                const Vec3f d = DirOf(heading_, i_);
                const Vec3f to{from_.x + d.x * kReach, from_.y + d.y * kReach, from_.z};
                --budget;
                if (!cast_(from_, to, kMapFlag, r)) r = Ray3{};
                if (r.answered && r.hit)
                    Note("dir %2d (%3.0f deg): a hit %.2f m away at %.2f %.2f %.2f, the game's normal %s", i_, std::fmod(heading_ + 30.0f * i_, 360.0f),
                         r.dist, r.at.x, r.at.y, r.at.z, NormalText(r).c_str());
                else
                    Note("dir %2d (%3.0f deg): %s", i_, std::fmod(heading_ + 30.0f * i_, 360.0f), r.answered ? "no hit within 2.5 m" : "the probe did not answer");
                if (++i_ == kDirs) {
                    for (int k = 0; k < kDirs; ++k)
                        if (probes[static_cast<std::size_t>(k)].answered && probes[static_cast<std::size_t>(k)].hit && probes[static_cast<std::size_t>(k)].dist <= kReach)
                            order_.push_back(k);
                    std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) { return probes[static_cast<std::size_t>(a)].dist < probes[static_cast<std::size_t>(b)].dist; });
                    stage_ = kCand, ci_ = 0, sub_ = 0;
                    if (order_.empty()) Finish(false, "no probe hit anything within 2.5 m");
                }
                continue;
            }
            // a candidate: the nearest hits in turn, a hit on a surface already turned down passed over
            while (sub_ == 0 && ci_ < static_cast<int>(order_.size()) && SameAsRejected(probes[static_cast<std::size_t>(order_[static_cast<std::size_t>(ci_)])].at)) ++ci_;
            if (ci_ >= static_cast<int>(order_.size()) || examined_ >= kCandidates) {
                Finish(false, "no candidate was a wall (see the lines above)");
                break;
            }
            const int dir = order_[static_cast<std::size_t>(ci_)];
            const Ray3& r = probes[static_cast<std::size_t>(dir)];
            if (sub_ == 0) {
                ++examined_;
                Note("candidate %d: dir %d, %.2f m at %.2f %.2f %.2f", examined_, dir, r.dist, r.at.x, r.at.y, r.at.z);
                if (r.haveN && std::fabs(r.n.z) > kSlope) { Next("the surface leans (the game's normal z %.2f, over %.2f)", r.n.z, kSlope); continue; }
                sub_ = 1;
            } else if (sub_ == 1 || sub_ == 2) {
                // two probes 20 cm apart along the wall (sideways of the probe's own way): the wall's direction
                const Vec3f d = DirOf(heading_, dir);
                const float side = sub_ == 1 ? -0.5f * kTangent : 0.5f * kTangent;
                const Vec3f aim{r.at.x - d.y * side, r.at.y + d.x * side, from_.z};
                Vec3f way{aim.x - from_.x, aim.y - from_.y, 0.0f};
                way = Unit2(way.x, way.y);
                const Vec3f to{from_.x + way.x * (r.dist + 0.6f), from_.y + way.y * (r.dist + 0.6f), from_.z};
                Ray3& t = tangent_[sub_ - 1];
                --budget;
                if (!cast_(from_, to, kMapFlag, t)) t = Ray3{};
                if (!t.answered || !t.hit) { Next("a probe beside the hit missed the wall"); continue; }
                if (sub_ == 2) {
                    Vec3f n;
                    if (!NormalFromHits(tangent_[0].at, tangent_[1].at, from_, n)) { Next("the two probes 20 cm apart did not give a level line"); continue; }
                    n_ = n;
                    Note("  its normal from two probes 20 cm apart: %.2f %.2f%s", n.x, n.y, r.haveN ? Differs(r, n).c_str() : "");
                }
                ++sub_;
            } else if (sub_ >= 3 && sub_ <= 6) {
                // from 0.9 m out toward the wall: left and right at chest height, then low and high over the ground
                const int k = sub_ - 3;
                const Vec3f tang{-n_.y, n_.x, 0.0f};
                const float side = k == 0 ? -0.5f * kWidth : k == 1 ? 0.5f * kWidth : 0.0f;
                const float z = k == 0 || k == 1 ? from_.z : groundZ_ + (k == 2 ? kBottom : kTop);
                const Vec3f b{r.at.x + n_.x * kOut + tang.x * side, r.at.y + n_.y * kOut + tang.y * side, z};
                const Vec3f to{b.x - n_.x * (kOut + 0.5f), b.y - n_.y * (kOut + 0.5f), z};
                Ray3 v;
                --budget;
                if (!cast_(b, to, kPropFlags, v)) v = Ray3{};
                static const char* const kWhat[4] = {"0.6 m to the left", "0.6 m to the right", "low (0.1 m over the ground)", "high (1.9 m over the ground)"};
                if (!v.answered) { Next("the probe %s did not answer", kWhat[k]); continue; }
                if (!v.hit) { Next("the probe %s found no wall (the wall ends, or has a gap)", kWhat[k]); continue; }
                if (std::fabs(v.dist - kOut) > kPlaneTol) {
                    Next("the probe %s reached something %.2f m out, the wall should be %.2f m (a prop in the way, a slope or a step)", kWhat[k], v.dist, kOut);
                    continue;
                }
                ++sub_;
            } else {
                // the ground at the pair's place
                float g = 0.0f;
                const Vec3f spot{r.at.x + n_.x * kStand, r.at.y + n_.y * kStand, me_.z + 0.3f};
                --budget;
                if (!ground_ || !ground_(spot, g)) { Next("the ground at the pair's place was not found"); continue; }
                if (std::fabs(g - groundZ_) > kLevel) { Next("the ground at the pair's place is %.2f m %s the player's", std::fabs(g - groundZ_), g > groundZ_ ? "over" : "under"); continue; }
                hit = r.at, normal = n_, dist = r.dist;
                PlaceOrigin(r.at, n_, g + lift_, origin, heading);
                Finish(true, "");
            }
        }
        return finished;
    }

    // the outcome
    bool finished = false, found = false;
    std::vector<Ray3> probes;              // the first probes, as answered
    Vec3f hit, normal, origin;             // the wall's point and outward normal; the scene's origin
    float heading = 0.0f, dist = 0.0f;     // the origin's heading (degrees); the wall's distance from the player (chest height)
    std::vector<std::string> trace;        // what it did, a line each (wallfind logs them)
    std::string why;                       // when not found: why

private:
    enum Stage { kProbe, kCand };
    Cast cast_;
    GroundFn ground_;
    Vec3f me_, from_, n_;
    float heading_ = 0.0f, groundZ_ = 0.0f, lift_ = 1.0f;
    Stage stage_ = kProbe;
    int i_ = 0, ci_ = 0, sub_ = 0, examined_ = 0;
    std::vector<int> order_;
    std::vector<Vec3f> rejected_;    // the hits of the candidates turned down: another hit within 0.8 m of one is the same surface
    bool SameAsRejected(const Vec3f& at) const {
        for (const Vec3f& r : rejected_)
            if (std::hypot(at.x - r.x, at.y - r.y) < 0.8f) return true;
        return false;
    }
    Ray3 tangent_[2];

    static std::string NormalText(const Ray3& r) {
        char b[64];
        if (!r.haveN) return "not given";
        std::snprintf(b, sizeof b, "%.2f %.2f %.2f", r.n.x, r.n.y, r.n.z);
        return b;
    }
    static std::string Differs(const Ray3& r, const Vec3f& n) {   // how far the game's normal is from the probes' (degrees)
        const float l = std::sqrt(r.n.x * r.n.x + r.n.y * r.n.y);
        if (l < 1e-3f) return " (the game's normal has no horizontal part)";
        const float c = std::clamp((r.n.x * n.x + r.n.y * n.y) / l, -1.0f, 1.0f);
        char b[96];
        std::snprintf(b, sizeof b, " (the game's normal is %.0f degrees from it)", std::acos(c) * 57.2957795f);
        return b;
    }
    void Note(const char* fmt, ...) {
        char b[256];
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(b, sizeof b, fmt, ap);
        va_end(ap);
        trace.push_back(b);
    }
    void Next(const char* fmt, ...) {   // the candidate is out: why, then the next one
        char b[256];
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(b, sizeof b, fmt, ap);
        va_end(ap);
        trace.push_back(std::string("  skipped: ") + b);
        rejected_.push_back(probes[static_cast<std::size_t>(order_[static_cast<std::size_t>(ci_)])].at);
        ++ci_, sub_ = 0;
    }
    void Finish(bool ok, const char* reason) {
        finished = true, found = ok, why = reason;
    }
};

// ---- the game's probe and ground, as the search takes them
bool GameCast(const Vec3f& from, const Vec3f& to, int flags, Ray3& out) {
    RayHit h;
    const PedKey me = PlayerPed();
    if (!Ray(from, to, flags, 4, me, h)) return false;
    out = Ray3{};
    out.answered = true;
    out.hit = h.hit;
    out.dist = h.dist;
    out.at = h.at;
    out.n = h.normal;
    out.haveN = h.hit && h.haveNormal;
    return true;
}
bool GameGround(const Vec3f& at, float& z) { return GroundUnder(at, z); }

// ---- a plan: what a search found, kept for the start that follows it
struct Plan {
    bool valid = false;
    Vec3f origin, hit, me;
    float heading = 0.0f, dist = 0.0f;
    DWORD at = 0;
};
Plan g_plan;
Search g_search;
bool g_searching = false;
int g_searchScene = -1;
bool g_searchCinematic = false;

bool Begin(Search& s) {
    Vec3f me;
    float h = 0.0f;
    if (!PosOf(PlayerPed(), me, h)) return false;
    s.Begin(me, h, GameCast, GameGround, g_placeLift);
    return true;
}

void Keep(const Search& s) {
    Vec3f me;
    float h = 0.0f;
    PosOf(PlayerPed(), me, h);
    g_plan = {true, s.origin, s.hit, me, s.heading, s.dist, GetTickCount()};
}

void LogTrace(const char* who, const Search& s) {
    for (const std::string& l : s.trace) Log("%s: %s", who, l.c_str());
}

}  // namespace wall

constexpr const char* kWallRefused = "No wall close enough: stand within two steps of one";

// The scene's wall for HcStartRest: the plan a search made a moment ago (HcStart), else a search now, all of it at once.
// false: none (why says).
bool WallPlanFor(const HcScene& sc, WallPlan& out, std::string& why) {
    Vec3f me;
    float h = 0.0f;
    if (!PosOf(PlayerPed(), me, h)) { why = "the player's place was not read"; return false; }
    if (wall::g_plan.valid && GetTickCount() - wall::g_plan.at < static_cast<DWORD>(wall::kPlanFresh * 1000.0f) &&
        std::hypot(me.x - wall::g_plan.me.x, me.y - wall::g_plan.me.y) <= wall::kPlanMoved) {
        out = {wall::g_plan.origin, wall::g_plan.heading, wall::g_plan.dist};
        wall::g_plan.valid = false;
        return true;
    }
    wall::g_plan.valid = false;
    wall::Search s;
    if (!wall::Begin(s)) { why = "the player's place was not read"; return false; }
    s.Step(1000);
    wall::LogTrace(("wall (" + sc.name + ")").c_str(), s);
    if (!s.found) { why = s.why; return false; }
    out = {s.origin, s.heading, s.dist};
    return true;
}

// HcStart: a wall scene looks for its wall first. True: it has taken the start over (the search runs a few probes a frame,
// WallTick; the start goes on when it is done). False: not a wall scene, or a scene is on (the swaps never come here)
bool WallBegin(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_hcScenes.size()) || !g_hcScenes[static_cast<std::size_t>(idx)].wall || HcActive()) return false;
    if (wall::g_searching) {
        Log("wall: already looking for a wall");
        return true;
    }
    // (the review) what would refuse the scene at the wall, refused here, before anyone is undressed or moved: a person
    // without Furniture with anyone (V2: then only the story partner is moved to a wall), a partner just out of the last
    // scene (the 20 s rule)
    const std::string& name = g_hcScenes[static_cast<std::size_t>(idx)].name;
    bool story = false;
    const PedKey pt = Partner(story);
    if (pt.first && !story && !HcPersonAtWall(g_hcMadeFurniture, false)) {
        Log("hotcoffee: %s: not started (against a wall only with your story partner, or a person with Furniture with anyone on)", name.c_str());
        Status("%s", kHcWallPersonRefused);
        return true;
    }
    if (pt.first && JustOutLeft(pt)) {
        Log("hotcoffee: %s: not started (the partner is just out of the last scene: %lu s to go)", name.c_str(), (JustOutLeft(pt) + 999) / 1000);
        Status("Hot coffee: your partner just got up from the last scene: try again in %lu s", (JustOutLeft(pt) + 999) / 1000);
        return true;
    }
    wall::g_plan.valid = false;
    if (!wall::Begin(wall::g_search)) return false;
    wall::g_searching = true, wall::g_searchScene = idx;
    Log("wall: looking for a wall for %s (at most %d probes a frame)", g_hcScenes[static_cast<std::size_t>(idx)].name.c_str(), wall::kBudget);
    return true;
}

// The tick's part: the search's next probes, then the start.
void WallTick() {
    if (!wall::g_searching) return;
    if (HcActive() || wall::g_searchScene < 0 || wall::g_searchScene >= static_cast<int>(g_hcScenes.size())) {
        wall::g_searching = false;
        Log("wall: the search was dropped (a scene is on, or the scenes changed)");
        return;
    }
    if (!wall::g_search.Step(wall::kBudget)) return;
    wall::g_searching = false;
    const std::string name = g_hcScenes[static_cast<std::size_t>(wall::g_searchScene)].name;
    wall::LogTrace("wall", wall::g_search);
    if (!wall::g_search.found) {
        Log("wall: %s refused: no wall (%s)", name.c_str(), wall::g_search.why.c_str());
        Status("%s", kWallRefused);
        return;
    }
    wall::Keep(wall::g_search);
    Log("wall: a wall %.2f m away, its normal %.2f %.2f: origin %.2f %.2f %.2f, heading %.0f", wall::g_search.dist, wall::g_search.normal.x, wall::g_search.normal.y,
        wall::g_search.origin.x, wall::g_search.origin.y, wall::g_search.origin.z, wall::g_search.heading);
    HcStartPlanned(wall::g_searchScene);
}
