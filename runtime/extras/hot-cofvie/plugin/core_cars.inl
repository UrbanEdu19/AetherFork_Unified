// Part of hotcofvie_core.cpp: cars, for research (Order 19, 2026-12-14): the seats of a vehicle and who sits in
// them, a person told to get in or out by the game's own tasks, and whether a clip plays on a person seated in a
// vehicle. Nothing here is a feature yet: these are the measurements scenes in cars would be built from.
//
//   carseats [<lo> <hi>]       the vehicle the player sits in (or is getting into), else the nearest one within 10 m
//                              (or the one given): its model, where it is, its box, its seats (free, or who sits
//                              there, the pelvis and heading in the car's own axes), and the bones that say where the
//                              seats, the wheel, the windscreen and the roof are. Read only.
//   carenter <who> <seat>      <who>: `player` or <lo> <hi>; the game's TASK_ENTER_VEHICLE (walks to the door and gets
//                              in; never a warp) into the player's vehicle, else the nearest one within 10 m of them.
//                              Seat -1 is the driver's, 0 the front passenger's, 1 and 2 the back. Behind AdultPed.
//   carleave <who>             the game's TASK_LEAVE_VEHICLE. Behind AdultPed.
//   carclip <who>              one stock clip (a back-seat idle from the story) played on a person seated in a vehicle
//                              for 1 s, then stopped: one verdict line (the task, our clip playing, still seated, how
//                              far the pelvis moved). Behind AdultPed; not while a scene plays.
//   ride <lo> <hi> in|out      (Order 25 2b) riding along: someone with the player (a pickup, a meetup's person, a
//                              companion; the scripts say whom) gets into the front passenger's seat of the car he
//                              drives, or out of the car she sits in, by the game's own tasks (never a warp). Behind
//                              AdultPed; never during a scene of ours or within 20 s after one. One line each time.
// Scenes in cars (Order 25): hotcoffee.ini's `car = front` scenes play with the player at the wheel and the partner
// beside him (core_hotcoffee.inl); here the seating check, the cabin camera (three views and the free one) and the
// Hot coffee page's rebuild when the seating changes.
// Every line starts with the command's name; the car's axes: x to its right, y forward, z up, from its origin.

// The vehicle natives (VISE docs/natives-verified-1.0.2.1.md and ragetools-diff-report.md): handles are 16 bytes (two
// cells), model hashes 64-bit, a vector three cells' worth (x|y, z).
constexpr const char* kCarBones[] = {"seat_dside_f", "seat_pside_f", "seat_dside_r", "seat_pside_r", "steeringwheel",
                                     "windscreen", "windscreen_r", "roof", "chassis", "chassis_dummy", "bodyshell",
                                     "door_dside_f", "door_pside_f", "door_dside_r", "door_pside_r"};
constexpr float kCarNear = 10.0f;   // m: the nearest vehicle within this

// A world point in a car's own axes (x right, y forward, z up), the car at `c` with `headingDeg` (the game's
// convention: forward is (-sin h, cos h)), its pitch and roll left out: the fallback of the one below, and the selftest's.
Vec3f ToCarAxes(const Vec3f& p, const Vec3f& c, float headingDeg) {
    const float h = headingDeg * 0.0174532925f;
    const float fx = -std::sin(h), fy = std::cos(h);   // forward
    const float rx = std::cos(h), ry = std::sin(h);    // right
    const float dx = p.x - c.x, dy = p.y - c.y;
    return {dx * rx + dy * ry, dx * fx + dy * fy, p.z - c.z};
}

std::uint64_t PackXY(const Vec3f& v) {
    return hcv_f2u(v.x) | (static_cast<std::uint64_t>(hcv_f2u(v.y)) << 32);
}

// (2026-12-14, the lead) The same with the car's full rotation, from the game's own transform of the entity
// (GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS, verified-high in VISE's sweep): a car standing tilted (its right side up on
// a low wall, about 40 degrees) read its seats and wheel skewed with the heading alone. The heading-only math when the
// native does not answer.
Vec3f ToCarAxes(const PedKey& veh, const Vec3f& p, const Vec3f& c, float headingDeg) {
    std::uint64_t r[4] = {};
    if (Call("GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", {veh.first, veh.second, PackXY(p), hcv_f2u(p.z)}, r))
        return {hcv_u2f(r[0]), hcv_u2f(r[0] >> 32), hcv_u2f(r[1])};
    return ToCarAxes(p, c, headingDeg);
}

// A point given in a car's axes in the world: the game's own transform (GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS), the
// heading-only math when it does not answer
Vec3f FromCarAxes(const Vec3f& rel, const Vec3f& c, float headingDeg) {
    const float h = headingDeg * 0.0174532925f;
    const float fx = -std::sin(h), fy = std::cos(h), rx = std::cos(h), ry = std::sin(h);
    return {c.x + rel.x * rx + rel.y * fx, c.y + rel.x * ry + rel.y * fy, c.z + rel.z};
}

bool FromCarAxesGame(const PedKey& veh, const Vec3f& rel, Vec3f& out) {
    std::uint64_t r[4] = {};
    if (!Call("GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", {veh.first, veh.second, PackXY(rel), hcv_f2u(rel.z)}, r)) return false;
    out = {hcv_u2f(r[0]), hcv_u2f(r[0] >> 32), hcv_u2f(r[1])};
    return true;
}

Vec3f FromCarAxes(const PedKey& veh, const Vec3f& rel, const Vec3f& c, float headingDeg) {
    Vec3f out;
    return FromCarAxesGame(veh, rel, out) ? out : FromCarAxes(rel, c, headingDeg);
}

// Its pitch (nose up +) and roll (its right side up +), in degrees, from its own axes in the world: the line said "pitch
// -0.1 roll -0.6" for a car tilted about 40 degrees (the game's rotation is in radians, as its heading). False when the
// native does not answer.
bool CarTilt(const PedKey& veh, float& pitch, float& roll) {
    Vec3f o, f, rt;
    if (!FromCarAxesGame(veh, {0.0f, 0.0f, 0.0f}, o) || !FromCarAxesGame(veh, {0.0f, 1.0f, 0.0f}, f) ||
        !FromCarAxesGame(veh, {1.0f, 0.0f, 0.0f}, rt)) return false;
    pitch = std::asin(std::clamp(f.z - o.z, -1.0f, 1.0f)) * 57.2957795f;
    roll = std::asin(std::clamp(rt.z - o.z, -1.0f, 1.0f)) * 57.2957795f;
    return true;
}

float AngleDiff(float a, float b) {   // a - b in -180..180
    float d = std::fmod(a - b + 540.0f, 360.0f) - 180.0f;
    return d;
}

std::string CarHandle(std::uint64_t r0, std::uint64_t r1) {
    char b[40];
    std::snprintf(b, sizeof b, "%016llX %016llX", static_cast<unsigned long long>(r0), static_cast<unsigned long long>(r1));
    return b;
}

bool InAnyVehicle(const PedKey& p) {
    std::uint64_t r[4] = {};
    return p.first && Call("IS_PED_IN_ANY_VEHICLE", {p.first, p.second, 0, 0, 0}, r) && (r[0] & 0xFF);
}

// The vehicle a person sits in or is getting into (0 0: none)
PedKey VehicleOf(const PedKey& p) {
    std::uint64_t r[4] = {};
    if (!p.first || !Call("GET_VEHICLE_PED_IS_USING", {p.first, p.second, 0}, r)) return {0, 0};
    return {r[0], r[1]};
}

