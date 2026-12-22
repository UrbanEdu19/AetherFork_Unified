// Part of hotcofvie_core.cpp: "Tongue movement" (hot coffee page, on by default): in a scene whose hotcoffee.ini section
// says `tongue = jason` (or `lucia`, or both names), that person's jaw is opened and the tongue pushed out and licked
// up and down, every frame, in step with the scene's clip. Made 2026-12-15 for the owner's wish: "If we could get tongue
// movement for the cunnilingus scene that would be big." NOT SEEN IN THE GAME YET: it is not known whether the game's
// facial bones are among the posed slots, or whether a later facial pass overwrites them. The code finds that out at run
// time and says so in the log (the lines start with "tongue:").
//
// The bones (vi_skeleton_male.json / vi_skeleton_female.json; the same on both):
//   SKEL_Head > BM_Head > FB_Root > FB_Jaw > FB_Teeth_Root_Bot > FB_Teeth_Main_Bot > FB_Tongue_Root > FB_Tongue00 >
//   FB_Tongue01 > FB_Tongue02 > FB_Tongue03, and FB_Tongue01 / 02 / 03 each have an _L and an _R side bone (z +-9 to 12 mm).
//   FB_Jaw, FB_Tongue00..03 and all of them have an identity rest rotation; only FB_Tongue_Root is turned (a half turn
//   about (1,0,1), so its local x is the head's up, its local y the head's front, its local z the head's side).
//   FB_Jaw: the hinge is its local X (the head's side): a turn about +x swings the jaw's front down and back (opens the
//   mouth); its child FB_Teeth_Root_Bot sits 3.5 cm down and 4 cm forward of it in its own frame.
//   The tongue: each bone is 1.3 to 1.9 cm along its parent's local +y (FB_Tongue00 at y 0.0187 from FB_Tongue_Root,
//   01 at 0.0169, 02 at 0.0145, 03 at 0.0128: 6.3 cm in all); +y is the way it points (out of the mouth). Its up is local
//   +x, so a turn about local +z swings the tip DOWN (positive) or up (negative). The rest tongue ends 1.4 cm behind the
//   lower front teeth, so pushing it out needs its base moved forward along local +y (FB_Tongue00's position).
//
// How: the same as Aim (core_pose.inl, core_aim.inl): right after the game's own pose pass the local transforms of the
// bones are changed in the skeleton's array and the model-space transforms of those bones and of the bones below them
// recomputed (the method of the research branch's `rscale`, which was run in the game on body bones). The tick resolves
// the bone indices and slots and hands the amounts over (a ring, lock-free); the pass looks up nothing by name. The
// writer runs in core_pose.inl's dispatcher (HC_AFTER_PASS, 300: after Aim's raise and the body shape), which is put
// in once something is posed (pose::InstallPass).
//
// What the log says (once per scene and on `tongue proof`): which of the five bones were found by name (index, slot),
// the posed count, and, a number of frames later, whether the bone FB_Tongue02's local rotation as the skeleton's array
// holds it after the frame is the one we wrote ("ours kept") or the game's own ("overwritten (a later pass owns it)").
// If the bones are not among the posed slots: "tongue: not possible: <why>", and nothing is done.

bool g_hcTongue = true;
HC_OPTION("tongue", g_hcTongue)   // saved in hotcoffee_options.ini (core_frame.inl)

