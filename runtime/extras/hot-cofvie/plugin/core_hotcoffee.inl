// Part of hotcofvie_core.cpp: "Hot coffee", an interactive pair scene. A scene (hotcoffee.ini) names animation
// patches (tools/pose_builder.py's scenes, written by tools/gtav_pair.py) to apply, the library pair whose clips they
// replace, and the beats of its loop (clip phases of the thrusts). A development build (HOTCOFVIE_DEV) also reads
// hotcoffee_legacy.ini when it is in the mod folder: the scenes converted from GTA V, kept for testing only. Playing it, with the game's own workout-style controls:
//   * hold left mouse (RT; Space on the keyboard) through the pull-back and release on the thrust: perfect or good
//     builds pleasure (more at higher intensity, with a combo, and for a full wind-up); off the beat, or a beat let
//     pass, costs some;
//   * W / S (numpad 8 / 2): intensity 1-5 sets the speed (the pair restarts at the same phase with the new rate);
//     high intensity gains more but drains the player's own stamina and narrows the timing; out of stamina drops
//     it to 1;
//   * hold both mouse buttons (LT + RT) and release on a beat once pleasure is at 90 or more: the finish (E /
//     numpad 9 on a beat too); off the beat it costs; held at 100 for long it overshoots and falls back;
//   * pleasure at 0 for 5 seconds loses the mood (the end); Backspace / Esc / numpad 0 (or 7) stops.
// The meter is a dial in the game's lock and break-in style: the needle goes round once a beat and reaches the top
// target zone on it; the centre fills with pleasure.
// The clip phase comes from GET_ENTITY_ANIM_CURRENT_TIME on the player's part (checked 2026-12-08: 0..1 per loop).

extern hcv::vi::EngineBackend g_backend;  // core_frame.inl
extern hcv::ui::Style g_style;            // core_frame.inl

// A character's own clip instead of the library pair's half (hotcoffee.ini `jason = <dict> <clip> <seconds> [loops]`,
// same for lucia): e.g. Jason on ie_panch scares_off_workoutman, the one VI clip with tracks for the genitals' chain,
// holding three loops in its 12 s. It plays at the rate that makes one of its loops last a loop of the scene.
struct HcPart {
    std::string dict, clip;
    float seconds = 0.0f;  // the clip's length at rate 1
    int loops = 1;         // loops of the scene in it
};

// A stage round a scene's loop (core_cinema.inl): hotcoffee.ini `enter / ending / exit = <dict> <jason clip> <lucia
// clip> <seconds>`, clips the scene's own patches fill (tools/pose_builder.py STAGES).
struct HcStage {
    std::string dict, clipJ, clipL;
    float seconds = 0.0f;
    bool ok() const { return !clipJ.empty() && !clipL.empty() && seconds > 0.0f; }
};
enum { kStageEnter, kStageEnding, kStageExit };

struct SceneShot {
    float angle = 90.0f, pitch = 15.0f, dist = 1.4f, fov = 58.0f, secs = 5.0f;
    int look = 0;   // 0 the bodies' middle, 1 the faces, 2 her head (the partner's), 3 his (the player's), 4 the contact
                    // (1.3.3: where the pair meet: core_camera.inl HcContactPick)
    int move = 0;   // 0 push in, 1 pull out, 2 orbit one way, 3 the other, 4 rise, 5 still
    bool sig = false;   // a signature shot of the position (the shot arc opens on one and comes back to them)
};

enum HcAimAt { kAimAtNearest, kAimAtPelvis, kAimAtHead, kAimAtHand };   // hotcoffee.ini's aim = (Order 34)
// hotcoffee.ini's receiver = jason | lucia | both (1.3.3): whose voice the scene plays (the one receiving; the one
// performing an oral or hand scene stays quiet). The bits of a scene's mask
constexpr int kRecvJason = 1, kRecvLucia = 2, kRecvBoth = 3;
// hotcoffee.ini's fit = hand-on-chain | auto | off (1.3.4, the fit pass, core_fitscene.inl): what the option "Fit to
// partner" fits in this scene. hand-on-chain: the giver's left hand slid onto his chain; auto: EXPERIMENTAL (the anchors
// searched over one loop, cached in fit_anchors.ini), used by no shipped scene
constexpr int kHcFitNone = 0, kHcFitHandOnChain = 1, kHcFitAuto = 2;
// hotcoffee.ini's contact = (1.3.3): which two parts a contact shot shows (core_contact.inl); several: one after the other,
// cut by cut (Sixty-nine). None given: from the aim (head: his chain and her mouth, hand: her palm, else the nearer)
enum HcContactPair { kPairChainOpening, kPairChainMouth, kPairChainHand, kPairMouthOpening };
int HcContactPairWord(const std::string& w) {
    const std::string l = Lower(w);
    return l == "chain-opening" ? kPairChainOpening : l == "chain-mouth" ? kPairChainMouth : l == "chain-hand" ? kPairChainHand
           : l == "mouth-opening" ? kPairMouthOpening : -1;
}

// hotcoffee.ini's tongue = jason | lucia | jason lucia (core_tongue.inl): whose jaw and tongue the scene moves. The
// bits of a scene's mask; a word that is neither name is left out (and named in `bad`), the scene stays valid.
constexpr int kTongueJason = 1, kTongueLucia = 2;
int HcParseTongue(const std::string& v, std::string& bad) {
    int mask = 0;
    std::istringstream is(v);
    for (std::string w; is >> w;) {
        const std::string l = Lower(w);
        if (l == "jason") mask |= kTongueJason;
        else if (l == "lucia") mask |= kTongueLucia;
        else bad += (bad.empty() ? "" : " ") + w;
    }
    return mask;
}
// hotcoffee.ini's service = hand|oral|sex (1.3.2, the street's paid services): what a scene is for the scripts' paid offers
// (`hotcoffee pick service <what>`, core_club.inl). A scene without the key is offered for none (review: a new pack's
// scene must not leak into the street's pick just by standing on the floor)
enum HcService { kServiceNone = -1, kServiceSex, kServiceHand, kServiceOral };

struct HcScene {
    std::string name, play, finish;
    std::vector<std::string> patches;
    std::vector<float> beats;  // phases of one loop, ascending
    float seconds = 0.0f;      // one loop's length at rate 1 (0: the library clip's)
    bool undress = true;       // take tops, bottoms and underwear off both first
    bool ik = true;            // ik = off: the game's leg, head and arm IK off on the pair (lying and kneeling scenes:
                               // the leg IK pulled a lying man's feet 7.5 cm down to "the ground", 2026-12-10)
    HcPart part[2];            // [0] Jason, [1] Lucia (dict empty: the library pair's)
    float finishSeconds = 0.0f;  // the finish patch's source length: it plays at (clip length / this)
    // an edge scene (edge = <top> <y>): on the edge of a bed, sofa or bench, the pair on the floor in front of it; the
    // furniture's front edge y m in front of the origin, its top `top` m up (core_places.inl, HcPlaceEdge)
    bool edge = false;
    float edgeTop = 0.0f, edgeY = 0.0f;
    // `clear = <m>`: the pair stands this far out from the furniture's front edge (the origin edge y + clear from it),
    // so the standing partner's legs keep off its side (Edge: missionary at a bed)
    float edgeClear = 0.0f;
    // `variant = <top> <y> <patch name>` (repeatable): the same position built for another surface height (its edge
    // y: a seated man's edge moves with the seat). The patches are <patch name>_a, _b, _ea, _eb, _xa, _xb. The start
    // plays the build nearest the furniture's measured surface (HcEdgePickBuild, core_places.inl): the scene's own
    // `patch =` build is the first (edge = <top> <y>), the variants follow.
    struct EdgeBuild {
        float top = 0.0f, y = 0.0f;
        std::vector<std::string> patches;
    };
    std::vector<EdgeBuild> variants;
    // floor = on: a standing scene, never raised onto furniture (Where plays it here: 2026-12-12, the standing doggy
    // scenes on the room's bed stood on the mattress)
    bool floor = false;
    // shoulders = off: the faces are not toward each other (she faces away, or the heads are at opposite ends): the
    // Director's over-the-shoulder shots are left out (2026-12-12, reverse cowgirl: behind his head onto the back of
    // hers, at the headboard)
    bool noShoulders = false;
    HcStage stage[3];  // enter, ending, exit (the Cinematic option plays them)
    // shot = <angle> <pitch> <distance> <fov> [look] [move] [seconds]: the Director's shots for this position, in turn
    // (core_camera.inl, SceneShotView). angle round the pair in the scene's own frame: 0 from the heads' end, 90 the
    // near side (where the scene was started from), 180 the feet, 270 the far side; pitch: degrees up; distance: m to
    // what it looks at; look: mid (the bodies, default), faces, her, him; move: push (default), pull, orbit+, orbit-,
    // rise, still; seconds: how long it holds (default 5). None: the Director's own shots round the heads' line.
    std::vector<SceneShot> shots;
    bool noMirror = false;   // mirror = no: the shots keep to the written side (a position that faces one way)
    // car = front (Order 25, 2026-12-14): a scene in a car, the player in its driver's seat and the partner in its front
    // passenger's; each plays from their own seat (the patches' roots are built from each seat: tools/car_build.py),
    // nobody is placed or moved; offered and played only so seated, and nothing else is offered or played there
    bool car = false;
    // car = front <model> (Order 30): a variant of the car scene of the same name, built for that car's cabin (its roof,
    // wheel and seats: tools/car_build.py --car): not listed on the page; played in place of that scene when the car the
    // pair sits in is that model (0: the scene itself, built on the measured sedan, played in any other car)
    std::uint64_t carModel = 0;
    // aim = nearest|pelvis|head|hand (Order 34): what Aim points his chain at, toward the partner (core_aim.inl): the
    // nearer of her pelvis and head (the default), her pelvis, her head, or her left hand (a hand scene: Car: her hand).
    // -1: not given (a car variant takes its scene's; then the nearest)
    int aimAt = -1;
    // receiver = jason | lucia | both (1.3.3): whose sounds play in this scene (kRecv*); -1: not given, from aim (head or
    // hand: an oral or hand scene for him, so jason), else both. A car variant takes its scene's
    int receiver = -1;
    int fit = kHcFitNone;   // fit = hand-on-chain | auto (EXPERIMENTAL) | off (1.3.4): kHcFit*; each car build names its own
    std::vector<int> contactPairs;   // contact = chain-opening | chain-mouth | chain-hand | mouth-opening ... (HcContactPair)
    int service = kServiceNone;   // service = hand|oral|sex (1.3.2): none given: not offered by the street
    // wall = on (1.3.4): the scene is built against a wall (tools/poses/common_wall.py): at its start the core finds a wall
    // near the player and puts the scene's origin on it (core_wall.inl). A core without the key plays it where the player stands
    bool wall = false;
    // face lucia|jason = <dict> <clip> [seconds] (Oral faces): the face that person holds for the scene's loop in place of
    // the usual ones (an oral scene: the open mouth of the one performing; tongue out for him), played again every
    // `seconds` (the clip's length: default 4 s) until the finish. Indexed by character: 0 Lucia, 1 Jason
    std::string faceDict[2], faceClip[2];
    float faceSecs[2] = {4.0f, 4.0f};
    int tongue = 0;          // tongue = jason | lucia: whose jaw and tongue move (kTongueJason | kTongueLucia; 0: nobody's)
    // performer = jason | lucia | both (scene data for the play modes to come, 1.5.0): who drives the motion; both when not given
    int performer = 0;       // 0 both, 1 Jason, 2 Lucia
    int pack = -1;           // its scene pack (g_hcPacks), -1: the mod's own (hotcoffee.ini)
    bool refused = false;    // a pack's `patch =` that is not a plain file name: left out (ReadSceneFile said why)
};
std::vector<HcScene> g_hcScenes;

// A scene pack (README.md, Scene packs): setup builds a pack folder of the repository's packs\ (or tools/scene_pack.py
// bvh a local one) into <mod folder>\packs\<id>\: its patches and scenes.ini, in hotcoffee.ini's format with the
// pack's own lines (name, author) before the first scene. The packs' scenes follow the mod's own, the packs in name
// order, so `hotcoffee <n>` keeps the mod's numbers; the Hot coffee page lists each pack under its name.
struct HcPack {
    std::string id, name, author;
};
std::vector<HcPack> g_hcPacks;

// core_cinema.inl: the Cinematic flow round a scene (fades, the enter / ending / exit clips, camera cuts)
extern bool g_hcCinema;
// Cinematic's enter and exit clips (Dev; off: the scene fades in on its loop and out after the ending's afterglow). The
// owner, 2026-12-12: in them "the characters are looking around and limbs are moving weirdly" as the camera pulled in
// (the enter: her leg swung high over him to climb on).
bool g_cinClips = false;
bool g_keepNear = false;   // Dev: KeepNearTick (core_cuddle.inl)
void CinBegin(int idx);
bool CinEnding(const struct HcScene& sc);
void CinStopped();
bool g_hcSwapFade = true;   // the Hot coffee page's "Fade between positions" (core_swapfade.inl)
HC_OPTION("swapfade", g_hcSwapFade)   // saved in hotcoffee_options.ini (core_frame.inl)
bool SwapFadeWanted();            // core_swapfade.inl: the option is on and no Cinematic fade runs
bool SwapFadeBusy();              // core_swapfade.inl: a swap fade is in flight (a request now waits its turn)
void SwapFadeRequest(int dir);    // core_swapfade.inl: fade out, HcSwapNow behind the black, fade in (during a fade: queued)
void SwapFadeStop();              // core_swapfade.inl: a scene ended: the swap fade forgotten (its screen is released by CinStopped)
bool g_hcThree = false;   // (1.3.4, O) the Hot coffee page's "Three people" (core_three.inl): a prototype, off by default
HC_OPTION("three", g_hcThree)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcFinishFx = true;   // the Hot coffee page's "Finish effect" (core_finishfx.inl)
HC_OPTION("finishfx", g_hcFinishFx)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcWetAfter = true;   // the Hot coffee page's "Wet look after" (core_finishfx.inl)
HC_OPTION("wetafter", g_hcWetAfter)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcFit = false;   // the Hot coffee page's "Fit to partner" (1.3.4, core_fitscene.inl): a scene's fit = runs; off by default
HC_OPTION("fit", g_hcFit)   // saved in hotcoffee_options.ini (core_frame.inl)
void FinishFxSceneStart();   // core_finishfx.inl: a scene starts: the effect's asset asked for (never waited for)
void FinishFxAtFinish(DWORD now, const PedKey& player, const PedKey& partner, bool pulses, bool wet);   // his finish: the pulses, the wet look
bool FinishFxIsHim(const PedKey& p);   // core_finishfx.inl: a man the adult check passes, with the tip bone
void FinishFxStop(const char* why, bool finished);   // a scene ends: the pulses stopped at once unless it is the finish's end

bool CinHolds();
bool CinOwnsEnd();
bool CinLeave(const char* why);
bool CinHideHud();
bool HcPlayStage(const HcStage& st, float blendIn);

FILETIME g_hcIniTime{};  // the scene files' last write when they were read (HcIniTime)
bool g_hcLeftOut = false;  // a scene was left out (its patches missing): read again until they are all there

// A pack's folder name is its id: [a-z0-9_], 1 to 32 characters (tools/scene_pack.py ID).
bool HcPackId(const std::string& id) {
    if (id.empty() || id.size() > 32) return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}

// The pack folders of <mod folder>\packs\ with a scenes.ini, in name order (a folder of another name is passed over).
std::vector<std::string> HcPackIds(std::vector<std::string>* passed = nullptr) {
    std::vector<std::string> ids;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_dir + "packs\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return ids;
    do {
        std::string n = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == "." || n == "..") continue;
        DWORD a = GetFileAttributesA((g_dir + "packs\\" + n + "\\scenes.ini").c_str());
        if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (HcPackId(n)) ids.push_back(n);
        else if (passed) passed->push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(ids.begin(), ids.end());
    return ids;
}

// The latest write of the scene files: hotcoffee.ini, the packs\ folder (a pack added or taken away) and each pack's
// scenes.ini. A scene starting reads them again when it changed (edits apply at once).
FILETIME HcIniTime() {
    FILETIME latest{};
    auto take = [&](const std::string& path) {
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &latest) > 0)
            latest = a.ftLastWriteTime;
    };
    take(g_dir + "hotcoffee.ini");
    take(g_dir + "packs");
    for (const std::string& id : HcPackIds()) take(g_dir + "packs\\" + id + "\\scenes.ini");
    return latest;
}

// The scenes of one scene file (`name` under the mod folder), added to g_hcScenes. `folder`: where its patches are
// (under the mod folder: a pack's packs\<id>\); `pack`: its scene pack (g_hcPacks), whose own lines (name, author)
// come before the file's first scene.
void ReadSceneFile(const std::string& name, const std::string& folder = "", int pack = -1) {
    std::ifstream f(g_dir + name);
    std::string line;
    bool inScene = false;   // a key before this file's first scene is the file's own, never the last file's scene's
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::size_t s = line.find_first_not_of(" \t");
        if (s == std::string::npos || line[s] == ';' || line[s] == '#') continue;
        line = line.substr(s);
        if (line[0] == '[') {
            HcScene sc;
            sc.name = line.substr(1, line.find(']') - 1);
            sc.pack = pack;
            g_hcScenes.push_back(sc);
            inScene = true;
            continue;
        }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = Lower(line.substr(0, eq)), v = line.substr(eq + 1);
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
        std::size_t vs = v.find_first_not_of(" \t");
        v = vs == std::string::npos ? "" : v.substr(vs);
        if (!inScene) {
            if (pack >= 0 && pack < static_cast<int>(g_hcPacks.size())) {
                if (k == "name") g_hcPacks[pack].name = v;
                else if (k == "author") g_hcPacks[pack].author = v;
            }
            continue;
        }
        HcScene& sc = g_hcScenes.back();
        if (k == "patch") {
            // (1.3.4) `patch = needs/<feature>`: a pack's scene that needs a feature of this core (wall); an older core leaves
            // it out (not a plain file name, below), this one takes the marker as met when it knows the feature
            if (v.rfind("needs/", 0) == 0) {
                const std::string feature = Lower(v.substr(6));
                if (feature != "wall") {
                    if (!sc.refused) Log("%s: [%s] left out: it needs %s, which this core does not have",
                                         pack >= 0 && pack < static_cast<int>(g_hcPacks.size()) ? g_hcPacks[pack].id.c_str() : "hotcoffee.ini",
                                         sc.name.c_str(), feature.c_str());
                    sc.refused = true;
                }
                continue;
            }
            // a pack's patches are files of its own folder: a plain name, never a path out of it
            if (pack >= 0 && (v.empty() || v.find_first_of("/\\:") != std::string::npos || v.find("..") != std::string::npos)) {
                if (!sc.refused) Log("%s: [%s] left out: patch = %s is not a plain file name of the pack's folder",
                                     g_hcPacks[pack].id.c_str(), sc.name.c_str(), v.c_str());
                sc.refused = true;
            } else {
                sc.patches.push_back(folder + v);
            }
        }
        else if (k == "play") sc.play = v;
        else if (k == "finish") sc.finish = v;
        else if (k == "finish_seconds") sc.finishSeconds = static_cast<float>(std::atof(v.c_str()));
        else if (k == "seconds") sc.seconds = static_cast<float>(std::atof(v.c_str()));
        else if (k == "undress") sc.undress = !(Lower(v) == "no" || v == "0" || Lower(v) == "false");
        else if (k == "ik") sc.ik = !(Lower(v) == "off" || Lower(v) == "no" || v == "0" || Lower(v) == "false");
        else if (k == "jason" || k == "lucia") {
            HcPart& p = sc.part[k == "jason" ? 0 : 1];
            std::istringstream is(v);
            is >> p.dict >> p.clip >> p.seconds;
            if (!(is >> p.loops) || p.loops < 1) p.loops = 1;
            if (p.clip.empty() || p.seconds <= 0.0f) {
                Log("hotcoffee.ini: [%s] %s = <dict> <clip> <seconds> [loops]: \"%s\" left out", sc.name.c_str(), k.c_str(), v.c_str());
                p = HcPart{};
            }
        }
        else if (k == "enter" || k == "ending" || k == "exit") {
            HcStage& st = sc.stage[k == "enter" ? kStageEnter : k == "ending" ? kStageEnding : kStageExit];
            std::istringstream is(v);
            is >> st.dict >> st.clipJ >> st.clipL >> st.seconds;
            if (!st.ok()) {
                Log("hotcoffee.ini: [%s] %s = <dict> <jason clip> <lucia clip> <seconds>: \"%s\" left out", sc.name.c_str(),
                    k.c_str(), v.c_str());
                st = HcStage{};
            }
        }
        else if (k == "shot") {
            std::istringstream is(v);
            SceneShot sh;
            std::string look, move;
            if (!(is >> sh.angle >> sh.pitch >> sh.dist >> sh.fov) || sh.dist < 0.2f || sh.dist > 6.0f || sh.fov < 20.0f || sh.fov > 100.0f) {
                Log("hotcoffee.ini: [%s] shot = <angle> <pitch> <distance> <fov> [look] [move] [seconds] [sig]: \"%s\" left out",
                    sc.name.c_str(), v.c_str());
            } else {
                // the rest in any order: a look, a move, the seconds, sig
                for (std::string t; is >> t;) {
                    if (t == "mid") sh.look = 0;
                    else if (t == "faces") sh.look = 1;
                    else if (t == "her") sh.look = 2;
                    else if (t == "him") sh.look = 3;
                    else if (t == "contact") sh.look = 4;
                    else if (t == "push") sh.move = 0;
                    else if (t == "pull") sh.move = 1;
                    else if (t == "orbit+") sh.move = 2;
                    else if (t == "orbit-") sh.move = 3;
                    else if (t == "rise") sh.move = 4;
                    else if (t == "still") sh.move = 5;
                    else if (t == "sig") sh.sig = true;
                    else {
                        float secs = static_cast<float>(std::atof(t.c_str()));
                        if (secs >= 2.0f && secs <= 15.0f) sh.secs = secs;
                    }
                }
                sc.shots.push_back(sh);
            }
        }
        else if (k == "car") {
            std::istringstream is(v);
            std::string where, model;
            is >> where >> model;
            sc.car = Lower(where) == "front";
            sc.carModel = sc.car && !model.empty() ? std::strtoull(model.c_str(), nullptr, 16) : 0;
            if (!sc.car) Log("hotcoffee.ini: [%s] car = front [<model>] (the driver's and the front passenger's seats): \"%s\" left out",
                             sc.name.c_str(), v.c_str());
        }
        else if (k == "aim") {
            const std::string a = Lower(v);
            sc.aimAt = a == "nearest" ? kAimAtNearest : a == "pelvis" ? kAimAtPelvis : a == "head" ? kAimAtHead : a == "hand" ? kAimAtHand : -1;
            if (sc.aimAt < 0) Log("hotcoffee.ini: [%s] aim = nearest|pelvis|head|hand: \"%s\" left out", sc.name.c_str(), v.c_str());
        }
        else if (k == "receiver") {
            const std::string a = Lower(v);
            // (1.3.3, the meters' design) the parts' own names too: a = jason's part (the man's), b = lucia's (three people later)
            sc.receiver = a == "jason" || a == "a" ? kRecvJason : a == "lucia" || a == "b" ? kRecvLucia : a == "both" ? kRecvBoth : -1;
            if (sc.receiver < 0) Log("hotcoffee.ini: [%s] receiver = jason|lucia|a|b|both: \"%s\" left out", sc.name.c_str(), v.c_str());
        }
        else if (k == "fit") {
            const std::string a = Lower(v);
            const int f = a == "hand-on-chain" ? kHcFitHandOnChain : a == "auto" ? kHcFitAuto : a == "off" || a == "none" ? kHcFitNone : -1;
            if (f < 0) Log("hotcoffee.ini: [%s] fit = hand-on-chain|auto|off: \"%s\" left out", sc.name.c_str(), v.c_str());
            else sc.fit = f;
        }
        else if (k == "contact") {
            std::istringstream is(v);
            sc.contactPairs.clear();
            for (std::string w; is >> w;) {
                const int pr = HcContactPairWord(w);
                if (pr >= 0) sc.contactPairs.push_back(pr);
                else Log("hotcoffee.ini: [%s] contact = chain-opening|chain-mouth|chain-hand|mouth-opening: \"%s\" left out", sc.name.c_str(), w.c_str());
            }
        }
        else if (k == "service") {
            const std::string w = Lower(v);
            if (w == "hand") sc.service = kServiceHand;
            else if (w == "oral") sc.service = kServiceOral;
            else if (w == "sex") sc.service = kServiceSex;
            else Log("hotcoffee.ini: [%s] service = hand|oral|sex: \"%s\" left out (not offered)", sc.name.c_str(), v.c_str());
        }
        else if (k == "face lucia" || k == "face jason") {
            // a missing or unreadable pair is left out with one line: the usual faces stay
            std::istringstream is(v);
            std::string d, c;
            float secs = 4.0f;
            if (is >> d >> c) {
                is >> secs;
                if (!(secs >= 0.5f && secs <= 30.0f)) secs = 4.0f;
                const int w = k == "face lucia" ? 0 : 1;
                sc.faceDict[w] = d;
                sc.faceClip[w] = c;
                sc.faceSecs[w] = secs;
            } else {
                Log("hotcoffee.ini: [%s] %s = <dict> <clip> [seconds]: \"%s\" left out", sc.name.c_str(), k.c_str(), v.c_str());
            }
        }
        else if (k == "tongue") {
            std::string bad;
            sc.tongue = HcParseTongue(v, bad);
            if (!bad.empty()) Log("hotcoffee.ini: [%s] tongue = jason | lucia | jason lucia: \"%s\" left out", sc.name.c_str(), bad.c_str());
        }
        else if (k == "performer") {
            const std::string a = Lower(v);
            sc.performer = a == "jason" ? 1 : a == "lucia" ? 2 : 0;
            if (a != "jason" && a != "lucia" && a != "both")
                Log("hotcoffee.ini: [%s] performer = jason|lucia|both: \"%s\" taken as both", sc.name.c_str(), v.c_str());
        }
        else if (k == "mirror") sc.noMirror = Lower(v) == "no" || Lower(v) == "off" || v == "0" || Lower(v) == "false";
        else if (k == "floor") sc.floor = Lower(v) == "on" || Lower(v) == "yes" || v == "1" || Lower(v) == "true";
        else if (k == "wall") sc.wall = Lower(v) == "on" || Lower(v) == "yes" || v == "1" || Lower(v) == "true";
        else if (k == "shoulders") sc.noShoulders = Lower(v) == "off" || Lower(v) == "no" || v == "0" || Lower(v) == "false";
        else if (k == "edge") {
            std::istringstream is(v);
            if (is >> sc.edgeTop >> sc.edgeY && sc.edgeTop > 0.1f && sc.edgeTop < 1.5f && sc.edgeY > 0.0f && sc.edgeY < 3.0f) {
                sc.edge = true;
            } else {
                Log("hotcoffee.ini: [%s] edge = <top> <y> (metres): \"%s\" left out", sc.name.c_str(), v.c_str());
                sc.edge = false;
            }
        }
        else if (k == "clear") {
            sc.edgeClear = std::clamp(static_cast<float>(std::atof(v.c_str())), 0.0f, 0.3f);
        }
        else if (k == "variant") {
            std::istringstream is(v);
            HcScene::EdgeBuild b;
            std::string name;
            if (pack >= 0) {}   // a pack's scenes keep to their own patches
            else if (!(is >> b.top >> b.y >> name) || b.top <= 0.1f || b.top >= 1.5f || b.y <= 0.0f || b.y >= 3.0f ||
                     name.find_first_of("/\\:.") != std::string::npos) {
                Log("hotcoffee.ini: [%s] variant = <top> <y> <patch name> (metres): \"%s\" left out", sc.name.c_str(), v.c_str());
            } else {
                for (const char* part : {"a", "b", "ea", "eb", "xa", "xb"}) b.patches.push_back(folder + name + "_" + part + ".viap");
                sc.variants.push_back(b);
            }
        }
        else if (k == "beats") {
            std::istringstream is(v);
            for (float b; is >> b;) sc.beats.push_back(b);
            std::sort(sc.beats.begin(), sc.beats.end());
        }
    }
}