// Who sits in a seat of a vehicle (-1 the driver's, 0 the front passenger's): GET_PED_IN_VEHICLE_SEAT, as carseats reads
bool CarSeatIs(const PedKey& veh, int seat, const PedKey& who) {
    std::uint64_t r[4] = {};
    return veh.first && who.first && Call("GET_PED_IN_VEHICLE_SEAT", {veh.first, veh.second,
                                          static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, r) && PedKey{r[0], r[1]} == who;
}

float SpeedOf(const PedKey& e) {   // m/s (GET_ENTITY_SPEED, verified h->f32)
    std::uint64_t r[4] = {};
    return e.first && Call("GET_ENTITY_SPEED", {e.first, e.second}, r) ? hcv_u2f(r[0]) : 0.0f;
}

// (Order 25) The car a scene in a car plays in: the player in its driver's seat and `partner` in its front passenger's
// (both seated, not getting in or out); with `still`, the car standing too (under 1 m/s). {0, 0} and why not.
PedKey CarPairSeated(const PedKey& partner, std::string* why, bool still) {
    auto no = [why](const char* w) { if (why) *why = w; return PedKey{0, 0}; };
    const PedKey me = PlayerPed();
    if (!InAnyVehicle(me)) return no("sit in the driver's seat with your partner beside you");
    const PedKey veh = VehicleOf(me);
    if (!veh.first || !CarSeatIs(veh, -1, me)) return no("you are not in the driver's seat");
    if (!partner.first || !CarSeatIs(veh, 0, partner) || !InAnyVehicle(partner)) return no("your partner is not in the front passenger's seat");
    if (still && SpeedOf(veh) > 1.0f) return no("stop the car first");
    return veh;
}

// The nearest vehicle within `radius` of a point (any model); flags 70 (GTA V's cars), then 127 (anything)
PedKey NearestVehicle(const Vec3f& at, float radius, int& flagsUsed) {
    for (int flags : {70, 127}) {
        std::uint64_t r[4] = {};
        const std::uint64_t xy = hcv_f2u(at.x) | (static_cast<std::uint64_t>(hcv_f2u(at.y)) << 32);
        if (Call("GET_CLOSEST_VEHICLE", {xy, hcv_f2u(at.z), hcv_f2u(radius), 0, static_cast<std::uint64_t>(flags)}, r) &&
            (r[0] || r[1]) && PedExists({r[0], r[1]})) {
            flagsUsed = flags;
            return {r[0], r[1]};
        }
    }
    flagsUsed = 0;
    return {0, 0};
}

std::uint64_t ModelOf64(const PedKey& e) {
    std::uint64_t r[4] = {};
    return e.first && Call("GET_ENTITY_MODEL", {e.first, e.second}, r) ? r[0] : 0;
}

// `player` or <lo> <hi> from the words at `at`; false when neither
bool WhoArg(const std::vector<std::string>& tok, std::size_t at, PedKey& who, std::string& name, std::size_t& next) {
    if (tok.size() > at && Lower(tok[at]) == "player") {
        who = PlayerPed(), name = "the player", next = at + 1;
        return true;
    }
    if (tok.size() > at + 1 && tok[at].size() == 16 && tok[at + 1].size() == 16) {
        who = {std::strtoull(tok[at].c_str(), nullptr, 16), std::strtoull(tok[at + 1].c_str(), nullptr, 16)};
        name = HandleText(who), next = at + 2;
        return true;
    }
    return false;
}

void CarSeatsCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    const PedKey me = PlayerPed();
    PedKey veh{0, 0};
    std::string how;
    Vec3f myAt;
    float myH = 0.0f;
    PosOf(me, myAt, myH);
    if (tok.size() >= 2) {
        veh = {std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)};
        how = "the one given";
    } else if ((veh = VehicleOf(me)).first) {
        how = InAnyVehicle(me) ? "the player sits in it" : "the player is getting into it";
    } else {
        // `carseats <metres>`: the nearest within that far (the lead, in the game: to find a car to walk or go to)
        const float radius = tok.size() == 1 && std::atof(tok[0].c_str()) > 0.0 ? static_cast<float>(std::atof(tok[0].c_str())) : kCarNear;
        int flags = 0;
        veh = NearestVehicle(myAt, radius, flags);
        how = "the nearest within " + std::to_string(static_cast<int>(radius)) + " m (flags " + std::to_string(flags) + ")";
        if (!veh.first || !PedExists(veh)) { Log("carseats: no vehicle (the player is in none, none within %.0f m)", radius); return; }
    }
    if (!veh.first || !PedExists(veh)) { Log("carseats: no vehicle (the player is in none, none within %.0f m)", kCarNear); return; }
    Vec3f c;
    float h = 0.0f;
    PosOf(veh, c, h);
    std::uint64_t rot[4] = {}, r[4] = {};
    Call("GET_ENTITY_ROTATION", {veh.first, veh.second, 2}, rot);
    float pitch = 0.0f, roll = 0.0f;
    const bool tilt = CarTilt(veh, pitch, roll);
    const std::uint64_t model = ModelOf64(veh);
    std::uint32_t label = 0;
    if (Call("GET_DISPLAY_NAME_FROM_VEHICLE_MODEL", {model}, r)) label = static_cast<std::uint32_t>(r[0]);
    const float away = std::sqrt((c.x - myAt.x) * (c.x - myAt.x) + (c.y - myAt.y) * (c.y - myAt.y) + (c.z - myAt.z) * (c.z - myAt.z));
    // pitch and roll in degrees from its axes (the game's own rotation after them, raw: radians); the positions below
    // are in its axes with the full rotation, so a car on a slope reads as on the flat ("tilted" when either is over 5)
    Log("carseats: vehicle %s (%s), model %016llX (display name hash %08X), %.1f m from the player; at %.2f %.2f %.2f heading %.0f, "
        "pitch %.1f roll %.1f%s (the game's rotation %.3f %.3f)", HandleText(veh).c_str(), how.c_str(), static_cast<unsigned long long>(model),
        label, away, c.x, c.y, c.z, h, pitch, roll, !tilt ? " (not read: the heading alone)" : std::fabs(pitch) > 5.0f ||
        std::fabs(roll) > 5.0f ? " (tilted)" : "", hcv_u2f(rot[0]), hcv_u2f(rot[0] >> 32));
    // the model's box: two out vectors (16 bytes each in this game; the buffers are larger to be safe)
    alignas(16) float mn[8] = {}, mx[8] = {};
    if (Call("GET_MODEL_DIMENSIONS", {model, reinterpret_cast<std::uint64_t>(mn), reinterpret_cast<std::uint64_t>(mx)}, r))
        Log("carseats: box min %.2f %.2f %.2f, max %.2f %.2f %.2f (the car's axes): %.2f m wide, %.2f m long, %.2f m high "
            "(raw %.2f %.2f %.2f %.2f | %.2f %.2f %.2f %.2f)", mn[0], mn[1], mn[2], mx[0], mx[1], mx[2], mx[0] - mn[0], mx[1] - mn[1],
            mx[2] - mn[2], mn[0], mn[1], mn[2], mn[3], mx[0], mx[1], mx[2], mx[3]);
    else
        Log("carseats: box: the game did not answer");
    int seats = -1, passengers = -1;
    if (Call("GET_VEHICLE_MODEL_NUMBER_OF_SEATS", {model}, r)) seats = static_cast<std::int32_t>(r[0]);
    if (Call("GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", {veh.first, veh.second}, r)) passengers = static_cast<std::int32_t>(r[0]);
    Log("carseats: seats %d (the model), passengers %d at most", seats, passengers);
    const int last = std::clamp(passengers >= 0 ? passengers - 1 : seats - 2, -1, 14);
    for (int seat = -1; seat <= last; ++seat) {
        std::uint64_t f[4] = {}, p[4] = {};
        const bool free = Call("IS_VEHICLE_SEAT_FREE", {veh.first, veh.second, static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, f) &&
                          (f[0] & 0xFF);
        Call("GET_PED_IN_VEHICLE_SEAT", {veh.first, veh.second, static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, p);
        const PedKey ped{p[0], p[1]};
        const char* which = seat == -1 ? "the driver's" : seat == 0 ? "the front passenger's" : "a back seat";
        if (!ped.first || !PedExists(ped)) {
            Log("carseats: seat %d (%s): %s", seat, which, free ? "free" : "not free, nobody read in it");
            continue;
        }
        bool ok = false;
        Vec3f pel = BoneAt(ped, "skel_pelvis", ok), at;
        float ph = 0.0f;
        PosOf(ped, at, ph);
        if (!ok) pel = at;
        const Vec3f rel = ToCarAxes(veh, pel, c, h), own = ToCarAxes(veh, at, c, h);
        // (Order 25) her own place (the entity's) beside the pelvis: a seated ped plays a clip from it (tools/car_build.py)
        Log("carseats: seat %d (%s): %s, model %08X%s; pelvis at %.2f %.2f %.2f (the car's axes), heading %+.0f against the car; "
            "entity at %.2f %.2f %.2f", seat, which, HandleText(ped).c_str(), ModelOf(ped), ped == me ? " (the player)" : "", rel.x,
            rel.y, rel.z, AngleDiff(ph, h), own.x, own.y, own.z);
    }
    std::string bones;
    for (const char* b : kCarBones) {
        bool ok = false;
        const Vec3f at = BoneAt(veh, b, ok);
        if (!ok) continue;
        const Vec3f rel = ToCarAxes(veh, at, c, h);
        char line[96];
        std::snprintf(line, sizeof line, "%s %.2f %.2f %.2f; ", b, rel.x, rel.y, rel.z);
        bones += line;
    }
    Log("carseats: bones (the car's axes): %s", bones.empty() ? "none of the known names found" : bones.c_str());
}

// `carroof down|up|state` (the lead, 2026-12-14; the owner: a convertible, to see inside): the roof of the car the
// player sits in, else the nearest within 10 m: lowered or raised by the game's own natives (not at once: its own
// motion), and its state said (the game's number).
void CarRoofCommand(const std::string& arg) {
    const PedKey me = PlayerPed();
    PedKey veh = VehicleOf(me);
    if (!veh.first) {
        Vec3f at;
        float h = 0.0f;
        int flags = 0;
        if (PosOf(me, at, h)) veh = NearestVehicle(at, kCarNear, flags);
    }
    if (!veh.first || !PedExists(veh)) { Log("carroof: no vehicle (the player is in none, none within %.0f m)", kCarNear); return; }
    std::uint64_t r[4] = {};
    const bool conv = Call("IS_VEHICLE_A_CONVERTIBLE", {veh.first, veh.second, 0}, r) && (r[0] & 0xFF);
    const std::string what = Lower(arg);
    bool asked = false;
    if (what == "down") asked = Call("LOWER_CONVERTIBLE_ROOF", {veh.first, veh.second, 0}, r);
    else if (what == "up") asked = Call("RAISE_CONVERTIBLE_ROOF", {veh.first, veh.second, 0}, r);
    r[0] = 0;
    const bool got = Call("GET_CONVERTIBLE_ROOF_STATE", {veh.first, veh.second}, r);
    Log("carroof %s: vehicle %s: a convertible %s; %s; roof state %s%d", what.empty() ? "state" : what.c_str(),
        CarHandle(veh.first, veh.second).c_str(), conv ? "yes" : "no",
        what == "down" || what == "up" ? (asked ? "asked" : "the native did not answer") : "nothing asked", got ? "" : "not read ",
        static_cast<int>(r[0] & 0xFFFFFFFF));
}

void CarEnterLeaveCommand(const std::string& c, const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    PedKey who{0, 0};
    std::string name;
    std::size_t next = 0;
    if (!WhoArg(tok, 0, who, name, next)) { Log(c == "carenter" ? "carenter player|<lo> <hi> <seat>" : "carleave player|<lo> <hi>"); return; }
    if (!PedAlive(who)) { Log("%s %s: no such person", c.c_str(), name.c_str()); return; }
    if (!AdultPed(who)) { Log("%s %s: refused (the adult check)", c.c_str(), name.c_str()); return; }
    if (HcActive() && (who == g_hc.partner || who == PlayerPed())) { Log("%s %s: not now (a scene)", c.c_str(), name.c_str()); return; }
    std::uint64_t r[4] = {};
    if (c == "carleave") {
        const PedKey veh = VehicleOf(who);
        if (!veh.first) { Log("carleave %s: not in a vehicle", name.c_str()); return; }
        Call("TASK_LEAVE_VEHICLE", {who.first, who.second, veh.first, veh.second, 0, 0, 0, 0, 0}, r);
        Log("carleave %s: told to get out of vehicle %s (TASK_LEAVE_VEHICLE given)", name.c_str(), HandleText(veh).c_str());
        return;
    }
    if (tok.size() <= next) { Log("carenter player|<lo> <hi> <seat>"); return; }
    const int seat = std::atoi(tok[next].c_str());
    PedKey veh = VehicleOf(PlayerPed());
    std::string how = "the player's";
    Vec3f at;
    float hd = 0.0f;
    PosOf(who, at, hd);
    if (!veh.first || who == PlayerPed()) {
        int flags = 0;
        veh = NearestVehicle(at, kCarNear, flags);
        how = "the nearest to them";
    }
    if (!veh.first) { Log("carenter %s: no vehicle within %.0f m", name.c_str(), kCarNear); return; }
    std::uint64_t f[4] = {}, p[4] = {};
    Call("IS_VEHICLE_SEAT_FREE", {veh.first, veh.second, static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, f);
    if (!(f[0] & 0xFF)) {
        Call("GET_PED_IN_VEHICLE_SEAT", {veh.first, veh.second, static_cast<std::uint64_t>(static_cast<std::int64_t>(seat))}, p);
        Log("carenter %s: seat %d of vehicle %s is not free (%s)", name.c_str(), seat, HandleText(veh).c_str(),
            p[0] || p[1] ? HandleText({p[0], p[1]}).c_str() : "nobody read in it");
        return;
    }
    Vec3f vc;
    float vh = 0.0f;
    PosOf(veh, vc, vh);
    const float away = std::sqrt((vc.x - at.x) * (vc.x - at.x) + (vc.y - at.y) * (vc.y - at.y));
    // (ped, vehicle, timeout ms, seat, speed, flags): flags 1 (resume if interrupted); never 16 (the warp)
    Call("TASK_ENTER_VEHICLE", {who.first, who.second, veh.first, veh.second, 10000, static_cast<std::uint64_t>(static_cast<std::int64_t>(seat)),
                                hcv_f2u(1.0f), 1}, r);
    Log("carenter %s: told to get into seat %d of vehicle %s (%s, model %016llX, %.1f m away; TASK_ENTER_VEHICLE given, no warp)",
        name.c_str(), seat, HandleText(veh).c_str(), how.c_str(), static_cast<unsigned long long>(ModelOf64(veh)), away);
}

// `ride <lo> <hi> in|out` (Order 25 2b, the lead): riding along with the player. The scripts (hotcofvie_lead.luau) say
// whom (someone with him: a pickup paid for, a meetup's person, a companion) and when (he sits at a car's wheel and she
// is on foot; he is on foot and she sits in a car); here the rules: the game's own tasks (TASK_ENTER_VEHICLE into the
// front passenger's seat of the car he drives, flags 1, never 16 the warp; TASK_LEAVE_VEHICLE), behind AdultPed, never
// while a scene of ours plays nor within 20 s of one's end (JustOutLeft), one line each time.
// `carnear [<m>]` (Order 25 2c; a quiet ask: the street pickup asks whether a car stands near when she joins): the
// nearest vehicle within m metres of the player (10 by default), one line: "carnear: <lo> <hi> <d> m (the player in it:
// yes|no)" or "carnear: none within <m> m". Reads only.
void CarNearCommand(const std::string& arg) {
    const float radius = std::atof(arg.c_str()) > 0.0 ? static_cast<float>(std::atof(arg.c_str())) : kCarNear;
    const PedKey me = PlayerPed();
    Vec3f at, vc;
    float h = 0.0f, vh = 0.0f;
    if (!PosOf(me, at, h)) { Log("carnear: the player's place was not read"); return; }
    PedKey veh = InAnyVehicle(me) ? VehicleOf(me) : PedKey{0, 0};
    int flags = 0;
    if (!veh.first) veh = NearestVehicle(at, radius, flags);
    if (!veh.first || !PosOf(veh, vc, vh)) { Log("carnear: none within %.0f m", radius); return; }
    Log("carnear: %s %.1f m (the player in it: %s)", HandleText(veh).c_str(),
        std::sqrt((vc.x - at.x) * (vc.x - at.x) + (vc.y - at.y) * (vc.y - at.y) + (vc.z - at.z) * (vc.z - at.z)),
        InAnyVehicle(me) ? "yes" : "no");
}

// `carpair` (Order 26; a quiet ask: the scripts' car scene line): "carpair: yes <lo> <hi>" when a car scene could start
// now (the player at the wheel of a standing car, his partner beside him, no scene playing), else "carpair: no (<why>)"
void CarPairCommand() {
    if (!g_hcCoffeePrompt) { Log("carpair: no (Hot coffee prompt is off)"); return; }
    if (HcActive() || CuddleOn()) { Log("carpair: no (a scene plays)"); return; }
    bool story = false;
    const PedKey pt = Partner(story);
    std::string why = "you have no partner";
    const PedKey veh = pt.first ? CarPairSeated(pt, &why, true) : PedKey{0, 0};
    if (!veh.first) { Log("carpair: no (%s)", why.c_str()); return; }
    Log("carpair: yes %016llX %016llX", static_cast<unsigned long long>(pt.first), static_cast<unsigned long long>(pt.second));
}

bool CarSceneOn();   // the `carscene` test plays (below)

void RideCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    PedKey who{0, 0};
    std::string name;
    std::size_t next = 0;
    if (!WhoArg(tok, 0, who, name, next) || who == PlayerPed() || tok.size() <= next || (Lower(tok[next]) != "in" && Lower(tok[next]) != "out")) {
        Log("ride <lo> <hi> in|out");
        return;
    }
    const bool in = Lower(tok[next]) == "in";
    const char* way = in ? "in" : "out";
    if (!PedAlive(who)) { Log("ride %s %s: no such person", name.c_str(), way); return; }
    if (!AdultPed(who)) { Log("ride %s %s: refused (the adult check)", name.c_str(), way); return; }
    if (HcActive() || CuddleOn() || CarSceneOn()) { Log("ride %s %s: not now (a scene plays)", name.c_str(), way); return; }
    if (const DWORD left = JustOutLeft(who)) {
        Log("ride %s %s: not now (a scene ended: %lu s to go)", name.c_str(), way, static_cast<unsigned long>((left + 999) / 1000));
        return;
    }
    std::uint64_t r[4] = {};
    if (!in) {
        const PedKey veh = VehicleOf(who);
        if (!veh.first || !InAnyVehicle(who)) { Log("ride %s out: not in a vehicle", name.c_str()); return; }
        Call("TASK_LEAVE_VEHICLE", {who.first, who.second, veh.first, veh.second, 0, 0, 0, 0, 0}, r);
        Log("ride %s: gets out of car %s (the game's task)", name.c_str(), HandleText(veh).c_str());
        return;
    }
    const PedKey me = PlayerPed(), veh = VehicleOf(me);
    if (!veh.first || !InAnyVehicle(me) || !CarSeatIs(veh, -1, me)) { Log("ride %s in: stays: the player is not at a car's wheel", name.c_str()); return; }
    // (2026-12-14, the lead) only once he is seated: given while he was still getting in, he stopped by the open door
    // and stood there (IS_PED_SITTING_IN_VEHICLE, corroborated in VISE's sweep; no answer: as before)
    std::uint64_t st[4] = {};
    if (Call("IS_PED_SITTING_IN_VEHICLE", {me.first, me.second, veh.first, veh.second}, st) && !(st[0] & 0xFF)) {
        Log("ride %s in: not yet (the player is still getting in)", name.c_str());
        return;
    }
    if (InAnyVehicle(who)) { Log("ride %s in: already in a vehicle", name.c_str()); return; }
    std::uint64_t f[4] = {};
    if (!Call("IS_VEHICLE_SEAT_FREE", {veh.first, veh.second, 0}, f) || !(f[0] & 0xFF)) {
        Log("ride %s in: stays: the front passenger's seat of car %s is taken", name.c_str(), HandleText(veh).c_str());
        return;
    }
    Vec3f at, vc;
    float h = 0.0f, vh = 0.0f;
    PosOf(who, at, h);
    PosOf(veh, vc, vh);
    Call("TASK_ENTER_VEHICLE", {who.first, who.second, veh.first, veh.second, 20000, 0, hcv_f2u(1.0f), 1}, r);
    Log("ride %s: gets into the front passenger's seat of the player's car %s (the game's task, no warp; %.1f m away)", name.c_str(),
        HandleText(veh).c_str(), std::sqrt((vc.x - at.x) * (vc.x - at.x) + (vc.y - at.y) * (vc.y - at.y)));
}

void CarClipCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    PedKey who{0, 0};
    std::string name;
    std::size_t next = 0;
    if (!WhoArg(tok, 0, who, name, next)) { Log("carclip player|<lo> <hi>"); return; }
    if (!PedAlive(who)) { Log("carclip %s: no such person", name.c_str()); return; }
    if (!AdultPed(who)) { Log("carclip %s: refused (the adult check)", name.c_str()); return; }
    if (HcActive()) { Log("carclip %s: not while a scene plays", name.c_str()); return; }
    if (!InAnyVehicle(who)) { Log("carclip %s: not seated in a vehicle", name.c_str()); return; }
    const PedKey veh = VehicleOf(who);
    bool ok = false;
    const Vec3f before = BoneAt(who, "skel_pelvis", ok);
    const std::uint32_t dict = NameHash("scripted@story@bil_confr@ig9_backseat_dj"), clip = NameHash("base_idle_a_giorgio");
    AnimOpts o;
    o.loop = true;
    const int st = PlaySolo(who, dict, clip, o);
    if (st < 0) { Log("carclip %s: the clip's dictionary did not load", name.c_str()); return; }
    hcv::wait(1000);
    const bool playing = PlayingAnim(who, dict, clip);
    const int status = AnimStatus(who);
    const bool seated = InAnyVehicle(who);
    bool ok2 = false;
    const Vec3f during = BoneAt(who, "skel_pelvis", ok2);
    const float moved = ok && ok2 ? std::sqrt((during.x - before.x) * (during.x - before.x) + (during.y - before.y) * (during.y - before.y) +
                                              (during.z - before.z) * (during.z - before.z)) : -1.0f;
    std::uint64_t r[4] = {};
    Call("STOP_ANIM_TASK", {who.first, who.second, dict, clip, hcv_f2u(g_animBlend)}, r);
    hcv::wait(600);
    const bool seatedAfter = InAnyVehicle(who);
    const char* verdict = playing && seated ? "plays seated" : playing ? "plays, but she is no longer seated"
                                             : seated ? "does not play (the vehicle's own task wins)" : "does not play, and she left the seat";
    Log("carclip %s: %s: in vehicle %s; task status %d, our clip %s after 1 s, seated %s, the pelvis moved %.2f m; stopped, seated "
        "after %s", name.c_str(), verdict, HandleText(veh).c_str(), status, playing ? "playing" : "not playing", seated ? "yes" : "no",
        moved, seatedAfter ? "yes" : "no");
}