namespace tongue {

constexpr int kRoots = 5;   // FB_Jaw, FB_Tongue00 .. 03
const char* const kNames[kRoots] = {"fb_jaw", "fb_tongue00", "fb_tongue01", "fb_tongue02", "fb_tongue03"};
const char* const kShown[kRoots] = {"FB_Jaw", "FB_Tongue00", "FB_Tongue01", "FB_Tongue02", "FB_Tongue03"};
constexpr int kProbe = 3;   // the bone read back: FB_Tongue02

// The amounts (session tunables: `tongue set <name> <value>`; the scenes use them too). The tongue's licks: sweep is the
// tip's up-and-down swing (degrees, spread over the four bones), curl its steady downward curl, out how far the base is
// pushed along the tongue's axis, jaw FB_Jaw's own turn; lpb licks per scene beat, lps per second (tests only).
// (2026-12-16, the lead's look) jaw is 0 by default: turning FB_Jaw carries the tongue down, but the lips' skin does not
// follow the bone, so the tongue came out BELOW THE CHIN with the lips shut. The mouth opening comes from the scene's
// face clip (`face jason|lucia = ... gm_mouthopen_01_long`, Oral faces); with it, the tongue comes out between the lips.
struct Params {
    float jaw = 0.0f, out = 3.0f, sweep = 22.0f, curl = 10.0f, lps = 2.0f, lpb = 2.0f;
};
constexpr Params kMax{30.0f, 5.0f, 40.0f, 25.0f, 6.0f, 4.0f};   // the hard caps (a typo cannot fold the head inside out)
constexpr float kLpbMin = 0.5f;
Params g_p;

float Clamp(float v, float lo, float hi, float dflt) { return !std::isfinite(v) ? dflt : std::clamp(v, lo, hi); }
Params Capped(const Params& p) {
    const Params d;
    Params c;
    c.jaw = Clamp(p.jaw, 0.0f, kMax.jaw, d.jaw);
    c.out = Clamp(p.out, 0.0f, kMax.out, d.out);
    c.sweep = Clamp(p.sweep, 0.0f, kMax.sweep, d.sweep);
    c.curl = Clamp(p.curl, 0.0f, kMax.curl, d.curl);
    c.lps = Clamp(p.lps, 0.0f, kMax.lps, d.lps);
    c.lpb = Clamp(p.lpb, kLpbMin, kMax.lpb, d.lpb);
    return c;
}

constexpr float kDeg = 0.0174532925f, kTwoPi = 6.28318531f;
constexpr float kWeight[4] = {0.15f, 0.25f, 0.30f, 0.30f};   // the share of the tongue's turn on 00, 01, 02, 03 (sums to 1)
constexpr float kEaseSecs = 0.4f;

// Licks in one loop of the clip: a whole number, so the lick cycle closes at the loop's wrap
int LicksPerLoop(int beats, float lpb) { return std::clamp(static_cast<int>(std::lround(static_cast<float>(std::max(beats, 1)) * lpb)), 1, 64); }
// The lick cycle (0..N for the loop) at a phase of the loop (0..1)
float Cycles(float phase, int beats, float lpb) {
    phase -= std::floor(phase);
    return phase * static_cast<float>(LicksPerLoop(beats, lpb));
}
// One lick: up is the tip's height (-1 down .. 1 up), io the in-and-out (the tongue's furthest out a quarter cycle after the tip's top)
struct Shape {
    float up, io;
};
Shape LickShape(float c) {
    c -= std::floor(c);
    return {std::sin(kTwoPi * c), std::cos(kTwoPi * c)};
}
float EaseStep(float e, float dt, bool in) { return std::clamp(e + (in ? dt : -dt) / kEaseSecs, 0.0f, 1.0f); }
float Smooth(float e) {
    e = std::clamp(e, 0.0f, 1.0f);
    return e * e * (3.0f - 2.0f * e);
}

struct Delta {
    float jaw = 0.0f;      // radians about the jaw's local x (positive opens)
    float ang[4] = {};     // radians about each tongue bone's local z (positive: the tip down)
    float ext = 0.0f;      // metres added to FB_Tongue00's local y
};
Delta PoseFor(const Params& in, float c, float amount) {
    const Params p = Capped(in);
    const Shape s = LickShape(c);
    const float a = Smooth(amount);
    Delta d;
    d.jaw = p.jaw * kDeg * a;
    d.ext = p.out * 0.01f * a * (1.0f + 0.15f * s.io);
    const float total = (p.curl - p.sweep * s.up) * kDeg * a;
    for (int i = 0; i < 4; ++i) d.ang[i] = kWeight[i] * total;
    return d;
}

// A scene's key says whose tongue moves (kTongueJason | kTongueLucia); the option switches it all off
bool SceneWants(int mask, int who, bool option) { return option && (mask & (who == 0 ? kTongueJason : kTongueLucia)) != 0; }

// ---------------------------------------------------------------- the pass

constexpr int kMaxEdits = 160;
struct Edit {
    std::int32_t slot = -1, parent = -1;   // parent: the slot of an earlier edit, or -1
    std::int32_t which = -1, bidx = -1;    // which: 0 jaw .. 4 tongue03, -1 a bone below them (recomputed only); bidx: the game's bone index
    float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // the turn in the bone's own frame
    float dy = 0.0f;                          // added to the local position's y
};
struct Live {
    void* state = nullptr;
    std::uint32_t posed = 0;
    int n = 0;
    Edit e[kMaxEdits];
};
Live g_ring[2][4];
std::atomic<unsigned> g_ringAt[2] = {{0}, {0}};
std::atomic<void*> g_state[2] = {{nullptr}, {nullptr}};   // the skeleton the pass edits, per person (a cheap test before anything is copied)
std::atomic<bool> g_fault{false};
std::atomic<std::uint64_t> g_writes[2] = {{0}, {0}};
// the read-back: FB_Tongue02's local rotation as the game gave it to us and as we left it, the last three passes
std::atomic<float> g_base[2][3][4], g_wrote[2][3][4];
std::atomic<unsigned> g_wroteAt[2] = {{0}, {0}};

bool Apply(int who, void* state, const Live& L) {
    __try {
        const std::uint32_t posed = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(state) + 0x1D8);
        pose::Xf* bones = *reinterpret_cast<pose::Xf**>(state);
        if (!bones || posed != L.posed || posed == 0 || posed > 4096) return true;
        const std::int16_t* table = reinterpret_cast<const std::int16_t*>(reinterpret_cast<const char*>(bones) + static_cast<std::size_t>(posed) * 0x60 + 0x30);
        for (int i = 0; i < L.n; ++i)
            if (L.e[i].which >= 0 && (L.e[i].bidx < 0 || L.e[i].bidx >= 4096 || table[L.e[i].bidx] != L.e[i].slot)) return true;   // renumbered: nothing is written
        pose::Xf* model = bones + posed + 1;
        for (int i = 0; i < L.n; ++i)
            if (L.e[i].slot < 0 || static_cast<std::uint32_t>(L.e[i].slot) >= posed) return true;
        for (int i = 0; i < L.n; ++i) {
            const Edit& e = L.e[i];
            pose::Xf local = bones[e.slot], parent;
            if (e.parent >= 0) parent = model[e.parent];
            else pose::ParentOf(model[e.slot], bones[e.slot], parent);
            if (e.which >= 0) {
                float r[4];
                pose::QMul(local.r, e.q, r);
                const float n = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
                if (n > 1e-5f && std::isfinite(n)) {
                    if (e.which == kProbe) {
                        const unsigned at = g_wroteAt[who].load(std::memory_order_relaxed) + 1;
                        for (int k = 0; k < 4; ++k) {
                            g_base[who][at % 3][k].store(local.r[k], std::memory_order_relaxed);
                            g_wrote[who][at % 3][k].store(r[k] / n, std::memory_order_relaxed);
                        }
                        g_wroteAt[who].store(at, std::memory_order_release);
                    }
                    for (int k = 0; k < 4; ++k) local.r[k] = r[k] / n;
                }
                local.p[1] += e.dy;
            }
            pose::Xf m;
            pose::Compose(parent, local, m);
            bones[e.slot] = local;
            model[e.slot] = m;
        }
        g_writes[who].fetch_add(1, std::memory_order_relaxed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_fault.store(true);
        g_state[0].store(nullptr);
        g_state[1].store(nullptr);
        return false;
    }
    return true;
}

// On the game's worker threads, in the dispatcher's order (core_pose.inl PassAll: Aim's raise and the body shape first)
void TonguePass(void* state) {
    if (!state) return;
    for (int w = 0; w < 2; ++w) {
        if (state != g_state[w].load(std::memory_order_relaxed)) continue;
        const Live L = g_ring[w][g_ringAt[w].load(std::memory_order_acquire) & 3];
        if (L.state == state && L.n > 0) Apply(w, state, L);
    }
}
HC_AFTER_PASS(300, "tongue", TonguePass)

// ---------------------------------------------------------------- the tick side

struct Face {
    PedKey ped{0, 0};
    const char* name = "";
    bool want = false;
    float ease = 0.0f;
    float cycles = 0.0f;
    Live live;
    void* derivedState = nullptr;
    std::uint32_t derivedPosed = 0;
    PedKey derivedPed{0, 0};
    DWORD resolvedAt = 0, key = 0;
    std::string why, proof;
    bool said = false;                     // the scene's proof line was logged
    int samples = 0, kept = 0, reset = 0;  // the read-back
    bool verdict = true;                   // the read-back's line was logged (or not asked)
    unsigned lastWrote = 0;
};
Face g_face[2];
bool g_hooked = false;
DWORD g_lastAt = 0;
// the test (`tongue test`): who, until when
bool g_testOn = false;
DWORD g_testUntil = 0, g_testKey = 0;
std::string g_testWho;
bool g_faultSaid = false;

std::string PedText(const PedKey& p) {
    char b[48];
    std::snprintf(b, sizeof b, "%llX:%llX", static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second));
    return b;
}

