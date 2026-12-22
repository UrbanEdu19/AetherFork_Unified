// Part of hotcofvie_core.cpp: "Aim" (hot coffee page, on by default): while a scene plays, the male genitals point
// forward instead of hanging, restored when it ends.
//
// What it changes (found 2026-12-10 with the user, by measuring MH_C_Penis01 -> MH_C_PenisTip in a scene): the game's
// spring physics owns that chain (animation tracks, the rest pose and the link strengths do not move it). Its rig has
// joints for the chain's bodies P01 and P02, each a header {(i << 16) | 2, 0, 0, bone hash} {bone hash, 0, 0, 0}, then
// at +0x20 a frame quaternion and at +0x30 four cos/sin limit pairs (min a, min b, max a, max b): axis a swings the
// chain sideways, axis b forward and back; gravity holds the chain at the low end of b. Both frames turned 80 degrees
// about their z, a sideways range of +-5 and a forward range of +25..+35 degrees hold it about 62 degrees forward of
// straight down, steady in the scene's motion. More does not hold: past about 120 degrees of turn and range in all
// the physics wraps round (the chain falls back to hanging), and both frames at 90 degrees broke the chain's
// transforms (it recovered as soon as the values went back). So the values stay well inside.
//
// The angle (2026-12-12, StandingDoggy1, Jason upright, frames at 80): the forward range's window sets it, live. Its
// low end at -60 held the chain 22 degrees forward of straight down, -20: 29, +10: 41, +35: 59 (the game's own values:
// 6, hanging). So the Aim angle option moves a 4-degree window between -60 and +31 while the scene plays; "rises with
// pleasure" follows the scene's pleasure; "toward the partner" (the owner, 2026-12-12: "it should point wherever the
// partner's pelvis is in the animation") aims it, ten times a second, at the nearer of her pelvis and her head: that
// direction as an angle in his body's front plane (from straight down his spine toward his front), turned into the
// window by the measured curve, corrected slowly by where the chain really points.
//
// How: the rig lives in the title heap. On a scene start a worker thread (never the tick: a long search in the tick
// stalls the game) searches the heap for the joint headers; the tick writes the new values (the old ones kept) and
// puts them back at the end, on a core reload, and when Aim is turned off. Every write first checks the header is
// still there. A watchdog puts the values back if the chain's tip leaves the area round his pelvis.

//
// (2026-12-14) The new way, used whenever the host has the game's pose pass hooked (VISE 0.6 and later; core_pose.inl):
// right after the game has posed him, the chain's base is turned so the chain points where Aim wants, every frame, in
// any direction of his front (25 to 160 degrees from straight down, 35 to a side), eased in and out. Nothing of the
// physics is changed and nothing is searched for. The spring way above stays for hosts without the hook (`aimway`).
// The idea of posing after the pass: VISF by fxceless (see CREDITS); the code is ours.

bool g_hcAim = true;
HC_OPTION("aim", g_hcAim)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_aimSprings = false;   // aimway springs: the old way even with the pass hooked (comparisons)
// per cent of the model's own, while raised (the pose way only). 110 by default (the owner, 2026-12-15: "an overall
// 10% increase for current build"); an options file that already has aimlength / aimgirth keeps its own
int g_hcAimLength = 110, g_hcAimGirth = 110;
HC_OPTION("aimlength", g_hcAimLength)   // saved in hotcoffee_options.ini (core_frame.inl)
HC_OPTION("aimgirth", g_hcAimGirth)   // saved in hotcoffee_options.ini (core_frame.inl)
int g_hcAimDepth = 6;   // (1.3.1) cm past her opening (or lips) the chain's tip is aimed at: 0 the opening itself
HC_OPTION("aimdepth", g_hcAimDepth)   // saved in hotcoffee_options.ini (core_frame.inl)
int g_hcAimAngle = 0;   // kAimAngles
HC_OPTION("aimangle", g_hcAimAngle)   // saved in hotcoffee_options.ini (core_frame.inl)
enum { kAimToward, kAimLow, kAimMedium, kAimHigh, kAimPleasure };
const std::vector<std::string> kAimAngles{"Toward the partner", "Low", "Medium", "High", "Rises with pleasure"};
float g_aimTest = -1.0f;      // aimlevel: a level 0..1 for tests (< 0: the option's)
bool g_aimTestToward = false; // aimlevel toward: toward the other story character, without a scene
PedKey g_aimPreviewPed{};
DWORD g_aimPreviewUntil = 0;

