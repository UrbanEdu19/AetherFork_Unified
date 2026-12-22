// Part of hotcofvie_core.cpp: contact shots (1.3.3; the owner, 2026-12-16: "camera adjustments for the director to try to
// show genitals more often ... preferably both in scene when possible ... should help with addressing and posing
// problems"; the lead's spec and his first look, 2026-12-16 night). A tool for judging Aim and the poses as much as a look.
//
// The pair a contact shot shows: the scene's `contact =` (hotcoffee.ini: chain-opening, chain-mouth, chain-hand,
// mouth-opening; several: one after the other, cut by cut, as Sixty-nine's two), else from its aim (head: his chain and
// her mouth, hand: his chain and her palm, pelvis: his chain and her opening; not given: the nearer of her opening and
// her mouth). His chain is mh_c_penisbase (Aim's pose pass stops its tip AT her target, so the line from his base to her
// target is the chain); a mouth is the lips (the teeth bones, as Aim reads hers); her opening and her palm as Aim takes
// them. With no chain (dressed, or a body without one) his pelvis stands in.
// A view stands round the pair's middle, every 30 degrees in the scene's frame, at 0, 8, 25 and 45 degrees up and at
// 1.1, 1.4 and 0.8 m (in that preference; a distance where both ends do not fit a 50 degree lens is left out), and from
// below (0.2 m over the ground, looking up; for a pair higher than 0.35 m). Each is judged against the capsules of both
// bodies, arms, hands, thighs and calves included (core_camera.inl's camfit rule): the camera kBodyGap clear of them, and
// its lines of sight to his part, to the middle and to her part outside every capsule but the ones the end point lies
// in. A view that sees all three is whole; one that sees her part and the chain's far half (the tip side) is partial,
// one that sees her part alone partial too; only when none: the Director's own shot. A wall, a window or a prop in the
// way (WallBetween, SightBlocked) is asked of the best views. Of the whole ones the scene's preferred side wins (its
// `shot = ... contact` line, mirrored as its shots are), low, 1.1 m, across the pair's line.
// The Director (camera 6): Contact shots (Off / Sometimes / Often, saved `contactshots`, Often by default: every second
// shot; Sometimes every fourth) take the slot of its next cut, 5 s each, pushing in a little, following the pair.
// `contact [hold [k] | next | shot | off]` (tests, look-overs, posing work): `hold` the best view (or view k of the
// weighed order) whatever the camera choice, the weighing in the log (the 24 best, a count of the rest); `next` the next
// view, and which the hold picks; `shot` the hold, then "contact: ready" two frames after the cut (no push-in: the
// battery's and the lead's pictures at the same moment each time); `off` lets go. In a car only the cabin's views: one
// that sees both ends is switched to, else it is skipped and said.

int g_contactShots = 2;   // 0 off, 1 sometimes, 2 often (the Hot coffee page's Contact shots: rows/camera.inl)
HC_OPTION("contactshots", g_contactShots)   // saved in hotcoffee_options.ini (core_frame.inl)

