// Part of hotcofvie_core.cpp: the scene camera. A script camera framing the pair while hot coffee plays: close, wide,
// a slow orbit, or free (the mouse turns it; the wheel or Page Up / Down zooms; Shift or the middle button with the
// mouse, or the arrows, move it left / right / up / down; Home puts it back), with optional scene lights (a warm key
// light and a cool rim light, drawn each frame) and lens blur (depth of field, focused on the pair). C cycles the
// views while a scene plays.
//
// Lens blur: _SET_CAM_DOF_PARAMS(cam, &settings) (0x143CDE4F0) copies a packed struct into the camera's
// depth-of-field override: floats at +0 (default 1.4), +4 / +8 (0.5, 256), +0xC / +0x10 / +0x14 (35, 35, 50: focal
// lengths in mm: 300 / 500 zoomed right in), and five flags at +0x18..+0x1C. Tried in game 2026-12-10 (edge
// variance of the background vs the pair): the flags turn the depth of field on; +4 = 0.02 kept the pair sharpest
// against a soft background. _SET_CAM_FOCUS_DISTANCE (0x143CDE8F0) sets a scripted camera's focus distance (+0x34C,
// weight +0x350): the pair's middle, every frame.
//
// How it is made safely (2026-12-10, from the code of build 1.0.2.1):
//   * CREATE_CAMERA_WITH_PARAMS (0x143CCFEE0 -> 0x143CE9850 -> 0x145A73370) makes the camera, then registers it as a
//     script object with the CURRENT SCRIPT's handler (0x140A54D90 -> 0x140D3B910), which reads the handler with no
//     null check: our tick has no owning script, so the call would fault. It runs as one of the game's own scripts
//     (AsScriptV, as REQUEST_ANIM_DICT does); the camera then belongs to that script, and dies with it.
//   * DESTROY_CAM(cam, false) unregisters it from the current script's handler (null-safe): it too runs as the
//     script that made the camera, or nothing happens.
//   * SET_CAM_ACTIVE, SET_CAM_COORD, POINT_CAM_AT_COORD, SET_CAM_FOV and RENDER_SCRIPT_CAMS use only the camera pool
//     and the camera manager.
//   * The camera type: DEFAULT_SCRIPTED_CAMERA (joaat 0x019286A9), found in the build's camera metadata store.
//   * The GATE: making a camera (0x145A734C0) and showing script cameras (0x145B7ECD0) go ahead only while the byte
//     at 0x14AB7F998 is 1. The game sets it for its script phase each frame (sampled: 1 in 1.3 % of the time, reset
//     10-20 ms after a poke) and our tick runs outside that phase, so CREATE_CAMERA_WITH_PARAMS gave -1. CamGate
//     holds it at 1 around our own camera calls, as if they ran in that phase, and puts the old value back.
//   * A core that faults in tick is unloaded without Shutdown: the camera's handle is kept in the host's store
//     ("cam"), and the next core drops a camera left behind.

constexpr std::uint32_t kCamScripted = 0x019286A9;  // joaat("DEFAULT_SCRIPTED_CAMERA")

int g_camMode = 6;        // (the default: the director) 0 the game's camera, 1 close, 2 wide, 3 orbit, 4 free, 5 portrait, 6 director,
HC_OPTION("camera", g_camMode)   // saved in hotcoffee_options.ini (core_frame.inl)
                          // 7 first person
constexpr int kCamCinema = 99;   // the Cinematic flow's shots (core_cinema.inl), not a choice
bool g_camLight = true;   // scene lights while our camera shows
HC_OPTION("lights", g_camLight)   // saved in hotcoffee_options.ini (core_frame.inl)
const std::vector<std::string> kCamModes{"Game", "Close", "Wide", "Orbit", "Free", "Portrait", "Director", "First person"};
constexpr float kFpFov = 70.0f;   // first person's lens (vertical degrees): about vodka's F7 view, 105 across at 16:9
// Portrait copies the game's own close look as it leaves a cutscene (camgrab, 2026-12-11: 1.3 m from Lucia's head,
// level with it, fov 33.4, no colour grade; the background soft): the faces, a long lens, lens blur on them.
constexpr float kPortraitFov = 33.4f, kPortraitDist = 1.3f;

struct CamState {
    int cam = -1;                 // our camera, -1 none
    std::uintptr_t inst = 0;      // the game script it was made as
    std::uint32_t script = 0;     // that script's id
    bool shown = false;           // rendering
    Vec3f target, aim;            // the pair's middle (followed slowly) and where the camera looks
    bool haveTarget = false;
    DWORD targetAt = 0;   // when the scene's first frame was framed (CamTick: the bones settle after it)
    float yaw = 0.0f, pitch = 18.0f, dist = 2.2f;  // free view, around the target (degrees, metres)
    float panR = 0.0f, panU = 0.0f;                 // the free view moved right / up from the pair's middle (m)
    Vec3f faces;                                    // the two heads' middle (followed slowly), for portrait views
    bool haveFaces = false;
    Vec3f headA, headB;                             // the player's head and the partner's (followed slowly)
    bool haveHeads = false;
    Vec3f contact;                                  // (1.3.3) his chain's base and her target's middle (core_contact.inl)
    bool haveContact = false;
    float curYaw = 0.0f, curPitch = 20.0f, curDist = 2.0f;  // the view last shown (free starts from it)
    float gameYaw = 0.0f, gamePitch = 0.0f;         // the game's own camera round the player, last frame (degrees)
    bool haveGame = false;
    bool lensSet = false;                           // the lens settings are on the camera
    DWORD checked = 0;                              // when it was last checked to be showing
    float orbit = 0.0f;                             // the orbit's turn
    float spread = 1.0f;                            // how far the pair's pelvises and heads spread (m), followed slowly
    float heading = 0.0f;                           // the player's heading when it started (the scene's frame)
    DWORD last = 0;
    float fpYaw = 0.0f, fpPitch = 0.0f, fpFov = kFpFov;   // first person: turned from the partner (degrees), its lens
    Vec3f fpEye;                                    // first person: the eyes, followed with a short lag
    bool haveEye = false;
};
CamState g_camS;

// The camera's code as studied (the register call and its caller): else no camera.
bool CamCodeOk() {
    static const std::uint8_t kMake[] = {0x56, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8D, 0x74, 0x24, 0x28};  // 0x145A73370
    static const std::uint8_t kReg[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x45, 0x31, 0xC0};  // 0x140D3B910
    return CodeIs(0x5A73370, kMake, sizeof(kMake)) && CodeIs(0x0D3B910, kReg, sizeof(kReg)) && ScriptCodeOk();
}

// The gate byte, checked against the code that reads it (cmp byte [rip+disp], 1 at 0x145A734C6): 0 if not as studied.
std::uint8_t* CamGateByte() {
    constexpr std::uintptr_t kRvaCheck = 0x5A734C6, kRvaGate = 0xAB7F998;
    std::uint8_t b[7];
    if (!g_base || !ReadOk(reinterpret_cast<const void*>(g_base + kRvaCheck), b, sizeof(b)) || b[0] != 0x80 || b[1] != 0x3D || b[6] != 1) return nullptr;
    std::int32_t disp;
    std::memcpy(&disp, b + 2, 4);
    if (kRvaCheck + 7 + static_cast<std::intptr_t>(disp) != kRvaGate) return nullptr;
    return reinterpret_cast<std::uint8_t*>(g_base + kRvaGate);
}

struct CamGate {
    std::uint8_t* p = CamGateByte();
    std::uint8_t old = 0;
    CamGate() { if (p) { old = *p; *p = 1; } }
    ~CamGate() { if (p) *p = old; }
};

bool CamAlive() {
    if (g_camS.cam < 0) return false;
    std::uint64_t r[4] = {};
    return Call("DOES_CAM_EXIST", {static_cast<std::uint32_t>(g_camS.cam)}, r) && (r[0] & 0xFF);
}

// Is the script the camera was made as still that script (not ended, not replaced)?
bool CamScriptLive() {
    if (!g_camS.inst || !ScriptCodeOk()) return false;
    auto instanceOf = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(g_base + kRvaInstanceOf);
    std::uint8_t state = 7;
    return instanceOf(g_camS.script) == g_camS.inst && ReadOk(reinterpret_cast<const void*>(g_camS.inst + 0x344), &state, 1) &&
           state != 7;
}

std::uint64_t Xy(const Vec3f& v) { return hcv_f2u(v.x) | (static_cast<std::uint64_t>(hcv_f2u(v.y)) << 32); }

bool CamMake(const Vec3f& at, float fov) {
    if (g_camS.cam >= 0) return true;
    if (!CamCodeOk() || !CamGateByte()) { Log("camera: the game's code is not as studied; no camera"); return false; }
    std::uint32_t id = 0;
    std::uintptr_t inst = OwningScript(&id);
    if (!inst) { Log("camera: no game script to make it as"); return false; }
    struct Box {
        std::uint64_t xy, z, fov;
        int cam;
    } box{Xy(at), hcv_f2u(at.z), hcv_f2u(fov), -1};
    AsScriptV(inst, [](void* c) {
        auto* b = static_cast<Box*>(c);
        std::uint64_t r[4] = {};
        CamGate gate;
        if (Call("CREATE_CAMERA_WITH_PARAMS", {kCamScripted, b->xy, b->z, 0, 0, b->fov, 0, 2}, r))
            b->cam = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    }, &box);
    g_camS.cam = box.cam;
    g_camS.inst = inst;
    g_camS.script = id;
    g_host->state_set("cam", &g_camS.cam, sizeof(g_camS.cam));
    bool ok = CamAlive();
    Log("camera: made %d as script %u: %s", box.cam, id, ok ? "exists" : "MISSING");
    if (!ok) g_camS.cam = -1;
    return ok;
}

// Shown as the script that made the camera: the game keeps a list of the scripts that asked for script cameras to
// show (0x145B7ECD0 adds the current script's id), and our tick has no script of its own, so asked from the tick the
// request could be dropped (seen 2026-12-10: the camera existed but the game's camera showed).
void CamShow(bool on, int easeMs) {
    if (g_camS.cam < 0) return;
    struct Box {
        int cam;
        bool on;
        int ease;
    } box{g_camS.cam, on, easeMs};
    auto fn = [](void* c) {
        auto* b = static_cast<Box*>(c);
        CamGate gate;
        std::uint64_t r[4] = {};
        Call("SET_CAM_ACTIVE", {static_cast<std::uint32_t>(b->cam), b->on ? 1u : 0u}, r);
        Call("RENDER_SCRIPT_CAMS", {b->on ? 1u : 0u, b->ease > 0 ? 1u : 0u, static_cast<std::uint32_t>(b->ease), 1, 0, 0}, r);
    };
    if (CamScriptLive()) AsScriptV(g_camS.inst, fn, &box);
    else fn(&box);
    g_camS.shown = on;
}