// A patch file under the mod folder: as named, else with the other of the two patch extensions (.viap, and
// .animenccof: pull request #8's name for the same patch), else "".
std::string HcPatchFile(const std::string& p) {
    auto there = [](const std::string& rel) {
        DWORD a = GetFileAttributesA((g_dir + rel).c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    };
    if (there(p)) return p;
    static const char* const kExt[2] = {".viap", ".animenccof"};
    std::string low = Lower(p);
    for (int i = 0; i < 2; ++i) {
        std::size_t n = std::strlen(kExt[i]);
        if (low.size() > n && low.compare(low.size() - n, n, kExt[i]) == 0) {
            std::string other = p.substr(0, p.size() - n) + kExt[1 - i];
            if (there(other)) return other;
        }
    }
    return "";
}

// (Order 34) A car scene's build for one car (car = front <model>) takes its scene's aim = when it gives none (and,
// 1.3.3, its receiver =)
void HcVariantsInherit() {
    for (HcScene& v : g_hcScenes) {
        if (!v.carModel || (v.aimAt >= 0 && v.receiver >= 0)) continue;
        for (const HcScene& s : g_hcScenes)
            if (!s.carModel && s.car && s.name == v.name && s.pack == v.pack) {
                if (v.aimAt < 0) v.aimAt = s.aimAt;
                if (v.receiver < 0) v.receiver = s.receiver;
            }
    }
}

// (1.3.3) Whose voice a scene plays: its receiver =, else from its aim = (head or hand: his), else both
int HcReceiverOf(const HcScene& sc) {
    if (sc.receiver >= 0) return sc.receiver;
    return sc.aimAt == kAimAtHead || sc.aimAt == kAimAtHand ? kRecvJason : kRecvBoth;
}
// voice: 0 a woman's (Lucia's side of the scene), 1 a man's (Jason's)
bool HcVoiceHeard(int receiver, int voice) {
    return voice == 0 ? (receiver & kRecvLucia) != 0 : voice == 1 ? (receiver & kRecvJason) != 0 : false;
}
const char* HcReceiverText(int receiver) {
    return receiver == kRecvJason ? "jason" : receiver == kRecvLucia ? "lucia" : "both";
}

void HcMetersLoad();   // below, with the meters' rules (1.3.3)

void LoadHotCoffee() {
    g_hcIniTime = HcIniTime();
    LinesLoad();   // (1.3.3) the lines people say (core_lines.inl), read again with the scenes
    g_hcScenes.clear();
    g_hcPacks.clear();
    HcMetersLoad();
    ReadSceneFile("hotcoffee.ini");
    // the packs after the mod's own scenes, in name order: `hotcoffee <n>` keeps the mod's numbers
    std::vector<std::string> passed;
    for (const std::string& id : HcPackIds(&passed)) {
        g_hcPacks.push_back({id, id, ""});
        ReadSceneFile("packs\\" + id + "\\scenes.ini", "packs\\" + id + "\\", static_cast<int>(g_hcPacks.size()) - 1);
    }
    for (const std::string& n : passed) Log("packs: \"%s\" passed over: a pack's folder is named [a-z0-9_], up to 32", n.c_str());
#ifdef HOTCOFVIE_DEV
    ReadSceneFile("hotcoffee_legacy.ini");  // GTA V's scenes (README.md, Legacy), when it is there
#endif
    HcVariantsInherit();
    // a scene whose patches are not there (not built yet: setup.cmd) is left out, not played as the
    // template's own clip
    std::size_t before = g_hcScenes.size();
    g_hcLeftOut = false;
    std::vector<HcScene> kept;
    for (HcScene& sc : g_hcScenes) {
        if (sc.refused) continue;   // said when read
        const char* from = sc.pack >= 0 ? g_hcPacks[sc.pack].id.c_str() : "hotcoffee.ini";
        bool whole = true;
        for (std::string& p : sc.patches) {
            std::string file = HcPatchFile(p);
            if (file.empty()) {
                Log("%s: [%s] left out: %s is not in the mod folder", from, sc.name.c_str(), p.c_str());
                g_hcLeftOut = true;
                whole = false;
                break;
            }
            p = file;
        }
        // a variant whose patches are not there is left out alone: the scene plays its other builds
        for (std::size_t i = 0; i < sc.variants.size();) {
            bool all = true;
            for (std::string& p : sc.variants[i].patches) {
                std::string file = HcPatchFile(p);
                if (file.empty()) {
                    Log("%s: [%s] its build for a top %.2f m left out: %s is not in the mod folder", from, sc.name.c_str(),
                        sc.variants[i].top, p.c_str());
                    g_hcLeftOut = true;
                    all = false;
                    break;
                }
                p = file;
            }
            if (all) ++i;
            else sc.variants.erase(sc.variants.begin() + static_cast<std::ptrdiff_t>(i));
        }
        if (whole) kept.push_back(std::move(sc));
    }
    g_hcScenes = std::move(kept);
    std::size_t fromPacks = std::count_if(g_hcScenes.begin(), g_hcScenes.end(), [](const HcScene& sc) { return sc.pack >= 0; });
    std::size_t packsWith = 0;
    for (std::size_t k = 0; k < g_hcPacks.size(); ++k) {
        std::size_t n = std::count_if(g_hcScenes.begin(), g_hcScenes.end(), [k](const HcScene& sc) { return sc.pack == static_cast<int>(k); });
        packsWith += n ? 1 : 0;
        Log("pack %s (%s%s%s): %zu scene(s)", g_hcPacks[k].id.c_str(), g_hcPacks[k].name.c_str(),
            g_hcPacks[k].author.empty() ? "" : ", by ", g_hcPacks[k].author.c_str(), n);
    }
    char packs[96] = "";
    if (!g_hcPacks.empty()) std::snprintf(packs, sizeof(packs), ", %zu of them from %zu pack(s)", fromPacks, packsWith);
    Log("hotcoffee.ini: %zu scene(s)%s%s", g_hcScenes.size(), packs, before != g_hcScenes.size() ? " (some left out: see above)" : "");
}

const AnimEntry* FindEntry(const std::string& text) {
    if (!g_animLibTried) LoadAnimLib();
    std::string want = Lower(text);
    for (const AnimEntry& e : g_animLib)
        if (Lower(e.cat + " · " + e.group + " · " + e.label).find(want) != std::string::npos) return &e;
    return nullptr;
}

// Each intensity's playback rate. 2026-12-10, the user: intensity 2 (the start) "looks a little fast" across all
// scenes: the table came down about 15 % (it was 0.75, 1.0, 1.25, 1.5, 1.8).
constexpr float kHcRate[5] = {0.65f, 0.85f, 1.05f, 1.3f, 1.55f};
constexpr float kHcGain[5] = {0.5f, 0.7f, 1.0f, 1.35f, 1.8f};      // pleasure per good stroke (x1.5 perfect, +5%/combo to +50%)
constexpr float kHcDrift = 0.8f;                                     // pleasure lost per second
constexpr float kHcStamina[5] = {9.0f, 3.0f, -3.0f, -6.0f, -10.0f};  // stamina per second (own meter, 0..100)
// The player's own in-game stamina when the game has it (_GET_PED_STAMINA / _GET_PED_MAX_STAMINA /
// _CHANGE_PED_STAMINA, RDR2-style, checked 2026-12-08: Jason 61.2 max, Lucia 42; it recharges about 3.5 a second
// by itself): game units per second at each intensity, held to that each tick (the game's own recharge is
// overridden while the scene runs), so a fitter character lasts longer and what is spent stays spent.
constexpr float kHcStaminaUnits[5] = {5.0f, 1.5f, -2.5f, -5.0f, -8.0f};
constexpr float kHcPerfect = 0.05f;                                  // seconds off the beat
float HcGood(int lvl) { return 0.13f - 0.01f * static_cast<float>(lvl); }

#include "core_meters.inl"   // (1.3.3) split pleasure meters: the rules (namespace meters)

// (1.3.3) the split meters' numbers (config/meters.ini; none: the design's defaults), read with the scene files
void HcMetersLoad() {
    meters::g_cfg = meters::Config{};
    std::ifstream f(g_dir + "meters.ini", std::ios::binary);
    if (!f) return;
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string notes = meters::ParseConfig(ss.str(), meters::g_cfg);
    Log("meters.ini: read%s%s", notes.empty() ? "" : "; left out:", notes.c_str());
}

struct HcGame {
    bool on = false;
    int scene = -1, level = 1;  // level 0..4 (intensity 1..5)
    std::uint32_t dJ = 0, cJ = 0, dL = 0, cL = 0;  // the pair's clips (Jason's, Lucia's)
    std::uint32_t myDict = 0, myClip = 0;          // the player's part
    float seconds = 4.0f;                          // one loop at rate 1
    int loops[2] = {1, 1}, myLoops = 1;            // loops in each character's clip ([0] Jason), the player's
    float rateMul[2] = {1.0f, 1.0f};               // each clip's rate for a loop to last `seconds` at rate 1
    float pleasure = 0.0f, stamina = 100.0f;  // stamina 0..100 (shown); from the game's when gameStamina
    bool gameStamina = false;
    float stamUnits = 0.0f, stamMax = 0.0f;   // the game's stamina as we hold it, and its maximum
    int combo = 0, best = 0, hits = 0, misses = 0;
    long long loop = 0;              // completed loops (phase wraps)
    float phase = 0.0f;
    long long judged = -1;           // the last beat (loop * n + k) that is decided (hit or missed)
    long long hitBeat = -1;          // the last beat hit
    DWORD startedAt = 0, lastTick = 0, zeroSince = 0, fullSince = 0, endAt = 0, flashAt = 0;
    int state = 0;                   // 0 playing, 1 won, 2 lost
    std::string feedback;
    hcv::ui::Color feedbackColor{255, 255, 255, 255};
    DWORD feedbackAt = 0;
    bool holding = false, spaceHeld = false;  // left mouse / RT / Space down (pressed: a stroke)
    bool ltDown = false;                      // right mouse / LT down (pressed: the finish)
    DWORD holdStart = 0, lastBoth = 0;          // when it began; the last tick both buttons were down
    float holdTurn = 0.0f;                     // the needle's turn when it began
    float aspect = 16.0f / 9.0f;
    PedKey partner{0, 0};  // who plays the other part (found once, at the start)
    DWORD undressAt = 0;   // HcUndressAgainTick: the last look, and how often the game dressed them again
    int redressed = 0;
    Vec3f origin;          // where the pair plays from (the furniture's origin, or where the player stood): a swap
    float originH = 0.0f;  // to another position plays from the same place (HcSwap)
    int swaps = 0;
    bool car = false;      // a scene in a car (HcScene::car): each from their own seat in `veh`
    PedKey veh{0, 0};
    // (1.3.3, the owner: "split pleasure meters for player and partners") each person's own meter (core_meters.inl): the
    // player and up to three partners. `pleasure` above stays the lead partner's meter (the camera's shot arc, Aim's
    // "rises with pleasure", Auto play's ramp read it), and is the one meter itself with Pleasure meters: One
    meters::Scene ms;
    long long beatSeen = -1;   // the last beat the meters' rules saw
    bool split = false;        // this scene plays with split meters (the option at its start)
    bool forced = false;       // a meter set by `meters set` (no XP, said in the result)
    bool peakSaid = false;               // (1.3.3) the near-the-peak caption said this scene
    std::string lineKind, lineName;      // (1.3.3) what the scripts said the partner is (`lines partner`): made / paid, her name
};
HcGame g_hc;

// (1.3.3) The options (the lead's four decisions for the first build, each saved so the owner can flip it)
bool g_hcSplit = true;    // Pleasure meters: Split (the default in dev, for the lead's look) / One (today's game)
HC_OPTION("meters", g_hcSplit)
int g_hcTooEarly = 0;     // Finishing too early: 0 a 10 s pause, 1 the scene ends
HC_OPTION("tooearly", g_hcTooEarly)
bool g_hcPeaks = true;    // a partner at 100 % finishes by herself (up to three times)
HC_OPTION("partnerpeaks", g_hcPeaks)
bool g_hcPadForce = false;   // the pad's A forces the finish in manual play too (today's way); Auto play: always
HC_OPTION("padforce", g_hcPadForce)
bool g_hcMetersTrace = false;   // `meters trace 1`: every gain in the log

// The scene's pleasure with one meter (today's way)
void HcPleasureSet(float v) { g_hc.pleasure = v; }

// Split: the lead partner's meter as the scene's pleasure (its readers); no partner: the player's
void HcMetersSync() {
    if (!g_hc.split) return;
    const int lead = meters::Lead(g_hc.ms);
    g_hc.pleasure = lead >= 0 ? g_hc.ms.p[lead].meter : g_hc.ms.n > 1 ? g_hc.ms.p[1].meter : g_hc.ms.p[0].meter;
}

// (1.3.3, the release check) `hcpleasure <n>` (tests, the battery, the scripts' bridge: docs/COMPAT.md): one meter: the
// scene's pleasure; split: EVERY meter that can finish (his too) set to n, and at the ready mark the next finish skips
// the no-finish-before gate, so with Auto play the next beat finishes (Together) as the one meter did; with Auto play
// off the Finish press works on them. Split marks the scene forced (said in its result, as `meters set`).
void HcForcePleasure(float n) {
    n = std::clamp(n, 0.0f, 100.0f);
    if (!g_hc.split) {
        HcPleasureSet(n);
        return;
    }
    for (int i = 0; i < g_hc.ms.n; ++i)
        if (g_hc.ms.p[i].canFinish) g_hc.ms.p[i].meter = n;
    if (n >= meters::g_cfg.ready) g_hc.ms.forceNow = true;
    g_hc.forced = true;
    HcMetersSync();
}

bool g_hcFinishAsked = false;   // (Order 42) A pressed: the next beat finishes (pleasure raised to the finish's 90 %)

// Auto play's word this frame: true when the next beat is the Finish press. Split: the player held behind the partner
// furthest from finishing, Together when she is ready (the pad's A: she is ready now); one meter: at 90 %
bool HcAutoWantsFinish() {
    if (g_hc.split) {
        if (g_hcFinishAsked) {   // the pad's A on Auto play: Together on the next beat, as today
            const int lead = meters::Lead(g_hc.ms);
            if (lead >= 0) g_hc.ms.p[lead].meter = std::max(g_hc.ms.p[lead].meter, meters::g_cfg.ready);
        }
        const bool press = meters::AutoPress(g_hc.ms);
        HcMetersSync();
        return press;
    }
    if (g_hcFinishAsked) HcPleasureSet(std::max(g_hc.pleasure, 90.0f));   // (Order 42) the pad's A
    return g_hc.pleasure >= 90.0f;
}

// (1.3.3) Captions (core_lines.inl): a scene's moments as a line at the top right, said by whoever has the moment
struct HcLinesAsk {
    std::string kind, name;
    DWORD at = 0;
};
HcLinesAsk g_hcLinesAsk;   // `lines partner <made|paid> [name]` from the scripts, taken by a scene starting within 30 s

struct HcSpeaker {
    std::string kind, name;
};
// Who speaks a caption: by WHO the person is, never by the part they play (1.3.3, the release check): a story character
// (ch: CharOf) as themselves with their name; the scene's partner as the scripts said (`lines partner made|paid
// [name]`: a meetup's profile, a paid partner); anyone else (a stranger) in the made kind's neutral words, no name (the
// line in quotes)
HcSpeaker HcSpeakerFrom(int ch, bool isPartner, const std::string& kind, const std::string& name) {
    if (ch >= 0 && ch < 2) return {Lower(kCharTitle[ch]), kCharTitle[ch]};
    if (isPartner && !kind.empty()) return {kind, name};
    return {"made", ""};
}
HcSpeaker HcSpeakerOf(const PedKey& p) { return HcSpeakerFrom(CharOf(p), p == g_hc.partner, g_hc.lineKind, g_hc.lineName); }
// What the caption shows: "Name: line", or the line in quotes when the speaker has no name
std::string HcCaptionShown(const HcSpeaker& s, const std::string& text) { return s.name.empty() ? "\"" + text + "\"" : s.name + ": " + text; }

// A caption for key from who (its kind: jason, lucia, made, paid); one in 2.5 s unless it matters more (a finish)
void HcCaption(const char* key, const PedKey& who, bool priority = false) {
    static DWORD lastAt = 0;
    if (!g_hcCaptions || !who.first) return;
    const DWORD now = GetTickCount();
    if (!priority && now - lastAt < 2500) return;
    const HcSpeaker s = HcSpeakerOf(who);
    std::string used;
    const std::string text = LineText(key, s.kind, {{"name", s.name}}, &used);
    if (text.empty()) return;
    lastAt = now;
    const std::string shown = HcCaptionShown(s, text);
    StatusQuiet(shown);
    Log("dialogue: %s -> %s voice=none", used.c_str(), s.name.empty() ? shown.c_str() : ("\"" + shown + "\"").c_str());
}
int g_hcHud = 0;  // HUD style: 0 the game's bars (default), 1 the dial (the first HUD, kept as a choice)
bool g_hcAuto = true;   // Auto play (menu; hcauto 0|1): the scene plays itself, building up, and finishes
HC_OPTION("auto", g_hcAuto)   // saved in hotcoffee_options.ini (core_frame.inl)
void HcToggleAuto();     // the scene's own switch for it (the d-pad's left, the Left key): below, after Status
// (Order 42) the pad's layout (the owner's, #suggestions "native ui/controller support"): RB held faster, A asks for
// the finish (from 10 s on), B the position before; and the scene's button rows drawn by the scripts in the game's
// look while they say so (`scenerows on`, asked again every 5 s; our rows are the fallback)
bool g_hcRbHeld = false;      // RB held: auto play's intensity one step higher (manual: one up, one down on letting go)
// (g_hcFinishAsked: declared above HcAutoWantsFinish)
DWORD g_sceneRowsAt = 0;      // the scripts draw the rows (0: they do not; on for 15 s)
bool SceneRowsOn() { return g_sceneRowsAt && GetTickCount() - g_sceneRowsAt < 15000; }
DWORD g_hcAutoStep = 0; // when auto play last changed the intensity

bool HcActive() { return g_hc.on; }
bool HcInCar() { return g_hc.on && g_hc.car; }   // a scene in a car plays (the camera's cabin views)

// core_cars.inl (Order 25): the car a scene in a car plays in, the player at its wheel and `partner` in its front
// passenger's seat ({0, 0} and why not; `still`: the car standing, too); whether someone sits in a seat of it; the
// cabin camera's start and end with a scene
PedKey CarPairSeated(const PedKey& partner, std::string* why, bool still);
std::uint64_t ModelOf64(const PedKey& e);
bool CarSeatIs(const PedKey& veh, int seat, const PedKey& who);
bool InAnyVehicle(const PedKey& p);
void CarCamBegin(const PedKey& veh);
void CarCamEnd();
const char* CarCamName(int view);
extern int g_hcCarView;
bool g_hcMenuCar = false;   // the Hot coffee page was built for a pair seated in a car (its car scenes only)
bool HcWith(const PedKey& p) { return g_hc.on && p.first && g_hc.partner == p; }   // a scene plays with this ped

// The scene camera (core_camera.inl).
extern int g_camMode;
extern bool g_camLight;
extern int g_camZoomKey, g_camPanX, g_camPanY;
extern bool g_hcAim;  // core_aim.inl
extern bool g_hcTongue;  // core_tongue.inl
extern int g_hcAimAngle;
extern int g_hcAimLength, g_hcAimGirth;   // core_aim.inl: per cent while raised (the pose way)
extern int g_hcAimDepth;                  // core_aim.inl: cm past her opening (1.3.1)
extern const std::vector<std::string> kAimAngles;
extern bool g_hcBonus;  // core_bonus.inl
// Where a scene plays (core_places.inl): 0 here, 1 the nearest bed, 2 sofa, 3 bench, 4 any of them
int g_hcWhere = 4;   // Nearest (bed, sofa or bench within kPlaceRadius m; none: here)
// (1.3.4, Q) "Furniture with anyone" (saved `furnitureanyone`, OFF by default until it has soaked; `madefurniture 0|1`
// too): a scene with a person who is not a story character (a made person) uses the bed / sofa / bench as the story
// partner does, by the same placement path (HcLiftUp), with the pin, the staged start and the 20 s rule; said in the
// log at every use. The bed test (N, `bedtest`, dev builds) passed 12 of 12 rounds on 2026-12-16. Off: a person plays
// where the player stands, as before.
bool g_hcMadeFurniture = false;
HC_OPTION("furnitureanyone", g_hcMadeFurniture)   // saved in hotcoffee_options.ini (core_frame.inl)
// Whether the scene's partner, a person (not a story character), goes on the furniture: the option, not in a car,
// Where not Here, a lying or edge scene (a standing one plays on the floor)
bool HcPersonOnFurniture(bool option, bool car, int where, bool floorScene) { return option && !car && where != 0 && !floorScene; }
// (1.3.4, the lead's V2) Whether the scene's partner, a person (not a story character), is put at a wall: the same
// option as the furniture (the bed and the sofa passed with a made partner on the same placement, HcLiftUp), not in a
// car; Where does not matter (a wall scene finds its own place). Off: a wall scene only with the story partner
bool HcPersonAtWall(bool option, bool car) { return option && !car; }
constexpr const char* kHcWallPersonRefused = "Hot coffee: against a wall only with your partner, or switch on Furniture with anyone";
std::string g_hcPlacedWhat;   // (1.3.4) where the last start placed the pair ("" none, "here"), for `bedtest`
HC_OPTION("where", g_hcWhere)   // saved in hotcoffee_options.ini (core_frame.inl)
bool g_hcFlip = false;  // the bodies' heads toward the furniture's other end
HC_OPTION("flip", g_hcFlip)   // saved in hotcoffee_options.ini (core_frame.inl)
const std::vector<std::string> kHcWhere{"Here", "Nearest bed", "Nearest sofa", "Nearest bench", "Nearest"};
constexpr float kPlaceRadius = 15.0f;   // how far Where looks for furniture
bool HcPlaceOrigin(int where, bool flip, Vec3f& pos, float& heading, std::string& what);
// An edge scene's builds (core_places.inl: HcEdgePickBuild): the scene's own first, then its variants'
struct HcEdgeBuildAt {
    float top = 0.0f, y = 0.0f;
};
struct HcEdgePick {
    int index = 0;           // the build played: 0 the scene's own, n its n-th variant
    float rise = 0.0f;       // the furniture's measured surface over its floor (0: not measured)
    float diff = 0.0f;       // that surface minus the build's top (m): + the furniture is higher than the build
    float lift = 0.0f;       // the pair raised by this (m) to split diff between the bodies
    bool outside = false;    // the surface is far outside the builds' range
};
HcEdgePick HcEdgePickBuild(const std::vector<HcEdgeBuildAt>& builds, float rise);
bool HcPlaceEdge(int where, bool flip, const std::vector<HcEdgeBuildAt>& builds, float clear, Vec3f& pos, float& heading,
                 std::string& what, HcEdgePick& pick);
// (1.3.4) core_wall.inl: a scene against a wall. WallBegin: HcStart's first step (the search for the wall, a few probes a
// frame, then HcStartPlanned goes on); WallPlanFor: the origin and heading HcStartRest puts the pair on
struct WallPlan {
    Vec3f origin;
    float heading = 0.0f, dist = 0.0f;
};
bool WallBegin(int idx);
bool WallPlanFor(const HcScene& sc, WallPlan& out, std::string& why);
void HcStartPlanned(int idx);
void WallTick();
bool PropNamesReady();  // core_places.inl
float g_placeRise = 0.0f;  // the furniture's surface over the floor under it (m), set by HcPlaceOrigin

// On furniture the game's physics keeps the peds on the floor under the animation's origin (the origin's height is
// not used: 2026-12-10, a bench), so before the animation starts they are put on the origin, raised by the surface's
// height, and held there (FREEZE_ENTITY_POSITION) until the scene ends. Moving a ped once its animation plays ends
// the animation (SET_ENTITY_COORDS), hence before. At the end they are let go where they are (on a bed: standing on
// it), never moved back: let go and moved, a raised ped froze the game twice (its 20 s watchdog ended it):
// 2026-12-12 00:45, the partner pulled off and moved back onto the bed; 13:27, Lucia and Jason put back by hcstop.
struct HcLiftState {
    bool want = false, done = false;
    float dz = 0.0f;
    PedKey peds[2] = {{0, 0}, {0, 0}};
};
HcLiftState g_hcLift;

// The story partner (Lucia at home) keeps to the scene: the game's idle events and ambient animations pull her off to
// the room's props otherwise. While a scene plays: no reactions to events, no ambient animations, keep the task;
// put back at the end (the blocking as it was).
struct HcCalmState {
    PedKey ped{0, 0};
    bool blocked = false;  // SET_BLOCKING_OF_NON_TEMPORARY_EVENTS before
};
HcCalmState g_hcCalm;

void HcCalm(const PedKey& p) {
    if (!p.first) return;
    std::uint64_t r[4] = {};
    g_hcCalm.ped = p;
    g_hcCalm.blocked = Call("_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {p.first, p.second}, r) && (r[0] & 0xFF);
    Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {p.first, p.second, 1}, r);
    Call("SET_PED_CAN_PLAY_AMBIENT_ANIMS", {p.first, p.second, 0}, r);
    Call("SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS", {p.first, p.second, 0}, r);
    Call("SET_PED_KEEP_TASK", {p.first, p.second, 1}, r);
    // a partner the game has sitting or idling at a scenario (the sofa) leaves it at once (2026-12-11: Jason, at the
    // sofa, never played the edge lotus: the game's own task held him from the first frame)
    r[0] = 0;
    if (Call("IS_PED_USING_ANY_SCENARIO", {p.first, p.second, 0}, r) && (r[0] & 0xFF)) {
        Call("SET_PED_SHOULD_PLAY_IMMEDIATE_SCENARIO_EXIT", {p.first, p.second}, r);
        Log("hotcoffee: the partner was at a scenario: told to leave it at once");
    }
}

void HcUncalm() {
    const PedKey p = g_hcCalm.ped;
    if (!p.first) return;
    std::uint64_t r[4] = {};
    Call("SET_PED_KEEP_TASK", {p.first, p.second, 0}, r);
    Call("SET_PED_CAN_PLAY_AMBIENT_ANIMS", {p.first, p.second, 1}, r);
    Call("SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS", {p.first, p.second, 1}, r);
    if (!g_hcCalm.blocked) Call("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", {p.first, p.second, 0}, r);
    g_hcCalm = {};
}

// Let go where they are (not moved: see HcLiftState).
void HcLiftDown() {
    std::uint64_t r[4] = {};
    for (int i = 0; i < 2; ++i) {
        const PedKey& p = g_hcLift.peds[i];
        if (!p.first) continue;
        Call("SET_ENTITY_COLLISION", {p.first, p.second, 1, 1}, r);
        Call("FREEZE_ENTITY_POSITION", {p.first, p.second, 0}, r);
    }
    if (g_hcLift.done) Log("hotcoffee: the pair let go where they are");
    g_hcLift = {};
}

extern float g_placeLift;  // core_places.inl: the origin's height over the surface

// The ground under a ped (its root's height over it is the same on any floor).
bool GroundUnder(const Vec3f& v, float& z) {
    alignas(16) float g[4] = {}, nrm[8] = {};
    std::uint64_t r[4] = {};
    std::uint64_t xy = hcv_f2u(v.x) | (static_cast<std::uint64_t>(hcv_f2u(v.y)) << 32);
    if (!Call("GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", {xy, hcv_f2u(v.z), reinterpret_cast<std::uint64_t>(g), reinterpret_cast<std::uint64_t>(nrm)}, r) ||
        !(r[0] & 0xFF) || !std::isfinite(g[0]) || g[0] > v.z || g[0] < v.z - 3.0f)
        return false;
    z = g[0];
    return true;
}

void HcLiftUp(const Vec3f& origin) {
    if (!g_hcLift.want || g_hcLift.done) return;
    bool story = false;
    PedKey ps[2] = {PlayerPed(), Partner(story)};
    std::uint64_t r[4] = {};
    // raised from the room's floor, not from where each stands: a scene that ended on the furniture left them standing
    // on it (HcLiftState), and raised from there they floated a surface's height over it
    const float floorZ = origin.z - g_placeLift - g_hcLift.dz;
    for (int i = 0; i < 2; ++i) {
        Vec3f v;
        float h = 0, g = 0;
        if (!ps[i].first || !PosOf(ps[i], v, h)) continue;
        float base = v.z;
        if (GroundUnder(v, g) && std::fabs(g - floorZ) > 0.2f) {
            base = floorZ + (v.z - g);
            Log("hotcoffee: %s stood %.2f m over the floor (on the furniture): raised from the floor", i == 0 ? "the player" : "the partner",
                g - floorZ);
        }
        MoveTo(ps[i], {origin.x, origin.y, base + g_hcLift.dz}, h);
        Call("FREEZE_ENTITY_POSITION", {ps[i].first, ps[i].second, 1}, r);
        // held where the clip's origin is (its bodies are drawn elsewhere), the peds' own collision stays there, in the
        // air over the floor: on a sofa it stood in front of the seat and pushed a side table onto it (2026-12-13, the
        // pool lobby). Off while held (keeping their physics), back on before they are let go.
        Call("SET_ENTITY_COLLISION", {ps[i].first, ps[i].second, 0, 1}, r);
        g_hcLift.peds[i] = ps[i];
    }
    g_hcLift.done = true;
    Log("hotcoffee: the pair raised %.2f m and held", g_hcLift.dz);
}

// ---------------------------------------------------------------- the seat the player sits on (2026-12-14)
// The owner, from the club's booth: "I'd prefer interactions happen from chair Jason is on but usually puts them
// somewhere on floor and clipping". Played Here, a scene's origin is the seated player's own place: on the bench, its
// floor 1 m under his lowered root; and with a person furniture is not used at all (HcStartRest), nor is the booth's
// bench among the furniture the places know. So the seat is read from the player himself: he sits when his hips are
// low over the floor in front of him. A scene whose man sits on the furniture's edge (an edge scene with its origin
// within kSeatY of the edge and built for a seat's top: the edge lotus, the edge blowjob) then gets its edge kSeatHips
// ahead of his hip joints (tools/pose_builder.py: EDGE of those two), its origin on the open floor in front of him,
// facing him. Nobody is raised or held: the clips place the pair from the origin, as Here does.
Vec3f BoneAt(const PedKey& p, const char* bone, bool& ok);   // core_camera.inl
constexpr float kSeatedHips = 0.80f;   // his hips this low over the floor in front: he sits (standing: about 0.95)
constexpr float kSeatHips = 0.30f;     // the seat's front edge ahead of his hip joints
constexpr float kSeatY = 0.60f;        // an edge scene with its origin this near the edge: its man sits on the edge
constexpr float kSeatTop = 0.45f;      // a seat's usual top (the sofa and bench scenes are built for it)
bool g_hcSeatAsk = false;              // this start takes the seat the player sits on (hotcoffee pick seat)
// (2026-12-14, Order 21 round 2) The scene being played on the seat the player sits on, and whether its partner is held
// in place (FREEZE_ENTITY_POSITION on her only, once she plays our clip within kSeatHold m of the origin; let go in
// HcStop before anything else touches her). `hcwatch 0|1` (off): a log line each time anything about her changes.
bool g_hcOnSeat = false;
bool g_hcSeatFrozen = false;
bool g_hcWatch = false;
constexpr float kSeatHold = 0.30f;

struct SeatRead {
    bool ok = false, seated = false, hipsOk = false, floorOk = false, underOk = false, scenario = false;
    Vec3f me, hips;
    float heading = 0.0f, floor = 0.0f, under = 0.0f, over = 0.0f;   // over: his hips over the floor in front
    float fx = 0.0f, fy = 0.0f;                                      // his forward
};

SeatRead ReadSeat() {
    SeatRead s;
    const PedKey me = PlayerPed();
    if (!PosOf(me, s.me, s.heading)) return s;
    s.ok = true;
    const float rad = s.heading * 0.0174532925f;
    s.fx = -std::sin(rad), s.fy = std::cos(rad);
    s.hips = BoneAt(me, "skel_pelvis", s.hipsOk);
    if (!s.hipsOk) s.hips = s.me;
    s.underOk = GroundUnder(s.me, s.under);
    // the floor in front of him: the lowest of three probes (a table's top or a step is passed over), never a floor
    // below this one
    for (float d : {0.6f, 0.9f, 1.2f}) {
        float g = 0.0f;
        if (GroundUnder({s.hips.x + s.fx * d, s.hips.y + s.fy * d, s.me.z + 0.3f}, g) && g > s.me.z - 1.5f &&
            (!s.floorOk || g < s.floor))
            s.floor = g, s.floorOk = true;
    }
    std::uint64_t r[4] = {};
    s.scenario = Call("IS_PED_USING_ANY_SCENARIO", {me.first, me.second, 0}, r) && (r[0] & 0xFF);
    if (s.floorOk) {
        s.over = s.hips.z - s.floor;
        s.seated = s.over > 0.2f && s.over < kSeatedHips;
    }
    return s;
}

std::string SeatText(const SeatRead& s) {
    if (!s.ok) return "the player was not read";
    char b[320];
    std::snprintf(b, sizeof b, "the player at %.2f %.2f %.2f heading %.0f; his hips (%s) at z %.2f, %s; the ground under him %s%.2f; "
                  "a scenario %s: %s", s.me.x, s.me.y, s.me.z, s.heading, s.hipsOk ? "the pelvis bone" : "no bone: his root", s.hips.z,
                  s.floorOk ? (std::to_string(s.over).substr(0, 4) + " m over the floor in front (z " + std::to_string(s.floor).substr(0, 5) + ")").c_str()
                            : "no floor found in front",
                  s.underOk ? "" : "not found, ", s.under, s.scenario ? "yes" : "no", s.seated ? "he sits" : "he does not sit");
    return b;
}

// The origin of a scene whose man sits on the edge, for the seat the player sits on (edgeY: the scene's edge in front
// of its origin). False when he does not sit.
bool HcSeatOrigin(float edgeY, Vec3f& pos, float& heading, float& floor, std::string& what) {
    const SeatRead s = ReadSeat();
    if (!s.ok || !s.seated) return false;
    const float out = kSeatHips + edgeY;
    pos = {s.hips.x + s.fx * out, s.hips.y + s.fy * out, s.floor + g_placeLift};
    heading = std::fmod(s.heading + 180.0f, 360.0f);
    floor = s.floor;
    char b[200];
    std::snprintf(b, sizeof b, "the seat the player sits on (his hips %.2f m over the floor in front; its edge taken %.2f m ahead of them)",
                  s.over, kSeatHips);
    what = b;
    return true;
}

bool HcSeatScene(const HcScene& sc) {
    return sc.edge && sc.edgeY <= kSeatY && std::fabs(sc.edgeTop - kSeatTop) < 0.06f;
}
void HcBonusGive(const std::vector<PedKey>& peds, int minutes);

// A satisfied finish has ended: the afterglow for both (10 minutes, 15 with no misses).
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl
void HcAfterglow() {
    HcCaption("scene.afterglow", g_hc.partner, true);   // (1.3.3) the partner's line for the afterglow
    // the other story character as the partner, a satisfied finish: the scripts raise their bond when Auto play was off.
    // (1.3.3) Split meters: only when her satisfaction is 50 or more (the design's 1.5)
    const bool satisfied = !g_hc.split || g_hc.ms.n < 2 || meters::Satisfaction(g_hc.ms, 1, g_hcAuto) >= 50;
    if (satisfied && CharOf(g_hc.partner) >= 0) BridgeAppend("bridge_script", std::string("hotcoffee bond ") + kCharTitle[CharOf(g_hc.partner)] + (g_hcAuto ? " 1" : " 0"));
    if (g_hcBonus) HcBonusGive({PlayerPed(), g_hc.partner}, g_hc.misses == 0 ? 15 : 10);
}
extern bool g_camDof;
void CamResetFree();
extern const std::vector<std::string> kCamModes;
extern int g_contactShots;   // (1.3.3) core_contact.inl: the Hot coffee page's Contact shots
void CamCycle();

// Bounce test (2026-12-09: Lucia still bounces in the leg-up scene after the encoder fix): the game's leg, head and
// arm IK off on both while a scene plays (set every tick: some of these hold for one frame only), back on at the
// end (leg IK mode 2, GTA V's full mode, assumed to be the default).
bool g_hcNoIk = false, g_hcIkOff = false;

void HcSetIk(bool on) {
    std::uint64_t r[4] = {};
    for (const PedKey& p : {PlayerPed(), g_hc.partner}) {
        if (!p.first) continue;
        Call("SET_PED_LEG_IK_MODE", {p.first, p.second, on ? 2u : 0u}, r);
        Call("SET_PED_CAN_HEAD_IK", {p.first, p.second, on ? 1u : 0u}, r);
        Call("SET_PED_CAN_ARM_IK", {p.first, p.second, on ? 1u : 0u}, r);
    }
    if (on != !g_hcIkOff) Log("hotcoffee: IK %s on the pair", on ? "back on" : "off");
    g_hcIkOff = !on;
}
bool HcReadStamina(float& cur, float& max);

void HcSay(const char* text, hcv::ui::Color c) {
    g_hc.feedback = text;
    g_hc.feedbackColor = c;
    g_hc.feedbackAt = GetTickCount();
}

float HcReadPhase() {
    PedKey me = PlayerPed();
    std::uint64_t r[4] = {};
    if (!Call("GET_ENTITY_ANIM_CURRENT_TIME", {me.first, me.second, g_hc.myDict, g_hc.myClip}, r)) return -1.0f;
    float p = hcv_u2f(r[0]);
    if (!(p >= 0.0f && p <= 1.0f)) return -1.0f;
    p *= static_cast<float>(g_hc.myLoops);  // the phase in the loop (the clip may hold several)
    return p - std::floor(p);
}

// Faces: the game's own facial clips (face@face_human@<character>@moods@base / @layering / @faceposes, and the
// generic gen_male / gen_female ones, which fit both faces) on both, played with PLAY_FACIAL_ANIM(ped, clip, dict)
// (checked 2026-12-08: that order opens Jason's mouth into a smile; the other does nothing), so they run over the
// body animation. A mood follows the scene: flirty, then heated (Lucia: brows up, lips parted), then breathless
// (heavy breathing, mouth open), exhausted when the player's stamina is low, contented after; good hits sometimes
// add a short layer (open-mouthed moans, lip bites, eyes squeezed shut, jaw clenches), the peak (85%+) the most
// intense (eyes rolled back or squeezed shut, teeth bared), the finish eyes rolled back (Lucia) / an extreme
// exertion (Jason) before the contented mood. Picked from close-ups in the game 2026-12-10 (the old heated and
// effort moods read as a mild smile).
struct HcFaceClip {
    const char* dict;
    const char* clip;
    float secs;
};
const char* const kFaceBase[2] = {"face@face_human@lucia@moods@base", "face@face_human@jason@moods@base"};
const char* const kFaceLayer[2] = {"face@face_human@lucia@moods@layering", "face@face_human@jason@moods@layering"};
const char* const kFaceOneshot = "face@face_human@gen_male@oneshots";
const char* const kFaceGenLayer = "face@face_human@gen_male@moods@layering";
const char* const kFaceGenBase = "face@face_human@gen_male@moods@base";
const char* const kFaceGenFemLayer = "face@face_human@gen_female@moods@layering";
const char* const kFacePosesLucia = "face@face_human@lucia@faceposes";
const char* const kFaceImpl = "face@face_human@gen_male@moods@implementation";   // short breaths: inhale, exhale
// moods: 0 flirty, 1 heated, 2 breathless, 3 tired, 4 after
const HcFaceClip kFaceMood[2][5] = {
    {{kFaceBase[0], "lu_flirtymedium_base_01", 16.9f}, {kFaceLayer[0], "lu_innerbrowsup_01", 13.1f},
     {kFaceLayer[0], "lu_mouthopen_and_close_03_m", 9.9f}, {kFaceBase[0], "lu_contented_base_01", 8.8f},
     {kFaceBase[0], "lu_contented_base_01", 8.8f}},
    {{kFaceBase[1], "ja_flirtymedium_base_01", 16.9f}, {kFaceBase[1], "ja_flirtyhigh_base_01", 16.9f},
     {kFaceGenLayer, "gm_heavybreathing_01_long", 17.6f}, {kFaceBase[1], "ja_exhausted_base_01", 16.7f},
     {kFaceBase[1], "ja_contented_base_01", 15.3f}},
};
// 2026-12-12 the owner: "definitely moans, mouth open expressions": more of the open-mouthed ones (the mouth open
// with the brows up, an open-mouthed exhale, the mouth opening and closing), and more often as the pleasure builds
const HcFaceClip kFaceHitLucia[] = {
    {kFaceLayer[0], "lu_mouthopen_01_m", 4.2f}, {kFaceGenFemLayer, "gf_ee_lipbite_01_long", 5.8f},
    {kFacePosesLucia, "lu_open_kiss_loop_01", 4.2f}, {kFaceGenLayer, "gm_pained_eyesclosed_01", 4.8f},
    {kFaceLayer[0], "lu_lipbite_01_m", 1.8f}, {kFaceLayer[0], "lu_straining_03", 3.5f},
    {kFaceGenLayer, "gm_pained_mouthopen_02", 9.5f}, {kFaceGenLayer, "gm_mouthopen_browsup_01", 5.6f},
    {kFaceLayer[0], "lu_mouthclose_and_open_01_m", 1.8f}, {kFaceImpl, "gm_mi_exhale_01", 1.6f},
    {kFaceGenLayer, "gm_mouthopen_browsinup_01", 2.0f},
};
const HcFaceClip kFaceHitJason[] = {
    {kFaceLayer[1], "ja_jawclench_02_m", 1.5f}, {kFaceLayer[1], "ja_lipbite_asymm_02_long", 4.0f},
    {kFaceGenLayer, "gm_pained_eyesclosed_01", 4.8f}, {kFaceGenLayer, "gm_scrunchlipbite_01", 2.7f},
    {kFaceLayer[1], "ja_jawclench_01", 5.6f}, {kFaceOneshot, "gm_os_exertionmedium_04", 1.7f},
    {kFaceImpl, "gm_mi_exhale_01", 1.6f}, {kFaceGenLayer, "gm_mouthopen_01_m", 4.1f},
};
const HcFaceClip kFacePeak[2][3] = {
    {{kFaceGenLayer, "gm_choke_eyesrolledback_01", 5.0f}, {kFaceGenLayer, "gm_pained_eyesclosed_03", 6.2f},
     {kFaceLayer[0], "lu_mouthopen_and_close_03_m", 10.0f}},
    {{kFaceGenBase, "gm_exertionextreme_base_01", 5.0f}, {kFaceGenLayer, "gm_pained_eyesclosed_03", 6.2f},
     {kFaceGenLayer, "gm_pained_mouthopen_02", 9.5f}},
};
const HcFaceClip kFaceFinish[2] = {{kFaceGenLayer, "gm_choke_eyesrolledback_02", 3.8f}, {kFaceOneshot, "gm_os_exertionextreme_05", 3.4f}};

struct HcFace {
    PedKey ped{0, 0};
    int ch = -1;          // 0 Lucia, 1 Jason, -1 not a story character (no faces)
    int voice = -1;       // whose sounds: 0 Lucia's (a woman), 1 Jason's (a man), -1 none
    bool player = false;
    int mood = -1;
    bool layer = false;   // a layer (not the mood) plays until `until`
    DWORD until = 0;
    HcFaceClip last{nullptr, nullptr, 0.0f};   // the clip playing (played again over a sound's own face: HcVoice)
    DWORD reface[2] = {0, 0};
    DWORD voiceAt = 0;    // the last sound (HcVoiceHit keeps a gap)
    DWORD voiceEnd = 0;   // when that sound is over (a beat's sound waits for it: a long 7 is 1.4 s)
    bool ov = false;      // the scene's own face (HcScene::faceDict) is held on this person while the loop plays
    std::string ovDict, ovClip;
    float ovSecs = 4.0f;
};
HcFace g_hcFaces[2];

// Oral faces (on by default; off: the usual faces everywhere): in an oral scene the one performing holds the scene's
// own face (an open mouth; for him tongue out) while the loop plays; the usual hit, peak and mood faces are not played
// on that person. The pair's other person, the finish and everything after keep the usual faces.
bool g_hcOralFaces = true;
HC_OPTION("oralfaces", g_hcOralFaces)   // saved in hotcoffee_options.ini (core_frame.inl)
// does the scene give this character (0 Lucia, 1 Jason) a face now? (state 0: the loop; 1: the finish)
bool HcOralFaceFor(const HcScene& sc, int ch, int state, bool on) {
    return on && state == 0 && ch >= 0 && ch < 2 && !sc.faceDict[ch].empty() && !sc.faceClip[ch].empty();
}
bool HcFaceHeld(const HcFace& f) { return f.ov && g_hcOralFaces && g_hc.state == 0; }

// true: the native was called (the game's own answer; a facial clip does not show in IS_ENTITY_PLAYING_ANIM's read)
bool HcFacePlay(HcFace& f, const HcFaceClip& c, bool layer, DWORD now) {
    if (!f.ped.first || f.ch < 0) return false;
    std::uint64_t r[4] = {};
    const bool ok = Call("PLAY_FACIAL_ANIM", {f.ped.first, f.ped.second, NameHash(c.clip), NameHash(c.dict)}, r);
    f.layer = layer;
    f.until = now + static_cast<DWORD>(c.secs * 1000.0f) - 80;
    f.last = c;
    return ok;
}

// A vocal sound brings the game's own pained face with it (the owner, 2026-12-12: "makes it look like she's sick"):
// ours is played again over it shortly after.
void HcFaceRefaceTick(DWORD now) {
    for (HcFace& f : g_hcFaces)
        for (DWORD& at : f.reface)
            if (at && now >= at) {
                at = 0;
                if (f.last.clip) {
                    std::uint64_t r[4] = {};
                    Call("PLAY_FACIAL_ANIM", {f.ped.first, f.ped.second, NameHash(f.last.clip), NameHash(f.last.dict)}, r);
                }
            }
}

void HcFacesStart() {
    bool story = false;
    PedKey who[2] = {PlayerPed(), Partner(story)};
    for (int i = 0; i < 2; ++i) {
        g_hcFaces[i] = HcFace{};
        g_hcFaces[i].ped = who[i];
        g_hcFaces[i].ch = who[i].first ? CharOf(who[i]) : -1;
        // a person from the street sounds as Lucia's or Jason's set by sex (no faces: those are the story characters')
        g_hcFaces[i].voice = g_hcFaces[i].ch >= 0 ? g_hcFaces[i].ch : who[i].first ? (IsMale(who[i]) ? 1 : 0) : -1;
        g_hcFaces[i].player = i == 0;
    }
    if (g_hc.on && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()))
        for (HcFace& f : g_hcFaces) {
            const HcScene& sc = g_hcScenes[g_hc.scene];
            if (!HcOralFaceFor(sc, f.ch, 0, g_hcOralFaces)) {
                if (f.ch >= 0 && f.ch < 2 && !sc.faceClip[f.ch].empty() && !g_hcOralFaces)
                    Log("hotcoffee: [%s] face %s given, Oral faces is off: the usual faces", sc.name.c_str(), f.ch == 0 ? "lucia" : "jason");
                continue;
            }
            if (!EnsureDict(NameHash(sc.faceDict[f.ch].c_str()))) {
                Log("hotcoffee: [%s] face %s: dictionary %s not found: the usual faces", sc.name.c_str(),
                    f.ch == 0 ? "lucia" : "jason", sc.faceDict[f.ch].c_str());
                continue;
            }
            f.ov = true;
            f.ovDict = sc.faceDict[f.ch];
            f.ovClip = sc.faceClip[f.ch];
            f.ovSecs = sc.faceSecs[f.ch];
        }
    if (g_hc.on && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size())) {   // (1.3.3) said once a scene
        const HcScene& sc = g_hcScenes[g_hc.scene];
        Log("hotcoffee: [%s] voice: %s (%s)", sc.name.c_str(), HcReceiverText(HcReceiverOf(sc)),
            sc.receiver >= 0 ? "its receiver =" : sc.aimAt == kAimAtHead || sc.aimAt == kAimAtHand ? "from its aim" : "the default");
    }
    for (const char* d : {kFaceBase[0], kFaceBase[1], kFaceLayer[0], kFaceLayer[1], kFaceOneshot, kFaceGenLayer, kFaceGenBase,
                          kFaceGenFemLayer, kFacePosesLucia, kFaceImpl})
        EnsureDict(NameHash(d));
}