namespace contact {

constexpr float kLens = 50.0f;     // the contact view's lens (degrees)
constexpr float kHoldSecs = 5.0f;
constexpr float kOnBody = 0.03f;   // m: a capsule the end point lies in (or within this of) is the body it ends on
constexpr float kBelow = 0.20f;    // m over the ground: the from-below ring
constexpr int kLogged = 24;        // views logged one by one at a hold

struct Geom {
    bool ok = false;
    Vec3f base, target;      // his part and hers
    std::string what;        // "his chain and her mouth" ...
    bool chain = false;      // his chain's base read (else his pelvis or lips stand in)
    int pair = -1;           // HcContactPair
};

Vec3f Mid(const Vec3f& a, const Vec3f& b) { return {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f}; }
Vec3f Lerp(const Vec3f& a, const Vec3f& b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
float Dist(const Vec3f& a, const Vec3f& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// The scene's pairs (its contact =; none: -1, from the aim)
std::vector<int> ScenePairs() {
    if (g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size()) || g_hcScenes[g_hc.scene].contactPairs.empty()) return {-1};
    return g_hcScenes[g_hc.scene].contactPairs;
}

// The pair now (bones read: about ten). pair: HcContactPair, or -1 (from the aim)
Geom Read(int pair) {
    Geom g;
    const PedKey a = PlayerPed(), b = g_hc.partner;
    if (!a.first || !b.first) return g;
    const int aimAt = g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) ? g_hcScenes[g_hc.scene].aimAt : -1;
    bool chain = false;
    PedKey him = a, her = b;
    Vec3f base = BoneAt(a, "mh_c_penisbase", chain);
    if (!chain) base = BoneAt(b, "mh_c_penisbase", chain), him = b, her = a;
    if (!chain && IsMale(b) && !IsMale(a)) him = b, her = a;   // no chain: the man of the pair (else the player)
    else if (!chain) him = a, her = b;
    bool kp = false, kh = false, khp = false, khh = false;
    const Vec3f hp = BoneAt(her, "skel_pelvis", kp), hh = BoneAt(her, "skel_head", kh);
    const Vec3f mp = BoneAt(him, "skel_pelvis", khp), mh = BoneAt(him, "skel_head", khh);
    if (!kp || !kh || !khp) return g;
    if (!chain) base = mp;   // his pelvis stands in for the chain
    const Vec3f opening = HerOpening(her, hp);
    Vec3f lips, into;
    const Vec3f mouth = HerLips(her, hh, lips, into) ? lips : hh;
    if (pair < 0)
        pair = aimAt == kAimAtHead ? kPairChainMouth : aimAt == kAimAtHand ? kPairChainHand : aimAt == kAimAtPelvis ? kPairChainOpening
               : Dist(base, mouth) < Dist(base, opening) ? kPairChainMouth : kPairChainOpening;
    g.pair = pair, g.chain = chain, g.ok = true;
    const std::string his = chain ? "his chain" : "his pelvis (no chain)";
    if (pair == kPairChainMouth) g.base = base, g.target = mouth, g.what = his + " and her mouth";
    else if (pair == kPairChainHand) {
        bool kl = false, kf = false;
        const Vec3f hl = BoneAt(her, "skel_l_hand", kl), f21 = BoneAt(her, "skel_l_finger21", kf);
        g.base = base, g.target = kl ? (kf ? Mid(hl, f21) : hl) : opening, g.what = his + (kl ? " and her palm" : " and her opening (no hand)");
    } else if (pair == kPairMouthOpening) {
        Vec3f hisLips, in2;
        if (!khh) return Geom{};
        g.base = HerLips(him, mh, hisLips, in2) ? hisLips : mh, g.target = opening, g.what = "his mouth and her opening";
        g.chain = false;
    } else g.base = base, g.target = opening, g.what = his + " and her opening";
    return g;
}

// ---------------------------------------------------------------- the views (pure: the selftest gives fake bodies)
struct Cand {
    float az = 0, el = 0, dist = 0;   // the scene's frame (0 the heads' end, 90 the near side), degrees up, metres
    bool below = false;               // the from-below ring (el: the look's angle up)
    Vec3f pos;
    bool body = false, base = false, mid = false, target = false, tip = false;   // clear of the bodies; each line clear
    int level = 0;                    // 3 whole (his part, the middle, hers), 2 hers and the tip half, 1 hers alone, 0 none
    bool wall = false, wallKnown = false;
    float score = 0;                  // lower is better
};

// How far a point lies outside one capsule
float SegGap(const Vec3f& p, const BodySeg& s) {
    const float abx = s.b.x - s.a.x, aby = s.b.y - s.a.y, abz = s.b.z - s.a.z;
    const float apx = p.x - s.a.x, apy = p.y - s.a.y, apz = p.z - s.a.z;
    const float l2 = abx * abx + aby * aby + abz * abz;
    const float t = l2 > 1e-6f ? std::clamp((apx * abx + apy * aby + apz * abz) / l2, 0.0f, 1.0f) : 0.0f;
    const float dx = apx - abx * t, dy = apy - aby * t, dz = apz - abz * t;
    return std::sqrt(dx * dx + dy * dy + dz * dz) - s.r;
}

// A line of sight from `from` to `end` passes outside every capsule but the ones `end` lies on (its own body part): a
// hand, a forearm or a thigh in front of it blocks it all the way to the end
bool LineClear(const Vec3f& from, const Vec3f& end, const std::vector<BodySeg>& segs) {
    std::vector<const BodySeg*> judge;
    for (const BodySeg& s : segs)
        if (SegGap(end, s) > kOnBody) judge.push_back(&s);
    for (int i = 1; i <= 30; ++i) {
        const Vec3f p = Lerp(from, end, 0.98f * static_cast<float>(i) / 30.0f);
        for (const BodySeg* s : judge)
            if (SegGap(p, *s) < 0.0f) return false;
    }
    return true;
}

// What a view sees: 3 whole (his part, the middle, hers), 2 hers and the chain's tip half, 1 hers alone, 0 none (or the
// camera inside a body)
int LevelOf(bool body, bool base, bool mid, bool target, bool tip) {
    return !body || !target ? 0 : base && mid ? 3 : tip ? 2 : 1;
}

// The views round the pair, judged against the bodies, sorted: the most they see first, then by score. groundZ: the
// ground under the pair (NAN: no from-below ring)
std::vector<Cand> Places(const Vec3f& base, const Vec3f& target, const std::vector<BodySeg>& segs, float heading, float prefAz,
                         float prefEl, float groundZ) {
    std::vector<Cand> out;
    const Vec3f c = Mid(base, target), tip = Lerp(base, target, 0.75f);
    const float sep = Dist(base, target), d2r = 0.0174532925f, half = std::tan(kLens * 0.5f * d2r);
    Vec3f along{target.x - base.x, target.y - base.y, target.z - base.z};
    const float al = std::max(1e-4f, sep);
    along = {along.x / al, along.y / al, along.z / al};
    auto judge = [&](Cand q) {
        q.body = segs.empty() || BodyGap(q.pos, segs) >= kBodyGap;
        q.base = segs.empty() || LineClear(q.pos, base, segs);
        q.mid = segs.empty() || LineClear(q.pos, c, segs);
        q.target = segs.empty() || LineClear(q.pos, target, segs);
        q.tip = segs.empty() || LineClear(q.pos, tip, segs);
        q.level = LevelOf(q.body, q.base, q.mid, q.target, q.tip);
        const float diff = std::fabs(std::fmod(q.az - prefAz + 540.0f, 360.0f) - 180.0f);
        const float dd = Dist(q.pos, c);
        const Vec3f v{(c.x - q.pos.x) / dd, (c.y - q.pos.y) / dd, (c.z - q.pos.z) / dd};
        const float dot = std::fabs(v.x * along.x + v.y * along.y + v.z * along.z);   // 1: along the pair's line
        const float distCost = q.dist == 1.1f ? 0.0f : q.dist == 1.4f ? 0.15f : 0.3f;
        q.score = diff / 180.0f + std::fabs(q.el - prefEl) / 90.0f + distCost + dot * 0.5f + (q.below ? 0.1f : 0.0f);
        out.push_back(q);
    };
    for (float d : {1.1f, 1.4f, 0.8f}) {
        if ((sep * 0.5f + 0.12f) / half > d) continue;   // both ends would not fit the lens
        for (float el : {0.0f, 8.0f, 25.0f, 45.0f})
            for (int k = 0; k < 12; ++k) {
                Cand q;
                q.az = 30.0f * static_cast<float>(k), q.el = el, q.dist = d;
                const float h = (heading + q.az - 90.0f) * d2r, ce = std::cos(el * d2r), se = std::sin(el * d2r);
                q.pos = {c.x + d * ce * std::sin(h), c.y - d * ce * std::cos(h), c.z + d * se};
                judge(q);
            }
        // from below: 0.2 m over the ground, d away across the ground, looking up at the pair
        if (!std::isnan(groundZ) && c.z - groundZ > 0.35f)
            for (int k = 0; k < 12; ++k) {
                Cand q;
                q.az = 30.0f * static_cast<float>(k), q.dist = d, q.below = true;
                const float h = (heading + q.az - 90.0f) * d2r;
                q.pos = {c.x + d * std::sin(h), c.y - d * std::cos(h), groundZ + kBelow};
                q.el = -std::atan2(c.z - q.pos.z, d) / d2r;   // looking up: below the pair
                judge(q);
            }
    }
    std::stable_sort(out.begin(), out.end(), [](const Cand& a, const Cand& b) {
        if (a.level != b.level) return a.level > b.level;
        return a.score < b.score;
    });
    return out;
}

// The best view that sees something of the pair: the first of Places that `walled` (a wall, a window, a prop) does not
// block; the walls asked in order until one passes (at most `asks`). -1: none
template <class Walled>
int Choose(std::vector<Cand>& places, Walled walled, int asks = 16) {
    for (std::size_t i = 0; i < places.size() && asks > 0; ++i) {
        Cand& q = places[i];
        if (q.level == 0) return -1;   // sorted: none further sees her part
        q.wall = walled(q.pos), q.wallKnown = true, --asks;
        if (!q.wall) return static_cast<int>(i);
    }
    return -1;
}

const char* LevelText(int level) {
    return level >= 3 ? "whole" : level == 2 ? "partial (her part and the chain's tip half)" : level == 1 ? "partial (her part only)" : "none";
}

// ---------------------------------------------------------------- the state
struct Cut {
    bool on = false;
    DWORD at = 0;
    Cand view;
};
struct State {
    Vec3f base, target;       // followed slowly (ContactFollow)
    bool have = false;
    Geom last;
    int scene = -1;
    DWORD sceneAt = 0;
    int pairIdx = 0;          // the scene's pairs, one after the other, cut by cut
    Cut cut;
    int normals = 0;          // the Director's own cuts since the last contact cut
    DWORD lastNormalAt = 0;   // that cut's start (a new one counted once)
    bool saidWhy = false;     // once a scene: why no contact cut
    bool hold = false;        // `contact hold`
    int holdIdx = -1;         // the view held
    int bestIdx = -1;         // the view the hold picked
    int shotFrames = -1;      // `contact shot`: frames until "ready" (-1: none asked)
    float shotAt = -1.0f;     // `contact shot at <phase>` (1.3.4): "ready" once the scene's phase crosses it (-1: at once)
    float shotPrev = -1.0f;   // the phase seen last while waiting for it
    std::vector<Cand> held;   // the views weighed for the hold
};
State g_s;

int PairNow() {
    const std::vector<int> pairs = ScenePairs();
    return pairs[static_cast<std::size_t>(g_s.pairIdx) % pairs.size()];
}

// The scene's preferred side: its `shot = ... contact` line (mirrored as its shots are), else the near side, 10 up
void Preferred(float& az, float& el) {
    az = 90.0f, el = 10.0f;
    if (g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size())) return;
    for (const SceneShot& sh : g_hcScenes[g_hc.scene].shots)
        if (sh.look == 4) {
            az = sh.angle, el = sh.pitch;
            break;
        }
    if (g_sceneShot.scene == g_hc.scene && g_sceneShot.mirror == 1) az = std::fmod(360.0f - az, 360.0f);
}

