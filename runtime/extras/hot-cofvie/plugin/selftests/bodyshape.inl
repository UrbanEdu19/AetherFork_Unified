// Core selftest: body shapes (core_bodyshape.inl). One function per module; a new test for it goes at the END of the function
// (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestBodyshape() {
    int fails = 0;
    {   // (1.3.3) the preset reader: a name, one number for all three, three numbers, a factor beyond 0.7..1.4 clamped and
        // said, a bad line left out and said, comments; the bone's hash is the joaat of its lower-case name
        std::string notes;
        const bodyshape::Preset p = bodyshape::ParsePreset("test", "; a comment\nname = Test shape\nSEC_L_full_breast = 1.2\n"
                                                                   "mh_l_butt = 1.1 1.2 1.3 ; three\nmh_r_butt = 2.0\nbroken = 1 2\n", notes);
        const bool name = p.name == "Test shape" && p.bones.size() == 3;
        const bool one = name && p.bones[0].bone == "sec_l_full_breast" && p.bones[0].f[0] == 1.2f && p.bones[0].f[2] == 1.2f &&
                         p.bones[0].hash == static_cast<std::uint32_t>(hcv_engine_hash("sec_l_full_breast"));
        const bool three = name && p.bones[1].f[0] == 1.1f && p.bones[1].f[2] == 1.3f;
        const bool clamped = name && p.bones[2].f[0] == 1.4f && notes.find("mh_r_butt (clamped") != std::string::npos;
        const bool bad = notes.find("broken (not 1 or 3 numbers)") != std::string::npos;
        if (!name || !one || !three || !clamped || !bad) {
            std::printf("FAIL body shape preset: name %d, one %d, three %d, clamped %d, bad %d [%s]\n", name, one, three, clamped, bad, notes.c_str());
            ++fails;
        }
    }
    {   // the caps: the strength 50..150 %, a factor with it within 0.6..1.5
        const float hi = bodyshape::Effective(1.4f, 150), lo = bodyshape::Effective(0.7f, 150), half = bodyshape::Effective(1.2f, 50),
                    over = bodyshape::Effective(1.2f, 400), same = bodyshape::Effective(1.0f, 150);
        if (hi != 1.5f || lo != 0.6f || std::fabs(half - 1.1f) > 1e-5f || std::fabs(over - 1.3f) > 1e-5f || same != 1.0f) {
            std::printf("FAIL body shape caps: %.3f %.3f %.3f %.3f %.3f\n", hi, lo, half, over, same);
            ++fails;
        }
    }
    {   // the per-person memory: story characters by name, others by model; body_shapes.ini written and read back the same
        const bool keys = bodyshape::KeyOf(0, 5) == "lucia" && bodyshape::KeyOf(1, 5) == "jason" && bodyshape::KeyOf(-1, 0x6DDD663Eu) == "6DDD663E";
        std::map<std::string, bodyshape::Choice> m;
        m["lucia"] = {"curvy", 120};
        m["6DDD663E"] = {"slimmer", 80};
        const auto back = bodyshape::ParseChosen(bodyshape::ChosenText(m));
        const auto odd = bodyshape::ParseChosen("Lucia = fuller_chest 400\n6DDD663E = \n; note\n");
        const bool round = back.size() == 2 && back.at("lucia").preset == "curvy" && back.at("lucia").strength == 120 &&
                           back.at("6DDD663E").preset == "slimmer" && back.at("6DDD663E").strength == 80;
        const bool clamp = odd.size() == 1 && odd.count("lucia") && odd.at("lucia").strength == 150;
        if (!keys || !round || !clamp) {
            std::printf("FAIL body shape memory: keys %d, round trip %d, clamped and odd lines %d\n", keys, round, clamp);
            ++fails;
        }
    }
    {   // the gate and the option: off by default, saved as `bodyshape`; a person the adult check does not pass is never
        // given a shape (fail closed), one who passes is (and None takes it back)
        const auto it = HcOptions().find("bodyshape");
        const bool option = it != HcOptions().end() && it->second.b == &bodyshape::g_on && !bodyshape::g_on;
        const auto saved = bodyshape::g_chosen;
        const bool refused = !bodyshape::ChooseKey("6DDD663E", false, "curvy", 100) && !bodyshape::g_chosen.count("6DDD663E");
        const bool kept = bodyshape::ChooseKey("6DDD663E", true, "curvy", 200) && bodyshape::g_chosen["6DDD663E"].strength == 150;
        const bool none = bodyshape::ChooseKey("6DDD663E", true, "", 100) && !bodyshape::g_chosen.count("6DDD663E");
        bodyshape::g_chosen = saved;
        bodyshape::SaveChosen();
        if (!option || !refused || !kept || !none) {
            std::printf("FAIL body shape gate: option %d, refused %d, kept %d, none %d\n", option, refused, kept, none);
            ++fails;
        }
    }
    {   // (2026-12-16, the lead's look) only a whole skeleton is shaped; what is found is said once per change
        const bool whole = bodyshape::Whole(4, 4) && !bodyshape::Whole(2, 4) && !bodyshape::Whole(0, 4) && !bodyshape::Whole(0, 0);
        std::map<PedKey, std::string> said;
        const PedKey a{1, 2}, b{3, 4};
        const bool first = bodyshape::SayOnce(said, a, "curvy 100 8");
        const bool again = bodyshape::SayOnce(said, a, "curvy 100 8");
        const bool other = bodyshape::SayOnce(said, b, "curvy 100 8");
        const bool changed = bodyshape::SayOnce(said, a, "curvy 120 8");
        if (!whole || !first || again || !other || !changed) {
            std::printf("FAIL body shape once: whole %d, first %d, again %d, other person %d, changed %d\n", whole, first, again, other, changed);
            ++fails;
        }
    }
    return fails;
}
HC_SELFTEST("bodyshape", SelftestBodyshape)