// (1.3.3) The pleasure a face and a voice follow: split, that person's own meter (the player's face [0], the partner's
// [1]); one meter, the scene's
float HcFacePleasure(const HcFace& f) {
    if (!g_hc.split) return g_hc.pleasure;
    return f.player ? g_hc.ms.p[0].meter : g_hc.ms.n > 1 ? g_hc.ms.p[1].meter : g_hc.pleasure;
}

int HcMoodFor(const HcFace& f) {
    if (g_hc.state == 1) return 4;
    if (f.player && g_hc.stamina < 22.0f) return 3;
    const float p = HcFacePleasure(f);
    if (p >= 70.0f || g_hc.level >= 3) return 2;
    if (p >= 30.0f) return 1;
    return 0;
}

void HcVoice(HcFace& f, DWORD now, int strength);

void HcFaceTick(DWORD now) {
    HcFaceRefaceTick(now);
    for (HcFace& f : g_hcFaces) {
        if (f.ch < 0) continue;
        if (HcFaceHeld(f)) {   // the scene's own face, played again as it runs out
            if (now >= f.until || f.mood != -2) {
                const bool ok = HcFacePlay(f, HcFaceClip{f.ovDict.c_str(), f.ovClip.c_str(), f.ovSecs}, false, now);
                if (f.mood != -2)   // (2026-12-16) its first play, once a scene: a look can tell whether it plays
                    Log("hotcoffee: face %s = %s %s %.1f s: played (the native's answer: %s)", f.ch == 0 ? "lucia" : "jason",
                        f.ovDict.c_str(), f.ovClip.c_str(), f.ovSecs, ok ? "called" : "NOT called");
                f.mood = -2;   // (the usual mood is picked again at the finish)
            }
            continue;
        }
        if (f.layer && now < f.until) continue;
        if (g_hc.state == 0 && HcFacePleasure(f) >= 85.0f && (std::rand() % 100) < 2) {  // the peak: now and then
            HcFacePlay(f, kFacePeak[f.ch][std::rand() % 3], true, now);
            HcVoice(f, now, 2);
            continue;
        }
        int m = HcMoodFor(f);
        if (m != f.mood || now >= f.until) {
            f.mood = m;
            HcFacePlay(f, kFaceMood[f.ch][m], false, now);
        }
    }
}

void HcFaceHit(DWORD now) {
    // from 30 % pleasure, one hit in three, two in three near the peak
    if (g_hc.pleasure < 30.0f || (std::rand() % 100) >= 30 + static_cast<int>((g_hc.pleasure - 30.0f) * 0.5f)) return;
    // Lucia reacts more often than Jason
    int pick = -1;
    for (int i = 0; i < 2; ++i)
        if (g_hcFaces[i].ch == 0 && !HcFaceHeld(g_hcFaces[i]) && (std::rand() % 100) < 75) pick = i;
    if (pick < 0)
        for (int i = 0; i < 2; ++i)
            if (g_hcFaces[i].ch == 1 && !HcFaceHeld(g_hcFaces[i])) pick = i;
    if (pick < 0) return;
    HcFace& f = g_hcFaces[pick];
    if (f.layer && now < f.until) return;
    if (f.ch == 0) HcFacePlay(f, kFaceHitLucia[std::rand() % std::size(kFaceHitLucia)], true, now);
    else HcFacePlay(f, kFaceHitJason[std::rand() % std::size(kFaceHitJason)], true, now);
}

// The voice on a hit, with its own chance (not only with a face reaction): Lucia from 10 % pleasure, more and more
// toward the top; Jason only from 60 %, a little more near the end (the owner, 2026-12-12: "lucia bit more often and
// definitely more towards the end. jason a bit more but only towards the end"). Each keeps a gap so the sounds do not
// run into each other.
void HcVoiceHit(DWORD now) {
    for (HcFace& f : g_hcFaces) {
        if (f.voice < 0) continue;
        const float p = HcFacePleasure(f);   // (1.3.3) split: each one's own meter
        int chance;
        DWORD gap;
        if (f.voice == 0) {
            if (p < 10.0f) continue;
            chance = p < 30.0f ? 25 : 25 + static_cast<int>((p - 30.0f) * 0.85f);   // 25 % a hit, 85 % at the top
            gap = p >= 75.0f ? 650 : 1100;
        } else {
            if (p < 60.0f) continue;
            chance = 12 + static_cast<int>((p - 60.0f) * 0.5f);                     // 12 % a hit, 32 % at the top
            gap = 1800;
        }
        if (now - f.voiceAt < gap || static_cast<LONG>(now - f.voiceEnd) < 0 || std::rand() % 100 >= chance) continue;
        HcVoice(f, now, 1);
    }
}

// Voice (Dev, on by default): the game's own vocal sounds (PLAY_PAIN: numbered, not named for this game) with the face
// reactions. Picked by ear by the owner, 2026-12-12: 1 a moan (from low pleasure), 7 toward the high end (long with
// an amount: 1.4 s), 2 out (it sounded like gagging); the game plays ids 0-13 only. Jason has a few too, less often.
// The Dev page's Voice sound plays any number on the partner, to find more; Voice volume raises the ped's voice
// (_SET_PED_VOICE_VOLUME: "a little quiet").
bool g_hcVoice = true;
HC_OPTION("voice", g_hcVoice)   // saved in hotcoffee_options.ini (core_frame.inl)
int g_hcVoiceId = 7;
int g_hcVoiceVol = 1;   // kVoiceVolumes
HC_OPTION("voicevol", g_hcVoiceVol)   // saved in hotcoffee_options.ini (core_frame.inl)
const std::vector<std::string> kVoiceVolumes = {"The game's", "Louder", "Loudest"};
const float kVoiceVolume[] = {1.0f, 1.6f, 2.5f};

void HcVoiceVolume(const PedKey& p) {
    if (!p.first) return;
    std::uint64_t r[4] = {};
    Call("_SET_PED_VOICE_VOLUME", {p.first, p.second, hcv_f2u(kVoiceVolume[std::clamp(g_hcVoiceVol, 0, 2)])}, r);
}

// PLAY_PAIN(ped, id, amount, flag): the game takes ids 0-13 only (the code returns above 13: 2026-12-12); the amount
// and the flag go into the pain request (+0x10, +0x2d)
void HcVoicePlay(const PedKey& p, int id, bool show = true, float amount = 0.0f, bool flag = false) {
    if (!p.first) {
        Log("voice: sound %d: no one to play it on", id);
        if (show) Status("Voice: no partner nearby");
        return;
    }
    HcVoiceVolume(p);
    std::uint64_t r[4] = {};
    bool ok = Call("PLAY_PAIN", {p.first, p.second, static_cast<std::uint32_t>(id), hcv_f2u(amount), flag ? 1u : 0u, 0}, r);
    Log("voice: sound %d (amount %.1f, flag %d) on %s%s", id, amount, flag ? 1 : 0, Describe(p).c_str(), ok ? "" : " (the call failed)");
    if (show) Status("Voice sound %d", id);
}

// The Dev page's audition: the sounds that report playing for Lucia (voicecheck 2026-12-12: ids 0-13 only; with an
// amount above 0, 0, 4 and 8 play too, 5 with the flag, and 7 turns long), one every 3 s with its label on screen,
// on the partner or on the player, to pick by ear.
struct VoiceTry {
    int id;
    float amount;
    bool flag;
};
const VoiceTry kVoiceTries[] = {{7, 0, false},   {7, 50, false},  {7, 100, false}, {7, 1000, false}, {1, 0, false},
                                {1, 100, false}, {2, 0, false},   {2, 100, true},  {0, 100, false},  {0, 1000, false},
                                {4, 50, false},  {4, 100, false}, {8, 1000, false}, {8, 100, true},  {5, 100, true},
                                {3, 100, false}};
struct VoiceAudition {
    bool on = false;
    bool me = false;
    std::size_t next = 0;
    DWORD at = 0;
};
VoiceAudition g_vaud;

void VoiceAuditionStart(bool me) {
    g_vaud = {true, me, 0, 0};
}

void VoiceAuditionTick() {
    if (!g_vaud.on) return;
    DWORD now = GetTickCount();
    if (g_vaud.at && now - g_vaud.at < 3000) return;
    if (g_vaud.next >= std::size(kVoiceTries)) {
        g_vaud.on = false;
        Status("Voice audition: done");
        return;
    }
    const VoiceTry& t = kVoiceTries[g_vaud.next++];
    bool story = false;
    PedKey p = g_vaud.me ? PlayerPed() : (g_hc.on && g_hc.partner.first ? g_hc.partner : Partner(story));
    HcVoicePlay(p, t.id, false, t.amount, t.flag);
    Status("Voice audition %zu/%zu: sound %d, strength %.0f%s", g_vaud.next, std::size(kVoiceTries), t.id, t.amount,
           t.flag ? ", flag" : "");
    g_vaud.at = now;
}

// strength: 1 a beat's reaction, 2 the peak, 3 the finish. (1.3.3) Only the scene's receiver is heard: the one
// performing an oral or hand scene makes no sound (receiver =, HcReceiverOf)
void HcVoice(HcFace& f, DWORD now, int strength) {
    if (!g_hcVoice || !f.ped.first || f.voice < 0) return;
    if (g_hc.on && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) &&
        !HcVoiceHeard(HcReceiverOf(g_hcScenes[g_hc.scene]), f.voice))
        return;
    float p = g_hc.state == 1 ? 100.0f : HcFacePleasure(f);
    int id = -1, roll = std::rand() % 100;
    float amount = 0.0f;   // the pain request's amount: 7 at 50 or more is a long sound (1.4 s, 0.4 at 0: voicecheck)
    if (f.voice == 0) {   // Lucia (and a woman): soft moans first, the stronger ones toward the end, the long 7 at the finish
        // (the owner's picks from the audition: 7 at 100 or 1000 for her finish, 1 a good moan; 2 out: it gagged)
        if (strength >= 3) id = 7, amount = roll < 50 ? 100.0f : 1000.0f;
        else if (strength >= 2) id = roll < 60 ? 7 : 1, amount = roll < 40 ? 50.0f : 0.0f;
        else if (p >= 75.0f) id = roll < 60 ? 7 : 1, amount = roll < 25 ? 50.0f : 0.0f;   // a long one now and then
        else if (p >= 55.0f) id = roll < 30 ? 7 : 1;
        else id = 1;   // sound 2 sounded like gagging (the owner, 2026-12-12: audition 7 and 8 out, 5 "sounded like moaning")
    } else {           // Jason: toward the end only (HcVoiceHit), the peak and the finish
        if (strength >= 3) id = 7, amount = 50.0f;   // his finish (the owner's pick: 7 at 50)
        else if (strength >= 2) id = roll < 60 ? 7 : 1;
        else id = roll < 40 ? 1 : 7;
    }
    if (id < 0) return;
    HcVoicePlay(f.ped, id, false, amount);
    f.voiceAt = now;
    f.voiceEnd = now + (id == 7 && amount >= 50.0f ? 1500 : 700);
    if (f.ch < 0) return;      // no faces of ours on a person from the street
    f.reface[0] = now + 120;   // our face back over the sound's own (pained) one
    f.reface[1] = now + 450;
}

void HcFaceFinish(DWORD now) {
    for (HcFace& f : g_hcFaces) {
        if (f.ch >= 0) HcFacePlay(f, kFaceFinish[f.ch], true, now);
        HcVoice(f, now, 3);
    }
}

// (re)starts the pair at the current phase of the loop and the level's rate (each clip at its first loop)
// (2026-12-14, Order 24) Every play of our own is remembered: the keep-partner test gives a person kOwnPlayGrace ms
// after it before it asks whether OUR clip is on her (a new task is "waiting" for a moment). g_hcPlayWhy: the reason
// of the next play, for the watch's line. What made a person lose the clip for a second at every speed change was
// HoldStill clearing her tasks before each play: see PlayPair and HoldStill (core_anim.inl).
DWORD g_hcOwnPlayAt = 0;
const char* g_hcPlayWhy = "start";
constexpr DWORD kOwnPlayGrace = 800;
extern bool g_hcWatch;

// (Order 25) A scene in a car: each plays from their own seat, no origin (a seated ped plays a clip from its own place:
// the patches' roots are built from each seat), the driver the scene's first part, the front passenger the second. What
// PlayPair does round a play that moves or clears nobody stays (the adult and consent gates); what places a pair (one
// origin, no collision between them, HoldStill's clearing) does not: a cleared task can take a person out of her seat.
bool HcPlayCar(const AnimOpts& o, const PairTiming& t) {
    const PedKey me = PlayerPed();
    bool story = false;
    const PedKey her = Partner(story);
    if (!me.first || !her.first) return false;
    if (!AdultPartner(her, "together", "Together") || !ConsentGate(her)) return false;
    if (!EnsureDict(g_hc.dJ) || (g_hc.dL != g_hc.dJ && !EnsureDict(g_hc.dL))) { Status("Together: the dictionary did not load"); return false; }
    AnimOpts d = o, p = o;
    d.origin = p.origin = false;
    d.rate *= t.rate[0], p.rate *= t.rate[1];
    if (t.phase[0] >= 0.0f) d.phase = t.phase[0];
    if (t.phase[1] >= 0.0f) p.phase = t.phase[1];
    PlayOn(0, me, g_hc.dJ, g_hc.cJ, d);
    PlayOn(1, her, g_hc.dL, g_hc.cL, p);
    hcv::wait(0);
    Log("together (car): the player %08X/%08X status %d, the partner %08X/%08X status %d (each from their own seat)", g_hc.dJ,
        g_hc.cJ, AnimStatus(me), g_hc.dL, g_hc.cL, AnimStatus(her));
    return true;
}

bool HcPlay(float phase, float blend) {
    g_hcOwnPlayAt = GetTickCount();
    if (g_hcWatch) Log("hcwatch %.1f s: our play (%s, level %d, phase %.2f)", (g_hcOwnPlayAt - g_hc.startedAt) / 1000.0f, g_hcPlayWhy, g_hc.level, phase);
    g_hcPlayWhy = "start";
    AnimOpts o;
    o.loop = true;
    o.rate = kHcRate[g_hc.level];
    o.phase = phase;
    o.blendIn = blend;
    o.blendOut = 0.25f;
    PairTiming t;
    for (int i = 0; i < 2; ++i) {
        t.rate[i] = g_hc.rateMul[i];
        t.phase[i] = phase / static_cast<float>(g_hc.loops[i]);
    }
    if (g_hc.car) return HcPlayCar(o, t);
    return PlayPair(g_hc.dJ, g_hc.cJ, g_hc.dL, g_hc.cL, o, 2, 0.5f, &t);
}

// The high-detail area round the pair while a scene plays: the game streams its best models and textures there, as
// for its own missions and cutscenes (SET_HD_AREA; 2026-12-11, a tattoo-parlour cutscene: skin pores and arm hair at
// 0.3 to 1.6 m with 21 to 38 degree lenses, the story characters themselves). Cleared at the end.
bool g_hcHd = false;
bool g_hcHdWant = true;   // `hchd 0|1`: the area set at all (a test of what it changes)

void HcHdArea(bool on) {
    std::uint64_t r[4] = {};
    if (on && !g_hcHdWant) {
        Log("hotcoffee: high-detail area left off (hchd 0)");
        return;
    }
    if (on) {
        Vec3f at;
        float h = 0;
        if (!PosOf(PlayerPed(), at, h)) return;
        std::uint64_t xy = hcv_f2u(at.x) | (static_cast<std::uint64_t>(hcv_f2u(at.y)) << 32);
        g_hcHd = Call("SET_HD_AREA", {xy, hcv_f2u(at.z), hcv_f2u(12.0f)}, r);
        Log("hotcoffee: high-detail area %s", g_hcHd ? "set (12 m)" : "not set (the native is missing)");
    } else if (g_hcHd) {
        Call("CLEAR_HD_AREA", {}, r);
        g_hcHd = false;
    }
}

bool CuddleCanFollow(const HcScene& sc, const char* why);   // core_cuddle.inl
void CuddleFollow();
bool CuddleHandOver(const HcScene& sc, bool& refuse);