// A wall, a window or a prop between a view and the pair. (the performance review, 7) The props near the pair are read
// once per weighing (Boxes: the object pool scanned once, 2.6 m round them), not once per view asked
std::vector<ObjBox> Boxes(const Vec3f& c) { return NearbyBoxes(c, 2.6f); }
bool Walled(const Vec3f& pos, const Vec3f& c, const std::vector<ObjBox>& boxes) {
    return WallBetween(pos) || SightBlocked(pos, c, boxes);
}

float Ground() {
    Vec3f me;
    float h = 0.0f;
    return PosOf(PlayerPed(), me, h) ? me.z - 1.0f : NAN;   // a ped's place is about 1 m over the ground it stands on
}

std::vector<Cand> Weigh() {
    float az = 90.0f, el = 10.0f;
    Preferred(az, el);
    const std::vector<BodySeg> segs = PairBodies();
    return Places(g_s.base, g_s.target, segs, g_camS.heading, az, el, Ground());
}

void Log1(const char* head, int i, int n, const Cand& q) {
    Log("contact: %s %d/%d: %s; %.0f degrees round (the scene's frame), %s%.0f, %.2f m: camera clear of the bodies %s, lines to "
        "his part %s, the middle %s, her part %s, the chain's tip half %s; wall or prop %s",
        head, i + 1, n, LevelText(q.level), q.az, q.below ? "from below, looking up " : "up ", q.below ? -q.el : q.el, q.dist,
        q.body ? "yes" : "no", q.base ? "clear" : "blocked", q.mid ? "clear" : "blocked", q.target ? "clear" : "blocked",
        q.tip ? "clear" : "blocked", !q.wallKnown ? "not asked" : q.wall ? "in the way" : "none");
}

