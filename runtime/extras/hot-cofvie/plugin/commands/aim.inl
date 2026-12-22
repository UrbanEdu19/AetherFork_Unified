// Commands (cmd.txt and the scripts' bridge): Aim and the pose pass (core_aim.inl, core_pose.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// pose: moved from RunCommand (core_commands.inl) as it was
void Cmd_pose([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    pose::Command(arg);   // the pose pass (core_pose.inl)
}
HC_COMMAND("pose", "the pose pass (core_pose.inl)", Cmd_pose)

// aimlevel: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimlevel([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimlevel <0..100> | off: tests: the Aim angle's level, live; it holds Aim on without a scene too (him as the
    // player); off: the option's level again (and Aim off when no scene plays)
    // (aimlevel toward: toward the other story character, without a scene)
    g_aimTestToward = arg == "toward";
    aim::g_testAt = GetTickCount();
    g_aimTest = arg == "off" || arg.empty() || g_aimTestToward ? -1.0f : std::clamp(static_cast<float>(std::atof(arg.c_str())) / 100.0f, 0.0f, 1.0f);
    Log("aimlevel: %s", g_aimTestToward ? "toward the partner" : g_aimTest < 0.0f ? "the option's" : std::to_string(static_cast<int>(g_aimTest * 100.0f + 0.5f)).c_str());
}
HC_COMMAND("aimlevel", "aimlevel <0..100> | off: tests: the Aim angle's level, live; it holds Aim on without a scene too (him as the", Cmd_aimlevel)

// aimway: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimway([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimway springs|pose: tests: the old way (the physics' joint limits) even with the pose pass hooked, or back
    g_aimSprings = arg == "springs";
    if (g_aimSprings) pose::RaiseOff();
    Log("aimway: %s", g_aimSprings ? "the springs (the old way)" : pose::Ready() ? "the pose pass" : "the springs (this host has no pose hook)");
}
HC_COMMAND("aimway", "aimway springs|pose: tests: the old way (the physics' joint limits) even with the pose pass hooked, or back", Cmd_aimway)

// legs: moved from RunCommand (core_commands.inl) as it was
void Cmd_legs([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // legs player|selected|<lo> <hi>: research (Order 55, partners of other sizes): a person's thigh and calf
    // lengths (mm; bone lengths do not change with the pose) and their sum against Lucia's 784 and Jason's 895
    std::vector<std::string> tok = Words(arg);
    PedKey ped = tok.empty() || Lower(tok[0]) == "player" ? PlayerPed() : Lower(tok[0]) == "selected" ? Selected()
                 : tok.size() >= 2 ? PedKey{std::strtoull(tok[0].c_str(), nullptr, 16), std::strtoull(tok[1].c_str(), nullptr, 16)} : PedKey{0, 0};
    if (!PedAlive(ped) || !(ped == PlayerPed() || AdultPed(ped))) { Log("legs: no such person"); return; }
    float sum = 0.0f;
    int n = 0;
    std::string text;
    for (const char* side : {"l", "r"}) {
        bool a1 = false, b1 = false, c1 = false;
        const Vec3f t = BoneAt(ped, (std::string("skel_") + side + "_thigh").c_str(), a1), k = BoneAt(ped, (std::string("skel_") + side + "_calf").c_str(), b1),
                    f = BoneAt(ped, (std::string("skel_") + side + "_foot").c_str(), c1);
        if (!a1 || !b1 || !c1) continue;
        auto len = [](const Vec3f& p, const Vec3f& q) { return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z)); };
        const float th = len(t, k), ca = len(k, f);
        char b[64];
        std::snprintf(b, sizeof b, " %s thigh %.0f calf %.0f;", side, th * 1000.0f, ca * 1000.0f);
        text += b;
        sum += th + ca, ++n;
    }
    if (!n) { Log("legs: the leg bones did not read"); return; }
    const float leg = sum / n * 1000.0f;
    std::uint64_t r[4] = {};
    Call("GET_ENTITY_MODEL", {ped.first, ped.second}, r);
    Log("legs %016llX %016llX (model %08X):%s leg %.0f mm: %.3f of Lucia's (784), %.3f of Jason's (895)", static_cast<unsigned long long>(ped.first),
        static_cast<unsigned long long>(ped.second), static_cast<unsigned>(r[0] & 0xFFFFFFFF), text.c_str(), leg, leg / 784.0f, leg / 895.0f);
}
HC_COMMAND("legs", "legs player|selected|<lo> <hi>: research (Order 55, partners of other sizes): a person's thigh and calf", Cmd_legs)