bool SlotOf(void* state, std::uint32_t posed, int bone, int& slot) {
    std::uintptr_t arr = 0;
    std::int16_t s = -1;
    if (!state || bone < 0 || !ReadOk(state, &arr, 8) || !arr) return false;
    if (!ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(posed) * 0x60 + 0x30 + static_cast<std::uintptr_t>(bone) * 2), &s, 2)) return false;
    if (s < 0 || static_cast<std::uint32_t>(s) >= posed) return false;
    slot = s;
    return true;
}

bool MatchesParent(const pose::Xf& P, const pose::Xf& L, const pose::Xf& M) {
    pose::Xf c;
    pose::Compose(P, L, c);
    const float dx = c.p[0] - M.p[0], dy = c.p[1] - M.p[1], dz = c.p[2] - M.p[2];
    const float dot = std::fabs(c.r[0] * M.r[0] + c.r[1] * M.r[1] + c.r[2] * M.r[2] + c.r[3] * M.r[3]);
    return dx * dx + dy * dy + dz * dz < 0.002f * 0.002f && dot > 0.9995f;
}

struct Root {
    int slot, bidx, which;
};

// The edit list: the five bones' slots in slot order, each with the slot of its parent when that is an earlier edit, and
// the bones below them (found by matching parent * local against the stored model-space transform), parents before children
bool Derive(void* state, std::uint32_t posed, std::vector<Root> roots, Live& out, std::string& why) {
    std::vector<pose::Xf> v;
    if (!pose::ReadBones(state, posed, v)) { why = "the bone array did not read"; return false; }
    std::sort(roots.begin(), roots.end(), [](const Root& a, const Root& b) { return a.slot < b.slot; });
    out = Live{};
    out.state = state, out.posed = posed;
    std::size_t nextRoot = 0;
    bool full = false;
    for (int j = roots.front().slot; j < static_cast<int>(posed) && !full; ++j) {
        const bool isRoot = nextRoot < roots.size() && roots[nextRoot].slot == j;
        int parent = -1;
        for (int i = 0; i < out.n; ++i)
            if (MatchesParent(v[posed + 1 + out.e[i].slot], v[j], v[posed + 1 + j])) { parent = out.e[i].slot; break; }
        if (!isRoot && parent < 0) continue;
        if (out.n >= kMaxEdits) { full = true; break; }
        Edit& e = out.e[out.n++];
        e.slot = j, e.parent = parent;
        if (isRoot) e.which = roots[nextRoot].which, e.bidx = roots[nextRoot].bidx, ++nextRoot;
    }
    if (full) { why = "more than 160 bones below the jaw"; return false; }
    if (nextRoot != roots.size()) { why = "a bone of the chain was not reached in slot order"; return false; }
    return true;
}

