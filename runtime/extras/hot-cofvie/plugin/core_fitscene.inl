// Part of hotcofvie_core.cpp: the fit to the partner in a scene (1.3.4, the lead's K; the owner: "a default way to handle
// collision between limbs and position relative to partner"; the design: DESIGN-fit-pass.md beside the repository).
// The pass itself is core_fit.inl (lifted as it is from research/on-dev, where `rfit` drove it and it was seen in the
// game 2026-12-16: "Standing, hand" her hand 0.2 to 0.8 cm from his shaft each frame, held as written, 10 to 21 us a
// skeleton). This file drives it for a scene: the session of the research tool's `rfit`, started by the scene itself.
//
//   A scene's key `fit = hand-on-chain | auto | off` (hotcoffee.ini, a pack's scenes.ini) and the option "Fit to
//   partner" (saved `fit`, OFF by default): while both say so and the scene plays its loop, a session runs:
//     hand-on-chain  the giver's left hand (the one of the pair without the chain) onto his chain's line, the clip's
//                    hand slid sideways onto it (25 to 85 % along it: the stroke kept), the fingers closed round a 4 cm
//                    shaft; Aim meanwhile points the chain at her hand AS THE CLIP HAS IT (FitAuthoredHand), else the two
//                    chase each other
//     auto           EXPERIMENTAL (no shipped scene uses it): one loop sampled, each hand and foot that stays within 5 cm of
//                    one of the other's body capsules for half the loop gets that anchor, then the hands and feet pulled
//                    onto those surfaces only while the clip already has them near; kept per scene and the pair's leg
//                    lengths in fit_anchors.ini in the mod's folder (the next time applied at once)
//   It eases in over 0.4 s, out when the scene ends, stops or changes position (the next position starts its own).
//
// Log lines: "fit: asked: ...", "fit: on: ..." (the limb, its point, the hand's shape, its bones), one state line a
// second while it runs ("fit: n s of ...: 1 limb(s): <limb>: x cm now (mean m, worst w; ...); push off; read back as
// written k of n; the pass p us a skeleton (worst q so far); ..."), "fit: off (<why>)". `fit` (cmd.txt) says the state.
//
// Safety: only the running scene's two people, both through AdultPed; either person gone: off at once, nothing
// published; no native in the pass, no allocation, no lock, a structured-exception guard (a fault: off until the game
// restarts); the bone names resolved a dozen a frame; a skeleton that changed: its limbs derived again one a frame; a
// position without `fit =` is never touched. Push-out (layer B) is in the pass but off (not seen in the game).

bool FitAuthoredHand(const PedKey& her, Vec3f& out);   // (declared in core_aim.inl too) Aim's override

namespace fitscene {

constexpr float kSceneSeconds = 86400.0f;   // a scene's session has no time limit of its own: it ends with the scene
bool SceneOn();   // a scene plays its loop (below)

using fit::Add;
using fit::Cross;
using fit::Dot;
using fit::Finite;
using fit::Len;
using fit::Mul;
using fit::Of;
using fit::Put;
using fit::Rot;
using fit::Sub;
using fit::Unit;
using fit::V3;

// The hand's shape for a target: a grip on the chain, flat on the trunk, the hips and the thighs, relaxed elsewhere
int PoseForCapsule(int def) {
    if (def < 0 || def >= fit::kCapCount) return fit::kPoseRelaxed;
    const int k = fit::kCaps[def].kind;
    return k == fit::kCapChain ? fit::kPoseGrip : k == fit::kCapTorso || k == fit::kCapPelvis || k == fit::kCapThigh ? fit::kPoseFlat : fit::kPoseRelaxed;
}
// ---------------------------------------------------------------- the session

struct Settings {
    int point = fit::kAuto;
    float cap = 0.30f, lead = 0.0f;
    bool aimGrip = false;
    float grip = 1.0f, shaft = 0.04f;
    int hand = fit::kPoseAuto;
    float clearance = 0.0075f, share = 0.5f;
    bool push = false;   // push-out (layer B): built in the pass, off (not seen in the game)
};
Settings g_set;

// The other person's model space -> this one's: o + ex x + ey y + ez z (the game's entity transforms, read four points)
struct Affine {
    V3 o, ex{1, 0, 0}, ey{0, 1, 0}, ez{0, 0, 1};
    bool ok = false;
};
inline V3 Map(const Affine& A, V3 p) { return Add(A.o, Add(Mul(A.ex, p.x), Add(Mul(A.ey, p.y), Mul(A.ez, p.z)))); }

enum Stage { kIdle, kResolve, kSample, kDerive, kRun };

struct LimbAsk {
    int person = 0;              // whose limb (0 the player, 1 the partner)
    int kind = fit::kArm;
    char side = 'l';
    int target = fit::kTargetNone;
    int otherBidx = -1;          // arm: the other's bone (the game's index)
    std::string boneName;
    float off[3] = {};
    bool body = false;
    int cap = -1;                // surface: the other's capsule (kCaps)
    bool chainHand = false, mid = false;
    int pole = -1;               // a knee anchor: the other's capsule
    int point = fit::kPalm, pose = fit::kPoseNone;
    float weight = 1.0f;
    bool fromAuto = false;
    fit::Found found, poleFound;
    bool hasFound = false, hasPole = false;
    std::string text;            // "her left hand on his chain"
    // derived
    int slot = -1;               // its index in the person's limbs (-1: not derived)
    std::vector<int> joint;      // per edit of the limb: its finger joint (-1 none)
    std::vector<float> full;     // per edit: the joint's full grip (radians)
    std::string bones;           // the start line's bones
    V3 prev[2];
    bool havePrev = false;
    V3 now[2];                   // the target's source this frame (raw, not predicted)
    bool haveNow = false;
    // the last second
    float errLast = 0.0f, errSum = 0.0f, errMax = 0.0f, solveMax = 0.0f, moved = 0.0f, lag = 0.0f, weightLast = 0.0f, reach = 0.0f;
    int errN = 0, clampedN = 0, cappedN = 0;
    int pushFrames = 0, pushInto = -1;      // push-out: frames with a push on, the capsule of the deepest
    float pushDeep = 0.0f, pushNow = 0.0f;
    bool pushOnly = false;                  // a limb with no anchor of its own (push-out only)
    V3 sole;                                // a foot: the game's IK point in the foot's axes (soleKnown)
    bool soleKnown = false;
    float shortMax = 0.0f;                  // the last second: the most the reach was cut short (m)
};

struct Who {
    PedKey ped{0, 0};
    const char* name = "";       // "the player" / "the partner"
    const char* pos = "";        // "his" / "her" (or "the player's" when both are of one sex)
    bool male = false;
    int bidx[fit::kBones];
    void* state = nullptr;
    std::uint32_t posed = 0;
    fit::Bones bones;
    float ground = NAN;          // its own model space
    fit::Person cur;             // its limbs' edit lists (published each frame with fresh targets)
    bool dirty = true;           // derive again
    int next = 0;                // the limb derived next
    fit::Person staging;
    std::vector<pose::Xf> arr;   // the skeleton's array, read once per derive
    unsigned outSeen = 0, outStart = 0;
    Who() {
        for (int& b : bidx) b = -1;
    }
};

struct Session {
    int stage = kIdle;
    bool leaving = false, autoMode = false;
    std::string endWhy;
    float nearM = 0.05f, seconds = 20.0f, loop = 4.2f;
    DWORD startedAt = 0, until = 0, lastAt = 0, resolvedAt = 0, logAt = 0, sampleAt = 0, sampleUntil = 0, affAt = 0, runAt = 0;
    float ease = 0.0f;
    Who who[2];
    int resolveAt = 0;
    std::vector<LimbAsk> limbs;
    fit::Search search;
    Affine aff[2];               // aff[w]: the other's model space -> w's
    int readN = 0, keptN = 0;    // the last second: the limbs read back as written, of all read
    double tickSum = 0.0, tickMax = 0.0;
    int tickN = 0;
    std::uint64_t timedAt = 0, sumAt = 0;
    std::uint32_t gen = 0;       // the push's state starts again with each session
    bool fresh = false;          // auto: search even when the cache has the scene
    std::string cacheKey;        // auto: the scene and the pair's sizes, once the bones are read
};
Session g_s;
std::uint32_t g_gen = 0;
std::vector<fit::Found> g_found;     // the last search's anchors (fit = auto)
float g_foundNear = 0.05f;
bool g_faultSaid = false;

const char* const kSideName[2] = {"left", "right"};
std::string SideName(char s) { return kSideName[s == 'r']; }

std::string CapName(const Who& w, int def) {
    if (def == fit::kGround) return "the ground";
    if (def < 0 || def >= fit::kCapCount) return "?";
    return std::string(w.pos) + " " + fit::kCaps[def].name;
}
std::string EndName(const Who& w, int end) { return std::string(w.pos) + " " + fit::kEnds[end].name; }

// ---- reading the skeletons

bool ReadArrayHead(void* st, std::uint32_t posed, std::uintptr_t& arr) {
    std::uint32_t p = 0;
    arr = 0;
    return st && ReadOk(static_cast<const char*>(st) + 0x1D8, &p, 4) && p == posed && ReadOk(st, &arr, 8) && arr;
}
// A bone's model-space (or local) transform by the game's bone index (the slot from the pass's own table)
bool ReadBone(std::uintptr_t arr, std::uint32_t posed, int bidx, pose::Xf& out, bool local = false, int* slotOut = nullptr) {
    std::int16_t s = -1;
    if (!arr || bidx < 0 || bidx >= 4096) return false;
    if (!ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(posed) * 0x60 + 0x30 + static_cast<std::uintptr_t>(bidx) * 2), &s, 2) || s < 0 ||
        static_cast<std::uint32_t>(s) >= posed)
        return false;
    if (slotOut) *slotOut = s;
    const std::uintptr_t at = local ? static_cast<std::uintptr_t>(s) : static_cast<std::uintptr_t>(posed) + 1 + static_cast<std::uintptr_t>(s);
    return ReadOk(reinterpret_cast<const void*>(arr + at * 0x30), &out, sizeof out);
}
bool ReadSkeleton(const PedKey& ped, void*& st, std::uint32_t& posed) {
    st = pose::SkeletonOf(ped);
    std::uintptr_t arr = 0;
    posed = 0;
    return st && ReadOk(static_cast<const char*>(st) + 0x1D8, &posed, 4) && ReadOk(st, &arr, 8) && arr && posed > 0 && posed <= 4096;
}
// This frame's bones of a person (its own model space)
bool ReadPerson(Who& w) {
    std::uintptr_t arr = 0;
    for (bool& o : w.bones.ok) o = false;
    if (!ReadArrayHead(w.state, w.posed, arr)) return false;
    for (int b = 0; b < fit::kBones; ++b) w.bones.ok[b] = w.bidx[b] >= 0 && ReadBone(arr, w.posed, w.bidx[b], w.bones.x[b]);
    return true;
}