// ---------------------------------------------------------------- `carscene` (Order 25, a test)
// Both seated in one car, the player in the driver's seat and the selected person in the front passenger's: a car scene
// built by tools/car_build.py on a measured car (carlap, caroral: data/<name>_a.viap his, _b.viap hers, each part from
// its own seat) patched onto the scenes' own loop clip and played on both where they sit (no origin: a seated ped plays
// from its own place), looped, for 20 s or until `carscene stop`; no undress in this first version. Behind
// AdultPartner and the consent gate as any scene. Not in the scene list, the packs or the release check.
//   carscene <name>        start; one line: what was played, and after 1 s whether both are seated and play it
//   carscene stop          stop (both clips stopped where they sit); one line: seated after
//   carscene cam 1|2|0     the cabin camera: 1 from the windscreen looking back at both, 2 from the passenger's window
//                          across, 0 the game's camera (our script camera, placed in the car's axes)
constexpr const char* kCarSceneDict = "scripted@safehouse@partner_interactions@ch1@bed@jason";   // the scenes' template
constexpr DWORD kCarSceneLongest = 20000;
struct CarScene {
    bool on = false;
    std::string name;
    PedKey veh{0, 0}, partner{0, 0};
    DWORD startedAt = 0;
    bool checked = false;
    int cam = 0;
    Vec3f screen{0.0f, 0.62f, 0.68f};   // the windscreen's bone (the car's axes), when the car has one
    Vec3f front{0.0f, 0.16f, 0.07f};    // the front seats' bones' middle (the measured sedan's, when it has none)
    Vec3f rear{0.0f, -0.70f, 0.07f};    // the back seats' bones' middle (else 0.86 m behind the front's)
} g_carScene;
bool CarSceneOn() { return g_carScene.on; }
int g_hcCarView = 1;   // a scene in a car's cabin view: 1, 2, 3, 0 the free one (C cycles them)