void Publish(int w) {
    Face& P = g_face[w];
    const unsigned n = g_ringAt[w].load(std::memory_order_relaxed) + 1;
    g_ring[w][n & 3] = P.live;
    g_ringAt[w].store(n, std::memory_order_release);
    g_state[w].store(P.live.n > 0 && P.ease > 0.0f ? P.live.state : nullptr, std::memory_order_release);
}

// The dispatcher in (once; it stays: with nothing posed the writer returns at once); off: only our own mark
void Hook(bool on) {
    if (on) g_hooked = pose::InstallPass();
    else g_hooked = false;
}

// The bones of one person: found by name, their slots, the edit list. Logs why not, once per scene and reason.
bool Resolve(int w, Face& P) {
    void* st = pose::SkeletonOf(P.ped);
    std::uint32_t posed = 0;
    std::uintptr_t arr = 0;
    auto fail = [&](const std::string& why) {
        if (P.why != why) {
            P.why = why;
            Log("tongue: not possible: %s: %s", P.name, why.c_str());
        }
        P.derivedState = nullptr;
        return false;
    };
    if (!st || !ReadOk(static_cast<const char*>(st) + 0x1D8, &posed, 4) || !ReadOk(st, &arr, 8) || !arr || posed == 0 || posed > 4096)
        return fail(std::string("the skeleton did not read (") + (st ? "the bone array" : pose::g_why) + ")");
    if (P.derivedState == st && P.derivedPosed == posed && P.derivedPed == P.ped && P.live.state == st) return true;
    std::vector<Root> roots;
    std::string found, missing;
    for (int i = 0; i < kRoots; ++i) {
        const int bone = pose::BoneIndex(P.ped, kNames[i]);
        int slot = -1;
        char b[96];
        if (bone < 0) {
            missing += std::string(missing.empty() ? "" : "; ") + kShown[i] + " has no bone index on this ped (the game does not name it in this skeleton)";
        } else if (!SlotOf(st, posed, bone, slot)) {
            std::snprintf(b, sizeof b, "%s is bone %d but has no posed slot (posed count %u: the pass's array does not hold it)", kShown[i], bone, posed);
            missing += std::string(missing.empty() ? "" : "; ") + b;
        } else {
            std::snprintf(b, sizeof b, "%s bone %d slot %d", kShown[i], bone, slot);
            found += std::string(found.empty() ? "" : ", ") + b;
            roots.push_back({slot, bone, i});
        }
    }
    if (static_cast<int>(roots.size()) != kRoots) return fail(missing);
    Live fresh;
    std::string why;
    if (!Derive(st, posed, roots, fresh, why)) return fail(why);
    P.live = fresh;
    P.derivedState = st, P.derivedPosed = posed, P.derivedPed = P.ped;
    P.why.clear();
    int below = 0;
    for (int i = 0; i < fresh.n; ++i) below += fresh.e[i].which < 0;
    P.proof = std::string("tongue: ") + P.name + " (ped " + PedText(P.ped) + "): found by name 5 of 5: " + found + "; " + std::to_string(posed) + " posed bones; " +
              std::to_string(below) + " bones below them recomputed";
    (void)w;
    return true;
}