// A new scene: the state afresh
void SceneCheck() {
    if (g_s.scene == g_hc.scene && g_s.sceneAt == g_hc.startedAt) return;
    const bool hold = g_s.hold;
    g_s = State{};
    g_s.scene = g_hc.scene, g_s.sceneAt = g_hc.startedAt;
    g_s.hold = hold;   // a hold asked for stays over a change of position
}

}  // namespace contact

// CamTick (core_camera.inl): the pair read and followed as slowly as the faces (k: the follow's step this frame)
void ContactFollow(float k) {
    using namespace contact;
    SceneCheck();
    // (the performance review, 6) read only when a contact shot can use it: the Director with Contact shots on, a hold,
    // or a contact cut running (12-20 natives a frame otherwise spent for nothing)
    if (!(g_s.hold || g_s.cut.on || (g_camMode == 6 && g_contactShots > 0))) return;
    const Geom g = Read(PairNow());
    if (!g.ok) return;
    if (!g_s.have || g.pair != g_s.last.pair) g_s.base = g.base, g_s.target = g.target, g_s.have = true;   // a new pair: at once
    g_s.last = g;
    auto follow = [k](Vec3f& v, const Vec3f& t) { v.x += (t.x - v.x) * k, v.y += (t.y - v.y) * k, v.z += (t.z - v.z) * k; };
    follow(g_s.base, g.base);
    follow(g_s.target, g.target);
    g_camS.contact = Mid(g_s.base, g_s.target), g_camS.haveContact = true;
}