bool ModelToWorld(const PedKey& ped, V3 m, Vec3f& w) { return FromCarAxesGame(ped, Vec3f{m.x, m.y, m.z}, w); }
bool WorldToModel(const PedKey& ped, const Vec3f& w, V3& m) {
    std::uint64_t r[4] = {};
    if (!Call("GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", {ped.first, ped.second, PackXY(w), hcv_f2u(w.z)}, r)) return false;
    m = {hcv_u2f(r[0]), hcv_u2f(r[0] >> 32), hcv_u2f(r[1])};
    return Finite(m);
}
// from's model space -> to's (eight natives)
bool AffineOf(const PedKey& from, const PedKey& to, Affine& A) {
    const V3 pts[4] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    V3 q[4];
    for (int i = 0; i < 4; ++i) {
        Vec3f w;
        if (!ModelToWorld(from, pts[i], w) || !WorldToModel(to, w, q[i])) return false;
    }
    A.o = q[0], A.ex = Sub(q[1], q[0]), A.ey = Sub(q[2], q[0]), A.ez = Sub(q[3], q[0]), A.ok = true;
    return true;
}
// The inverse of an affine map (its 3x3 part inverted)
bool Invert(const Affine& A, Affine& I) {
    const V3 c0 = Cross(A.ey, A.ez), c1 = Cross(A.ez, A.ex), c2 = Cross(A.ex, A.ey);
    const float det = Dot(A.ex, c0);
    if (!(std::fabs(det) > 1e-6f)) return false;
    const float k = 1.0f / det;
    // rows of the inverse are c0, c1, c2 (scaled): x' = k (c0 . v) ...; as columns:
    I.ex = Mul(V3{c0.x, c1.x, c2.x}, k), I.ey = Mul(V3{c0.y, c1.y, c2.y}, k), I.ez = Mul(V3{c0.z, c1.z, c2.z}, k);
    const V3 o = Mul(V3{Dot(c0, A.o), Dot(c1, A.o), Dot(c2, A.o)}, -k);
    I.o = o, I.ok = true;
    return true;
}

// ---- deriving a person's limbs (one a tick)

const char* const kLimbParts[2][3] = {{"upperarm", "forearm", "hand"}, {"thigh", "calf", "foot"}};
int RootBone(int kind, char side, int role) {
    static const int kArmB[2][3] = {{fit::bLUpper, fit::bLFore, fit::bLHand}, {fit::bRUpper, fit::bRFore, fit::bRHand}};
    static const int kLegB[2][3] = {{fit::bLThigh, fit::bLCalf, fit::bLFoot}, {fit::bRThigh, fit::bRCalf, fit::bRFoot}};
    return (kind == fit::kArm ? kArmB : kLegB)[side == 'r'][role];
}