// The cabin's bones in the car's axes (the windscreen, the seats' middles) for the camera's views
void CarCabinRead(const PedKey& veh) {
    Vec3f c;
    float h = 0.0f;
    if (!PosOf(veh, c, h)) return;
    auto bone = [&](const char* name, Vec3f& out) {
        bool ok = false;
        const Vec3f at = BoneAt(veh, name, ok);
        if (ok) out = ToCarAxes(veh, at, c, h);
        return ok;
    };
    Vec3f a, b;
    bone("windscreen", g_carScene.screen);
    if (bone("seat_dside_f", a) && bone("seat_pside_f", b)) g_carScene.front = {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
    if (bone("seat_dside_r", a) && bone("seat_pside_r", b)) g_carScene.rear = {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
    else g_carScene.rear = {g_carScene.front.x, g_carScene.front.y - 0.86f, g_carScene.front.z};
}

bool CarCamOn() { return g_carScene.cam != 0 && g_carScene.veh.first && PedExists(g_carScene.veh); }

// Where the cabin camera stands and looks (the car's axes): 1 from the windscreen's middle, a little toward the driver's
// side and away from her, looking back between the seats at the driver's (2026-12-14, the lead: from the bone straight
// back it looked at the empty passenger seat in carlap and stood inside her in caroral); 2 from inside the
// passenger's window across at the driver's seat; 3 (the lead) from the middle of the back seat, at a seated head's
// height, looking forward between the front seats
void CarCamView(int view, const CarScene& cab, Vec3f& eye, Vec3f& look, float& fov) {
    if (view == 1) {
        eye = {cab.screen.x - 0.13f, cab.screen.y - 0.10f, cab.screen.z - 0.02f};
        look = {-0.30f, -0.10f, 0.30f};
        fov = 75.0f;
    } else if (view == 3) {
        eye = {cab.rear.x, cab.rear.y + 0.05f, cab.rear.z + 0.62f};
        look = {cab.front.x - 0.05f, cab.front.y + 0.45f, cab.front.z + 0.28f};
        fov = 70.0f;
    } else {
        eye = {0.78f, 0.05f, 0.58f};
        look = {-0.30f, 0.0f, 0.30f};
        fov = 62.0f;
    }
}

const char* CarCamName(int view) {
    return view == 1 ? "the cabin, from the windscreen" : view == 2 ? "the cabin, from her window" : view == 3 ? "the cabin, from the back seat"
                                                                                                            : "free";
}

// A scene in a car (core_hotcoffee.inl): its camera the cabin's (the view it had last, 1 at first), until it ends
void CarCamBegin(const PedKey& veh) {
    g_carScene.veh = veh;
    CarCabinRead(veh);
    if (g_hcCarView < 0 || g_hcCarView > 3) g_hcCarView = 1;
    g_carScene.cam = g_hcCarView;
    Log("hotcoffee: the cabin camera: %s (C: the next view; seats front %.2f %.2f %.2f, back %.2f %.2f %.2f)", CarCamName(g_hcCarView),
        g_carScene.front.x, g_carScene.front.y, g_carScene.front.z, g_carScene.rear.x, g_carScene.rear.y, g_carScene.rear.z);
}

void CarCamEnd() {
    g_carScene.cam = 0;
    if (!g_carScene.on) g_carScene.veh = {0, 0};
}

// C in a scene in a car: the cabin's three views, then the free one
void CarCamCycle() {
    g_hcCarView = (g_hcCarView + 1) % 4;
    g_carScene.cam = g_hcCarView;
    Log("camera: now %s", CarCamName(g_hcCarView));
    Status("Camera: %s", CarCamName(g_hcCarView));
}

// The Hot coffee page, while it is open: built again when the pair's seating in a car changes (its car scenes then,
// and only those; else none of them)
void CarMenuTick() {
    static DWORD last = 0;
    if (!g_menu || !g_menu->IsOpen() || HcActive()) return;
    const DWORD now = GetTickCount();
    if (now - last < 500) return;
    last = now;
    bool story = false;
    const PedKey p = Partner(story);
    const bool seated = p.first && CarPairSeated(p, nullptr, false).first;
    if (seated == g_hcMenuCar) return;
    g_hcMenuCar = seated;
    Log("hotcoffee: the page built again: %s", seated ? "the pair sits in a car (its car scenes)" : "out of the car");
    AskRebuild(MenuPath());
}

// (2026-12-15, the owner: "camera in car looks to be clipping characters or steering wheel") A cabin view kept out of
// the pair's bodies and the wheel. In the Windsor's facing-away scene the windscreen's view stood 15 cm from the wheel's
// rim and inside her back as she leaned on it. Each view has its own place first and then others, each farther from
// the seats; the first whose place is kCabinGap clear of both bodies (their capsules,
// core_camera.inl's PairBodies) and of the wheel, with the near part of its line to the seats clear too, is taken (none clear: the one
// farthest from the bodies; a place over the bonnet looking in through the glass was tried and dropped: the dash and
// the glass's reflections filled it).
// Looked at again twice a second; another is taken only when the one in use failed twice running (a stroke passes).
// `carscene camfit 0|1` (tests): off / on; `carscene cam` says which place is in use.
struct CabinTry {
    Vec3f eye, look;
    float fov;
};
struct CabinFit {
    int view = -1, pick = 0, failed = 0;
    DWORD checked = 0;
    PedKey veh{0, 0};
    bool headDown = false;   // one's head at the other's lap (oral): the windscreen's view from over the wheel first
};
CabinFit g_cabinFit;
bool g_cabinFitOn = true;
int g_cabinForce = 0;   // `carscene place N` (tests): that place of the view, 0 the fit's own choice
constexpr float kCabinGap = 0.26f;   // 0.20 let the windscreen's own place stand with her flank filling a third of the picture

std::vector<CabinTry> CabinTries(int view, const CarScene& cab, bool headDown) {
    Vec3f eye, look;
    float fov = 60.0f;
    CarCamView(view, cab, eye, look, fov);
    std::vector<CabinTry> out{{eye, look, fov}};
    if (view == 1) {
        // its first place (from the windscreen's bone, a little toward the driver's side) stood 15 cm from the wheel's
        // rim, the rim across the picture and whoever leans over it in the lens (the Windsor, 2026-12-15: every scene;
        // the capsules passed it): not used any more
        // With one's head at the other's lap (oral) her hips stand high on her seat and fill the corner's and the roof's
        // pictures (seen the same day): from over the wheel first then, which shows her head and him.
        out.clear();
        const CabinTry corner{{cab.screen.x + 0.38f, cab.screen.y - 0.12f, cab.screen.z - 0.09f}, look, 70.0f};   // her side's corner, under the mirror
        const CabinTry overWheel{{cab.screen.x - 0.24f, cab.screen.y - 0.18f, cab.screen.z + 0.15f}, look, 78.0f};   // over the wheel, down at his lap
        out.push_back(headDown ? overWheel : corner);
        out.push_back(headDown ? corner : overWheel);
        out.push_back({{cab.screen.x + 0.06f, cab.screen.y - 0.30f, cab.screen.z + 0.15f}, look, 78.0f});   // under the roof, looking down
    } else if (view == 3) {
        out.push_back({{cab.rear.x + 0.38f, eye.y, eye.z}, look, fov});         // behind her seat
        out.push_back({{cab.rear.x - 0.38f, eye.y, eye.z}, look, fov});         // behind his
        out.push_back({{cab.rear.x + 0.38f, eye.y - 0.20f, eye.z + 0.08f}, look, fov});
    } else {
        out.push_back({{eye.x, eye.y + 0.38f, eye.z + 0.04f}, look, fov});      // forward, by the front pillar
        out.push_back({{eye.x, eye.y - 0.38f, eye.z + 0.04f}, look, fov});      // back, by the middle pillar
        out.push_back({{eye.x + 0.70f, eye.y + 0.25f, eye.z + 0.15f}, look, 42.0f});   // outside her window
    }
    return out;
}

// The place of the view in use (the car's axes), kept out of the bodies and the wheel
CabinTry CabinPick(const Vec3f& c, float h) {
    CabinFit& f = g_cabinFit;
    const DWORD now = GetTickCount();
    bool fresh = f.view != g_carScene.cam || f.veh != g_carScene.veh;
    if (fresh) f = CabinFit{g_carScene.cam, 0, 0, 0, g_carScene.veh, false};
    if (fresh || now - f.checked >= 500) {   // one's head at the other's lap?
        bool a = false, b = false, c2 = false, d = false;
        const PedKey me = PlayerPed(), her = g_hc.partner.first ? g_hc.partner : g_carScene.partner;
        const Vec3f myHead = BoneAt(me, "skel_head", a), myHips = BoneAt(me, "skel_pelvis", b);
        const Vec3f herHead = BoneAt(her, "skel_head", c2), herHips = BoneAt(her, "skel_pelvis", d);
        auto near3 = [](const Vec3f& p, const Vec3f& q) {
            return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z)) < 0.40f;
        };
        const bool down = a && b && c2 && d && (near3(herHead, myHips) || near3(myHead, herHips));
        if (down != f.headDown) {
            f.headDown = down;
            f.pick = 0, f.failed = 0;
            fresh = true;
        }
    }
    const std::vector<CabinTry> tries = CabinTries(g_carScene.cam, g_carScene, f.headDown);
    if (g_cabinForce >= 1 && g_cabinForce <= static_cast<int>(tries.size())) return tries[g_cabinForce - 1];   // `carscene place N`
    if (!g_cabinFitOn) return tries[0];   // each view's first place
    if (fresh || now - f.checked >= 500) {
        f.checked = now;
        std::vector<BodySeg> segs = PairBodies();
        bool okWheel = false;
        const Vec3f wheel = BoneAt(g_carScene.veh, "steeringwheel", okWheel);
        if (okWheel) segs.push_back({wheel, wheel, 0.14f});   // round its middle: the rim may be in the picture, not in the lens
        float gapOf = 0.0f;
        auto clear = [&](const CabinTry& t) {
            const Vec3f eye = FromCarAxes(g_carScene.veh, t.eye, c, h), look = FromCarAxes(g_carScene.veh, t.look, c, h);
            gapOf = BodyGap(eye, segs);
            // (with a head at a lap the view from over the wheel is taken from 0.15 m: the sedan's smaller cabin gave it
            // 0.20, and the corner's picture there was her hips)
            if (gapOf < (f.headDown && g_carScene.cam == 1 && &t == &tries[0] ? 0.15f : kCabinGap)) return false;
            for (int i = 1; i <= 3; ++i) {   // the near quarter of its line: nothing of them in the lens (40 % refused the
                                             // view from over the wheel for his arm on it, the best one for oral)
                const float k = 0.0833f * static_cast<float>(i);
                if (BodyGap({eye.x + (look.x - eye.x) * k, eye.y + (look.y - eye.y) * k, eye.z + (look.z - eye.z) * k}, segs) < 0.0f)
                    return false;
            }
            return true;
        };
        const int n = static_cast<int>(tries.size());
        if (f.pick >= n) f.pick = 0;
        if (segs.empty() || clear(tries[f.pick])) {
            f.failed = 0;
        } else if (++f.failed >= (fresh ? 1 : 2)) {
            int pick = -1, farthest = 0;   // none clear: the one farthest from the bodies
            float far3 = -9.0f;
            std::string gaps;
            for (int i = 0; i < n; ++i) {
                const bool ok = clear(tries[i]);
                char b[24];
                std::snprintf(b, sizeof b, " %d:%.2f%s", i + 1, gapOf, ok ? "" : gapOf >= kCabinGap ? "(line)" : "");
                gaps += b;
                if (ok) { pick = i; break; }
                if (gapOf > far3) far3 = gapOf, farthest = i;
            }
            if (pick < 0) pick = farthest;
            Log("camera: %s: place %d of %d%s (m clear of the bodies and the wheel:%s)", CarCamName(g_carScene.cam), pick + 1, n,
                f.headDown ? ", a head at a lap" : "", gaps.c_str());
            f.pick = pick;
            f.failed = 0;
        }
    }
    return tries[f.pick];
}