bool ContactHeld() { return contact::g_s.hold; }

namespace contact {
// The camera's place for a view now: round the pair's middle as it moves, pushing in 6 % over a cut (u)
void ViewAt(const Cand& q, float u, Vec3f& pos, Vec3f& look, float& fov) {
    const Vec3f c = Mid(g_s.base, g_s.target);
    const float d2r = 0.0174532925f, d = q.dist * (1.0f - 0.06f * u);
    const float h = (g_camS.heading + q.az - 90.0f) * d2r;
    if (q.below) {
        pos = {c.x + d * std::sin(h), c.y - d * std::cos(h), q.pos.z};
    } else {
        const float ce = std::cos(q.el * d2r), se = std::sin(q.el * d2r);
        pos = {c.x + d * ce * std::sin(h), c.y - d * ce * std::cos(h), c.z + d * se};
    }
    look = c;
    fov = kLens;
}
}  // namespace contact

namespace contact {
// Did a loop's phase cross p going from prev to cur (0 to 1, wrapping at the loop's end: 0.95 to 0.05 crosses 0.0 and 0.97)?
bool PhaseCrossed(float prev, float cur, float p) {
    return prev <= cur ? (prev < p && p <= cur) : (p > prev || p <= cur);
}
// `contact shot at <phase>`: true once the phase has crossed the asked one since the last call (wrapping at the loop's
// end); no phase asked: at once
bool ShotPhaseCrossed(float cur) {
    if (g_s.shotAt < 0.0f) return true;
    const float prev = g_s.shotPrev;
    g_s.shotPrev = cur;
    if (prev < 0.0f || cur < 0.0f) return false;
    return PhaseCrossed(prev, cur, g_s.shotAt);
}
}  // namespace contact