// The read-back, from the tick: FB_Tongue02's local rotation in the skeleton's array now, against what we wrote and what the game gave
void ReadBack(int w, Face& P) {
    if (P.verdict || P.ease < 0.9f || !P.live.state) return;
    const unsigned at = g_wroteAt[w].load(std::memory_order_acquire);
    if (at == 0 || at == P.lastWrote) return;   // no new frame written since
    P.lastWrote = at;
    int slot = -1;
    for (int i = 0; i < P.live.n; ++i)
        if (P.live.e[i].which == kProbe) slot = P.live.e[i].slot;
    std::uintptr_t arr = 0;
    float now[4] = {};
    if (slot < 0 || !ReadOk(P.live.state, &arr, 8) || !arr || !ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(slot) * 0x30), now, sizeof now)) return;
    auto dot = [&](const std::atomic<float>* q) {
        return std::fabs(now[0] * q[0].load() + now[1] * q[1].load() + now[2] * q[2].load() + now[3] * q[3].load());
    };
    bool informative = false, ours = false, game = false;
    for (int h = 0; h < 3; ++h) {
        float d = 0.0f;
        for (int k = 0; k < 4; ++k) d += g_base[w][h][k].load() * g_wrote[w][h][k].load();
        if (std::fabs(d) < 0.999995f) informative = true;   // ours differs from the game's by more than about a third of a degree
        if (dot(g_wrote[w][h]) > 0.99999f) ours = true;
        if (dot(g_base[w][h]) > 0.99999f) game = true;
    }
    if (!informative) return;
    ++P.samples;
    if (ours) ++P.kept;
    else if (game) ++P.reset;
    if (P.samples >= 20) {
        P.verdict = true;
        Log("tongue: FB_Tongue02 local rotation after our write: %s (%s: %d of %d frames read back as ours, %d as the game's own pose, %d as something else)",
            P.kept * 10 >= P.samples * 7 ? "ours kept" : "overwritten (a later pass owns it)", P.name, P.kept, P.samples, P.reset, P.samples - P.kept - P.reset);
    }
}