// aimoff: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimoff([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimoff <down cm> <front cm>: tests: where "her pelvis" is for the chain, from her pelvis bone in her hips' frame
    std::istringstream is(arg);
    float down = g_aimDownCm, front = g_aimFrontCm;
    float stretch = g_aimStretch;
    is >> down >> front >> stretch;
    g_aimDownCm = std::clamp(down, -10.0f, 25.0f), g_aimFrontCm = std::clamp(front, -15.0f, 15.0f);
    g_aimStretch = std::clamp(stretch, 1.0f, 2.0f);
    Log("aimoff: %.1f cm below her pelvis bone, %.1f cm in front; the chain may grow to %.2f of its length to reach her", g_aimDownCm, g_aimFrontCm, g_aimStretch);
}
HC_COMMAND("aimoff", "aimoff <down cm> <front cm>: tests: where \"her pelvis\" is for the chain, from her pelvis bone in her hips' frame", Cmd_aimoff)

// aimdepth: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimdepth([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimdepth <cm>: tests: how far past her opening (or her lips) the chain is aimed (0..10; the Dev page's Aim depth)
    if (!arg.empty()) g_hcAimDepth = std::clamp(std::atoi(arg.c_str()), 0, 10);
    Log("aimdepth: %d cm past her opening (her lips: at most %.0f)", g_hcAimDepth, kAimMouthMaxM * 100.0f);
}
HC_COMMAND("aimdepth", "aimdepth <cm>: tests: how far past her opening (or her lips) the chain is aimed (0..10; the Dev page's Aim depth)", Cmd_aimdepth)

// aimsize: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimsize([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimsize <length %> <girth %>: the chain's size while raised (80..150; the pose way), kept with the options
    int len = 100, girth = 100;
    std::istringstream is(arg);
    is >> len >> girth;
    g_hcAimLength = std::clamp(len, 80, 150), g_hcAimGirth = std::clamp(girth, 80, 150);
    Log("aimsize: length %d %%, girth %d %%", g_hcAimLength, g_hcAimGirth);
}
HC_COMMAND("aimsize", "aimsize <length %> <girth %>: the chain's size while raised (80..150; the pose way), kept with the options", Cmd_aimsize)