// The Director's case (core_camera.inl): the held view, a contact cut running, or one taking the slot of the Director's
// next cut. false: the Director's own
bool ContactDirectorView(DWORD now, Vec3f& pos, Vec3f& look, float& fov) {
    using namespace contact;
    SceneCheck();
    if (!g_s.have) return false;
    if (g_s.hold) {
        if (g_s.holdIdx < 0 || g_s.holdIdx >= static_cast<int>(g_s.held.size())) return false;
        const Cand& q = g_s.held[static_cast<std::size_t>(g_s.holdIdx)];
        ViewAt(q, 0.0f, pos, look, fov);
        // `contact shot`: two frames after the cut, no push-in; `contact shot at <phase>`: then once the scene's phase crosses
        // the value (before / after pictures of the same stroke)
        if (g_s.shotFrames > 1) --g_s.shotFrames;
        else if (g_s.shotFrames == 1 && ShotPhaseCrossed(g_hc.phase)) {
            g_s.shotFrames = -1;
            char at[32] = "";
            if (g_s.shotAt >= 0.0f) std::snprintf(at, sizeof at, ", at phase %.2f", g_hc.phase);
            g_s.shotAt = -1.0f;
            Log("contact: ready for the picture: view %d/%zu, %s (%s), %.0f degrees round, %.2f m%s", g_s.holdIdx + 1, g_s.held.size(),
                LevelText(q.level), g_s.last.what.c_str(), q.az, q.dist, at);
        }
        return true;
    }
    if (g_s.cut.on) {
        const float u = std::clamp((now - g_s.cut.at) / (1000.0f * kHoldSecs), 0.0f, 1.0f);
        if (u < 1.0f) {
            ViewAt(g_s.cut.view, u * u * (3.0f - 2.0f * u), pos, look, fov);
            return true;
        }
        g_s.cut.on = false;   // over: the Director's own cut comes (its timer ran out meanwhile)
        ++g_s.pairIdx;        // the next of the scene's pairs at the next contact cut
        return false;
    }
    if (g_contactShots <= 0) return false;
    // the Director's own cut: counted once when it starts; its slot taken when it has run its time
    const bool scene = SceneShots() != nullptr;
    const DWORD at = scene ? g_sceneShot.at : g_camDir.at;
    const float secs = scene ? g_sceneShot.hold : g_camDir.secs;
    const bool running = scene ? g_sceneShot.idx >= 0 : g_camDir.step >= 0;
    if (!running) return false;
    if (at != g_s.lastNormalAt) g_s.lastNormalAt = at, ++g_s.normals;
    if (now - at < static_cast<DWORD>(secs * 1000.0f)) return false;
    if (g_s.normals < (g_contactShots >= 2 ? 1 : 3)) return false;
    std::vector<Cand> places = Weigh();
    const Vec3f c = Mid(g_s.base, g_s.target);
    const std::vector<ObjBox> boxes = Boxes(c);
    const int best = Choose(places, [&c, &boxes](const Vec3f& p) { return Walled(p, c, boxes); });
    g_s.normals = 0;
    if (best < 0) {
        if (!g_s.saidWhy) {
            g_s.saidWhy = true;
            const bool any = !places.empty() && places[0].level > 0;
            Log("contact: no contact shot in this scene now: %s (%s): the Director's own shots", any
                ? "every view that sees her part has a wall, a window or a prop in the way" : "no view sees her part past the bodies",
                g_s.last.what.c_str());
        }
        ++g_s.pairIdx;
        return false;
    }
    g_s.cut = {true, now, places[static_cast<std::size_t>(best)]};
    Log("contact: a contact shot, %s (%s): %.0f degrees round, %s%.0f, %.2f m", LevelText(g_s.cut.view.level), g_s.last.what.c_str(),
        g_s.cut.view.az, g_s.cut.view.below ? "from below " : "up ", g_s.cut.view.below ? -g_s.cut.view.el : g_s.cut.view.el,
        g_s.cut.view.dist);
    ViewAt(g_s.cut.view, 0.0f, pos, look, fov);
    return true;
}