void ArmReadBack() {
    for (Face& P : g_face) P.samples = P.kept = P.reset = 0, P.verdict = false, P.lastWrote = 0;
}

void Drop(int w) {
    Face& P = g_face[w];
    P.live = Live{};
    P.derivedState = nullptr;
    P.ease = 0.0f;
    Publish(w);
}

void TongueTick() {
    const DWORD now = GetTickCount();
    const float dt = g_lastAt ? std::clamp((now - g_lastAt) / 1000.0f, 0.0f, 0.1f) : 0.0f;
    g_lastAt = now;
    if (g_fault.load()) {
        if (!g_faultSaid) {
            g_faultSaid = true;
            Log("tongue: the pass faulted: off until the game restarts");
            Hook(false);
        }
        for (int w = 0; w < 2; ++w)
            if (g_face[w].live.state) Drop(w);
        return;
    }
    bool want[2] = {false, false};
    PedKey ped[2];
    const char* name[2] = {"Jason", "Lucia"};
    float cycles[2] = {0.0f, 0.0f};
    DWORD key[2] = {0, 0};
    const bool scene = HcActive() && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size());
    if (scene && g_testOn) {
        g_testOn = false;
        Log("tongue: test ended (a scene started)");
    }
    if (g_testOn && static_cast<LONG>(now - g_testUntil) >= 0) {
        g_testOn = false;
        Log("tongue: test ended");
    }
    if (scene) {
        const HcScene& sc = g_hcScenes[g_hc.scene];
        const bool her = !g_hc.car && g_hcPlayerHer;   // the player plays her part
        const PedKey player = PlayerPed();
        ped[0] = her ? g_hc.partner : player, ped[1] = her ? player : g_hc.partner;
        const bool on = g_hc.state == 0 && now - g_hc.startedAt > 1500;   // after the undressing, until the finish
        for (int w = 0; w < 2; ++w) {
            want[w] = on && ped[w].first && SceneWants(sc.tongue, w, g_hcTongue);
            key[w] = g_hc.startedAt;
            cycles[w] = Cycles(g_hc.phase, static_cast<int>(sc.beats.size()), g_p.lpb);
        }
    } else if (g_testOn) {
        PedKey t{0, 0};
        if (g_testWho == "player") t = PlayerPed();
        else t = CharPed(g_testWho == "jason" ? 1 : 0);
        ped[0] = t, want[0] = t.first != 0, key[0] = g_testKey;
        name[0] = g_testWho == "player" ? "the player" : g_testWho == "jason" ? "Jason" : "Lucia";
        Face& P = g_face[0];
        cycles[0] = P.cycles + dt * g_p.lps;
        cycles[0] -= std::floor(cycles[0]);
    }
    bool any = false;
    for (int w = 0; w < 2; ++w) {
        Face& P = g_face[w];
        if (want[w]) {
            if (!AdultPed(ped[w])) {   // never a ped that has not passed the adult check
                if (P.why != "adult") Log("tongue: %s did not pass the adult check: nothing is posed", name[w]);
                P.why = "adult";
                want[w] = false;
            } else if (!pose::Ready()) {
                if (P.why != "hook") {
                    P.why = "hook";
                    Log("tongue: not possible: the pose pass is not hooked (%s)", !pose::HostHas() ? "this host has no set_pose_after: restart with the new host" : "the host could not hook the pass");
                }
                want[w] = false;
            }
        }
        if (P.key != key[w] && (want[w] || scene || g_testOn)) {   // a new scene or test: the proof lines again
            P.key = key[w];
            P.said = false;
            P.why.clear();
            P.verdict = true;
        }
        if (P.ped != ped[w] && P.want) { P.derivedState = nullptr; }
        P.ped = ped[w], P.name = name[w], P.want = want[w];
        if (want[w]) P.cycles = cycles[w];
        if (!want[w] && P.live.state && !PedExists(P.ped)) { Drop(w); continue; }
        P.ease = EaseStep(P.ease, dt, want[w]);
        if (P.ease <= 0.0f && !want[w]) {
            if (P.live.state) Drop(w);
            continue;
        }
        if (want[w] && static_cast<LONG>(now - P.resolvedAt) >= 250) {
            P.resolvedAt = now;
            if (!Resolve(w, P)) {
                if (P.live.state) Drop(w);
                continue;
            }
            if (!P.said) {
                P.said = true;
                P.verdict = false;
                P.samples = P.kept = P.reset = 0;
                const Params c = Capped(g_p);
                char rate[64];
                if (scene) std::snprintf(rate, sizeof rate, "%d licks a loop, in step with the clip", LicksPerLoop(static_cast<int>(g_hcScenes[g_hc.scene].beats.size()), c.lpb));
                else std::snprintf(rate, sizeof rate, "%.1f licks a second", c.lps);
                Log("%s", P.proof.c_str());
                Log("tongue: %s: jaw %.0f deg, out %.1f cm, sweep %.0f deg, curl %.0f deg, %s; eased in over %.1f s", P.name, c.jaw, c.out, c.sweep, c.curl, rate,
                    kEaseSecs);
            }
        }
        if (!P.live.state) continue;
        const Delta d = PoseFor(g_p, P.cycles, P.ease);
        for (int i = 0; i < P.live.n; ++i) {
            Edit& e = P.live.e[i];
            if (e.which < 0) continue;
            float h = 0.0f;
            float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            e.dy = 0.0f;
            if (e.which == 0) h = d.jaw * 0.5f, q[0] = std::sin(h), q[3] = std::cos(h);
            else h = d.ang[e.which - 1] * 0.5f, q[2] = std::sin(h), q[3] = std::cos(h);
            if (e.which == 1) e.dy = d.ext;
            for (int k = 0; k < 4; ++k) e.q[k] = q[k];
        }
        Publish(w);
        ReadBack(w, P);
        any = true;
    }
    if (any) Hook(true);
    else if (g_hooked && !g_face[0].live.state && !g_face[1].live.state) Hook(false);
}