// Is our camera the one showing? (IS_CAM_RENDERING, the camera pool only)
bool CamRendering() {
    std::uint64_t r[4] = {};
    return g_camS.cam >= 0 && Call("IS_CAM_RENDERING", {static_cast<std::uint32_t>(g_camS.cam)}, r) && (r[0] & 0xFF);
}

// Back to the game's camera, and the camera destroyed (as the script that made it; when that script has ended, the
// game destroyed the camera with it).
void CamDrop(int easeMs = 0) {
    if (g_camS.cam < 0) return;
    if (CamAlive()) {
        CamShow(false, easeMs);
        if (CamScriptLive()) {
            int cam = g_camS.cam;
            AsScriptV(g_camS.inst, [](void* c) {
                std::uint64_t r[4] = {};
                CamGate gate;
                Call("DESTROY_CAM", {static_cast<std::uint32_t>(*static_cast<int*>(c)), 0}, r);
            }, &cam);
        }
        Log("camera: dropped %d%s", g_camS.cam, CamAlive() ? " (STILL THERE)" : "");
    }
    g_camS.cam = -1;
    g_camS.shown = false;
    g_camS.haveTarget = false;
    g_camS.lensSet = false;
    g_host->state_set("cam", &g_camS.cam, sizeof(g_camS.cam));
}

// A camera an earlier core left (it faulted): not ours to keep. Shown or not, the game's camera comes back.
void CamRestore() {
    int opts[6] = {};
    if (g_host->state_get("camopts", opts, sizeof(opts)) == static_cast<int>(sizeof(opts))) {
        g_camMode = std::clamp(opts[0], 0, static_cast<int>(kCamModes.size()) - 1);
        g_camLight = opts[1] != 0;
        g_camDof = opts[2] != 0;
        g_hcAuto = opts[3] != 0;
        g_hcAim = opts[4] != 0;
        g_hcBonus = opts[5] != 0;
    }
    int cam = -1;
    if (g_host->state_get("cam", &cam, sizeof(cam)) != static_cast<int>(sizeof(cam)) || cam < 0) return;
    g_camS.cam = cam;
    if (CamAlive()) {
        CamGate gate;
        std::uint64_t r[4] = {};
        Call("SET_CAM_ACTIVE", {static_cast<std::uint32_t>(cam), 0}, r);
        Call("RENDER_SCRIPT_CAMS", {0, 0, 0, 1, 0, 0}, r);
        Log("camera: %d was left by the last core; the game's camera is back (it is destroyed with its script)", cam);
    }
    g_camS.cam = -1;
    g_host->state_set("cam", &g_camS.cam, sizeof(g_camS.cam));
}

Vec3f BoneAt(const PedKey& p, const char* bone, bool& ok) {
    HC_PERF("BoneAt");   // (1.3.3) `perf`
    Vec3f v;
    ok = false;
    std::uint64_t r[4] = {};
    if (!p.first || !Call("GET_ENTITY_BONE_INDEX_BY_NAME", {p.first, p.second, static_cast<std::uint32_t>(hcv_engine_hash(bone))}, r)) return v;
    std::int32_t bi = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    if (bi <= 0) return v;
    std::uint64_t b[4] = {};
    if (!Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {p.first, p.second, static_cast<std::uint32_t>(bi)}, b)) return v;
    v = {hcv_u2f(b[0]), hcv_u2f(b[0] >> 32), hcv_u2f(b[1])};
    ok = v.x != 0.0f || v.y != 0.0f;
    return v;
}

// What to frame: the pair's pelvises and heads (two thirds toward the pelvises), and how far the four spread (m).
bool PairMiddle(Vec3f& out, float& spread) {
    Vec3f pts[4];
    bool ok[4] = {};
    pts[0] = BoneAt(PlayerPed(), "skel_pelvis", ok[0]);
    pts[1] = BoneAt(PlayerPed(), "skel_head", ok[1]);
    pts[2] = BoneAt(g_hc.partner, "skel_pelvis", ok[2]);
    pts[3] = BoneAt(g_hc.partner, "skel_head", ok[3]);
    if (!ok[0]) {
        float h = 0;
        spread = 1.0f;
        return PosOf(PlayerPed(), out, h);
    }
    static const float kWeight[4] = {2.0f, 1.0f, 2.0f, 1.0f};
    float w = 0.0f;
    out = {};
    for (int i = 0; i < 4; ++i) {
        if (!ok[i] || std::fabs(pts[i].x - pts[0].x) > 3.0f || std::fabs(pts[i].y - pts[0].y) > 3.0f) { ok[i] = false; continue; }
        out.x += kWeight[i] * pts[i].x, out.y += kWeight[i] * pts[i].y, out.z += kWeight[i] * pts[i].z;
        w += kWeight[i];
    }
    out.x /= w, out.y /= w, out.z /= w;
    spread = 0.0f;
    for (int i = 0; i < 4; ++i)
        for (int j = i + 1; j < 4; ++j)
            if (ok[i] && ok[j]) {
                float dx = pts[i].x - pts[j].x, dy = pts[i].y - pts[j].y, dz = pts[i].z - pts[j].z;
                spread = std::max(spread, std::sqrt(dx * dx + dy * dy + dz * dz));
            }
    return true;
}

// Where a mode puts the camera: around the target, `yaw` degrees from behind the player (the scene lies across the
// player's view), `pitch` above, `dist` away.
void CamFrame(float yaw, float pitch, float dist, Vec3f& pos) {
    const float d2r = 0.0174532925f;
    float h = (g_camS.heading + yaw) * d2r;
    float bx = std::sin(h), by = -std::cos(h);  // behind (forward is (-sin h, cos h))
    float cp = std::cos(pitch * d2r), sp = std::sin(pitch * d2r);
    pos = {g_camS.aim.x + dist * cp * bx, g_camS.aim.y + dist * cp * by, g_camS.aim.z + dist * sp};
}

float ControlNormal(const char* name) {
    std::uint64_t r[4] = {};
    if (!Call("GET_CONTROL_NORMAL", {0, static_cast<std::uint32_t>(hcv_engine_hash(name))}, r)) return 0.0f;
    float v = hcv_u2f(r[0]);
    return std::isfinite(v) ? v : 0.0f;
}

int g_camZoomKey = 0;  // Page Up / Down or numpad + / - held: -1 nearer, +1 farther
int g_camPanX = 0, g_camPanY = 0;  // arrows held: -1 / +1
bool g_camDof = true;  // lens blur with a camera view
HC_OPTION("blur", g_camDof)   // saved in hotcoffee_options.ini (core_frame.inl)
int g_camPrevMode = 0;

// The game's own camera round the player: its heading (as CamHeading: from it to the player) and its height angle
// over the player's head (degrees). The free camera turns as it turns: truekeys turns the game's camera below the
// controls, so INPUT_LOOK_LR / _UD read 0 with a mouse (seen 2026-12-10), but the game's camera still moves.
bool GameCamOrbit(float& yaw, float& pitch) {
    std::uint64_t r[4] = {};
    Vec3f at;
    float h = 0;
    if (!Call("GET_GAMEPLAY_CAM_COORD", {}, r) || !PosOf(PlayerPed(), at, h)) return false;
    float dx = at.x - hcv_u2f(r[0]), dy = at.y - hcv_u2f(r[0] >> 32), dz = hcv_u2f(r[1]) - (at.z + 0.5f);
    float flat = std::sqrt(dx * dx + dy * dy);
    if (flat < 0.05f) return false;
    yaw = std::fmod(std::atan2(-dx, dy) * 57.2957795f + 720.0f, 360.0f);
    pitch = std::atan2(dz, flat) * 57.2957795f;
    return std::isfinite(yaw) && std::isfinite(pitch);
}
// The lens settings (see the top): [0..5] the floats, [6] the five flags (bit k: byte 0x18 + k).
// [0] works as the lens's f-number: at the game's 1.4 the pair itself went soft in the close views (2026-12-12 the owner:
// "the characters are very blurred" on some angles; measured on shots 1 m from the pair, 1.4 the softest everywhere,
// even at the focus), at 4 the pair is about as sharp as with no blur while a wide view's background stays soft.
float g_camLens[7] = {4.0f, 0.02f, 256.0f, 35.0f, 35.0f, 50.0f, 31.0f};
const float kCamLensOff[7] = {1.4f, 0.5f, 256.0f, 35.0f, 35.0f, 50.0f, 0.0f};  // the game's defaults: no blur

void CamResetFree() {
    g_camS.yaw = g_camS.curYaw, g_camS.pitch = g_camS.curPitch, g_camS.dist = g_camS.curDist;
    g_camS.panR = g_camS.panU = 0.0f;
    g_camS.fpYaw = g_camS.fpPitch = 0.0f, g_camS.fpFov = kFpFov;   // first person: back to the partner
}

bool GameInFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

void CamLens(std::uint32_t cam) {
#pragma pack(push, 1)
    struct {
        float f[6];
        std::uint8_t flag[8];
    } s{};
#pragma pack(pop)
    const float* lens = g_camDof ? g_camLens : kCamLensOff;
    for (int i = 0; i < 6; ++i) s.f[i] = lens[i];
    int flags = static_cast<int>(lens[6]);
    for (int i = 0; i < 5; ++i) s.flag[i] = (flags >> i) & 1;
    std::uint64_t r[4] = {};
    Call("_SET_CAM_DOF_PARAMS", {cam, reinterpret_cast<std::uint64_t>(&s)}, r);
    g_camS.lensSet = true;
}

void CamLights(const Vec3f& cam) {
    // a warm key light high on the camera's side, a cool rim light behind the pair
    const float d2r = 0.0174532925f;
    float dx = cam.x - g_camS.aim.x, dy = cam.y - g_camS.aim.y;
    float n = std::sqrt(dx * dx + dy * dy);
    if (n < 0.01f) return;
    dx /= n, dy /= n;
    float c = std::cos(45.0f * d2r), s = std::sin(45.0f * d2r);
    Vec3f key{g_camS.aim.x + 1.4f * (dx * c - dy * s), g_camS.aim.y + 1.4f * (dx * s + dy * c), g_camS.aim.z + 1.3f};
    Vec3f rim{g_camS.aim.x - 1.3f * dx, g_camS.aim.y - 1.3f * dy, g_camS.aim.z + 1.0f};
    std::uint64_t r[4] = {};
    Call("DRAW_LIGHT_WITH_RANGE", {Xy(key), hcv_f2u(key.z), 255, 214, 178, hcv_f2u(4.0f), hcv_f2u(1.6f)}, r);
    Call("DRAW_LIGHT_WITH_RANGE", {Xy(rim), hcv_f2u(rim.z), 170, 196, 255, hcv_f2u(3.5f), hcv_f2u(2.2f)}, r);
}

