// Core selftest: the fit pass (core_fit.inl): the two-bone solve, the pass on stand-in skeletons (a point, a surface,
// the fingers' shape, weight 0, a renumbered skeleton), the hand shapes, the capsules, the anchor search's counting.
// One function per module (plugin/selftests/selftest.h; the list: plugin/selftests/all.inl).

// A stand-in skeleton as the pass sees one: the state's +0 points at the bone array (posed local transforms, one spare,
// posed model-space ones, then the slot table by the game's bone index), the posed count at +0x1D8
struct StFitSkel {
    std::uint32_t posed = 0;
    std::vector<pose::Xf> mem;
    alignas(16) unsigned char state[0x200] = {};
    std::vector<pose::Xf> clip;
    pose::Xf* bones() { return mem.data(); }
    pose::Xf* model() { return mem.data() + posed + 1; }
    std::int16_t* table() { return reinterpret_cast<std::int16_t*>(reinterpret_cast<char*>(mem.data()) + static_cast<std::size_t>(posed) * 0x60 + 0x30); }
    // parent[i] (-1: the root), local transforms; idx: (the game's bone index, slot) pairs (indices under 48)
    void Build(const std::vector<int>& parent, const std::vector<pose::Xf>& local, const std::vector<std::pair<int, int>>& idx) {
        posed = static_cast<std::uint32_t>(local.size());
        mem.assign(2 * posed + 1 + 2, pose::Xf{});
        for (int i = 0; i < 48; ++i) table()[i] = -1;
        for (const auto& [b, s] : idx) table()[b] = static_cast<std::int16_t>(s);
        *reinterpret_cast<pose::Xf**>(state) = mem.data();
        *reinterpret_cast<std::uint32_t*>(state + 0x1D8) = posed;
        const pose::Xf identity{{0, 0, 0, 1}, {0, 0, 0, 0}, {1, 1, 1, 1}};
        for (std::uint32_t i = 0; i < posed; ++i) {
            bones()[i] = local[i];
            pose::Compose(parent[i] < 0 ? identity : model()[parent[i]], local[i], model()[i]);
        }
        clip = mem;
    }
    void Reset() { std::copy(clip.begin(), clip.end(), mem.begin()); }   // in place: the state points into it
    bool Same() const { return std::memcmp(mem.data(), clip.data(), (2 * posed + 1) * sizeof(pose::Xf)) == 0; }
};
static pose::Xf StFitBone(float px, float py, float pz, float ax = 0, float ay = 0, float az = 1, float deg = 0) {
    const float h = deg * 0.0087266463f, s = std::sin(h);
    return pose::Xf{{ax * s, ay * s, az * s, std::cos(h)}, {px, py, pz, 0}, {1, 1, 1, 1}};
}