// One limb into the person's staging (its edit list, its finger joints with their full grips): false: why (left out)
bool DeriveOne(Who& w, LimbAsk& L, std::string& why) {
    std::uintptr_t arr = 0;
    if (!ReadArrayHead(w.state, w.posed, arr) || w.arr.size() < static_cast<std::size_t>(w.posed) * 2 + 1) { why = "the skeleton changed"; return false; }
    std::vector<fit::Named> named;
    std::string text;
    for (int r = 0; r < 3; ++r) {
        const int b = RootBone(L.kind, L.side, r);
        fit::Named n;
        pose::Xf x;
        if (w.bidx[b] < 0 || !ReadBone(arr, w.posed, w.bidx[b], x, false, &n.slot)) {
            why = std::string("no posed bone ") + fit::kBoneNames[b] + " on " + w.name;
            return false;
        }
        n.bidx = w.bidx[b], n.role = r;
        named.push_back(n);
        char t[96];
        std::snprintf(t, sizeof t, "%s%s bone %d slot %d", text.empty() ? "" : ", ", fit::kBoneNames[b], n.bidx, n.slot);
        text += t;
    }
    // a hand with a shape: its finger joints by name (the thumb's 01 and 02, each finger's k1, k2, k3), each finger's
    // full grip from its own lengths in this pose (the distal bone has no child: 0.6 of the middle one, as the files')
    if (L.kind == fit::kArm && L.pose != fit::kPoseNone) {
        const pose::Xf& hand = w.arr[w.posed + 1 + named[2].slot];
        const V3 palmMid = Add(Of(hand.p), Rot(hand.r, fit::EndPoint(fit::kPalm, L.side))), along = Rot(hand.r, V3{1, 0, 0});
        for (int f = 0; f < 5; ++f) {
            int slot[3] = {-1, -1, -1}, bidx[3] = {-1, -1, -1};
            const int joints = f == 0 ? 2 : 3;
            for (int j = 0; j < joints; ++j) {
                char nm[32];
                std::snprintf(nm, sizeof nm, "skel_%c_finger%d%d", L.side, f, j + 1);
                bidx[j] = pose::BoneIndex(w.ped, nm);
                pose::Xf x;
                if (bidx[j] < 0 || !ReadBone(arr, w.posed, bidx[j], x, false, &slot[j])) slot[j] = -1;
            }
            fit::Flex flex;
            if (f > 0 && slot[0] >= 0 && slot[1] >= 0 && slot[2] >= 0) {
                const V3 p1 = Of(w.arr[w.posed + 1 + slot[0]].p), p2 = Of(w.arr[w.posed + 1 + slot[1]].p), p3 = Of(w.arr[w.posed + 1 + slot[2]].p);
                const float l2 = Len(Sub(p3, p2));
                flex = fit::GripFlex(Len(Sub(p2, p1)), l2, 0.6f * l2, Dot(Sub(p1, palmMid), along), g_set.shaft);
            }
            for (int j = 0; j < joints; ++j) {
                if (slot[j] < 0) continue;
                fit::Named n;
                n.slot = slot[j], n.bidx = bidx[j], n.role = fit::kFinger;
                n.joint = f == 0 ? (j == 0 ? fit::kThumbMcp : fit::kThumbIp) : j;   // kJointMcp 0, kJointPip 1, kJointDip 2
                n.full = fit::FullGrip(n.joint, flex);
                named.push_back(n);
            }
        }
    }
    fit::Person& P = w.staging;
    if (P.nLimbs >= fit::kLimbs) { why = "more than four limbs on " + std::string(w.name); return false; }
    const int keepEdits = P.nEdits;
    fit::Limb& limb = P.limb[P.nLimbs];
    limb = fit::Limb{};
    limb.kind = L.kind, limb.side = L.side;
    std::vector<int> joints;
    if (!fit::DeriveLimb(w.arr, w.posed, named, P, limb, joints, why)) {
        P.nEdits = keepEdits;
        return false;
    }
    L.joint = joints;
    L.full.assign(joints.size(), NAN);
    int shaped = 0;
    for (std::size_t i = 0; i < joints.size(); ++i)
        if (joints[i] >= 0) L.full[i] = P.e[limb.first + static_cast<int>(i)].ang, ++shaped;
    // a foot: the game's own ground point under it (IK_*_Foot), in the foot's axes, when it is a posed bone
    L.soleKnown = false;
    if (L.kind == fit::kLeg) {
        const int ik = w.bidx[L.side == 'r' ? fit::bRIkFoot : fit::bLIkFoot];
        int slot = -1;
        pose::Xf x;
        if (ik >= 0 && ReadBone(arr, w.posed, ik, x, false, &slot)) {
            const pose::Xf& foot = w.arr[w.posed + 1 + named[2].slot];
            const pose::Xf& at = w.arr[w.posed + 1 + slot];
            const V3 d = fit::InvRot(foot.r, Sub(Of(at.p), Of(foot.p)));
            L.sole = {d.x / std::max(foot.s[0], 1e-3f), d.y / std::max(foot.s[1], 1e-3f), d.z / std::max(foot.s[2], 1e-3f)};
            L.soleKnown = Finite(L.sole) && Len(L.sole) < 0.25f;
        }
    }
    limb.fingerSlot = -1;
    if (L.kind == fit::kArm) {
        const int fb = w.bidx[L.side == 'r' ? fit::bRFinger21 : fit::bLFinger21];
        int slot = -1;
        pose::Xf x;
        if (fb >= 0 && ReadBone(arr, w.posed, fb, x, false, &slot)) limb.fingerSlot = slot;
    }
    L.slot = P.nLimbs++;
    L.bones = text + "; " + std::to_string(limb.n - 3) + " bone(s) below them recomputed" + (shaped ? "; " + std::to_string(shaped) + " finger joint(s) shaped" : "") + "; " +
              std::to_string(w.posed) + " posed";
    return true;
}

bool StartDerive(Who& W) {
    fit::Clear(W.staging);
    W.staging.state = W.state, W.staging.posed = W.posed;
    W.next = 0;
    W.dirty = true;
    return pose::ReadBones(W.state, W.posed, W.arr);
}

// One limb of person w this tick; true when all of its limbs are done (its edit lists then in use)
bool DeriveStep(Session& S, int w) {
    Who& W = S.who[w];
    int count = 0;
    for (LimbAsk& L : S.limbs) {
        if (L.person != w || count++ < W.next) continue;
        std::string why;
        L.slot = -1;
        if (!DeriveOne(W, L, why)) Log("fit: %s left out: %s", L.text.c_str(), why.c_str());
        ++W.next;
        return false;
    }
    W.cur = W.staging;
    W.dirty = false;
    W.arr.clear();
    W.arr.shrink_to_fit();
    return true;
}

// ---- the session's life

const fit::Person& NoPerson() {
    static const fit::Person kNone{};
    return kNone;
}

void Stop(const std::string& why) {
    Session& S = g_s;
    if (S.stage != kIdle) Log("fit: off (%s)", why.c_str());
    S.stage = kIdle, S.leaving = false, S.ease = 0.0f;
    fit::Publish(0, NoPerson());
    fit::Publish(1, NoPerson());
    for (Who& w : S.who) fit::Clear(w.cur), fit::Clear(w.staging), w.arr.clear();
}

void Leave(const std::string& why) {
    if (!g_s.leaving) g_s.endWhy = why;
    g_s.leaving = true;
}

// The end's point now as the skeleton's array holds it (this person's model space)
bool EndNow(const Who& W, const LimbAsk& L, const fit::Limb& limb, V3& p) {
    std::uintptr_t arr = 0;
    pose::Xf x;
    if (!ReadArrayHead(W.state, W.posed, arr) || !ReadBone(arr, W.posed, W.bidx[RootBone(L.kind, L.side, 2)], x)) return false;
    p = Add(Of(x.p), Rot(x.r, V3{limb.point[0] * x.s[0], limb.point[1] * x.s[1], limb.point[2] * x.s[2]}));
    return true;
}

// The end from its target now (cm), by the target's kind, with the target's source as read this frame
float ErrorNow(const LimbAsk& L, const fit::Limb& limb, V3 p) {
    switch (limb.target) {
    case fit::kPoint: return Len(Sub(p, L.now[0])) * 100.0f;
    case fit::kSegment: return Len(Sub(p, fit::OnSegment(p, L.now[0], L.now[1], limb.lo, limb.hi))) * 100.0f;
    case fit::kSurface: {
        fit::Capsule c;
        c.a = L.now[0], c.b = L.now[1], c.r = limb.radius;
        return std::fabs(fit::SurfaceDistance(p, c) - limb.clearance) * 100.0f;
    }
    case fit::kPlane: return std::fabs(p.z - (limb.a[2] + limb.clearance)) * 100.0f;
    default: return 0.0f;
    }
}

// The capsule (kCaps) of a limb's lower bone (forearm, shin) or end (hand, foot), for its radius
int PushCap(int kind, char side, bool end) {
    static const char* const kName[2][2][2] = {{{"left forearm", "left hand"}, {"right forearm", "right hand"}}, {{"left shin", "left foot"}, {"right shin", "right foot"}}};
    const char* want = kName[kind == fit::kLeg][side == 'r'][end ? 1 : 0];
    for (int i = 0; i < fit::kCapCount; ++i)
        if (std::strcmp(fit::kCaps[i].name, want) == 0) return i;
    return 0;
}