void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl

// Scripts hear a scene's start and end (hotcofvie.script "hotcoffee started <scene>", "hotcoffee ended <why>"): the
// club hides its prompts while one plays and gives its dancer back at the end.
// (1.3.3) Split meters at a scene's end: each partner's result line, and one line to the scripts per partner (the
// People cards: satisfaction, finishes, Together, too early), before the scene's end line
void HcMetersResult() {
    if (!g_hc.split) return;
    const meters::Scene& s = g_hc.ms;
    const int secs = static_cast<int>(s.t + 0.5f);
    for (int i = 1; i < s.n; ++i) {
        const meters::Person& q = s.p[i];
        const int sat = meters::Satisfaction(s, i, g_hcAuto);
        const int clean = q.strokes > 0 ? 100 * q.goodStrokes / q.strokes : 100;
        Log("hotcoffee: result %s: satisfaction %d, %s (finishes %d, together %d, early %d, clean %d %%, %d s, auto %d%s)", q.name.c_str(), sat,
            meters::Band(sat), q.finishes, q.together ? 1 : 0, s.p[0].tooEarly ? 1 : 0, clean, secs, g_hcAuto ? 1 : 0,
            g_hc.forced ? ", forced" : "");
        char lo[24], hi[24];
        std::snprintf(lo, sizeof lo, "%016llX", static_cast<unsigned long long>(g_hc.partner.first));
        std::snprintf(hi, sizeof hi, "%016llX", static_cast<unsigned long long>(g_hc.partner.second));
        const int ch = CharOf(g_hc.partner);
        BridgeAppend("bridge_script", meters::PersonLine(lo, hi, ModelOf(g_hc.partner), sat, q.finishes, q.together, s.p[0].tooEarly,
                                                         g_hcAuto, secs, g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size())
                                                                             ? g_hcScenes[g_hc.scene].name : std::string("?"),
                                                         ch >= 0 ? kCharTitle[ch] : nullptr, g_hc.forced));
    }
}

std::string HcMetersEndText() {   // " you 0, Lucia 35" for the end line (split)
    if (!g_hc.split) return "";
    std::string out;
    for (int i = 0; i < g_hc.ms.n; ++i) {
        char b[64];
        std::snprintf(b, sizeof b, "%s%s %.0f", i ? ", " : "; ", g_hc.ms.p[i].name.c_str(), g_hc.ms.p[i].meter);
        out += b;
    }
    return out;
}

void HcTellScripts(const char* why) {
    HcMetersResult();
    BridgeAppend("bridge_script", std::string("hotcoffee ended ") + why);
}

void FocusStartEnded(const char* why);   // core_cars.inl (Order 60): the selection a focus start borrowed, put back

void HideShowAll(const char* why, bool answer);   // core_club.inl: whom the core hid (the VIP dancer's double, Order 22)

// (Order 52, corrected in Order 56) Each one's look right before a scene undressed them (HcUndress at the start, kept
// over a change of position: only the first is recorded), worn again when the scene ends, however it ends (HcStop, the
// finish that plays on, the cuddle after it). Not Put back: that is the look from before the mod's FIRST change, which
// took the player's own outfits of the clothing tools and a meetup's profile body details off after every scene.
std::map<PedKey, Items> g_hcBefore;

bool HcUndressedForScene(const PedKey& ped) { return g_hcBefore.count(ped) != 0; }

// (1.3.3, J: no long waits on the fiber at a scene's end) Each one's look is built now and worn without waiting: a look
// whose items are still loading is tried once a tick (HcDressBackTick, 12 s at most, said as before); a new start waits
// for them (HcPrep), and the Cinematic flow holds its black until they are on (core_cinema.inl)
void HcAgainCancel();   // below: an undress again in flight let go
std::vector<DressJob> g_hcDressBack;
int g_hcDressBackDone = 0, g_hcDressBackOf = 0;
std::string g_hcDressBackWhy;
bool HcDressingBack() { return !g_hcDressBack.empty(); }

void HcDressAgain(const char* why) {
    HcAgainCancel();   // an undress again still loading: not after the scene
    int n = 0, waiting = 0;
    for (const auto& [ped, look] : g_hcBefore) body_details::ProfileCancel(ped, why);   // (review) before her look goes on
    const DWORD now = GetTickCount();
    for (const auto& [ped, look] : g_hcBefore) {
        if (!ped.first || look.empty() || !PedAlive(ped)) continue;
        DressJob j;
        if (!DressBegin(j, ped, look, "Hot coffee")) continue;
        const int r = DressPoll(j, now);
        if (r == 2) ++n;
        else if (r == 1) g_hcDressBack.push_back(j), ++waiting;
    }
    // (1.3.4, the lead's X2) one RESULT line, "dressed again: N of M ...", at once or once the last items are on; while
    // some still load, a line that does not read like a result (the release check read "0 of 2 dressed again" as one)
    if (!g_hcBefore.empty()) {
        if (waiting)
            Log("hotcoffee: dressing again: %d still loading (put on as their items come; %d of %zu on now, %s)", waiting, n, g_hcBefore.size(), why);
        else
            Log("hotcoffee: dressed again: %d of %zu as before the scene (%s)", n, g_hcBefore.size(), why);
    }
    if (waiting) g_hcDressBackDone = n, g_hcDressBackOf = static_cast<int>(g_hcBefore.size()), g_hcDressBackWhy = why;
    g_hcBefore.clear();
}

// (1.3.4, the lead's X3) A start that finds the last scene's dress-back still loading for someone takes it over: the job is
// let go at once (no failure line), the look it was putting on is kept as the one "before the scene" (the ORIGINAL, from
// before the first scene: never the undressed state it left), and the new undress starts from what is on now. The release
// check's positions walk (a stop, a start 0.27 s later) had the start wait on the dress-back, the dress-back fail at 12 s,
// and the undress then save the bare look as "before": the pair stayed naked for the rest of the session.
bool HcDressBackTakeOver(const PedKey& ped, Items& original) {
    for (auto it = g_hcDressBack.begin(); it != g_hcDressBack.end(); ++it) {
        if (!(it->ped == ped)) continue;
        original = it->asked;
        if (it->state == 1) {
            std::uint64_t r[4] = {};
            Call(kRelease, {it->req}, r);
        }
        g_hcDressBack.erase(it);
        if (g_hcDressBack.empty()) Log("hotcoffee: dressing again: taken over by the next start (the look from before the scene kept)");
        return true;
    }
    return false;
}

void HcDressBackTick() {
    if (g_hcDressBack.empty()) return;
    const DWORD now = GetTickCount();
    for (auto it = g_hcDressBack.begin(); it != g_hcDressBack.end();) {
        const int r = DressPoll(*it, now);
        if (r == 1) { ++it; continue; }
        if (r == 2) ++g_hcDressBackDone;
        it = g_hcDressBack.erase(it);
    }
    if (g_hcDressBack.empty())
        Log("hotcoffee: dressed again: %d of %d as before the scene (%s)", g_hcDressBackDone, g_hcDressBackOf, g_hcDressBackWhy.c_str());
}

void ThreeSceneStarted();               // core_three.inl (1.3.4, O)
void ThreeSceneEnded(const char* why);  // core_three.inl
bool ThreeSwapPress(bool pad);          // core_three.inl: the swap key with someone waiting (a tap or a hold)
void ThreeSwapRepeat();                 // core_three.inl

bool HcPrepStop(const char* why);   // below: a start still getting ready ended (its undress let go, dressed again)

// (1.3.4, the lead's Z) The pair parted at the let-go by the game itself. A pair starts with no collision between the
// two (PlayPair: SET_ENTITY_NO_COLLISION_ENTITY, kept by the game in each entity's list until it is cleared), so after
// a scene played on one origin (a wall, a bed) they stood inside each other for good: nothing parted them (pictures at
// 6 and 18 s, 2026-12-16). At the let-go, once both are unfrozen and their own collision is back (HcLiftDown), both
// lists are cleared (_REMOVE_ALL_NO_COLLISION_ENTITIES) and the game's physics parts them as it did when two capsules
// met on one origin (0.49 m, 2026-12-08). Nobody is moved by us. Never in a car, never with a cuddle that follows, never
// for the third person. `hcapart 0|1` (on by default): the A/B. 2 s later one line: how far apart, anyone down.
bool g_hcApart = true;
struct HcApartCheck {
    bool on = false;
    DWORD at = 0;
    PedKey a{}, b{};
};
HcApartCheck g_hcApartCheck;

// (pure, the selftest) The let-go's verdict 2 s on: "parted" (0.3 m or more, nobody down), else what is wrong
const char* HcApartVerdict(float metres, bool downA, bool downB) {
    if (downA || downB) return "someone is down";
    return metres >= 0.3f ? "parted" : "still inside each other";
}

void HcPairApart(const PedKey& a, const PedKey& b) {
    if (!g_hcApart || !g_pairNoCollide || !a.first || !b.first || !PedAlive(a) || !PedAlive(b)) return;
    std::uint64_t r[4] = {};
    Call("_REMOVE_ALL_NO_COLLISION_ENTITIES", {a.first, a.second}, r);
    Call("_REMOVE_ALL_NO_COLLISION_ENTITIES", {b.first, b.second}, r);
    g_hcApartCheck = {true, GetTickCount() + 2000, a, b};
    Log("hotcoffee: the pair may collide again: the game parts them (their no-collision cleared at the let-go)");
}

// 2 s after the let-go: how far apart the two stand, and whether either is in ragdoll or falling. (X3) A scene started
// meanwhile ends the check unread: the next scene had put them together again ("still inside each other", three times)
bool HcPreparing();   // below: a start getting ready
void HcApartTick() {
    if (!g_hcApartCheck.on) return;
    if (g_hc.on || HcPreparing()) {
        g_hcApartCheck.on = false;
        Log("hotcoffee: 2 s after the let-go: not read (the next scene started)");
        return;
    }
    if (static_cast<std::int32_t>(GetTickCount() - g_hcApartCheck.at) < 0) return;
    g_hcApartCheck.on = false;
    const PedKey a = g_hcApartCheck.a, b = g_hcApartCheck.b;
    Vec3f pa, pb;
    float h = 0.0f;
    if (!PedAlive(a) || !PedAlive(b) || !PosOf(a, pa, h) || !PosOf(b, pb, h)) {
        Log("hotcoffee: 2 s after the let-go: not read (one of them is gone)");
        return;
    }
    std::uint64_t r[4] = {};
    const bool ragA = Call("IS_PED_RAGDOLL", {a.first, a.second}, r) && (r[0] & 0xFF) != 0;
    const bool ragB = Call("IS_PED_RAGDOLL", {b.first, b.second}, r) && (r[0] & 0xFF) != 0;
    const bool fallA = Call("IS_PED_FALLING", {a.first, a.second}, r) && (r[0] & 0xFF) != 0;
    const bool fallB = Call("IS_PED_FALLING", {b.first, b.second}, r) && (r[0] & 0xFF) != 0;
    const float d = std::hypot(pa.x - pb.x, pa.y - pb.y);
    auto state = [](bool rag, bool fall) { return rag ? "in ragdoll" : fall ? "falling" : "standing"; };
    Log("hotcoffee: 2 s after the let-go: %.2f m apart (%.2f m in height); the player %s, the partner %s: %s", d, std::fabs(pa.z - pb.z),
        state(ragA, fallA), state(ragB, fallB), HcApartVerdict(d, ragA || fallA, ragB || fallB));
}

void HcStop(const char* why) {
    HcPrepStop(why);        // (1.3.4, U2) a stop while the start gets ready ends it: it never starts later on its own
    ThreeSceneEnded(why);   // (1.3.4, O) the third let go where she is, her clip stopped (nobody moved)
    SwapFadeStop();
    FinishFxStop(why, std::strcmp(why, "finished") == 0);   // (1.3.3) any other stop: the pulses stopped at once
    CinStopped();
    HcHdArea(false);
    if (g_hcSeatFrozen) {   // the seat scene's partner held in place: let go before her clip or tasks are touched
        std::uint64_t r[4] = {};
        if (g_hc.partner.first) Call("FREEZE_ENTITY_POSITION", {g_hc.partner.first, g_hc.partner.second, 0}, r);
        g_hcSeatFrozen = false;
        Log("hotcoffee: the partner let go of her place on the seat's front");
    }
    g_hcOnSeat = false;
    if (!g_hc.on) return;
    HcAgainCancel();   // (U2) an undress again in flight: let go now, also when a cuddle follows (no dress-back then)
    if (g_hc.car) CarCamEnd();   // the cabin camera (core_cars.inl)
    // Force cuddle (Dev): a scene on the bed goes on into a cuddle, from the same place and hold (core_cuddle.inl)
    bool cuddle = !g_hc.car && g_hc.scene >= 0 && g_hc.scene < static_cast<int>(g_hcScenes.size()) &&
                  CuddleCanFollow(g_hcScenes[g_hc.scene], why);
    if (!cuddle) {
        g_pairOrigin.on = false;
        HcLiftDown();
        HcUncalm();
    }
    if (g_hcIkOff) HcSetIk(true);
    g_hc.on = false;
    HideShowAll("the scene ended", false);   // nobody is left hidden (Order 22)
    if (!cuddle) NoteSceneEnd(PlayerPed(), g_hc.partner);   // a cuddle that follows notes it when it ends
    if (cuddle) CuddleFollow();
    else StopAnimsMenu();
    if (!cuddle && !g_hc.car) HcPairApart(PlayerPed(), g_hc.partner);   // (Z) unfrozen, collision back: the game parts them
    Log(kLogEnded, why, g_hc.pleasure, g_hc.hits, g_hc.misses,
        g_hc.best, HcMetersEndText().c_str());
    // (Order 25) a scene in a car ends with both where they sit: their clips stopped (StopAnims), the seat's own idle
    if (g_hc.car)
        Log("hotcoffee: the car scene's end: the player seated %s, the partner seated %s", InAnyVehicle(PlayerPed()) ? "yes" : "no",
            InAnyVehicle(g_hc.partner) ? "yes" : "no");
    // (Order 52) a scene that undressed the pair dresses both as they were before it when it ends, however it ends
    // (with the Cinematic flow behind its black); a cuddle that follows keeps them as they are (dressed at its end)
    if (!cuddle) HcDressAgain(why);
    Status("Hot coffee: %s", why);
    HcTellScripts(why);
    FocusStartEnded(why);
}

// (Order 52) The player leaves a scene (the stop keys, the pad's Y; Leave after its end): out through the Cinematic
// flow's black when it runs (the pair stood up and dressed behind it), else at once (dressed: HcStop).
void HcLeave(const char* why) {
    if (!CinLeave(why)) HcStop(why);
}

// Tops, bottoms and underwear off (shoes, hats and jewellery stay), as the clothing tools' Remove does.
// What a scene's undress takes off: underwear, a person's clothes (they have no names: all of them), and the shirt,
// jacket, legs and full-body areas of named clothing (hats, shoes, jewellery stay).
bool HcTakesOff(std::uint64_t k, Kind kind) {
    if (kind == Kind::Underwear || kind == Kind::Unnamed) return true;
    if (kind != Kind::Clothing) return false;
    const ItemInfo& inf = Info(k);
    for (const Area& area : kAreas) {
        std::string n = area.name;
        if ((n == "Jacket & sweater" || n == "Shirt" || n == "Legs" || n == "Swimwear & full body") && InArea(inf, area)) return true;
    }
    return std::find(inf.slots.begin(), inf.slots.end(), kSlotUnderwear) != inf.slots.end();
}

// (1.3.3, J) What a scene takes off: `keep`, the look to wear; false: nothing to take off. Logged as before.
bool HcUndressPlan(const PedKey& ped, const char* who, Items* before, Items& keep) {
    keep.clear();
    if (!ped.first) return false;
    Items look = LookOf(ped);
    // the recorded look can be stale: the game dressed her again in a way the outfit hook did not see (2026-12-12: a
    // workout outfit after a scene; the record said naked, nothing came off and she played the scene dressed). What
    // the game says she wears now wins when it has items the record lacks.
    {
        Items now = CopyLook(ped, kCopyAll);
        std::size_t missing = 0;
        for (std::uint64_t k : now)
            if (!HasItem(look, k)) ++missing;
        if (!now.empty() && missing) {
            Log("hotcoffee: %s: the recorded look lacked %zu item(s) the game says are worn: undressed from the game's", who, missing);
            look = now;
        }
    }
    if (before && before->empty()) *before = look;   // (Order 56) the look worn again at the scene's end
    Body persistent = BodyOf(ped);
    int removed = 0;
    std::string what;
    for (std::uint64_t k : look) {
        Kind kind = KindOf(k, persistent);
        if (HcTakesOff(k, kind)) {
            ++removed;
            char b[40];
            std::snprintf(b, sizeof(b), " %08X(%s)", static_cast<unsigned>(k),
                          kind == Kind::Underwear ? "underwear" : kind == Kind::Unnamed ? "unnamed" : "clothing");
            if (what.size() < 400) what += b;
        } else {
            keep.push_back(k);
        }
    }
    Log("hotcoffee: %s: %d item(s) taken off (of %zu; %zu persistent):%s", who, removed, look.size(), persistent.items.size(), what.c_str());
    return removed > 0;
}

// (1.3.3, J) An undress again during a scene (HcUndressAgainTick), worn as its items come: one in flight per person,
// let go when the scene ends (HcDressAgain) so it never lands after the dress-back
DressJob g_hcAgain[2];
// (Z) An undress again of p in flight: the game dressed p during the scene (the finish effect skips a pulse meanwhile)
bool HcRedressing(const PedKey& p) {
    for (const DressJob& j : g_hcAgain)
        if (j.state == 1 && p.first && j.ped == p) return true;
    return false;
}
void HcAgainCancel() {
    for (DressJob& j : g_hcAgain) {
        if (j.state == 1) {
            std::uint64_t r[4] = {};
            Call(kRelease, {j.req}, r);
        }
        j = DressJob{};
    }
}

// (1.3.1, the owner after playing 1.3.0: "npcs no genitals", "npcs don't have body parts swapped?") A partner undressed
// for a scene who is not a story character (they have their own) and wears no genitals or nipples (a selected person,
// a street pickup, a club dancer, an app's person made without her profile's body) gets a body's details: those a
// profile has (core_body_details.inl's base details, put on by its `bodydetails profile` way: one a build, each read
// back, left out on a model that refuses or resets them, with her model's outfit held first). Fail closed: nothing for
// anyone the adult check has not passed (and Profile checks again). A man without genitals (the owner: "we should do
// even if need to ... copy jasons unmatched skin tone one"): Jason's own penis shape 7D49E472, the one the game's
// genital whitelist allows beside Lucia's (VICBBE's notes, CREDITS.md), in Jason's tone. Her look from before the
// undress is worn again at the scene's end, so they come off with it. The tone
// is not read from a person: the mid tone two of the apps' people have (Olive nipples, Warm areolas) and the game's own
// vulva (the one it holds on every body: the tones' own are refused).
constexpr const char* kHcBodyNipples = "c13281a0 7998a2d4";   // Nipples | Olive, Areolas | Warm
constexpr const char* kHcBodyVulva = "5ba5864b";               // Vulva (the game's own)
constexpr const char* kHcBodyPenis = "7d49e472";               // Penis | Jason (the game's own, whitelisted)
std::string HcBodyChoice(bool adult, bool story, bool male, bool hasGenitals, bool hasNipples) {
    if (!adult || story) return "";
    if (male) return hasGenitals ? "" : kHcBodyPenis;
    std::string items;
    if (!hasNipples) items += kHcBodyNipples;
    if (!hasGenitals) items += std::string(items.empty() ? "" : " ") + kHcBodyVulva;
    return items;
}

void HcPartnerBody(const PedKey& pt) {
    if (!pt.first || !PedAlive(pt)) return;
    const bool adult = AdultPed(pt);
    bool genitals = false, nipples = false;
    if (adult) {
        for (std::uint64_t k : CopyLook(pt, kCopyAll)) {
            const std::uint32_t family = body_details::DetailFamily(body_details::DetailKind(static_cast<std::uint32_t>(k)));
            if (family == body_details::DetailFamily(0xC8BC4E01)) genitals = true;        // a vulva or a penis shape
            else if (family == body_details::DetailFamily(0x560BFB65)) nipples = true;    // nipples
        }
    }
    const bool male = adult && IsMale(pt);
    const std::string items = HcBodyChoice(adult, CharOf(pt) >= 0, male, genitals, nipples);
    if (items.empty()) return;
    Log("hotcoffee: the partner wears no %s%s%s: her body details asked (%s)", genitals ? "" : "genitals",
        !genitals && !nipples ? " and no " : "", nipples ? "" : "nipples", items.c_str());
    // (review 2026-12-15) `try`: a refusal is not kept for the model. A woman's (the Olive nipples need their source
    // model in memory) through the scripts, which hold the olive tone's source first; a man's (Jason's own shape needs
    // none) at once
    if (!male) {
        body_details::ProfileAskScripts(pt, "olive", items);
        return;
    }
    char arg[96];
    std::snprintf(arg, sizeof arg, "%016llX %016llX try ", static_cast<unsigned long long>(pt.first),
                  static_cast<unsigned long long>(pt.second));
    body_details::Profile(std::string(arg) + items);
}

// An edge scene's builds: its own (edge = <top> <y>), then its variants'.
std::vector<HcEdgeBuildAt> HcEdgeBuilds(const HcScene& sc) {
    std::vector<HcEdgeBuildAt> b{{sc.edgeTop, sc.edgeY}};
    for (const HcScene::EdgeBuild& v : sc.variants) b.push_back({v.top, v.y});
    return b;
}

// The patches of build `index` of an edge scene (0: the scene's own).
const std::vector<std::string>& HcEdgePatches(const HcScene& sc, int index) {
    return index > 0 && index <= static_cast<int>(sc.variants.size()) ? sc.variants[static_cast<std::size_t>(index - 1)].patches
                                                                        : sc.patches;
}

// The surface (over its floor) the edge scene being played stands at: 0 when it was not placed at furniture (Here, the
// seat the player sits on: the scene's own build). The next position (HcSwap) takes its build by the same surface.
float g_hcEdgeRise = 0.0f;

// Starts scene idx at once (the Cinematic flow calls it behind its black, cinematic: the scene's enter clip first,
// when it has one). True when the pair plays.
void HcLoadClips(const HcScene& sc, int idx, const AnimEntry* e);
bool g_hcPlayerHer = false;   // (Order 45) the player plays the woman's part (PlayerTakesHerPart), set at the start
bool HcStartRest(const HcScene& sc, int idx, bool cinematic);

// (Order 30) The scene to play in a car of `model`: the variant of scene idx's name built for that model, else the scene
// of that name without a model (built on the measured sedan); idx itself when neither is there.
int HcCarVariant(int idx, std::uint64_t model) {
    if (idx < 0 || idx >= static_cast<int>(g_hcScenes.size()) || !g_hcScenes[idx].car) return idx;
    const std::string& name = g_hcScenes[idx].name;
    int plain = -1;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& s = g_hcScenes[i];
        if (!s.car || s.name != name || s.pack != g_hcScenes[idx].pack) continue;
        if (model && s.carModel == model) return static_cast<int>(i);
        if (!s.carModel && plain < 0) plain = static_cast<int>(i);
    }
    return g_hcScenes[idx].carModel && g_hcScenes[idx].carModel != model && plain >= 0 ? plain : idx;
}

// (1.3.3, the lead's J: "make the scene's start free of long waits on the fiber") A scene's start gets ready without
// waiting: the dictionaries it plays from (the pair's, its patches', the stage clips', the finish's, the faces') asked
// for and polled once a tick (DictPoll), and the undress of both worn as their items come (DressJob); the start goes on
// once all are in (HcStartReady). One budget, kHcPrepMs: past it, the start is refused with one line ("hotcoffee
// notstarted <why>" to the scripts) and anyone undressed dressed again. When everything is in at once (the usual case
// after a first scene) the start goes on in the same call, as before. A dress-back still loading from the last scene is
// taken over (X3: HcDressBackTakeOver; its look kept as the one before the scene). Nothing here waits.
constexpr DWORD kHcPrepMs = 12000;
struct HcPrep {
    bool on = false, planned = false;
    int idx = -1;
    bool cinematic = false;
    PedKey carVeh{}, partner{};
    std::string name;
    DWORD at = 0, borrowAt = 0;
    std::vector<std::uint32_t> dicts;   // to load; must: the scene's own (missing refuses the start), else left to its fallback
    std::vector<char> must, loaded;
    DressJob dress[2];
};
HcPrep g_hcPrep;
bool HcPreparing() { return g_hcPrep.on; }

// A patch file's dictionary (its header: "VIAP", version, the dictionary's hash), 0 when unreadable
std::uint32_t HcPatchDict(const std::string& file) {
    std::ifstream f(g_dir + file, std::ios::binary);
    char h[12] = {};
    if (!f.read(h, sizeof h) || std::memcmp(h, "VIAP", 4) != 0) return 0;
    std::uint32_t d = 0;
    std::memcpy(&d, h + 8, 4);
    return d;
}

void HcPrepDicts(const HcScene& sc, const AnimEntry* e, HcPrep& p) {
    auto add = [&p](std::uint32_t h, bool must) {
        if (!h) return;
        for (std::size_t i = 0; i < p.dicts.size(); ++i)
            if (p.dicts[i] == h) {
                p.must[i] = p.must[i] || must;
                return;
            }
        p.dicts.push_back(h), p.must.push_back(must), p.loaded.push_back(0);
    };
    auto name = [&add](const std::string& d, bool must) { if (!d.empty()) add(NameHash(d), must); };
    const bool own = !sc.part[0].dict.empty() && !sc.part[1].dict.empty();
    if (own) name(sc.part[0].dict, true), name(sc.part[1].dict, true);
    else if (e) name(e->dict, true), name(e->dict2, true);
    for (const std::string& f : sc.patches) add(HcPatchDict(f), true);
    for (const HcStage& st : sc.stage) name(st.dict, false);
    if (!sc.finish.empty())
        if (const AnimEntry* fe = FindEntry(sc.finish)) name(fe->dict, false), name(fe->dict2, false);
    for (int i = 0; i < 2; ++i) name(sc.faceDict[i], false);
    for (const char* d : {kFaceBase[0], kFaceBase[1], kFaceLayer[0], kFaceLayer[1], kFaceOneshot, kFaceGenLayer, kFaceGenBase,
                          kFaceGenFemLayer, kFacePosesLucia, kFaceImpl})
        name(d, false);
}

// The undress asked for (once no dress-back of the last scene is still loading)
void HcPrepPlan(HcPrep& p) {
    p.planned = true;
    const HcScene& sc = g_hcScenes[p.idx];
    if (!sc.undress) return;
    const PedKey who[2] = {PlayerPed(), p.partner};
    const char* const name[2] = {"player", "partner"};
    for (int i = 0; i < 2; ++i) {
        if (!who[i].first) continue;
        Items original, before, keep;
        const bool took = HcDressBackTakeOver(who[i], original);   // (X3) the last scene's dress-back for them: taken over
        if (HcUndressPlan(who[i], name[i], &before, keep)) DressBegin(p.dress[i], who[i], keep, "Hot coffee");
        g_hcBefore[who[i]] = took ? original : before;   // the look before the FIRST scene, never a half-dressed one
    }
}

// 1 ready, 0 not yet, -1 refused (why)
int HcPrepPoll(HcPrep& p, DWORD now, std::string& why) {
    bool waiting = false;
    for (std::size_t i = 0; i < p.dicts.size(); ++i) {
        if (p.loaded[i]) continue;
        const int r = DictPoll(p.dicts[i], p.borrowAt);
        if (r > 0) {
            p.loaded[i] = 1;
        } else if (r < 0) {
            if (p.must[i]) {
                char b[80];
                std::snprintf(b, sizeof b, "the game has no dictionary %08X", p.dicts[i]);
                why = b;
                return -1;
            }
            p.loaded[i] = 1;   // a face's or a stage's: its own fallback says so when it plays
        } else {
            waiting = true;
        }
    }
    if (!p.planned) HcPrepPlan(p);   // (X3) a dress-back still loading is taken over there, not waited for
    for (DressJob& j : p.dress)
        if (DressPoll(j, now) == 1) waiting = true;   // worn or not (said): the scene goes on either way, as before
    if (!waiting) return 1;
    if (now - p.at >= kHcPrepMs) {
        std::size_t left = 0;
        for (char l : p.loaded) left += l ? 0 : 1;
        why = "not ready in " + std::to_string(kHcPrepMs / 1000) + " s (" + std::to_string(left) + " dictionaries still loading" +
              (p.dress[0].state == 1 || p.dress[1].state == 1 ? ", the undress still loading" : "") + ")";
        return -1;
    }
    return 0;
}

bool HcStartReady(int idx, bool cinematic, const PedKey& carVeh, const PedKey& partner);

// (1.3.4, the lead's X2) The other story character, taken by a start when nobody is selected (Partner: "wherever she is in
// the world", for the menu's Bring), is played with only within kHcStoryReach m: farther, the start is refused and nobody
// is moved. The release check: the selected person gone a moment before `hotcoffee 0`, and Lucia was brought 66.6 m to
// the player for it (1.3.3 did the same: its start took her from any distance and brought her). Someone selected is
// played with as before (they were chosen); in a car the partner is the one beside the player.
constexpr float kHcStoryReach = 15.0f;
bool HcStoryTooFar(bool story, bool selected, bool inCar, float metres) { return story && !selected && !inCar && metres > kHcStoryReach; }
float HcMetresTo(const PedKey& p) {
    Vec3f a, b;
    float h = 0.0f;
    if (!p.first || !PosOf(PlayerPed(), a, h) || !PosOf(p, b, h)) return -1.0f;
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}
// True (said) when the start must not take `pt`: the story partner, not selected, farther than kHcStoryReach
bool HcStoryReachRefused(const PedKey& pt, bool story, const std::string& name, const char* when) {
    const float d = HcMetresTo(pt);
    if (!HcStoryTooFar(story, Selected() == pt, InAnyVehicle(PlayerPed()), d)) return false;
    Log("hotcoffee: %s: not started%s%s (nobody selected, and your partner is %.0f m away: %.0f m at most; nobody is brought)", name.c_str(),
        *when ? " " : "", when, d, kHcStoryReach);
    Status("Hot coffee: nobody near: select someone, or go to your partner");
    return true;
}

void HcPrepRefused(const HcPrep& p, const std::string& why) {
    Log("hotcoffee: %s not started: %s", p.name.c_str(), why.c_str());
    Status("Hot coffee: not started (%s)", why.c_str());
    BridgeAppend("bridge_script", "hotcoffee notstarted " + why);
    for (const DressJob& j : p.dress)
        if (j.state == 1) {   // a build still loading: let go of it
            std::uint64_t r[4] = {};
            Call(kRelease, {j.req}, r);
        }
    if (!g_hcBefore.empty()) HcDressAgain("not started");   // anyone undressed for it: as before
}