// Every frame: our camera while hot coffee plays and a view is chosen; the game's otherwise.
bool CinShotView(float size, float& yaw, float& pitch, float& dist, float& fov, bool* faces = nullptr);  // core_cinema.inl
void CinCameraFailed();
DWORD CinShotSerial();
float CinShotPush();  // the shot's push over its length (out > 0)
void CinSideCapture(const Vec3f& mid, float heading);
float CinSideYaw();

// Sight lines (cinematic shots): the objects near the pair as boxes (core_places.inl reads them from the game's
// object pool, as Where does), and a segment against them. (On VISE the game's line probe works from a plugin: Ray,
// below, for walls and glass; the boxes still pass over what the pair lies on.)
struct ObjBox {
    Vec3f pos;
    float c = 1.0f, s = 0.0f;           // its heading's cos and sin (local x, y -> world: x c - y s, x s + y c)
    float min[3] = {}, max[3] = {};     // its model's box, its own axes
};
std::vector<ObjBox> NearbyBoxes(const Vec3f& at, float radius);

// True when the segment from -> to passes through a box (grown by `margin`); boxes holding `to` (the furniture the
// pair is on, the pair's own) or too big or small to be props are passed over.
bool SightBlocked(const Vec3f& from, const Vec3f& to, const std::vector<ObjBox>& boxes, float margin = 0.04f) {
    for (const ObjBox& b : boxes) {
        float ext = 0.0f, big = 0.0f;
        for (int k = 0; k < 3; ++k) ext = std::max(ext, b.max[k] - b.min[k]), big = std::max(big, ext);
        if (ext < 0.08f || big > 12.0f) continue;
        auto local = [&b](const Vec3f& p, float out[3]) {
            float dx = p.x - b.pos.x, dy = p.y - b.pos.y;
            out[0] = dx * b.c + dy * b.s, out[1] = -dx * b.s + dy * b.c, out[2] = p.z - b.pos.z;
        };
        float a[3], e[3];
        local(from, a);
        local(to, e);
        bool holdsTo = true;
        for (int k = 0; k < 3; ++k)
            if (e[k] < b.min[k] - 0.35f || e[k] > b.max[k] + 0.35f) holdsTo = false;
        if (holdsTo) continue;
        float t0 = 0.0f, t1 = 1.0f;
        bool hit = true;
        for (int k = 0; k < 3 && hit; ++k) {
            float d = e[k] - a[k], lo = b.min[k] - margin, hi = b.max[k] + margin;
            if (std::fabs(d) < 1e-6f) {
                if (a[k] < lo || a[k] > hi) hit = false;
            } else {
                float u = (lo - a[k]) / d, v = (hi - a[k]) / d;
                if (u > v) std::swap(u, v);
                t0 = std::max(t0, u), t1 = std::min(t1, v);
                if (t0 > t1) hit = false;
            }
        }
        if (hit) return true;
    }
    return false;
}

// A wall, floor or ceiling between the pair and a camera place: the game's line of sight from the player (in a scene,
// at the pair's origin) to it. HAS_ENTITY_CLEAR_LOS_TO_COORD(entity, xyz, 1, 0): its first flag leaves the furniture
// out (SightBlocked's boxes cover that): `camlos` 2026-12-12 in the apartment's bedroom, Jason on the bed: 1 m out
// only the wall beside him blocked (with 0 the headboard and the props behind him too), 4 m out nearly every way, and
// 1.5 m up every way (the ceiling). In the game the shots ended outside the room (the courtyard, from above).
// The interior at a place (0: outside), and the player's.
std::uint32_t InteriorAt(const Vec3f& p) {
    std::uint64_t r[4] = {};
    return Call("GET_INTERIOR_AT_COORDS", {Xy(p), hcv_f2u(p.z)}, r) ? static_cast<std::uint32_t>(r[0]) : 0;
}
std::uint32_t InteriorOfPlayer() {
    const PedKey me = PlayerPed();
    std::uint64_t r[4] = {};
    return me.first && Call("GET_INTERIOR_FROM_ENTITY", {me.first, me.second}, r) ? static_cast<std::uint32_t>(r[0]) : 0;
}
bool g_camInteriorCheck = true;   // `camint 0|1`: a place in another interior than the pair's counts as walled
bool g_camGlassCheck = true;      // `camglass 0|1`: the game's line probe (map and glass) also checks each place

// The game's synchronous line probe (SHAPETEST: START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, then
// GET_SHAPE_TEST_RESULT; what VISE's own SDK raycast and menu call from a plugin): from -> to, `flags` what it hits
// (-1 all), `options` (VISE passes 4), `ignore` one entity. false: the probe did not answer.
struct RayHit {
    bool hit = false;
    float dist = 0.0f;
    Vec3f at;
    Vec3f normal;             // the surface's normal at the hit, when the game gave one (core_wall.inl compares it with its own)
    bool haveNormal = false;
};

bool Ray(const Vec3f& from, const Vec3f& to, std::int32_t flags, std::int32_t options, const PedKey& ignore, RayHit& out) {
    HC_PERF("Ray");   // (1.3.3) `perf`
    std::uint64_t r[4] = {};
    if (!Call("START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",
              {Xy(from), hcv_f2u(from.z), Xy(to), hcv_f2u(to.z), static_cast<std::uint32_t>(flags), ignore.first, ignore.second,
               static_cast<std::uint32_t>(options)}, r))
        return false;
    const std::uint32_t shape = static_cast<std::uint32_t>(r[0]);
    if (!shape) return false;
    alignas(16) std::int32_t hit[4] = {};
    alignas(16) float coords[4] = {}, normal[4] = {};
    alignas(16) std::uint64_t entity[2] = {};
    std::uint64_t st[4] = {};
    if (!Call("GET_SHAPE_TEST_RESULT", {shape, reinterpret_cast<std::uint64_t>(hit), reinterpret_cast<std::uint64_t>(coords),
                                        reinterpret_cast<std::uint64_t>(normal), reinterpret_cast<std::uint64_t>(entity), 0}, st) ||
        static_cast<std::int32_t>(st[0]) != 2)
        return false;
    out.hit = hit[0] != 0;
    out.at = {coords[0], coords[1], coords[2]};
    out.normal = {normal[0], normal[1], normal[2]};
    {
        const float nl = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
        out.haveNormal = out.hit && std::isfinite(nl) && nl > 0.5f && nl < 1.5f;   // a unit vector, else it was not written
    }
    const float dx = coords[0] - from.x, dy = coords[1] - from.y, dz = coords[2] - from.z;
    out.dist = out.hit ? std::sqrt(dx * dx + dy * dy + dz * dz) : 0.0f;
    return true;
}

bool WallBetween(const Vec3f& pos) {
    HC_PERF("WallBetween");   // (1.3.3) `perf`
    const PedKey me = PlayerPed();
    std::uint64_t r[4] = {};
    // a place outside the pair's interior is behind a wall or a window (the line of sight sees through glass:
    // 2026-12-12 a shot from outside the pool lobby's window)
    if (g_camInteriorCheck) {
        std::uint32_t in = InteriorOfPlayer();
        if (in && InteriorAt(pos) != in) return true;
    }
    if (!me.first || !Call("HAS_ENTITY_CLEAR_LOS_TO_COORD", {me.first, me.second, Xy(pos), hcv_f2u(pos.z), 1, 0}, r)) return false;
    if (!(r[0] & 0xFF)) return true;
    // that line of sight sees through glass (2026-12-12/13: Bent over on the pool lobby's couch was shot from outside
    // its window; its first flag is not a trace mask). The shape test's flags are: 1 the map, 64 glass (on the balcony
    // 2026-12-13, 64 alone hit the pane the line of sight missed; 16 objects would add the furniture round the pair).
    if (g_camGlassCheck) {
        Vec3f at;
        float h = 0.0f;
        RayHit hit;
        if (PosOf(me, at, h) && Ray({at.x, at.y, at.z + 0.5f}, pos, 1 | 64, 4, me, hit) && hit.hit) return true;
    }
    return false;
}

// A cinematic shot's turn away from props and walls, and its distance (a share of the shot's), chosen when the shot
// starts and kept while it lasts.
struct CamClear {
    DWORD serial = 0;
    float turn = 0.0f, scale = 1.0f;
};
CamClear g_camClear;

// Director (a Camera choice): cuts between shots the way the game's cutscenes do (camgrab 2026-12-11, a dialogue
// scene: a new angle every 2 to 6 s, each held nearly still with a slow drift; over-the-shoulder shots, close-ups,
// now and then a wider one; faces off the middle). Built round the line through the two heads and kept on one side
// of it (the side the player's camera was on: the cuts never flip the pair), close in with wide lenses so it stays in
// a room, each shot checked against the props in the way (then from the other side, else the next shot).
struct CamDirector {
    int step = -1;          // in kDirSeq
    DWORD at = 0;           // when the shot began
    float secs = 5.0f;      // how long it holds
    float side = 0.0f;      // +1 / -1: the side of the heads' line the camera keeps to (0: not chosen yet)
    float flip = 1.0f;      // this shot from the other side (a prop in the way)
};
CamDirector g_camDir;
enum { kDirTwo, kDirOverA, kDirOverB, kDirSide, kDirWide };
const int kDirSeq[] = {kDirTwo, kDirOverA, kDirSide, kDirOverB, kDirTwo, kDirWide};
const float kDirSecs[] = {5.0f, 4.0f, 5.0f, 4.0f, 4.5f, 6.0f};
bool CuddleOn();   // core_cuddle.inl
const char* const kDirNames[] = {"two-shot", "over his / her shoulder", "over the other shoulder", "side", "wide"};  // by kind