// `tongue test <jason|lucia|player> [jaw deg] [out cm] [sweep deg] [licks per second]`
bool Test(const std::vector<std::string>& tok, std::string& why) {
    if (tok.size() < 3) { why = "tongue test <jason|lucia|player> [jaw deg] [out cm] [sweep deg] [licks per second]"; return false; }
    const std::string who = Lower(tok[2]);
    if (who != "jason" && who != "lucia" && who != "player") { why = "who: jason, lucia or player"; return false; }
    if (HcActive()) { why = "a scene is playing (its own key decides)"; return false; }
    if (!pose::Ready()) { why = "the pose pass is not hooked"; return false; }
    const PedKey ped = who == "player" ? PlayerPed() : CharPed(who == "jason" ? 1 : 0);
    if (!ped.first) { why = who + " is not out in the world now"; return false; }
    if (!AdultPed(ped)) { why = who + " did not pass the adult check"; return false; }
    float* dst[4] = {&g_p.jaw, &g_p.out, &g_p.sweep, &g_p.lps};
    for (std::size_t i = 3; i < tok.size() && i < 7; ++i) {
        char* end = nullptr;
        const float v = std::strtof(tok[i].c_str(), &end);
        if (!end || *end || !std::isfinite(v)) { why = "not a number: \"" + tok[i] + "\""; return false; }
        *dst[i - 3] = v;
    }
    g_p = Capped(g_p);
    g_testWho = who;
    g_testOn = true;
    g_testUntil = GetTickCount() + 20000;
    g_testKey = GetTickCount();
    g_face[0].cycles = 0.0f;
    ArmReadBack();
    return true;
}

}  // namespace tongue

void TongueTick() { tongue::TongueTick(); }