// (1.3.4, U2) A stop while a start gets ready (HcStop: the stop keys, `hcstop`, a test's round): the start is refused
// as a late refusal is (its undress let go, anyone undressed dressed again, "notstarted" to the scripts); its jobs end
// here, so nothing of it is polled later
bool HcPrepStop(const char* why) {
    if (!g_hcPrep.on) return false;
    const HcPrep p = g_hcPrep;
    g_hcPrep = HcPrep{};
    HcPrepRefused(p, std::string("stopped while it got ready (") + why + ")");
    return true;
}

// Every tick: a start getting ready goes on once it is
void HcPrepTick() {
    if (!g_hcPrep.on) return;
    std::string why;
    const int r = HcPrepPoll(g_hcPrep, GetTickCount(), why);
    if (r == 0) return;
    HcPrep p = g_hcPrep;
    g_hcPrep.on = false;
    if (r < 0) {
        HcPrepRefused(p, why);
        return;
    }
    Log("hotcoffee: %s ready in %lu ms", p.name.c_str(), static_cast<unsigned long>(GetTickCount() - p.at));
    if (!HcStartReady(p.idx, p.cinematic, p.carVeh, p.partner)) BridgeAppend("bridge_script", "hotcoffee notstarted the scene did not start");
}

// (1.3.3, the release check) A scene's start keeps the partner it began with (core_anim.inl g_partnerPin) while it runs:
// HcStartNow (the gates, getting ready) and HcStartReady later from HcPrepTick (J's staged start) with the partner the
// start began with. An inner start (a car's build of the scene) keeps the outer one's pin.
struct HcPartnerPin {
    bool mine = false;
    explicit HcPartnerPin(const PedKey& p) {
        if (g_partnerPin.first || !p.first) return;
        g_partnerPin = p;
        mine = true;
    }
    ~HcPartnerPin() {
        if (mine) g_partnerPin = {0, 0};
    }
    HcPartnerPin(const HcPartnerPin&) = delete;
    HcPartnerPin& operator=(const HcPartnerPin&) = delete;
};

bool HcStartNow(int idx, bool cinematic) {
    if (g_hcPrep.on) {   // one start at a time
        Status("Hot coffee: getting %s ready", g_hcPrep.name.c_str());
        return false;
    }
    FILETIME t = HcIniTime();
    if (g_hcScenes.empty() || g_hcLeftOut || CompareFileTime(&t, &g_hcIniTime) != 0) LoadHotCoffee();  // edits apply at once
    if (idx < 0 || idx >= static_cast<int>(g_hcScenes.size())) return false;
    const HcScene& sc = g_hcScenes[idx];
    // both halves named in hotcoffee.ini (jason = / lucia =): no animation library needed (setup makes it)
    bool own = !sc.part[0].dict.empty() && !sc.part[1].dict.empty();
    const AnimEntry* e = own ? nullptr : FindEntry(sc.play);
    if (!own && (!e || e->who != 'p')) { Status("Hot coffee: no pair in the library matches \"%s\"", sc.play.c_str()); return false; }
    if (sc.beats.empty()) { Status("Hot coffee: the scene has no beats"); return false; }
    {   // adults only (core_engine.inl), before anyone is undressed or moved
        bool story = false;
        PedKey pt = Partner(story);
        if (!pt.first && PartnerRefused("scene start", "Hot coffee")) return false;
        if (pt.first && !AdultPartner(pt, "scene start", "Hot coffee")) return false;
        if (pt.first && !ConsentGate(pt)) return false;   // then consent (core_anim.inl)
        if (pt.first && HcStoryReachRefused(pt, story, sc.name, "")) return false;   // (X2) her, from far: refused, nobody moved
    }
    // (1.3.3) the partner pinned for the rest of this start (core_anim.inl g_partnerPin): who the gates passed
    bool pinStory = false;
    const HcPartnerPin pin(Partner(pinStory));
    // (Order 25) a scene in a car only with the player at the wheel and the partner beside him in the same car, the car
    // standing; the player as Jason (the scenes are built with the man driving); in a car, nothing else
    PedKey carVeh{0, 0};
    {
        bool story = false;
        const PedKey pt = Partner(story);
        g_hcPlayerHer = PlayerTakesHerPart(PlayerPed(), pt);   // (Order 45) her part for the player (HcLoadClips)
        std::string why = "you have no partner";
        if (sc.car && pt.first) carVeh = CarPairSeated(pt, &why, true);
        if (sc.car && !carVeh.first) {
            Log("hotcoffee: %s plays in a car: not started (%s)", sc.name.c_str(), why.c_str());
            Status("Hot coffee: %s plays in a car: %s", sc.name.c_str(), why.c_str());
            return false;
        }
        if (sc.car && g_hcPlayerHer) {
            Log("hotcoffee: %s: not started (the car scenes have the man at the wheel: play them as Jason)", sc.name.c_str());
            Status("Hot coffee: the car scenes have the man at the wheel: play them as Jason");
            return false;
        }
        if (!sc.car && InAnyVehicle(PlayerPed())) {
            Log("hotcoffee: %s: not started (the player is in a vehicle: only the car scenes play there)", sc.name.c_str());
            Status("Hot coffee: in a car only the car scenes play (the driver's seat, your partner beside you)");
            return false;
        }
        // (Order 30) the scene's build for this car when there is one (a variant: car = front <model>); a variant asked
        // for in another car: the scene itself
        if (sc.car && carVeh.first) {
            const std::uint64_t model = ModelOf64(carVeh);
            const int want = HcCarVariant(idx, model);
            if (want != idx) {
                Log("hotcoffee: %s: %s (car model %016llX)", sc.name.c_str(),
                    g_hcScenes[want].carModel ? "its build for this car" : "built for another car: the scene itself instead",
                    static_cast<unsigned long long>(model));
                return HcStartNow(want, cinematic);
            }
        }
    }
    // (1.3.3, J) ready first: the dictionaries and the undress without waiting (HcPrep)
    HcPrep& p = g_hcPrep;
    p = HcPrep{};
    p.idx = idx, p.cinematic = cinematic, p.carVeh = carVeh, p.name = sc.name, p.at = GetTickCount();
    {
        bool story = false;
        p.partner = Partner(story);
    }
    HcPrepDicts(sc, e, p);
    std::string why;
    const int r = HcPrepPoll(p, GetTickCount(), why);   // (U2) the time now: the undress is asked inside, after p.at
    if (r < 0) {
        HcPrepRefused(p, why);
        return false;
    }
    if (r > 0) return HcStartReady(idx, cinematic, carVeh, p.partner);   // everything was in: at once, as before
    p.on = true;
    Log("hotcoffee: %s getting ready (%zu dictionaries%s)", sc.name.c_str(), p.dicts.size(), sc.undress ? ", the undress" : "");
    Status("Hot coffee: getting %s ready", sc.name.c_str());
    return true;
}

// The rest of a scene's start once everything is in (HcPrepTick, or at once from HcStartNow)
bool HcStartReady(int idx, bool cinematic, const PedKey& carVeh, const PedKey& partner) {
    if (idx < 0 || idx >= static_cast<int>(g_hcScenes.size())) return false;
    const HcPartnerPin pin(partner);   // (1.3.3) from the prep tick: the partner the start began with, never another
    const HcScene& sc = g_hcScenes[idx];
    const bool own = !sc.part[0].dict.empty() && !sc.part[1].dict.empty();
    const AnimEntry* e = own ? nullptr : FindEntry(sc.play);
    // (X2) once ready (up to 12 s after the command): the partner the start began with still there and, the story
    // partner taken without a selection, still within reach; else refused, anyone undressed for it dressed again
    if (partner.first && !PedAlive(partner)) {
        Log("hotcoffee: %s: not started once ready (the partner it began with is gone)", sc.name.c_str());
        Status("Hot coffee: not started (your partner is gone)");
        HcDressAgain("the partner is gone");
        return false;
    }
    if (partner.first && HcStoryReachRefused(partner, CharOf(partner) >= 0, sc.name, "once ready")) {
        HcDressAgain("the partner is too far");
        return false;
    }
    if (partner.first && !AdultPartner(partner, "scene start", "Hot coffee")) {   // again, fail closed
        HcDressAgain("the adult check");
        return false;
    }
    if (sc.undress && partner.first) HcPartnerBody(partner);   // (1.3.1) her body's details when she has none
    AnimUnpatch();
    for (const std::string& p : sc.patches) AnimPatch(p);
    g_hc = HcGame{};
    g_hc.car = sc.car, g_hc.veh = carVeh;
    HcLoadClips(sc, idx, e);
    g_hc.level = 1;
    HcPleasureSet(10.0f);
    {
        std::uint64_t r[4] = {};
        if (Call("_GET_ASPECT_RATIO", {}, r)) {
            float ar = hcv_u2f(r[0]);
            if (ar > 0.8f && ar < 4.0f) g_hc.aspect = ar;
        }
    }
    return HcStartRest(sc, idx, cinematic);
}

// A scene's clips into g_hc (both halves: hotcoffee.ini's own, or the library pair `e`), its beats' loop and rates.
void HcLoadClips(const HcScene& sc, int idx, const AnimEntry* e) {
    g_hc.scene = idx;
    g_hc.loop = 0, g_hc.phase = 0.0f, g_hc.judged = -1, g_hc.hitBeat = -1;
    if (e) {
        g_hc.dJ = NameHash(e->dict);
        g_hc.cJ = NameHash(e->clip);
        g_hc.dL = NameHash(e->dict2);
        g_hc.cL = NameHash(e->clip2);
    }
    const bool own = !sc.part[0].dict.empty() && !sc.part[1].dict.empty();
    g_hc.seconds = sc.seconds > 0.0f ? sc.seconds : (e && e->secs > 0.0f ? e->secs : (own ? sc.part[0].seconds : 4.0f));
    for (int i = 0; i < 2; ++i) {
        const HcPart& p = sc.part[i];
        if (p.dict.empty()) continue;
        (i == 0 ? g_hc.dJ : g_hc.dL) = NameHash(p.dict);
        (i == 0 ? g_hc.cJ : g_hc.cL) = NameHash(p.clip);
        g_hc.loops[i] = p.loops;
        g_hc.rateMul[i] = p.seconds / (static_cast<float>(p.loops) * g_hc.seconds);
        Log("hotcoffee: %s plays %s / %s (%d loop(s) in %.2f s, rate x%.3f)", i == 0 ? "Jason" : "Lucia", p.dict.c_str(),
            p.clip.c_str(), p.loops, p.seconds, g_hc.rateMul[i]);
    }
    bool lucia = !sc.car && g_hcPlayerHer;   // in a car the player plays the driver's part (the first)
    g_hc.myDict = lucia ? g_hc.dL : g_hc.dJ;
    g_hc.myClip = lucia ? g_hc.cL : g_hc.cJ;
    g_hc.myLoops = g_hc.loops[lucia ? 1 : 0];
}

bool HcStartRest(const HcScene& sc, int idx, bool cinematic) {
    {
        float cur = 0, max = 0;
        g_hc.gameStamina = HcReadStamina(cur, max);
        if (g_hc.gameStamina) {
            g_hc.stamUnits = cur;
            g_hc.stamMax = max;
            g_hc.stamina = 100.0f * cur / max;
        }
    }
    if (g_menu->IsOpen()) g_menu->SetOpen(false);
    // (Order 25) in a car: each plays from their own seat; nothing below places, raises, brings or clears anyone
    const bool car = g_hc.car;
    bool refuse = false;
    const bool fromCuddle = !car && CuddleHandOver(sc, refuse);   // a lying scene from a cuddle: the pair as they are
    if (refuse) return false;
    if (!fromCuddle) g_pairOrigin.on = false;
    g_hcEdgeRise = 0.0f;   // set again where an edge scene is placed at furniture
    // furniture only with a story partner: a person raised onto it (frozen, moved) took the game down twice
    // (2026-12-12: a man on the room's bed, a stall after he was moved back on it; a fault as the scene ended and he
    // was let down where he stood). Lucia and Jason on it: 16 scenes, then one freeze as they were moved back at the
    // end (13:27; no longer moved: HcLiftState).
    bool storyPartner = false;
    PedKey placePartner = Partner(storyPartner);
    bool person = placePartner.first && !storyPartner;
    g_hcPlacedWhat = "here";
    if (person && HcPersonOnFurniture(g_hcMadeFurniture, car, g_hcWhere, sc.floor)) {   // (1.3.4, Q) Furniture with anyone
        Log("hotcoffee: Furniture with anyone: %s goes on the furniture by the story partner's path", Describe(placePartner).c_str());
        person = false;
    }
    // the seat the player sits on, before any furniture and with anyone: asked for (hotcoffee pick seat: the club's
    // booth), or the menu's own start of such a scene while he sits and Where is not Here (the owner: the nearest
    // place of any kind; the seat he sits on is the nearest there is)
    const bool seatPicked = g_hcSeatAsk;
    const bool seatAsk = !car && (seatPicked || g_hcWhere != 0);
    g_hcSeatAsk = false;
    bool onSeat = false;
    float seatFloor = 0.0f;
    if (!fromCuddle && seatAsk && HcSeatScene(sc)) {
        Vec3f at;
        float hd = 0.0f;
        std::string what;
        if (HcSeatOrigin(sc.edgeY, at, hd, seatFloor, what)) {
            g_pairOrigin = {true, at, hd};
            g_hcLift = {};   // nobody raised, moved by us or held
            onSeat = true;
            g_hcOnSeat = true;
            Log("hotcoffee: plays on %s (origin %.2f %.2f %.2f, heading %.0f)", what.c_str(), at.x, at.y, at.z, hd);
            g_hcPlacedWhat = what;
        } else if (seatPicked) {
            Log("hotcoffee: %s was asked for the seat the player sits on, but he does not sit: played as Where says", sc.name.c_str());
        }
    }
    if (car) Log("hotcoffee: %s in the car (vehicle %s): each from their own seat, nobody moved", sc.name.c_str(), HandleText(g_hc.veh).c_str());
    else if (onSeat) {}
    else if (fromCuddle) Log("hotcoffee: %s from the cuddle: the pair as they are", sc.name.c_str());
    else if (g_hcWhere != 0 && sc.floor && !sc.wall) Log("hotcoffee: %s stands: played here, on the floor (not on the furniture)", sc.name.c_str());
    else if (g_hcWhere != 0 && person && !sc.wall) {   // (V2) a wall scene says its own below
        Log("hotcoffee: the partner is a person, not a story character: played here, not on the furniture (unsafe)");
        Status("Hot coffee: with someone from the street the scene plays where you stand, not on furniture");
    }
    if (!car && !onSeat && !fromCuddle && g_hcWhere != 0 && !sc.floor && !person) {
        Vec3f at;
        float hd = 0.0f;
        std::string what;
        HcEdgePick pick;
        bool placed = sc.edge ? HcPlaceEdge(g_hcWhere, g_hcFlip, HcEdgeBuilds(sc), sc.edgeClear, at, hd, what, pick)
                              : HcPlaceOrigin(g_hcWhere, g_hcFlip, at, hd, what);
        g_hcEdgeRise = placed && sc.edge ? pick.rise : 0.0f;
        if (placed && sc.edge) {
            const std::vector<HcEdgeBuildAt> bs = HcEdgeBuilds(sc);
            Log("hotcoffee: edge build: the furniture's surface is %.2f m over its floor; the build for a top of %.2f m plays (%d of %zu), "
                "%+.1f cm apart%s", pick.rise, bs[static_cast<std::size_t>(pick.index)].top, pick.index + 1, bs.size(), 100.0f * pick.diff,
                pick.outside ? ", OUTSIDE the builds' range" : "");
            if (pick.lift != 0.0f)
                Log("hotcoffee: edge build: the pair raised %+.1f cm to split the difference (the body on the furniture sinks or floats "
                    "%.1f cm, the one on the floor %.1f cm)", 100.0f * pick.lift, 100.0f * std::fabs(pick.diff - pick.lift),
                    100.0f * std::fabs(pick.lift));
        }
        if (placed && sc.edge && pick.index > 0) {
            // another build of the position, for this furniture's height (the scene's own was patched in HcStartNow)
            AnimUnpatch();
            for (const std::string& p : HcEdgePatches(sc, pick.index)) AnimPatch(p);
        }
        if (placed) {
            g_pairOrigin = {true, at, hd};
            g_hcLift = {};
            // lying on it: raised to its surface; an edge scene: on the floor in front of it, put and held there
            g_hcLift.want = sc.edge || g_placeRise > 0.05f;
            g_hcLift.dz = sc.edge ? 0.0f : g_placeRise;
            HcLiftUp(at);
            Log("hotcoffee: plays %s %s (origin %.2f %.2f %.2f, heading %.0f)", sc.edge ? "at the edge of" : "on", what.c_str(),
                at.x, at.y, at.z, hd);
            g_hcPlacedWhat = (sc.edge ? "the edge of " : "") + what;
        } else {
            if (!PropNamesReady())
                Status("Hot coffee: the furniture names are not ready (setup makes prop_names.tsv after the install): playing here");
            else
                Status("Hot coffee: no %s on this floor within %.0f m: playing here",
                       g_hcWhere == 4 ? "bed, sofa or bench" : kHcWhere[g_hcWhere].c_str() + 8, kPlaceRadius);
        }
    }
    if (!car && !onSeat && !fromCuddle && sc.wall) {
        // (1.3.4) against a wall: the pair put on the origin the search found, as an edge scene's are (HcLiftUp: on the
        // floor, held there, let go where they are). The story partner is moved, a person only with Furniture with anyone
        // on (V2: as for furniture), never one just out of the last scene (the 20 s rule), and the scene is refused where
        // there is no wall. (the review) WallBegin refuses these before anyone is undressed; here again for a start that
        // came another way, and whoever was undressed for it dressed again at once
        if (person && !HcPersonAtWall(g_hcMadeFurniture, car)) {
            Log("hotcoffee: %s: not started (against a wall only with your story partner, or a person with Furniture with anyone on)", sc.name.c_str());
            Status("%s", kHcWallPersonRefused);
            HcDressAgain("the wall scene was not started");
            return false;
        }
        if (person) Log("hotcoffee: Furniture with anyone: %s is put at the wall by the story partner's path", Describe(placePartner).c_str());
        if (placePartner.first && JustOutLeft(placePartner)) {
            Log("hotcoffee: %s: not started (the partner is just out of the last scene: %lu s to go)", sc.name.c_str(), (JustOutLeft(placePartner) + 999) / 1000);
            Status("Hot coffee: your partner just got up from the last scene: try again in %lu s", (JustOutLeft(placePartner) + 999) / 1000);
            HcDressAgain("the wall scene was not started");
            return false;
        }
        WallPlan plan;
        std::string why;
        if (!WallPlanFor(sc, plan, why)) {
            Log("hotcoffee: %s: not started (no wall: %s)", sc.name.c_str(), why.c_str());
            Status("%s", "No wall close enough: stand within two steps of one");
            HcDressAgain("the wall scene was not started");
            return false;
        }
        g_pairOrigin = {true, plan.origin, plan.heading};
        g_hcLift = {};
        g_hcLift.want = true;   // on the floor in front of the wall: put and held there, nothing raised
        g_hcLift.dz = 0.0f;
        HcLiftUp(plan.origin);
        Log("hotcoffee: plays %s against a wall %.2f m away (origin %.2f %.2f %.2f, heading %.0f)", sc.name.c_str(), plan.dist, plan.origin.x,
            plan.origin.y, plan.origin.z, plan.heading);
    }
    {
        // a story partner stops what the game has them doing before the scene's first clip (a person in the street
        // already does: HoldStill). 2026-12-11 in the apartment: the game pulled Jason off 5 times in the scene's first
        // seconds, finishing what it had him doing, then let him be.
        bool story = false;
        PedKey pt = Partner(story);
        if (car) pt = {0, 0};   // in a car: never cleared (it can take her out of her seat) nor moved
        if (story && pt.first && !fromCuddle) {   // from a cuddle she is in our clip already
            std::uint64_t r[4] = {};
            Call("CLEAR_PED_TASKS", {pt.first, pt.second, 0, 0}, r);
        }
        // played here (not on furniture, which moves both first: HcLiftUp) with the partner off: moved to the player
        // first, before any clip. The clip's own start alone dragged her across while the game was still walking her
        // somewhere, it pulled her off again, and the game froze as the scene stopped (2026-12-12 22:08, Lucia 5 m off,
        // a GPU device removed after; the earlier freezes too were a ped moved by our clip and the game at once).
        Vec3f me, them;
        float h1 = 0, h2 = 0;
        if (pt.first && !fromCuddle && (!g_pairOrigin.on || onSeat) && PosOf(PlayerPed(), me, h1) && PosOf(pt, them, h2)) {
            // on the seat the player sits on: she goes to the origin, on the floor in front of him (a standing root)
            if (onSeat) me = {g_pairOrigin.pos.x, g_pairOrigin.pos.y, seatFloor + 1.0f};
            float d = std::sqrt((me.x - them.x) * (me.x - them.x) + (me.y - them.y) * (me.y - them.y) + (me.z - them.z) * (me.z - them.z));
            if (d > 1.5f && JustOutLeft(pt)) {
                // just out of the last scene: not moved yet, and not played from there (its clip would drag them)
                Log("hotcoffee: the partner is %.1f m off and just out of the last scene: not started (%lu s to go)", d,
                    (JustOutLeft(pt) + 999) / 1000);
                Status("Hot coffee: your partner just got up from the last scene: try again in %lu s", (JustOutLeft(pt) + 999) / 1000);
                g_pairOrigin.on = false;
                return false;
            }
            if (d > 1.5f && onSeat) {
                std::uint64_t r[4] = {};
                Call("CLEAR_PED_TASKS", {pt.first, pt.second, 0, 0}, r);
                MoveTo(pt, me, g_pairOrigin.heading);
                Log("hotcoffee: the partner was %.1f m off the seat's front: put there before the scene's clip", d);
            } else if (d > 1.5f) {
                std::uint64_t r[4] = {};
                Call("CLEAR_PED_TASKS", {pt.first, pt.second, 0, 0}, r);
                BringTo(pt, 0.8f);
                Log("hotcoffee: the partner was %.1f m off: brought to you before the scene's clip", d);
            }
        }
    }
    {
        // where the pair plays from (as PlayPair takes it): a swap to another position keeps it
        Vec3f at;
        float h = 0.0f;
        if (g_pairOrigin.on) at = g_pairOrigin.pos, h = g_pairOrigin.heading;
        else PosOf(PlayerPed(), at, h);
        g_hc.origin = at, g_hc.originH = h;
    }
    bool enter = cinematic && g_cinClips && sc.stage[kStageEnter].ok();   // the enter clip first (core_cinema.inl), else the loop
    if (!(enter ? HcPlayStage(sc.stage[kStageEnter], 0.3f) : HcPlay(0.0f, 0.4f))) {
        g_pairOrigin.on = false;
        HcLiftDown();
        bool story = false;
        if (g_partnerPin.first && !Partner(story).first) {   // (1.3.3) the pinned partner left mid-start: never another
            Log("hotcoffee: %s: not started (the partner left during the start)", sc.name.c_str());
            HcDressAgain("the partner left during the start");   // whoever was undressed for it, at once
        }
        Status("Hot coffee: the pair did not start");
        return false;
    }
    g_hc.on = true;
    if (car) CarCamBegin(g_hc.veh);   // the cabin camera (core_cars.inl): C cycles its three views and the free one
    {
        // a person (not a story character) keeps still through it and gets their reactions back at the end
        bool story = false;
        PedKey partner = Partner(story);
        g_hc.partner = partner;
        if (!story && partner.first) {
            if (g_npcPartner.first && !(g_npcPartner == partner)) ReleaseNpcPartner();
            g_npcPartner = partner;
        }
        if (story) HcCalm(partner);
        Log(kLogScenePartner, Describe(partner).c_str(), ModelOf(partner),
            g_hcNoIk ? "off (bounce test)" : !g_hcScenes[g_hc.scene].ik ? "off (the scene's)" : "as the game has it");
    }
    HcFacesStart();
    HcHdArea(true);
    g_hc.startedAt = g_hc.lastTick = GetTickCount();
    g_hcRbHeld = g_hcFinishAsked = false;   // (Order 42)
    // (1.3.3) the split meters: the player and the partner, the scene's receiver (or from its aim)
    g_hc.split = g_hcSplit;
    if (g_hc.split) {
        const int pch = CharOf(g_hc.partner), mch = CharOf(PlayerPed()), recv = HcReceiverOf(sc), part = g_hcPlayerHer ? 1 : 0;
        meters::Setup(g_hc.ms, 2, recv, part, pch >= 0 ? kCharTitle[pch] : "your partner");
        g_hc.ms.tooEarlyEnds = g_hcTooEarly == 1, g_hc.ms.peaks = g_hcPeaks;
        HcMetersSync();
        const meters::Person &me = g_hc.ms.p[0], &her = g_hc.ms.p[1];
        Log("hotcoffee: meters split: you (%s, part %c, %s), %s (part %c, %s%s)", mch >= 0 ? kCharTitle[mch] : "the player",
            me.part ? 'b' : 'a', me.receives ? "receives" : "gives", her.name.c_str(), her.part ? 'b' : 'a',
            her.receives ? "receives" : "gives", her.canFinish ? ", can finish" : "");
    }
    Log(kLogSceneStarted, sc.name.c_str(), sc.beats.size(),
        g_hc.seconds, g_hc.gameStamina ? "the game's" : "own", g_hc.stamUnits, g_hc.stamMax,
        sc.noShoulders ? "; no over-the-shoulder shots" : "");
    BridgeAppend("bridge_script", "hotcoffee started " + sc.name);   // scripts hear it (the club hides its prompts)
    HcSay("Get the rhythm", {255, 230, 240, 255});
    FinishFxSceneStart();   // (1.3.3) the finish effect's asset asked for now, never waited for
    if (!g_hcLinesAsk.kind.empty() && GetTickCount() - g_hcLinesAsk.at < 30000) {   // (1.3.3) the scripts said who she is
        g_hc.lineKind = g_hcLinesAsk.kind, g_hc.lineName = g_hcLinesAsk.name;
    }
    g_hcLinesAsk = {};
    HcCaption("scene.start", g_hc.partner, true);   // (1.3.3) the partner's first line
    ThreeSceneStarted();   // (1.3.4, O) a third asked for (core_three.inl): she joins when she may (fail closed)
    return true;
}

// The menu's and hotcoffee command's start: with the Cinematic option, a fade first (the scene starts behind it).
void HcStartPlanned(int idx) {
    if (g_hcCinema) CinBegin(idx);
    else HcStartNow(idx, false);
}
void HcStart(int idx) {
    if (WallBegin(idx)) return;   // (1.3.4) a wall scene looks for its wall first, a few probes a frame (WallTick), then starts
    HcStartPlanned(idx);
}

// Y (the game's FRONTEND_RUP; F with vodka's keys): the next position of the same kind, played on from where the pair
// is, the play going on (pleasure, combo, intensity and stamina kept) until the finish or a stop (the owner,
// 2026-12-13: "a way to change scene/position while still going until completion"). Only a position that plays from
// the same place: lying ones among themselves, standing ones among themselves, edge ones with the same edge (nobody is
// moved during a scene: moving a ped in or just out of one froze the game).
bool CinHolds();   // core_cinema.inl
void HcSetLevel(int lvl);

bool HcSwapFits(const HcScene& a, const HcScene& b) {
    if (a.car != b.car) return false;   // the car scenes among themselves (Order 25)
    if (a.carModel != b.carModel) return false;   // and the builds for one car among themselves (Order 30)
    if (a.floor != b.floor || a.edge != b.edge || a.wall != b.wall) return false;   // (1.3.4) wall scenes among themselves: the same wall
    if (a.edge) {
        // the builds each plays at the furniture's measured surface (none measured: their own): the same edge, top
        // and clearance, as nobody is moved during a scene
        const HcEdgeBuildAt x = HcEdgeBuilds(a)[static_cast<std::size_t>(HcEdgePickBuild(HcEdgeBuilds(a), g_hcEdgeRise).index)];
        const HcEdgeBuildAt y = HcEdgeBuilds(b)[static_cast<std::size_t>(HcEdgePickBuild(HcEdgeBuilds(b), g_hcEdgeRise).index)];
        if (std::fabs(x.y + a.edgeClear - y.y - b.edgeClear) > 0.01f || std::fabs(x.top - y.top) > 0.01f) return false;
    }
    return !b.beats.empty();
}

// The position a swap would go to (an index into g_hcScenes, with the entry its single clip is in), or -1: the first
// one in the direction that fits (HcSwapFits) and has its clips. Read-only: HcSwap asks it before a fade is started.
int HcSwapTarget(int dir, const AnimEntry** entry) {
    *entry = nullptr;
    if (!g_hc.on || g_hc.state != 0 || g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size())) return -1;
    const HcScene& cur = g_hcScenes[g_hc.scene];
    const int n = static_cast<int>(g_hcScenes.size());
    for (int k = 1; k < n; ++k) {
        const int idx = ((g_hc.scene + (dir < 0 ? -k : k)) % n + n) % n;
        const HcScene& sc = g_hcScenes[idx];
        if (!HcSwapFits(cur, sc)) continue;
        bool own = !sc.part[0].dict.empty() && !sc.part[1].dict.empty();
        const AnimEntry* e = own ? nullptr : FindEntry(sc.play);
        if (!own && (!e || e->who != 'p')) continue;
        *entry = e;
        return idx;
    }
    return -1;
}

// (1.3.2) The swap itself, at once. HcSwap is what the keys call: it fades round this (core_swapfade.inl).
void HcSwapNow(int dir = 1) {   // (Order 42) dir -1: the position before (the pad's B)
    if (g_hcSeatFrozen) {   // a new clip from the same origin: she is let go; held again once she plays it on the origin
        std::uint64_t r[4] = {};
        if (g_hc.partner.first) Call("FREEZE_ENTITY_POSITION", {g_hc.partner.first, g_hc.partner.second, 0}, r);
        g_hcSeatFrozen = false;
    }
    if (!g_hc.on || g_hc.state != 0 || g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size())) return;
    if (CinHolds()) {   // a Cinematic stage clip plays
        Log(kLogNoSwap, "not now (a Cinematic stage plays)");
        HcSay("NOT NOW", {255, 255, 255, 255});
        return;
    }
    const HcScene& cur = g_hcScenes[g_hc.scene];
    const AnimEntry* e = nullptr;
    const int idx = HcSwapTarget(dir, &e);
    if (idx >= 0) {
        const HcScene& sc = g_hcScenes[idx];
        AnimUnpatch();
        for (const std::string& p : sc.edge ? HcEdgePatches(sc, HcEdgePickBuild(HcEdgeBuilds(sc), g_hcEdgeRise).index) : sc.patches)
            AnimPatch(p);
        HcLoadClips(sc, idx, e);
        if (!g_hc.car && !g_pairOrigin.on) g_pairOrigin = {true, g_hc.origin, g_hc.originH};   // where the scene was played from
        g_hc.lastTick = GetTickCount();
        ++g_hc.swaps;
        if (!HcPlay(0.0f, 0.5f)) {
            HcStop("the next position did not start");
            return;
        }
        Log(kLogSwapped, sc.name.c_str(), g_hc.pleasure, g_hc.level + 1);
        std::string up = sc.name;
        for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        HcSay(up.c_str(), {255, 230, 240, 255});
        return;
    }
    Log(kLogNoSwap, ("none fits here after " + cur.name).c_str());
    HcSay("NO OTHER POSITION HERE", {255, 255, 255, 255});
}