// pairmeasure: moved from RunCommand (core_commands.inl) as it was
void Cmd_pairmeasure([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // pairmeasure: research, read only, in a scene: her bones in his body's frame (m from his top spine bone: to
    // his left, out of his front, toward his head), to set against tools/pose_builder.py's built pose
    if (!g_hc.on || !g_hc.partner.first) {
        Log("pairmeasure: no scene");
    } else {
        const PedKey him = g_hcPlayerHer ? g_hc.partner : PlayerPed(), her = him == PlayerPed() ? g_hc.partner : PlayerPed();
        bool ok[4];
        Vec3f p = BoneAt(him, "skel_pelvis", ok[0]), c6 = BoneAt(him, "skel_spine6", ok[1]),
              la = BoneAt(him, "skel_l_upperarm", ok[2]), ra = BoneAt(him, "skel_r_upperarm", ok[3]);
        auto sub = [](const Vec3f& a, const Vec3f& b) { return Vec3f{a.x - b.x, a.y - b.y, a.z - b.z}; };
        auto dotv = [](const Vec3f& a, const Vec3f& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
        auto unitv = [](Vec3f a) {
            float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
            return l > 1e-6f ? Vec3f{a.x / l, a.y / l, a.z / l} : a;
        };
        if (!(ok[0] && ok[1] && ok[2] && ok[3])) {
            Log("pairmeasure: a bone of his is missing");
        } else {
            Vec3f u = unitv(sub(c6, p)), l = sub(la, ra);
            l = unitv(sub(l, Vec3f{u.x * dotv(l, u), u.y * dotv(l, u), u.z * dotv(l, u)}));
            Vec3f f{l.y * u.z - l.z * u.y, l.z * u.x - l.x * u.z, l.x * u.y - l.y * u.x};   // left x up: front
            std::string line;
            for (const char* b : {"skel_l_hand", "skel_r_hand", "skel_pelvis", "skel_head"}) {
                bool okb = false;
                Vec3f v = sub(BoneAt(her, b, okb), c6);
                char t[96];
                if (okb) std::snprintf(t, sizeof(t), " her %s %+.2f %+.2f %+.2f;", b + 5, dotv(v, l), dotv(v, f), dotv(v, u));
                else std::snprintf(t, sizeof(t), " her %s missing;", b + 5);
                line += t;
            }
            Vec3f sl = sub(la, c6), sr = sub(ra, c6);
            bool okh = false;
            Vec3f hh = sub(BoneAt(him, "skel_head", okh), c6);
            Log("pairmeasure (left, front, toward his head, from his spine6):%s his shoulders %+.2f / %+.2f left, %+.2f / %+.2f "
                "front; his head %+.2f %+.2f %+.2f", line.c_str(), dotv(sl, l), dotv(sr, l), dotv(sl, f), dotv(sr, f),
                dotv(hh, l), dotv(hh, f), dotv(hh, u));
        }
    }
}
HC_COMMAND("pairmeasure", "pairmeasure: research, read only, in a scene: her bones in his body's frame (m from his top spine bone: to", Cmd_pairmeasure)

// aimmeasure: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimmeasure([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    aim::g_measureLog = true;   // the next Measure (toward the partner) logs its vectors
    aim::AimView v;
    if (!aim::Measure(v)) Log("aimmeasure: a bone is missing (him: mh_c_penisbase / tip, skel_pelvis, skel_spine2; her: pelvis, head)");
}
HC_COMMAND("aimmeasure", "the next Measure (toward the partner) logs its vectors", Cmd_aimmeasure)

// aimframe: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimframe([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimframe <P01 degrees> [P02 degrees]: tests: the joints' frames (Aim: 80 / 80), live while Aim is on
    std::istringstream is(arg);
    float a = aim::kFrameDeg, b = -1000.0f;
    is >> a >> b;
    aim::g_frameDeg[0] = std::clamp(a, 0.0f, 100.0f);
    aim::g_frameDeg[1] = std::clamp(b > -999.0f ? b : a, 0.0f, 100.0f);
    if (aim::g_applied) aim::SetFrames();
    else Log("aimframe: P01 %.0f, P02 %.0f (from the next time Aim sets them)", aim::g_frameDeg[0], aim::g_frameDeg[1]);
}
HC_COMMAND("aimframe", "aimframe <P01 degrees> [P02 degrees]: tests: the joints' frames (Aim: 80 / 80), live while Aim is on", Cmd_aimframe)

// aimdump: moved from RunCommand (core_commands.inl) as it was
void Cmd_aimdump([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // aimdump [before] [after]: research (penis option 2): the memory round the chain joints Aim found (a scene with
    // him has run), 16 bytes a line as words and floats, to find what holds them (a count, a switch, the springs).
    // Reads only, guarded.
    std::istringstream is(arg);
    int before = 0x100, after = 0x200;
    is >> std::hex >> before >> after;
    before = std::clamp(before, 0, 0x800) & ~15, after = std::clamp(after, 16, 0x800) & ~15;
    if (aim::g_joints.empty()) { Log("aimdump: no joints yet (run a scene with him first)"); return; }
    for (const aim::Joint& j : aim::g_joints) {
        bool live = aim::HeaderAt(j.at, j.bone);
        Log("aimdump: joint %08X at %llX (%s), index %u", j.bone, static_cast<unsigned long long>(j.at), live ? "live" : "gone",
            live ? *reinterpret_cast<const std::uint32_t*>(j.at) >> 16 : 0u);
        if (!live) continue;
        for (int off = -before; off < after; off += 16) {
            std::uint32_t w[4] = {};
            if (!ReadOk(reinterpret_cast<const void*>(j.at + off), w, sizeof(w))) { Log("  %+05X: (unreadable)", off); continue; }
            float f[4];
            std::memcpy(f, w, sizeof(f));
            Log("  %+05X: %08X %08X %08X %08X | %10.4g %10.4g %10.4g %10.4g", off, w[0], w[1], w[2], w[3], f[0], f[1], f[2], f[3]);
        }
    }
}
HC_COMMAND("aimdump", "aimdump [before] [after]: research (penis option 2): the memory round the chain joints Aim found (a scene with", Cmd_aimdump)