// The shot `kind` from side `n` (horizontal, across the heads' line): the camera's place and where it looks, at the
// start of the shot (push: 0) and at its end (1: moved 6 % toward the look).
void CamDirectorPlace(int kind, const Vec3f& a, const Vec3f& b, const Vec3f& mid, float nx, float ny, float size, float push,
                      Vec3f& pos, Vec3f& look, float& fov) {
    float ux = ny, uy = -nx;   // along the pair's line (n is across it)
    Vec3f f{(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
    switch (kind) {
    case kDirTwo:     // both faces, from across the line, a little up; the faces a third off the middle
        pos = {f.x + nx * 1.0f, f.y + ny * 1.0f, f.z + 0.18f};
        look = {f.x + ux * 0.08f, f.y + uy * 0.08f, f.z};
        fov = 58.0f;
        break;
    // over a shoulder: back and out from the near head, aimed three quarters of the way to the far face, so the near
    // shoulder edges the frame (2026-12-11 in the game: 0.55 m behind, aimed at the far head, the near body filled
    // half the frame and cut the far head off)
    case kDirOverA:   // behind the player's head (a), past it onto the partner's face (b)
        pos = {a.x - ux * 0.75f + nx * 0.40f, a.y - uy * 0.75f + ny * 0.40f, a.z + 0.20f};
        look = {a.x + (b.x - a.x) * 0.75f, a.y + (b.y - a.y) * 0.75f, a.z + (b.z - a.z) * 0.75f};
        fov = 56.0f;
        break;
    case kDirOverB:   // behind the partner's head onto the player's face
        pos = {b.x + ux * 0.75f + nx * 0.40f, b.y + uy * 0.75f + ny * 0.40f, b.z + 0.20f};
        look = {b.x + (a.x - b.x) * 0.75f, b.y + (a.y - b.y) * 0.75f, b.z + (a.z - b.z) * 0.75f};
        fov = 56.0f;
        break;
    case kDirSide: {  // the bodies from the side, medium, a little up
        float d = 0.6f + 0.6f * size;
        pos = {mid.x + nx * d, mid.y + ny * d, mid.z + 0.30f};
        look = mid;
        fov = 62.0f;
        break;
    }
    default: {        // wide: from a three-quarter angle, higher
        float d = 0.9f + 0.8f * size, c = 0.82f, s = 0.57f;   // 35 degrees off the across line
        float wx = nx * c + ux * s, wy = ny * c + uy * s;
        pos = {mid.x + wx * d, mid.y + wy * d, mid.z + 0.75f};
        look = mid;
        fov = 78.0f;
        break;
    }
    }
    // a cuddle: the pair lie against each other; from the side the nearer body hides the other (the release check's
    // pictures, 2026-12-15: his back, whichever side was open, and from half a metre higher still). So every cuddle
    // shot is from above the pair, a little to the open side, looking down between the faces and the hips: both are
    // seen whichever way they lie. (two-shot: nearer the faces; side: over the middle; wide: higher)
    if (CuddleOn() && !HcActive()) {
        const float out = kind == kDirTwo ? 0.30f : kind == kDirSide ? 0.45f : 0.55f, high = kind == kDirTwo ? 1.05f : kind == kDirSide ? 1.20f : 1.45f;
        const Vec3f over = kind == kDirTwo ? Vec3f{f.x * 0.7f + mid.x * 0.3f, f.y * 0.7f + mid.y * 0.3f, f.z * 0.7f + mid.z * 0.3f}
                                           : Vec3f{(f.x + mid.x) / 2, (f.y + mid.y) / 2, (f.z + mid.z) / 2};
        pos = {over.x + nx * out, over.y + ny * out, over.z + high};
        look = over;
        fov = kind == kDirTwo ? 58.0f : 66.0f;
    }
    // the slow push in
    pos = {pos.x + (look.x - pos.x) * 0.06f * push, pos.y + (look.y - pos.y) * 0.06f * push, pos.z + (look.z - pos.z) * 0.06f * push};
}

// The pair's line for framing: through the two heads when they are apart (face to face, lotus, standing); when they
// are stacked (missionary, cowgirl, lying: 2026-12-11 in the game the heads' line was a few cm and the over-the-
// shoulder and climax shots ended inside a back or the legs), the bodies' axis from the pelvises toward the faces.
// -> (ux, uy) along it, (nx, ny) across it; apart: the heads are 0.3 m or more apart.
void CamPairAxis(float& ux, float& uy, float& nx, float& ny, bool& apart) {
    const Vec3f &a = g_camS.headA, &b = g_camS.headB, &mid = g_camS.aim, &f = g_camS.faces;
    ux = b.x - a.x, uy = b.y - a.y;
    float ul = std::sqrt(ux * ux + uy * uy);
    apart = ul >= 0.3f;
    if (!apart) {
        ux = f.x - mid.x, uy = f.y - mid.y, ul = std::sqrt(ux * ux + uy * uy);
        if (ul < 0.05f) {   // upright and close: the scene's own heading
            float h = g_camS.heading * 0.0174532925f;
            ux = -std::sin(h), uy = std::cos(h), ul = 1.0f;
        }
    }
    ux /= ul, uy /= ul;
    nx = -uy, ny = ux;
}

bool HcSceneNoShoulders() {
    return g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) && g_hcScenes[g_hc.scene].noShoulders;
}

bool CamDirectorShot(DWORD now, float size, Vec3f& pos, Vec3f& look, float& fov) {
    if (!g_camS.haveHeads) return false;
    const Vec3f &a = g_camS.headA, &b = g_camS.headB, &mid = g_camS.aim;
    float ux, uy, nx, ny;
    bool apart;
    CamPairAxis(ux, uy, nx, ny, apart);
    if (g_camDir.side == 0.0f) {
        // the open side of the pair: the side whose two-shot, side and wide places have the clearer lines (a bed or
        // a bench against a wall: 2026-12-12 the shots kept to the side the game's camera was on, inside a building);
        // a tie: the side the camera was on when the scene began (the game's, behind the player: (sin h, -cos h); with
        // Cinematic, the side its shots kept to)
        std::vector<ObjBox> boxes = NearbyBoxes(mid, 3.5f);
        int clear[2] = {0, 0};
        for (int i = 0; i < 2; ++i) {
            float sg = i == 0 ? 1.0f : -1.0f, f2 = 60.0f;
            for (int kind : {kDirTwo, kDirSide, kDirWide}) {
                Vec3f p0, l0;
                CamDirectorPlace(kind, a, b, mid, nx * sg, ny * sg, size, 0.0f, p0, l0, f2);
                if (!SightBlocked(p0, l0, boxes) && !WallBetween(p0)) ++clear[i];
            }
        }
        if (clear[0] != clear[1]) {
            g_camDir.side = clear[0] > clear[1] ? 1.0f : -1.0f;
            Log("camera: director keeps to the open side (%d of 3 shots clear there, %d on the other)", std::max(clear[0], clear[1]),
                std::min(clear[0], clear[1]));
        } else {
            float h = (g_camS.heading + CinSideYaw()) * 0.0174532925f;
            g_camDir.side = (std::sin(h) * nx - std::cos(h) * ny) >= 0.0f ? 1.0f : -1.0f;
        }
    }
    if (g_camDir.step < 0 || now - g_camDir.at > static_cast<DWORD>(g_camDir.secs * 1000.0f)) {
        // the next shot that has a clear line (from our side, else the other), at most a round of them
        std::vector<ObjBox> boxes = NearbyBoxes(mid, 3.5f);
        int n = static_cast<int>(std::size(kDirSeq));
        int fallback = -1;   // none clear (a small room: the walls): the round's first allowed shot, pulled in per frame
        bool clear = false;
        for (int tries = 0; tries < n; ++tries) {
            g_camDir.step = (g_camDir.step + 1) % n;
            int kind = kDirSeq[g_camDir.step];
            if ((!apart || HcSceneNoShoulders()) && (kind == kDirOverA || kind == kDirOverB))
                continue;   // stacked heads, or faces not toward each other: no shoulder to look over
            if (fallback < 0) fallback = g_camDir.step;
            for (float fl : {1.0f, -1.0f}) {
                // a cuddle is never shot from the other side: there the nearer back hides the other person (the
                // release check's picture, 2026-12-14: a wide shot from behind him, the bed's wall on the good side)
                if (fl < 0.0f && CuddleOn() && !HcActive()) break;
                float sx = nx * g_camDir.side * fl, sy = ny * g_camDir.side * fl, f2 = 60.0f;
                Vec3f p0, l0;
                CamDirectorPlace(kind, a, b, mid, sx, sy, size, 0.0f, p0, l0, f2);
                if (!SightBlocked(p0, l0, boxes) && !WallBetween(p0)) {
                    g_camDir.flip = fl;
                    clear = true;
                    break;
                }
            }
            if (clear) break;
        }
        if (!clear && fallback >= 0) g_camDir.step = fallback, g_camDir.flip = 1.0f;
        g_camDir.at = now;
        g_camDir.secs = kDirSecs[g_camDir.step];
        Log("camera: director: %s%s", kDirNames[kDirSeq[g_camDir.step]],
            !clear ? " (no clear line: it comes in toward the pair)" : g_camDir.flip < 0.0f ? " (from the other side: a prop or a wall)" : "");
    }
    float push = std::clamp((now - g_camDir.at) / (1000.0f * g_camDir.secs), 0.0f, 1.0f);
    CamDirectorPlace(kDirSeq[g_camDir.step], a, b, mid, nx * g_camDir.side * g_camDir.flip, ny * g_camDir.side * g_camDir.flip,
                     size, push, pos, look, fov);
    return true;
}


// The scene's own Director shots (hotcoffee.ini shot = ...), in turn. Each shot, when it starts, looks for a clear
// line to what it frames: its angle, else turned up to 80 degrees either way, each at its distance, else closer (a
// wall or a prop: the headboard, a sofa's back, a bench against a building: 2026-12-12 the shots went inside it).
struct SceneShotState {
    int scene = -1, idx = -1;
    DWORD at = 0;
    float turn = 0.0f, scale = 1.0f;
    int cuts = 0, nextSig = 0, nextPlain = 0;   // the shot arc's place: cuts so far, the next signature / plain shot
    float hold = 5.0f;                          // this shot's hold (its seconds, shortened as the pleasure rises)
    int mirror = -1;   // -1 not chosen yet; 1: every angle mirrored across the pair (near and far sides swapped)
};
SceneShotState g_sceneShot;
// (1.3.3) core_contact.inl: the contact followed (CamTick), a contact cut or the held one (the Director's case), the hold
void ContactFollow(float k);
bool ContactDirectorView(DWORD now, Vec3f& pos, Vec3f& look, float& fov);
bool ContactHeld();
bool g_camSigOnly = false;   // camsig 1: the signature shots only, 5 s each (tests)

const std::vector<SceneShot>* SceneShots() {
    if (!HcActive() || g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size())) return nullptr;
    const auto& v = g_hcScenes[g_hc.scene].shots;
    return v.empty() ? nullptr : &v;
}