// This frame's targets of person w's limbs, from the other's bones (its capsules `caps`, in its own model space)
void Targets(Session& S, int w, const fit::Capsule* caps, int nCaps) {
    Who& W = S.who[w];
    const Who& O = S.who[1 - w];
    const Affine& A = S.aff[w];
    std::uintptr_t oarr = 0;
    const bool oread = ReadArrayHead(O.state, O.posed, oarr);
    auto capOf = [&](int def, fit::Capsule& c) {
        for (int i = 0; i < nCaps; ++i)
            if (caps[i].def == def) { c = caps[i]; return true; }
        return false;
    };
    // the other's torso, pelvis, thighs and head (push-out keeps the limbs out of them), in this person's model space
    W.cur.nOther = 0;
    if (A.ok)
        for (int i = 0; i < nCaps && W.cur.nOther < fit::kOther; ++i) {
            const int k = fit::kCaps[caps[i].def].kind;
            if (k != fit::kCapTorso && k != fit::kCapPelvis && k != fit::kCapThigh && k != fit::kCapHead) continue;
            fit::Capsule& c = W.cur.other[W.cur.nOther++];
            c = caps[i], c.a = Map(A, caps[i].a), c.b = Map(A, caps[i].b);
        }
    for (LimbAsk& L : S.limbs) {
        if (L.person != w || L.slot < 0 || L.slot >= W.cur.nLimbs) continue;
        fit::Limb& limb = W.cur.limb[L.slot];
        Put(L.kind == fit::kLeg && L.soleKnown ? L.sole : fit::EndPoint(L.point, L.side), limb.point);
        limb.cap = g_set.cap, limb.clearance = g_set.clearance;
        limb.pullDown = L.kind == fit::kArm || L.soleKnown;   // a foot: pulled down only with the game's own sole point
        limb.nearFull = 0.5f * S.nearM, limb.nearZero = S.nearM;
        bool ok = A.ok && oread;
        V3 src[2];
        if (L.chainHand) {
            ok = ok && O.bones.ok[fit::bChainBase] && O.bones.ok[fit::bChainTip];
            if (ok) src[0] = Map(A, Of(O.bones.x[fit::bChainBase].p)), src[1] = Map(A, Of(O.bones.x[fit::bChainTip].p));
            limb.target = fit::kSegment, limb.lo = L.mid ? 0.5f : 0.25f, limb.hi = L.mid ? 0.5f : 0.85f;
        } else if (L.target == fit::kPoint) {
            pose::Xf m;
            ok = ok && ReadBone(oarr, O.posed, L.otherBidx, m);
            if (ok) {
                const V3 p = Add(Of(m.p), L.body ? Of(L.off) : Rot(m.r, V3{L.off[0] * m.s[0], L.off[1] * m.s[1], L.off[2] * m.s[2]}));
                src[0] = src[1] = Map(A, p);
            }
            limb.target = fit::kPoint;
        } else if (L.target == fit::kSurface) {
            fit::Capsule c;
            ok = ok && capOf(L.cap, c);
            if (ok) src[0] = Map(A, c.a), src[1] = Map(A, c.b), limb.radius = c.r;
            limb.target = fit::kSurface, limb.lo = 0.0f, limb.hi = 1.0f;
        } else if (L.target == fit::kPlane) {
            ok = std::isfinite(W.ground);
            if (ok) src[0] = src[1] = V3{0.0f, 0.0f, W.ground};
            limb.target = fit::kPlane, limb.a[2] = W.ground;
            if (L.kind == fit::kLeg) limb.clearance = 0.0f;   // the sole point is the contact point (a palm: the skin's clearance)
        } else {
            limb.target = fit::kTargetNone, ok = true;
        }
        limb.pole = false;
        if (L.pole >= 0) {
            fit::Capsule c;
            limb.pole = A.ok && oread && capOf(L.pole, c);
            if (limb.pole) {
                Put(Map(A, c.a), limb.pa), Put(Map(A, c.b), limb.pb);
                limb.pradius = c.r, limb.poleFull = 0.5f * S.nearM, limb.poleZero = S.nearM;
            }
        }
        if (ok && (limb.target == fit::kPoint || limb.target == fit::kSegment || limb.target == fit::kSurface)) {
            L.lag = L.havePrev ? Len(Sub(src[0], L.prev[0])) * 100.0f : 0.0f;
            V3 pub[2] = {src[0], src[1]};
            if (L.havePrev && g_set.lead > 0.0f && limb.target != fit::kSurface)
                for (int i = 0; i < 2; ++i) pub[i] = Add(src[i], Mul(Sub(src[i], L.prev[i]), g_set.lead));
            L.prev[0] = src[0], L.prev[1] = src[1], L.havePrev = true;
            Put(pub[0], limb.a), Put(pub[1], limb.b);
        }
        if (ok) L.now[0] = src[0], L.now[1] = src[1], L.haveNow = true;
        // the weights: the ease; a hand's shape with them (its joints' flexion from the pose and the grip setting)
        const float ease = fit::Smooth(S.ease);
        limb.weight = L.haveNow && limb.target != fit::kTargetNone ? L.weight * ease : 0.0f;
        limb.poleWeight = limb.pole ? L.weight * ease : 0.0f;
        limb.fingers = L.pose != fit::kPoseNone ? L.weight * ease : 0.0f;
        for (std::size_t i = 0; i < L.joint.size() && limb.first + static_cast<int>(i) < W.cur.nEdits; ++i)
            if (L.joint[i] >= 0) W.cur.e[limb.first + static_cast<int>(i)].ang = fit::PoseAngle(L.pose, L.joint[i], L.full[i], g_set.grip);
        // push-out: the lower bone's and the end's radii (the capsules' own, by sex), the end's tip, the anchor exempt
        limb.push = g_set.push, limb.pushWeight = ease, limb.pushGen = S.gen;
        const int lower = PushCap(L.kind, L.side, false), end = PushCap(L.kind, L.side, true);
        limb.pushR[0] = W.male ? fit::kCaps[lower].rm : fit::kCaps[lower].rf;
        limb.pushR[1] = W.male ? fit::kCaps[end].rm : fit::kCaps[end].rf;
        Put(L.kind == fit::kArm ? V3{0.085f, 0.004f, 0.0f} : V3{0.14f, 0.0f, 0.0f}, limb.endTip);
        limb.exempt = L.target == fit::kSurface ? L.cap : -1;
    }
}

// The pass's report on each limb against this frame's targets (the stats of the second)
void Measure(Session& S, int w) {
    Who& W = S.who[w];
    const unsigned at = fit::g_outAt[w].load(std::memory_order_acquire);
    if (at == W.outSeen || at == W.outStart) return;
    W.outSeen = at;
    const fit::PersonOut& out = fit::g_out[w][at & 3];
    std::uintptr_t arr = 0;
    const bool arrOk = ReadArrayHead(W.state, W.posed, arr);
    for (LimbAsk& L : S.limbs) {
        if (L.person != w || L.slot < 0 || L.slot >= W.cur.nLimbs) continue;
        const fit::LimbOut& o = out.l[L.slot];
        if (!o.valid) continue;
        const fit::Limb& limb = W.cur.limb[L.slot];
        V3 p = Of(o.wrote);
        EndNow(W, L, limb, p);
        if (L.haveNow && limb.target != fit::kTargetNone && (o.weight > 0.0f || limb.target == fit::kPoint || limb.target == fit::kSegment)) {
            L.errLast = ErrorNow(L, limb, p);
            L.errSum += L.errLast, L.errMax = std::max(L.errMax, L.errLast), ++L.errN;
        }
        if (o.written && o.weight >= 0.999f) L.solveMax = std::max(L.solveMax, Len(Sub(Of(o.wrote), Of(o.target))) * 100.0f);
        L.moved = Len(Sub(Of(o.wrote), Of(o.clipPoint))) * 100.0f;
        L.weightLast = o.weight, L.reach = o.reach;
        L.clampedN += o.clamped ? 1 : 0, L.cappedN += o.capped ? 1 : 0, L.shortMax = std::max(L.shortMax, o.shortBy);
        L.pushFrames += o.pushing ? 1 : 0, L.pushNow = o.pushed;
        if (o.depth > L.pushDeep) L.pushDeep = o.depth, L.pushInto = o.into;
        pose::Xf u;
        if (o.written && arrOk && ReadBone(arr, W.posed, W.bidx[RootBone(L.kind, L.side, 0)], u, true)) {
            ++S.readN;
            S.keptN += std::fabs(u.r[0] * o.root[0] + u.r[1] * o.root[1] + u.r[2] * o.root[2] + u.r[3] * o.root[3]) > 0.99999f ? 1 : 0;
        }
    }
}

double QpcUs(std::uint64_t ticks) {
    static const double kFreq = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart > 0 ? static_cast<double>(f.QuadPart) : 1e7;
    }();
    return static_cast<double>(ticks) * 1e6 / kFreq;
}

