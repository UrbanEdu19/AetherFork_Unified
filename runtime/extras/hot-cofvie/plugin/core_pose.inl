// Part of hotcofvie_core.cpp: the pose pass (2026-12-14, the owner's yes to "the raised state by posing").
// The host hooks the game's forward-kinematics pass (hotcofvie_host.cpp; VISE's skeleton-pose document) and calls
// PoseAfter right after the game's own pass, for every skeleton, on the game's worker threads. What is written into the
// skeleton there is what is drawn (the idea of posing after the pass: VISF by fxceless, see CREDITS).
//
// Layout (VISE's document, to be proven here step by step): *state is the bone array, stride 0x30: rotation float[4],
// position float[4], scale float[4]; local transforms at slot*0x30, model-space ones at (posed+1+slot)*0x30; the posed
// bone count is the u32 at state+0x1D8.
//
// Research commands (`pose ...`), each one small and read-only until `pose scale` / `pose lift`:
//   pose hook                    is the pass hooked, how often our function ran, how often on the target
//   pose target player|<lo> <hi>|off   the skeleton we act on (the game's ped_skeleton_of on the ped's object)
//   pose find                    the slots of the six MH_C_Penis* bones, by their place (the game's bone positions
//                                against the model-space array)
//   pose verify                  does model[slot] equal parent * local for the chain, and in which order
//   pose scale <f> | pose lift <deg base> [<deg 01> ...] | pose clear    the write, on the found slots
Vec3f ToCarAxes(const PedKey& veh, const Vec3f& p, const Vec3f& c, float headingDeg);   // core_cars.inl

namespace pose {

constexpr std::uintptr_t kRvaSkeletonOf = 0x04E258A0;
constexpr std::uintptr_t kRvaResolvePed = 0x0526E340;
constexpr std::uint8_t kSkeletonOfStart[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0xE8};
constexpr int kChain = 6;
const char* const kChainNames[kChain] = {"mh_c_penisbase", "mh_c_penis01", "mh_c_penis02", "mh_c_penis03", "mh_c_penishead", "mh_c_penistip"};

struct Xf {
    float r[4], p[4], s[4];   // rotation x y z w, position, scale (16 bytes each)
};
static_assert(sizeof(Xf) == 0x30, "a bone transform is 0x30 bytes");

struct Cfg {
    void* state = nullptr;
    int slot[kChain] = {-1, -1, -1, -1, -1, -1};
    float lift[kChain] = {};      // radians about the bone's own z, added to its local rotation
    float scaleLen = 1.0f, scaleThick = 1.0f;   // on the base (its children inherit it)
    bool write = false;
};

std::atomic<void*> g_target{nullptr};
std::atomic<const Cfg*> g_cfg{nullptr};   // published whole, never changed after (old ones are left: a few bytes each)
std::atomic<std::uint64_t> g_calls{0}, g_hits{0}, g_writes{0};
PedKey g_ped{0, 0};
Cfg g_edit;   // the tick thread's working copy

void QMul(const float* a, const float* b, float* o) {   // o = a * b (x y z w)
    const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    o[0] = x, o[1] = y, o[2] = z, o[3] = w;
}
void QRot(const float* q, const float* v, float* o) {   // o = q v q*
    const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]), ty = 2.0f * (q[2] * v[0] - q[0] * v[2]), tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
    const float x = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
    const float y = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
    const float z = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
    o[0] = x, o[1] = y, o[2] = z;
}
// child's model-space transform from its parent's and its own local one
void Compose(const Xf& P, const Xf& L, Xf& M) {
    QMul(P.r, L.r, M.r);
    float sp[3] = {P.s[0] * L.p[0], P.s[1] * L.p[1], P.s[2] * L.p[2]}, rp[3];
    QRot(P.r, sp, rp);
    M.p[0] = P.p[0] + rp[0], M.p[1] = P.p[1] + rp[1], M.p[2] = P.p[2] + rp[2], M.p[3] = L.p[3];
    M.s[0] = P.s[0] * L.s[0], M.s[1] = P.s[1] * L.s[1], M.s[2] = P.s[2] * L.s[2], M.s[3] = L.s[3];
}
// the parent's model-space transform, from a bone's model-space and local ones (as the game left them)
void ParentOf(const Xf& M, const Xf& L, Xf& P) {
    const float lc[4] = {-L.r[0], -L.r[1], -L.r[2], L.r[3]};
    QMul(M.r, lc, P.r);
    for (int k = 0; k < 3; ++k) P.s[k] = std::fabs(L.s[k]) > 1e-6f ? M.s[k] / L.s[k] : M.s[k];
    P.s[3] = M.s[3];
    float sp[3] = {P.s[0] * L.p[0], P.s[1] * L.p[1], P.s[2] * L.p[2]}, rp[3];
    QRot(P.r, sp, rp);
    P.p[0] = M.p[0] - rp[0], P.p[1] = M.p[1] - rp[1], P.p[2] = M.p[2] - rp[2], P.p[3] = M.p[3];
}