// (1.3.3, "Director shots that show the contact") Where the pair meet when his chain is not there to tell (dressed, or a
// body without one: core_contact.inl), from the two bodies' parts (0 the pelvis, 1 the head, 2 the left hand; ok: the
// game gave it): the nearest pair of a pelvis and the other's pelvis or head (sex: the pelvises; an oral scene: a pelvis
// and a head; never the two heads, a kiss), or in a hand scene (aim = hand) a pelvis and the other's left hand: `p` the
// player's part, `q` the partner's. false: no such pair (a part not given)
bool HcContactPick(const Vec3f a[3], const bool okA[3], const Vec3f b[3], const bool okB[3], bool hand, Vec3f& p, Vec3f& q) {
    struct Pair { int i, j; };
    static const Pair kBody[] = {{0, 0}, {0, 1}, {1, 0}}, kHand[] = {{0, 2}, {2, 0}};
    float best = 1e9f;
    bool found = false;
    for (const Pair& pr : hand ? std::vector<Pair>(std::begin(kHand), std::end(kHand)) : std::vector<Pair>(std::begin(kBody), std::end(kBody))) {
        if (!okA[pr.i] || !okB[pr.j]) continue;
        const Vec3f& x = a[pr.i];
        const Vec3f& y = b[pr.j];
        const float d = (x.x - y.x) * (x.x - y.x) + (x.y - y.y) * (x.y - y.y) + (x.z - y.z) * (x.z - y.z);
        if (d < best) best = d, found = true, p = x, q = y;
    }
    return found;
}

// The shot's centre (what it looks at) by its look.
Vec3f SceneShotCentre(const SceneShot& sh) {
    switch (sh.look) {
    case 1: return g_camS.haveFaces ? g_camS.faces : g_camS.aim;
    case 2: return g_camS.haveHeads ? g_camS.headB : g_camS.aim;
    case 3: return g_camS.haveHeads ? g_camS.headA : g_camS.aim;
    case 4: return g_camS.haveContact ? g_camS.contact : g_camS.aim;
    default: return g_camS.aim;
    }
}

// The camera's place for a shot at progress u (0..1 of its hold), turned and scaled as found clear.
Vec3f SceneShotPlace(const SceneShot& sh, const Vec3f& c, float turn, float scale, float u) {
    float angle = sh.angle + turn, pitch = sh.pitch, dist = sh.dist * scale;
    switch (sh.move) {
    case 0: dist *= 1.0f - 0.12f * u; break;
    case 1: dist *= 1.0f + 0.12f * u; break;
    case 2: angle += 14.0f * u; break;
    case 3: angle -= 14.0f * u; break;
    case 4: pitch += 10.0f * u; break;
    default: break;
    }
    // the scene's frame: angle 0 at the heads' end (the scene's left), 90 the near side; CamFrame's yaw 0 is behind
    // the heading, the near side, so yaw = angle - 90
    const float d2r = 0.0174532925f;
    float h = (g_camS.heading + angle - 90.0f) * d2r;
    float cp = std::cos(pitch * d2r), sp = std::sin(pitch * d2r);
    return {c.x + dist * cp * std::sin(h), c.y - dist * cp * std::cos(h), c.z + dist * sp};
}

// A shot as played: its angle mirrored across the pair's long line (near and far sides swapped) when the scene's
// shots keep to the other side.
SceneShot SceneShotAs(const SceneShot& sh, bool mirror) {
    SceneShot m = sh;
    if (mirror) m.angle = std::fmod(360.0f - sh.angle, 360.0f);
    if (mirror && (sh.move == 2 || sh.move == 3)) m.move = sh.move == 2 ? 3 : 2;   // the orbit turns the mirrored way
    return m;
}

bool SceneShotView(DWORD now, Vec3f& pos, Vec3f& look, float& fov) {
    const std::vector<SceneShot>* shots = SceneShots();
    if (!shots) return false;
    SceneShotState& s = g_sceneShot;
    const int n = static_cast<int>(shots->size());
    if (s.scene != g_hc.scene) s = SceneShotState{}, s.scene = g_hc.scene;
    if (s.mirror < 0 && g_hcScenes[g_hc.scene].noMirror) s.mirror = 0;   // a position facing one way (spooning)
    if (s.mirror < 0) {
        // the side of the pair the shots keep to: the one where more of them have a clear line as written (a sofa's
        // back, a bed against a wall: 2026-12-12 on a sofa the near side was behind its back, every shot into it)
        int clear[2] = {0, 0};
        for (int m = 0; m < 2; ++m)
            for (const SceneShot& raw : *shots) {
                SceneShot sh = SceneShotAs(raw, m == 1);
                Vec3f c = SceneShotCentre(sh), p = SceneShotPlace(sh, c, 0.0f, 1.0f, 0.0f);
                std::vector<ObjBox> boxes = NearbyBoxes(c, sh.dist + 1.5f);
                if (!SightBlocked(p, c, boxes) && !WallBetween(p)) ++clear[m];
            }
        s.mirror = clear[1] > clear[0] ? 1 : 0;
        Log("camera: scene shots %s (%d of %d clear as written, %d mirrored)", s.mirror ? "mirrored: the far side is the open one"
            : "as written", clear[0], n, clear[1]);
    }
    if (s.idx < 0 || now - s.at > static_cast<DWORD>(s.hold * 1000.0f)) {
        // the shot arc (the owner, 2026-12-12: better shots by position): the scene opens on a signature shot; early
        // the cuts hold long and a little wide, a signature shot every third cut; as the pleasure rises they shorten
        // and come in; from 75 % signature shots and close ones only, in turn
        const float p = g_hc.state == 1 ? 100.0f : g_hc.pleasure;
        std::vector<int> sigs, plain, close;
        for (int i = 0; i < n; ++i) {
            const SceneShot& c = (*shots)[i];
            if (c.look == 4) continue;   // (1.3.3) a contact line is the contact shots' side (core_contact.inl), not a cut here
            (c.sig ? sigs : plain).push_back(i);
            if (!c.sig && (c.dist <= 1.35f || c.look != 0)) close.push_back(i);
        }
        const bool late = p >= 75.0f;
        bool useSig = !sigs.empty() && (g_camSigOnly || s.cuts == 0 || (late ? s.cuts % 2 == 0 : s.cuts % 3 == 0));
        if (useSig || plain.empty()) {
            s.idx = sigs.empty() ? (s.idx + 1) % n : sigs[s.nextSig++ % sigs.size()];
        } else {
            const std::vector<int>& from = late && !close.empty() ? close : plain;
            s.idx = from[s.nextPlain++ % from.size()];
        }
        ++s.cuts;
        s.at = now;
        s.turn = 0.0f, s.scale = 1.0f;
        const float arc = std::clamp((p - 20.0f) / 65.0f, 0.0f, 1.0f);   // 0 at 20 % pleasure and under, 1 at 85 %
        s.hold = g_camSigOnly ? 5.0f : (*shots)[s.idx].secs * (1.25f - 0.65f * arc);
        const float arcDist = 1.12f - 0.24f * arc;                        // a little wide early, in late
        SceneShot sh = SceneShotAs((*shots)[s.idx], s.mirror == 1);
        sh.dist *= arcDist;
        Vec3f c = SceneShotCentre(sh);
        std::vector<ObjBox> boxes = NearbyBoxes(c, sh.dist + 1.5f);
        static const float kTurns[] = {0.0f, 25.0f, -25.0f, 50.0f, -50.0f, 80.0f, -80.0f};
        static const float kScales[] = {1.0f, 0.8f, 0.6f};
        bool found = false;
        for (float t : kTurns) {
            for (float sc : kScales) {
                Vec3f p0 = SceneShotPlace(sh, c, t, sc, 0.0f), p1 = SceneShotPlace(sh, c, t, sc, 1.0f);   // both ends of the move
                if (SightBlocked(p0, c, boxes) || SightBlocked(p1, c, boxes) || WallBetween(p0) || WallBetween(p1)) continue;
                s.turn = t, s.scale = sc * arcDist, found = true;
                break;
            }
            if (found) break;
        }
        if (!found) s.scale = arcDist;
        static const char* const kLooks[] = {"the bodies", "the faces", "her", "him", "the contact"};
        Log("camera: scene shot %d/%d%s at %.0f %%: %.0f degrees, %.1f m, %s, %.1f s%s", s.idx + 1, n, sh.sig ? " (signature)" : "", p,
            sh.angle, sh.dist, kLooks[std::clamp(sh.look, 0, 4)], s.hold,
            !found ? " (no clear line: it comes in per frame)" : s.turn != 0.0f || std::fabs(s.scale - arcDist) > 0.01f ? " (turned / closer: a wall or a prop)" : "");
    }
    const SceneShot sh = SceneShotAs((*shots)[s.idx], s.mirror == 1);
    float u = std::clamp((now - s.at) / (1000.0f * sh.secs), 0.0f, 1.0f);
    u = u * u * (3.0f - 2.0f * u);   // the move eases in and out
    Vec3f c = SceneShotCentre(sh);
    pos = SceneShotPlace(sh, c, s.turn, s.scale, u);
    look = c;
    fov = sh.fov;
    return true;
}

bool CuddleOn();   // core_cuddle.inl

// The view's turn since the last frame from the mouse or a pad (degrees): the game's camera's turn round the player
// (the mouse under truekeys, a pad's stick), plus the look controls where they read (a pad without truekeys).
void CamTurnInput(float dt, float& dYaw, float& dPitch) {
    dYaw = dPitch = 0.0f;
    float gy, gp;
    if (GameCamOrbit(gy, gp)) {
        if (g_camS.haveGame) {
            dYaw = std::fmod(gy - g_camS.gameYaw + 540.0f, 360.0f) - 180.0f;
            dPitch = gp - g_camS.gamePitch;
            if (std::fabs(dYaw) > 45.0f || std::fabs(dPitch) > 45.0f) dYaw = dPitch = 0.0f;  // a jump, not a turn
        }
        g_camS.gameYaw = gy, g_camS.gamePitch = gp, g_camS.haveGame = true;
    }
    dYaw += 300.0f * ControlNormal("INPUT_LOOK_LR") * dt;
    dPitch += 200.0f * ControlNormal("INPUT_LOOK_UD") * dt;
}