// (1.3.2) A change of position fades through black (the owner, 2026-12-15: "a quick fade ... so going from one position
// to the other isn't just a quick jump"). Only a swap that will happen fades: a refused one (nothing fits, a Cinematic
// stage clip plays, no scene) goes to HcSwapNow at once, whose message shows without a black screen.
// A swap asked during a swap fade waits its turn (core_swapfade.inl: each through its own fade, in order).
bool HcSwapWill(int dir) {
    const AnimEntry* e = nullptr;
    return g_hc.on && g_hc.state == 0 && !CinHolds() && HcSwapTarget(dir, &e) >= 0;
}
void HcSwap(int dir = 1) {
    if (g_hc.on && g_hc.state == 0 && SwapFadeBusy()) SwapFadeRequest(dir);
    else if (HcSwapWill(dir) && SwapFadeWanted()) SwapFadeRequest(dir);
    else HcSwapNow(dir);
}

// The scene's buttons on a pad (core_pad.inl; the keyboard keeps its keys, HcKey): (Order 42) the owner's layout: RB
// held faster (auto play aims one intensity higher; manual: one up, and one down on letting go), LB the camera, X the
// next position, B the one before, Y ends, A finishes (from 10 s on: the next beat; before, "NOT YET"); RT or LT as
// before (stroke, finish at 90 %), the d-pad's up and down the intensity. Moving (the stick, or W A S D with vodka) for
// half a second gets up, as in a cuddle.
void HcPadTick() {
    if (g_hc.state != 0) {
        g_hcRbHeld = false;
        if ((PadPressed(Pad::B) || PadPressed(Pad::A) || PadPressed(Pad::Y)) && PadFire(PadAct::Stop, true)) HcLeave("stopped");
        return;
    }
    if (PadPressed(Pad::RB) && PadFire(PadAct::Level, true)) {
        g_hcRbHeld = true;
        if (g_hc.level < 4) HcSetLevel(g_hc.level + 1);
        g_hcAutoStep = GetTickCount();
    } else if (g_hcRbHeld && !PadDown(Pad::RB)) {
        g_hcRbHeld = false;
        if (!g_hcAuto && g_hc.level > 0) HcSetLevel(g_hc.level - 1);   // auto play steps down by itself
    }
    if (PadRepeat(Pad::Up) && PadFire(PadAct::Up, true)) HcSetLevel(g_hc.level + 1);
    if (PadRepeat(Pad::Down) && PadFire(PadAct::Down, true)) HcSetLevel(g_hc.level - 1);
    if (PadPressed(Pad::LB) && PadFire(PadAct::Camera, true)) CamCycle();
    if (PadPressed(Pad::Left) && PadFire(PadAct::Left, true)) HcToggleAuto();
    if (PadPressed(Pad::X) && PadFire(PadAct::Swap, true) && !ThreeSwapPress(true)) HcSwap();   // (1.3.4) held with a third: next partner
    if (PadPressed(Pad::B) && PadFire(PadAct::Swap, true)) HcSwap(-1);
    if (PadPressed(Pad::A) && PadFire(PadAct::Finish, true)) {
        if (GetTickCount() - g_hc.startedAt < 10000) HcSay("NOT YET", {255, 255, 255, 255});
        else g_hcFinishAsked = true;
    }
    if (PadPressed(Pad::Y) && PadFire(PadAct::Stop, true)) HcLeave("stopped");
    else if (PadMovedAway(500)) HcStop("you moved");
}

// Auto play switched in the scene (the owner, 2026-12-15); the Hot coffee page's option is the same switch, and saved
void HcToggleAuto() {
    g_hcAuto = !g_hcAuto;
    g_hcAutoStep = GetTickCount();
    Log("hotcoffee: Auto play %s (the scene's switch)", g_hcAuto ? "on" : "off: the beats are yours");
    Status("Auto play: %s", g_hcAuto ? "on" : "off");
}

// The partner pulled off by the game (Lucia's idle events at home take her to the room's props, even held: 2026-12-10)
// is brought back and the pair goes on from the same phase. Checked every 0.4 s while the scene plays.
// A scene that undresses them: when the game dresses either of them again while it plays, they are undressed again
// (2026-12-12: the game re-tasked Lucia and dressed her; its request was still in flight when the next scene started, so
// the undress found nothing and she played Cowgirl1 in her workout clothes). Their looks read once a second, at most 4
// undresses a scene.
void HcUndressAgainTick(DWORD now) {
    if (g_hc.scene < 0 || g_hc.scene >= static_cast<int>(g_hcScenes.size()) || !g_hcScenes[g_hc.scene].undress) {
        if (g_hcAgain[0].state == 1 || g_hcAgain[1].state == 1) HcAgainCancel();   // (U2) not polled later against its old start
        return;
    }
    for (int i = 0; i < 2; ++i)   // (1.3.3, J) one in flight: tried once a frame, without waiting
        if (g_hcAgain[i].state == 1 && DressPoll(g_hcAgain[i], now) == 2 && i == 1) HcPartnerBody(g_hcAgain[i].ped);
    if (now - g_hc.undressAt < 1000 || g_hc.redressed >= 4) return;
    g_hc.undressAt = now;
    const PedKey who[2] = {PlayerPed(), g_hc.partner};
    const char* const name[2] = {"player", "partner"};
    for (int i = 0; i < 2; ++i) {
        if (!who[i].first || g_hcAgain[i].state == 1) continue;
        Items look = LookOf(who[i]);
        Body persistent = BodyOf(who[i]);
        bool dressed = false;
        for (std::uint64_t k : look)
            if (HcTakesOff(k, KindOf(k, persistent))) { dressed = true; break; }
        if (!dressed) continue;
        ++g_hc.redressed;
        Log("hotcoffee: the game dressed the %s again during the scene: undressed again", name[i]);
        Items keep;
        if (!HcUndressPlan(who[i], name[i], nullptr, keep) || !DressBegin(g_hcAgain[i], who[i], keep, "Hot coffee")) continue;
        // (1.3.1) her body's details, when the game's dressing took them off: once she is undressed again
        if (DressPoll(g_hcAgain[i], now) == 2 && i == 1) HcPartnerBody(who[i]);
    }
}

// `hcwatch 1` (a debug switch, off): every 100 ms while a scene plays with a person, one log line each time anything
// about her changes: her task status, our clip playing or not, her metres from the origin (0.1 m), her heading against
// the origin's (10 degrees), held or not: the game's rhythm in taking her back (2026-12-14, the club's VIP).
void HcWatchTick(DWORD now) {
    static DWORD last = 0;
    static std::string said;
    if (!g_hcWatch || !g_hc.on || now - last < 100) return;
    last = now;
    const PedKey p = g_hc.partner;
    Vec3f at, ref;
    float h = 0, rh = 0;
    if (!p.first || !PosOf(p, at, h)) return;
    if (g_pairOrigin.on) ref = g_pairOrigin.pos, rh = g_pairOrigin.heading;
    else if (!PosOf(PlayerPed(), ref, rh)) return;
    const float d = std::sqrt((at.x - ref.x) * (at.x - ref.x) + (at.y - ref.y) * (at.y - ref.y));
    bool ours = false;
    for (const PlayingAnimRec& rec : g_playing)
        if (rec.ped == p && rec.dict) ours = PlayingAnim(p, rec.dict, rec.clip);
    float dh = std::fmod(h - rh + 540.0f, 360.0f) - 180.0f;
    char b[160];
    std::snprintf(b, sizeof b, "task %d, ours %s, %.1f m from the origin, heading %+.0f against it%s", AnimStatus(p), ours ? "yes" : "no",
                  std::round(d * 10.0f) / 10.0f, std::round(dh / 10.0f) * 10.0f, g_hcSeatFrozen ? ", held" : "");
    if (said != b) {
        said = b;
        Log("hcwatch %.1f s: %s", (now - g_hc.startedAt) / 1000.0f, b);
    }
}

void HcKeepPartner(DWORD now) {
    static DWORD last = 0;
    static int pulled = 0;
    static std::deque<DWORD> recent;  // the last pulls, to give up a fight the game keeps winning
    if (now - g_hc.startedAt < 1500) pulled = 0, recent.clear();
    if (now - last < 400 || now - g_hc.startedAt < 1500 || g_hc.state != 0) return;
    last = now;
    if (g_hc.car) {
        // (Order 25) in a car: both still in their seats (out of them, the scene ends: never moved); she plays our clip,
        // else it is played again from her seat. Judged by the clip, not by the task's status (a seated person's task
        // is the car's).
        const PedKey me = PlayerPed(), her = g_hc.partner;
        if (!CarSeatIs(g_hc.veh, -1, me)) { HcStop("you left the car"); return; }
        if (!her.first || !CarSeatIs(g_hc.veh, 0, her)) { HcStop("your partner left the car"); return; }
        if (now - g_hcOwnPlayAt < kOwnPlayGrace) return;
        bool ours = false;
        for (const PlayingAnimRec& rec : g_playing)
            if (rec.ped == her && rec.dict) ours = PlayingAnim(her, rec.dict, rec.clip);
        if (ours) return;
        recent.push_back(now);
        while (!recent.empty() && now - recent.front() > 6000) recent.pop_front();
        if (recent.size() >= 8) {
            Log("hotcoffee: the partner's clip in the car stopped %zu times in 6 s: stopped", recent.size());
            recent.clear();
            HcStop("the game keeps calling your partner away");
            return;
        }
        if (++pulled <= 20) Log("hotcoffee: the partner's clip in the car stopped (task %d): played again from her seat (%d)", AnimStatus(her), pulled);
        const float ph = HcReadPhase();
        g_hcPlayWhy = "pull";
        HcPlay(ph < 0.0f ? 0.0f : ph, 0.2f);
        return;
    }
    const PedKey p = g_hc.partner;
    Vec3f at, ref;
    float h = 0, rh = 0;
    if (!p.first || !PosOf(p, at, h)) return;
    if (g_pairOrigin.on) ref = g_pairOrigin.pos;
    else if (!PosOf(PlayerPed(), ref, rh)) return;
    float dx = at.x - ref.x, dy = at.y - ref.y, d = std::sqrt(dx * dx + dy * dy);
    int st = AnimStatus(p);
    // (2026-12-14) A person (not a story character) counts as pulled also when she does not play OUR clip: the game's
    // own clip on her reads as a running task too (the club's VIP dance during a seat scene). Story partners as before.
    const bool person = CharOf(p) < 0;
    bool ours = true;
    if (person && now - g_hcOwnPlayAt >= kOwnPlayGrace) {   // not judged right after a play of our own
        ours = false;
        for (const PlayingAnimRec& rec : g_playing)
            if (rec.ped == p && rec.dict) ours = PlayingAnim(p, rec.dict, rec.clip);
    }
    // the seat scene: once she plays our clip on the origin, she is held where she is (never moved by us)
    if (g_hcOnSeat && !g_hcSeatFrozen && person && ours && (st == 0 || st == 1) && d < kSeatHold) {
        std::uint64_t r[4] = {};
        Call("FREEZE_ENTITY_POSITION", {p.first, p.second, 1}, r);
        g_hcSeatFrozen = true;
        Log("hotcoffee: the partner held in her place on the seat's front (%.2f m from the origin)", d);
    }
    if ((st == 0 || st == 1) && d < 1.5f && ours) return;
    ++pulled;
    {
        // why (for finding what calls the partner away): a scenario of the game's (sitting, idling at a prop)
        std::uint64_t q[4] = {};
        bool scen = Call("IS_PED_USING_ANY_SCENARIO", {p.first, p.second, 0}, q) && (q[0] & 0xFF);
        q[0] = 0;
        bool scenTask = Call("PED_HAS_USE_SCENARIO_TASK", {p.first, p.second}, q) && (q[0] & 0xFF);
        if (pulled <= 20 && (scen || scenTask)) Log("hotcoffee: the partner is at a scenario of the game's (using %d, task %d)", scen, scenTask);
        if (scen) Call("SET_PED_SHOULD_PLAY_IMMEDIATE_SCENARIO_EXIT", {p.first, p.second}, q);
    }
    // the game keeps calling them away (8 times in 6 s): stop cleanly rather than stutter
    recent.push_back(now);
    while (!recent.empty() && now - recent.front() > 6000) recent.pop_front();
    if (recent.size() >= 8) {
        bool storyP = false;
        Partner(storyP);
        Log("hotcoffee: the partner was called away %zu times in 6 s: stopped", recent.size());
        recent.clear();
        HcStop("the game keeps calling your partner away");
        Status("Hot coffee: the game keeps calling %s away (its own events here): send them out first, or play elsewhere",
               storyP ? "your partner" : "them");
        return;
    }
    // Never moved: the scene's clip (anchored to its origin) puts a partner nearby back by itself; one taken farther off
    // ends the scene. Moving them froze the game twice (its 20 s watchdog ended it): 2026-12-11, Jason pulled into
    // the game's own event beside the sofa, moved, frozen and replayed in one tick; 2026-12-12, a man raised onto the
    // bed, pulled off and moved back onto it. The game is placing them when it pulls them; moving them then is unsafe.
    if (d >= 1.5f) {
        bool storyP = false;
        Partner(storyP);
        Log("hotcoffee: the partner was taken off (task %d, %.1f m away): stopped (not moved back: unsafe)", st, d);
        recent.clear();
        HcStop("the game took your partner away");
        Status("Hot coffee: the game took %s away (its own events): start again when they are back", storyP ? "your partner" : "them");
        return;
    }
    if (pulled <= 20) Log("hotcoffee: the partner was pulled off (task %d, %.1f m away%s): brought back (%d) by the clip alone", st, d,
                          ours ? "" : ", not playing our clip", pulled);
    float ph = HcReadPhase();
    g_hcPlayWhy = "pull";
    HcPlay(ph < 0.0f ? 0.0f : ph, 0.2f);
    if (pulled <= 20) Log("hotcoffee: the pair plays on (phase %.2f)", ph);
}

// The watch (`hcwatch 1`): the phase's speed once a second, as a level rate (1.0: the clip's own speed)
void HcSpeedTick(DWORD now) {
    static DWORD said = 0, sAt = 0;
    static float sPh = -1.0f;
    if (!g_hcWatch || !g_hc.on || g_hc.state != 0) { sPh = -1.0f; return; }
    if (now - said < 1000) return;
    const float ph = HcReadPhase();
    if (sPh >= 0.0f && ph >= 0.0f && now > sAt) {
        float d = ph - sPh;
        if (d < 0.0f) d += 1.0f;   // one wrap at most between two reads
        Log("hcwatch %.1f s: speed %.2f (level %d: %.2f)", (now - g_hc.startedAt) / 1000.0f, d * g_hc.seconds / ((now - sAt) / 1000.0f),
            g_hc.level, kHcRate[g_hc.level]);
    }
    sPh = ph, sAt = now, said = now;
}

void HcSetLevel(int lvl) {
    lvl = std::max(0, std::min(4, lvl));
    if (lvl == g_hc.level) return;
    float ph = HcReadPhase();
    g_hc.level = lvl;
    g_hcPlayWhy = "level";
    HcPlay(ph < 0.0f ? 0.0f : ph, 0.35f);   // the same pose at the same phase: a longer blend is a smooth speed change
}

// seconds from phase ph to the nearest beat (signed: < 0 the beat is ahead), and its serial number
float HcNearest(float ph, long long& serial) {
    const std::vector<float>& b = g_hcScenes[g_hc.scene].beats;
    int n = static_cast<int>(b.size());
    float bestD = 10.0f;
    serial = -1;
    for (int dl = -1; dl <= 1; ++dl)
        for (int k = 0; k < n; ++k) {
            float d = (ph - (b[k] + static_cast<float>(dl))) * g_hc.seconds / kHcRate[g_hc.level];
            if (std::fabs(d) < std::fabs(bestD)) {
                bestD = d;
                serial = (g_hc.loop + dl) * n + k;
            }
        }
    return bestD;
}

// The beats around phase ph: seconds since the last one (<= 0) and to the next one (>= 0).
void HcBeatsAround(float ph, float& tPrev, float& tNext) {
    const std::vector<float>& b = g_hcScenes[g_hc.scene].beats;
    tPrev = -10.0f;
    tNext = 10.0f;
    for (int dl = -1; dl <= 1; ++dl)
        for (float bk : b) {
            float t = (bk + static_cast<float>(dl) - ph) * g_hc.seconds / kHcRate[g_hc.level];
            if (t <= 0.0f && t > tPrev) tPrev = t;
            if (t > 0.0f && t < tNext) tNext = t;
        }
}

// The needle: 0 at a beat, going round to 1 at the next.
float HcTurn() {
    float tp, tn;
    HcBeatsAround(g_hc.phase, tp, tn);
    float span = tn - tp;
    return span > 0.01f ? -tp / span : 0.0f;
}

// A release (or a key tap): held = how long the wind-up was, in seconds.
void HcStroke(float held) {
    long long serial;
    float d = HcNearest(g_hc.phase, serial);
    float good = HcGood(g_hc.level);
    if (std::fabs(d) <= good && serial != g_hc.hitBeat && serial > g_hc.judged - 1) {
        bool perfect = std::fabs(d) <= kHcPerfect;
        float tp, tn;
        HcBeatsAround(g_hc.phase, tp, tn);
        float interval = std::max(0.2f, tn - tp);
        float wind = std::max(0.35f, std::min(1.0f, held / (0.45f * interval)));  // a full pull-back counts in full
        // slow scenes (GTA VI's own loops: one beat in two to five seconds) gain as much a second as the GTA V ones
        // (a beat about every 0.7 s): a stroke counts for the time since the last beat
        float pace = std::max(1.0f, interval / 0.7f);
        float gain = meters::StrokeGain(g_hc.level, perfect, g_hc.combo, wind, pace);
        if (g_hc.split) {   // (1.3.3) to every receiver by their factor, a quarter to the one who gives
            meters::Stroke(g_hc.ms, gain, g_hc.level, g_hcAuto, true);
            HcMetersSync();
            if (g_hcMetersTrace)
                Log("meters: stroke %.2f (intensity %d%s): you %.1f, %s %.1f", gain, g_hc.level + 1, perfect ? ", perfect" : "",
                    g_hc.ms.p[0].meter, g_hc.ms.p[1].name.c_str(), g_hc.ms.p[1].meter);
        } else {
            HcPleasureSet(std::min(100.0f, g_hc.pleasure + gain));
        }
        if (!g_hc.peakSaid && g_hc.pleasure >= 85.0f) {   // (1.3.3) near the (lead partner's) peak: once a scene
            g_hc.peakSaid = true;
            HcCaption("scene.peak", g_hc.partner);
        }
        g_hc.combo++;
        g_hc.best = std::max(g_hc.best, g_hc.combo);
        g_hc.hits++;
        g_hc.hitBeat = serial;
        g_hc.judged = std::max(g_hc.judged, serial);
        g_hc.flashAt = GetTickCount();
        HcFaceHit(GetTickCount());
        HcVoiceHit(GetTickCount());
        if (wind < 0.7f) HcSay("SHORT", {255, 210, 230, 255});
        else HcSay(perfect ? "PERFECT" : "GOOD", perfect ? hcv::ui::Color{255, 110, 190, 255} : hcv::ui::Color{255, 215, 232, 255});
    } else {
        if (g_hc.split) meters::Lose(g_hc.ms, meters::g_cfg.miss), HcMetersSync();
        else HcPleasureSet(std::max(0.0f, g_hc.pleasure - 3.0f));
        g_hc.combo = 0;
        g_hc.misses++;
        HcSay(d < 0 ? "TOO EARLY" : "TOO LATE", {190, 200, 255, 255});
    }
}

// The scene's own finish (the ending clip with Cinematic, else the finish entry): one meter's finish, or split meters
// when everyone who can has finished
void HcFinishScene() {
    g_hc.state = 1;
    g_hc.endAt = GetTickCount();
    g_hc.flashAt = g_hc.endAt;
    HcSay("FINISHED", {255, 90, 170, 255});
    if (!g_hc.split) HcFaceFinish(g_hc.endAt);   // split: each one's finish face played at their own finish
    if (!g_hc.split)   // (1.3.3) the player's line (split: each one's at their own finish, HcMetersEvents)
        HcCaption(IsMale(PlayerPed()) ? "scene.finish.him" : "scene.finish.her", PlayerPed(), true);
    FinishFxAtFinish(g_hc.endAt, PlayerPed(), g_hc.partner, !g_hc.split, true);   // (1.3.3) core_finishfx.inl: split: the wet look only
    if (CinEnding(g_hcScenes[g_hc.scene])) {   // the scene's own ending clip (core_cinema.inl)
        Log("hotcoffee: finished (hits %d, misses %d, best combo %d, %.0f s): the ending plays", g_hc.hits, g_hc.misses,
            g_hc.best, (g_hc.endAt - g_hc.startedAt) / 1000.0);
        return;
    }
    // the scene's finish (e.g. GTA V's ending: the last thrusts, a stop, the two step apart) starts at once
    // as the entry places its pair (not the Animations menu's placement), blended in over 0.6 s (the loop and
    // the finish differ: GTA V re-grips there), at the rate that gives the patch's source its own speed
    const HcScene& sc = g_hcScenes[g_hc.scene];
    if (!sc.finish.empty())
        if (const AnimEntry* e = FindEntry(sc.finish)) {
            if (e->who == 'p') {
                AnimOpts o;
                o.loop = e->loop;  // a one-shot holds its last frame
                o.rate = sc.finishSeconds > 0.0f && e->secs > 0.0f ? e->secs / sc.finishSeconds : 1.0f;
                o.blendIn = 0.6f;
                o.blendOut = 0.4f;
                int place = e->place == 's' ? 1 : e->place == 'o' ? 2 : 0;
                PlayPair(NameHash(e->dict), NameHash(e->clip), NameHash(e->dict2), NameHash(e->clip2), o, place, 0.5f);
            } else {
                PlayEntry(*e);
            }
        }
    Log("hotcoffee: finished (hits %d, misses %d, best combo %d, %.0f s)", g_hc.hits, g_hc.misses, g_hc.best,
        (g_hc.endAt - g_hc.startedAt) / 1000.0);
}

// (1.3.3) Each finish of the split meters: its log line, the person's finish face and long sound, the call; the player's
// too-early pause
void HcMetersEvents(const std::vector<meters::Event>& events) {
    const DWORD now = GetTickCount();
    for (const meters::Event& e : events) {
        if (e.who < 0 || e.who >= g_hc.ms.n) continue;
        const meters::Person& q = g_hc.ms.p[e.who];
        static const char* const kNth[] = {"1st", "2nd", "3rd"};
        const char* nth = kNth[std::clamp(q.finishes - 1, 0, 2)];
        if (q.self) {
            if (e.together)
                Log("hotcoffee: you finished (%s, %.0f s): together with %s (%.1f s apart)", e.how, g_hc.ms.t,
                    g_hc.ms.p[e.with].name.c_str(), e.apart);
            else
                Log("hotcoffee: you finished (%s, %.0f s)", e.how, g_hc.ms.t);
        } else {
            Log("hotcoffee: %s finished (%s, %s, %.1f s)%s", q.name.c_str(), nth, std::strcmp(e.how, "peak") == 0 ? "peak at 100 %" : "on your press",
                g_hc.ms.t, e.together ? ": together with you" : "");
        }
        // the finish face and the long sound of the one who finished (the player's face is [0], the partner's [1])
        const PedKey finisher = q.self ? PlayerPed() : g_hc.partner;   // (1.3.3) his own finish: the finish effect's pulses
        if (FinishFxIsHim(finisher)) FinishFxAtFinish(now, finisher, PedKey{}, true, false);
        HcFace& f = g_hcFaces[q.self ? 0 : 1];
        if (f.ch >= 0) HcFacePlay(f, kFaceFinish[f.ch], true, now);
        HcVoice(f, now, 3);
        HcSay(e.together ? "TOGETHER" : q.self ? "YOU FINISHED" : (q.name + " FINISHED").c_str(), {255, 90, 170, 255});
        // (1.3.3) the line: Together from the partner (and the game's cheer when her voice has it), else the one who
        // finished; the player's too-early line below
        static DWORD togetherSaid = 0;   // a Together is two events (one each): one line for it
        if (e.together) {
            if (now - togetherSaid > 1500) {
                togetherSaid = now;
                HcCaption("scene.together", g_hc.partner, true);
                VoiceLine(g_hc.partner, "cheer", "together");
            }
        } else if (!(q.self && g_hc.ms.pause)) {
            HcCaption(IsMale(finisher) ? "scene.finish.him" : "scene.finish.her", finisher, true);
        }
        if (q.self && g_hc.ms.pause) {
            std::string waiting;
            for (int i = 1; i < g_hc.ms.n; ++i)
                if (g_hc.ms.p[i].canFinish && g_hc.ms.p[i].finishes == 0) {
                    char b[64];
                    std::snprintf(b, sizeof b, "%s%s %.0f %%, not finished", waiting.empty() ? "" : ", ", g_hc.ms.p[i].name.c_str(),
                                  g_hc.ms.p[i].meter);
                    waiting += b;
                }
            Log("hotcoffee: you finished too early (%s): a %.0f s pause", waiting.c_str(), meters::g_cfg.pauseS);
            HcCaption("scene.tooearly", PlayerPed(), true);   // (1.3.3) the player's line
            HcSay("TOO EARLY - CATCH YOUR BREATH", {190, 200, 255, 255});
            HcSetLevel(0);
        }
    }
}

void HcFinish() {
    long long serial;
    float d = HcNearest(g_hc.phase, serial);
    if (g_hc.split) {   // (1.3.3) the Finish press: everyone ready finishes on the beat
        g_hc.ms.t = (GetTickCount() - g_hc.startedAt) / 1000.0f;
        std::vector<meters::Event> events;
        const meters::Press r = meters::FinishPress(g_hc.ms, std::fabs(d) <= HcGood(g_hc.level) + 0.03f, events);
        HcMetersSync();
        if (r == meters::Press::TooSoon || r == meters::Press::NotYet) {
            if (r == meters::Press::NotYet) g_hc.combo = 0;
            HcSay("NOT YET", {190, 200, 255, 255});
        } else if (r == meters::Press::Missed) {
            g_hc.combo = 0;
            HcSay("MISSED THE MOMENT", {190, 200, 255, 255});
        } else {
            HcMetersEvents(events);
            if (g_hc.ms.ended) HcFinishScene();
        }
        return;
    }
    if (g_hc.pleasure >= 90.0f && std::fabs(d) <= HcGood(g_hc.level) + 0.03f) {
        HcFinishScene();
    } else if (g_hc.pleasure < 90.0f) {
        HcPleasureSet(std::max(0.0f, g_hc.pleasure - 12.0f));
        g_hc.combo = 0;
        HcSay("NOT YET", {190, 200, 255, 255});
    } else {
        HcPleasureSet(std::max(0.0f, g_hc.pleasure - 8.0f));
        g_hc.combo = 0;
        HcSay("MISSED THE MOMENT", {190, 200, 255, 255});
    }
}

// Keys while a scene runs (all keys are taken: the game's controls are blocked too). The beat is the game's A (the
// runner's keys for it, numpad 5) or the left mouse button: a full stroke at once.
bool HcKey(std::uint32_t vk, int down) {
    if (vk == 0x21 || vk == 0x6D || vk == 0x22 || vk == 0x6B) {  // Page Up / numpad -: nearer; Page Down / numpad +: farther
        g_camZoomKey = !down ? 0 : (vk == 0x21 || vk == 0x6D) ? -1 : 1;
        return true;
    }
    if (vk == 0x24 && down) { CamResetFree(); return true; }  // Home: the free camera back to its start
    // The scene's keys: the runner's for the pad's buttons (core_pad.inl, bindings.ini: A Shift / Enter, B R /
    // Backspace, X Space / X, Y F, the d-pad the arrows), and the mod's own (numpad, C, E, Esc) unless the runner gives
    // that key a pad button (PadOwnKey, 1.3.1). A fresh press only, but for the intensity (the window's repeat steps it
    // while held).
    if (!down) return true;
    const bool fresh = g_rawFresh;
    auto own = [vk](std::uint32_t k) { return vk == k && PadOwnKey(vk); };
    const bool stop = PadIsKey(Pad::B, vk) || own(0x60) || own(0x67) || own(0x1B);
    if (g_hc.state != 0) {
        if (fresh && (stop || PadIsKey(Pad::A, vk)) && PadFire(PadAct::Stop, false)) HcLeave("stopped");
        return true;
    }
    if (fresh && stop) {
        if (PadFire(PadAct::Stop, false)) HcLeave("stopped");
    } else if (PadIsKey(Pad::Up, vk) || own(0x68)) {
        if (PadFire(PadAct::Up, false)) HcSetLevel(g_hc.level + 1);
    } else if (PadIsKey(Pad::Down, vk) || own(0x62)) {
        if (PadFire(PadAct::Down, false)) HcSetLevel(g_hc.level - 1);
    } else if (!fresh && PadIsKey(Pad::Y, vk)) {
        ThreeSwapRepeat();                                                     // (1.3.4) the swap key held (a third waits)
    } else if (!fresh) {
        // the window's repeat of a held key: nothing more
    } else if (PadIsKey(Pad::Left, vk)) {
        if (PadFire(PadAct::Left, false)) HcToggleAuto();                      // Auto play on / off (the d-pad's left)
    } else if (PadIsKey(Pad::A, vk) || own(0x65)) {
        HcStroke(10.0f);                                                       // a beat (numpad 5 too)
    } else if (PadIsKey(Pad::X, vk) || own(0x43)) {
        if (PadFire(PadAct::Camera, false)) CamCycle();                        // the next camera view (C too)
    } else if (PadIsKey(Pad::Y, vk)) {
        if (PadFire(PadAct::Swap, false) && !ThreeSwapPress(false)) HcSwap();  // the next position (held with a third: next partner)
    } else if (own(0x69) || own(0x45)) {
        if (PadFire(PadAct::Finish, false)) HcFinish();                        // numpad 9, E
    }
    return true;
}

// The beat and the finish: the game's A or RT, and LT (core_pad.inl: Shift / Enter, the left mouse button and the
// right one with vodka's keys; a pad's buttons), and the mouse itself while the game window has the focus (runners
// without the stand-in pad). One press however many of them carry it: the stroke is the edge of them together.
// (INPUT_SCRIPT_RT / _LT, read before, never fire: a pad could not play.)
void HcReadButtons(bool& rt, bool& lt) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool fg = pid == GetCurrentProcessId();
    rt = PadDown(Pad::RT) || (fg && (GetAsyncKeyState(VK_LBUTTON) & 0x8000));   // (Order 42) A finishes now
    lt = PadDown(Pad::LT) || (fg && (GetAsyncKeyState(VK_RBUTTON) & 0x8000));
}