// The line a second
std::string StateLines(Session& S, DWORD now) {
    std::string t, deepText;
    char b[512];
    const float secs = static_cast<float>(now - S.runAt) / 1000.0f;
    int limbs = 0, pushFrames = 0;
    float deepest = 0.0f;
    for (LimbAsk& L : S.limbs) {
        if (L.slot < 0) continue;
        ++limbs;
        const fit::Limb& limb = S.who[L.person].cur.limb[L.slot];
        if (limb.target == fit::kTargetNone && !limb.pole)
            std::snprintf(b, sizeof b, "%s%s: push only", t.empty() ? "" : "; ", L.text.c_str());
        else
            std::snprintf(b, sizeof b, "%s%s: %.1f cm now (mean %.1f, worst %.1f; solve %.1f; the target moved %.1f cm in its last frame), weight %.2f%s, reach %.0f %%, moved %.1f cm from the clip%s%s",
                          t.empty() ? "" : "; ", L.text.c_str(), L.errLast, L.errN ? L.errSum / static_cast<float>(L.errN) : 0.0f, L.errMax, L.solveMax, L.lag, L.weightLast,
                          limb.target == fit::kSurface || limb.target == fit::kPlane ? " (with its nearness)" : "", L.reach * 100.0f, L.moved,
                          L.clampedN ? (", cut short in " + std::to_string(L.clampedN) + " frame(s), by up to " + std::to_string(static_cast<int>(std::lround(L.shortMax * 1000.0f))) +
                                        " mm (the limb at its reach)")
                                           .c_str()
                                     : "",
                          L.cappedN ? ", capped" : "");
        t += b;
        if (g_set.push || L.pushNow > 1e-4f) {
            std::snprintf(b, sizeof b, ", pushed %.1f cm (%d frame(s) pushing, deepest %.1f cm%s%s)", L.pushNow * 100.0f, L.pushFrames, L.pushDeep * 100.0f,
                          L.pushInto >= 0 ? " into " : "", L.pushInto >= 0 ? CapName(S.who[1 - L.person], L.pushInto).c_str() : "");
            t += b;
            pushFrames += L.pushFrames;
            if (L.pushDeep > deepest) deepest = L.pushDeep, deepText = L.text + (L.pushInto >= 0 ? " into " + CapName(S.who[1 - L.person], L.pushInto) : "");
        }
        L.errSum = L.errMax = L.solveMax = 0.0f, L.errN = L.clampedN = L.cappedN = 0, L.shortMax = 0.0f;
        L.pushFrames = 0, L.pushDeep = 0.0f, L.pushInto = -1;
    }
    const std::uint64_t timed = fit::g_timed.load(), sum = fit::g_timeSum.load();
    const double passMean = timed > S.timedAt ? QpcUs(sum - S.sumAt) / static_cast<double>(timed - S.timedAt) : 0.0;
    S.timedAt = timed, S.sumAt = sum;
    std::string line(1024 + t.size(), '\0');
    const int n = std::snprintf(line.data(), line.size(),
                                "fit: %.0f s: %d limb(s): %s; %s; read back as written %d of %d; the pass %.1f us a skeleton (worst %.1f so far); bones: %u + %u rotation(s) "
                                "written, %u + %u recomputed (the player + the partner, last pass); the tick %.1f us (worst %.1f); %llu write(s)",
                                secs, limbs, t.c_str(),
                                g_set.push ? ("push: " + std::to_string(pushFrames) + " correction frame(s), deepest " + std::to_string(static_cast<int>(std::lround(deepest * 1000.0f))) +
                                              " mm" + (deepText.empty() ? "" : " (" + deepText + ")"))
                                                 .c_str()
                                           : "push off",
                                S.keptN, S.readN, passMean, QpcUs(fit::g_timeMax.load()), fit::g_rotated[0].load(), fit::g_rotated[1].load(), fit::g_composed[0].load(),
                                fit::g_composed[1].load(), S.tickN ? S.tickSum / S.tickN : 0.0, S.tickMax, static_cast<unsigned long long>(fit::g_writes.load()));
    line.resize(n > 0 ? std::min(static_cast<std::size_t>(n), line.size() - 1) : 0);
    S.readN = S.keptN = 0, S.tickSum = 0.0, S.tickN = 0;
    return line;
}

void LogStart(Session& S) {
    static const char* const kPointName[4] = {"the wrist joint", "the palm's middle", "the grip's axis", "the sole"};
    static const char* const kPose[5] = {"as the clip has it", "a grip", "flat", "relaxed", "auto"};
    for (const LimbAsk& L : S.limbs) {
        if (L.slot < 0) continue;
        Log("fit: on: %s: %s to it, %s; bones: %s", L.text.c_str(),
            L.kind == fit::kLeg ? (L.soleKnown ? "the game's IK_*_Foot point under the foot" : "the sole as the skeleton files have it") : kPointName[std::clamp(L.point, 0, 3)],
            L.kind == fit::kArm ? (std::string("the hand ") + kPose[std::clamp(L.pose, 0, 4)]).c_str()
                                : L.target == fit::kPlane ? (L.soleKnown ? "lifted when below the ground, pulled down only when the leg is bent" : "lifted when below the ground, never pulled down")
                                                          : "the foot as the clip turns it",
            L.bones.c_str());
    }
    char span[32] = "until the scene ends";   // a scene's session (kSceneSeconds): no time of its own
    if (S.seconds < kSceneSeconds) std::snprintf(span, sizeof span, "%.0f s", S.seconds);
    Log("fit: weight %.2f, %s, eased in over %.1f s; an end moves at most %.0f cm; clearance %.2f cm; near %.0f cm%s", S.limbs.empty() ? 0.0f : S.limbs[0].weight, span,
        fit::kEaseSecs, g_set.cap * 100.0f, g_set.clearance * 100.0f, S.nearM * 100.0f, g_set.lead > 0.0f ? "; the targets predicted one frame on" : "");
    for (const LimbAsk& L : S.limbs)
        if (L.chainHand && L.side == 'l' && L.slot >= 0)
            Log("fit: while it runs Aim points his chain at her hand as the clip has it (%s)", g_set.aimGrip ? "its grip's axis" : "the hand's bones, as Aim does");
}

// The anchors found -> the limbs to fit (hands and feet onto their surfaces, knees as poles, the chain the hand-on-chain
// way); the lips listed only. Logs a line each.
std::vector<std::string> g_foundText;
void BuildFromFound(Session& S, const std::vector<fit::Found>& found, float nearM) {
    S.limbs.clear();
    g_foundText.clear();
    for (const fit::Found& f : found) {
        const Who& W = S.who[f.person];
        const Who& O = S.who[1 - f.person];
        const fit::EndDef& e = fit::kEnds[f.end];
        char b[320];
        const char* what = e.kind == fit::kEndLips ? " (listed, not applied: the head is a later step)" : e.kind == fit::kEndKnee ? " (the knee bent toward it, the foot stays)" : "";
        std::snprintf(b, sizeof b, "%s on %s, %.0f %% of the loop within %.0f cm, mean %.1f cm off %s%s", EndName(W, f.end).c_str(), CapName(O, f.cand).c_str(), f.share * 100.0f,
                      nearM * 100.0f, f.meanD * 100.0f, f.cand == fit::kGround ? "it" : "the surface", what);
        Log("fit: anchor found: %s", b);
        g_foundText.push_back(b);
        if (e.kind == fit::kEndLips) continue;
        const int kind = e.kind == fit::kEndHand ? fit::kArm : fit::kLeg;
        LimbAsk* L = nullptr;
        for (LimbAsk& x : S.limbs)
            if (x.person == f.person && x.kind == kind && x.side == e.side) L = &x;
        if (!L) {
            S.limbs.push_back(LimbAsk{});
            L = &S.limbs.back();
            L->person = f.person, L->kind = kind, L->side = e.side, L->fromAuto = true, L->weight = 1.0f;
            L->point = kind == fit::kArm ? fit::kPalm : fit::kSole;
            L->text = std::string(W.pos) + " " + SideName(e.side) + (kind == fit::kArm ? " hand" : " leg");
        }
        if (e.kind == fit::kEndKnee) {
            L->pole = f.cand, L->poleFound = f, L->hasPole = true;
            L->text += ", the knee toward " + CapName(O, f.cand);
            continue;
        }
        L->found = f, L->hasFound = true;
        L->text = EndName(W, f.end) + " on " + CapName(O, f.cand) + (L->hasPole ? ", the knee toward " + CapName(O, L->pole) : "");
        if (e.kind == fit::kEndHand && f.cand >= 0 && f.cand < fit::kCapCount && fit::kCaps[f.cand].kind == fit::kCapChain) {
            L->chainHand = true, L->target = fit::kSegment, L->point = fit::kGrip, L->pose = fit::kPoseGrip;
        } else if (f.cand == fit::kGround) {   // a foot, or a hand flat on the floor or the bed
            L->target = fit::kPlane, L->point = kind == fit::kArm ? fit::kPalm : fit::kSole, L->pose = kind == fit::kArm ? fit::kPoseFlat : fit::kPoseNone;
        } else {
            L->target = fit::kSurface, L->cap = f.cand, L->point = kind == fit::kArm ? fit::kPalm : fit::kSole;
            L->pose = kind == fit::kArm ? PoseForCapsule(f.cand) : fit::kPoseNone;
        }
        if (kind == fit::kArm && g_set.hand != fit::kPoseAuto) L->pose = g_set.hand;
        if (kind == fit::kArm && g_set.point != fit::kAuto) L->point = g_set.point;
    }
}