float CamWheel() {
    float wheel = ControlNormal("INPUT_CURSOR_SCROLL_DOWN") - ControlNormal("INPUT_CURSOR_SCROLL_UP");
    if (wheel == 0.0f) wheel = ControlNormal("INPUT_WEAPON_WHEEL_NEXT") - ControlNormal("INPUT_WEAPON_WHEEL_PREV");
    return wheel;
}

// First person (a Camera choice; the owner 2026-12-12: vodka's F7 first-person view has no say while our camera shows
// a scene): from the player's eyes (8 cm out of the head toward the partner, 4 cm up, followed with a 0.1 s lag so a
// stroke does not shake it) toward the partner between face and chest; the mouse turns it as it turns the free view
// (within a head's reach), the wheel or Page Up / Down its lens (45-95 degrees), Home puts it back.
bool CamEyes(float dt, Vec3f& eye, Vec3f& look, float& fov) {
    const float d2r = 0.0174532925f;
    bool okH = false, okF = false, okP = false;
    Vec3f head = BoneAt(PlayerPed(), "skel_head", okH);
    if (!okH) return false;
    Vec3f face = BoneAt(g_hc.partner, "skel_head", okF), pelvis = BoneAt(g_hc.partner, "skel_pelvis", okP);
    Vec3f tgt = okF && okP ? Vec3f{face.x + (pelvis.x - face.x) * 0.35f, face.y + (pelvis.y - face.y) * 0.35f, face.z + (pelvis.z - face.z) * 0.35f}
                : okF ? face : g_camS.aim;
    float dx = tgt.x - head.x, dy = tgt.y - head.y, dz = tgt.z - head.z;
    float d = std::max(0.05f, std::sqrt(dx * dx + dy * dy + dz * dz));
    float baseYaw = std::atan2(dy, dx), basePitch = std::asin(std::clamp(dz / d, -1.0f, 1.0f));
    float dYaw, dPitch;
    CamTurnInput(dt, dYaw, dPitch);
    if (!GameInFront()) dYaw = dPitch = 0.0f;   // nobody at the mouse: the game's camera drifting is not a turn
    // the game's camera drifts on its own while the pair moves: below 6 degrees a second it is not a turn; with no turn
    // for 2 s the look goes back to the partner (2.5 s time), as a head does
    const float still = 6.0f * std::max(dt, 0.001f);
    if (std::fabs(dYaw) < still) dYaw = 0.0f;
    if (std::fabs(dPitch) < still) dPitch = 0.0f;
    static DWORD turnedAt = 0;
    if (dYaw != 0.0f || dPitch != 0.0f) turnedAt = GetTickCount();
    else if (GetTickCount() - turnedAt > 2000) {
        float back = std::exp(-dt / 2.5f);
        g_camS.fpYaw *= back, g_camS.fpPitch *= back;
    }
    g_camS.fpYaw = std::clamp(g_camS.fpYaw + dYaw, -110.0f, 110.0f);
    g_camS.fpPitch = std::clamp(g_camS.fpPitch - dPitch, -70.0f, 70.0f);
    g_camS.fpFov = std::clamp(g_camS.fpFov * (1.0f + 0.06f * CamWheel()) + 25.0f * g_camZoomKey * dt, 45.0f, 95.0f);
    float y = baseYaw + g_camS.fpYaw * d2r, p = std::clamp(basePitch + g_camS.fpPitch * d2r, -1.4f, 1.4f);
    Vec3f dir{std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p)};
    Vec3f want{head.x + dx / d * 0.08f, head.y + dy / d * 0.08f, head.z + dz / d * 0.08f + 0.04f};
    if (!g_camS.haveEye) g_camS.fpEye = want, g_camS.haveEye = true;
    float k = 1.0f - std::exp(-dt / 0.10f);
    g_camS.fpEye.x += (want.x - g_camS.fpEye.x) * k;
    g_camS.fpEye.y += (want.y - g_camS.fpEye.y) * k;
    g_camS.fpEye.z += (want.z - g_camS.fpEye.z) * k;
    eye = g_camS.fpEye;
    look = {eye.x + dir.x * 1.5f, eye.y + dir.y * 1.5f, eye.z + dir.z * 1.5f};
    fov = g_camS.fpFov;
    static DWORD logged = 0;
    if (GetTickCount() - logged > 10000) {   // now and then (a record of what the view did)
        logged = GetTickCount();
        Log("camera: first person: to the partner %.0f / %.0f degrees (%.2f m), turned %.0f / %.0f, lens %.0f%s", baseYaw / d2r,
            basePitch / d2r, d, g_camS.fpYaw, g_camS.fpPitch, g_camS.fpFov, okF && okP ? "" : okF ? " (her head only)" : " (no partner bones)");
    }
    return true;
}

// ---------------------------------------------------------------- a look at one ped (`bodydetails look`)
// Tests and the release check: the mod's camera on a ped's chest or pelvis from the front, outside scenes and cuddles,
// so a body detail can be seen in a picture (the game's camera stands behind the player and cuts at the waist). It
// follows the ped; `bodydetails look off` gives the game's camera back.
struct CamLookAt {
    bool on = false;
    PedKey ped{0, 0};
    bool pelvis = true;
    float dist = 0.8f;
    float side = 0.0f;   // degrees round the person from straight in front (90: from their left or right, a profile)
};
CamLookAt g_camLook;

void CamLookTick() {
    Vec3f at;
    float h = 0.0f;
    bool ok = false;
    const Vec3f part = BoneAt(g_camLook.ped, g_camLook.pelvis ? "skel_pelvis" : "skel_spine6", ok);
    if (!ok || !PosOf(g_camLook.ped, at, h)) return;
    const float r = (h + g_camLook.side) * 0.0174532925f;
    const Vec3f pos{part.x - std::sin(r) * g_camLook.dist, part.y + std::cos(r) * g_camLook.dist, part.z + 0.05f};
    if (g_camS.cam < 0 && !CamMake(pos, 50.0f)) {
        g_camLook.on = false;
        Status("Look: the camera could not be made");
        return;
    }
    std::uint64_t rr[4] = {};
    const std::uint32_t cam = static_cast<std::uint32_t>(g_camS.cam);
    CamGate gate;
    Call("SET_CAM_COORD", {cam, Xy(pos), hcv_f2u(pos.z), 0}, rr);
    Call("POINT_CAM_AT_COORD", {cam, Xy(part), hcv_f2u(part.z)}, rr);
    Call("SET_CAM_FOV", {cam, hcv_f2u(50.0f)}, rr);
    if (!g_camS.shown) CamShow(true, 0);
    if (g_camLight) CamLights(pos);
}

bool CarCamOn();     // core_cars.inl: `carscene cam 1|2|3` (Order 25, a test), and a scene in a car's cabin views
void CarCamTick();
void CarCamCycle();

// ---------------------------------------------------------------- views kept out of the pair's bodies
// Close, Wide and Orbit sit at a set angle from the player's heading, near eye level and close in (for a room). With
// the pair lying on the floor where they stood, that put the camera inside the bodies (the battery's look-over and
// the game 2026-12-13, Cowgirl1 on the balcony: Close, Wide and Orbit all showed skin). The bodies here are capsules
// round the main bones of both; a view's place must be kBodyGap clear of them, and the near half of its line to the
// pair clear too. Else the view turns, rises and steps back, the least change that clears it and has no wall in the
// way. Chosen when the view starts and again when the bodies move into it (checked twice a second, two checks running:
// a stroke passes). If every place clear of the bodies has a wall in the way, the cheapest of them is kept (a wall in
// view, not skin) and the wall pull-in stops short of the bodies. `camfit 0|1` (tests): off / on.
struct BodySeg {
    Vec3f a, b;
    float r;
};
struct BodyFit {
    int mode = -1, scene = -1, blocked = 0;
    DWORD serial = 0, checked = 0;
    float turn = 0.0f, rise = 0.0f, scale = 1.0f;
    std::vector<BodySeg> segs;   // the bodies at the last check (CamTick's wall pull-in keeps out of them too)
    bool walledPick = false;     // every place out of the bodies had a wall in the way: the one kept has one too
};
BodyFit g_bodyFit;
bool g_camFit = true;
constexpr float kBodyGap = 0.30f;

// Both bodies' capsules (a bone the game does not give is left out)
std::vector<BodySeg> PairBodies() {
    HC_PERF("PairBodies");   // (1.3.3) `perf`
    static const char* const kBones[] = {"skel_pelvis",     "skel_spine3",    "skel_spine6", "skel_head",       "skel_l_thigh",
                                         "skel_l_calf",     "skel_l_foot",    "skel_r_thigh", "skel_r_calf",    "skel_r_foot",
                                         "skel_l_upperarm", "skel_l_forearm", "skel_l_hand", "skel_r_upperarm", "skel_r_forearm",
                                         "skel_r_hand"};
    struct Join {
        int a, b;
        float r;
    };
    static const Join kJoins[] = {{0, 1, 0.17f},  {1, 2, 0.17f},   {2, 3, 0.10f},   {3, 3, 0.13f},   {0, 4, 0.13f},  {4, 5, 0.09f},
                                  {5, 6, 0.06f},  {0, 7, 0.13f},   {7, 8, 0.09f},   {8, 9, 0.06f},   {2, 10, 0.08f}, {10, 11, 0.06f},
                                  {11, 12, 0.05f}, {2, 13, 0.08f}, {13, 14, 0.06f}, {14, 15, 0.05f}};
    constexpr int kN = static_cast<int>(std::size(kBones));
    std::vector<BodySeg> out;
    for (const PedKey& p : {PlayerPed(), g_hc.partner}) {
        if (!p.first) continue;
        Vec3f v[kN];
        bool ok[kN] = {};
        for (int i = 0; i < kN; ++i) v[i] = BoneAt(p, kBones[i], ok[i]);
        for (const Join& j : kJoins)
            if (ok[j.a] && ok[j.b]) out.push_back({v[j.a], v[j.b], j.r});
    }
    return out;
}

// How far `p` is outside the bodies (negative: inside one)
float BodyGap(const Vec3f& p, const std::vector<BodySeg>& segs) {
    float gap = 99.0f;
    for (const BodySeg& s : segs) {
        const float abx = s.b.x - s.a.x, aby = s.b.y - s.a.y, abz = s.b.z - s.a.z;
        const float apx = p.x - s.a.x, apy = p.y - s.a.y, apz = p.z - s.a.z;
        const float l2 = abx * abx + aby * aby + abz * abz;
        const float t = l2 > 1e-6f ? std::clamp((apx * abx + apy * aby + apz * abz) / l2, 0.0f, 1.0f) : 0.0f;
        const float dx = apx - abx * t, dy = apy - aby * t, dz = apz - abz * t;
        gap = std::min(gap, std::sqrt(dx * dx + dy * dy + dz * dz) - s.r);
    }
    return gap;
}