// Taps (2026-12-08 playtest: holding and releasing was too hard at this speed): the press is judged. Left mouse (RT,
// Space) strokes, right mouse (LT) finishes.
void HcButtons(DWORD now) {
    bool rt = false, lt = false;
    HcReadButtons(rt, lt);
    if (rt && !g_hc.holding) HcStroke(10.0f);  // a press: a full stroke
    if (lt && !g_hc.ltDown) HcFinish();
    g_hc.holding = rt;
    g_hc.ltDown = lt;
    (void)now;
}

// Stamina: the player's in-game stamina if the game gives it, else the game's own meter.
bool HcReadStamina(float& cur, float& max) {
    PedKey me = PlayerPed();
    std::uint64_t r[4] = {}, m[4] = {};
    if (!Call("_GET_PED_STAMINA", {me.first, me.second}, r) || !Call("_GET_PED_MAX_STAMINA", {me.first, me.second}, m)) return false;
    cur = hcv_u2f(r[0]);
    max = hcv_u2f(m[0]);
    return max > 1.0f && max < 10000.0f && cur >= -1.0f && cur <= max + 1.0f;
}

void HcStamina(float dt) {
    float cur = 0, max = 0;
    if (g_hc.gameStamina && HcReadStamina(cur, max)) {
        g_hc.stamMax = max;
        const float su = kHcStaminaUnits[g_hc.level];
        g_hc.stamUnits = std::max(0.0f, std::min(max, g_hc.stamUnits + su * dt));
        float change = g_hc.stamUnits - cur;
        if (std::fabs(change) > 0.05f) {
            PedKey me = PlayerPed();
            std::uint64_t r[4] = {};
            Call("_CHANGE_PED_STAMINA", {me.first, me.second, hcv_f2u(change)}, r);
        }
        g_hc.stamina = 100.0f * g_hc.stamUnits / max;
        return;
    }
    g_hc.gameStamina = false;
    const float sr = kHcStamina[g_hc.level];
    g_hc.stamina = std::max(0.0f, std::min(100.0f, g_hc.stamina + sr * dt));
}

int g_hcTicks = 0;  // ticks counted for hcstate
double g_hcDrawMs = 0.0, g_hcDrawMax = 0.0;  // HcDraw's time since the last hcstate (sum, longest)
int g_hcDraws = 0;

void HcState() {
    long long serial = -1;
    float d = g_hc.on ? HcNearest(g_hc.phase, serial) : 0.0f;
    Log("hcstate: on %d state %d level %d phase %.3f loop %lld nearest beat %lld at %+.3f s, pleasure %.1f stamina %.0f, "
        "hits %d misses %d, judged %lld, ticks since last %d, HUD %.2f ms a frame (longest %.2f)", g_hc.on ? 1 : 0, g_hc.state,
        g_hc.level + 1, g_hc.phase, g_hc.loop, serial, d, g_hc.pleasure, g_hc.stamina, g_hc.hits, g_hc.misses, g_hc.judged,
        g_hcTicks, g_hcDraws ? g_hcDrawMs / g_hcDraws : 0.0, g_hcDrawMax);
    g_hcTicks = 0;
    g_hcDrawMs = g_hcDrawMax = 0.0;
    g_hcDraws = 0;
}

void HcTick() {
    if (!g_hc.on) return;
    if (g_hcNoIk || !g_hcScenes[g_hc.scene].ik) HcSetIk(false);
    else if (g_hcIkOff) HcSetIk(true);
    ++g_hcTicks;
    DWORD now = GetTickCount();
    float dt = std::min(0.25f, (now - g_hc.lastTick) / 1000.0f);
    g_hc.lastTick = now;
    if (CinHolds()) {  // a stage's own clip plays (core_cinema.inl): faces only
        HcFaceTick(now);
        return;
    }
    if (g_hc.state != 0) {
        if (g_hc.state == 1) HcFaceTick(now);
        // (1.3.4, the lead's Z) the finish's 3.5 s watched too: the game dressed the player 0.5 s after his finish outside
        // Jack of Hearts (twice, 2026-12-16) and he stood dressed through the pulses; undressed again as in the scene (4 at most)
        HcUndressAgainTick(now);
        if (CinOwnsEnd()) return;  // the Cinematic flow ends it (core_cinema.inl)
        // after the end: the win shows for a while, then the pair stops (or plays the scene's finish entry)
        if (now - g_hc.endAt > 3500) {
            if (g_hc.state == 1 && !g_hcScenes[g_hc.scene].finish.empty()) {
                // the finish plays on (it holds its last frame; moving ends it as any animation)
                HcHdArea(false);
                if (g_hcIkOff) HcSetIk(true);
                if (g_hc.car) CarCamEnd();
                g_hc.on = false;
                g_pairOrigin.on = false;
                HcLiftDown();
                HcUncalm();
                Log(kLogEnded, "finished", g_hc.pleasure, g_hc.hits,
                    g_hc.misses, g_hc.best, HcMetersEndText().c_str());
                HcDressAgain("finished");
                Status("Hot coffee: finished");
                HcTellScripts("finished");
                HcAfterglow();
            } else {
                bool won = g_hc.state == 1;
                HcStop(won ? "finished" : "the mood is gone");
                if (won) HcAfterglow();
            }
        }
        return;
    }
    float ph = HcReadPhase();
    if (ph < 0.0f) {
        if (now - g_hc.startedAt > 2000) HcStop("the animation stopped");
        return;
    }
    if (ph < g_hc.phase - 0.5f) g_hc.loop++;
    g_hc.phase = ph;
    HcWatchTick(now);
    HcSpeedTick(now);
    HcKeepPartner(now);
    HcUndressAgainTick(now);
    HcButtons(now);
    HcPadTick();
    if (!g_hc.on) return;   // B, or moving, stopped it
    HcFaceTick(now);
    if (g_hc.split) meters::Advance(g_hc.ms, (now - g_hc.startedAt) / 1000.0f);
    if (g_hcAuto) {
        // auto play: a stroke on every beat; the intensity builds with the pleasure (intensity 2 at the start, 5 from
        // about 66 %), one step every 3.5 s at most, held while stamina is low and stepped down when it runs out;
        // the finish once it can
        long long serial;
        float d = HcNearest(ph, serial);
        const bool press = HcAutoWantsFinish();   // (1.3.3) split or one meter: above
        if (std::fabs(d) < 0.03f && serial != g_hc.hitBeat) {
            if (press) HcFinish();
            else HcStroke(10.0f);
        }
        int want = std::min(4, 1 + static_cast<int>(g_hc.pleasure / 22.0f) + (g_hcRbHeld ? 1 : 0));
        if (g_hc.stamina < 25.0f) want = std::min(want, g_hc.level - 1);
        else if (g_hc.stamina < 45.0f) want = std::min(want, g_hc.level);
        want = std::max(0, want);
        if (want != g_hc.level && now - g_hcAutoStep > 3500) {
            g_hcAutoStep = now;
            HcSetLevel(g_hc.level + (want > g_hc.level ? 1 : -1));
        }
    } else if (g_hcFinishAsked) {   // (Order 42) the pad's A in manual play: the next beat finishes
        long long serial;
        const float d = HcNearest(ph, serial);
        if (g_hc.split) {   // (1.3.3) forced only with the option (padforce); else the plain Finish press, once
            if (g_hcPadForce) {
                const int lead = meters::Lead(g_hc.ms);
                if (lead >= 0) g_hc.ms.p[lead].meter = std::max(g_hc.ms.p[lead].meter, meters::g_cfg.ready);
                if (g_hc.ms.p[0].canFinish) g_hc.ms.p[0].meter = std::max(g_hc.ms.p[0].meter, meters::g_cfg.ready);
                g_hc.forced = true;
                if (std::fabs(d) < 0.03f && serial != g_hc.hitBeat) HcFinish();
            } else {
                g_hcFinishAsked = false;
                HcFinish();
            }
        } else {
            HcPleasureSet(std::max(g_hc.pleasure, 90.0f));
            if (std::fabs(d) < 0.03f && serial != g_hc.hitBeat) HcFinish();
        }
    }
    // beats let pass: decided once past the good window
    const std::vector<float>& b = g_hcScenes[g_hc.scene].beats;
    long long n = static_cast<long long>(b.size());
    float good = HcGood(g_hc.level);
    for (long long s = g_hc.judged + 1;; ++s) {
        long long lp = s / n;
        float bp = b[static_cast<std::size_t>(s % n)] + static_cast<float>(lp - g_hc.loop);
        float after = (ph - bp) * g_hc.seconds / kHcRate[g_hc.level];
        if (after <= good) break;
        if (s != g_hc.hitBeat && now - g_hc.startedAt > 1500) {
            if (g_hc.split) meters::Lose(g_hc.ms, meters::g_cfg.letPass), HcMetersSync();
            else HcPleasureSet(std::max(0.0f, g_hc.pleasure - 1.5f));
            if (g_hc.combo) HcSay("Miss", {200, 200, 255, 255});
            g_hc.combo = 0;
        }
        g_hc.judged = s;
    }
    // drift, stamina, the edges
    if (g_hc.split) meters::Drift(g_hc.ms, dt), HcMetersSync();
    else HcPleasureSet(std::max(0.0f, g_hc.pleasure - kHcDrift * dt));
    HcStamina(dt);
    if (g_hc.stamina <= 0.0f && g_hc.level > 0) {
        if (g_hc.split) meters::Lose(g_hc.ms, meters::g_cfg.exhausted), HcMetersSync();
        else HcPleasureSet(std::max(0.0f, g_hc.pleasure - 10.0f));
        g_hc.combo = 0;
        HcSay("Exhausted - slow down", {150, 190, 255, 255});
        HcSetLevel(0);
    }
    if (g_hc.split) {
        // (1.3.3) the beats: a partner at 100 % peaks on the next one; the player at 100 % finishes at once; the mood
        long long serial;
        const float d = HcNearest(ph, serial);
        const bool onBeat = std::fabs(d) < 0.03f && serial != g_hc.beatSeen;
        if (onBeat) g_hc.beatSeen = serial;
        std::vector<meters::Event> events;
        meters::Beat(g_hc.ms, onBeat, events);
        HcMetersSync();
        HcMetersEvents(events);
        if (g_hc.ms.ended && g_hc.state == 0) {
            if (g_hc.ms.won) {
                HcFinishScene();
            } else {
                g_hc.state = 2;
                g_hc.endAt = now;
                HcSay("The mood is gone", {180, 180, 255, 255});
            }
        }
        return;
    }
    if (g_hc.pleasure >= 99.9f) {
        if (!g_hc.fullSince) g_hc.fullSince = now;
        if (now - g_hc.fullSince > 4000) {
            HcPleasureSet(60.0f);
            g_hc.fullSince = 0;
            HcSay("Too much - it slipped away", {200, 200, 255, 255});
        }
    } else {
        g_hc.fullSince = 0;
    }
    if (g_hc.pleasure <= 0.0f && now - g_hc.startedAt > 8000) {
        if (!g_hc.zeroSince) g_hc.zeroSince = now;
        if (now - g_hc.zeroSince > 5000) {
            g_hc.state = 2;
            g_hc.endAt = now;
            HcSay("The mood is gone", {180, 180, 255, 255});
        }
    } else {
        g_hc.zeroSince = 0;
    }
}

// The HUD: a dial in the style of the game's lock and break-in meters, low in the middle of the screen.
//   outer ring: the timing; the needle goes round once a beat and reaches the top target zone on it; holding draws
//               the wind-up behind the needle;
//   centre:     fills with pleasure from the bottom (a white line at 90%), the percentage on it;
//   below:      the stamina arc, the intensity pips; the button prompts sit bottom right as the game's do.
// hcdump: the next frame's HUD draw commands go to hud_dump.txt too (R x y w h r g b a / T x y scale font align
// r g b a text), to preview the HUD outside the game (screenshots do not always catch the overlay).
bool g_hcDump = false;
std::vector<hcv::ui::DrawCmd> g_hcDumped;

void HcEmit(const hcv::ui::DrawCmd& d) {
#ifndef WARDROBE_SELFTEST  // the selftest's --hud draws nothing, it only writes the list
    g_backend.Draw(d);
#endif
    if (g_hcDump) g_hcDumped.push_back(d);
}

void HcWriteDump() {
    FILE* f = std::fopen((g_dir + "hud_dump.txt").c_str(), "wb");
    if (!f) return;
    for (const hcv::ui::DrawCmd& d : g_hcDumped) {
        if (d.kind == hcv::ui::DrawCmd::Rect)
            std::fprintf(f, "R %.6f %.6f %.6f %.6f %d %d %d %d\n", d.x, d.y, d.w, d.h, d.color.r, d.color.g, d.color.b, d.color.a);
        else
            std::fprintf(f, "T %.6f %.6f %.4f %d %d %d %d %d %d %s\n", d.x, d.y, d.scale, d.font, static_cast<int>(d.align), d.color.r,
                         d.color.g, d.color.b, d.color.a, d.text.c_str());
    }
    std::fclose(f);
    Log("hcdump: %zu draw commands written to hud_dump.txt", g_hcDumped.size());
    g_hcDumped.clear();
}

void HcDrawDial();
void HcDrawBars();

// (Order 42) the scene's rows to the scripts: a line when it changed or 2 s after the last; "scenerows off" once when
// the HUD goes
std::string g_sceneRowsSent;
DWORD g_sceneRowsSentAt = 0;
void HcSceneRowsSend(const std::string& line) {
    const DWORD now = GetTickCount();
    if (line == g_sceneRowsSent && now - g_sceneRowsSentAt < 2000) return;
    g_sceneRowsSent = line, g_sceneRowsSentAt = now;
    BridgeAppend("bridge_script", line);
}

void HcDraw() {
    if (!g_hc.on || CinHideHud()) {
        if (SceneRowsOn() && !g_sceneRowsSent.empty() && g_sceneRowsSent != "scenerows off") HcSceneRowsSend("scenerows off");
        nprompt::g_scene.Clear();   // the game's prompts of the scene's rows go with its HUD
        return;
    }
    LARGE_INTEGER a, b, f;
    QueryPerformanceCounter(&a);
    if (g_hcHud == 1) HcDrawDial();
    else HcDrawBars();
    if (g_hcDump) {
        g_hcDump = false;
        HcWriteDump();
    }
    QueryPerformanceCounter(&b);
    QueryPerformanceFrequency(&f);
    double ms = 1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(f.QuadPart);
    g_hcDrawMs += ms;
    g_hcDrawMax = std::max(g_hcDrawMax, ms);
    ++g_hcDraws;
}

void HcDrawDial() {
    using hcv::ui::Color;
    using hcv::ui::Align;
    DWORD now = GetTickCount();
    const float ar = g_hc.aspect;
    auto rect = [](float x, float y, float w, float h, Color c) {
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Rect;
        d.x = x; d.y = y; d.w = w; d.h = h; d.color = c;
        HcEmit(d);
    };
    auto text = [](const std::string& t, float x, float y, float scale, Color c, Align al, int font, bool shadow = true) {
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Text;
        d.scale = scale; d.align = al; d.font = font; d.text = t;
        if (shadow) {
            d.x = x + 0.0012f; d.y = y + 0.0018f; d.color = {0, 0, 0, static_cast<std::uint8_t>(c.a * 3 / 5)};
            HcEmit(d);
        }
        d.x = x; d.y = y; d.color = c;
        HcEmit(d);
    };
    const float cx = 0.80f, cy = 0.66f;  // right of the action, above the button prompts
    auto px = [&](float r, float turn) {  // a point on a circle of radius r (screen heights), turn 0 = top, clockwise
        float a = -1.5707963f + turn * 6.2831853f;
        return std::pair<float, float>(cx + r * std::cos(a) / ar, cy + r * std::sin(a));
    };
    auto dot = [&](float r, float turn, float size, Color c) {
        auto p = px(r, turn);
        float w = size / ar;
        rect(p.first - w / 2, p.second - size / 2, w, size, c);
    };
    auto disc = [&](float r, Color c, float fillFrom = -2.0f, Color fill = {}) {
        // a filled circle from horizontal strips; rows below fillFrom (a height in screen units) take `fill`
        const float step = 0.0022f;
        for (float y = -r; y < r; y += step) {
            float yc = y + step / 2;
            float half = std::sqrt(std::max(0.0f, r * r - yc * yc)) / ar;
            bool filled = cy + y >= fillFrom;
            rect(cx - half, cy + y, 2 * half, step + 0.0004f, filled ? fill : c);
        }
    };
    const float rRing = 0.083f, rCore = 0.058f;
    // backdrop and the pleasure core
    disc(0.101f, {8, 4, 12, 165});
    float fillTop = cy + rCore - 2 * rCore * (g_hc.pleasure / 100.0f);
    disc(rCore, {44, 20, 38, 215}, fillTop, {236, 64, 150, 225});
    float y90 = cy + rCore - 2 * rCore * 0.9f;
    float half90 = std::sqrt(std::max(0.0f, rCore * rCore - (y90 - cy) * (y90 - cy))) / ar;
    rect(cx - half90, y90 - 0.0008f, 2 * half90, 0.0016f, {255, 255, 255, 200});
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(g_hc.pleasure + 0.5f));
    text(buf, cx, cy - 0.034f, 0.95f, {255, 255, 255, 255}, Align::Center, hcv::ui::font::Display);
    text("PLEASURE", cx, cy + 0.020f, 0.24f, {255, 225, 238, 230}, Align::Center, hcv::ui::font::Bold);
    // the timing ring: track, target zone at the top, the wind-up, the needle
    float tp, tn;
    HcBeatsAround(g_hc.phase, tp, tn);
    float interval = std::max(0.2f, tn - tp);
    float turn = -tp / interval;
    float goodTurn = HcGood(g_hc.level) / interval, perfTurn = kHcPerfect / interval;
    bool flash = now - g_hc.flashAt < 160;
    const int kDots = 72;
    for (int i = 0; i < kDots; ++i) {
        float t = static_cast<float>(i) / kDots;
        float off = std::min(t, 1.0f - t);  // turns from the top
        if (off <= perfTurn) dot(rRing, t, flash ? 0.0105f : 0.0078f, {255, 255, 255, 255});
        else if (off <= goodTurn) dot(rRing, t, flash ? 0.0095f : 0.0068f, {255, 92, 172, 245});
        else dot(rRing, t, 0.0042f, {255, 255, 255, 85});
    }
    dot(rRing, turn, 0.017f, {0, 0, 0, 150});
    Color needle = g_hc.holding ? Color{255, 120, 195, 255} : Color{255, 255, 255, 255};
    dot(rRing, turn, 0.0135f, needle);
    dot(rRing - 0.011f, turn, 0.0062f, needle);
    dot(rRing - 0.019f, turn, 0.0042f, {needle.r, needle.g, needle.b, 170});
    // stamina: an arc along the bottom, from the left
    float stam = g_hc.stamina / 100.0f;
    const int kArc = 30;
    for (int i = 0; i <= kArc; ++i) {
        float k = static_cast<float>(i) / kArc;
        float t = 0.625f - 0.25f * k;  // bottom-left round to bottom-right
        bool on = k <= stam;
        Color c = on ? (stam < 0.25f ? Color{255, 150, 90, 240} : Color{110, 175, 255, 240}) : Color{255, 255, 255, 50};
        dot(0.097f, t, 0.0052f, c);
    }
    text("STAMINA", cx, cy + 0.104f, 0.21f, {200, 220, 255, 220}, Align::Center, hcv::ui::font::Bold);
    // intensity pips
    for (int i = 0; i < 5; ++i) {
        float x = cx + (static_cast<float>(i) - 2.0f) * 0.016f / ar * 1.0f;
        float sz = 0.0085f;
        Color c = i <= g_hc.level ? Color{255, 92, 172, 245} : Color{255, 255, 255, 60};
        rect(x - sz / ar / 2, cy + 0.129f, sz / ar, sz, c);
    }
    std::snprintf(buf, sizeof(buf), "INTENSITY %d", g_hc.level + 1);
    text(buf, cx, cy + 0.141f, 0.21f, {255, 225, 238, 220}, Align::Center, hcv::ui::font::Bold);
    // combo, feedback, the finish call
    if (g_hc.combo >= 2) {
        std::snprintf(buf, sizeof(buf), "x%d", g_hc.combo);
        text(buf, cx + 0.112f / ar, cy - 0.018f, 0.55f, {255, 150, 205, 255}, Align::Left, hcv::ui::font::Display);
        text("COMBO", cx + 0.112f / ar, cy + 0.016f, 0.20f, {255, 210, 230, 220}, Align::Left, hcv::ui::font::Bold);
    }
    if (!g_hc.feedback.empty() && now - g_hc.feedbackAt < 750) {
        Color c = g_hc.feedbackColor;
        c.a = static_cast<std::uint8_t>(255 - (now - g_hc.feedbackAt) * 215 / 750);
        float rise = (now - g_hc.feedbackAt) / 750.0f * 0.012f;
        text(g_hc.feedback, cx, cy - 0.152f - rise, g_hc.state == 1 ? 0.85f : 0.52f, c, Align::Center, hcv::ui::font::Bold);
    }
    if (g_hc.state == 0 && g_hc.pleasure >= 90.0f) {
        std::uint8_t pulse = static_cast<std::uint8_t>(180 + 75 * std::sin(now / 120.0));
        text("RIGHT CLICK ON THE BEAT TO FINISH", cx, cy - 0.122f, 0.30f, {255, 90, 170, pulse}, Align::Center,
             hcv::ui::font::Bold);
    }
    // the button prompts, bottom right like the game's
    struct Prompt { const char* key; const char* what; };
    Prompt playing[] = {{"LMB", "Hit on the beat"}, {"W  S", "Intensity"}, {"RMB", "Finish at 90%"}, {"Backspace", "Stop"}};
    Prompt over[] = {{"Backspace", "Leave"}};
    Prompt* list = g_hc.state == 0 ? playing : over;
    int count = g_hc.state == 0 ? 4 : 1;
    float y = 0.93f - 0.032f * static_cast<float>(count - 1);
    for (int i = 0; i < count; ++i, y += 0.032f) {
        float keyW = hcv::ui::TextWidth(list[i].key, 0.26f, hcv::ui::font::Bold, g_style) + 0.012f;
        float right = 0.975f;
        text(list[i].what, right, y, 0.30f, {255, 255, 255, 235}, Align::Right, hcv::ui::font::Regular);
        float labelW = hcv::ui::TextWidth(list[i].what, 0.30f, hcv::ui::font::Regular, g_style);
        float kx = right - labelW - 0.008f - keyW;
        rect(kx, y + 0.002f, keyW, 0.026f, {255, 255, 255, 230});
        text(list[i].key, kx + keyW / 2, y + 0.0035f, 0.26f, {12, 8, 16, 255}, Align::Center, hcv::ui::font::Bold, false);
    }
    // the win: a soft pink flash
    if (g_hc.state == 1 && now - g_hc.endAt < 900) {
        std::uint8_t al = static_cast<std::uint8_t>(110 - (now - g_hc.endAt) * 110 / 900);
        rect(0.0f, 0.0f, 1.0f, 1.0f, {255, 140, 190, al});
    }
}

// The screen's size in pixels: the back buffer's, as each present reports it (core_shots.inl); else the game window's
// client size, looked up every 2 s; 3840 x 2160 until found. The HUD's anti-aliased shapes are drawn on this pixel grid
// (on the window's size, which can differ from the back buffer's, 1-pixel rows missed pixel rows: striped icons).
void HudScreen(float& W, float& H) {
    if (g_bbW >= 640 && g_bbH >= 360) {
        W = static_cast<float>(g_bbW), H = static_cast<float>(g_bbH);
        return;
    }
    static float w = 3840.0f, h = 2160.0f;
    static DWORD at = 0;
    if (!at || GetTickCount() - at > 2000) {
        at = GetTickCount();
        struct Find {
            DWORD pid;
            long w, h;
        } f{GetCurrentProcessId(), 0, 0};
        EnumWindows([](HWND hw, LPARAM lp) -> BOOL {
            auto* f = reinterpret_cast<Find*>(lp);
            DWORD pid = 0;
            GetWindowThreadProcessId(hw, &pid);
            RECT rc;
            if (pid == f->pid && IsWindowVisible(hw) && GetClientRect(hw, &rc) && rc.right * rc.bottom > f->w * f->h)
                f->w = rc.right, f->h = rc.bottom;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&f));
        if (f.w >= 640 && f.h >= 360) w = static_cast<float>(f.w), h = static_cast<float>(f.h);
    }
    W = w, H = h;
}

// The HUD in the game's own style (measured on its stamina meter at 3840x2160: a 389 x 32 px bar, mint fill
// 111/228/207 inside a 3 px navy outline 32/33/45, an icon in a navy ring of 27 px radius round a grey 58/58/58
// disc, 7 px left of the bar; the bar starts at 3.0% / 3.5% of the screen):
//   top left, under the game's stamina meter (which is the player's real stamina, driven by the scene): pleasure
//   (a heart) and intensity (its number in the ring, five segments);
//   bottom centre: the rhythm bar; the beat is its middle (perfect white, good pink, to scale), the needle sweeps
//   across once a beat, holding fills mint behind it; feedback above it, combo to its right;
//   bottom right: the button prompts.
// The scene's rows (bottom right), the one place that says which pad buttons a scene acts on (HcKey on the keyboard,
// HcPadTick on a pad, HcButtons the triggers): `pad` the controller's layout, else the keyboard's; `state` 0 playing,
// else the ending; `early` the first 10 s. mouse: 0 a key, 1 left, 2 right, 3 the mouse; btn (and btn2): the pad
// button the row stands for (Pad::Count: none).
struct HcRow { int mouse; std::string key; std::string what; Pad btn = Pad::Count; Pad btn2 = Pad::Count; };
// (1.3.3, the owner: "optimize controls for in car and on foot to be same as much as possible") The camera mode the
// scene's rows describe: on foot the scene camera's; in a car the cabin's view: its free one is the free camera (its
// turn / move / zoom / reset rows, as on foot), a cabin view has no rows of its own. Before, a car scene's rows followed
// the on-foot mode: the free view had no rows, and a free or first-person mode chosen on foot showed its rows over a
// cabin view.
int HcRowsCamMode(bool inCar, int carView, int camMode) { return inCar ? (carView == 0 ? 4 : 0) : camMode; }
std::vector<HcRow> HcSceneRows(bool pad, bool autoOn, int state, int camMode, const std::string& camName, bool early) {
    std::vector<HcRow> list;
    if (state == 0) {
        if (camMode == 4) {  // the free camera's controls, above the scene's
            list.push_back({3, "", "TURN THE CAMERA"});
            list.push_back({0, "MIDDLE MOUSE", "MOVE IT (WITH THE MOUSE)"});  // or Shift, which vodka also makes A
            list.push_back({0, "PAGE UP", "ZOOM (PAGE DOWN: OUT)"});
            list.push_back({0, "HOME", "RESET THE VIEW"});
        } else if (camMode == 7) {  // first person
            list.push_back({3, "", "LOOK AROUND"});
            list.push_back({0, "PAGE UP", "ZOOM (PAGE DOWN: OUT)"});
            list.push_back({0, "HOME", "LOOK AT YOUR PARTNER"});
        }
        if (pad) {
            // (Order 42) a pad: the owner's layout (HcPadTick)
            if (!autoOn) list.push_back({0, "RT", "HIT ON THE BEAT", Pad::RT});
            list.push_back({0, "LEFT", autoOn ? "AUTO PLAY (ON)" : "AUTO PLAY (OFF)", Pad::Left});
            list.push_back({0, "RB", "FASTER (HOLD)", Pad::RB});
            list.push_back({0, "LB", "CAMERA: " + camName, Pad::LB});
            list.push_back({0, "X", "NEXT POSITION", Pad::X});
            list.push_back({0, "B", "PREVIOUS POSITION", Pad::B});
            list.push_back({0, "A", early ? "FINISH (FROM 10 S)" : "FINISH", Pad::A});
            list.push_back({0, "Y", "END", Pad::Y});
        } else {
            // the keyboard: the game's buttons, named as the runner's keys bind them (core_pad.inl, bindings.ini)
            // (the owner, 2026-12-15: "make little (On/Off) next to key so is obvious", then "always says on" and "include
            // the key to press when toggled off so clear what to hit on beat"): Auto play has its own row and button (the
            // d-pad's left: HcToggleAuto), and the beat's row shows while it is off
            if (!autoOn) list.push_back({0, PadLabel(Pad::A), "HIT ON THE BEAT", Pad::A});
            list.push_back({0, PadLabel(Pad::Left), autoOn ? "AUTO PLAY (ON)" : "AUTO PLAY (OFF)", Pad::Left});
            list.push_back({0, PadLabel(Pad::Up) + " " + PadLabel(Pad::Down), "INTENSITY", Pad::Up, Pad::Down});
            std::string lt = PadLabel(Pad::LT);
            list.push_back({lt == "RIGHT MOUSE" ? 2 : 0, lt == "RIGHT MOUSE" ? "" : lt, "FINISH AT 90%", Pad::LT});
            list.push_back({0, PadLabel(Pad::X), "CAMERA: " + camName, Pad::X});
            list.push_back({0, PadLabel(Pad::Y), "NEXT POSITION", Pad::Y});
            list.push_back({0, PadLabel(Pad::B), "STOP (OR MOVE)", Pad::B});
        }
    } else {
        list.push_back({0, pad ? "B" : PadLabel(Pad::B), "LEAVE", Pad::B});
    }
    return list;
}

// (1.3.1) The pad buttons a scene acts on: every row's, in every case (pad or keys, Auto play on or off, playing or
// the ending), and the prompt line's button (keys.ini's tip_key, the d-pad's down by default). A bit per Pad.
std::uint32_t HcSceneButtonMask() {
    std::uint32_t m = 0;
    for (bool pad : {false, true})
        for (bool autoOn : {false, true})
            for (int state : {0, 1})
                for (const HcRow& r : HcSceneRows(pad, autoOn, state, 0, "", false)) {
                    if (r.btn != Pad::Count) m |= 1u << static_cast<int>(r.btn);
                    if (r.btn2 != Pad::Count) m |= 1u << static_cast<int>(r.btn2);
                }
    return m | 1u << (g_tipButton >= 0 ? g_tipButton : static_cast<int>(Pad::Down));
}

