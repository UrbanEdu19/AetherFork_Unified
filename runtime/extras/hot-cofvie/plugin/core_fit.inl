// Part of hotcofvie_core.cpp: the fit pass (DESIGN-fit-pass.md beside the repository; the owner's idea, 2026-12-16:
// "a default way we could handle collision between limbs and position relative to partner locations so the animations
// can maybe just adjust to partner"). Written on the research branch to be LIFTED AS IS into the mod: this file has the
// math, the body capsules, the hand shapes, the pass (one writer after the game's pose pass) and the anchor search's
// counting; no command, no option and no log line (the scene driver core_fitscene.inl drives it in the mod; the research
// tool core_research_fit.inl on research/on-dev), and nothing in it calls a native. Seen in the game 2026-12-16 (step 1:
// one arm, "Standing, hand").
//
// What the pass does, per person, per limb (two arms, two legs at most): the limb's end point (a hand's palm or grip,
// a foot's sole) is brought to a target given in this person's model space by an analytic two-bone solve (the clip's
// limb plane swung to the target, the middle joint bent by the law of cosines, a soft reach); the end bone keeps the
// orientation the clip gives it; a hand's fingers take a shape (a grip round a shaft, a flat palm, a relaxed hand) by
// their flexion, blended by the weight; the bones below the limb are recomputed. Targets: a point, a segment (the clip's
// end slid onto it: a stroke along a shaft is kept), a capsule's surface (the clip's end pulled onto it at a clearance,
// only while the clip already has it near: a weight from the clip's own distance), the ground plane (a foot); a middle
// joint (a knee) can be bent toward a capsule's surface too (a pole). Writer order 250 (core_pose.inl's dispatcher):
// after Aim (100: another skeleton's bones) and the body shape (200: it may scale bones above a limb; the solve takes the
// limb as shaped), before the tongue (300).
//
// The tick publishes one Person per skeleton (a ring of eight, read by reference for microseconds: the body shape's
// way); the pass checks the skeleton (state, posed count, the slot table at every named bone's index), writes, and
// reports what the clip had (LimbOut) for the tick and for Aim. A fault: g_fault, the tick turns everything off.