void CarCamTick() {
    Vec3f c;
    float h = 0.0f;
    if (!PosOf(g_carScene.veh, c, h)) return;
    const CabinTry place = CabinPick(c, h);
    const Vec3f eyeRel = place.eye, lookRel = place.look;
    const float fov = place.fov;
    g_camPrevMode = -1;   // the free view after this starts afresh (CamResetFree)
    const Vec3f eye = FromCarAxes(g_carScene.veh, eyeRel, c, h), look = FromCarAxes(g_carScene.veh, lookRel, c, h);
    if (g_camS.cam < 0 && !CamMake(eye, fov)) {
        g_carScene.cam = 0;
        Log("carscene cam: the camera could not be made");
        return;
    }
    std::uint64_t rr[4] = {};
    const std::uint32_t cam = static_cast<std::uint32_t>(g_camS.cam);
    CamGate gate;
    Call("SET_CAM_COORD", {cam, Xy(eye), hcv_f2u(eye.z), 0}, rr);
    Call("POINT_CAM_AT_COORD", {cam, Xy(look), hcv_f2u(look.z)}, rr);
    Call("SET_CAM_FOV", {cam, hcv_f2u(fov)}, rr);
    if (!g_camS.shown) CamShow(true, 0);
}

void CarSceneStop(const char* why) {
    if (!g_carScene.on) return;
    const PedKey me = PlayerPed(), her = g_carScene.partner;
    const std::uint32_t dict = NameHash(kCarSceneDict);
    std::uint64_t r[4] = {};
    for (const auto& [ped, clip] : {std::pair<PedKey, const char*>{me, "b_makeout_loop_jason"}, {her, "b_makeout_loop_lucia"}})
        if (PedExists(ped) && PlayingAnim(ped, dict, NameHash(clip)))
            Call("STOP_ANIM_TASK", {ped.first, ped.second, dict, NameHash(clip), hcv_f2u(g_animBlend)}, r);
    g_carScene.on = false;
    g_carScene.cam = 0;
    NoteSceneEnd(me, her);   // the 20 s rule after a scene, as any
    Log("carscene %s: stopped (%s) after %.1f s; seated after: the player %s, %s %s", g_carScene.name.c_str(), why,
        (GetTickCount() - g_carScene.startedAt) / 1000.0f, InAnyVehicle(me) ? "yes" : "no", HandleText(her).c_str(),
        InAnyVehicle(her) ? "yes" : "no");
}