// ---- The raised state (Aim's way when the pass is hooked; seen in game 2026-12-14) ----
// The tick publishes what it wants (Live, below); the pass, each time it has posed his skeleton, turns the chain's base
// so that base -> tip points there, and poses the chain again from it. The chain's slots are read every pass from the
// pass's own slot table by the game's bone indices (seen: GET_ENTITY_BONE_INDEX_BY_NAME's index is that table's index),
// and nothing is written when the skeleton's posed count is not the one the indices were read for (a look rebuild
// renumbers the bones: 819 posed dressed, 613 undressed on Jason).
struct Live {
    void* state = nullptr;
    std::uint32_t posed = 0;
    int bone[kChain] = {-1, -1, -1, -1, -1, -1};
    int pelvis = -1, spine = -1;
    float blend = 0.0f;       // 0 the game's pose .. 1 ours
    bool toward = false;      // toward `point`; otherwise at `theta`
    float theta = 0.0f;       // radians from straight down his spine toward his front
    float point[3] = {};      // toward: the target in his model space (the entity's own axes)
    float len = 1.0f, thick = 1.0f;
    float stretch = 1.0f;     // toward: the chain may grow to this many of its own lengths to reach the place (her pelvis)
};
Live g_ring[8];                       // written by the tick one after another, read whole by the pass
std::atomic<unsigned> g_ringAt{0};
std::atomic<std::uint64_t> g_raises{0};
constexpr float kThetaMin = 25.0f * 0.0174532925f, kThetaMax = 160.0f * 0.0174532925f, kSideMax = 35.0f * 0.0174532925f;

inline float Dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline bool Norm3(float* v) {
    const float n = std::sqrt(Dot3(v, v));
    if (!(n > 1e-5f) || !std::isfinite(n)) return false;
    v[0] /= n, v[1] /= n, v[2] /= n;
    return true;
}