namespace fit {

// ---------------------------------------------------------------- small vector math

struct V3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
inline V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 Mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Len(V3 a) { return std::sqrt(Dot(a, a)); }
inline bool Finite(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline V3 Of(const float* p) { return {p[0], p[1], p[2]}; }
inline void Put(V3 v, float* p) { p[0] = v.x, p[1] = v.y, p[2] = v.z; }
inline V3 Lerp(V3 a, V3 b, float t) { return Add(a, Mul(Sub(b, a), t)); }
inline bool Unit(V3 a, V3& out) {
    const float n = Len(a);
    if (!(n > 1e-6f) || !std::isfinite(n)) return false;
    out = Mul(a, 1.0f / n);
    return true;
}
inline V3 Rot(const float* q, V3 v) {
    const float in[3] = {v.x, v.y, v.z};
    float o[3];
    pose::QRot(q, in, o);
    return {o[0], o[1], o[2]};
}
inline V3 InvRot(const float* q, V3 v) {
    const float c[4] = {-q[0], -q[1], -q[2], q[3]};
    return Rot(c, v);
}
inline bool QNorm(float* q) {
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (!(n > 1e-6f) || !std::isfinite(n)) return false;
    for (int k = 0; k < 4; ++k) q[k] /= n;
    return true;
}
inline void AxisAngle(V3 n, float a, float* q) {
    const float s = std::sin(a * 0.5f);
    q[0] = n.x * s, q[1] = n.y * s, q[2] = n.z * s, q[3] = std::cos(a * 0.5f);
}
// some unit vector square to a unit vector
inline V3 AnyPerp(V3 d) {
    const V3 t = std::fabs(d.x) < 0.9f ? V3{1.0f, 0.0f, 0.0f} : V3{0.0f, 1.0f, 0.0f};
    V3 p;
    if (!Unit(Cross(d, t), p)) p = {0.0f, 0.0f, 1.0f};
    return p;
}
// the shortest turn taking unit a to unit b (half a turn about `axis`, a unit vector square to a, when they are opposite)
inline void RotBetween(V3 a, V3 b, V3 axis, float* q) {
    const float d = Dot(a, b);
    if (d < -0.99999f) {
        q[0] = axis.x, q[1] = axis.y, q[2] = axis.z, q[3] = 0.0f;
        return;
    }
    const V3 c = Cross(a, b);
    q[0] = c.x, q[1] = c.y, q[2] = c.z, q[3] = 1.0f + d;
    if (!QNorm(q)) q[0] = q[1] = q[2] = 0.0f, q[3] = 1.0f;
}

// The point of segment a-b nearest p, kept within [lo, hi] of the way from a to b
inline V3 OnSegment(V3 p, V3 a, V3 b, float lo, float hi) {
    const V3 ab = Sub(b, a);
    const float l2 = Dot(ab, ab);
    float t = l2 > 1e-10f ? Dot(Sub(p, a), ab) / l2 : 0.5f;
    if (!std::isfinite(t)) t = 0.5f;
    return Add(a, Mul(ab, std::clamp(t, lo, hi)));
}

// The distance between segments p1-q1 and p2-q2, and the nearest points (tools/body_clip.py's _closest)
float SegSeg(V3 p1, V3 q1, V3 p2, V3 q2, V3& c1, V3& c2) {
    const V3 d1 = Sub(q1, p1), d2 = Sub(q2, p2), r = Sub(p1, p2);
    const float a = Dot(d1, d1), e = Dot(d2, d2), f = Dot(d2, r);
    float s = 0.0f, t = 0.0f;
    if (a < 1e-12f && e < 1e-12f) {
        s = t = 0.0f;
    } else if (a < 1e-12f) {
        s = 0.0f, t = std::clamp(f / e, 0.0f, 1.0f);
    } else {
        const float c = Dot(d1, r);
        if (e < 1e-12f) {
            t = 0.0f, s = std::clamp(-c / a, 0.0f, 1.0f);
        } else {
            const float b = Dot(d1, d2), den = a * e - b * b;
            s = den > 1e-12f ? std::clamp((b * f - c * e) / den, 0.0f, 1.0f) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) t = 0.0f, s = std::clamp(-c / a, 0.0f, 1.0f);
            else if (t > 1.0f) t = 1.0f, s = std::clamp((b - c) / a, 0.0f, 1.0f);
        }
    }
    c1 = Add(p1, Mul(d1, s)), c2 = Add(p2, Mul(d2, t));
    return Len(Sub(c1, c2));
}

// 1 when d <= full, 0 when d >= zero, smoothstep between (full >= zero: always 1)
inline float NearWeight(float d, float full, float zero) {
    if (!(zero > full)) return 1.0f;
    if (!std::isfinite(d)) return 0.0f;
    const float t = std::clamp((zero - d) / (zero - full), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

constexpr float kEaseSecs = 0.4f;
inline float Smooth(float e) {
    e = std::clamp(e, 0.0f, 1.0f);
    return e * e * (3.0f - 2.0f * e);
}
inline float EaseStep(float e, float dt, bool in) { return std::clamp(e + (in ? dt : -dt) / kEaseSecs, 0.0f, 1.0f); }

// ---------------------------------------------------------------- the two-bone solve

constexpr float kKnee = 0.94f, kTop = 0.995f, kMinReach = 0.2f;   // of the limb's full length
// The reach used for a target d from the root joint (full: the limb's length; clip: how far the clip's own end is): d
// itself up to 94 % (or the clip's own reach, if further), then eased toward 99.5 % (never straight: a straight limb's
// middle joint has no side and pops); slope 1 at the knee, so no kink
inline float SoftReach(float d, float full, float clip = 0.0f) {
    // (2026-12-16) never short of where the clip itself reaches: a standing leg is at 97 to 99 % of its reach, and cut
    // to the soft curve it lifted its foot 2 cm the moment it was touched at all; from the clip's own reach on, eased
    const float knee = std::max(kKnee * full, std::min(clip, 0.999f * full)), top = std::max(kTop * full, knee + 1e-4f);
    if (!(d > knee)) return d;
    const float span = top - knee;
    return knee + span * (1.0f - std::exp(-(d - knee) / span));
}

struct LimbSolve {
    float qRoot[4] = {0.0f, 0.0f, 0.0f, 1.0f}, qMid[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // model-space turns: new = q * old
    V3 mid, end;             // where the middle joint and the end joint land
    float reach = 0.0f;      // the target's distance from the root joint in limb lengths (before the clamp)
    bool clamped = false;    // the reach was cut (too far, or nearer than 20 % of the limb)
};

// All in one model space: the root joint S (shoulder, hip), the middle E (elbow, knee) and the end W (wrist, ankle) as
// the clip has them, the end's target T. The limb's plane as the clip has it is swung with the shortest turn from S->W
// to S->T (so the middle joint keeps its side relative to the limb), then the middle joint bent about that plane's
// normal so the end lands on the line S->T at the soft-clamped reach; the lower bone turns about the same normal (a
// hinge, as the pose builder's _limb). hint: the way the middle joint points when the clip's limb is straight (an arm:
// the upper arm's -y, the elbow's outside; a leg: the thigh's +y, the knee's front). pole (may be null): a point the
// middle joint is bent toward, with poleWeight 0..1 (a knee anchor). False (identity turns): a bone of no length or a
// number not finite.
bool SolveLimb(V3 S, V3 E, V3 W, V3 T, V3 hint, const V3* pole, float poleWeight, LimbSolve& o) {
    o = LimbSolve{};
    if (!Finite(S) || !Finite(E) || !Finite(W) || !Finite(T)) return false;
    const V3 se = Sub(E, S), ew = Sub(W, E);
    const float a = Len(se), b = Len(ew);
    if (!(a > 1e-3f) || !(b > 1e-3f)) return false;
    const float full = a + b;
    V3 dirW;
    if (!Unit(Sub(W, S), dirW) && !Unit(se, dirW)) return false;
    const V3 to = Sub(T, S);
    const float lt = Len(to);
    o.reach = lt / full;
    V3 dirT;
    if (!Unit(to, dirT)) dirT = dirW;   // the target at the root joint: along the clip's own line
    const float lmin = std::max(std::fabs(a - b) + 1e-3f, kMinReach * full);
    const float L = std::max(SoftReach(lt, full, Len(Sub(W, S))), lmin);
    o.clamped = std::fabs(L - lt) > 1e-4f;
    // the middle joint's way from the root-end line, as the clip has it (a straight limb: the hint)
    const V3 pA = Sub(se, Mul(dirW, Dot(se, dirW)));
    V3 pAn;
    if (Len(pA) < 1e-3f * a || !Unit(pA, pAn)) {
        if (!Unit(Sub(hint, Mul(dirW, Dot(hint, dirW))), pAn)) pAn = AnyPerp(dirW);
    }
    float qF[4];
    RotBetween(dirW, dirT, pAn, qF);
    V3 pl = Rot(qF, pAn);
    pl = Sub(pl, Mul(dirT, Dot(pl, dirT)));
    if (!Unit(pl, pl)) pl = AnyPerp(dirT);
    if (pole && poleWeight > 0.0f && Finite(*pole)) {   // bent toward a point (a knee anchor), as much as its weight
        V3 pp;
        const V3 sp = Sub(*pole, S);
        if (Unit(Sub(sp, Mul(dirT, Dot(sp, dirT))), pp)) {
            const float w = std::min(poleWeight, 1.0f);
            V3 m;
            if (Unit(Add(Mul(pl, 1.0f - w), Mul(pp, w)), m)) pl = m;
            else if (w >= 0.5f) pl = pp;
        }
    }
    V3 n;
    if (!Unit(Cross(dirT, pl), n)) return false;   // a turn about n by +x takes dirT toward the pole
    const V3 se1 = Rot(qF, se);
    const float a1 = std::acos(std::clamp((a * a + L * L - b * b) / (2.0f * a * L), -1.0f, 1.0f));
    // the swing, then a turn about the line S->T that brings the clip's plane onto the pole's (0 without a pole),
    // then the bend in that plane
    float qP[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    {
        const V3 sp = Sub(se1, Mul(dirT, Dot(se1, dirT)));
        V3 from;
        if (Unit(sp, from)) {
            const float ang = std::atan2(Dot(dirT, Cross(from, pl)), Dot(from, pl));
            AxisAngle(dirT, ang, qP);
        }
    }
    float qPF[4];
    pose::QMul(qP, qF, qPF);
    const V3 se2 = Rot(qPF, se);
    const float a2 = std::atan2(Dot(se2, pl), Dot(se2, dirT));
    float qB[4];
    AxisAngle(n, a1 - a2, qB);   // the clip's upper bone at a2 from the line (toward the pole), brought to a1
    pose::QMul(qB, qPF, o.qRoot);
    if (!QNorm(o.qRoot)) return false;
    o.mid = Add(S, Rot(o.qRoot, se));
    o.end = Add(S, Mul(dirT, L));
    const V3 v = Rot(o.qRoot, ew), u = Sub(o.end, o.mid);
    // the lower bone: the turn that takes it from where the upper bone's turn left it to the end (about the plane's
    // normal when it lies in the plane; the shortest turn otherwise: a clip whose lower bone leaves its plane)
    V3 vn, un;
    float qE[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (Unit(v, vn) && Unit(u, un)) RotBetween(vn, un, n, qE);
    pose::QMul(qE, o.qRoot, o.qMid);
    if (!QNorm(o.qMid) || !Finite(o.mid) || !Finite(o.end)) {
        o = LimbSolve{};
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- the end points and the hand shapes

// The point of an end bone that is put on the target, in the bone's own axes (the skeleton files' rest pose, the pose
// builder's conventions): a hand's x runs along the fingers, its palm toward +z on the left hand and -z on the right;
// the wrist joint; the palm's middle (the builder's PALM_AT: 5 cm along the fingers, 2 cm toward the palm); the grip's
// axis (where the middle of what a closed hand holds runs: 2.5 cm further, as the builder puts her hand on the shaft).
// A foot: the game's own ground point under it (IK_*_Foot / PH_*_Foot: on the ground in the rest pose).
enum Point { kAuto = -1, kWrist = 0, kPalm = 1, kGrip = 2, kSole = 3 };
inline V3 EndPoint(int point, char side) {
    if (point == kWrist) return {};
    if (point == kSole) return {0.095f, -0.056f, 0.0f};
    const float z = point == kGrip ? 0.045f : 0.020f;
    return {0.050f, 0.004f, side == 'r' ? -z : z};
}
inline V3 PalmNormal(char side) { return {0.0f, 0.0f, side == 'r' ? -1.0f : 1.0f}; }   // in the hand's axes

enum HandPose { kPoseNone = 0, kPoseGrip, kPoseFlat, kPoseRelaxed, kPoseAuto };
enum Joint { kJointMcp = 0, kJointPip = 1, kJointDip = 2, kThumbMcp = 3, kThumbIp = 4 };
struct Flex {
    float mcp = 0.0f, pip = 0.0f, dip = 0.0f;   // radians of flexion at each joint
};
constexpr float kDeg = 0.0174532925f;
constexpr float kFingerThick = 0.016f;   // a finger's thickness (m): the grip's circle runs through the fingers' middles
// A grip round a shaft of `diameter` (m), from one finger's lengths: its proximal, middle and distal phalanx (l1..l3)
// and how far its knuckle lies past the palm's middle along the hand (knuckle). The fingers lie round the shaft as a
// polygon whose sides touch a circle of radius R = shaft + half a finger: a side of length l turns 2 atan(l / 2R)
// about the shaft's axis; each joint bends by half of each side next to it; the knuckle adds half the turn of the
// palm's part past its contact (atan(knuckle / R)). The thinner the shaft, the more each joint bends.
Flex GripFlex(float l1, float l2, float l3, float knuckle, float diameter) {
    const float R = std::max(0.005f, diameter * 0.5f + kFingerThick * 0.5f);
    auto side = [R](float l) { return 2.0f * std::atan(std::max(0.0f, l) / (2.0f * R)); };
    const float p1 = side(l1), p2 = side(l2), p3 = side(l3);
    Flex f;
    f.mcp = 0.5f * std::atan(std::max(0.0f, knuckle) / R) + 0.5f * p1;
    f.pip = 0.5f * (p1 + p2);
    f.dip = 0.5f * (p2 + p3);
    const float cap = 110.0f * kDeg;   // no joint past 110 degrees (a fist's)
    f.mcp = std::min(f.mcp, cap), f.pip = std::min(f.pip, cap), f.dip = std::min(f.dip, cap);
    return f;
}
// A joint's full grip (radians): a finger's from its own GripFlex, the thumb's fixed (it closes over the fingers)
inline float FullGrip(int joint, const Flex& f) {
    static const float kThumbGrip[2] = {30.0f * kDeg, 35.0f * kDeg};
    return joint == kJointMcp ? f.mcp : joint == kJointPip ? f.pip : joint == kJointDip ? f.dip : joint == kThumbMcp || joint == kThumbIp ? kThumbGrip[joint - kThumbMcp] : NAN;
}
// The flexion a joint is brought to (radians), for a pose; grip: from the flat hand's (amount 0) to the joint's full
// grip (amount 1: the driver's grip setting); NAN: the pose leaves that joint as the clip has it
float PoseAngle(int pose, int joint, float fullGrip, float amount) {
    static const float kFlat[5] = {6.0f, 8.0f, 5.0f, 5.0f, 5.0f}, kRelaxed[5] = {20.0f, 30.0f, 15.0f, 10.0f, 15.0f};
    if (joint < 0 || joint > 4) return NAN;
    if (pose == kPoseFlat) return kFlat[joint] * kDeg;
    if (pose == kPoseRelaxed) return kRelaxed[joint] * kDeg;
    if (pose != kPoseGrip || !std::isfinite(fullGrip)) return NAN;
    return kFlat[joint] * kDeg + (fullGrip - kFlat[joint] * kDeg) * std::clamp(amount, 0.0f, 1.0f);
}
// A finger joint's flexion as the clip has it: the child bone's x (the finger's way) in its parent's axes, its angle
// from the parent's x toward u (the palm's way in the parent's axes, square to the parent's x)
inline float Flexion(const float* localR, V3 u) {
    const V3 v = Rot(localR, V3{1.0f, 0.0f, 0.0f});
    return std::atan2(Dot(v, u), v.x);
}

// ---------------------------------------------------------------- the bodies as capsules

// The bones a person is read by (lower-case names: the game's bone index by name). Ends and capsules index this list.
enum Bone {
    bPelvis, bSpine0, bSpine3, bSpine5, bSpine6, bNeck0, bHead,
    bLThigh, bLCalf, bLFoot, bLToe, bRThigh, bRCalf, bRFoot, bRToe,
    bLUpper, bLFore, bLHand, bLFinger21, bRUpper, bRFore, bRHand, bRFinger21,
    bChainBase, bChainTip, bLipsL, bLipsR, bLIkFoot, bRIkFoot,
    kBones
};
const char* const kBoneNames[kBones] = {
    "skel_pelvis", "skel_spine0", "skel_spine3", "skel_spine5", "skel_spine6", "skel_neck0", "skel_head",
    "skel_l_thigh", "skel_l_calf", "skel_l_foot", "skel_l_toe0", "skel_r_thigh", "skel_r_calf", "skel_r_foot", "skel_r_toe0",
    "skel_l_upperarm", "skel_l_forearm", "skel_l_hand", "skel_l_finger21", "skel_r_upperarm", "skel_r_forearm", "skel_r_hand", "skel_r_finger21",
    "mh_c_penisbase", "mh_c_penistip", "fb_teeth_l_incisor00_bot", "fb_teeth_r_incisor00_bot", "ik_l_foot", "ik_r_foot"};

// A capsule: from `a` toward its next bone `at` of the way (or `up` m along the bone's own x: the head's top), to `b`
// likewise; radius by sex; moved `front` and `left` along the frame bone's own y and z (the spine's and the head's y is
// the body's front, z its left: the skeleton files' rest pose). Tools/body_clip.py's table, in the game's bones.
enum CapKind { kCapTorso, kCapPelvis, kCapThigh, kCapHead, kCapLimb, kCapChain };
struct CapEnd {
    int bone, to;   // to: -1 the bone itself
    float t;
};
struct CapDef {
    const char* name;
    CapEnd a, b;
    float rm, rf, front, left, up;   // up: b is `up` m along a's own x (0: b as given)
    int kind;
};
const CapDef kCaps[] = {
    {"hips", {bLThigh, -1, 0}, {bRThigh, -1, 0}, 0.095f, 0.105f, 0, 0, 0, kCapPelvis},
    {"belly", {bSpine0, -1, 0}, {bSpine3, -1, 0}, 0.095f, 0.09f, 0.04f, 0.05f, 0, kCapTorso},
    {"belly", {bSpine0, -1, 0}, {bSpine3, -1, 0}, 0.095f, 0.09f, 0.04f, -0.05f, 0, kCapTorso},
    {"chest", {bSpine3, -1, 0}, {bSpine6, -1, 0}, 0.11f, 0.095f, 0.065f, 0.06f, 0, kCapTorso},
    {"chest", {bSpine3, -1, 0}, {bSpine6, -1, 0}, 0.11f, 0.095f, 0.065f, -0.06f, 0, kCapTorso},
    {"breasts", {bSpine5, -1, 0}, {bSpine5, -1, 0}, 0.0f, 0.06f, 0.13f, 0.07f, 0, kCapTorso},
    {"breasts", {bSpine5, -1, 0}, {bSpine5, -1, 0}, 0.0f, 0.06f, 0.13f, -0.07f, 0, kCapTorso},
    {"shoulders", {bLUpper, -1, 0}, {bRUpper, -1, 0}, 0.05f, 0.045f, 0, 0, 0, kCapTorso},
    {"neck", {bNeck0, -1, 0}, {bHead, -1, 0}, 0.05f, 0.045f, 0, 0, 0, kCapHead},
    {"head", {bHead, -1, 0}, {bHead, -1, 0}, 0.095f, 0.09f, 0, 0, 0.12f, kCapHead},
    {"left thigh", {bLThigh, -1, 0}, {bLThigh, bLCalf, 0.6f}, 0.075f, 0.075f, 0, 0, 0, kCapThigh},
    {"left knee", {bLThigh, bLCalf, 0.6f}, {bLCalf, -1, 0}, 0.055f, 0.05f, 0, 0, 0, kCapThigh},
    {"left shin", {bLCalf, -1, 0}, {bLFoot, -1, 0}, 0.045f, 0.04f, 0, 0, 0, kCapLimb},
    {"left foot", {bLFoot, -1, 0}, {bLToe, -1, 0}, 0.035f, 0.032f, 0, 0, 0, kCapLimb},
    {"right thigh", {bRThigh, -1, 0}, {bRThigh, bRCalf, 0.6f}, 0.075f, 0.075f, 0, 0, 0, kCapThigh},
    {"right knee", {bRThigh, bRCalf, 0.6f}, {bRCalf, -1, 0}, 0.055f, 0.05f, 0, 0, 0, kCapThigh},
    {"right shin", {bRCalf, -1, 0}, {bRFoot, -1, 0}, 0.045f, 0.04f, 0, 0, 0, kCapLimb},
    {"right foot", {bRFoot, -1, 0}, {bRToe, -1, 0}, 0.035f, 0.032f, 0, 0, 0, kCapLimb},
    {"left upper arm", {bLUpper, -1, 0}, {bLFore, -1, 0}, 0.05f, 0.042f, 0, 0, 0, kCapLimb},
    {"left forearm", {bLFore, -1, 0}, {bLHand, -1, 0}, 0.038f, 0.032f, 0, 0, 0, kCapLimb},
    {"left hand", {bLHand, -1, 0}, {bLFinger21, -1, 0}, 0.025f, 0.022f, 0, 0, 0, kCapLimb},
    {"right upper arm", {bRUpper, -1, 0}, {bRFore, -1, 0}, 0.05f, 0.042f, 0, 0, 0, kCapLimb},
    {"right forearm", {bRFore, -1, 0}, {bRHand, -1, 0}, 0.038f, 0.032f, 0, 0, 0, kCapLimb},
    {"right hand", {bRHand, -1, 0}, {bRFinger21, -1, 0}, 0.025f, 0.022f, 0, 0, 0, kCapLimb},
    {"chain", {bChainBase, -1, 0}, {bChainTip, -1, 0}, 0.018f, 0.0f, 0, 0, 0, kCapChain},
};
constexpr int kCapCount = static_cast<int>(std::size(kCaps));

// A person's bones this frame (model space, one person's own): ok[i] false when the bone did not read
struct Bones {
    pose::Xf x[kBones];
    bool ok[kBones] = {};
};
struct Capsule {
    V3 a, b;
    float r = 0.0f;
    int def = -1;   // kCaps index
};
// The capsules a person's bones give (male: rm, female: rf; a capsule with a bone missing or radius 0 is left out)
int BuildCapsules(const Bones& B, bool male, Capsule* out, int room) {
    int n = 0;
    auto at = [&](const CapEnd& e, V3& p) {
        if (!B.ok[e.bone]) return false;
        p = Of(B.x[e.bone].p);
        if (e.to >= 0) {
            if (!B.ok[e.to]) return false;
            p = Lerp(p, Of(B.x[e.to].p), e.t);
        }
        return true;
    };
    for (int i = 0; i < kCapCount && n < room; ++i) {
        const CapDef& d = kCaps[i];
        const float r = male ? d.rm : d.rf;
        if (!(r > 0.0f)) continue;
        Capsule c;
        if (!at(d.a, c.a)) continue;
        if (d.up > 0.0f) c.b = Add(c.a, Rot(B.x[d.a.bone].r, V3{d.up, 0.0f, 0.0f}));
        else if (!at(d.b, c.b)) continue;
        if (d.front != 0.0f || d.left != 0.0f) {
            const V3 off = Rot(B.x[d.a.bone].r, V3{0.0f, d.front, d.left});
            c.a = Add(c.a, off), c.b = Add(c.b, off);
        }
        c.r = r, c.def = i;
        out[n++] = c;
    }
    return n;
}
// How far p is outside a capsule (negative: inside), and the nearest point on its axis
inline float SurfaceDistance(V3 p, const Capsule& c, V3* axis = nullptr) {
    const V3 q = OnSegment(p, c.a, c.b, 0.0f, 1.0f);
    if (axis) *axis = q;
    return Len(Sub(p, q)) - c.r;
}

// ---------------------------------------------------------------- the pass

enum LimbKind { kArm = 0, kLeg = 1 };
enum Role { kBelow = -1, kRoot = 0, kMid = 1, kEnd = 2, kFinger = 3 };
enum TargetKind { kTargetNone = 0, kPoint, kSegment, kSurface, kPlane };
constexpr int kLimbs = 4, kPool = 400;
struct Edit {
    std::int32_t slot = -1, parent = -1;   // parent: the slot of an earlier edit, or -1 (the root: its parent as posed)
    std::int32_t bidx = -1, role = kBelow;  // bidx: the game's bone index (named bones only)
    float ang = 0.0f;                       // a finger joint: the flexion it is brought to (radians)
};
struct Limb {
    int kind = kArm;
    char side = 'l';
    int first = 0, n = 0;                   // its edits in the person's pool
    int at[3] = {-1, -1, -1};               // pool indices of the root, middle and end bones
    int target = kTargetNone;
    float a[3] = {}, b[3] = {};             // point; segment / capsule ends; plane: a[2] the ground's height
    float radius = 0.0f, lo = 0.0f, hi = 1.0f;
    float clearance = 0.0075f;              // surface / plane: m off it
    float nearFull = 0.0f, nearZero = 0.0f; // surface / plane: the clip's distance under which the weight is 1, over which 0
    float point[3] = {};                    // the end's point in its bone's axes
    float weight = 0.0f;                    // with the ease (0: the end left where the clip has it)
    float cap = 0.30f;                      // the end moved at most this far from the clip's place (m)
    bool pole = false;                      // the middle joint bent toward a capsule's surface (a knee anchor)
    float pa[3] = {}, pb[3] = {};
    float pradius = 0.0f, poleWeight = 0.0f, poleFull = 0.0f, poleZero = 0.0f;
    float fingers = 0.0f;                   // a hand's shape: its weight (0: the clip's fingers)
    int fingerSlot = -1;                    // the middle finger's first joint (Aim's palm), -1 none
    // push-out (layer B): the lower bone's and the end's capsules (radii; the end's tip in its own axes) kept out of the
    // other's body (Person::other); exempt: the capsule the limb is anchored to (its own contact is the anchor's)
    bool push = false;
    float pushWeight = 0.0f;
    float pushR[2] = {0.035f, 0.025f};
    float endTip[3] = {0.085f, 0.004f, 0.0f};
    int exempt = -1;
    std::uint32_t pushGen = 0;              // a new value: the push's state starts again (a new session)
    // the ground (kPlane): an end below it is always lifted; one above it pulled down only when pullDown (a hand; a foot
    // whose sole is the game's own IK point) and, a leg, when the clip's leg is bent (under 90 % of its reach: a standing
    // leg cannot reach further down; the hips would have to move)
    bool pullDown = false;
};
constexpr int kOther = 16;                  // the other's body capsules a person's limbs are kept out of
struct Person {
    void* state = nullptr;
    std::uint32_t posed = 0;
    int nLimbs = 0;
    Limb limb[kLimbs];
    int nOther = 0;
    Capsule other[kOther];                  // the other's torso, pelvis, thighs and head, in this person's model space
    int nEdits = 0;
    Edit e[kPool];
};
struct LimbOut {   // this person's model space
    float clipPoint[3] = {}, clipEnd[3] = {}, clipMid[3] = {}, clipFinger[3] = {}, target[3] = {}, wrote[3] = {};
    float root[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // the root bone's local rotation as written (the tick reads it back)
    float reach = 0.0f, nearW = 0.0f, weight = 0.0f;
    float depth = 0.0f, pushed = 0.0f;      // push-out: the deepest the limb sank into the other (m, after its anchor), the push now (m)
    float shortBy = 0.0f;                   // the reach cut short: how far the end joint stays from its target (m)
    int into = -1;                          // the other's capsule of that depth (kCaps)
    bool finger = false, clamped = false, capped = false, written = false, valid = false, pushing = false;
};
struct PersonOut {
    LimbOut l[kLimbs];
};

Person g_snap[2][8];                    // per person slot, published whole, round robin; the pass reads one by reference
std::atomic<unsigned> g_snapAt[2] = {{0}, {0}};
std::atomic<void*> g_state[2] = {{nullptr}, {nullptr}};
PersonOut g_out[2][4];
std::atomic<unsigned> g_outAt[2] = {{0}, {0}};
std::atomic<bool> g_fault{false};
std::atomic<std::uint64_t> g_writes{0}, g_skips{0};
// the pass's own time (every 8th call on a published skeleton): QueryPerformanceCounter ticks
std::atomic<std::uint64_t> g_timed{0}, g_timeSum{0}, g_timeMax{0}, g_calls{0};
std::atomic<std::uint32_t> g_composed[2] = {{0}, {0}};   // bones recomputed in each person's last pass
std::atomic<std::uint32_t> g_rotated[2] = {{0}, {0}};    // bones whose rotation was written in each person's last pass
std::atomic<std::int64_t> g_qpcFreq{0};                  // QueryPerformanceFrequency, set by the tick (the pass asks nothing)

// ---- push-out (layer B): the limbs' lower bones and ends kept out of the other's body
constexpr float kPushStart = 0.01f, kPushStop = 0.0f;   // hysteresis: pushing from 1 cm deep, until clear
constexpr float kPushSmooth = 0.15f, kPushStep = 0.03f, kPushMax = 0.15f;   // critically damped: 90 % there in 0.15 s; at most 3 cm a frame, 15 cm in all
// The push's state per person and limb: written by the pass only (one skeleton is posed by one thread at a time)
struct PushState {
    V3 off, vel;
    bool active = false;
    std::int64_t last = 0;
    std::uint32_t gen = 0;
};
PushState g_push[2][kLimbs];
float g_testDt = -1.0f;   // selftests only: the push's frame time (< 0: the clock's)
// The deepest of a limb's lower bone (mid -> end, radius r0) and end (end -> tip, r1) in the other's capsules; the way
// out (unit, from the other's nearest point to ours) and where along the lower bone (t: 0 the middle joint .. 1 the end;
// the end's: 1). Exempt: a capsule not tested. 0: none deeper than nothing.
struct Depth {
    float depth = 0.0f, t = 1.0f;
    V3 out;
    int into = -1;
};
Depth Deepest(V3 mid, V3 end, V3 tip, float r0, float r1, bool endToo, const Capsule* other, int n, int exempt) {
    Depth best;
    for (int i = 0; i < n; ++i) {
        const Capsule& c = other[i];
        if (c.def == exempt) continue;
        for (int seg = 0; seg < (endToo ? 2 : 1); ++seg) {
            const V3 a = seg == 0 ? mid : end, b = seg == 0 ? end : tip;
            V3 c1, c2;
            const float d = (seg == 0 ? r0 : r1) + c.r - SegSeg(a, b, c.a, c.b, c1, c2);
            if (d <= best.depth) continue;
            V3 out;
            if (!Unit(Sub(c1, c2), out)) continue;   // the axes cross: no shortest way out
            best.depth = d, best.out = out, best.into = c.def;
            const float l = Len(Sub(b, a));
            best.t = seg == 1 ? 1.0f : l > 1e-4f ? std::clamp(Len(Sub(c1, a)) / l, 0.0f, 1.0f) : 1.0f;
        }
    }
    return best;
}
// The smoothed push toward `want` (Game Programming Gems 4's critically damped smoothing, stable for any dt): `settle`
// seconds to 90 % of a step (a critically damped spring is there when omega t = 3.89), at most `step` a frame
V3 PushToward(PushState& ps, V3 want, float dt, float settle, float step) {
    const float omega = 3.89f / std::max(settle, 1e-3f), x = omega * dt, e = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
    const V3 change = Sub(ps.off, want);
    const V3 temp = Mul(Add(ps.vel, Mul(change, omega)), dt);
    ps.vel = Mul(Sub(ps.vel, Mul(temp, omega)), e);
    V3 next = Add(want, Mul(Add(change, temp), e));
    const V3 d = Sub(next, ps.off);
    const float l = Len(d);
    if (l > step) next = Add(ps.off, Mul(d, step / l)), ps.vel = Mul(d, (step / l) / std::max(dt, 1e-3f));
    if (!Finite(next)) next = {}, ps.vel = {};
    return next;
}

// One limb: 1 written, 0 left alone (renumbered, degenerate, nothing to do)
int WriteLimb(int who, int li, pose::Xf* bones, pose::Xf* model, std::uint32_t posed, const std::int16_t* table, const Person& P, const Limb& L, LimbOut& o,
              std::uint32_t& composed, std::uint32_t& rotated) {
    o = LimbOut{};
    if (L.n < 3 || L.first < 0 || L.first + L.n > P.nEdits || L.first + L.n > kPool) return 0;
    for (int k = 0; k < 3; ++k)
        if (L.at[k] < L.first || L.at[k] >= L.first + L.n) return 0;
    for (int i = L.first; i < L.first + L.n; ++i) {
        const Edit& e = P.e[i];
        if (e.slot < 0 || static_cast<std::uint32_t>(e.slot) >= posed) return 0;
        if (e.parent >= static_cast<int>(posed)) return 0;
        if (e.role != kBelow && (e.bidx < 0 || e.bidx >= 4096 || table[e.bidx] != e.slot)) return 0;   // renumbered
    }
    if (L.fingerSlot >= static_cast<int>(posed)) return 0;
    const pose::Xf& U = model[P.e[L.at[0]].slot];
    const pose::Xf& F = model[P.e[L.at[1]].slot];
    const pose::Xf& H = model[P.e[L.at[2]].slot];
    const V3 S = Of(U.p), E = Of(F.p), W = Of(H.p);
    const V3 hp{L.point[0] * H.s[0], L.point[1] * H.s[1], L.point[2] * H.s[2]};
    const V3 off = Rot(H.r, hp);
    const V3 G = Add(W, off);   // the clip's end point
    V3 tgt = G;
    float nearW = 1.0f;
    switch (L.target) {
    case kPoint: tgt = Of(L.a); break;
    case kSegment: tgt = OnSegment(G, Of(L.a), Of(L.b), L.lo, L.hi); break;
    case kSurface: {
        const V3 c = OnSegment(G, Of(L.a), Of(L.b), L.lo, L.hi);
        V3 nrm;
        if (!Unit(Sub(G, c), nrm)) { nearW = 0.0f; break; }
        nearW = NearWeight(Len(Sub(G, c)) - L.radius, L.nearFull, L.nearZero);
        tgt = Add(c, Mul(nrm, L.radius + L.clearance));
        break;
    }
    case kPlane: {
        const float d = G.z - (L.a[2] + L.clearance);
        const float limb = Len(Sub(E, S)) + Len(Sub(W, E));
        const bool straight = L.kind == kLeg && limb > 1e-3f && Len(Sub(W, S)) >= 0.9f * limb;
        nearW = d <= 0.0f ? 1.0f : L.pullDown && !straight ? NearWeight(d, L.nearFull, L.nearZero) : 0.0f;   // lifted always; pulled down only so
        tgt = {G.x, G.y, L.a[2] + L.clearance};
        break;
    }
    default: nearW = 0.0f; break;
    }
    V3 mv = Sub(Sub(tgt, off), W);   // the end joint's way to its target
    const float ml = Len(mv);
    const bool capped = ml > L.cap;
    if (capped) mv = Mul(mv, L.cap / ml);
    const float w = std::clamp(L.weight, 0.0f, 1.0f) * nearW;
    // the middle joint toward a capsule (a knee anchor): the point on its surface nearest the clip's middle joint
    V3 polePt;
    float pw = 0.0f;
    if (L.pole) {
        const V3 c = OnSegment(E, Of(L.pa), Of(L.pb), 0.0f, 1.0f);
        V3 nrm;
        if (Unit(Sub(E, c), nrm)) {
            pw = std::clamp(L.poleWeight, 0.0f, 1.0f) * NearWeight(Len(Sub(E, c)) - L.pradius, L.poleFull, L.poleZero);
            polePt = Add(c, Mul(nrm, L.pradius + L.clearance));
        }
    }
    LimbSolve s;
    const V3 hint = Rot(U.r, L.kind == kLeg ? V3{0.0f, 1.0f, 0.0f} : V3{0.0f, -1.0f, 0.0f});
    V3 T = Add(W, Mul(mv, w));
    bool solved = SolveLimb(S, E, W, T, hint, pw > 0.0f ? &polePt : nullptr, pw, s);
    // push-out, on the limb as its anchor leaves it: how deep its lower bone (and end) sink into the other's body; past
    // 1 cm (until clear) the push follows the way out, smoothed; an anchored limb keeps its end on the anchor (its end is
    // not tested, its elbow or knee turned away as a pole), a free one has its end moved out
    PushState& ps = g_push[who & 1][li & 3];
    if (ps.gen != L.pushGen) ps = PushState{}, ps.gen = L.pushGen;
    bool pushing = false;
    if ((L.push || Len(ps.off) > 1e-4f) && P.nOther > 0 && P.nOther <= kOther) {
        const bool anchored = L.target != kTargetNone && w > 0.0f;
        const bool moved = solved && (w > 0.0f || pw > 0.0f);
        const V3 m = moved ? s.mid : E, e = moved ? s.end : W;
        const V3 tip = Add(e, Rot(H.r, V3{L.endTip[0] * H.s[0], L.endTip[1] * H.s[1], L.endTip[2] * H.s[2]}));
        const Depth d = L.push ? Deepest(m, e, tip, L.pushR[0], L.pushR[1], !anchored, P.other, P.nOther, L.exempt) : Depth{};
        if (d.depth > kPushStart) ps.active = true;
        else if (d.depth <= kPushStop) ps.active = false;
        V3 want;
        if (ps.active && L.push) want = Mul(d.out, std::min(kPushMax, d.depth / std::max(d.t, 0.5f)) * std::clamp(L.pushWeight, 0.0f, 1.0f));
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const std::int64_t f = g_qpcFreq.load(std::memory_order_relaxed);
        const float dt = g_testDt >= 0.0f ? g_testDt
                         : ps.last && f > 0 ? std::clamp(static_cast<float>(now.QuadPart - ps.last) / static_cast<float>(f), 0.0f, 0.1f) : 1.0f / 60.0f;
        ps.last = now.QuadPart;
        ps.off = PushToward(ps, want, dt, kPushSmooth, kPushStep);
        o.depth = d.depth, o.into = d.into, o.pushed = Len(ps.off), o.pushing = ps.active;
        if (o.pushed > 1e-4f) {
            pushing = true;
            // the middle joint turned away from the body (an anchored limb: only that, its end stays on the anchor; a free
            // one when the contact is nearer its middle joint than its end), a free limb's end moved out
            V3 dir;
            if ((anchored || d.t < 0.6f) && Unit(ps.off, dir)) {
                polePt = Add(m, Mul(dir, 0.3f));
                pw = std::max(pw, std::clamp(o.pushed / 0.03f, 0.0f, 1.0f));
            }
            if (!anchored) T = Add(T, ps.off);
            solved = SolveLimb(S, E, W, T, hint, pw > 0.0f ? &polePt : nullptr, pw, s);
        }
    }
    Put(G, o.clipPoint), Put(W, o.clipEnd), Put(E, o.clipMid), Put(tgt, o.target), Put(G, o.wrote);
    o.reach = s.reach, o.clamped = s.clamped, o.capped = capped, o.nearW = nearW, o.weight = w, o.valid = true;
    if (solved && s.clamped) o.shortBy = Len(Sub(T, s.end));
    if (L.fingerSlot >= 0) o.finger = true, Put(Of(model[L.fingerSlot].p), o.clipFinger);
    const float wf = std::clamp(L.fingers, 0.0f, 1.0f) * (L.target == kSurface || L.target == kPlane ? nearW : 1.0f);
    const bool turn = solved && (w > 0.0f || pw > 0.0f || pushing);
    if (!turn && !(wf > 0.0f)) return 0;
    const V3 palm = Rot(H.r, PalmNormal(L.side));   // the hand keeps its orientation: the clip's palm
    for (int i = L.first; i < L.first + L.n; ++i) {
        const Edit& e = P.e[i];
        pose::Xf local = bones[e.slot], parent;
        if (e.parent >= 0) parent = model[e.parent];
        else pose::ParentOf(model[e.slot], bones[e.slot], parent);
        if (e.role == kRoot || e.role == kMid || e.role == kEnd) {
            if (turn) {
                float want[4] = {model[e.slot].r[0], model[e.slot].r[1], model[e.slot].r[2], model[e.slot].r[3]};   // the end: as the clip has it
                if (e.role == kRoot) pose::QMul(s.qRoot, model[e.slot].r, want);
                else if (e.role == kMid) pose::QMul(s.qMid, model[e.slot].r, want);
                const float pc[4] = {-parent.r[0], -parent.r[1], -parent.r[2], parent.r[3]};
                float r[4];
                pose::QMul(pc, want, r);
                if (QNorm(r)) {
                    for (int k = 0; k < 4; ++k) local.r[k] = r[k];
                    ++rotated;
                }
            }
        } else if (e.role == kFinger && wf > 0.0f && std::isfinite(e.ang)) {
            // the joint's flexion (toward the palm, in its parent's axes) brought to its pose's
            const V3 np = InvRot(parent.r, palm);
            V3 u, h;
            if (Unit(V3{0.0f, np.y, np.z}, u) && Unit(Cross(V3{1.0f, 0.0f, 0.0f}, u), h)) {
                const float d = (e.ang - Flexion(local.r, u)) * wf;
                float q[4], r[4];
                AxisAngle(h, d, q);
                pose::QMul(q, local.r, r);
                if (QNorm(r)) {
                    for (int k = 0; k < 4; ++k) local.r[k] = r[k];
                    ++rotated;
                }
            }
        }
        pose::Xf m;
        pose::Compose(parent, local, m);
        bones[e.slot] = local;
        model[e.slot] = m;
        ++composed;
    }
    const pose::Xf& H2 = model[P.e[L.at[2]].slot];
    Put(Add(Of(H2.p), Rot(H2.r, hp)), o.wrote);
    for (int k = 0; k < 4; ++k) o.root[k] = bones[P.e[L.at[0]].slot].r[k];
    o.written = true;
    return 1;
}

int Write(int who, void* state, const Person& P, PersonOut& out, std::uint32_t& composed, std::uint32_t& rotated) {
    const std::uint32_t posed = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(state) + 0x1D8);
    pose::Xf* bones = *reinterpret_cast<pose::Xf**>(state);
    if (!bones || posed != P.posed || posed == 0 || posed > 4096 || P.nLimbs < 0 || P.nLimbs > kLimbs || P.nEdits > kPool) return 0;
    const std::int16_t* table = reinterpret_cast<const std::int16_t*>(reinterpret_cast<const char*>(bones) + static_cast<std::size_t>(posed) * 0x60 + 0x30);
    pose::Xf* model = bones + posed + 1;
    int wrote = 0;
    for (int i = 0; i < P.nLimbs; ++i) wrote += WriteLimb(who, i, bones, model, posed, table, P, P.limb[i], out.l[i], composed, rotated);
    return wrote;
}

void Apply(int w, void* state, const Person& P) {
    const bool timed = (g_calls.fetch_add(1, std::memory_order_relaxed) & 7) == 0;
    LARGE_INTEGER t0{}, t1{};
    if (timed) QueryPerformanceCounter(&t0);
    __try {
        const unsigned at = g_outAt[w].load(std::memory_order_relaxed) + 1;
        PersonOut& out = g_out[w][at & 3];
        std::uint32_t composed = 0, rotated = 0;
        if (Write(w, state, P, out, composed, rotated)) g_writes.fetch_add(1, std::memory_order_relaxed);
        else g_skips.fetch_add(1, std::memory_order_relaxed);
        g_outAt[w].store(at, std::memory_order_release);
        g_composed[w].store(composed, std::memory_order_relaxed);
        g_rotated[w].store(rotated, std::memory_order_relaxed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_fault.store(true);
        g_state[0].store(nullptr);
        g_state[1].store(nullptr);
        return;
    }
    if (timed) {
        QueryPerformanceCounter(&t1);
        const std::uint64_t d = static_cast<std::uint64_t>(t1.QuadPart - t0.QuadPart);
        g_timed.fetch_add(1, std::memory_order_relaxed);
        g_timeSum.fetch_add(d, std::memory_order_relaxed);
        std::uint64_t m = g_timeMax.load(std::memory_order_relaxed);
        while (d > m && !g_timeMax.compare_exchange_weak(m, d, std::memory_order_relaxed)) {
        }
    }
}

// On the game's worker threads, in the dispatcher's order (core_pose.inl PassAll)
void FitPass(void* state) {
    if (!state || g_fault.load(std::memory_order_relaxed)) return;   // a fault: nothing more, whatever the tick publishes
    for (int w = 0; w < 2; ++w) {
        if (state != g_state[w].load(std::memory_order_relaxed)) continue;
        const Person& P = g_snap[w][g_snapAt[w].load(std::memory_order_acquire) & 7];
        if (P.state == state && P.nLimbs > 0) Apply(w, state, P);
    }
}
HC_AFTER_PASS(250, "fit", FitPass)

// Emptied in place (a Person is about 9 KB: never a temporary on the game thread's stack)
inline void Clear(Person& p) { p.state = nullptr, p.posed = 0, p.nLimbs = 0, p.nOther = 0, p.nEdits = 0; }

// The tick's hand-over (a person with no limb: nothing published, at once)
void Publish(int w, const Person& p) {
    if (p.nLimbs <= 0) g_composed[w].store(0), g_rotated[w].store(0);   // nothing of this person written now
    const unsigned n = g_snapAt[w].load(std::memory_order_relaxed) + 1;
    g_snap[w][n & 7] = p;
    g_snapAt[w].store(n, std::memory_order_release);
    g_state[w].store(p.nLimbs > 0 ? p.state : nullptr, std::memory_order_release);
}

// ---------------------------------------------------------------- the edit lists (the tick)

inline bool MatchesParent(const pose::Xf& P, const pose::Xf& L, const pose::Xf& M) {
    pose::Xf c;
    pose::Compose(P, L, c);
    const float dx = c.p[0] - M.p[0], dy = c.p[1] - M.p[1], dz = c.p[2] - M.p[2];
    const float dot = std::fabs(c.r[0] * M.r[0] + c.r[1] * M.r[1] + c.r[2] * M.r[2] + c.r[3] * M.r[3]);
    return dx * dx + dy * dy + dz * dz < 0.002f * 0.002f && dot > 0.9995f;
}

struct Named {
    int slot = -1, bidx = -1, role = kBelow;
    int joint = -1;     // a finger joint (Joint)
    float full = NAN;   // a finger joint: its full grip (FullGrip), kept in the edit's ang until the tick sets the pose's
};
// One limb's edit list, appended to the pool: the root, middle and end bones (in `named`, with any finger joints), in
// slot order from the root's, each bone's parent the slot of an earlier edit (parent * local matched against the stored
// model-space transform: v is the skeleton's array as read, `posed` local transforms then posed + 1 model-space ones),
// the bones below them included. The middle's parent must be the root and the end's the middle (else the limb would
// come apart). False: why.
bool DeriveLimb(const std::vector<pose::Xf>& v, std::uint32_t posed, const std::vector<Named>& named, Person& P, Limb& L, std::vector<int>& joints,
                std::string& why) {
    int rootSlot = -1;
    for (const Named& n : named)
        if (n.role == kRoot) rootSlot = n.slot;
    if (rootSlot < 0 || v.size() < static_cast<std::size_t>(posed) * 2 + 1) { why = "no root bone"; return false; }
    L.first = P.nEdits, L.n = 0, L.at[0] = L.at[1] = L.at[2] = -1;
    joints.clear();
    for (int j = rootSlot; j < static_cast<int>(posed); ++j) {
        const Named* isNamed = nullptr;
        for (const Named& n : named)
            if (n.slot == j) isNamed = &n;
        int parent = -1;
        for (int i = L.first; i < L.first + L.n; ++i)
            if (MatchesParent(v[posed + 1 + P.e[i].slot], v[j], v[posed + 1 + j])) { parent = P.e[i].slot; break; }
        if (j != rootSlot && parent < 0) continue;
        if (P.nEdits >= kPool) { why = "more than 400 bones in this person's limbs"; return false; }
        Edit& e = P.e[P.nEdits];
        e = Edit{};
        e.slot = j, e.parent = parent;
        if (isNamed && (isNamed->role != kFinger || parent >= 0)) {
            e.bidx = isNamed->bidx, e.role = isNamed->role;
            if (e.role >= kRoot && e.role <= kEnd) L.at[e.role] = P.nEdits;
            if (e.role == kFinger) e.ang = isNamed->full;
        }
        joints.push_back(e.role == kFinger && isNamed ? isNamed->joint : -1);
        ++P.nEdits, ++L.n;
    }
    if (L.at[0] < 0 || L.at[1] < 0 || L.at[2] < 0) { why = "a bone of the limb was not reached in slot order"; return false; }
    if (P.e[L.at[0]].parent >= 0) { why = "the limb's root sits below its own middle or end"; return false; }
    if (P.e[L.at[1]].parent != P.e[L.at[0]].slot || P.e[L.at[2]].parent != P.e[L.at[1]].slot) {
        why = "the middle bone is not the root's child or the end not the middle's (parent * local did not match)";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- the anchor search (counting; the tick feeds it)

// The ends a person may touch with: hands (the palm's middle), feet (the sole), the lips, the knees (seated, kneeling
// and lying poses only)
enum EndKind { kEndHand, kEndFoot, kEndLips, kEndKnee };
struct EndDef {
    const char* name;
    int kind;
    char side;
    int bone;
};
const EndDef kEnds[] = {{"left hand", kEndHand, 'l', bLHand}, {"right hand", kEndHand, 'r', bRHand}, {"left foot", kEndFoot, 'l', bLFoot},
                        {"right foot", kEndFoot, 'r', bRFoot}, {"lips", kEndLips, 'c', bHead}, {"left knee", kEndKnee, 'l', bLCalf},
                        {"right knee", kEndKnee, 'r', bRCalf}};
constexpr int kEndCount = static_cast<int>(std::size(kEnds));
constexpr int kGround = kCapCount;   // the candidate index of the ground (feet)

// An end's point this frame (its person's model space); false: a bone did not read
bool EndAt(const Bones& B, int end, V3& p) {
    const EndDef& d = kEnds[end];
    if (d.kind == kEndLips) {   // between the lower front incisors, 1.2 cm out (Aim's HerLips, the builder's mouth())
        if (!B.ok[bLipsL] || !B.ok[bLipsR] || !B.ok[bHead]) return false;
        const V3 m = Lerp(Of(B.x[bLipsL].p), Of(B.x[bLipsR].p), 0.5f);
        V3 out;
        if (!Unit(Sub(m, Of(B.x[bHead].p)), out)) return false;
        p = Add(m, Mul(out, 0.012f));
        return true;
    }
    if (!B.ok[d.bone]) return false;
    const pose::Xf& x = B.x[d.bone];
    if (d.kind == kEndKnee) { p = Of(x.p); return true; }
    const int ik = d.side == 'r' ? bRIkFoot : bLIkFoot;
    if (d.kind == kEndFoot && B.ok[ik]) { p = Of(B.x[ik].p); return true; }   // the game's own ground point under the foot
    const V3 lp = EndPoint(d.kind == kEndFoot ? kSole : kPalm, d.side);
    p = Add(Of(x.p), Rot(x.r, V3{lp.x * x.s[0], lp.y * x.s[1], lp.z * x.s[2]}));
    return true;
}

// The counts over the sampled loop, per person (0, 1), end and candidate (the other's capsules, then the ground)
struct Tally {
    int within = 0;      // samples within `near` of its surface
    float sumD = 0.0f;   // their surface distance, summed
};
struct Search {
    float nearM = 0.05f;
    int samples[2] = {0, 0};
    int endSeen[2][kEndCount] = {};
    Tally t[2][kEndCount][kCapCount + 1];
    float pelvisOverGround[2] = {0.0f, 0.0f};
    int pelvisN[2] = {0, 0};
    float nearest[2][kEndCount];   // the nearest any candidate came over the loop (m), and which
    int nearestC[2][kEndCount];
    Search() {
        for (int p = 0; p < 2; ++p)
            for (int e = 0; e < kEndCount; ++e) nearest[p][e] = 1e9f, nearestC[p][e] = -1;
    }
};
inline void Clear(Search& s, float nearM) {
    std::memset(static_cast<void*>(&s), 0, sizeof s);
    s.nearM = nearM;
    for (int p = 0; p < 2; ++p)
        for (int e = 0; e < kEndCount; ++e) s.nearest[p][e] = 1e9f, s.nearestC[p][e] = -1;
}
// One sample of person `p`: its ends against the other's capsules (already in p's model space) and its ground (in p's
// model space, NAN: not known)
void Sample(Search& S, int p, const Bones& mine, const Capsule* theirs, int nTheirs, float ground) {
    ++S.samples[p];
    if (std::isfinite(ground) && mine.ok[bPelvis]) S.pelvisOverGround[p] += mine.x[bPelvis].p[2] - ground, ++S.pelvisN[p];
    for (int e = 0; e < kEndCount; ++e) {
        V3 pt;
        if (!EndAt(mine, e, pt)) continue;
        ++S.endSeen[p][e];
        for (int c = 0; c < nTheirs; ++c) {
            const float d = SurfaceDistance(pt, theirs[c]);
            if (d < S.nearest[p][e]) S.nearest[p][e] = d, S.nearestC[p][e] = theirs[c].def;
            if (d <= S.nearM) {
                Tally& t = S.t[p][e][theirs[c].def];
                ++t.within, t.sumD += d;
            }
        }
        // the ground (or the surface under the person: a bed's top): feet, and hands (a hand on the floor, the bed)
        if ((kEnds[e].kind == kEndFoot || kEnds[e].kind == kEndHand) && std::isfinite(ground)) {
            const float d = pt.z - ground;
            if (std::fabs(d) < std::fabs(S.nearest[p][e])) S.nearest[p][e] = d, S.nearestC[p][e] = kGround;
            if (std::fabs(d) <= S.nearM) ++S.t[p][e][kGround].within, S.t[p][e][kGround].sumD += d;
        }
    }
}
struct Found {
    int person = 0, end = 0, cand = -1;
    float share = 0.0f, meanD = 0.0f;   // the part of the loop within `near`, the mean surface distance then (m)
};
// For an end: its best candidate by share (whatever the share), and false when the end was never read or is a knee of a
// high pelvis (not searched)
bool Best(const Search& S, int p, int e, Found& best) {
    best = Found{};
    if (S.samples[p] <= 0 || S.endSeen[p][e] <= 0) return false;
    const bool low = S.pelvisN[p] > 0 && S.pelvisOverGround[p] / static_cast<float>(S.pelvisN[p]) < 0.7f;
    if (kEnds[e].kind == kEndKnee && !low) return false;
    for (int c = 0; c <= kCapCount; ++c) {
        const Tally& t = S.t[p][e][c];
        if (t.within <= 0) continue;
        const float share = static_cast<float>(t.within) / static_cast<float>(S.samples[p]);
        const float meanD = t.sumD / static_cast<float>(t.within);
        if (share > best.share + 1e-6f || (std::fabs(share - best.share) <= 1e-6f && meanD < best.meanD)) best = {p, e, c, share, meanD};
    }
    return true;
}
// The anchors: per end, the candidate it stays nearest most often, when that is at least `minShare` of the samples;
// knees only for a person whose pelvis is low (seated, kneeling, lying: under 0.7 m over the ground on average)
std::vector<Found> Results(const Search& S, float minShare) {
    std::vector<Found> out;
    for (int p = 0; p < 2; ++p) {
        if (S.samples[p] <= 0) continue;
        const bool low = S.pelvisN[p] > 0 && S.pelvisOverGround[p] / static_cast<float>(S.pelvisN[p]) < 0.7f;
        for (int e = 0; e < kEndCount; ++e) {
            if (kEnds[e].kind == kEndKnee && !low) continue;
            Found best;
            for (int c = 0; c <= kCapCount; ++c) {
                const Tally& t = S.t[p][e][c];
                if (t.within <= 0) continue;
                const float share = static_cast<float>(t.within) / static_cast<float>(S.samples[p]);
                const float meanD = t.sumD / static_cast<float>(t.within);
                if (share > best.share + 1e-6f || (std::fabs(share - best.share) <= 1e-6f && meanD < best.meanD))
                    best = {p, e, c, share, meanD};
            }
            if (best.cand >= 0 && best.share >= minShare) out.push_back(best);
        }
    }
    return out;
}

}  // namespace fit