// An end the search found nothing for: what it was near ("fit: no anchor for ...")
void NearMisses(const Session& S, const std::vector<fit::Found>& found) {
    for (int p = 0; p < 2; ++p)
        for (int e = 0; e < fit::kEndCount; ++e) {
            bool has = false;
            for (const fit::Found& f : found) has = has || (f.person == p && f.end == e);
            fit::Found best;
            if (has || !fit::Best(S.search, p, e, best)) continue;
            const Who& W = S.who[p];
            const Who& O = S.who[1 - p];
            const int nc = S.search.nearestC[p][e];
            const std::string nearest = nc < 0 ? "nothing read" : std::to_string(static_cast<int>(std::lround(S.search.nearest[p][e] * 100.0f))) + " cm (" + CapName(O, nc) + ")";
            if (best.cand < 0)
                Log("fit: no anchor for %s: never within %.0f cm of anything; nearest at any time %s", EndName(W, e).c_str(), S.nearM * 100.0f, nearest.c_str());
            else
                Log("fit: no anchor for %s: at best %.0f %% of the loop within %.0f cm of %s (mean %.1f cm off), under the %.0f %% asked; nearest at any time %s",
                    EndName(W, e).c_str(), best.share * 100.0f, S.nearM * 100.0f, CapName(O, best.cand).c_str(), best.meanD * 100.0f, g_set.share * 100.0f, nearest.c_str());
        }
}

// The anchors found, kept per scene and the pair's sizes (each one's leg, in 2 cm classes), the near and the share
// asked: in memory and in fit_anchors.ini in the mod's folder (`key = person end candidate share mean`), so a position
// is searched once
// One line of fit_anchors.ini: `<key> = <person> <end> <candidate> <share> <mean>`; false: a note or a bad line
bool CacheLine(std::string line, std::string& key, fit::Found& x) {
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    if (line.empty() || line[0] == ';') return false;
    const std::size_t eq = line.rfind(" = ");
    if (eq == std::string::npos || eq == 0) return false;
    std::istringstream is(line.substr(eq + 3));
    x = fit::Found{};
    if (!(is >> x.person >> x.end >> x.cand >> x.share >> x.meanD)) return false;
    if (x.person < 0 || x.person > 1 || x.end < 0 || x.end >= fit::kEndCount || x.cand < 0 || x.cand > fit::kGround || !std::isfinite(x.share) || !std::isfinite(x.meanD)) return false;
    key = line.substr(0, eq);
    return true;
}
std::map<std::string, std::vector<fit::Found>>& Cache() {
    static std::map<std::string, std::vector<fit::Found>> cache;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::ifstream f(g_dir + "fit_anchors.ini", std::ios::binary);
        for (std::string line; std::getline(f, line);) {
            std::string key;
            fit::Found x;
            if (CacheLine(line, key, x)) cache[key].push_back(x);
        }
    }
    return cache;
}
void SaveCache() {
    std::ofstream f(g_dir + "fit_anchors.ini", std::ios::binary | std::ios::trunc);
    f << "; Hot CofVIe (fit = auto, experimental): the fit's anchors per scene | legs (cm, the player / the partner) | near | share = person end candidate share mean\n";
    for (const auto& [k, v] : Cache())
        for (const fit::Found& x : v) f << k << " = " << x.person << ' ' << x.end << ' ' << x.cand << ' ' << x.share << ' ' << x.meanD << '\n';
}
std::string CacheKey(const Session& S) {
    std::string k = g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) ? g_hcScenes[g_hc.scene].name : std::string("?");
    for (int w = 0; w < 2; ++w) {
        const fit::Bones& B = S.who[w].bones;
        int cm = 0;
        if (B.ok[fit::bLThigh] && B.ok[fit::bLCalf] && B.ok[fit::bLFoot])
            cm = 2 * static_cast<int>(std::lround(50.0f * (Len(Sub(Of(B.x[fit::bLCalf].p), Of(B.x[fit::bLThigh].p))) + Len(Sub(Of(B.x[fit::bLFoot].p), Of(B.x[fit::bLCalf].p))))));
        k += (w == 0 ? "|" : "/") + std::to_string(cm);
    }
    char b[48];
    std::snprintf(b, sizeof b, "|n%.0f|s%.0f", S.nearM * 100.0f, g_set.share * 100.0f);
    return k + b;
}

// Push-out: every arm and leg of both that has no limb yet, as a limb with no anchor of its own
void AddPushLimbs(Session& S) {
    for (int w = 0; w < 2; ++w)
        for (int kind : {fit::kArm, fit::kLeg})
            for (char side : {'l', 'r'}) {
                bool have = false;
                for (const LimbAsk& L : S.limbs) have = have || (L.person == w && L.kind == kind && L.side == side);
                if (have) continue;
                LimbAsk L;
                L.person = w, L.kind = kind, L.side = side, L.target = fit::kTargetNone, L.weight = 1.0f, L.pushOnly = true;
                L.point = kind == fit::kArm ? fit::kPalm : fit::kSole, L.pose = fit::kPoseNone;
                L.text = std::string(S.who[w].pos) + " " + SideName(side) + (kind == fit::kArm ? " arm" : " leg");
                S.limbs.push_back(L);
            }
}