void Raise(void* state, const Live& L) {
    const std::uint32_t posed = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(state) + 0x1D8);
    Xf* bones = *reinterpret_cast<Xf**>(state);
    if (!bones || posed != L.posed || posed == 0 || posed > 4096) return;
    const std::int16_t* table = reinterpret_cast<const std::int16_t*>(reinterpret_cast<const char*>(bones) + static_cast<std::size_t>(posed) * 0x60 + 0x30);
    int slot[kChain + 2];
    for (int i = 0; i < kChain + 2; ++i) {
        const int b = i < kChain ? L.bone[i] : i == kChain ? L.pelvis : L.spine;
        if (b < 0 || b >= 4096) return;
        slot[i] = table[b];
        if (slot[i] < 0 || static_cast<std::uint32_t>(slot[i]) >= posed) return;
    }
    Xf* model = bones + posed + 1;
    const float* pel = model[slot[kChain]].p;
    const float* spn = model[slot[kChain + 1]].p;
    const float* bas = model[slot[0]].p;
    const float* tip = model[slot[kChain - 1]].p;
    // his body's frame: up his spine, his front through the chain's base, his side
    float up[3] = {spn[0] - pel[0], spn[1] - pel[1], spn[2] - pel[2]};
    if (!Norm3(up)) return;
    float fw[3] = {bas[0] - pel[0], bas[1] - pel[1], bas[2] - pel[2]};
    const float u0 = Dot3(fw, up);
    fw[0] -= up[0] * u0, fw[1] -= up[1] * u0, fw[2] -= up[2] * u0;
    if (!Norm3(fw)) return;
    const float side[3] = {up[1] * fw[2] - up[2] * fw[1], up[2] * fw[0] - up[0] * fw[2], up[0] * fw[1] - up[1] * fw[0]};
    float d[3] = {tip[0] - bas[0], tip[1] - bas[1], tip[2] - bas[2]};
    if (!Norm3(d)) return;
    float theta = L.theta, phi = 0.0f, reach = 1e9f;   // reach: toward a place, the chain's own lengths that fit before it
    if (L.toward) {
        float w[3] = {L.point[0] - bas[0], L.point[1] - bas[1], L.point[2] - bas[2]};
        const float chain = std::sqrt((tip[0] - bas[0]) * (tip[0] - bas[0]) + (tip[1] - bas[1]) * (tip[1] - bas[1]) + (tip[2] - bas[2]) * (tip[2] - bas[2]));
        if (chain > 0.01f) reach = std::sqrt(Dot3(w, w)) / chain;
        if (!Norm3(w)) return;
        // a target behind his front plane (she sits beside him, her pelvis behind the chain's base: "Car: her hand",
        // 2026-12-14) is not pointed at: the option's angle, straight ahead
        if (Dot3(w, fw) >= 0.0f) {
            theta = std::atan2(Dot3(w, fw), -Dot3(w, up));
            phi = std::asin(std::clamp(Dot3(w, side), -1.0f, 1.0f));
        } else {
            reach = 1e9f;
        }
    }
    theta = std::clamp(theta, kThetaMin, kThetaMax);
    phi = std::clamp(phi, -kSideMax, kSideMax);
    const float cp = std::cos(phi), sp = std::sin(phi), st = std::sin(theta), ct = std::cos(theta);
    const float w[3] = {cp * (st * fw[0] - ct * up[0]) + sp * side[0], cp * (st * fw[1] - ct * up[1]) + sp * side[1],
                        cp * (st * fw[2] - ct * up[2]) + sp * side[2]};
    // the turn that takes the chain there, its angle eased by the blend
    float ax[3] = {d[1] * w[2] - d[2] * w[1], d[2] * w[0] - d[0] * w[2], d[0] * w[1] - d[1] * w[0]};
    const float blend = std::clamp(L.blend, 0.0f, 1.0f);
    float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (Norm3(ax)) {
        const float half = std::acos(std::clamp(Dot3(d, w), -1.0f, 1.0f)) * blend * 0.5f, sh = std::sin(half);
        q[0] = ax[0] * sh, q[1] = ax[1] * sh, q[2] = ax[2] * sh, q[3] = std::cos(half);
    }
    Xf parent;
    ParentOf(model[slot[0]], bones[slot[0]], parent);
    Xf local = bones[slot[0]];
    float turned[4];
    QMul(q, model[slot[0]].r, turned);
    const float pc[4] = {-parent.r[0], -parent.r[1], -parent.r[2], parent.r[3]};
    QMul(pc, turned, local.r);
    const float n = std::sqrt(local.r[0] * local.r[0] + local.r[1] * local.r[1] + local.r[2] * local.r[2] + local.r[3] * local.r[3]);
    if (!(n > 1e-5f) || !std::isfinite(n)) return;
    for (float& v : local.r) v /= n;
    // a longer chain stops at what it points at (a size over 100 % never goes through the target's bone)
    const float asked = std::clamp(L.len, 0.5f, 2.0f), fits = asked > 1.0f ? std::max(1.0f, std::min(asked, reach)) : asked;
    // ... and one that is too short for the place it points at grows to reach it, up to `stretch` (2026-12-15, measured
    // in the game: in Cowgirl1 her pelvis bone is 26 cm from the chain's base and the chain 11 cm long: it showed
    // behind her, short of her)
    const float grown = L.toward && L.stretch > fits && reach < 1e8f ? std::clamp(reach, fits, L.stretch) : fits;
    const float len = 1.0f + (grown - 1.0f) * blend, thick = 1.0f + (std::clamp(L.thick, 0.5f, 2.0f) - 1.0f) * blend;
    local.s[0] *= len, local.s[1] *= thick, local.s[2] *= thick;   // x runs along the chain
    for (int i = 0; i < kChain; ++i) {
        if (i > 0) local = bones[slot[i]];
        Xf m;
        Compose(parent, local, m);
        bones[slot[i]] = local;
        model[slot[i]] = m;
        parent = m;
    }
    g_raises.fetch_add(1, std::memory_order_relaxed);
}