void HcDrawBars() {
    using hcv::ui::Color;
    using hcv::ui::Align;
    DWORD now = GetTickCount();
    const float PX = 1.0f / 3840.0f, PY = 1.0f / 2160.0f;  // a pixel of the 4K layout, in screen units
    auto rect = [](float x, float y, float w, float h, Color c) {
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Rect;
        d.x = x; d.y = y; d.w = w; d.h = h; d.color = c;
        HcEmit(d);
    };
    auto text = [](const std::string& t, float x, float y, float scale, Color c, Align al, int font, bool shadow = true) {
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Text;
        d.scale = scale; d.align = al; d.font = font; d.text = t;
        if (shadow) {
            d.x = x + 0.0010f; d.y = y + 0.0016f; d.color = {0, 0, 0, static_cast<std::uint8_t>(c.a / 2)};
            HcEmit(d);
        }
        d.x = x; d.y = y; d.color = c;
        HcEmit(d);
    };
    // Anti-aliased shapes from 1-pixel rows of the real screen: each row's covered span (from 4 sub-rows), its end
    // pixels drawn with the share of them covered. Sizes in 4K pixels (PX / PY), scaled to the screen.
    float W, H;
    HudScreen(W, H);
    const float S = H / 2160.0f;
    auto withA = [](Color c, float k) { c.a = static_cast<std::uint8_t>(std::clamp(k, 0.0f, 1.0f) * c.a + 0.5f); return c; };
    auto span = [&](float a, float b, int py, Color c) {  // a row from x a to x b (real pixels)
        int ia = static_cast<int>(std::ceil(a)), ib = static_cast<int>(std::floor(b));
        if (ib < ia) { rect(std::floor(a) / W, py / H, 1.0f / W, 1.0f / H, withA(c, b - a)); return; }
        if (ib > ia) rect(ia / W, py / H, (ib - ia) / W, 1.0f / H, c);
        if (ia - a > 0.02f) rect((ia - 1) / W, py / H, 1.0f / W, 1.0f / H, withA(c, ia - a));
        if (b - ib > 0.02f) rect(ib / W, py / H, 1.0f / W, 1.0f / H, withA(c, b - ib));
    };
    // an ellipse, radii in 4K pixels; only the part with x in [x0, x1] and y in [y0, y1] (4K pixels from its centre).
    // Rows whose pixels come out the same (the same whole-pixel span, edge shares within 1/16) are drawn as one taller
    // rect each: a disc 87 px across is then about 120 rects, not 260.
    auto ellipse = [&](float cx, float cy, float rx4, float ry4, Color c, float x0 = -1e9f, float x1 = 1e9f, float y0 = -1e9f,
                       float y1 = 1e9f) {
        float rx = rx4 * S, ry = ry4 * S, pcx = cx * W, pcy = cy * H;
        struct Row { int ia, ib, l, r; };  // whole pixels [ia, ib), edge shares in 16ths (left pixel ia-1, right ib)
        auto flush = [&](const Row& w, int from, int to) {
            float yy = from / H, hh = (to - from) / H;
            if (w.ib > w.ia) rect(w.ia / W, yy, (w.ib - w.ia) / W, hh, c);
            if (w.l) rect((w.ia - 1) / W, yy, 1.0f / W, hh, withA(c, w.l / 16.0f));
            if (w.r) rect(w.ib / W, yy, 1.0f / W, hh, withA(c, w.r / 16.0f));
        };
        Row run{0, 0, 0, 0};
        int runFrom = 0, py0 = static_cast<int>(std::floor(pcy - ry)), py1 = static_cast<int>(std::ceil(pcy + ry));
        bool open = false;
        for (int py = py0; py <= py1; ++py) {
            Row row{0, 0, 0, 0};
            bool any = false;
            if (py < py1) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    float yy = py + (k + 0.5f) / 4.0f - pcy;
                    if (yy < y0 * S || yy > y1 * S) continue;
                    float t = 1.0f - yy * yy / (ry * ry);
                    if (t > 0.0f) sum += rx * std::sqrt(t);
                }
                float half = sum / 4.0f;
                float a = std::max(pcx - half, pcx + x0 * S), b = std::min(pcx + half, pcx + x1 * S);
                if (b - a > 0.02f) {
                    any = true;
                    row.ia = static_cast<int>(std::ceil(a)), row.ib = static_cast<int>(std::floor(b));
                    if (row.ib < row.ia) {  // inside one pixel
                        row.ia = row.ib = static_cast<int>(std::floor(a));
                        row.r = static_cast<int>((b - a) * 16.0f + 0.5f);
                    } else {
                        row.l = static_cast<int>((row.ia - a) * 16.0f + 0.5f);
                        row.r = static_cast<int>((b - row.ib) * 16.0f + 0.5f);
                    }
                }
            }
            bool same = open && any && row.ia == run.ia && row.ib == run.ib && row.l == run.l && row.r == run.r;
            if (open && !same) { flush(run, runFrom, py); open = false; }
            if (any && !open) { run = row; runFrom = py; open = true; }
        }
    };
    // Discs: one rect rounded to a circle (the overlay draws it anti-aliased in one command; rows of rects took hundreds
    // per disc). They were Segoe UI's U+25CF glyph on ScriptHook VI's overlay; VISE's fonts hold Latin only, so the
    // glyph came out as "?" (2026-12-13).
    auto disc = [&](float cx, float cy, float r4, Color c) {
        const float r = r4 * S;  // real pixels
        hcv::ui::DrawCmd d;
        d.kind = hcv::ui::DrawCmd::Rect;
        d.x = (cx * W - r) / W; d.y = (cy * H - r) / H; d.w = 2.0f * r / W; d.h = 2.0f * r / H;
        d.color = c;
        d.round = r / H;
        HcEmit(d);
    };
    auto heart = [&](float cx, float cy, float h4, Color c) {  // (x^2 + y^2 - 1)^3 <= x^2 y^3, h4 tall (4K pixels)
        const float hp = h4 * S, k = hp / 2.3f, pcx = cx * W, top = cy * H - hp / 2;
        int x0 = static_cast<int>(std::floor(pcx - 1.2f * k)), x1 = static_cast<int>(std::ceil(pcx + 1.2f * k));
        std::vector<float> cov(static_cast<std::size_t>(x1 - x0 + 1));
        for (int py = static_cast<int>(std::floor(top)); py < static_cast<int>(std::ceil(top + hp)); ++py) {
            std::fill(cov.begin(), cov.end(), 0.0f);
            for (int sy = 0; sy < 4; ++sy) {
                float hy = 1.25f - (py + (sy + 0.5f) / 4.0f - top) / k;
                for (int px = x0; px <= x1; ++px)
                    for (int sx = 0; sx < 4; ++sx) {
                        float hx = (px + (sx + 0.5f) / 4.0f - pcx) / k;
                        float a = hx * hx + hy * hy - 1.0f;
                        if (a * a * a - hx * hx * hy * hy * hy <= 0.0f) cov[static_cast<std::size_t>(px - x0)] += 1.0f / 16.0f;
                    }
            }
            for (int px = x0; px <= x1;) {  // runs of full pixels, partial ones alone
                float v = cov[static_cast<std::size_t>(px - x0)];
                if (v <= 0.02f) { ++px; continue; }
                if (v < 0.98f) { rect(px / W, py / H, 1.0f / W, 1.0f / H, withA(c, v)); ++px; continue; }
                int e = px;
                while (e <= x1 && cov[static_cast<std::size_t>(e - x0)] >= 0.98f) ++e;
                rect(px / W, py / H, (e - px) / W, 1.0f / H, c);
                px = e;
            }
        }
    };
    const Color navy{32, 33, 45, 255}, grey{58, 58, 58, 255}, mint{111, 228, 207, 255}, pink{238, 86, 164, 255};
    const Color empty{32, 33, 45, 150}, white{236, 240, 244, 255};
    const Color pinkEmpty{107, 39, 92, 255}, segEmpty{50, 54, 70, 255};  // the game shades a bar's empty part ~45% of its fill
    // a meter row like the game's: icon ring at (0.0229, y), bar 389 x 32 px with a 3 px outline from x 0.03177
    const float kBarX = 122.0f / 3840.0f, kIconX = 88.0f / 3840.0f;
    // a box as the game frames its meters: a 3 px navy outline, nothing round it
    auto frame = [&](float x, float y, float w, float h) { rect(x, y, w, h, navy); };
    auto ring = [&](float cx, float cy) {  // the icon: a navy ring round a grey disc (radii 27 and 24 px)
        disc(cx, cy, 27.0f, navy);
        disc(cx, cy, 24.0f, grey);
    };
    auto meter = [&](float cyRow, float frac, Color fill, Color back) {
        float x0 = kBarX, w = 389.0f * PX, h = 32.0f * PY, y0 = cyRow - h / 2;
        frame(x0, y0, w, h);
        rect(x0 + 3 * PX, y0 + 3 * PY, w - 6 * PX, h - 6 * PY, back);
        rect(x0 + 3 * PX, y0 + 3 * PY, (w - 6 * PX) * std::max(0.0f, std::min(1.0f, frac)), h - 6 * PY, fill);
        ring(kIconX, cyRow);
    };
    const float rowPleasure = 89.0f / 2160.0f + 0.032f;   // under the game's meter (y 89 px)
    float rowIntensity = rowPleasure + 0.032f;
    bool ready = g_hc.state == 0 && g_hc.pleasure >= 90.0f;
    std::string readyWho;   // (1.3.3) split: who the Finish press would finish now
    if (!g_hc.split) {
        Color pfill = pink;
        if (ready) {
            int glow = static_cast<int>(40 + 40 * std::sin(now / 110.0));
            pfill = {255, static_cast<std::uint8_t>(86 + glow), static_cast<std::uint8_t>(164 + glow / 2), 255};
        }
        meter(rowPleasure, g_hc.pleasure / 100.0f, pfill, pinkEmpty);
        heart(kIconX, rowPleasure + 1.0f * PY, 24.0f, pink);   // was the U+2665 glyph ("?" in VISE's Latin fonts)
        rect(kBarX + 3 * PX + (389.0f - 6.0f) * PX * 0.9f, rowPleasure - 16 * PY, 3 * PX, 32 * PY, white);  // the 90% mark
    } else {
        // (1.3.3, DESIGN-film-group-meters 1.1) one row per person: you first (amber, the heart), then each partner (pink,
        // violet, coral; her initial in the ring); the 90 % mark and the pulse when ready; a white square per finish; the
        // name beside the bar 4 s at the start and 3 s after a finish; your row grey through the too-early pause
        const meters::Scene& ms = g_hc.ms;
        static const Color kFill[4] = {{255, 170, 70, 255}, {238, 86, 164, 255}, {170, 110, 240, 255}, {255, 120, 100, 255}};
        static const Color kBack[4] = {{107, 66, 30, 255}, {107, 39, 92, 255}, {68, 44, 96, 255}, {102, 48, 40, 255}};
        const float secs = (now - g_hc.startedAt) / 1000.0f;
        bool selfReady = false, partnerReady = false;
        for (int i = 0; i < ms.n; ++i) {
            const meters::Person& q = ms.p[i];
            const float row = rowPleasure + 0.032f * static_cast<float>(i);
            const bool paused = q.self && ms.pause;
            const bool rdy = g_hc.state == 0 && q.canFinish && q.meter >= meters::g_cfg.ready && !paused;
            if (rdy) (q.self ? selfReady : partnerReady) = true, readyWho = q.self ? "YOU" : q.name;
            Color fill = paused ? Color{120, 120, 120, 255} : kFill[i % 4];
            if (rdy) {
                const int glow = static_cast<int>(40 + 40 * std::sin(now / 110.0));
                fill = {static_cast<std::uint8_t>(std::min(255, fill.r + glow / 2)), static_cast<std::uint8_t>(std::min(255, fill.g + glow)),
                        static_cast<std::uint8_t>(std::min(255, fill.b + glow / 2)), 255};
            }
            meter(row, q.meter / 100.0f, fill, paused ? Color{60, 60, 60, 255} : kBack[i % 4]);
            if (q.self) heart(kIconX, row + 1.0f * PY, 24.0f, paused ? Color{150, 150, 150, 255} : kFill[0]);
            else text(std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(q.name.empty() ? '?' : q.name[0])))), kIconX,
                      row - 0.0125f, 0.42f, white, Align::Center, hcv::ui::font::Display, false);
            if (q.canFinish) rect(kBarX + 3 * PX + (389.0f - 6.0f) * PX * 0.9f, row - 16 * PY, 3 * PX, 32 * PY, white);  // the 90% mark
            const float squares = kBarX + 389.0f * PX + 10.0f * PX;
            for (int k = 0; k < q.finishes; ++k) rect(squares + static_cast<float>(k) * 18.0f * PX, row - 6 * PY, 12 * PX, 12 * PY, white);
            const bool sayName = secs < 4.0f || (q.finishes > 0 && ms.t - q.finishedAt < 3.0f);
            if (sayName) {
                std::string up = q.self ? "YOU" : q.name;
                for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                text(up, squares + 3.0f * 18.0f * PX + 6.0f * PX, row - 0.011f, 0.30f, white, Align::Left, hcv::ui::font::Bold);
            }
        }
        rowIntensity = rowPleasure + 0.032f * static_cast<float>(ms.n);
        ready = selfReady || partnerReady;
        if (selfReady && partnerReady) readyWho = "TOGETHER";
        for (char& ch : readyWho) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    // intensity: the level in the ring, five segments
    {
        float x0 = kBarX, w = 389.0f * PX, h = 32.0f * PY, y0 = rowIntensity - h / 2;
        frame(x0, y0, w, h);
        float inner = w - 6 * PX, gap = 4 * PX, seg = (inner - 4 * gap) / 5;
        for (int i = 0; i < 5; ++i)
            rect(x0 + 3 * PX + i * (seg + gap), y0 + 3 * PY, seg, h - 6 * PY, i <= g_hc.level ? white : segEmpty);
        ring(kIconX, rowIntensity);
        char n[4];
        std::snprintf(n, sizeof(n), "%d", g_hc.level + 1);
        text(n, kIconX, rowIntensity - 0.0125f, 0.42f, white, Align::Center, hcv::ui::font::Display, false);
    }
    // the rhythm bar
    const float bx = 0.5f - 0.11f, bw = 0.22f, bh = 40.0f * PY, by = 0.872f;
    frame(bx, by, bw, bh);
    float ix = bx + 3 * PX, iw = bw - 6 * PX, iy = by + 3 * PY, ih = bh - 6 * PY;
    rect(ix, iy, iw, ih, empty);
    float tp, tn;
    HcBeatsAround(g_hc.phase, tp, tn);
    float interval = std::max(0.2f, tn - tp);
    long long serial;
    float d = HcNearest(g_hc.phase, serial);   // seconds from the nearest beat (> 0 after it)
    float pos = 0.5f + d / interval;
    pos -= std::floor(pos);
    float good = HcGood(g_hc.level) / interval, perf = kHcPerfect / interval;
    bool flash = now - g_hc.flashAt < 160;
    // the hold zone: start the wind-up at its left mark (a full wind-up is 45% of a beat), let go in the release zone
    text("HIT", ix + iw * 0.5f, by - 0.027f, 0.24f, {255, 150, 205, 255}, Align::Center, hcv::ui::font::Bold);
    rect(ix + iw * (0.5f - good), iy, iw * 2 * good, ih, flash ? Color{255, 120, 190, 255} : Color{238, 86, 164, 210});
    rect(ix + iw * (0.5f - perf), iy, iw * 2 * perf, ih, white);
    for (float edge : {0.5f - good, 0.5f + good}) rect(ix + iw * edge - 1.5f * PX, by - 8 * PY, 3 * PX, 8 * PY, white);
    float nx = ix + iw * pos;
    rect(nx - 4 * PX, by - 12 * PY, 8 * PX, bh + 24 * PY, navy);
    rect(nx - 2 * PX, by - 10 * PY, 4 * PX, bh + 20 * PY, g_hc.holding ? mint : white);
    // feedback, the finish call, combo
    if (!g_hc.feedback.empty() && now - g_hc.feedbackAt < 750) {
        Color c = g_hc.feedbackColor;
        c.a = static_cast<std::uint8_t>(255 - (now - g_hc.feedbackAt) * 215 / 750);
        float rise = (now - g_hc.feedbackAt) / 750.0f * 0.010f;
        text(g_hc.feedback, 0.5f, by - 0.066f - rise, g_hc.state == 1 ? 0.8f : 0.5f, c, Align::Center, hcv::ui::font::Bold);
    }
    if (ready) {
        std::uint8_t pulse = static_cast<std::uint8_t>(180 + 75 * std::sin(now / 120.0));
        text(g_hc.split ? "FINISH ON THE BEAT: " + readyWho
                        : std::string("RIGHT CLICK ON THE BEAT TO FINISH"),
             0.5f, by - 0.098f, 0.30f, {255, 110, 180, pulse}, Align::Center, hcv::ui::font::Bold);
    }
    if (g_hc.combo >= 2) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "x%d", g_hc.combo);
        text(buf, bx + bw + 0.008f, by - 0.008f, 0.45f, white, Align::Left, hcv::ui::font::Display);
    }
    // the button prompts, bottom right, as the game draws them (measured on its "HOLD HANDS" prompt at 3840 x 2160): a
    // bold upper-case label (caps about 40 px) with a black edge, then the button in the game's badge, a 10 px grey
    // (115) ring round a black disc 87 px across, holding truekeys' pictures (Kenney's CC0 "Input Prompts", as truekeys
    // puts them in the game's own prompts): a white mouse with a black outline and the button to press in red
    // (231, 50, 70), or a white rounded key cap with its name in dark bold letters
    const Color ink{14, 14, 18, 255}, red{231, 50, 70, 255}, paper{249, 249, 249, 255}, ringGrey{115, 115, 115, 255};
    auto edged = [&](const std::string& t, float x, float y, float scale, Align al) {
        // a 3.5 px black edge from 12 directions (spread 1.2 px wider for the second pass of the letters), then the
        // letters twice 1.2 px apart (a heavier face than Bahnschrift's)
        for (int k = 0; k < 12; ++k) {
            float a = k * 0.5235988f, dx = std::cos(a) * 3.5f + (std::cos(a) > 0.0f ? 1.2f : 0.0f), dy = std::sin(a) * 3.5f;
            text(t, x + dx * PX, y + dy * PY, scale, {0, 0, 0, 255}, al, hcv::ui::font::Display, false);
        }
        text(t, x, y, scale, {255, 255, 255, 255}, al, hcv::ui::font::Display, false);
        text(t, x + 1.2f * PX, y, scale, {255, 255, 255, 255}, al, hcv::ui::font::Display, false);
    };
    const float kBadge = 43.5f, kRing = 10.0f;  // the badge's radius and ring (4K pixels)
    auto badge = [&](float cx, float cy) {
        disc(cx, cy, kBadge, ringGrey);
        disc(cx, cy, kBadge - kRing, ink);
    };
    // a box with rounded corners (4K pixels: centre, half sizes, corner radius)
    auto rounded = [&](float cx, float cy, float hw, float hh, float rr, Color c) {
        rect(cx - (hw - rr) * PX, cy - hh * PY, 2 * (hw - rr) * PX, 2 * hh * PY, c);
        rect(cx - hw * PX, cy - (hh - rr) * PY, (rr + 1.0f) * PX, 2 * (hh - rr) * PY, c);  // 1 px into the middle: no seam
        rect(cx + (hw - rr - 1.0f) * PX, cy - (hh - rr) * PY, (rr + 1.0f) * PX, 2 * (hh - rr) * PY, c);
        for (int qx = -1; qx <= 1; qx += 2)
            for (int qy = -1; qy <= 1; qy += 2)
                ellipse(cx + qx * (hw - rr) * PX, cy + qy * (hh - rr) * PY, rr, rr, c, qx < 0 ? -rr : 0.0f, qx < 0 ? 0.0f : rr,
                        qy < 0 ? -rr : 0.0f, qy < 0 ? 0.0f : rr);
    };
    auto mouse = [&](float cx, float cy, int button) {  // truekeys' mouse: button 0 none, 1 left, 2 right
        badge(cx, cy);
        const float hw = 17.5f, top = -26.0f, mid = 2.0f, ry = 22.0f, o = 3.0f;  // body half width, top, round bottom
        // the body: a flat top with round top corners, straight sides down to `mid`, a round bottom; black outline o
        auto body = [&](float grow, Color c) {
            rounded(cx, cy + (top - grow + 8.0f) * PY, hw + grow, 8.0f, 7.0f + grow, c);           // the top's round corners
            rect(cx - (hw + grow) * PX, cy + (top + 7.0f) * PY, 2 * (hw + grow) * PX, (mid - top - 7.0f) * PY, c);
            ellipse(cx, cy + mid * PY, hw + grow, ry + grow, c, -1e9f, 1e9f, 0.0f, 1e9f);
        };
        body(o, ink);
        body(0.0f, paper);
        const float split = -7.0f;  // the line under the buttons
        if (button) {
            float sx = button == 1 ? -1.0f : 1.0f;  // the button's side
            rounded(cx + sx * hw / 2 * PX, cy + (top + 8.0f) * PY, hw / 2, 8.0f, 7.0f, red);
            rect(cx + (button == 1 ? -hw : 0.0f) * PX, cy + (top + 7.0f) * PY, hw * PX, (split - top - 7.0f) * PY, red);
            rect(cx + (button == 1 ? -hw / 2 : 0.0f) * PX, cy + top * PY, hw / 2 * PX, 8.0f * PY, red);  // square inner corner
        }
        rect(cx - hw * PX, cy + (split - 1.75f) * PY, 2 * hw * PX, 3.5f * PY, ink);
        rect(cx - 1.75f * PX, cy + top * PY, 3.5f * PX, (split - top) * PY, ink);
        rounded(cx, cy + (top + 9.5f) * PY, 6.0f, 9.5f, 6.0f, ink);    // the wheel: a black capsule, white inside
        rounded(cx, cy + (top + 9.5f) * PY, 3.0f, 6.5f, 3.0f, paper);
    };
    auto cap = [&](float cx, float cy, const char* key) {  // a key cap in the badge (two words: two lines), text fitted
        badge(cx, cy);
        rounded(cx, cy, 25.0f, 25.0f, 7.0f, paper);
        std::string k = key;
        std::size_t sp = k.find(' ');
        auto fit = [&](const std::string& t, float most) {  // the largest scale up to `most` that fits 42 px across
            float w = hcv::ui::TextWidth(t, 1.0f, hcv::ui::font::Bold, g_style) * W;  // screen px at scale 1
            return std::min(most, w > 0.0f ? 42.0f * S / w : most);
        };
        if (sp == std::string::npos || k.size() <= 3) {
            float sc = fit(k, k.size() <= 1 ? 0.40f : 0.30f);
            text(k, cx, cy - sc * 0.06f * 0.62f, sc, ink, Align::Center, hcv::ui::font::Bold, false);
        } else {
            std::string l1 = k.substr(0, sp), l2 = k.substr(sp + 1);
            float sc = std::min(fit(l1, 0.19f), fit(l2, 0.19f));
            text(l1, cx, cy - sc * 0.06f * 1.12f, sc, ink, Align::Center, hcv::ui::font::Bold, false);
            text(l2, cx, cy - sc * 0.06f * 0.10f, sc, ink, Align::Center, hcv::ui::font::Bold, false);
        }
    };
    using Prompt = HcRow;
    // (Order 25) in a car the cabin's view (C cycles them), not the scene camera's mode
    std::string camName = HcInCar() ? CarCamName(g_hcCarView) : kCamModes[g_camMode];
    for (char& ch : camName) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    std::vector<Prompt> list = HcSceneRows(g_padUsedLast, g_hcAuto, g_hc.state, HcRowsCamMode(HcInCar(), g_hcCarView, g_camMode), camName,
                                           GetTickCount() - g_hc.startedAt < 10000);
    // (2026-12-15, the owner: "i want native prompts in this release") The rows as the game's own prompts, drawn by the
    // game in its font with the key or button art the runner shows (core_nprompt.inl): when every row stands for a pad
    // button (the free and first person cameras' mouse rows do not: the mod's rows then, all of them). The game orders
    // its prompts itself. When they are up neither the scripts nor this draw rows.
    {
        std::vector<nprompt::Row> want;
        // Not in a car: the game hides its prompts for most buttons there (the release's pictures, 2026-12-15: a car
        // scene showed STOP alone); the mod's rows draw, as before.
        // On the keyboard only where the mod's keys are the runner's own (PadKeysTrusted: not LarpCity's keyboard).
        bool all = nprompt::g_on && !HcInCar() && (g_padUsedLast || PadKeysTrusted());
        for (const Prompt& pr : list) {
            const std::uint32_t a = pr.btn == Pad::Count ? 0 : nprompt::ButtonAction(pr.btn);
            if (!a) all = false;
            want.push_back({pr.what, a, pr.btn2 == Pad::Count ? 0 : nprompt::ButtonAction(pr.btn2), pr.btn});
        }
        if (all && nprompt::g_scene.Show(want)) {
            // the scripts are told the rows all the same ("game": drawn by the game, not by them): while a scene's rows are
            // up they show and take no prompt line of their own (its button is the scene's intensity)
            std::string line = "scenerows game";
            for (const Prompt& pr : list) line += "|" + pr.key + ":" + pr.what;
            HcSceneRowsSend(line);
            list.clear();
        } else {
            nprompt::g_scene.Clear();
        }
    }
    // (Order 42) the rows to the scripts, drawn there in the game's font and button art (hotcofvie_prompt.luau): one
    // line "scenerows pad|keys|<button or key>:<what>|..." on a change and every 2 s (the scripts drop rows not said
    // again within 3 s); ours are drawn only when the scripts do not draw them
    if (list.empty()) {
        // the game draws them
    } else if (SceneRowsOn()) {
        std::string line = std::string("scenerows ") + (g_padUsedLast ? "pad" : "keys");
        for (const Prompt& pr : list)
            line += "|" + (pr.mouse == 2 ? std::string("RIGHT MOUSE") : pr.mouse == 3 ? std::string("MOUSE") : pr.key) + ":" + pr.what;
        HcSceneRowsSend(line);
        list.clear();
    } else if (!g_sceneRowsSent.empty() && g_sceneRowsSent != "scenerows off") {
        // the scripts' word ran out (none for 15 s) while their rows are still up (they keep them 3 s): told at once
        // that ours draw now, else both sets stand over each other (the release check's picture of 2026-12-15)
        HcSceneRowsSend("scenerows off");
    }
    const float rowH = 96.0f * PY, right = 1.0f - 110.0f * PX;
    float y = 1.0f - 96.0f * PY - rowH * static_cast<float>(list.size() - 1);
    for (const Prompt& pr : list) {
        float cx = right - kBadge * PX;
        if (pr.mouse) mouse(cx, y, pr.mouse == 3 ? 0 : pr.mouse);
        else cap(cx, y, pr.key.c_str());
        edged(pr.what, cx - (kBadge + 16.0f) * PX, y - 0.0168f, 0.44f, Align::Right);
        y += rowH;
    }
    if (g_hc.state == 1 && now - g_hc.endAt < 900) {
        std::uint8_t al = static_cast<std::uint8_t>(110 - (now - g_hc.endAt) * 110 / 900);
        rect(0.0f, 0.0f, 1.0f, 1.0f, {255, 140, 190, al});
    }
}

extern bool g_hcCuddle;   // core_cuddle.inl
bool CuddleStart();
const std::vector<std::string>& HcVoiceIds() {
    static std::vector<std::string> ids;
    if (ids.empty())
        for (int i = 0; i < 60; ++i) ids.push_back(std::to_string(i));
    return ids;
}

#include "rows/all.inl"

// The menu page: who the partner is (to the Select page), the scenes of hotcoffee.ini, the options a player sets,
// and Dev: the rest (options left as they are by default, tests, the cuddle and voice), so the page stays about the
// scenes (the owner, 2026-12-12).
void HcMenu(hcv::ui::Menu& menu, hcv::ui::Page& page, hcv::ui::Page& select, hcv::ui::Page& dev) {
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    {
        bool story = false;
        PedKey p = Partner(story);
        std::string who = !p.first ? "nobody near" : Describe(p) + (g_sel.first && p == g_sel ? " (selected)" : "");
        page.Submenu("Partner: " + who, select)
            .Hint("The selected ped, else the other story character when out, else the nearest person. Select to choose");
        // (Order 25) the player at the wheel and the partner beside him: the car scenes, and only those; else none of
        // them (CarMenuTick builds the page again when that changes while it is open)
        g_hcMenuCar = p.first && CarPairSeated(p, nullptr, false).first;
        AnnounceCandidate(p, "the Hot coffee page's partner");   // her model's outfit held before a scene (core_clothing.inl)
    }
    const char* play = "Left click on the beat; W / S intensity; right click on a beat at 90% to finish";
    std::size_t own = 0;
    if (g_hcMenuCar) page.Section("In the car");
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        // a car scene's build for another car (car = front <model>) is a variant of its row, not a row (Order 30)
        if (g_hcScenes[i].pack >= 0 || g_hcScenes[i].car != g_hcMenuCar || g_hcScenes[i].carModel) continue;
        int idx = static_cast<int>(i);
        page.Button(g_hcScenes[i].name, [idx] { HcStart(idx); })
            .Hint(g_hcMenuCar ? std::string(play) + ". In the car: each from their own seat; C: the cabin's views" : play);
        ++own;
    }
    if (!own) page.Button(g_hcMenuCar ? "(no car scenes installed: setup builds them)" : "(no scenes in hotcoffee.ini)", [] {}).Dim();
    // then each scene pack under its name (README.md, Scene packs); not in a car
    int packRows = 0;
    for (std::size_t k = 0; k < g_hcPacks.size() && !g_hcMenuCar; ++k) {
        std::vector<int> mine;
        for (std::size_t i = 0; i < g_hcScenes.size(); ++i)
            if (g_hcScenes[i].pack == static_cast<int>(k) && !g_hcScenes[i].car) mine.push_back(static_cast<int>(i));
        if (mine.empty()) continue;
        const HcPack& pk = g_hcPacks[k];
        hcv::ui::Page& pp = menu.AddPage(pk.name);
        page.Submenu(pk.name + " (" + std::to_string(mine.size()) + ")", pp)
            .Hint("A scene pack" + (pk.author.empty() ? std::string() : " by " + pk.author) + " (packs\\" + pk.id + ")");
        ++packRows;
        for (int idx : mine) pp.Button(g_hcScenes[idx].name, [idx] { HcStart(idx); }).Hint(play);
    }
    HcAddRows(kHcRowsOptions, page);   // (org/registries) the option rows, in their order (plugin/rows/)
    // this item's place on the page: the rows before it (the partner, the car's section, the scenes, the packs, the options)
    const int devAt = static_cast<int>(page.Items().size());
    page.Submenu("Dev", dev).Hint("The cuddle, voice tests, and the options left as they are by default");


    HcAddRows(kHcRowsDev, dev);   // (org/registries) the Dev rows, in their order (plugin/rows/)
    const int reloadAt = static_cast<int>(dev.Items().size());   // this row's place on the Dev page (was a fixed 15: stale)
    dev.Button("Reload hotcoffee.ini", [devAt, reloadAt] {
        LoadHotCoffee();
        Status("hotcoffee.ini: %zu scene(s)", g_hcScenes.size());
        AskRebuild({kRootHotCoffee, devAt, reloadAt});
    });
}