namespace aim {

constexpr std::uint32_t kP01 = 0xF5436868, kP02 = 0x0A25922C;  // joaat("mh_c_penis01"), joaat("mh_c_penis02")
constexpr float kFrameDeg = 80.0f;
float g_frameDeg[2] = {kFrameDeg, kFrameDeg};   // P01's and P02's frames (aimframe: tests)
constexpr float kSideDeg = 5.0f;                                 // the sideways range: +-5
constexpr float kWindowDeg = 4.0f;                               // the forward range's width
constexpr float kLowMin = -60.0f, kLowMax = 31.0f;               // its low end: Low .. High

float g_towardLevel = 1.0f;   // Track's latest

bool Toward() { return g_aimTestToward || (g_aimTest < 0.0f && g_hcAimAngle == kAimToward); }

// 0 (low) .. 1 (high): the option's, or the test's
float Level() {
    if (g_aimTest >= 0.0f) return std::min(g_aimTest, 1.0f);
    if (Toward()) return g_towardLevel;
    switch (g_hcAimAngle) {
    case kAimLow: return 0.0f;
    case kAimMedium: return 0.77f;   // a low end of +10: about 41 degrees
    case kAimPleasure: return std::clamp(g_hc.pleasure / 100.0f, 0.0f, 1.0f);
    default: return 1.0f;
    }
}

// The measured curve (Jason standing): the level for an angle from straight down (24 .. 68 degrees), and back
constexpr float kCurveDeg[4] = {24.0f, 34.0f, 45.0f, 68.0f}, kCurveLevel[4] = {0.0f, 0.33f, 0.66f, 1.0f};
float AngleFor(float level) {
    if (level <= 0.0f) return kCurveDeg[0];
    for (int i = 1; i < 4; ++i)
        if (level <= kCurveLevel[i])
            return kCurveDeg[i - 1] + (kCurveDeg[i] - kCurveDeg[i - 1]) * (level - kCurveLevel[i - 1]) / (kCurveLevel[i] - kCurveLevel[i - 1]);
    return kCurveDeg[3];
}
float LevelFor(float deg) {
    if (deg <= kCurveDeg[0]) return 0.0f;
    for (int i = 1; i < 4; ++i)
        if (deg <= kCurveDeg[i])
            return kCurveLevel[i - 1] + (kCurveLevel[i] - kCurveLevel[i - 1]) * (deg - kCurveDeg[i - 1]) / (kCurveDeg[i] - kCurveDeg[i - 1]);
    return 1.0f;
}

// "Toward the partner": his body's frame (up his spine, his front through the chain's base), and the angles of the
// chain (base -> tip) and of the target (base -> the nearer of her pelvis and head) in its front plane
struct AimView {
    float chain = 0.0f, target = 0.0f, dist = 0.0f;
    bool head = false, haveTarget = false;
};
bool g_measureLog = false;   // aimmeasure: the next Measure logs its vectors
bool Measure(AimView& v) {
    PedKey a = PlayerPed(), b;
    if (HcActive()) b = g_hc.partner;
    else {
        bool story = false;
        b = Partner(story);
    }
    bool ok = false;
    PedKey him = a, her = b;
    BoneAt(a, "mh_c_penisbase", ok);
    if (!ok) {
        him = b, her = a;
        BoneAt(b, "mh_c_penisbase", ok);
        if (!ok) return false;
    }
    bool k[7] = {};
    Vec3f base = BoneAt(him, "mh_c_penisbase", k[0]), tip = BoneAt(him, "mh_c_penistip", k[1]), pel = BoneAt(him, "skel_pelvis", k[2]),
          spine = BoneAt(him, "skel_spine2", k[3]), hp, hh;
    for (int i = 0; i < 4; ++i)
        if (!k[i]) return false;
    if (her.first) hp = BoneAt(her, "skel_pelvis", k[4]), hh = BoneAt(her, "skel_head", k[5]);
    v.haveTarget = her.first && k[4] && k[5];
    auto sub = [](const Vec3f& p, const Vec3f& q) { return Vec3f{p.x - q.x, p.y - q.y, p.z - q.z}; };
    auto dot = [](const Vec3f& p, const Vec3f& q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
    Vec3f up = sub(spine, pel);
    float n = std::sqrt(dot(up, up));
    if (n < 0.05f) return false;
    up = {up.x / n, up.y / n, up.z / n};
    Vec3f fw = sub(base, pel);
    float u = dot(fw, up);
    fw = {fw.x - up.x * u, fw.y - up.y * u, fw.z - up.z * u};
    n = std::sqrt(dot(fw, fw));
    if (n < 0.02f) return false;
    fw = {fw.x / n, fw.y / n, fw.z / n};
    auto angle = [&](const Vec3f& d) { return std::atan2(dot(d, fw), -dot(d, up)) / 0.0174532925f; };
    Vec3f toP = sub(hp, base), toH = sub(hh, base);
    v.head = dot(toH, toH) < dot(toP, toP);
    Vec3f t = v.head ? toH : toP;
    v.dist = std::sqrt(dot(t, t));
    v.chain = angle(sub(tip, base));
    v.target = v.haveTarget ? angle(t) : v.chain;
    if (g_measureLog) {
        g_measureLog = false;
        Vec3f c = sub(tip, base), bp = sub(base, pel), sp = sub(spine, pel);
        // the hips' frame from the thighs: across (left -> right), up (as above), front = up x across... the chain and
        // the base in it (front, right, up; cm)
        bool kl = false, kr = false;
        Vec3f tl = BoneAt(him, "skel_l_thigh", kl), tr = BoneAt(him, "skel_r_thigh", kr);
        if (kl && kr) {
            Vec3f ac = sub(tr, tl);
            float an = std::sqrt(dot(ac, ac));
            if (an > 0.05f) {
                ac = {ac.x / an, ac.y / an, ac.z / an};
                Vec3f hf{up.y * ac.z - up.z * ac.y, up.z * ac.x - up.x * ac.z, up.x * ac.y - up.y * ac.x};   // up x right = front?
                Log("aimmeasure hips: thighs %.0f cm apart; chain front %.1f right %.1f up %.1f; base front %.1f right %.1f up %.1f; "
                    "front from the thighs vs from the base: %.0f degrees apart",
                    an * 100, dot(c, hf) * 100, dot(c, ac) * 100, dot(c, up) * 100, dot(bp, hf) * 100, dot(bp, ac) * 100, dot(bp, up) * 100,
                    std::acos(std::clamp(dot(hf, fw), -1.0f, 1.0f)) / 0.0174532925f);
            }
        }
        Log("aimmeasure: up %.2f %.2f %.2f, front %.2f %.2f %.2f; base-pelvis %.3f %.3f %.3f, spine2-pelvis %.3f %.3f %.3f; chain %.3f %.3f %.3f "
            "(%.0f degrees); target %.3f %.3f %.3f (%.0f)",
            up.x, up.y, up.z, fw.x, fw.y, fw.z, bp.x, bp.y, bp.z, sp.x, sp.y, sp.z, c.x, c.y, c.z, v.chain, t.x, t.y, t.z, v.target);
    }
    return std::isfinite(v.chain) && std::isfinite(v.target);
}

// Ten times a second while aiming toward the partner: the level from the target's angle, plus a slow correction
// from where the chain points (it sags with gravity in some poses); held where it was when a bone is missing.

void Track(DWORD now) {
    static float corr = 0.0f;
    static DWORD logAt = 0;
    AimView v;
    if (!Measure(v) || !v.haveTarget) return;
    float want = std::clamp(v.target, kCurveDeg[0], kCurveDeg[3]);
    float base = LevelFor(want);
    float err = want - v.chain;
    float lvl = std::clamp(base + corr, 0.0f, 1.0f);
    // no wind-up against an end
    if (!((lvl >= 1.0f && err > 0.0f) || (lvl <= 0.0f && err < 0.0f))) corr = std::clamp(corr + 0.08f * err / 44.0f, -0.35f, 0.35f);
    g_towardLevel = std::clamp(base + corr, 0.0f, 1.0f);
    if (now - logAt > 2000) {
        logAt = now;
        Log("aim: toward her %s (%.2f m): target %.0f, the chain %.0f degrees from straight down; level %.2f (correction %+.2f)",
            v.head ? "head" : "pelvis", v.dist, v.target, v.chain, g_towardLevel, corr);
    }
}

float WindowLow(float level) { return kLowMin + (kLowMax - kLowMin) * level; }

struct Joint {
    std::uintptr_t at;           // the header
    std::uint32_t bone;
    std::uint8_t saved[0x30];    // the frame and the limits before
    bool changed = false;
};

std::mutex g_mutex;
std::vector<Joint> g_found;          // from the worker
std::atomic<int> g_scan{0};          // 0 idle, 1 searching, 2 done
std::atomic<bool> g_cancel{false};
std::thread g_worker;
std::vector<Joint> g_joints;         // in use by the tick
bool g_applied = false, g_broken = false;
DWORD g_checkAt = 0;
float g_written = 0.0f, g_logged = -1000.0f;  // the forward window's low end written, and last logged
DWORD g_levelAt = 0;
DWORD g_testAt = 0;      // aimlevel: when the test began (a fresh search for it)
DWORD g_scannedFor = 0;  // the scene (its start) or test the joints in g_joints were found for

bool HeaderAt(std::uintptr_t a, std::uint32_t bone) {
    std::uint32_t h[8];
    return ReadOk(reinterpret_cast<const void*>(a), h, sizeof(h)) && (h[0] & 0xFFFF) == 2 && h[1] == 0 && h[2] == 0 && h[3] == bone &&
           h[4] == bone && h[5] == 0 && h[6] == 0 && h[7] == 0;
}

// One region, guarded: the game can release memory while it is read.
int ScanRegion(const std::uint8_t* p, std::size_t n, std::uintptr_t* out, std::uint32_t* bones, int room) {
    int k = 0;
    __try {
        for (std::size_t i = 12; i + 32 <= n && k < room; i += 4) {
            std::uint32_t v = *reinterpret_cast<const std::uint32_t*>(p + i);
            if (v != kP01 && v != kP02) continue;
            const std::uint32_t* h = reinterpret_cast<const std::uint32_t*>(p + i - 12);
            if ((h[0] & 0xFFFF) == 2 && h[1] == 0 && h[2] == 0 && h[4] == v && h[5] == 0 && h[6] == 0 && h[7] == 0) {
                out[k] = reinterpret_cast<std::uintptr_t>(h);
                bones[k] = v;
                ++k;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return k;
}

void ScanHeap() {
    std::vector<Joint> found;
    MEMORY_BASIC_INFORMATION m{};
    for (std::uintptr_t a = 0x2000000000ull; a < 0x4000000000ull && !g_cancel;) {
        if (!VirtualQuery(reinterpret_cast<const void*>(a), &m, sizeof(m))) break;
        std::uintptr_t next = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (m.State == MEM_COMMIT && m.Protect == PAGE_READWRITE && m.RegionSize < (1ull << 32)) {
            std::uintptr_t out[16];
            std::uint32_t bones[16];
            int k = ScanRegion(static_cast<const std::uint8_t*>(m.BaseAddress), m.RegionSize, out, bones, 16);
            for (int i = 0; i < k && found.size() < 16; ++i) found.push_back({out[i], bones[i], {}, false});
        }
        a = next > a ? next : a + 0x1000;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    g_found = std::move(found);
    g_scan = 2;
}

void StartScan() {
    if (g_scan == 1) return;
    if (g_worker.joinable()) g_worker.join();
    g_scan = 1;
    g_cancel = false;
    g_worker = std::thread(ScanHeap);
}

bool WriteGuarded(std::uintptr_t a, const void* src, std::size_t n) {
    __try {
        std::memcpy(reinterpret_cast<void*>(a), src, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Limits(float lo, float out[8]) {
    const float deg[4] = {-kSideDeg, lo, kSideDeg, lo + kWindowDeg};   // min a, min b, max a, max b
    for (int i = 0; i < 4; ++i) out[2 * i] = std::cos(deg[i] * 0.0174532925f), out[2 * i + 1] = std::sin(deg[i] * 0.0174532925f);
}

// The angle changed (the option, the pleasure): the limits only, on the joints set
void SetAngle(float lo) {
    float limits[8];
    Limits(lo, limits);
    for (Joint& j : g_joints)
        if (j.changed && HeaderAt(j.at, j.bone)) WriteGuarded(j.at + 0x30, limits, sizeof(limits));
    g_written = lo;
    if (std::fabs(lo - g_logged) >= 15.0f) {
        g_logged = lo;
        Log("aim: angle %.0f (the forward range %.0f..%.0f degrees)", Level() * 100.0f, lo, lo + kWindowDeg);
    }
}

// A joint's frame: its turn about z (P01: the header's index 1, P02: 2)
void Frame(const Joint& j, float out[4]) {
    std::uint32_t h0 = 0;
    ReadOk(reinterpret_cast<const void*>(j.at), &h0, sizeof(h0));
    float deg = g_frameDeg[(h0 >> 16) == 2 ? 1 : 0];
    out[0] = out[1] = 0.0f, out[2] = std::sin(deg * 0.0087266463f), out[3] = std::cos(deg * 0.0087266463f);
}

// aimframe: the frames on the joints set, live
void SetFrames() {
    for (Joint& j : g_joints)
        if (j.changed && HeaderAt(j.at, j.bone)) {
            float f[4];
            Frame(j, f);
            WriteGuarded(j.at + 0x20, f, sizeof(f));
        }
    Log("aim: frames P01 %.0f, P02 %.0f degrees", g_frameDeg[0], g_frameDeg[1]);
}

// Set with the window at the top, then picked up: down to the lowest a step at a time and up to the level (AimTick).
// Set straight to the top the chain stays hanging (2026-12-12: 24 degrees at level 100); a climb from the lowest at
// the scene's start did not lift it either (all 16 bed scenes), the pick-up did every time.
constexpr float kStepDeg = 16.0f;   // the window's most per 0.1 s
// Picked up again: a replay of the clip can set the chain hanging while the window stays high, and from hanging a
// window far above leaves it down (2026-12-12, Missionary1: 54 degrees for 6 s, then 3 after a replay; a jump to the
// lowest window, or a window kept close above the chain, did not bring it back). Taken down to the lowest a step at a
// time and up again, the window picks it up on the way (as in the tests: 20 -> 58 degrees). Done when the chain stays
// well below the window's angle (the standing curve) for half a second.
bool g_reseat = false;
DWORD g_reseatAt = 0, g_lowSince = 0;

void Apply() {
    float lo = WindowLow(1.0f), limits[8];
    g_reseat = true;   // the pick-up at once (below)
    g_reseatAt = GetTickCount();
    Limits(lo, limits);
    g_written = g_logged = lo;
    int n = 0;
    for (Joint& j : g_joints) {
        if (!HeaderAt(j.at, j.bone) || !ReadOk(reinterpret_cast<const void*>(j.at + 0x20), j.saved, sizeof(j.saved))) continue;
        float frame[4];
        Frame(j, frame);
        if (WriteGuarded(j.at + 0x30, limits, sizeof(limits)) && WriteGuarded(j.at + 0x20, frame, sizeof(frame))) {
            j.changed = true;
            ++n;
        }
    }
    g_applied = n > 0;
    g_checkAt = GetTickCount() + 1500;
    Log("aim: %d of %zu chain joint(s) set (frames %.0f / %.0f, forward %.0f..%.0f degrees)", n, g_joints.size(), g_frameDeg[0], g_frameDeg[1], lo,
        lo + kWindowDeg);
}

void Restore(const char* why) {
    int n = 0;
    for (Joint& j : g_joints) {
        if (j.changed && HeaderAt(j.at, j.bone) && WriteGuarded(j.at + 0x20, j.saved, sizeof(j.saved))) ++n;
        j.changed = false;
    }
    if (g_applied) Log("aim: %d chain joint(s) put back (%s)", n, why);
    g_applied = false;
}

// His chain's tip still near his pelvis? (both frames at 90 degrees once threw the chain's bones to the world's origin)
bool ChainSane() {
    PedKey p = PlayerPed();
    for (int c = 0; c < 2; ++c) {
        bool a = false, b = false;
        PedKey ped = c == 0 ? p : g_hc.partner;
        Vec3f tip = BoneAt(ped, "mh_c_penistip", a), pel = BoneAt(ped, "skel_pelvis", b);
        if (!a || !b) continue;  // not a body with that chain (or dressed)
        float dx = tip.x - pel.x, dy = tip.y - pel.y, dz = tip.z - pel.z;
        if (!std::isfinite(dx + dy + dz) || dx * dx + dy * dy + dz * dz > 0.5f * 0.5f) return false;
    }
    return true;
}

}  // namespace aim

void body_details::PreviewRaisedState() {
    const PedKey ped = PlayerPed();
    if (!(PedAlive(ped) && AdultPed(ped)) || !IsMale(ped)) {
        Status("Body details: this preview requires a compatible adult male player rig");
        return;
    }
    bool hasChain = false;
    BoneAt(ped, "mh_c_penisbase", hasChain);
    if (!hasChain) { Status("Body details: equip a compatible lower-body style first"); return; }
    if (g_aimPreviewPed == ped && g_aimPreviewUntil) {
        g_aimPreviewPed = {};
        g_aimPreviewUntil = 0;
        g_aimTest = -1.0f;
        Status("Body details: preview stopped");
        return;
    }
    const DWORD now = GetTickCount();
    aim::g_testAt = now;
    g_hcAim = true;
    g_aimTestToward = false;
    g_aimTest = 1.0f;
    g_aimPreviewPed = ped;
    g_aimPreviewUntil = now + 90000;
    Status("Body details: checking the current rig");
}

// (2026-12-15) Where the chain points when it points at "her pelvis": not the pelvis bone (the middle of her hips: the
// chain aimed at it showed behind her in Cowgirl, the release check's pictures) but a place below and a little in
// front of it in her own hips' frame (up her spine, across her thighs). `aimoff <down cm> <front cm>`: tests.
float g_aimDownCm = 14.0f, g_aimFrontCm = 4.0f, g_aimStretch = 1.6f;   // read on Lucia in the game, 2026-12-15 (a side picture at a known scale)
Vec3f HerOpening(const PedKey& her, const Vec3f& hp, Vec3f* inward = nullptr) {
    bool ks = false, kl = false, kr = false;
    const Vec3f sp = BoneAt(her, "skel_spine2", ks), tl = BoneAt(her, "skel_l_thigh", kl), tr = BoneAt(her, "skel_r_thigh", kr);
    if (!ks || !kl || !kr) return hp;
    Vec3f up{sp.x - hp.x, sp.y - hp.y, sp.z - hp.z}, ac{tr.x - tl.x, tr.y - tl.y, tr.z - tl.z};
    const float un = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z), an = std::sqrt(ac.x * ac.x + ac.y * ac.y + ac.z * ac.z);
    if (un < 0.05f || an < 0.05f) return hp;
    up = {up.x / un, up.y / un, up.z / un}, ac = {ac.x / an, ac.y / an, ac.z / an};
    const Vec3f fr{up.y * ac.z - up.z * ac.y, up.z * ac.x - up.x * ac.z, up.x * ac.y - up.y * ac.x};   // up x right: her front
    const float d = g_aimDownCm * 0.01f, f = g_aimFrontCm * 0.01f;
    if (inward) {   // (1.3.1) her canal from the opening: up her body, a little toward her back
        Vec3f c{up.x - 0.5f * fr.x, up.y - 0.5f * fr.y, up.z - 0.5f * fr.z};
        const float cn = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z);
        *inward = {c.x / cn, c.y / cn, c.z / cn};
    }
    return {hp.x - up.x * d + fr.x * f, hp.y - up.y * d + fr.y * f, hp.z - up.z * d + fr.z * f};
}

// (1.3.1, the owner after playing 1.3.0: "we need to adjust aim so that it goes in the female character. right now gets
// stuck at the entrance and never inserts"; "past the vulva. into mouth") Where the chain's tip is aimed: a point
// `depth` m past the opening (her vulva, or her lips), on the line from his chain's base through it, so the chain
// passes through the opening and the stroke slides it in and out (the pose pass stops a chain at its target: aimed at
// the opening itself, it stopped there). Not past it (the opening itself, *deep false): with no depth, when the line
// comes at her from a side the opening does not lead into (more than kAimDeepOffDeg off `inward`), or when his base is
// at the opening. In the mouth at most kAimMouthMaxM (lips to the back of the mouth, about 8 cm). Her hand (the owner:
// "hands should stay in hands however possible"): kAimHandThroughM through her grip, whatever the depth, no gate.
// A chain aimed past its point may grow to kAimDeepStretch of its length (the owner: "not a fan of the penis growing
// that much": 1.3, not 2; past that the tip goes in less at the top of the stroke); toward her pelvis never less than
// g_aimStretch, the length it may grow to reach her opening (AimStretchCap).
enum class AimKind { Opening, Mouth, Hand };
constexpr float kAimDeepOffDeg = 75.0f, kAimMouthMaxM = 0.05f, kAimHandThroughM = 0.03f, kAimDeepStretch = 1.3f;
// (review 2026-12-15) The length a chain may grow to, in its own lengths: toward her pelvis g_aimStretch (what reaches
// her opening, as in 1.3.0) and aimed past it never less (1.3.1 first capped it at 1.3 while the point moved further in:
// short in poses such as Cowgirl); her mouth and her hand past their point kAimDeepStretch; anything else its own length.
// (review 2026-12-15) How far past its point a chain is aimed, in cm, as AimDepthPoint uses it: the opening the Aim
// depth asked (0 to 10), the mouth at most kAimMouthMaxM, the hand kAimHandThroughM whatever was asked (the log said
// the depth asked: "toward her head, 6 cm in" where the mouth's point was 5 cm in)
int AimInCm(AimKind kind, int askedCm) {
    const int asked = std::clamp(askedCm, 0, 10);
    if (kind == AimKind::Hand) return static_cast<int>(std::lround(kAimHandThroughM * 100.0f));
    if (kind == AimKind::Mouth) return std::min(asked, static_cast<int>(std::lround(kAimMouthMaxM * 100.0f)));
    return asked;
}

float AimStretchCap(bool pelvis, bool deep) {
    if (pelvis) return deep ? std::max(kAimDeepStretch, g_aimStretch) : g_aimStretch;
    return deep ? kAimDeepStretch : 1.0f;
}

Vec3f AimDepthPoint(const Vec3f& base, const Vec3f& opening, const Vec3f& inward, float depth, AimKind kind, bool* deep) {
    if (deep) *deep = false;
    if (kind == AimKind::Hand) depth = kAimHandThroughM;
    if (!(depth > 0.0f)) return opening;
    Vec3f u{opening.x - base.x, opening.y - base.y, opening.z - base.z};
    const float un = std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z);
    const float in = std::sqrt(inward.x * inward.x + inward.y * inward.y + inward.z * inward.z);
    if (un < 0.005f || in < 1e-4f) return opening;
    u = {u.x / un, u.y / un, u.z / un};
    if (kind != AimKind::Hand && (u.x * inward.x + u.y * inward.y + u.z * inward.z) / in < std::cos(kAimDeepOffDeg * 0.0174532925f))
        return opening;
    const float d = kind == AimKind::Mouth ? std::min(depth, kAimMouthMaxM) : depth;
    if (deep) *deep = true;
    return {opening.x + u.x * d, opening.y + u.y * d, opening.z + u.z * d};
}

// Her lips as the scenes are built (pose_builder's mouth(): between the lower front incisors, 1.2 cm out) and the way
// into her mouth (toward her head's bone); false when the teeth do not read
// (1.3.4) core_fitscene.inl: while the fit holds her left hand on his chain, where the clip has her palm (Aim aims at
// that, not at the fitted hand: else the two chase each other); false: no such fit runs
bool FitAuthoredHand(const PedKey& her, Vec3f& out);

bool HerLips(const PedKey& her, const Vec3f& head, Vec3f& lips, Vec3f& inward) {
    bool kl = false, kr = false;
    const Vec3f l = BoneAt(her, "fb_teeth_l_incisor00_bot", kl), r = BoneAt(her, "fb_teeth_r_incisor00_bot", kr);
    if (!kl || !kr) return false;
    const Vec3f m{(l.x + r.x) * 0.5f, (l.y + r.y) * 0.5f, (l.z + r.z) * 0.5f};
    Vec3f out{m.x - head.x, m.y - head.y, m.z - head.z};
    const float on = std::sqrt(out.x * out.x + out.y * out.y + out.z * out.z);
    if (on < 0.01f) return false;
    out = {out.x / on, out.y / on, out.z / on};
    lips = {m.x + out.x * 0.012f, m.y + out.y * 0.012f, m.z + out.z * 0.012f};
    inward = {-out.x, -out.y, -out.z};
    return true;
}

// The pose way (core_pose.inl), every frame. The level's angle from straight down: Low 50, Medium about 105, High 120.
constexpr float kPoseLowDeg = 50.0f, kPoseHighDeg = 120.0f;
bool AimPoseTick(DWORD now, bool scene, bool test) {
    using namespace aim;
    static bool was = false, said = false;
    static DWORD logAt = 0, saneAt = 0, sceneKey = 0;
    static PedKey him{0, 0};
    bool want = g_hcAim && !g_broken && (scene || test);
    if (scene && now - g_hc.startedAt < 1500) want = false;   // after the undressing
    if (scene && sceneKey != g_hc.startedAt) sceneKey = g_hc.startedAt, said = false;
    PedKey her{0, 0};
    if (want) {
        // him: the one of the pair with the chain (the player first); in a test the player
        bool story = false;
        const PedKey a = PlayerPed(), b = scene ? g_hc.partner : Partner(story);
        bool ok = false;
        BoneAt(a, "mh_c_penisbase", ok);
        him = a, her = b;
        if (!ok && scene && b.first) {
            BoneAt(b, "mh_c_penisbase", ok);
            him = b, her = a;
        }
        if (!ok) {
            want = false;
            if (!said) {
                said = true;
                Log("aim (pose): nobody of the pair has the chain's bones now (dressed, or no such body)");
                if (g_aimPreviewUntil) Status("Body details: equip a compatible lower-body style first");
            }
        }
    }
    Vec3f target;
    bool toward = false, deep = false;   // deep: aimed past the opening, to a point inside her (1.3.1)
    const char* what = "";   // what the chain is pointed at, for the log
    int inCm = 0;            // (review 2026-12-15) how far past it, as used (the mouth's cap, the hand's grip), for the log
    const char* through = "";   // the way in, for the log ("her lips" when the mouth's point is used)
    if (want && Toward() && her.first) {
        bool kb = false, kp = false, kh = false;
        const Vec3f base = BoneAt(him, "mh_c_penisbase", kb), hb = BoneAt(her, "skel_pelvis", kp), hh = BoneAt(her, "skel_head", kh);
        if (kb && kp && kh) {
            Vec3f canal{0.0f, 0.0f, 0.0f};
            const Vec3f hp = HerOpening(her, hb, &canal);   // "her pelvis" for the chain (above)
            auto d2 = [&](const Vec3f& p) { return (p.x - base.x) * (p.x - base.x) + (p.y - base.y) * (p.y - base.y) + (p.z - base.z) * (p.z - base.z); };
            target = d2(hh) < d2(hp) ? hh : hp;
            what = d2(hh) < d2(hp) ? "her head" : "her pelvis";
            toward = true;
            // (Order 34) the scene's own aim = (hotcoffee.ini): her pelvis, her head or her left hand in place of the
            // nearer of the two; a bone not read: the nearer, as before
            const int at = scene && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) ? g_hcScenes[g_hc.scene].aimAt : -1;
            if (at == kAimAtPelvis) target = hp, what = "her pelvis";
            else if (at == kAimAtHead) target = hh, what = "her head";
            else if (at == kAimAtHand) {
                // her palm (1.3.1): between her hand's bone and her middle finger's first joint, as the scenes are built
                // (pose_builder's game line), not the wrist
                Vec3f clip;
                if (FitAuthoredHand(her, clip)) target = clip, what = "her hand", through = " (the clip's palm: the fit holds hers)";
                else {
                    bool kl = false, kf = false;
                    const Vec3f hl = BoneAt(her, "skel_l_hand", kl), f21 = BoneAt(her, "skel_l_finger21", kf);
                    if (kl) target = kf ? Vec3f{(hl.x + f21.x) * 0.5f, (hl.y + f21.y) * 0.5f, (hl.z + f21.z) * 0.5f} : hl, what = "her hand";
                }
            }
            // (1.3.1) through the opening to a point inside: her vulva along the line from his base, her lips into her
            // mouth; her hand as it is
            const float depth = std::clamp(g_hcAimDepth, 0, 10) * 0.01f;
            Vec3f lips, into;
            if (std::strcmp(what, "her pelvis") == 0) {
                target = AimDepthPoint(base, hp, canal, depth, AimKind::Opening, &deep);
                inCm = AimInCm(AimKind::Opening, g_hcAimDepth);
            } else if (std::strcmp(what, "her hand") == 0) {
                target = AimDepthPoint(base, target, canal, depth, AimKind::Hand, &deep);   // through her grip
                inCm = AimInCm(AimKind::Hand, g_hcAimDepth);
            } else if (std::strcmp(what, "her head") == 0 && HerLips(her, hh, lips, into)) {
                target = AimDepthPoint(base, lips, into, depth, AimKind::Mouth, &deep);
                if (!deep) target = lips;
                inCm = AimInCm(AimKind::Mouth, g_hcAimDepth), through = " (her lips)";
            }
        }
    }
    const float level = Toward() ? 1.0f : Level();
    const float theta = kPoseLowDeg + (kPoseHighDeg - kPoseLowDeg) * level;
    // how far the chain may grow: AimStretchCap (the part inside her is hidden; the pose pass stops it at the point, so a
    // long chain never comes out beyond it)
    const bool pelvis = toward && std::strcmp(what, "her pelvis") == 0;
    const bool ok = pose::RaiseTick(him, want, theta, toward ? &target : nullptr, std::clamp(g_hcAimLength, 50, 200) / 100.0f,
                                    std::clamp(g_hcAimGirth, 50, 200) / 100.0f, AimStretchCap(pelvis, deep));
    if (want && !ok && !said) {
        said = true;
        Log("aim (pose): not raised: %s", pose::g_raise.why.c_str());
    }
    if (want && ok && !was) {
        Log("aim (pose): raised on %s (%s; length %d %%, girth %d %%)", him == PlayerPed() ? "the player" : "the partner",
            toward ? "toward the partner" : "at the option's angle", g_hcAimLength, g_hcAimGirth);
        if (g_aimPreviewUntil) Status("Body details: raised-state preview is active");
    }
    if (!want && was) Log("aim (pose): let go (%s)", scene ? "turned off" : "the scene or the test ended");
    was = want && ok;
    if (was && now - logAt > 2000) {
        logAt = now;
        AimView v;
        if (Measure(v))
            Log("aim (pose): %s%s%s%s; the chain is %.0f degrees from straight down", toward ? "toward " : "the option's angle, ",
                toward ? what : std::to_string(static_cast<int>(theta)).c_str(), toward ? through : "",
                deep ? (", " + std::to_string(inCm) + " cm in").c_str() : "", v.chain);
    }
    if (was && now - saneAt > 500) {
        saneAt = now;
        if (!ChainSane()) {
            pose::RaiseOff();
            g_broken = true;
            was = false;
            Log("aim (pose): the chain left his pelvis: off for this session");
            Status("Aim: off for this session (the chain left its place)");
        }
    }
    return true;
}

// Every frame: Aim on while a scene plays (found once a scene has run 1.5 s, after the undressing), off otherwise.
void AimTick() {
    using namespace aim;
    DWORD now = GetTickCount();
    if (g_aimPreviewUntil && (static_cast<LONG>(now - g_aimPreviewUntil) >= 0 || PlayerPed() != g_aimPreviewPed)) {
        g_aimPreviewUntil = 0;
        g_aimPreviewPed = {};
        g_aimTest = -1.0f;
    }
    if (pose::Ready() && !g_aimSprings) {
        if (g_applied) Restore("the pose way takes over");
        AimPoseTick(now, HcActive(), g_aimTest >= 0.0f || g_aimTestToward);
        return;
    }
    // a scene, or a test's level (aimlevel: him as the player, no scene: the game cannot call him away)
    bool scene = HcActive(), test = g_aimTest >= 0.0f || g_aimTestToward;
    bool want = g_hcAim && !g_broken && (scene || test);
    static DWORD testTried = 0;
    static bool previewed = false;   // the values are on for Body details' preview (its end is not a scene's)
    if (g_applied && g_aimPreviewUntil) previewed = true;
    if (!want) {
        if (g_applied) Restore(scene ? "turned off" : previewed ? "the preview ended" : "the scene ended");
        previewed = false;
        return;
    }
    if (g_applied) {
        if (now - g_levelAt >= 100) {   // the angle follows the option (the pleasure, the partner) live, a step at a time
            g_levelAt = now;
            if (Toward()) Track(now);
            AimView cv;
            if (!g_reseat && Measure(cv)) {
                float lvl = (g_written - kLowMin) / (kLowMax - kLowMin);
                if (lvl < 0.4f || cv.chain > AngleFor(lvl) - 25.0f) g_lowSince = 0;
                else if (!g_lowSince) g_lowSince = now;
                else if (now - g_lowSince > 500 && now - g_reseatAt > 2500) {
                    Log("aim: the chain is down (%.0f degrees, the window holds about %.0f): picked up again", cv.chain, AngleFor(lvl));
                    g_reseat = true, g_reseatAt = now, g_lowSince = 0;
                }
            }
            if (g_reseat && g_written <= WindowLow(0.0f) + 0.5f) g_reseat = false;
            float want = g_reseat ? WindowLow(0.0f) : WindowLow(Level());
            float lo = g_written + std::clamp(want - g_written, -kStepDeg, kStepDeg);
            if (std::fabs(lo - g_written) >= 1.5f || (lo != g_written && lo == want)) SetAngle(lo);
        }
        if (now > g_checkAt) {
            g_checkAt = now + 500;
            if (!ChainSane()) {
                Restore("the chain left his pelvis");
                g_broken = true;
                Status("Aim: the physics did not take it; off for this session");
            }
        }
        return;
    }
    static DWORD attemptScene = 0, retryAt = 0;
    static unsigned attempts = 0;
    if (scene && attemptScene != g_hc.startedAt) {
        attemptScene = g_hc.startedAt;
        attempts = 0;
        retryAt = now;
    }
    if (scene && (now - g_hc.startedAt < 1500 || static_cast<LONG>(now - retryAt) < 0)) return;
    if (!scene && now - testTried < 5000) return;
    // a fresh search each scene (and test): the joints of an earlier one can still look whole in memory and not be his
    // any more (2026-12-12: after a switch to Jason the old rig's copy took the values and his chain did not move)
    DWORD key = scene ? g_hc.startedAt : g_testAt;
    if (g_scannedFor != key || g_joints.empty()) {
        if (g_scan == 0) {
            if (scene && attempts >= 3) return;
            if (scene) ++attempts;
            StartScan();
            return;
        }
        if (g_scan != 2) return;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_joints = g_found;
        }
        g_scan = 0;
        if (g_worker.joinable()) g_worker.join();
        g_scannedFor = key;
        std::string at;
        for (const Joint& j : g_joints) {
            char b[40];
            std::snprintf(b, sizeof(b), " %08X@%llX", j.bone, static_cast<unsigned long long>(j.at));
            if (at.size() < 300) at += b;
        }
        Log("aim: %zu chain joint(s) found:%s", g_joints.size(), at.c_str());
        if (g_joints.empty()) {
            Log("aim: no chain joints found (no male body with that physics in the scene?); next scene tries again");
            if (g_aimPreviewUntil) {
                g_aimPreviewUntil = 0;
                g_aimPreviewPed = {};
                g_aimTest = -1.0f;
                Status("Body details: this outfit has no matching preview physics");
            }
            retryAt = now + 2500;
            testTried = now;
            return;
        }
    }
    if (Toward()) Track(now);
    Apply();
    if (g_applied && g_aimPreviewUntil) Status("Body details: raised-state preview is active");
    if (!g_applied) {   // none still whole: the next scene (or test) searches again
        retryAt = now + 2500;
        testTried = now;
        g_scannedFor = 0;
    }
}

// On a core reload: values back, the worker stopped.
void AimShutdown() {
    pose::RaiseOff();
    aim::Restore("the core is reloading");
    aim::g_cancel = true;
    if (aim::g_worker.joinable()) aim::g_worker.join();
}