// A place kBodyGap clear of the bodies whose line to `look` passes outside them for its first half
bool BodyClear(const Vec3f& pos, const Vec3f& look, const std::vector<BodySeg>& segs) {
    if (BodyGap(pos, segs) < kBodyGap) return false;
    for (int i = 1; i <= 5; ++i) {
        const float f = 0.1f * static_cast<float>(i);
        if (BodyGap({pos.x + (look.x - pos.x) * f, pos.y + (look.y - pos.y) * f, pos.z + (look.z - pos.z) * f}, segs) < 0.02f) return false;
    }
    return true;
}

// The view `mode` at (yaw, pitch, dist) round g_camS.aim, kept out of the bodies (see above): changes them in place
void CamBodyFit(int mode, DWORD now, float& yaw, float& pitch, float& dist) {
    BodyFit& f = g_bodyFit;
    const bool fresh = f.mode != mode || f.serial != g_camS.targetAt || f.scene != g_hc.scene;   // a new view, scene or position
    if (fresh) f = BodyFit{mode, g_hc.scene, 0, g_camS.targetAt, 0, 0.0f, 0.0f, 1.0f, {}, false};
    if (fresh || now - f.checked >= 500) {
        f.checked = now;
        f.segs = PairBodies();
        const std::vector<BodySeg>& segs = f.segs;
        auto place = [&](float t, float r, float s) {
            Vec3f p;
            CamFrame(yaw + t, std::min(pitch + r, 75.0f), dist * s, p);
            return p;
        };
        // a wall in the way counts too: the wall pull-in below brought such a place in toward the pair, into the bodies
        // (the balcony 2026-12-13: Close's place behind the player was in the building)
        const Vec3f now3 = place(f.turn, f.rise, f.scale);
        if (segs.empty() || (BodyClear(now3, g_camS.aim, segs) && (f.walledPick || !WallBetween(now3)))) {
            f.blocked = 0;
        } else if (++f.blocked >= (fresh ? 1 : 2)) {
            // every turn, rise, step in and back, cheapest first: a turn of 30 degrees costs 1, a rise of 15 costs 1.2, a
            // step in 1.2, a step back 1.5. Orbit turns too: it jumps past a walled arc and goes on turning from there.
            // Between walls (the balcony 2026-12-13) most places are walled: up to 40 are checked for walls
            struct Try {
                float t, r, s, cost;
            };
            std::vector<Try> tries;
            static const float kTurns[] = {0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f};
            for (float t : kTurns)
                for (float r : {0.0f, 15.0f, 30.0f, 45.0f, 60.0f})
                    for (float s : {1.0f, 0.75f, 1.3f})
                        tries.push_back({t, r, s, std::fabs(t) / 30.0f + r / 15.0f * 1.2f + (s > 1.0f ? 1.5f : s < 1.0f ? 1.2f : 0.0f)});
            std::stable_sort(tries.begin(), tries.end(), [](const Try& a, const Try& b) { return a.cost < b.cost; });
            const Try* pick = nullptr;
            bool open = false;
            int walled = 0, tried = 0;
            for (const Try& t : tries) {
                ++tried;
                Vec3f p = place(t.t, t.r, t.s);
                if (!BodyClear(p, g_camS.aim, segs)) continue;
                if (!pick) pick = &t;   // the cheapest out of the bodies, if every one has a wall in the way
                if (walled >= 40) break;
                if (WallBetween(p)) {
                    ++walled;
                    continue;
                }
                pick = &t;
                open = true;
                break;
            }
            if (pick) {
                f.turn = pick->t, f.rise = pick->r, f.scale = pick->s;
                f.walledPick = !open;
                Log("camera: %s kept out of the bodies: turned %.0f, up %.0f degrees, x%.1f the distance (%d places tried, %d behind "
                    "a wall%s)", kCamModes[mode].c_str(), f.turn, f.rise, f.scale, tried, walled, open ? "" : "; this one too");
            } else {
                Log("camera: %s: no place out of the bodies (%d tried)", kCamModes[mode].c_str(), tried);
            }
            f.blocked = 0;
        }
    }
    yaw += f.turn;
    pitch = std::min(pitch + f.rise, 75.0f);
    dist *= f.scale;
}