void CarSceneStart(const std::string& name) {
    if (g_carScene.on) { Log("carscene %s: one is on (carscene stop first)", name.c_str()); return; }
    if (HcActive() || CuddleOn()) { Log("carscene %s: not while a scene plays", name.c_str()); return; }
    const std::string fa = name + "_a.viap", fb = name + "_b.viap";
    if (HcPatchFile(fa).empty() || HcPatchFile(fb).empty()) {
        Log("carscene %s: its patches (%s, %s) are not in the mod's folder (tools/car_build.py builds them into data/)", name.c_str(),
            fa.c_str(), fb.c_str());
        return;
    }
    const PedKey me = PlayerPed();
    const PedKey veh = VehicleOf(me);
    std::uint64_t r[4] = {}, d[4] = {}, p[4] = {};
    if (!veh.first || !InAnyVehicle(me)) { Log("carscene %s: the player is not seated in a vehicle", name.c_str()); return; }
    Call("GET_PED_IN_VEHICLE_SEAT", {veh.first, veh.second, static_cast<std::uint64_t>(static_cast<std::int64_t>(-1))}, d);
    if (!(PedKey{d[0], d[1]} == me)) { Log("carscene %s: the player is not in the driver's seat", name.c_str()); return; }
    Call("GET_PED_IN_VEHICLE_SEAT", {veh.first, veh.second, 0}, p);
    const PedKey her{p[0], p[1]};
    if (!her.first || !PedAlive(her)) { Log("carscene %s: nobody in the front passenger's seat", name.c_str()); return; }
    if (!(g_sel == her)) { Log("carscene %s: the front passenger %s is not the selected person (select her first)", name.c_str(), HandleText(her).c_str()); return; }
    if (!AdultPartner(her, "carscene", "Car scene")) { Log("carscene %s: refused (the adult check)", name.c_str()); return; }
    if (!ConsentGate(her)) { Log("carscene %s: refused (she has not said yes: the consent gate)", name.c_str()); return; }
    AnimUnpatch();   // the loop clip carries another scene's patches: ours instead (a scene start puts its own back)
    AnimPatch(fa);
    AnimPatch(fb);
    const std::uint32_t dict = NameHash(kCarSceneDict);
    if (!EnsureDict(dict)) { Log("carscene %s: the template dictionary did not load", name.c_str()); return; }
    AnimOpts o;
    o.loop = true;   // no origin: each plays from its own seated place
    PlayOn(0, me, dict, NameHash("b_makeout_loop_jason"), o);
    PlayOn(1, her, dict, NameHash("b_makeout_loop_lucia"), o);
    CarCabinRead(veh);
    g_carScene.on = true, g_carScene.name = name, g_carScene.veh = veh, g_carScene.partner = her;
    g_carScene.startedAt = GetTickCount(), g_carScene.checked = false;
    Log("carscene %s: played seated in vehicle %s (model %016llX): the player %s (driver), %s (front passenger); %s / "
        "b_makeout_loop_jason, _lucia patched from %s, %s; looped, %u s", name.c_str(), HandleText(veh).c_str(),
        static_cast<unsigned long long>(ModelOf64(veh)), HandleText(me).c_str(), HandleText(her).c_str(), kCarSceneDict, fa.c_str(),
        fb.c_str(), kCarSceneLongest / 1000);
}

