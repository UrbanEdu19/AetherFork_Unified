// hotcofvie_core.dll: the clothing menu for GTA VI (Xbox build 1.0.2.1, PE timestamp 1794606036). It runs inside
// hotcofvie.asi (hotcofvie_host.cpp), which reloads it when the file changes or on Ctrl+F5: see host_api.h.
//
// F5 (or keys.ini's "menu = F1".."F12", which setup writes) opens and closes the menu. Its keys:
// numpad 8 / 2 (or the arrows) move, 4 / 6 (or left / right) change a value, 5 (or Enter) selects, 0 (or Backspace)
// goes back. Quick keys for the page (shown under the title): numpad 1 the character (on animation pages who it plays
// on), 7 put back the game's outfit (the mode), 3 the next item of the list; numpad 9 selects the person in the middle
// of the screen; numpad / searches the animations. Commands can also come from <dir>\cmd.txt.
//
//   Hot coffee        the scenes of hotcoffee.ini, with the other story character or the selected ped
//   Select a ped      the person in the middle of the screen (numpad 9), the nearest, or the next one nearby
//   Animations        the game's animations on the player, Lucia, Jason or the selected ped, alone or as a pair
//   Character         the player, Lucia or Jason (either story character, wherever they are), or the selected ped
//   Remove            hat / top / legs / shoes / underwear / everything, or one worn item at a time
//   Outfits           the character's outfits from outfits.ini
//   Browse            every clothing item that fits the character (the game's item database), by body slot
//   Save current look the clothing the character wears now, appended to outfits.ini
//   Put back          the outfit the game last put on the character
//
// Files in <game>\hcv\hotcofvie\: outfits.ini (sections [lucia], [jason], and [model_<hash>] for other people;
// "name = item keys"), hotcofvie.log.
//
// How a change is made (all of it found with the probe plugin, vi-mods\probe):
//   - The game dresses a ped by building an appearance request from item sets and putting it on the ped. The
//     host hooks the "put on" native (_0xCB938A84ADA7AA53) only to record each ped's item list as the game
//     leaves it (get_look); it changes nothing there.
//   - A change is a new item list: an item set (_0xF3C87E2F9F2FF6B1 + _0x702229C7017811F7 per key), built by the
//     engine's builder (0x1427A4E60, as the async build native's helper calls it, with no callbacks) into a
//     request, put on the ped with the synchronous _0x33E80177B03DA5B6 once its items have loaded.
//   - The whole list goes in one set: built on the character's base set, the builder adds default clothes for
//     empty slots.
//   - Clothing vs body: ITEMDATABASE_FILLOUT_ITEM_INFO's group (0xC2286F01 = clothing); body area: the item
//     category's slots (_ITEMDATABASE_GET_FITS_SLOT_INFO).
// Natives that build script objects (UI data, the async natives) are never called: outside a script instance they
// fault and leave the game's command lock held.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef HOTCOFVIE_VERSION
#define HOTCOFVIE_VERSION "1.3.4"  // CMakeLists.txt sets it from project(VERSION)
#endif
#include <array>
#include <deque>
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include <hcv/platform.h>
#include <hcv/hcv.hpp>
#include <hcv/ui.hpp>
#include <hcv/vi_ui.hpp>

#include "host_api.h"
#include "../third_party/zrox/component_catalog.hpp"  // body components (KLVS and Z-ROX)
#include <game_ui.hpp>   // core_rphone.inl: VISE's game UI table, as the host hands it over (MIT, third_party/vise)

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef WARDROBE_SELFTEST
#include <regex>   // selftests/compat.inl: the other mods' own patterns
#endif

namespace {

// The parts, in this order (later parts use earlier ones):
#include "core_engine.inl"
#include "core_loglines.inl"   // (1.3.3) the lines other mods read (docs/COMPAT.md)
#include "core_clothing.inl"
#include "core_shots.inl"
#include "core_menu.inl"
#include "core_pad.inl"
#include "core_anim.inl"
#include "core_select.inl"
#include "core_debug.inl"
#include "core_nprompt.inl"
#include "core_lines.inl"   // (1.3.3) the lines people say, the game's voice at social moments
#include "core_hotcoffee.inl"
#include "core_camera.inl"
#include "core_cinema.inl"
#include "core_swapfade.inl"
#include "core_three.inl"   // (1.3.4, O) three people: take turns (a prototype; the option is off by default)
#include "core_pose.inl"
#include "core_aim.inl"
#include "core_bodyshape.inl"
#include "core_tongue.inl"
#include "core_bonus.inl"
#include "core_fit.inl"
#include "core_finishfx.inl"
#include "core_places.inl"
#include "core_wall.inl"   // (1.3.4) scenes against a wall: the finder, the plan, the tick (plugin/selftests/wall.inl)
#include "core_cuddle.inl"
#include "core_club.inl"
#include "core_cars.inl"
#include "core_fitscene.inl"
#include "core_bedtest.inl"   // (1.3.4, N) the bed test: dev builds only
#include "core_contact.inl"
#include "core_rphone.inl"   // the phone pages drawn by the game (1.3.4; off until the scripts' option is on)
#include "core_commands.inl"
#include "core_frame.inl"

}  // namespace