// On the game's worker threads, right after the game's pass, for every skeleton. Tiny; no natives, no locks, no log.
void PoseAfter(void* state, void*, void*) {
    g_calls.fetch_add(1, std::memory_order_relaxed);
    if (state != g_target.load(std::memory_order_relaxed)) return;
    g_hits.fetch_add(1, std::memory_order_relaxed);
    const Cfg* c = g_cfg.load(std::memory_order_acquire);
    if (!c || !c->write || c->state != state) {   // no research write: the raised state, when the tick asks for it
        const Live L = g_ring[g_ringAt.load(std::memory_order_acquire) & 7];
        if (L.state == state && L.blend > 0.0f) Raise(state, L);
        return;
    }
    const std::uint32_t posed = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(state) + 0x1D8);
    Xf* bones = *reinterpret_cast<Xf**>(state);
    if (!bones || posed == 0 || posed > 4096) return;
    for (int i = 0; i < kChain; ++i)
        if (c->slot[i] < 0 || static_cast<std::uint32_t>(c->slot[i]) >= posed) return;
    // the base's parent as the game posed it; then the chain again from our local transforms
    Xf parent;
    ParentOf(bones[posed + 1 + c->slot[0]], bones[c->slot[0]], parent);
    for (int i = 0; i < kChain; ++i) {
        Xf local = bones[c->slot[i]];
        if (c->lift[i] != 0.0f) {
            const float h = c->lift[i] * 0.5f, dz[4] = {0.0f, 0.0f, std::sin(h), std::cos(h)};
            QMul(local.r, dz, local.r);
        }
        if (i == 0) local.s[0] *= c->scaleLen, local.s[1] *= c->scaleThick, local.s[2] *= c->scaleThick;   // x runs along the chain
        Xf model;
        Compose(parent, local, model);
        bones[c->slot[i]] = local;
        bones[posed + 1 + c->slot[i]] = model;
        parent = model;
    }
    g_writes.fetch_add(1, std::memory_order_relaxed);
}

// (1.3.3) The writers after the game's pass, in one fixed order whoever installed the hook: Aim's raise and the `pose`
// research writes (PoseAfter, 100), the body shape (200, core_bodyshape.inl), the tongue (300). Each module registers its
// writer once, at load (HC_AFTER_PASS: never while the pass runs), and keeps its own guards (no natives, no locks, no
// log in the pass; a structured-exception guard of its own when it writes). The host calls PassAll for every skeleton.
using AfterPassFn = void (*)(void* state);
constexpr int kAfterMax = 8;
struct AfterPass {
    int order;
    const char* name;
    AfterPassFn fn;
};
AfterPass g_after[kAfterMax];
int g_afterN = 0;
struct AfterPassAdd {
    AfterPassAdd(int order, const char* name, AfterPassFn fn) {
        if (g_afterN >= kAfterMax) return;
        int i = g_afterN++;
        for (; i > 0 && g_after[i - 1].order > order; --i) g_after[i] = g_after[i - 1];
        g_after[i] = AfterPass{order, name, fn};
    }
};
#define HC_AFTER_PASS(order, name, fn) static const ::pose::AfterPassAdd HC_COMMAND_CAT(kAfterPassAdd_, __COUNTER__){order, name, fn};

void PoseAfterAim(void* state) { PoseAfter(state, nullptr, nullptr); }
HC_AFTER_PASS(100, "aim", PoseAfterAim)

void PassAll(void* state, void*, void*) {
    // (1.3.3, `perf`) every skeleton counted, one in 64 timed (atomics only: this runs on the game's pose threads)
    if (perf::g_on && (perf::g_poseCalls.fetch_add(1, std::memory_order_relaxed) & 63) == 0) {
        const long long t0 = perf::Now();
        for (int i = 0; i < g_afterN; ++i) g_after[i].fn(state);
        const long long ns = static_cast<long long>(perf::Ms(t0, perf::Now()) * 1e6);
        perf::g_poseTimed.fetch_add(1, std::memory_order_relaxed);
        perf::g_poseNs.fetch_add(ns, std::memory_order_relaxed);
        long long was = perf::g_poseMaxNs.load(std::memory_order_relaxed);
        while (ns > was && !perf::g_poseMaxNs.compare_exchange_weak(was, ns, std::memory_order_relaxed)) {}
        return;
    }
    for (int i = 0; i < g_afterN; ++i) g_after[i].fn(state);
}