// Every frame (ResearchTick); nothing unless a session is on
void Tick(DWORD now) {
    Session& S = g_s;
    if (fit::g_fault.load()) {
        if (!g_faultSaid) {
            g_faultSaid = true;
            Stop("the pass faulted: off until the game restarts");
        }
        return;
    }
    if (S.stage == kIdle) return;
    LARGE_INTEGER t0{}, t1{};
    QueryPerformanceCounter(&t0);
    const float dt = S.lastAt ? std::clamp((now - S.lastAt) / 1000.0f, 0.0f, 0.1f) : 0.0f;
    S.lastAt = now;
    for (int w = 0; w < 2; ++w)
        if (!PedExists(S.who[w].ped)) { Stop(std::string(S.who[w].name) + " is gone: nothing more is written"); return; }
    if (!SceneOn()) {
        if (S.stage != kRun) { Stop("the scene ended"); return; }
        Leave("the scene ended");
    }
    if (S.stage == kRun && !S.leaving && static_cast<LONG>(now - S.until) >= 0) Leave("its time is up");
    // the names, a dozen a frame
    if (S.stage == kResolve) {
        for (int k = 0; k < 12 && S.resolveAt < 2 * fit::kBones; ++k, ++S.resolveAt) {
            Who& W = S.who[S.resolveAt / fit::kBones];
            W.bidx[S.resolveAt % fit::kBones] = pose::BoneIndex(W.ped, fit::kBoneNames[S.resolveAt % fit::kBones]);
        }
        if (S.resolveAt < 2 * fit::kBones) return;
        for (int w = 0; w < 2; ++w) {
            Who& W = S.who[w];
            if (!ReadSkeleton(W.ped, W.state, W.posed)) { Stop(std::string("refused: ") + W.name + "'s skeleton did not read (" + pose::g_why + ")"); return; }
            Vec3f c;
            float h = 0.0f, gz = 0.0f;
            V3 m;
            W.ground = NAN;
            if (PosOf(W.ped, c, h) && GroundUnder(c, gz) && WorldToModel(W.ped, Vec3f{c.x, c.y, gz}, m)) W.ground = m.z;
        }
        // a manual limb's bones must be there
        for (const LimbAsk& L : S.limbs) {
            const Who& W = S.who[L.person];
            const Who& O = S.who[1 - L.person];
            for (int r = 0; r < 3; ++r)
                if (W.bidx[RootBone(L.kind, L.side, r)] < 0) { Stop(std::string("refused: no bone ") + fit::kBoneNames[RootBone(L.kind, L.side, r)] + " on " + W.name); return; }
            if (L.chainHand && (O.bidx[fit::bChainBase] < 0 || O.bidx[fit::bChainTip] < 0)) { Stop(std::string("refused: no chain bones on ") + O.name); return; }
        }
        S.affAt = 0;
        S.stage = S.autoMode ? kSample : kDerive;
        if (S.autoMode) {
            fit::Clear(S.search, S.nearM);
            S.sampleUntil = now + static_cast<DWORD>(S.loop * 1000.0f), S.sampleAt = 0;
            Log("fit auto (experimental): sampling one loop (%.1f s) of the two skeletons, a sample every 80 ms; ground under the player %s, under the partner %s", S.loop,
                std::isfinite(S.who[0].ground) ? "found" : "not found", std::isfinite(S.who[1].ground) ? "found" : "not found");
        } else {
            for (int w = 0; w < 2; ++w)
                if (!StartDerive(S.who[w])) { Stop("refused: the bone array did not read"); return; }
        }
    }
    // the skeletons four times a second (a changed one: its limbs derived again)
    if (static_cast<LONG>(now - S.resolvedAt) >= 250) {
        S.resolvedAt = now;
        for (int w = 0; w < 2; ++w) {
            Who& W = S.who[w];
            void* st = nullptr;
            std::uint32_t posed = 0;
            if (!ReadSkeleton(W.ped, st, posed)) { Stop(std::string(W.name) + "'s skeleton did not read"); return; }
            if (st != W.state || posed != W.posed) {
                W.state = st, W.posed = posed;
                if (S.stage >= kDerive) {
                    fit::Publish(w, NoPerson());
                    fit::Clear(W.cur);
                    if (!StartDerive(W)) { Stop("the bone array did not read"); return; }
                    if (S.stage == kRun) Log("fit: %s's skeleton changed: its limbs derived again", W.name);
                }
            }
        }
    }
    for (int w = 0; w < 2; ++w) ReadPerson(S.who[w]);
    if (!S.aff[0].ok || static_cast<LONG>(now - S.affAt) >= 100) {
        S.affAt = now;
        if (!(AffineOf(S.who[1].ped, S.who[0].ped, S.aff[0]) && Invert(S.aff[0], S.aff[1]))) S.aff[0].ok = S.aff[1].ok = false;
    }
    fit::Capsule caps[2][fit::kCapCount];
    int nCaps[2];
    for (int w = 0; w < 2; ++w) nCaps[w] = fit::BuildCapsules(S.who[w].bones, S.who[w].male, caps[w], fit::kCapCount);
    if (S.stage == kSample) {
        // the cache, before the first sample (once both legs read: the key holds the pair's sizes)
        if (S.cacheKey.empty() && S.search.samples[0] == 0 && S.who[0].bones.ok[fit::bLFoot] && S.who[1].bones.ok[fit::bLFoot]) {
            S.cacheKey = CacheKey(S);
            const auto it = Cache().find(S.cacheKey);
            if (!S.fresh && it != Cache().end()) {
                Log("fit auto (experimental): %zu anchor(s) from the cache (%s)", it->second.size(), S.cacheKey.c_str());
                g_found = it->second, g_foundNear = S.nearM;
                BuildFromFound(S, it->second, S.nearM);
                if (g_set.push) AddPushLimbs(S);
                if (S.limbs.empty()) { Stop("fit auto (experimental): nothing to apply"); return; }
                for (int w = 0; w < 2; ++w)
                    if (!StartDerive(S.who[w])) { Stop("the bone array did not read"); return; }
                S.stage = kDerive;
                return;
            }
        }
        if (S.aff[0].ok && static_cast<LONG>(now - S.sampleAt) >= 80) {
            S.sampleAt = now;
            for (int w = 0; w < 2; ++w) {
                fit::Capsule mapped[fit::kCapCount];
                const int o = 1 - w;
                for (int i = 0; i < nCaps[o]; ++i) mapped[i] = caps[o][i], mapped[i].a = Map(S.aff[w], caps[o][i].a), mapped[i].b = Map(S.aff[w], caps[o][i].b);
                fit::Sample(S.search, w, S.who[w].bones, mapped, nCaps[o], S.who[w].ground);
            }
        }
        if (static_cast<LONG>(now - S.sampleUntil) < 0) return;
        if (S.search.samples[0] < 15) { Stop("fit auto (experimental): too few samples (" + std::to_string(S.search.samples[0]) + ")"); return; }
        const std::vector<fit::Found> found = fit::Results(S.search, g_set.share);
        Log("fit auto (experimental): %d sample(s) over %.1f s; %zu anchor(s) found", S.search.samples[0], S.loop, found.size());
        g_found = found, g_foundNear = S.nearM;
        BuildFromFound(S, found, S.nearM);
        NearMisses(S, found);
        if (S.cacheKey.empty()) S.cacheKey = CacheKey(S);
        Cache()[S.cacheKey] = found;
        SaveCache();
        if (g_set.push) AddPushLimbs(S);
        if (S.limbs.empty()) { Stop("fit auto (experimental): nothing to apply"); return; }
        for (int w = 0; w < 2; ++w)
            if (!StartDerive(S.who[w])) { Stop("the bone array did not read"); return; }
        S.stage = kDerive;
        return;
    }
    // the edit lists, one limb a frame (while one person's are derived again, the other's limbs go on)
    bool deriving = false;
    for (int w = 0; w < 2 && !deriving; ++w)
        if (S.who[w].dirty) {
            deriving = true;
            if (DeriveStep(S, w)) S.who[w].outSeen = S.who[w].outStart = fit::g_outAt[w].load();
        }
    if (S.stage == kDerive && deriving) return;
    if (S.stage == kDerive) {
        int ok = 0;
        for (const LimbAsk& L : S.limbs) ok += L.slot >= 0 ? 1 : 0;
        if (!ok) { Stop("refused: no limb could be fitted"); return; }
        S.stage = kRun, S.runAt = now, S.until = now + static_cast<DWORD>(S.seconds * 1000.0f), S.logAt = now, S.ease = 0.0f;
        S.tickSum = S.tickMax = 0.0, S.tickN = 0, S.timedAt = fit::g_timed.load(), S.sumAt = fit::g_timeSum.load();
        pose::InstallPass();
        LogStart(S);
    }
    S.ease = fit::EaseStep(S.ease, dt, !S.leaving);
    if (S.leaving && S.ease <= 0.0f) { Stop(S.endWhy); return; }
    for (int w = 0; w < 2; ++w) {
        if (S.who[w].dirty) continue;
        Targets(S, w, caps[1 - w], nCaps[1 - w]);
        Measure(S, w);
        fit::Publish(w, S.who[w].cur);
    }
    QueryPerformanceCounter(&t1);
    const double us = QpcUs(static_cast<std::uint64_t>(t1.QuadPart - t0.QuadPart));
    S.tickSum += us, ++S.tickN, S.tickMax = std::max(S.tickMax, us);
    if (static_cast<LONG>(now - S.logAt) >= 1000) {
        S.logAt = now;
        Log("%s", StateLines(S, now).c_str());
    }
}