static int SelftestFit() {
    int fails = 0;
    using fit::V3;
    const auto within = [](V3 a, V3 b, float tol) { return fit::Len(fit::Sub(a, b)) <= tol; };
    const auto finite = [](const fit::LimbSolve& s) {
        bool q = true;
        for (int k = 0; k < 4; ++k) q = q && std::isfinite(s.qRoot[k]) && std::isfinite(s.qMid[k]);
        return q && fit::Finite(s.mid) && fit::Finite(s.end);
    };
    {   // the solve: reachable within 1 mm; unreachable clamped on the line short of straight; a target at the root and one
        // straight behind: no NaN; the middle joint keeps its side; a straight arm bends toward its hint, a leg forward;
        // a pole point turns the bend toward it
        const auto side = [](V3 s, V3 e, V3 w) {   // the middle joint's way from the root-end line, unit
            V3 d, p;
            fit::Unit(fit::Sub(w, s), d);
            const V3 se = fit::Sub(e, s);
            if (!fit::Unit(fit::Sub(se, fit::Mul(d, fit::Dot(se, d))), p)) p = {};
            return p;
        };
        const V3 S{0.0f, 0.0f, 1.4f}, E{0.25f, 0.02f, 1.30f}, W{0.42f, 0.18f, 1.36f}, hint{0.0f, -1.0f, 0.0f};
        const float a = fit::Len(fit::Sub(E, S)), b = fit::Len(fit::Sub(W, E));
        fit::LimbSolve s;
        const V3 T{0.30f, 0.25f, 1.20f};
        const bool reach = fit::SolveLimb(S, E, W, T, hint, nullptr, 0.0f, s) && finite(s) && within(s.end, T, 0.001f) && !s.clamped &&
                           std::fabs(fit::Len(fit::Sub(s.mid, S)) - a) < 1e-4f && std::fabs(fit::Len(fit::Sub(s.end, s.mid)) - b) < 1e-4f &&
                           within(fit::Add(S, fit::Rot(s.qRoot, fit::Sub(E, S))), s.mid, 1e-4f) && within(fit::Add(s.mid, fit::Rot(s.qMid, fit::Sub(W, E))), s.end, 1e-4f);
        const V3 away{2.0f, 0.5f, 1.4f};
        V3 dir;
        fit::Unit(fit::Sub(away, S), dir);
        const bool unreach = fit::SolveLimb(S, E, W, away, hint, nullptr, 0.0f, s) && finite(s) && s.clamped && s.reach > 3.0f &&
                             fit::Len(fit::Cross(fit::Sub(s.end, S), dir)) < 1e-4f && fit::Dot(fit::Sub(s.end, S), dir) > 0.0f &&
                             fit::Len(fit::Sub(s.end, S)) < (a + b) * fit::kTop + 1e-5f && fit::Len(fit::Sub(s.end, S)) > (a + b) * fit::kKnee;
        const bool atRoot = fit::SolveLimb(S, E, W, S, hint, nullptr, 0.0f, s) && finite(s) && s.clamped &&
                            std::fabs(fit::Len(fit::Sub(s.end, S)) - fit::kMinReach * (a + b)) < 1e-3f;
        const bool behind = fit::SolveLimb(S, E, W, fit::Sub(S, fit::Sub(W, S)), hint, nullptr, 0.0f, s) && finite(s);
        const V3 T4 = fit::Add(W, V3{0.03f, -0.04f, 0.02f});
        const bool kept = fit::SolveLimb(S, E, W, T4, hint, nullptr, 0.0f, s) && fit::Dot(side(S, E, W), side(S, s.mid, s.end)) > 0.95f;
        const V3 S5{0, 0, 0}, E5{0.27f, 0, 0}, W5{0.51f, 0, 0};
        const bool straight = fit::SolveLimb(S5, E5, W5, V3{0.35f, 0, 0}, hint, nullptr, 0.0f, s) && finite(s) && s.mid.y < -0.05f && std::fabs(s.mid.z) < 1e-4f;
        // a straight leg (hip, knee, ankle down the z axis) bends its knee toward the hint (+y: the knee's front)
        const V3 H{0, 0, 1.0f}, K{0, 0, 0.55f}, A{0, 0, 0.13f};
        const bool leg = fit::SolveLimb(H, K, A, V3{0, 0, 0.35f}, V3{0, 1, 0}, nullptr, 0.0f, s) && finite(s) && s.mid.y > 0.1f && within(s.end, V3{0, 0, 0.35f}, 0.001f);
        // a pole point to the knee's left (-x): the knee turns that way, the ankle still on its target
        const V3 polePt{-0.5f, 0.0f, 0.6f};
        const bool pole = fit::SolveLimb(H, fit::Add(K, V3{0, 0.05f, 0}), A, V3{0, 0, 0.35f}, V3{0, 1, 0}, &polePt, 1.0f, s) && finite(s) &&
                          side(H, s.mid, s.end).x < -0.9f && within(s.end, V3{0, 0, 0.35f}, 0.001f);
        const bool soft = fit::SoftReach(0.5f, 1.0f) == 0.5f && fit::SoftReach(0.94f, 1.0f) == 0.94f && fit::SoftReach(5.0f, 1.0f) <= 0.995f &&
                          fit::SoftReach(5.0f, 1.0f) > 0.99f && fit::SoftReach(0.97f, 1.0f) > fit::SoftReach(0.95f, 1.0f);
        const V3 on = fit::OnSegment(V3{0.0f, 2.0f, 0.0f}, V3{0, 0, 0}, V3{0, 1, 0}, 0.25f, 0.85f), on2 = fit::OnSegment(V3{0.3f, 0.5f, 0}, V3{0, 0, 0}, V3{0, 1, 0}, 0.25f, 0.85f);
        const bool seg = within(on, V3{0, 0.85f, 0}, 1e-6f) && within(on2, V3{0, 0.5f, 0}, 1e-6f);
        const float e1 = fit::EaseStep(0.0f, 0.2f, true), e2 = fit::EaseStep(e1, 0.2f, true), e3 = fit::EaseStep(e2, 0.1f, false);
        const bool ease = e1 == 0.5f && e2 == 1.0f && e3 == 0.75f && fit::Smooth(0.0f) == 0.0f && fit::Smooth(1.0f) == 1.0f && fit::Smooth(0.5f) == 0.5f;
        if (!reach || !unreach || !atRoot || !behind || !kept || !straight || !leg || !pole || !soft || !seg || !ease) {
            std::printf("FAIL fit solve: reach %d unreach %d root %d behind %d side %d straight %d leg %d pole %d soft %d seg %d ease %d\n", reach, unreach, atRoot, behind,
                        kept, straight, leg, pole, soft, seg, ease);
            ++fails;
        }
    }
    {   // the small geometry: segment to segment, the nearness weight, the grip from a finger's lengths, the poses' angles
        V3 c1, c2;
        const float par = fit::SegSeg(V3{0, 0, 0}, V3{1, 0, 0}, V3{0, 1, 0}, V3{1, 1, 0}, c1, c2);
        const float cross = fit::SegSeg(V3{-1, 0, 0}, V3{1, 0, 0}, V3{0, -1, 0.5f}, V3{0, 1, 0.5f}, c1, c2);
        const bool crossAt = within(c1, V3{0, 0, 0}, 1e-6f) && within(c2, V3{0, 0, 0.5f}, 1e-6f);
        const float ends = fit::SegSeg(V3{0, 0, 0}, V3{1, 0, 0}, V3{2, 0, 0}, V3{3, 0, 0}, c1, c2);
        const bool geom = std::fabs(par - 1.0f) < 1e-6f && std::fabs(cross - 0.5f) < 1e-6f && crossAt && std::fabs(ends - 1.0f) < 1e-6f &&
                          fit::NearWeight(0.01f, 0.025f, 0.05f) == 1.0f && fit::NearWeight(0.06f, 0.025f, 0.05f) == 0.0f &&
                          std::fabs(fit::NearWeight(0.0375f, 0.025f, 0.05f) - 0.5f) < 1e-5f && fit::NearWeight(0.3f, 0.0f, 0.0f) == 1.0f;
        const fit::Flex thin = fit::GripFlex(0.06f, 0.045f, 0.027f, 0.035f, 0.035f), thick = fit::GripFlex(0.06f, 0.045f, 0.027f, 0.035f, 0.045f);
        const float cap = 110.0f * fit::kDeg;
        const bool grip = thin.mcp > thick.mcp && thin.pip > thick.pip && thin.dip > thick.dip && thick.mcp > 40.0f * fit::kDeg && thick.pip > 60.0f * fit::kDeg &&
                          thin.mcp <= cap && thin.pip <= cap && thin.dip <= cap && fit::GripFlex(0, 0, 0, 0, 0.04f).pip == 0.0f;
        const float full = thick.pip;
        const bool poses = fit::PoseAngle(fit::kPoseGrip, fit::kJointPip, full, 1.0f) == full && fit::PoseAngle(fit::kPoseGrip, fit::kJointPip, full, 0.0f) == fit::PoseAngle(fit::kPoseFlat, fit::kJointPip, full, 1.0f) &&
                           fit::PoseAngle(fit::kPoseFlat, fit::kJointPip, full, 1.0f) < fit::PoseAngle(fit::kPoseRelaxed, fit::kJointPip, full, 1.0f) &&
                           fit::PoseAngle(fit::kPoseRelaxed, fit::kJointPip, full, 1.0f) < full && std::isnan(fit::PoseAngle(fit::kPoseNone, fit::kJointPip, full, 1.0f)) &&
                           std::isnan(fit::PoseAngle(fit::kPoseGrip, 7, full, 1.0f)) && std::fabs(fit::FullGrip(fit::kThumbIp, thick) - 35.0f * fit::kDeg) < 1e-6f;
        if (!geom || !grip || !poses) {
            std::printf("FAIL fit geometry: segments %d grip %d poses %d (thick %.0f %.0f %.0f, thin %.0f %.0f %.0f degrees)\n", geom, grip, poses, thick.mcp / fit::kDeg,
                        thick.pip / fit::kDeg, thick.dip / fit::kDeg, thin.mcp / fit::kDeg, thin.pip / fit::kDeg, thin.dip / fit::kDeg);
            ++fails;
        }
    }
    {   // the pass on a stand-in arm (slot 0 a collarbone, 1 the upper arm, 2 the forearm, 3 the hand, 4 a metacarpal, 5 the
        // finger's proximal and 6 its middle bone, 7 a helper on the upper arm; the game's indices 11, 12, 13 for the arm,
        // 21, 22 for the finger joints): the palm on a point within 1 mm, the hand's orientation kept, the bones below
        // recomputed, the finger's joints at their pose's flexion; weight 0, a renumbered skeleton and another skeleton:
        // not a byte changed
        StFitSkel k;
        k.Build({-1, 0, 1, 2, 3, 4, 5, 1},
                {StFitBone(0, 0, 1.4f), StFitBone(0.15f, 0, 0, 0, 0.6f, -0.8f, 35), StFitBone(0.27f, 0, 0, 0, 0, 1, 50), StFitBone(0.25f, 0, 0, 1, 0, 0, 15),
                 StFitBone(0.02f, 0.003f, 0), StFitBone(0.07f, 0, 0, 0, 1, 0, -10), StFitBone(0.045f, 0, 0, 0, 1, 0, -15), StFitBone(0.2f, -0.04f, 0)},
                {{11, 1}, {12, 2}, {13, 3}, {21, 5}, {22, 6}});
        fit::Person P;
        P.state = k.state, P.posed = k.posed;
        fit::Limb& L = P.limb[0];
        L.kind = fit::kArm, L.side = 'l';
        std::vector<int> joints;
        std::string why;
        std::vector<fit::Named> named = {{1, 11, fit::kRoot, -1, NAN}, {2, 12, fit::kMid, -1, NAN}, {3, 13, fit::kEnd, -1, NAN},
                                         {5, 21, fit::kFinger, fit::kJointMcp, 60.0f * fit::kDeg}, {6, 22, fit::kFinger, fit::kJointPip, 70.0f * fit::kDeg}};
        const bool derived = fit::DeriveLimb(k.mem, k.posed, named, P, L, joints, why) && L.n == 7 && L.at[0] == 0 && L.at[1] == 1 && L.at[2] == 2 && joints.size() == 7 &&
                             joints[4] == fit::kJointMcp && joints[5] == fit::kJointPip && P.e[4].ang == 60.0f * fit::kDeg;
        P.nLimbs = 1;
        pose::Xf* model = k.model();
        const V3 hp = fit::EndPoint(fit::kPalm, 'l');
        const auto palm = [&] { return fit::Add(fit::Of(model[3].p), fit::Rot(model[3].r, hp)); };
        V3 in;   // 8 cm toward the shoulder and 3.6 cm aside: within the arm's easy reach (no soft clamp)
        fit::Unit(fit::Sub(fit::Of(model[1].p), fit::Of(model[3].p)), in);
        const V3 target = fit::Add(fit::Add(palm(), fit::Mul(in, 0.08f)), V3{0.0f, 0.02f, 0.03f});
        fit::Put(hp, L.point);
        fit::Put(target, L.a);
        L.target = fit::kPoint, L.cap = 0.5f, L.weight = 1.0f, L.fingers = 1.0f;
        const std::uint64_t writes = fit::g_writes.load();
        fit::Publish(0, P);
        fit::FitPass(k.state);
        const pose::Xf* clipModel = k.clip.data() + k.posed + 1;
        const float handDot = std::fabs(model[3].r[0] * clipModel[3].r[0] + model[3].r[1] * clipModel[3].r[1] + model[3].r[2] * clipModel[3].r[2] + model[3].r[3] * clipModel[3].r[3]);
        pose::Xf f4, f7;
        pose::Compose(model[3], k.bones()[4], f4);
        pose::Compose(model[1], k.bones()[7], f7);
        // the finger's flexion now, as the pass measures it: in its parent's axes toward the palm
        const auto flexion = [&](int slot, int parentSlot) {
            const V3 np = fit::InvRot(model[parentSlot].r, fit::Rot(model[3].r, fit::PalmNormal('l')));
            V3 u;
            fit::Unit(V3{0.0f, np.y, np.z}, u);
            return fit::Flexion(k.bones()[slot].r, u) / fit::kDeg;
        };
        const float mcp = flexion(5, 4), pip = flexion(6, 5);
        const bool landed = derived && fit::g_writes.load() == writes + 1 && fit::Len(fit::Sub(palm(), target)) < 0.001f && handDot > 0.99999f &&
                            fit::Len(fit::Sub(fit::Of(f4.p), fit::Of(model[4].p))) < 1e-5f && fit::Len(fit::Sub(fit::Of(f7.p), fit::Of(model[7].p))) < 1e-5f &&
                            std::memcmp(&k.bones()[0], &k.clip[0], sizeof(pose::Xf)) == 0 && std::memcmp(&model[0], &clipModel[0], sizeof(pose::Xf)) == 0 &&
                            std::fabs(mcp - 60.0f) < 0.5f && std::fabs(pip - 70.0f) < 0.5f;
        const fit::LimbOut& o = fit::g_out[0][fit::g_outAt[0].load() & 3].l[0];
        const bool reported = o.valid && o.written && within(fit::Of(o.wrote), target, 0.001f) && fit::g_composed[0].load() == 7;
        // weight 0 and no hand shape: the clip's pose, bit for bit (the pass still reports the clip's hand)
        k.Reset();
        L.weight = 0.0f, L.fingers = 0.0f;
        const unsigned outs = fit::g_outAt[0].load();
        fit::Publish(0, P);
        fit::FitPass(k.state);
        const bool still = k.Same() && fit::g_outAt[0].load() == outs + 1 && fit::g_out[0][(outs + 1) & 3].l[0].valid && !fit::g_out[0][(outs + 1) & 3].l[0].written;
        // a renumbered skeleton (the hand's index now names another slot): nothing written
        L.weight = 1.0f, L.fingers = 1.0f;
        k.table()[13] = 4;
        fit::Publish(0, P);
        fit::FitPass(k.state);
        const bool renumbered = k.Same();
        k.table()[13] = 3;
        alignas(16) unsigned char other[0x200] = {};
        fit::FitPass(other);
        fit::Publish(0, fit::Person{});
        const bool cleared = fit::g_state[0].load() == nullptr;
        if (!landed || !reported || !still || !renumbered || !cleared) {
            std::printf("FAIL fit pass: derived %d (%s, %d edits) landed %d (mcp %.1f pip %.1f) reported %d still %d renumbered %d cleared %d\n", derived, why.c_str(), L.n, landed,
                        mcp, pip, reported, still, renumbered, cleared);
            ++fails;
        }
        // a surface: the palm 2 cm off a capsule (radius 10 cm; near 5 cm: weight 1 within 2.5) is pulled onto it at the
        // clearance; 8 cm off it (beyond near): nothing written
        k.Reset();
        const V3 g = palm();
        const auto surface = [&](float gap, float& after) {
            k.Reset();
            const V3 n{0.0f, 0.0f, 1.0f}, d{1.0f, 0.0f, 0.0f};
            const V3 c = fit::Add(g, fit::Mul(n, 0.10f + gap));
            fit::Put(fit::Sub(c, fit::Mul(d, 0.2f)), L.a), fit::Put(fit::Add(c, fit::Mul(d, 0.2f)), L.b);
            L.target = fit::kSurface, L.radius = 0.10f, L.lo = 0.0f, L.hi = 1.0f, L.clearance = 0.0075f, L.nearFull = 0.025f, L.nearZero = 0.05f, L.fingers = 0.0f;
            fit::Publish(0, P);
            fit::FitPass(k.state);
            fit::Capsule cap;
            cap.a = fit::Of(L.a), cap.b = fit::Of(L.b), cap.r = 0.10f;
            after = fit::SurfaceDistance(palm(), cap);
        };
        float near2 = 0.0f, far8 = 0.0f;
        surface(0.02f, near2);
        const bool onSurface = std::fabs(near2 - 0.0075f) < 0.001f;
        surface(0.08f, far8);
        const bool notInvented = k.Same() && std::fabs(far8 - 0.08f) < 1e-4f;
        fit::Publish(0, fit::Person{});
        if (!onSurface || !notInvented) {
            std::printf("FAIL fit surface: 2 cm off -> %.2f cm (want 0.75), 8 cm off -> %.2f cm untouched %d\n", near2 * 100.0f, far8 * 100.0f, notInvented);
            ++fails;
        }
    }
    {   // the capsules: a woman's breasts, a man's chain only with its bones, a capsule with a bone missing left out
        fit::Bones B;
        const auto put = [&B](int b, float x, float y, float z) {
            B.x[b] = StFitBone(x, y, z, 1, 0, 0, 0);
            B.ok[b] = true;
        };
        put(fit::bLThigh, -0.09f, 0, 0), put(fit::bRThigh, 0.09f, 0, 0), put(fit::bSpine0, 0, 0, 0.05f), put(fit::bSpine3, 0, 0, 0.25f), put(fit::bSpine5, 0, 0, 0.4f),
            put(fit::bSpine6, 0, 0, 0.5f);
        fit::Capsule c[fit::kCapCount];
        const int female = fit::BuildCapsules(B, false, c, fit::kCapCount);
        bool hipsF = false;
        int breasts = 0;
        for (int i = 0; i < female; ++i) hipsF = hipsF || (c[i].def == 0 && c[i].r == 0.105f), breasts += std::strcmp(fit::kCaps[c[i].def].name, "breasts") == 0;
        const int male = fit::BuildCapsules(B, true, c, fit::kCapCount);
        put(fit::bChainBase, 0, 0.1f, -0.03f), put(fit::bChainTip, 0, 0.2f, -0.03f);
        const int withChain = fit::BuildCapsules(B, true, c, fit::kCapCount);
        bool chainR = false;
        for (int i = 0; i < withChain; ++i) chainR = chainR || (fit::kCaps[c[i].def].kind == fit::kCapChain && c[i].r == 0.018f);
        // hips + belly x2 + chest x2 (+ breasts x2 for her)
        if (female != 7 || !hipsF || breasts != 2 || male != 5 || withChain != 6 || !chainR) {
            std::printf("FAIL fit capsules: female %d (hips %d, breasts %d), male %d, with the chain %d (%d)\n", female, hipsF, breasts, male, withChain, chainR);
            ++fails;
        }
    }
    {   // the search's counting: a hand 3 cm off her hips in 10 samples of 14 (71 %), far in the rest: found, mean 3 cm;
        // the other hand never near: not found; the knees only when the pelvis is low; a foot on the ground
        fit::Search S;
        S.nearM = 0.05f;
        fit::Capsule hips;
        hips.a = V3{-0.09f, 0.5f, 0.0f}, hips.b = V3{0.09f, 0.5f, 0.0f}, hips.r = 0.105f, hips.def = 0;
        fit::Bones B;
        const auto put = [&B](int b, float x, float y, float z) {
            B.x[b] = StFitBone(x, y, z, 1, 0, 0, 0);
            B.ok[b] = true;
        };
        const V3 lp = fit::EndPoint(fit::kPalm, 'l');
        for (int i = 0; i < 14; ++i) {
            const float gap = i < 10 ? 0.03f : 0.30f;   // the palm this far off the hips' surface, toward -y
            put(fit::bLHand, -lp.x, 0.5f - 0.105f - gap - lp.y, -lp.z);
            put(fit::bRHand, 1.0f, -1.0f, 0.0f);
            put(fit::bPelvis, 0, 0, 0.0f);
            put(fit::bLCalf, 0.0f, 0.5f - 0.105f - 0.02f, 0.0f);   // a knee 2 cm off her hips every sample
            const V3 sp = fit::EndPoint(fit::kSole, 'l');
            put(fit::bLFoot, 0.3f - sp.x, -sp.y, -0.95f - sp.z);   // the sole 0.5 cm over the ground (-0.955)
            fit::Sample(S, 0, B, &hips, 1, -0.955f);
        }
        std::vector<fit::Found> high = fit::Results(S, 0.5f);
        bool hand = false, other = false, knee = false, foot = false;
        for (const fit::Found& f : high) {
            if (f.end == 0 && f.cand == 0) hand = std::fabs(f.share - 10.0f / 14.0f) < 1e-4f && std::fabs(f.meanD - 0.03f) < 1e-4f;
            if (f.end == 1) other = true;
            if (f.end == 5) knee = true;
            if (f.end == 2 && f.cand == fit::kGround) foot = std::fabs(f.meanD - 0.005f) < 1e-4f && f.share == 1.0f;
        }
        // the same with the pelvis low (0.3 m over the ground): the knee is searched too
        fit::Search L2 = S;
        L2.pelvisOverGround[0] = 0.3f * static_cast<float>(L2.pelvisN[0]);
        bool kneeLow = false;
        for (const fit::Found& f : fit::Results(L2, 0.5f)) kneeLow = kneeLow || (f.end == 5 && f.cand == 0);
        const bool share = fit::Results(S, 0.8f).size() == high.size() - 1;   // the hand's 71 % is under 80 %
        if (!hand || other || knee || !foot || !kneeLow || !share) {
            std::printf("FAIL fit search: hand %d other %d knee(high) %d foot %d knee(low) %d share %d (%zu found)\n", hand, other, knee, foot, kneeLow, share, high.size());
            ++fails;
        }
    }
    {   // push-out: the deepest sinking and its way out; the smoothing (critically damped: no overshoot, at most 3 cm a
        // frame); a free arm whose forearm sinks 3 cm into a capsule is pushed clear within half a second of frames, never
        // more than 3 cm a frame; 0.5 cm (under the 1 cm start) is left alone; an anchored arm keeps its end on its point
        fit::Capsule body;
        body.a = V3{-0.2f, 0.0f, 0.0f}, body.b = V3{0.2f, 0.0f, 0.0f}, body.r = 0.1f, body.def = 1;
        const fit::Depth d = fit::Deepest(V3{0.0f, 0.12f, -0.3f}, V3{0.0f, 0.12f, 0.3f}, V3{0.0f, 0.12f, 0.4f}, 0.035f, 0.025f, true, &body, 1, -1);
        const fit::Depth ex = fit::Deepest(V3{0.0f, 0.12f, -0.3f}, V3{0.0f, 0.12f, 0.3f}, V3{0.0f, 0.12f, 0.4f}, 0.035f, 0.025f, true, &body, 1, 1);
        const bool deep = std::fabs(d.depth - 0.015f) < 1e-5f && within(d.out, V3{0, 1, 0}, 1e-5f) && std::fabs(d.t - 0.5f) < 1e-4f && d.into == 1 && ex.depth == 0.0f && ex.into == -1;
        fit::PushState ps;
        float prev = 0.0f, maxStep = 0.0f;
        bool monotonic = true;
        int frames95 = -1;
        for (int i = 0; i < 60; ++i) {
            ps.off = fit::PushToward(ps, V3{0.0f, 0.05f, 0.0f}, 1.0f / 60.0f, fit::kPushSmooth, fit::kPushStep);
            maxStep = std::max(maxStep, ps.off.y - prev);
            monotonic = monotonic && ps.off.y >= prev - 1e-6f && ps.off.y <= 0.05f + 1e-6f;
            if (frames95 < 0 && ps.off.y >= 0.95f * 0.05f) frames95 = i + 1;
            prev = ps.off.y;
        }
        const bool smooth = monotonic && maxStep <= fit::kPushStep + 1e-6f && frames95 > 4 && frames95 <= 14;   // 95 % in about 0.18 s at 60 a second
        // a stand-in arm (as above, no finger) and a capsule square to its forearm at 70 % of its length, 3 cm deep
        StFitSkel k;
        k.Build({-1, 0, 1, 2}, {StFitBone(0, 0, 1.4f), StFitBone(0.15f, 0, 0, 0, 0.6f, -0.8f, 35), StFitBone(0.27f, 0, 0, 0, 0, 1, 50), StFitBone(0.25f, 0, 0, 1, 0, 0, 15)},
                {{11, 1}, {12, 2}, {13, 3}});
        fit::Person P;
        P.state = k.state, P.posed = k.posed;
        fit::Limb& L = P.limb[0];
        L.kind = fit::kArm, L.side = 'l';
        std::vector<int> joints;
        std::string why;
        const bool derived = fit::DeriveLimb(k.mem, k.posed, {{1, 11, fit::kRoot, -1, NAN}, {2, 12, fit::kMid, -1, NAN}, {3, 13, fit::kEnd, -1, NAN}}, P, L, joints, why);
        P.nLimbs = 1;
        pose::Xf* model = k.model();
        const V3 el = fit::Of(model[2].p), wr = fit::Of(model[3].p), along = fit::Sub(wr, el);
        V3 n, side;
        fit::Unit(fit::Cross(along, V3{0, 0, 1}), n);
        fit::Unit(fit::Cross(along, n), side);
        const auto place = [&](float depth) {
            const V3 c = fit::Add(fit::Add(el, fit::Mul(along, 0.7f)), fit::Mul(n, 0.1f + 0.035f - depth));
            P.nOther = 1;
            P.other[0].a = fit::Sub(c, fit::Mul(side, 0.2f)), P.other[0].b = fit::Add(c, fit::Mul(side, 0.2f)), P.other[0].r = 0.1f, P.other[0].def = 1;
        };
        const auto depthNow = [&]() {
            V3 c1, c2;
            return 0.035f + 0.1f - fit::SegSeg(fit::Of(model[2].p), fit::Of(model[3].p), P.other[0].a, P.other[0].b, c1, c2);
        };
        L.target = fit::kTargetNone, L.weight = 0.0f, L.push = true, L.pushWeight = 1.0f, L.pushR[0] = 0.035f, L.pushR[1] = 0.0f, L.pushGen = 77;
        fit::Put(V3{0.0f, 0.0f, 0.0f}, L.endTip);
        fit::g_testDt = 1.0f / 60.0f;
        // 0.5 cm deep: under the start, nothing written
        place(0.005f);
        k.Reset();
        fit::Publish(0, P);
        fit::FitPass(k.state);
        const bool shallow = k.Same();
        // 3 cm deep: pushed clear over the frames (the game poses the clip again each frame: Reset)
        place(0.03f);
        L.pushGen = 78;
        float stepMax = 0.0f, after = 1.0f;
        V3 last = wr;
        for (int i = 0; i < 30; ++i) {
            k.Reset();
            fit::Publish(0, P);
            fit::FitPass(k.state);
            stepMax = std::max(stepMax, fit::Len(fit::Sub(fit::Of(model[3].p), last)));
            last = fit::Of(model[3].p);
            after = depthNow();
        }
        const fit::LimbOut& o = fit::g_out[0][fit::g_outAt[0].load() & 3].l[0];
        const bool pushed = derived && after < 0.01f && stepMax <= fit::kPushStep + 0.002f && o.pushing && std::fabs(o.depth - 0.03f) < 0.002f && o.into == 1;
        // anchored on a point (its end there): still there within 1 mm with the push on; the forearm kept out by the elbow
        L.target = fit::kPoint, L.weight = 1.0f, L.cap = 0.5f, L.pushGen = 79;
        k.Reset();
        fit::Put(wr, L.a);   // the clip's own wrist: the anchor holds it where it is
        fit::Put(V3{0, 0, 0}, L.point);
        V3 endAt = wr;
        for (int i = 0; i < 30; ++i) {
            k.Reset();
            fit::Publish(0, P);
            fit::FitPass(k.state);
            endAt = fit::Of(model[3].p);
        }
        const float anchoredAfter = depthNow();
        const bool anchored = within(endAt, wr, 0.001f) && anchoredAfter < 0.03f;
        fit::g_testDt = -1.0f;
        fit::Publish(0, fit::Person{});
        if (!deep || !smooth || !shallow || !pushed || !anchored) {
            std::printf("FAIL fit push: deepest %d (%.4f, t %.2f) smooth %d (95%% in %d frames, step %.4f) shallow %d pushed %d (after %.2f cm, step %.2f cm) anchored %d (end %.2f mm off, %.2f cm deep)\n",
                        deep, d.depth, d.t, smooth, frames95, maxStep, shallow, pushed, after * 100.0f, stepMax * 100.0f, anchored, fit::Len(fit::Sub(endAt, wr)) * 1000.0f,
                        anchoredAfter * 100.0f);
            ++fails;
        }
    }
    {   // the ground (a foot): below it, lifted onto it; 2 cm above it, a straight (standing) leg is not pulled down, a bent
        // one is when its sole is the game's own (pullDown), not otherwise; the reach cut short is measured
        const auto leg = [](StFitSkel& k, float knee) {
            k.Build({-1, 0, 1, 2}, {StFitBone(0, 0, 1.0f), StFitBone(0, 0, 0, 0, 1, 0, 90), StFitBone(0.45f, 0, 0, 0, 0, 1, knee), StFitBone(0.42f, 0, 0, 0, 0, 1, -knee * 0.5f)},
                    {{1, 1}, {2, 2}, {3, 3}});
        };
        const auto run = [](StFitSkel& k, float groundFromFoot, bool pullDown, float& footZ) {
            fit::Person P;
            P.state = k.state, P.posed = k.posed;
            fit::Limb& L = P.limb[0];
            L.kind = fit::kLeg, L.side = 'l';
            std::vector<int> joints;
            std::string why;
            if (!fit::DeriveLimb(k.mem, k.posed, {{1, 1, fit::kRoot, -1, NAN}, {2, 2, fit::kMid, -1, NAN}, {3, 3, fit::kEnd, -1, NAN}}, P, L, joints, why)) return false;
            P.nLimbs = 1;
            k.Reset();
            L.target = fit::kPlane, L.a[2] = k.model()[3].p[2] + groundFromFoot, L.clearance = 0.0f, L.nearFull = 0.025f, L.nearZero = 0.05f, L.weight = 1.0f, L.cap = 0.3f;
            L.pullDown = pullDown;
            fit::Publish(0, P);
            fit::FitPass(k.state);
            footZ = k.model()[3].p[2] - L.a[2];
            fit::Publish(0, fit::Person{});
            return true;
        };
        StFitSkel straight, bent;
        leg(straight, 5.0f);
        leg(bent, 60.0f);
        float z1 = 0, z2 = 0, z3 = 0, z4 = 0;
        const bool lifted = run(straight, 0.02f, false, z1) && std::fabs(z1) < 0.001f;   // 2 cm under the ground: lifted
        const bool standing = run(straight, -0.02f, true, z2) && straight.Same() && std::fabs(z2 - 0.02f) < 1e-5f;
        const bool pulled = run(bent, -0.02f, true, z3) && std::fabs(z3) < 0.001f;
        const bool notKnown = run(bent, -0.02f, false, z4) && bent.Same();
        // a straight leg (98 % of its reach) asked for its own place: no lift (the soft reach starts at the clip's own)
        fit::LimbSolve own;
        const V3 Hs{0, 0, 1.0f}, Ks{0.02f, 0, 0.55f}, As{0, 0, 0.13f};
        const bool noLift = fit::SolveLimb(Hs, Ks, As, As, V3{0, 1, 0}, nullptr, 0.0f, own) && within(own.end, As, 1e-4f) && !own.clamped;
        // cut short: a straight leg asked 10 cm further down reports how far it stays
        fit::LimbSolve ls;
        const bool cut = fit::SolveLimb(V3{0, 0, 1.0f}, V3{0, 0, 0.55f}, V3{0, 0, 0.13f}, V3{0, 0, 0.03f}, V3{0, 1, 0}, nullptr, 0.0f, ls) && ls.clamped &&
                         fit::Len(fit::Sub(V3{0, 0, 0.03f}, ls.end)) > 0.09f;
        // the search: a hand on the floor is counted; an end found nothing for keeps its nearest
        fit::Search S;
        S.nearM = 0.05f;
        fit::Bones B;
        B.x[fit::bLHand] = StFitBone(0.3f, 0.3f, -0.99f), B.ok[fit::bLHand] = true;   // the palm (2 cm toward +z) 1 cm over the ground
        B.x[fit::bRHand] = StFitBone(0.0f, 2.0f, 0.5f), B.ok[fit::bRHand] = true;
        fit::Capsule distant;
        distant.a = V3{0, 2.3f, 0.5f}, distant.b = V3{0, 2.3f, 0.6f}, distant.r = 0.1f, distant.def = 9;
        for (int i = 0; i < 10; ++i) fit::Sample(S, 0, B, &distant, 1, -0.98f);
        fit::Found best;
        const std::vector<fit::Found> got = fit::Results(S, 0.5f);
        bool handFloor = false;
        for (const fit::Found& f : got) handFloor = handFloor || (f.end == 0 && f.cand == fit::kGround);
        const bool miss = fit::Best(S, 0, 1, best) && best.cand < 0 && S.nearestC[0][1] == 9 && std::fabs(S.nearest[0][1] - 0.2f) < 0.01f;
        if (!lifted || !standing || !pulled || !notKnown || !noLift || !cut || !handFloor || !miss) {
            std::printf("FAIL fit ground: lifted %d (%.3f) standing %d (%.3f) pulled %d (%.3f) unknown sole %d no lift %d cut %d hand on the floor %d near miss %d (%.3f, %d)\n",
                        lifted, z1, standing, z2, pulled, z3, notKnown, noLift, cut, handFloor, miss, S.nearest[0][1], S.nearestC[0][1]);
            ++fails;
        }
    }
    {   // the cost, offline: a stand-in person of four limbs (arms and legs: root, middle, end and 81 bones below each end,
        // 14 of them finger joints on the hands), push-out on against 14 capsules, every limb anchored to a point: the pass's
        // own time a skeleton, the mean of 2000 (this machine, this build; printed, bounded only loosely)
        std::vector<int> parent = {-1};
        std::vector<pose::Xf> local = {StFitBone(0, 0, 1.0f)};
        std::vector<std::pair<int, int>> idx;
        fit::Person P;
        for (int limb = 0; limb < 4; ++limb) {
            const int root = static_cast<int>(local.size());
            parent.push_back(0), local.push_back(StFitBone(0.1f * (limb - 1.5f), 0.0f, 0.1f, 0, 1, 0, 80.0f + 10.0f * limb));
            parent.push_back(root), local.push_back(StFitBone(0.28f, 0, 0, 0, 0, 1, 40));
            parent.push_back(root + 1), local.push_back(StFitBone(0.26f, 0, 0));
            for (int c = 0; c < 81; ++c) parent.push_back(root + 2), local.push_back(StFitBone(0.02f + 0.001f * c, 0.001f * (c % 7), 0.0f, 0, 0, 1, 5.0f + c % 11));
            idx.push_back({limb * 3, root}), idx.push_back({1 + limb * 3, root + 1}), idx.push_back({2 + limb * 3, root + 2});
        }
        StFitSkel k;
        k.Build(parent, local, idx);
        P.state = k.state, P.posed = k.posed;
        std::vector<int> joints;
        std::string why;
        bool derived = true;
        for (int limb = 0; limb < 4; ++limb) {
            const int root = 1 + limb * 84;
            std::vector<fit::Named> named = {{root, limb * 3, fit::kRoot, -1, NAN}, {root + 1, 1 + limb * 3, fit::kMid, -1, NAN}, {root + 2, 2 + limb * 3, fit::kEnd, -1, NAN}};
            if (limb < 2)
                for (int f = 0; f < 14; ++f) named.push_back({root + 3 + f, 0, fit::kFinger, f % 3, 40.0f * fit::kDeg});
            fit::Limb& L = P.limb[limb];
            L.kind = limb < 2 ? fit::kArm : fit::kLeg, L.side = limb % 2 ? 'r' : 'l';
            derived = derived && fit::DeriveLimb(k.mem, k.posed, named, P, L, joints, why);
            const pose::Xf& end = k.model()[root + 2];
            fit::Put(fit::Add(fit::Of(end.p), V3{0.03f, 0.02f, -0.02f}), L.a);
            L.target = fit::kPoint, L.weight = 1.0f, L.cap = 0.3f, L.fingers = limb < 2 ? 1.0f : 0.0f, L.push = true, L.pushWeight = 1.0f, L.pushGen = 90;
        }
        // finger joints need a bone index of their own for the slot-table check: 12 and up
        int nextIdx = 12;
        for (int i = 0; i < P.nEdits; ++i)
            if (P.e[i].role == fit::kFinger) P.e[i].bidx = nextIdx, k.table()[nextIdx++] = static_cast<std::int16_t>(P.e[i].slot);
        k.clip = k.mem;   // Reset() puts the table back too: with these
        P.nLimbs = 4;
        P.nOther = 14;
        for (int c = 0; c < 14; ++c) P.other[c].a = V3{-0.3f + 0.05f * c, 0.3f, 0.5f}, P.other[c].b = V3{-0.3f + 0.05f * c, 0.3f, 1.2f}, P.other[c].r = 0.08f, P.other[c].def = c;
        fit::Publish(0, P);
        LARGE_INTEGER f{}, t0{}, t1{};
        QueryPerformanceFrequency(&f);
        double total = 0.0;
        const int runs = 2000;
        for (int i = 0; i < runs; ++i) {
            k.Reset();
            QueryPerformanceCounter(&t0);
            fit::FitPass(k.state);
            QueryPerformanceCounter(&t1);
            total += static_cast<double>(t1.QuadPart - t0.QuadPart);
        }
        const double us = total * 1e6 / static_cast<double>(f.QuadPart) / runs;
        const unsigned composed = fit::g_composed[0].load(), rotated = fit::g_rotated[0].load();
        fit::Publish(0, fit::Person{});
        std::printf("fit cost (offline): the pass on a stand-in of 4 limbs, %u rotation(s) written, %u bone(s) recomputed, push-out against 14 capsules: %.1f us a skeleton "
                    "(mean of %d)\n",
                    rotated, composed, us, runs);
        // nothing loose: every limb derived, 3 x 4 + 28 finger joints turned, 4 x 84 recomputed, under a millisecond
        if (!derived || composed != 4 * 84 || rotated < 12 || us > 1000.0) {
            std::printf("FAIL fit cost: derived %d (%s), %u recomputed, %u turned, %.1f us\n", derived, why.c_str(), composed, rotated, us);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("fit", SelftestFit)