// Every frame: the check 1 s in, the 20 s, and a person no longer seated
void CarSceneTick() {
    if (!g_carScene.on) return;
    const DWORD t = GetTickCount() - g_carScene.startedAt;
    const PedKey me = PlayerPed(), her = g_carScene.partner;
    if (!PedAlive(her)) { CarSceneStop("she is gone"); return; }
    if (!g_carScene.checked && t >= 1000) {
        g_carScene.checked = true;
        const std::uint32_t dict = NameHash(kCarSceneDict);
        Log("carscene %s: 1 s in: the player seated %s, our clip %s; %s seated %s, our clip %s", g_carScene.name.c_str(),
            InAnyVehicle(me) ? "yes" : "no", PlayingAnim(me, dict, NameHash("b_makeout_loop_jason")) ? "playing" : "not playing",
            HandleText(her).c_str(), InAnyVehicle(her) ? "yes" : "no",
            PlayingAnim(her, dict, NameHash("b_makeout_loop_lucia")) ? "playing" : "not playing");
    }
    if (t >= kCarSceneLongest) CarSceneStop("20 s");
}

void CarSceneCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    const std::string sub = tok.empty() ? "" : Lower(tok[0]);
    if (sub == "stop") {
        if (!g_carScene.on) Log("carscene: none on");
        else CarSceneStop("stopped");
    } else if (sub == "place") {
        g_cabinForce = tok.size() >= 2 ? std::atoi(tok[1].c_str()) : 0;
        Log("carscene place: %d", g_cabinForce);
    } else if (sub == "camfit") {
        g_cabinFitOn = tok.size() < 2 || std::atoi(tok[1].c_str()) != 0;
        g_cabinFit = CabinFit{};
        Log("carscene camfit: %d", g_cabinFitOn ? 1 : 0);
    } else if (sub == "cam") {
        const int v = tok.size() >= 2 ? std::atoi(tok[1].c_str()) : 0;
        if (HcInCar()) {   // a scene of the Hot coffee page in a car: its view (as C)
            g_hcCarView = v >= 1 && v <= 3 ? v : 0;
            g_carScene.cam = g_hcCarView;
            Log("carscene cam: now %s (place %d)", CarCamName(g_hcCarView), g_cabinFit.view == g_hcCarView ? g_cabinFit.pick + 1 : 1);
            return;
        }
        if (v != 0 && !g_carScene.on) { Log("carscene cam: no car scene on"); return; }
        g_carScene.cam = v >= 1 && v <= 3 ? v : 0;
        Log("carscene cam: %s", g_carScene.cam == 1 ? "1 (from the windscreen, back at both)"
                                : g_carScene.cam == 2 ? "2 (from the passenger's window, across)"
                                : g_carScene.cam == 3 ? "3 (from the back seat, forward between the front seats)" : "0 (the game's camera)");
    } else if (!sub.empty()) {
        CarSceneStart(sub);
    } else {
        Log("carscene <name> | carscene stop | carscene cam 1|2|3|0");
    }
}