// Emptied in place (a Session is about 45 KB: never a temporary on the game thread's stack)
void Reset(Session& S) {
    S.stage = kIdle, S.leaving = S.autoMode = false, S.endWhy.clear();
    S.nearM = 0.05f, S.seconds = 20.0f, S.loop = 4.2f;
    S.startedAt = S.until = S.lastAt = S.resolvedAt = S.logAt = S.sampleAt = S.sampleUntil = S.affAt = S.runAt = 0;
    S.ease = 0.0f, S.resolveAt = 0;
    S.limbs.clear();
    fit::Clear(S.search, 0.05f);
    S.aff[0] = S.aff[1] = Affine{};
    S.readN = S.keptN = 0, S.tickSum = S.tickMax = 0.0, S.tickN = 0, S.timedAt = S.sumAt = 0;
    S.fresh = false, S.cacheKey.clear();
    for (Who& w : S.who) {
        w.ped = {0, 0}, w.name = w.pos = "", w.male = false;
        for (int& b : w.bidx) b = -1;
        w.state = nullptr, w.posed = 0, w.ground = NAN;
        for (bool& o : w.bones.ok) o = false;
        fit::Clear(w.cur), fit::Clear(w.staging);
        w.dirty = true, w.next = 0, w.arr.clear(), w.outSeen = w.outStart = 0;
    }
}

// A session for the running scene's pair: false (and the reason logged) when it cannot be
bool Begin(Session& S, bool autoMode, float seconds, float nearM) {
    if (fit::g_fault.load()) { Log("fit: refused: the pass faulted earlier: off until the game restarts"); return false; }
    if (!pose::Ready()) {
        Log("fit: refused: the pose pass is not hooked (%s)", !pose::HostHas() ? "this host has no set_pose_after: restart with the new host" : "the host could not hook the pass");
        return false;
    }
    if (!SceneOn()) { Log("fit: refused: no scene is playing"); return false; }
    const PedKey player = PlayerPed(), partner = g_hc.partner;
    if (!PedExists(player) || !PedExists(partner)) { Log("fit: refused: the player or the partner is not in the world"); return false; }
    if (!AdultPed(player) || !AdultPed(partner)) { Log("fit: refused: the adult check did not pass for both"); return false; }
    if (S.stage != kIdle) Stop("a new session");
    Reset(S);
    S.who[0].ped = player, S.who[1].ped = partner;
    S.who[0].name = "the player", S.who[1].name = "the partner";
    S.who[0].male = IsMale(player), S.who[1].male = IsMale(partner);
    for (int w = 0; w < 2; ++w)
        S.who[w].pos = S.who[0].male != S.who[1].male ? (S.who[w].male ? "his" : "her") : (w == 0 ? "the player's" : "the partner's");
    S.autoMode = autoMode, S.seconds = seconds, S.nearM = nearM;
    S.gen = ++g_gen;
    LARGE_INTEGER f{};
    QueryPerformanceFrequency(&f);
    fit::g_qpcFreq.store(f.QuadPart);
    const int lvl = std::clamp(g_hc.level, 0, 4);
    S.loop = std::clamp(g_hc.seconds > 0.0f ? g_hc.seconds / kHcRate[lvl] : 4.2f, 2.0f, 8.0f);
    S.stage = kResolve, S.startedAt = GetTickCount(), S.lastAt = S.startedAt, S.resolvedAt = S.startedAt;
    return true;
}

// ---------------------------------------------------------------- the scene's own fit

bool SceneOn() { return g_hc.on && g_hc.state == 0 && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()); }

int g_sceneIdx = -1;      // the scene the running session is for
int g_askedIdx = -1;      // the position a session was last begun (or refused) for: not begun again while it plays (a
                          // session that stopped by itself stays stopped); forgotten when the scene ends or the option goes off

// A session for the running scene's kind: hand-on-chain (the giver's left hand round his chain, slid onto it) or auto
// (EXPERIMENTAL: the anchors searched over one loop, or taken from fit_anchors.ini)
bool BeginScene(int kind) {
    Session& S = g_s;
    if (kind == kHcFitAuto) {
        if (!Begin(S, true, kSceneSeconds, 0.05f)) return false;
        Log("fit auto (experimental): on: near 5 cm, share %.0f %%", g_set.share * 100.0f);
        return true;
    }
    if (!Begin(S, false, kSceneSeconds, 0.05f)) return false;
    // him: the one of the pair with the chain's bones (the player first, as Aim); the hand is the other's
    const bool playerHas = pose::BoneIndex(S.who[0].ped, "mh_c_penisbase") > 0, partnerHas = !playerHas && pose::BoneIndex(S.who[1].ped, "mh_c_penisbase") > 0;
    if (!playerHas && !partnerHas) {
        Stop("refused: nobody of the pair has the chain's bones now (dressed, or no such body)");
        return false;
    }
    LimbAsk L;
    L.kind = fit::kArm, L.weight = 1.0f;
    L.person = playerHas ? 1 : 0, L.side = 'l', L.chainHand = true, L.mid = false, L.target = fit::kSegment;
    L.point = fit::kGrip, L.pose = fit::kPoseGrip;
    L.text = std::string(S.who[L.person].pos) + " left hand round " + S.who[1 - L.person].pos + " chain (slid onto it, the stroke kept)";
    S.limbs.push_back(L);
    Log("fit: asked: %s", L.text.c_str());
    return true;
}

// Every frame (core_frame.inl): the running scene's `fit =` with the option "Fit to partner" on: a session from once the
// scene plays its loop (not during a Cinematic stage clip), eased out when the scene ends, stops or changes position
// (the next position starts its own); nothing else ever starts one
void SceneTick(DWORD now) {
    Session& S = g_s;
    const bool on = SceneOn();
    const int kind = on ? g_hcScenes[g_hc.scene].fit : kHcFitNone;
    const bool want = g_hcFit && on && kind != kHcFitNone && !CinHolds() && now - g_hc.startedAt > 500 && !fit::g_fault.load();
    if (!on || !g_hcFit) g_askedIdx = -1;   // the next scene, or the option on again, asks afresh
    if (S.stage != kIdle && (!want || g_hc.scene != g_sceneIdx)) {
        if (S.stage == kRun) Leave(!g_hcFit ? "the option is off" : !on ? "the scene ended" : "another position");
        else Stop(!on ? "the scene ended" : "another position");
    }
    if (S.stage == kIdle && want && g_hc.scene != g_askedIdx) {
        g_sceneIdx = g_askedIdx = g_hc.scene;
        BeginScene(kind);   // refused: its line said why
    }
    Tick(now);
}

// The session's state (`fit`)
void StateCommand() {
    Session& S = g_s;
    if (fit::g_fault.load()) Log("fit: off until the game restarts (the pass faulted)");
    else if (S.stage == kIdle) Log("fit: idle (the option %s; %llu write(s) so far)", g_hcFit ? "on" : "off", static_cast<unsigned long long>(fit::g_writes.load()));
    else if (S.stage != kRun) Log("fit: %s", S.stage == kResolve ? "finding the bones" : S.stage == kSample ? "sampling the loop (fit auto)" : "deriving the limbs");
    else Log("%s", StateLines(S, GetTickCount()).c_str());
}

}  // namespace fitscene

// Aim while a hand-on-chain limb runs on her left hand: where the clip has her palm (the middle of her hand's bone and
// her middle finger's first joint, as Aim reads it), in the world; false: Aim as it is (the two would chase each other)
bool FitAuthoredHand(const PedKey& her, Vec3f& out) {
    const fitscene::Session& S = fitscene::g_s;
    if (S.stage != fitscene::kRun) return false;
    for (const fitscene::LimbAsk& L : S.limbs) {
        if (!L.chainHand || L.side != 'l' || L.slot < 0 || !(S.who[L.person].ped == her)) continue;
        const unsigned at = fit::g_outAt[L.person].load(std::memory_order_acquire);
        if (at == S.who[L.person].outStart) return false;   // no report of this run yet
        const fit::LimbOut& o = fit::g_out[L.person][at & 3].l[L.slot];
        if (!o.valid) return false;
        const fit::V3 w = fit::Of(o.clipEnd);
        const fit::V3 p = fitscene::g_set.aimGrip ? fit::Of(o.clipPoint) : o.finger ? fit::Mul(fit::Add(w, fit::Of(o.clipFinger)), 0.5f) : w;
        return fitscene::ModelToWorld(her, p, out);
    }
    return false;
}