bool HostHas() { return g_host && g_host->size >= offsetof(wardrobe_host, set_pose_after) + sizeof(void*) && g_host->set_pose_after; }

void Publish() {
    Cfg* c = new Cfg(g_edit);
    g_cfg.store(c, std::memory_order_release);
}

const char* g_why = "";
void* g_obj = nullptr;
void* SkeletonOf(const PedKey& ped) {
    const hcv_api* a = hcv::api();
    g_obj = nullptr;
    if (!ped.first) { g_why = "no ped"; return nullptr; }
    void* obj = nullptr;
    if (a && HCV_API_HAS(a, entity_ptr) && a->entity_ptr) {
        hcv_entity_ref ref{ped.first, ped.second};
        obj = a->entity_ptr(&ref);
    } else {
        // The game's own way from a ped handle to its object, as every ped native does it (VISE's native notes: "resolves
        // CPed* via 0x14526E340"): one argument, the address of the 16-byte handle. Called on the script thread, as the
        // natives do. Its bytes are tested first: push rsi; sub rsp,20h; call; ... mov edx, 94821659h (the ped type).
        std::uint8_t h[26] = {};
        const std::uint8_t start[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8}, type[] = {0xBA, 0x59, 0x16, 0x82, 0x94};
        if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaResolvePed), h, sizeof(h)) || std::memcmp(h, start, sizeof(start)) != 0 ||
            std::memcmp(h + 21, type, sizeof(type)) != 0) {
            g_why = "the game's handle function is not where we expect it";
            return nullptr;
        }
        const std::uint64_t handle[2] = {ped.first, ped.second};
        obj = reinterpret_cast<void* (*)(const std::uint64_t*)>(g_base + kRvaResolvePed)(handle);
    }
    g_obj = obj;
    std::uint8_t head[sizeof(kSkeletonOfStart)] = {};
    if (!obj) { g_why = "no object address for the ped"; return nullptr; }
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRvaSkeletonOf), head, sizeof(head)) || std::memcmp(head, kSkeletonOfStart, sizeof(head)) != 0) {
        g_why = "the game's function is not where we expect it";
        return nullptr;
    }
    g_why = "the game's function gave nothing";
    return reinterpret_cast<void* (*)(void*)>(g_base + kRvaSkeletonOf)(obj);
}

bool ReadBones(void* state, std::uint32_t& posed, std::vector<Xf>& out) {
    std::uintptr_t arr = 0;
    if (!state || !ReadOk(static_cast<const char*>(state) + 0x1D8, &posed, 4) || !ReadOk(state, &arr, 8) || !arr || posed == 0 || posed > 4096) return false;
    out.resize(static_cast<std::size_t>(posed) * 2 + 1);
    return ReadOk(reinterpret_cast<const void*>(arr), out.data(), out.size() * sizeof(Xf));
}

bool Ready() { return HostHas() && g_host->pose_hook_ok; }

// PassAll in as the host's after-pass function, once (every writer that wants the pass asks this); false: not hooked
bool g_passIn = false;
bool InstallPass() {
    if (!Ready()) return false;
    if (!g_passIn) {
        g_host->set_pose_after(&PassAll);
        g_passIn = true;
    }
    return true;
}

// ---- The raised state, tick side ----
struct RaiseState {
    PedKey ped{0, 0};
    Live live;
    DWORD resolvedAt = 0, lastAt = 0;
    bool owns = false;        // g_target is ours (not a research target)
    bool installed = false;
    std::string why;          // the last reason it could not
};
RaiseState g_raise;

int BoneIndex(const PedKey& ped, const char* name) {
    std::uint64_t r[4] = {};
    if (!Call("GET_ENTITY_BONE_INDEX_BY_NAME", {ped.first, ped.second, static_cast<std::uint32_t>(hcv_engine_hash(name))}, r)) return -1;
    const std::int32_t bi = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    return bi > 0 && bi < 4096 ? bi : -1;
}

