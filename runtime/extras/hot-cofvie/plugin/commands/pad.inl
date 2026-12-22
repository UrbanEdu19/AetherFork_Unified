// Commands (cmd.txt and the scripts' bridge): the pad and the runner's keys (core_pad.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// ctldump | ctlwatch | ctlheld: moved from RunCommand (core_commands.inl) as it was
void Cmd_ctldump([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    std::vector<std::uint32_t> hs;
    if (!ReadControlHashes(hs)) { Log("%s: the control table is not where it was (image+%zX)", c.c_str(), static_cast<std::size_t>(kRvaControls)); return; }
    if (c == "ctlheld") {
        // ctlheld: every control the game reports held right now (IS_CONTROL_PRESSED), one line
        std::string held;
        char buf[16];
        for (std::uint32_t h : hs) {
            std::uint64_t r[4] = {};
            if (Call("IS_CONTROL_PRESSED", {0, h}, r) && (r[0] & 0xFF)) {
                std::snprintf(buf, sizeof buf, " %08X", h);
                held += buf;
            }
        }
        Log("ctlheld:%s", held.empty() ? " none" : held.c_str());
    } else if (c == "ctldump") {
        std::FILE* f = std::fopen((g_dir + "ctl_hashes.txt").c_str(), "wb");
        if (f) {
            for (std::size_t i = 0; i < hs.size(); ++i) std::fprintf(f, "%zu %08X\n", i, hs[i]);
            std::fclose(f);
        }
        Log("ctldump: %zu controls -> ctl_hashes.txt", hs.size());
    } else {
        g_ctlWatch.hashes = hs;
        g_ctlWatch.until = GetTickCount() + static_cast<DWORD>(std::clamp(std::atof(arg.c_str()), 1.0, 120.0) * 1000.0);
        Log("ctlwatch: %zu controls watched", hs.size());
    }
}
HC_COMMAND("ctldump", "", Cmd_ctldump)
HC_COMMAND("ctlwatch", "", Cmd_ctldump)
HC_COMMAND("ctlheld", "", Cmd_ctldump)

// padlog: moved from RunCommand (core_commands.inl) as it was
void Cmd_padlog([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // padlog 0|1: log each of the game's pad buttons as it is pressed, and the stick (core_pad.inl)
    g_padLog = std::atoi(arg.c_str()) != 0;
    Log("padlog: %d", g_padLog ? 1 : 0);
}
HC_COMMAND("padlog", "padlog 0|1: log each of the game's pad buttons as it is pressed, and the stick (core_pad.inl)", Cmd_padlog)

// padkeys: moved from RunCommand (core_commands.inl) as it was
void Cmd_padkeys([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // padkeys 0|1: vodka's stand-in pad driven by keys counts as a pad (tests of the pad's ways without a pad;
    // the keys then also act as keys)
    g_padKeysAsPad = std::atoi(arg.c_str()) != 0;
    Log("padkeys: %d", g_padKeysAsPad ? 1 : 0);
}
HC_COMMAND("padkeys", "padkeys 0|1: vodka's stand-in pad driven by keys counts as a pad (tests of the pad's ways without a pad;", Cmd_padkeys)

// key: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_key([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // key <hex vk>...: as if pressed (F5 74, numpad 61-69): for testing the menu without a keyboard
    for (const std::string& t : Words(arg)) {
        std::uint32_t vk = static_cast<std::uint32_t>(std::strtoul(t.c_str(), nullptr, 16));
        // a fresh press, as the window's key message makes it (core_frame.inl): a scene takes X, Y and A only then
        g_rawFresh = PadRawKey(vk, 1);
        const bool took = RawKey(vk, 1);
        g_rawFresh = PadRawKey(vk, 0);
        if (took) {
            RawKey(vk, 0);
            if (g_rebuild) {
                g_rebuild = false;
                Rebuild(g_rebuildPath);
            }
            continue;
        }
        hcv::ui::InputQueue::OnKey(vk, 1, g_input.get());
        hcv::ui::InputQueue::OnKey(vk, 0, g_input.get());
        for (hcv::ui::Action a; (a = g_input->Pop()) != hcv::ui::Action::None;) {
            if (a == hcv::ui::Action::Open && !g_menu->IsOpen()) {
                Rebuild({});
                g_menu->SetOpen(true);
                continue;
            }
            g_menu->Handle(a);
            if (g_rebuild) {
                g_rebuild = false;
                Rebuild(g_rebuildPath);
            }
        }
    }
    return true;
}
void Cmd_key([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_key(c, arg); }
HC_COMMAND("key", "key <hex vk>...: as if pressed (F5 74, numpad 61-69): for testing the menu without a keyboard", Cmd_key)

// controls: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_controls([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    std::uint64_t r[4] = {};
    Call("GET_CONTROL_NORMAL", {0, kInputMoveLR}, r);
    float lr = hcv_u2f(r[0]);
    r[0] = 0;
    Call("GET_CONTROL_NORMAL", {0, kInputMoveUD}, r);
    Log("controls: move LR %.2f UD %.2f", lr, hcv_u2f(r[0]));
    return true;
}
void Cmd_controls([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_controls(c, arg); }
HC_COMMAND("controls", "", Cmd_controls)