// ---------------------------------------------------------------- Hot coffee on focus (Order 60, 2026-12-15)
// The owner: "make them feel like real in game ones". While the player focuses a person (the game's interaction target,
// core_select.inl FocusTick: the one Greet and Taunt are for) within kFocusReach and that person may be the partner,
// the scripts show a "Hot coffee" line on the prompt button (as the street's Pay and the club's Tip); its press starts
// a scene with them. May: the Hot coffee page's "Hot coffee on focus" on; on foot, no scene or cuddle, the menu closed;
// the adult check; the other story character always; anyone else only when they said yes (partner agree), or the
// scripts keep them with the player (a companion, a meetup's person: the scripts name them) and "People can say no"
// is off. Never a stranger (the street's own Pay line is theirs). The start: that person selected for it (the selection
// as it was put back when the scene ends: FocusStartEnded, or 15 s after a start that never played), one of the lying
// scenes of hotcoffee.ini at random (on the nearest bed by Where for the story character; anyone else plays where they
// stand, as every scene with a person), as the menu's own row starts one (HcStart: the Cinematic flow when on).
//   hcfocus [<lo> <hi>...]           (quiet) the scripts' ask: "hcfocus: yes <lo> <hi> (<who>)" | "hcfocus: no (<why>)";
//                                    the pairs: the people the scripts keep with the player
//   hotcoffee focus [<lo> <hi>...]   the press: checked again, then started (one log line: started, or not and why)
constexpr float kFocusReach = 3.0f;
PedKey g_focusSelPrev{0, 0};
bool g_focusSel = false;
DWORD g_focusSelAt = 0;

std::vector<PedKey> FocusCompanions(const std::vector<std::string>& tok, std::size_t from) {
    std::vector<PedKey> out;
    for (std::size_t i = from; i + 1 < tok.size(); i += 2)
        out.push_back({std::strtoull(tok[i].c_str(), nullptr, 16), std::strtoull(tok[i + 1].c_str(), nullptr, 16)});
    return out;
}

// May the focused person `p` be the partner of a scene started from the focus? who: why yes; why: why not.
bool FocusMay(const PedKey& p, const std::vector<PedKey>& companions, std::string& who, std::string& why) {
    char b[96];
    if (!g_hcCoffeePrompt) { why = "Hot coffee prompt is off"; return false; }
    if (!g_hcOnFocus) { why = "Hot coffee on focus is off"; return false; }
    if (!p.first) { why = "nobody focused"; return false; }
    if (HcActive() || CuddleOn()) { why = "a scene or a cuddle is on"; return false; }
    if (g_menu && g_menu->IsOpen()) { why = "the menu is open"; return false; }
    const PedKey me = PlayerPed();
    if (InAnyVehicle(me)) { why = "in a car (the car's own line)"; return false; }
    Vec3f a, c;
    float h = 0;
    if (!PosOf(me, a, h) || !PosOf(p, c, h)) { why = "their place was not read"; return false; }
    const float d = std::sqrt((a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y) + (a.z - c.z) * (a.z - c.z));
    if (d > kFocusReach) { std::snprintf(b, sizeof b, "%.1f m away (within %.0f m)", d, kFocusReach); why = b; return false; }
    if (const DWORD left = std::max(JustOutLeft(p), JustOutLeft(me))) {   // a scene's start would move them: never then
        std::snprintf(b, sizeof b, "just out of a scene (%u s)", static_cast<unsigned>((left + 999) / 1000));
        why = b;
        return false;
    }
    if (!AdultPed(p)) { why = "the adult check"; return false; }
    if (CharOf(p) >= 0) { who = "the other story character"; return true; }
    const bool agreed = Agreed(p);
    const bool kept = std::find(companions.begin(), companions.end(), p) != companions.end();
    if (!agreed && !kept) { why = "a stranger (not with you, has not said yes)"; return false; }
    if (g_hcConsent && !agreed) { why = "they have not said yes (People can say no is on)"; return false; }
    who = agreed ? "said yes" : "with you";
    return true;
}

// One of the lying scenes of hotcoffee.ini (not a pack's, not a car's, not an edge or standing one), at random; none:
// any scene that plays on the floor. -1: none at all.
int FocusScene() {
    if (g_hcScenes.empty() || g_hcLeftOut) LoadHotCoffee();
    std::vector<int> lying, floor;
    for (std::size_t i = 0; i < g_hcScenes.size(); ++i) {
        const HcScene& sc = g_hcScenes[i];
        if (sc.pack >= 0 || sc.car || sc.beats.empty() || sc.part[0].dict.empty() || sc.part[1].dict.empty()) continue;
        if (!sc.edge && !sc.floor) lying.push_back(static_cast<int>(i));
        else if (sc.floor && !sc.edge) floor.push_back(static_cast<int>(i));
    }
    const std::vector<int>& from = !lying.empty() ? lying : floor;
    return from.empty() ? -1 : from[static_cast<std::size_t>(std::rand()) % from.size()];
}

void FocusStartEnded(const char* why) {
    if (!g_focusSel) return;
    g_focusSel = false;
    g_sel = g_focusSelPrev;
    Log("hotcoffee focus: the selection put back (%s): %s", why, g_sel.first ? Describe(g_sel).c_str() : "nobody");
}

void FocusStartTick() {   // a start that never played (refused, the clip did not come): its borrowed selection back
    if (g_focusSel && !HcActive() && GetTickCount() - g_focusSelAt > 15000) FocusStartEnded("no scene 15 s after the press");
}

void FocusAskCommand(const std::string& arg) {
    std::string who, why;
    const std::vector<PedKey> kept = FocusCompanions(Words(arg), 0);
    if (FocusMay(g_focus, kept, who, why))
        Log("hcfocus: yes %016llX %016llX (%s)", static_cast<unsigned long long>(g_focus.first),
            static_cast<unsigned long long>(g_focus.second), who.c_str());
    else
        Log("hcfocus: no (%s)", why.c_str());
}

void FocusStartCommand(const std::vector<std::string>& tok) {   // tok: "focus" then the pairs
    std::string who, why;
    const PedKey p = g_focus;
    if (!FocusMay(p, FocusCompanions(tok, 1), who, why)) {
        Log("hotcoffee focus: not started (%s)", why.c_str());
        Status("Hot coffee: %s", why.c_str());
        return;
    }
    const int idx = FocusScene();
    if (idx < 0) { Log("hotcoffee focus: not started (no lying scene installed)"); return; }
    if (!g_focusSel) g_focusSelPrev = g_sel;
    g_focusSel = true;
    g_focusSelAt = GetTickCount();
    g_sel = p;   // the partner of this start (Partner: the selected ped first); put back when the scene ends
    Log("hotcoffee focus: %016llX %016llX (%s): %s", static_cast<unsigned long long>(p.first),
        static_cast<unsigned long long>(p.second), who.c_str(), g_hcScenes[static_cast<std::size_t>(idx)].name.c_str());
    HcStart(idx);
}