// `contact [hold [k] | next | shot | off]`
void Cmd_contact(std::string, std::string arg, std::string) {
    using namespace contact;
    std::istringstream is(Lower(Trim(arg)));
    std::string a;
    int k = 0;
    float at = -1.0f;   // `contact shot at <phase>` (1.3.4)
    is >> a;
    if (a == "shot") {
        std::string w;
        if (is >> w) {
            if (w != "at" || !(is >> at) || !(at >= 0.0f && at < 1.0f)) { Log("contact: contact shot [at <phase 0 to 1>]"); return; }
        }
    } else is >> k;
    if (a == "off") {
        g_s.hold = false, g_s.holdIdx = -1, g_s.held.clear(), g_s.shotFrames = -1, g_s.shotAt = -1.0f;
        Log("contact: off (the camera's own view again)");
        return;
    }
    if (!HcActive()) { Log("contact: not now (no scene plays)"); return; }
    SceneCheck();
    const Geom g = Read(PairNow());
    if (!g.ok) { Log("contact: not now (the pair's bones are not read)"); return; }
    g_s.base = g.base, g_s.target = g.target, g_s.have = true, g_s.last = g;
    g_camS.contact = Mid(g.base, g.target), g_camS.haveContact = true;
    if (a.empty()) {
        Log("contact: %s; his part to hers %.2f m; the scene's pairs %zu; Contact shots %s; %s", g.what.c_str(), Dist(g.base, g.target),
            ScenePairs().size(), g_contactShots == 0 ? "off" : g_contactShots == 1 ? "sometimes" : "often", g_s.hold ? "held" : "not held");
        return;
    }
    if (a != "hold" && a != "next" && a != "shot") { Log("contact: contact [hold [k] | next | shot [at <phase>] | off]"); return; }
    if (HcInCar()) {
        // the cabin's views only: the first that sees both ends, else skipped
        Vec3f c;
        float h = 0.0f;
        if (!PosOf(g_carScene.veh, c, h)) { Log("contact: not now (the car is not read)"); return; }
        const std::vector<BodySeg> segs = PairBodies();
        for (int v = 1; v <= 3; ++v) {
            Vec3f eyeRel, lookRel;
            float fov = 60.0f;
            CarCamView(v, g_carScene, eyeRel, lookRel, fov);
            const Vec3f eye = FromCarAxes(g_carScene.veh, eyeRel, c, h);
            const bool b = LineClear(eye, g.base, segs), t = LineClear(eye, g.target, segs);
            Log("contact: cabin view %d (%s): line to his part %s, line to her part %s", v, CarCamName(v), b ? "clear" : "blocked",
                t ? "clear" : "blocked");
            if (b && t) {
                g_hcCarView = v, g_carScene.cam = v;
                Log("contact: holding cabin view %d (%s)%s", v, CarCamName(v), a == "shot" ? "; ready for the picture" : "");
                return;
            }
        }
        Log("contact: no clear view (a car scene: no cabin view sees both %s): skipped", g.what.c_str());
        return;
    }
    if (a == "next" && g_s.hold && !g_s.held.empty()) {   // the next view, clear or not (its wall asked now)
        const int n = static_cast<int>(g_s.held.size());
        g_s.holdIdx = (g_s.holdIdx + 1) % n;
        Cand& q = g_s.held[static_cast<std::size_t>(g_s.holdIdx)];
        if (!q.wallKnown) q.wall = Walled(q.pos, Mid(g.base, g.target), Boxes(Mid(g.base, g.target))), q.wallKnown = true;
        Log1("holding", g_s.holdIdx, n, q);
        Log("contact: the hold picks view %d/%d", g_s.bestIdx + 1, n);
        return;
    }
    g_s.held = Weigh();
    const Vec3f mid = Mid(g.base, g.target);
    const std::vector<ObjBox> boxes = Boxes(mid);
    const int best = Choose(g_s.held, [&mid, &boxes](const Vec3f& p) { return Walled(p, mid, boxes); });
    const int n = static_cast<int>(g_s.held.size());
    int counts[4] = {0, 0, 0, 0};
    for (const Cand& q : g_s.held) ++counts[std::clamp(q.level, 0, 3)];
    for (int i = 0; i < n && i < kLogged; ++i) Log1("view", i, n, g_s.held[static_cast<std::size_t>(i)]);
    Log("contact: %d views weighed (%s): %d whole, %d partial with the tip half, %d her part only, %d none", n, g.what.c_str(), counts[3],
        counts[2], counts[1], counts[0]);
    g_s.hold = true;
    g_s.bestIdx = best;
    g_s.holdIdx = a == "hold" && k >= 1 && k <= n ? k - 1 : best >= 0 ? best : 0;
    g_s.shotFrames = a == "shot" ? 2 : -1;
    g_s.shotAt = a == "shot" ? at : -1.0f, g_s.shotPrev = -1.0f;
    if (at >= 0.0f) Log("contact: the picture waits for phase %.2f of the loop", at);
    const Cand& q = g_s.held[static_cast<std::size_t>(g_s.holdIdx)];
    if (best < 0 && !(a == "hold" && k >= 1))
        Log("contact: no clear view (%s): held on view 1/%d (`contact next` steps, `contact hold <k>` holds one)", g.what.c_str(), n);
    else
        Log("contact: holding view %d/%d, %s (%s): %.0f degrees round, %s%.0f, %.2f m; the hold picks view %d", g_s.holdIdx + 1, n,
            LevelText(q.level), g.what.c_str(), q.az, q.below ? "from below " : "up ", q.below ? -q.el : q.el, q.dist, best + 1);
}
HC_COMMAND("contact", "contact [hold [k] | next | shot [at <phase>] | off]: a contact shot held (his part and hers in view), the views weighed in the log", Cmd_contact)