#ifdef WARDROBE_SELFTEST
#include "selftests/selftest.h"
#include "selftests/all.inl"

// The selftest: every module's tests (plugin/selftests/), without the game. `--hud <folder> [camera view 0-4] [pleasure] [auto 0|1] [split]`
// instead writes the hot coffee HUD's draw list to <folder>\hud_dump.txt (for tools/render_hud.ps1): a look at the
// HUD without the game.
int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--hud") {
        g_dir = std::string(argv[2]) + "\\";
        HcScene sc;
        sc.name = "preview";
        sc.seconds = 4.2333f;
        sc.beats = {0.0f, 0.167f, 0.333f, 0.5f, 0.667f, 0.833f};
        g_hcScenes = {sc};
        g_hc.on = true;
        g_hc.scene = 0;
        g_hc.level = 2;
        g_hc.seconds = sc.seconds;
        g_hc.phase = 0.12f;
        g_hc.pleasure = argc >= 5 ? static_cast<float>(std::atof(argv[4])) : 62.0f;
        g_hc.stamina = 70.0f;
        g_hc.combo = 7;
        g_camMode = argc >= 4 ? std::atoi(argv[3]) : 1;
        g_hcAuto = argc >= 6 && std::string(argv[5]) == "1";
        if (argc >= 7 && std::string(argv[6]) == "split") {   // (1.3.3) the split meters' rows: you, Lucia ready with a finish
            g_hc.split = true;
            meters::Setup(g_hc.ms, 2, 3, 0, "Lucia");
            g_hc.ms.p[0].meter = 41.0f, g_hc.ms.p[1].meter = 93.0f, g_hc.ms.p[1].finishes = 1;
            g_hc.startedAt = GetTickCount();   // the names show
        }
        g_hcDump = true;
        HcDrawBars();
        std::size_t n = g_hcDumped.size();
        HcWriteDump();
        std::printf("hud: %zu draw commands -> %shud_dump.txt\n", n, g_dir.c_str());
        return 0;
    }
    int fails = 0;
    // every module's tests (plugin/selftests/), in name order; the temp folder first (keys.ini, animations.tsv and the
    // scene packs write there whichever runs first)
    char tmp[MAX_PATH];
    GetTempPathA(sizeof(tmp), tmp);
    g_dir = std::string(tmp) + "wardrobe_test\\";
    CreateDirectoryA(g_dir.c_str(), nullptr);
    std::vector<SelftestEntry> all = Selftests();
    std::sort(all.begin(), all.end(), [](const SelftestEntry& x, const SelftestEntry& y) { return std::strcmp(x.name, y.name) < 0; });
    if (argc >= 2 && std::string(argv[1]) == "--reverse") std::reverse(all.begin(), all.end());
    for (const SelftestEntry& t : all) {
        const int f = t.run();
        if (f) std::printf("selftest %s: %d FAILED\n", t.name, f);
        else std::printf("selftest %s: ok\n", t.name);
        fails += f;
    }
    std::printf(fails ? "SELFTEST FAILED\n" : "SELFTEST PASSED\n");
    return fails;
}
#endif

const wardrobe_core kCore{WARDROBE_CORE_ABI, sizeof(wardrobe_core), [] { Tick(); }, [] { pose::Shutdown(); Shutdown(); }};

extern "C" __declspec(dllexport) const wardrobe_core* wardrobe_core_init(const wardrobe_host* host) {
    // a host from before the pose hook is taken too (its table ends before pose_hook_ok: core_pose.inl asks the size)
    if (!host || host->abi != WARDROBE_HOST_ABI || host->size < offsetof(wardrobe_host, pose_hook_ok)) return nullptr;
    g_host = host;
    hcv::api() = host->api;
    g_dir = host->dir;
    g_base = host->image_base;
    Restore();
    StartShots();
    Log("core loaded: Hot CofVIe " HOTCOFVIE_VERSION "%s (build " __DATE__ " " __TIME__ ")",
#ifdef HOTCOFVIE_DEV
        " DEV"
#else
        ""
#endif
    );
    return &kCore;
}