void CamTick() {
    if (g_camLook.on && !HcActive() && !CuddleOn()) {   // a look at one ped (above), when nothing else wants the camera
        CamLookTick();
        return;
    }
    if (CarCamOn() && !CuddleOn() && (!HcActive() || HcInCar())) {   // a car scene's cabin view
        CarCamTick();
        return;
    }
    float cy = 0, cp = 0, cd = 0, cf = 0;
    // a cinematic shot overrides the view while it lasts; in a car the cabin's views and the free one only (Order 25:
    // the shots round the pair stand outside the car's body)
    bool shot = !HcInCar() && CinShotView(1.0f, cy, cp, cd, cf);
    int mode = shot ? kCamCinema : HcInCar() ? 4 : g_camMode;
    if (ContactHeld() && HcActive() && !HcInCar()) mode = 6;   // (1.3.3) `contact hold`: the Director's place, whatever the view
    // a cuddle lies spooning: First person sat in her hair (2026-12-13); Director frames it instead
    if (mode == 7 && CuddleOn() && !HcActive()) mode = 6;
    bool want = mode != 0 && (HcActive() || CuddleOn());   // a cuddle framed as a scene (core_cuddle.inl)
    if (!want) {
        // a cut back to the game's camera, as in at the start (CamShow below)
        if (g_camS.cam >= 0) CamDrop(0);
        return;
    }
    DWORD now = GetTickCount();
    float dt = g_camS.last ? std::min(0.1f, (now - g_camS.last) / 1000.0f) : 0.0f;
    g_camS.last = now;
    Vec3f mid;
    float spread = 1.0f;
    if (!PairMiddle(mid, spread)) return;
    if (!g_camS.haveTarget) {
        Vec3f at;
        float h = 0;
        PosOf(PlayerPed(), at, h);
        g_camS.heading = h;
        g_camS.target = g_camS.aim = mid;
        g_camS.haveTarget = true;
        g_camS.targetAt = now;
        g_camS.haveFaces = g_camS.haveHeads = g_camS.haveContact = false;   // a new scene: the faces, heads and director start afresh
        g_camDir = CamDirector{};
        g_camS.orbit = 0.0f;
        g_camS.spread = spread;
    }
    g_camS.spread += (spread - g_camS.spread) * (1.0f - std::exp(-dt / 2.0f));
    // follow the pair's slow drift, not each stroke (the pelvises move a few cm a stroke); in a scene's first 0.8 s at
    // once: the first frame still has the pair standing where they were put (the clip shows from the next), and
    // followed from there the view looked over the lying pair at the wall and sank onto them through the enter
    // (2026-12-12, the apartment's bed; with Cinematic the screen is still black then)
    const bool settling = now - g_camS.targetAt < 800;
    float k = settling ? 1.0f : 1.0f - std::exp(-dt / 1.5f);
    if (settling) g_camS.spread = spread;
    g_camS.aim.x += (mid.x - g_camS.aim.x) * k;
    g_camS.aim.y += (mid.y - g_camS.aim.y) * k;
    g_camS.aim.z += (mid.z - g_camS.aim.z) * k;
    // the two faces (the portrait views aim there): the heads' middle, followed as slowly
    float faceSep = 0.0f;
    {
        bool okA = false, okB = false;
        Vec3f a = BoneAt(PlayerPed(), "skel_head", okA), b = BoneAt(g_hc.partner, "skel_head", okB);
        if (okA && okB && std::fabs(a.x - b.x) < 3.0f && std::fabs(a.y - b.y) < 3.0f) {
            faceSep = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
            if (!g_camS.haveHeads) g_camS.headA = a, g_camS.headB = b, g_camS.haveHeads = true;
            auto follow = [k](Vec3f& v, const Vec3f& t) { v.x += (t.x - v.x) * k, v.y += (t.y - v.y) * k, v.z += (t.z - v.z) * k; };
            follow(g_camS.headA, a);
            follow(g_camS.headB, b);
            a = {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
        } else if (!okA) {
            a = b, okA = okB;
        }
        if (okA) {
            if (!g_camS.haveFaces) g_camS.faces = a, g_camS.haveFaces = true;
            g_camS.faces.x += (a.x - g_camS.faces.x) * k;
            g_camS.faces.y += (a.y - g_camS.faces.y) * k;
            g_camS.faces.z += (a.z - g_camS.faces.z) * k;
        }
    }
    // (1.3.3) the contact (his chain's base and her target, core_contact.inl), followed as slowly
    if (HcActive()) ContactFollow(k);
    bool facesAim = false;
    bool placed = false;   // a view that sets the camera's place and look itself (the director's)
    Vec3f placedPos, placedLook;
    // distances for the pair's size: the whole of them in view (fov 42-50 degrees), the close view a little in
    float size = std::clamp(g_camS.spread, 0.6f, 2.2f);
    float yaw = 0, pitch = 20, dist = 2.0f, fov = 45.0f;
    if (mode != 7) g_camS.haveEye = false;   // first person starts at the eyes, not where it was last
    switch (mode) {
    case 7: {  // first person: from the player's eyes (CamEyes)
        if (g_camPrevMode != 7) g_camS.haveGame = false;
        placed = CamEyes(dt, placedPos, placedLook, fov);
        if (!placed) yaw = -25.0f, pitch = 14.0f, dist = 0.55f + 0.55f * size, fov = 68.0f;   // no head: as Close
        break;
    }
    case 6: {  // director: the scene's own shots (SceneShotView), else cuts round the line through the two heads
        fov = 60.0f;
        // (1.3.3) a contact cut in the Director's turn (Contact shots), or the `contact` command's hold (core_contact.inl)
        placed = !settling && ContactDirectorView(now, placedPos, placedLook, fov);
        if (!placed) placed = !settling && SceneShotView(now, placedPos, placedLook, fov);
        if (!placed) placed = CamDirectorShot(now, size, placedPos, placedLook, fov);
        if (!placed) yaw = -25.0f, pitch = 14.0f, dist = 0.55f + 0.55f * size, fov = 68.0f;  // no heads: as Close
        break;
    }
    case 5:   // portrait: the faces from the front three-quarters, eye level, a long lens (kPortraitFov)
        yaw = -40.0f, pitch = 4.0f, fov = kPortraitFov, facesAim = g_camS.haveFaces;
        dist = kPortraitDist + 0.35f * std::clamp(faceSep - 0.3f, 0.0f, 1.0f);
        break;
    case kCamCinema: {                                                               // the Cinematic flow's shot
        CinSideCapture(g_camS.aim, g_camS.heading);
        CinShotView(size, yaw, pitch, dist, fov, &facesAim);
        facesAim = facesAim && g_camS.haveFaces;
        if (facesAim && g_camS.haveHeads) {
            // the faces from across the pair's line (as the director's two-shot), kept on the shots' side
            float ux, uy, nx, ny, f2 = fov;
            bool apart;
            CamPairAxis(ux, uy, nx, ny, apart);
            float h = (g_camS.heading + CinSideYaw()) * 0.0174532925f;
            float side = (std::sin(h) * nx - std::cos(h) * ny) >= 0.0f ? 1.0f : -1.0f;
            float push = std::clamp((GetTickCount() - CinShotSerial()) / 4000.0f, 0.0f, 1.0f);
            CamDirectorPlace(kDirTwo, g_camS.headA, g_camS.headB, g_camS.aim, nx * side, ny * side, size, push, placedPos,
                             placedLook, f2);
            if (WallBetween(placedPos)) {   // the other side of the pair (the per-frame pull below if both are walled)
                Vec3f p2, l2;
                CamDirectorPlace(kDirTwo, g_camS.headA, g_camS.headB, g_camS.aim, -nx * side, -ny * side, size, push, p2, l2, f2);
                if (!WallBetween(p2)) placedPos = p2, placedLook = l2;
            }
            placed = true;
            break;
        }
        if (settling) {
            g_camClear = {};   // searched once the pair's middle is known (black meanwhile)
        } else if (g_camClear.serial != CinShotSerial()) {
            // the first of these turns with a clear line to the pair (the shot's own angle first), each at the shot's
            // distance, else closer (a small room: 2026-12-12 the apartment's bedroom, the shots outside its walls)
            static const float kTurns[] = {0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 110.0f, -110.0f, 150.0f, -150.0f, 180.0f};
            static const float kScales[] = {1.0f, 0.75f, 0.55f};
            g_camClear = {CinShotSerial(), 0.0f, 1.0f};
            Vec3f centre = facesAim ? g_camS.faces : g_camS.aim, saved = g_camS.aim;
            g_camS.aim = centre;
            std::vector<ObjBox> boxes = NearbyBoxes(centre, dist + 1.5f);
            int walled = 0;
            bool found = false;
            for (float t : kTurns) {
                for (float sc : kScales) {
                    Vec3f p;
                    CamFrame(yaw + t, pitch, dist * sc * std::max(1.0f, 1.0f + CinShotPush()), p);  // its farthest
                    if (SightBlocked(p, centre, boxes)) continue;
                    if (WallBetween(p)) {
                        ++walled;
                        continue;
                    }
                    g_camClear.turn = t, g_camClear.scale = sc, found = true;
                    break;
                }
                if (found) break;
            }
            g_camS.aim = saved;
            if (g_camClear.turn != 0.0f || g_camClear.scale != 1.0f)
                Log("camera: the shot turned %.0f degrees, at %.0f %% of its distance: %s in the way (%zu objects near, %d places "
                    "behind a wall)", g_camClear.turn, g_camClear.scale * 100.0f, walled ? "a wall or a prop" : "a prop", boxes.size(), walled);
        }
        yaw += g_camClear.turn;
        dist *= g_camClear.scale;
        break;
    }
    // close in with a wide lens: indoors a far camera ends up in the walls (the owner, 2026-12-11, the apartment);
    // the same framing at about half the old distance (42 -> 68, 50 -> 80, 45 -> 70 degrees)
    // and lower: the game's cutscenes shoot at eye level (camgrab 2026-12-11)
    case 1: yaw = -25.0f; pitch = 14.0f; dist = 0.55f + 0.55f * size; fov = 68.0f; break;   // close, from the player's side
    case 2: yaw = 35.0f; pitch = 20.0f; dist = 0.9f + 0.8f * size; fov = 80.0f; break;      // wide
    case 3: g_camS.orbit += 7.0f * dt; yaw = g_camS.orbit; pitch = 14.0f; dist = 0.75f + 0.7f * size; fov = 70.0f; break;  // a slow orbit
    default: {                                                                        // free
        if (g_camPrevMode != 4) {  // it starts where the last view was
            CamResetFree();
            g_camS.haveGame = false;
        }
        // turning: the game's camera's turn since the last frame, and the look controls (CamTurnInput)
        float dYaw, dPitch;
        CamTurnInput(dt, dYaw, dPitch);
        bool fg = GameInFront();
        bool moving = fg && ((GetAsyncKeyState(VK_SHIFT) & 0x8000) || (GetAsyncKeyState(VK_MBUTTON) & 0x8000));
        if (moving) {  // Shift / middle button: the same turns move the view instead (a degree is a 60th of the distance)
            g_camS.panR -= dYaw * g_camS.dist / 60.0f;
            g_camS.panU += dPitch * g_camS.dist / 60.0f;
        } else {
            g_camS.yaw += dYaw;
            g_camS.pitch = std::clamp(g_camS.pitch + dPitch, -10.0f, 85.0f);
        }
        float wheel = CamWheel();
        g_camS.dist = std::clamp(g_camS.dist * (1.0f + 0.12f * wheel) + 1.2f * g_camZoomKey * dt, 0.5f, 8.0f);
        g_camS.panR = std::clamp(g_camS.panR + 0.8f * g_camPanX * dt, -3.0f, 3.0f);
        g_camS.panU = std::clamp(g_camS.panU + 0.8f * g_camPanY * dt, -1.5f, 2.0f);
        yaw = g_camS.yaw, pitch = g_camS.pitch, dist = g_camS.dist;
        break;
    }
    }
    if (g_camFit && mode >= 1 && mode <= 3 && !settling) CamBodyFit(mode, now, yaw, pitch, dist);   // out of the bodies
    g_camPrevMode = mode;
    g_camS.curYaw = yaw, g_camS.curPitch = pitch, g_camS.curDist = dist;
    // the free view's move: along the view's right (level) and up; the portrait views go round the faces
    Vec3f aimSaved = g_camS.aim;
    if (facesAim) g_camS.aim = g_camS.faces;
    if (mode == 4) {
        float hr = (g_camS.heading + yaw) * 0.0174532925f;
        g_camS.aim.x += std::cos(hr) * g_camS.panR;
        g_camS.aim.y += std::sin(hr) * g_camS.panR;
        g_camS.aim.z += g_camS.panU;
    }
    Vec3f pos;
    CamFrame(yaw, pitch, dist, pos);
    Vec3f look = g_camS.aim;
    g_camS.aim = aimSaved;
    if (placed) pos = placedPos, look = placedLook;
    // never under the ground the pair stands on (the player's ped is 1 m above it)
    Vec3f me;
    float h = 0;
    if (PosOf(PlayerPed(), me, h) && pos.z < me.z - 0.75f) pos.z = me.z - 0.75f;
    // a wall between the pair and the camera (any view but the free one, which is the player's): moved in toward what
    // it looks at until clear (a game camera's collision, roughly; WallBetween). Close, Wide and Orbit (CamBodyFit) move
    // in only as far as the bodies let them: no nearer than the last place clear of them.
    if (mode != 4 && mode != 7 && WallBetween(pos)) {   // first person stays at the eyes
        const bool fit = g_camFit && mode >= 1 && mode <= 3 && g_bodyFit.mode == mode && !g_bodyFit.segs.empty();
        Vec3f lastClear = pos;
        for (float f : {0.8f, 0.62f, 0.46f, 0.32f}) {
            Vec3f p{look.x + (pos.x - look.x) * f, look.y + (pos.y - look.y) * f, look.z + (pos.z - look.z) * f};
            if (fit && !BodyClear(p, look, g_bodyFit.segs)) {
                p = lastClear;
                pos = p;
                break;
            }
            lastClear = p;
            if (!WallBetween(p) || f == 0.32f) {
                pos = p;
                break;
            }
        }
    }
    if (g_camS.cam < 0 && !CamMake(pos, fov)) {
        g_camMode = 0;
        if (shot) CinCameraFailed();  // no more cinematic shots this scene
        Status("Camera: could not be made (see the log)");
        return;
    }
    if (!CamAlive()) {  // its script ended
        g_camS.cam = -1;
        g_camS.shown = false;
        return;
    }
    std::uint64_t r[4] = {};
    std::uint32_t cam = static_cast<std::uint32_t>(g_camS.cam);
    CamGate gate;
    Call("SET_CAM_COORD", {cam, Xy(pos), hcv_f2u(pos.z), 0}, r);
    Call("POINT_CAM_AT_COORD", {cam, Xy(look), hcv_f2u(look.z)}, r);
    Call("SET_CAM_FOV", {cam, hcv_f2u(fov)}, r);
    static bool lastDof = g_camDof;
    if (lastDof != g_camDof) lastDof = g_camDof, g_camS.lensSet = false;
    if (!g_camS.lensSet) CamLens(cam);
    float fx = look.x - pos.x, fy = look.y - pos.y, fz = look.z - pos.z;
    Call("_SET_CAM_FOCUS_DISTANCE", {cam, hcv_f2u(std::sqrt(fx * fx + fy * fy + fz * fz))}, r);
    // a cut, not an ease from the game's camera: on furniture that is up by the ceiling (the player raised with the
    // scene) and the ease came down through the roof (the owner, 2026-12-12, the apartment's bed)
    if (!g_camS.shown) CamShow(true, 0);
    else if (now - g_camS.checked > 500) {  // shown, and still showing? (asked again if the game dropped it)
        g_camS.checked = now;
        if (!CamRendering()) {
            Log("camera: %d was not showing; asked again", g_camS.cam);
            CamShow(true, 0);
        }
    }
    if (g_camLight) CamLights(pos);
}

// C while a scene plays: the next view (Game, Close, Wide, Orbit, Free).
void CamCycle() {
    if (HcInCar()) { CarCamCycle(); return; }   // in a car: the cabin's three views and the free one (core_cars.inl)
    g_camMode = (g_camMode + 1) % static_cast<int>(kCamModes.size());
    Log("camera: now %s", kCamModes[g_camMode].c_str());
    Status("Camera: %s", kCamModes[g_camMode].c_str());
}