// His skeleton and the bone indices, read again (four times a second while it is wanted)
bool RaiseResolve(const PedKey& him) {
    Live& L = g_raise.live;
    void* st = SkeletonOf(him);
    std::uint32_t posed = 0;
    std::uintptr_t arr = 0;
    if (!st || !ReadOk(static_cast<const char*>(st) + 0x1D8, &posed, 4) || !ReadOk(st, &arr, 8) || !arr || posed == 0 || posed > 4096) {
        g_raise.why = st ? "his skeleton did not read" : g_why;
        return false;
    }
    int bone[kChain + 2];
    for (int i = 0; i < kChain + 2; ++i) {
        bone[i] = BoneIndex(him, i < kChain ? kChainNames[i] : i == kChain ? "skel_pelvis" : "skel_spine2");
        std::int16_t slot = -1;
        if (bone[i] < 0 || !ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(posed) * 0x60 + 0x30 + static_cast<std::uintptr_t>(bone[i]) * 2), &slot, 2) ||
            slot < 0 || static_cast<std::uint32_t>(slot) >= posed) {
            g_raise.why = std::string("no posed bone ") + (i < kChain ? kChainNames[i] : i == kChain ? "skel_pelvis" : "skel_spine2");
            return false;
        }
    }
    L.state = st, L.posed = posed;
    for (int i = 0; i < kChain; ++i) L.bone[i] = bone[i];
    L.pelvis = bone[kChain], L.spine = bone[kChain + 1];
    g_raise.ped = him;
    return true;
}

void RaisePublish() {
    const unsigned n = g_ringAt.load(std::memory_order_relaxed) + 1;
    g_ring[n & 7] = g_raise.live;
    g_ringAt.store(n, std::memory_order_release);
}

void RaiseOff() {
    g_raise.live.blend = 0.0f;
    g_raise.live.state = nullptr;
    RaisePublish();
    if (g_raise.owns) g_target.store(nullptr);
    g_raise.owns = false;
    g_raise.ped = {0, 0};
}

// Every frame from Aim. want: raised (eased in over 0.8 s), or let go (eased out over 0.4 s, then off). thetaDeg: from
// straight down; target: a place in the world to point at instead (toward the partner). False when it cannot.
bool RaiseTick(const PedKey& him, bool want, float thetaDeg, const Vec3f* target, float len, float thick, float stretch = 1.0f) {
    const DWORD now = GetTickCount();
    const float dt = g_raise.lastAt ? std::clamp((now - g_raise.lastAt) / 1000.0f, 0.0f, 0.1f) : 0.0f;
    g_raise.lastAt = now;
    Live& L = g_raise.live;
    if (!Ready()) { g_raise.why = "the pass is not hooked"; return false; }
    if (want && him.first && (!(him == g_raise.ped) || now - g_raise.resolvedAt >= 250)) {
        g_raise.resolvedAt = now;
        if (!RaiseResolve(him)) {
            if (L.blend > 0.0f || g_raise.owns) RaiseOff();
            return false;
        }
    }
    if (!want || !him.first) {
        if (!g_raise.owns) return true;
        L.blend -= dt / 0.4f;
        if (L.blend <= 0.0f) { RaiseOff(); return true; }
        RaisePublish();
        return true;
    }
    L.blend = std::min(1.0f, L.blend + dt / 0.8f);
    L.theta = std::clamp(thetaDeg, 0.0f, 180.0f) * 0.0174532925f;
    L.toward = target != nullptr;
    if (target) {
        Vec3f c;
        float h = 0.0f;
        PosOf(him, c, h);
        const Vec3f m = ToCarAxes(him, *target, c, h);   // the entity's own axes: the skeleton's model space
        if (!std::isfinite(m.x + m.y + m.z)) L.toward = false;
        else L.point[0] = m.x, L.point[1] = m.y, L.point[2] = m.z;
    }
    L.len = len, L.thick = thick, L.stretch = stretch;
    RaisePublish();
    if (g_target.load() != L.state) {
        const Cfg* c = g_cfg.load();
        if (c && c->write) { g_raise.why = "a research write is on (pose clear)"; return false; }
        g_target.store(L.state);
        g_raise.owns = true;
    }
    if (!g_raise.installed) g_raise.installed = InstallPass();
    return true;
}

void Command(const std::string& arg) {
    std::istringstream is(arg);
    std::string sub;
    is >> sub;
    if (sub == "hook" || sub.empty()) {
        Log("pose hook: %s; our function ran %llu time(s), %llu on the target, %llu research write(s), %llu raise(s); target %p", !HostHas() ? "this host has no pose hook (restart with the new host)"
            : g_host->pose_hook_ok ? "the pass is hooked" : "the host could not hook the pass", static_cast<unsigned long long>(g_calls.load()),
            static_cast<unsigned long long>(g_hits.load()), static_cast<unsigned long long>(g_writes.load()),
            static_cast<unsigned long long>(g_raises.load()), g_target.load());
    } else if (sub == "target") {
        std::string a, b;
        is >> a >> b;
        if (a == "off") {
            g_target.store(nullptr);
            g_edit = Cfg{};
            Publish();
            Log("pose target: off (the after-pass writers stay in: the body shape and others may use the pass)");
            return;
        }
        if (!HostHas() || !g_host->pose_hook_ok) { Log("pose target: the pass is not hooked"); return; }
        const PedKey ped = a == "player" ? PlayerPed() : PedKey{std::strtoull(a.c_str(), nullptr, 16), std::strtoull(b.c_str(), nullptr, 16)};
        void* st = SkeletonOf(ped);
        std::uint32_t posed = 0;
        std::vector<Xf> bones;
        if (!st || !ReadBones(st, posed, bones)) { Log("pose target: no skeleton for that ped %llX %llX (state %p, object %p: %s)", static_cast<unsigned long long>(ped.first), static_cast<unsigned long long>(ped.second), st, g_obj, st ? "the bone array did not read" : g_why); return; }
        g_ped = ped;
        g_edit = Cfg{};
        g_edit.state = st;
        Publish();
        g_target.store(st);
        g_raise.owns = false;
        g_raise.installed = InstallPass();
        Log("pose target: state %p, %u posed bone(s); our function is in", st, posed);
    } else if (sub == "find") {
        void* st = g_target.load();
        std::uint32_t posed = 0;
        std::vector<Xf> bones;
        if (!st || !ReadBones(st, posed, bones)) { Log("pose find: no target"); return; }
        Vec3f c;
        float h = 0.0f;
        PosOf(g_ped, c, h);
        std::string text;
        for (int i = 0; i < kChain; ++i) {
            bool ok = false;
            const Vec3f w = BoneAt(g_ped, kChainNames[i], ok);
            if (!g_edit.write) g_edit.slot[i] = -1;   // while we write, the places are ours: the slots are kept
            if (!ok) { text += std::string(" ") + kChainNames[i] + " (no such bone)"; continue; }
            const Vec3f m = ToCarAxes(g_ped, w, c, h);   // the ped's own axes (the game's entity transform)
            float best = 1e9f;
            int at = -1;
            for (std::uint32_t s = 0; s < posed; ++s) {
                const Xf& x = bones[posed + 1 + s];
                const float d = (x.p[0] - m.x) * (x.p[0] - m.x) + (x.p[1] - m.y) * (x.p[1] - m.y) + (x.p[2] - m.z) * (x.p[2] - m.z);
                if (d < best) best = d, at = static_cast<int>(s);
            }
            // the game's bone index for the name, and the pass's slot table at that index (i16 a bone, right after the
            // transforms): are they the same numbering?
            std::uint64_t r[4] = {};
            Call("GET_ENTITY_BONE_INDEX_BY_NAME", {g_ped.first, g_ped.second, static_cast<std::uint32_t>(hcv_engine_hash(kChainNames[i]))}, r);
            const std::int32_t bi = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
            std::int16_t tab = -2;
            std::uintptr_t arr = 0;
            if (bi >= 0 && bi < 4096 && ReadOk(st, &arr, 8) && arr)
                ReadOk(reinterpret_cast<const void*>(arr + static_cast<std::uintptr_t>(posed) * 0x60 + 0x30 + static_cast<std::uintptr_t>(bi) * 2), &tab, 2);
            char b[128];
            std::snprintf(b, sizeof b, " %s slot %d (%.1f cm off; bone %d, table %d; at %.2f %.2f %.2f)", kChainNames[i] + 5, at, std::sqrt(best) * 100.0f, bi, tab, m.x, m.y, m.z);
            text += b;
            if (!g_edit.write && best < 0.02f * 0.02f) g_edit.slot[i] = at;
        }
        Log("pose find (%u posed):%s", posed, text.c_str());
    } else if (sub == "verify") {
        void* st = g_target.load();
        std::uint32_t posed = 0;
        std::vector<Xf> bones;
        if (!st || !ReadBones(st, posed, bones)) { Log("pose verify: no target"); return; }
        std::string text;
        for (int i = 1; i < kChain; ++i) {
            if (g_edit.slot[i] < 0 || g_edit.slot[i - 1] < 0) continue;
            Xf m;
            Compose(bones[posed + 1 + g_edit.slot[i - 1]], bones[g_edit.slot[i]], m);
            const Xf& g = bones[posed + 1 + g_edit.slot[i]];
            const float dp = std::sqrt((m.p[0] - g.p[0]) * (m.p[0] - g.p[0]) + (m.p[1] - g.p[1]) * (m.p[1] - g.p[1]) + (m.p[2] - g.p[2]) * (m.p[2] - g.p[2]));
            const float dot = std::fabs(m.r[0] * g.r[0] + m.r[1] * g.r[1] + m.r[2] * g.r[2] + m.r[3] * g.r[3]);
            char b[96];
            std::snprintf(b, sizeof b, " %s: %.2f cm, rotation dot %.4f;", kChainNames[i] + 5, dp * 100.0f, dot);
            text += b;
        }
        const Xf& l0 = bones[g_edit.slot[0] < 0 ? 0 : g_edit.slot[0]];
        Log("pose verify (parent * local against the game's model-space):%s base local rot %.3f %.3f %.3f %.3f pos %.3f %.3f %.3f scale %.2f %.2f %.2f",
            text.c_str(), l0.r[0], l0.r[1], l0.r[2], l0.r[3], l0.p[0], l0.p[1], l0.p[2], l0.s[0], l0.s[1], l0.s[2]);
    } else if (sub == "scale" || sub == "lift" || sub == "clear") {
        if (sub == "clear") {
            g_edit.write = false;
            for (float& v : g_edit.lift) v = 0.0f;
            g_edit.scaleLen = g_edit.scaleThick = 1.0f;
        } else if (sub == "scale") {
            float len = 1.0f, thick = 1.0f;
            is >> len >> thick;
            g_edit.scaleLen = std::clamp(len, 0.5f, 2.0f), g_edit.scaleThick = std::clamp(thick, 0.5f, 2.0f);
            g_edit.write = true;
        } else {
            for (int i = 0; i < kChain; ++i) {
                float d = 0.0f;
                if (is >> d) g_edit.lift[i] = std::clamp(d, -120.0f, 120.0f) * 0.0174532925f;
            }
            g_edit.write = true;
        }
        for (int i = 0; i < kChain; ++i)
            if (g_edit.slot[i] < 0) g_edit.write = false;
        Publish();
        Log("pose %s: %s (lift %.0f %.0f %.0f %.0f %.0f %.0f degrees, scale %.2f long %.2f thick)", sub.c_str(),
            g_edit.write ? "written after every pass" : sub == "clear" ? "nothing written now" : "not written (run pose find first: a slot is missing)", g_edit.lift[0] * 57.29578f,
            g_edit.lift[1] * 57.29578f, g_edit.lift[2] * 57.29578f, g_edit.lift[3] * 57.29578f, g_edit.lift[4] * 57.29578f,
            g_edit.lift[5] * 57.29578f, g_edit.scaleLen, g_edit.scaleThick);
    } else {
        Log("pose hook | target player|<lo> <hi>|off | find | verify | scale <long> <thick> | lift <deg x6> | clear");
    }
}

void Shutdown() {
    g_target.store(nullptr);
    if (HostHas()) g_host->set_pose_after(nullptr);
    g_passIn = false;
}

}  // namespace pose
