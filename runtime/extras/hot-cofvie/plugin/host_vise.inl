// Part of hotcofvie_host.cpp: hotcofvie.asi as a VISE plugin (VISE, the VI Script
// Extender: github.com/letilav0/VISE). The core gets its hcv_api table (plugin/sdk/hcv), built here on VISE's public
// plugin API (ABI 1.5, VISE 0.5.0), so a stock VISE runs it:
//
//   hcv_api (what the core calls)         VISE
//   script fiber, script_wait             register_script, script_wait
//   natives by name (native_init/call)    invoke_native by the game's 64-bit id: core_native_ids.inl maps each
//                                         name the core calls to it (VISE's ids are the game's: checked 2026-12-13)
//   keyboard callback                     register_key
//   UI_DRAW_RECT / UI_DRAW_TEXT           drawn on VISE's overlay (register_hud): kept per script tick, as
//                                         the menu library's draw list (0..1 coordinates, 0xRRGGBBAA, text
//                                         scale x screen height x 0.06 pixels, the top of the line at y), in the
//                                         fonts ui.ini names, through vise_core_get_ui_bridge (below)
//   UI_DISABLE_MENU_CONTROLS              DISABLE_CONTROL_ACTION(0, c, 0) for the same 14 controls
//   the game image (hooks, patches)       target_image
//
// Also: world_get_all for peds (GET_PED_NEARBY_PEDS, below); native keys that are ids, not name hashes, go to VISE as
// they are. Not here: present callbacks (VISE keeps the swap chain's one hook: the in-game `shot` is off, the HUD sizes
// itself on the game window), entity_ptr (research commands only). Mod folder: hotcofvie\ beside this plugin.
//
// After PR #5 (encrypted studios: Hot CofVIe on VISE 0.5 with a patched VISE and its fiber scheduler built in), which
// showed the way; this host needs no VISE changes.

#include <vise.h>
#include <game_ui.hpp>  // VISE's game UI table (vise_gameui_api_v1): the game UI probe below
#include <hcv/ui.hpp>   // the menu's text width tables (the fonts below)

#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace vise_host {

#include "core_native_ids.inl"  // kNativeIds: every native the core calls, by name, and its id

const vise_host_api_v1* g_vise = nullptr;
vise_handle_t g_script{}, g_key{}, g_hud{};
#include "bridge_host.inl"  // the bridge to VISE Luau scripts (hotcofvie.cmd / .result / .script)

// ---------------------------------------------------------------- natives

const std::uint64_t kDrawRect = hcv_engine_hash("UI_DRAW_RECT");
const std::uint64_t kDrawText = hcv_engine_hash("UI_DRAW_TEXT");
const std::uint64_t kNoMenuKeys = hcv_engine_hash("UI_DISABLE_MENU_CONTROLS");
std::unordered_map<std::uint64_t, std::uint64_t> g_ids;  // the core's key (the name's hash, or the id) -> the id
std::uint64_t g_key64 = 0;
vise_native_ctx_v1 g_call{};
bool g_overflow = false;

void BuildIds() {
    for (const NativeIdRow& row : kNativeIds) {
        g_ids[hcv_engine_hash(row.name)] = row.id;
        g_ids[row.id] = row.id;
    }
}

std::uint64_t Id(const char* name) {
    auto it = g_ids.find(hcv_engine_hash(name));
    return it == g_ids.end() ? 0 : it->second;
}

// A key the core gives that is a native's own id, not a name hash: name hashes carry the "VI" tag in their top 16 bits
// (hcv_engine_hash). Forwarded to VISE as it is, so the core can call a native the host's table does not list.
bool IsRawId(std::uint64_t key) { return key && (key >> 48) != 0x5649; }

float CellFloat(std::uint64_t v) {
    std::uint32_t bits = static_cast<std::uint32_t>(v);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// ---------------------------------------------------------------- the draw list (script tick -> overlay)

struct DrawItem {
    bool text = false;
    float x = 0, y = 0, w = 0, h = 0, scale = 0, round = 0;   // round: a rect's corner radius (screen heights)
    std::uint32_t rgba = 0;
    int align = 0, face = 0;  // face: hcv::ui::font (Regular, Bold, Display)
    std::string s;
};
using DrawFrame = std::vector<DrawItem>;
DrawFrame g_back;

// VISE's fonts (Dear ImGui's, built-in or loaded) hold Latin-1 only: any other character draws as "?". The text the
// core draws is UTF-8 and some of it is not ours: the animation library setup builds from the game's catalogue names
// its clips with long dashes (U+2014, 1,339 of them: "Smoke ? Man A" on screen, 2026-12-13). The usual
// punctuation outside Latin-1 becomes its plain look-alike here; anything else is left as it is.
std::string Latin1Text(const char* s) {
    std::string out(s);
    bool wide = false;
    for (unsigned char c : out)
        if (c >= 0xE0) { wide = true; break; }  // a 3- or 4-byte sequence: beyond U+07FF
    if (!wide) return out;
    struct Swap { const char* from; const char* to; };
    static const Swap kSwaps[] = {
        {"\xE2\x80\x90", "-"}, {"\xE2\x80\x91", "-"}, {"\xE2\x80\x92", "-"}, {"\xE2\x80\x93", "-"}, {"\xE2\x80\x94", "-"},
        {"\xE2\x80\x95", "-"}, {"\xE2\x88\x92", "-"},                                        // dashes, minus
        {"\xE2\x80\x98", "'"}, {"\xE2\x80\x99", "'"}, {"\xE2\x80\x9C", "\""}, {"\xE2\x80\x9D", "\""},  // curly quotes
        {"\xE2\x80\xA6", "..."}, {"\xE2\x80\xA2", "\xC2\xB7"},                               // ellipsis, bullet
        {"\xE2\x86\x92", "->"}, {"\xE2\x86\x90", "<-"}, {"\xE2\x80\x89", " "}, {"\xE2\x80\xAF", " "}};  // arrows, thin spaces
    std::string r;
    r.reserve(out.size());
    for (std::size_t i = 0; i < out.size();) {
        bool swapped = false;
        if (static_cast<unsigned char>(out[i]) == 0xE2)
            for (const Swap& w : kSwaps)
                if (out.compare(i, 3, w.from) == 0) {
                    r += w.to;
                    i += 3;
                    swapped = true;
                    break;
                }
        if (!swapped) r += out[i++];
    }
    return r;
}
std::mutex g_frontLock;
std::shared_ptr<const DrawFrame> g_front = std::make_shared<const DrawFrame>();

void Publish() {
    auto next = std::make_shared<const DrawFrame>(std::move(g_back));
    g_back.clear();
    std::lock_guard<std::mutex> lock(g_frontLock);
    g_front = std::move(next);
}

// ---------------------------------------------------------------- the menu's fonts (VISE's native UI bridge)
// The public draw API (vise_draw_api_v1) draws in one face: Dear ImGui's built-in 13 px bitmap font, scaled. vise_core.dll
// also exports vise_core_get_ui_bridge, the Dear ImGui bridge VISE hands vise-luau.asi: it loads a .ttf/.otf from VISE's
// overlay asset folder (<VISE>\scripts) and pushes it, and the public draw_text then draws in the pushed font. The faces
// are ui.ini's ([fonts] regular / bold / display, in this mod's folder), files in <VISE>\scripts\hotcofvie\fonts\, where
// setup copies Windows' own Segoe UI, Segoe UI Bold and Bahnschrift: the faces the menu's layout is measured in
// (plugin/sdk/hcv/ui.hpp, kAdvance) and ScriptHook VI's overlay drew. Any other face works: text a face draws wider
// than those tables say is narrowed to the width the menu planned.
//
// VISE 0.5.0 sets that asset folder only when vise-luau.asi is loaded; without it load_font refuses and the HUD keeps
// the built-in face. VISE proposal D2 (letilav0/VISE PR #226) sets it whenever the overlay is on: nothing here changes then.
// The layout is VISE's ViseUiDrawBridge (core/include/vise/dx12_imgui_overlay.hpp, VISE 0.5.0, MIT) up to measure_text,
// the calls we do not make untyped.
struct UiBridge {
    std::uint32_t size;
    void* ctx;
    void* unused[15];  // begin_window, end_window, text, button, checkbox, slider_float/int, separator, same_line,
                       // push/pop_style_color, draw_rect, draw_text, draw_line, draw_image
    std::uint32_t(VISE_CALL* load_font)(void* ctx, const char* path, float size_px);
    int(VISE_CALL* push_font)(void* ctx, std::uint32_t font_id);
    void(VISE_CALL* pop_font)(void* ctx);
    void(VISE_CALL* measure_text)(void* ctx, const char* text, std::uint32_t font_id, float* out_w, float* out_h);
};
static_assert(offsetof(UiBridge, load_font) == 136 && sizeof(UiBridge) == 168, "VISE's ViseUiDrawBridge layout");

constexpr int kFaces = 3;
// The text scales the menu and the scene's HUD use, per face (a line is scale x 0.06 x the screen height): a face is
// loaded at these sizes and each text drawn from the nearest one at or above its own, scaled down (never up, unless
// it is bigger than the largest). VISE keeps at most 32 fonts for all plugins: these are 11.
constexpr float kLadder[kFaces][4] = {{0.20f, 0.26f, 0.33f, 0.48f}, {0.22f, 0.31f, 0.48f, 0.70f}, {0.40f, 0.62f, 0.95f, 0}};
const char* const kFaceKey[kFaces] = {"regular", "bold", "display"};
const char* const kFaceDefault[kFaces] = {"segoeui.ttf", "segoeuib.ttf", "bahnschrift.ttf"};

struct FontSize {
    std::uint32_t id = 0;
    float px = 0;
};
UiBridge g_ui{};
bool g_fontsTried = false, g_fontsOn = false, g_fontsSaid = false;
std::vector<FontSize> g_faceSizes[kFaces];

std::string IniString(const std::string& file, const char* section, const char* key, const char* def) {
    char buf[260] = {};
    GetPrivateProfileStringA(section, key, def, buf, sizeof buf, file.c_str());
    std::string s(buf);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    return s;
}

// VISE's folder (vise_core.dll's) and its scripts folder, the overlay's asset folder (vise.ini scripts_dir)
std::string ViseScripts() {
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    char path[MAX_PATH] = {};
    DWORD n = core ? GetModuleFileNameA(core, path, MAX_PATH) : 0;
    std::string root(path, n);
    root = root.substr(0, root.find_last_of("\\/") + 1);
    std::string sub = IniString(root + "vise.ini", "vise", "scripts_dir", "scripts");
    if (sub.size() > 1 && (sub[1] == ':' || sub[0] == '\\' || sub[0] == '/')) return sub + "\\";
    return root + sub + "\\";
}

// Once, on the render thread (the bridge's calls want VISE's frame): the bridge, then each face at each size. The fonts
// are built before VISE's next frame; until then push_font refuses and the text keeps the built-in face.
void FontsLoad(float H) {
    g_fontsTried = true;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    using GetBridge = int(VISE_CALL*)(void*, std::uint32_t);
    auto get = core ? reinterpret_cast<GetBridge>(GetProcAddress(core, "vise_core_get_ui_bridge")) : nullptr;
    if (!get || !get(&g_ui, sizeof g_ui) || g_ui.size < sizeof g_ui || !g_ui.load_font || !g_ui.push_font ||
        !g_ui.pop_font || !g_ui.measure_text) {
        Log("menu fonts: VISE gives no UI bridge (vise_core_get_ui_bridge): the overlay's own face");
        return;
    }
    const std::string ini = g_dir + "ui.ini", scripts = ViseScripts();
    std::string said;
    for (int f = 0; f < kFaces; ++f) {
        const std::string file = IniString(ini, "fonts", kFaceKey[f], kFaceDefault[f]);
        if (file.empty() || file == "off") continue;
        const std::string rel = "hotcofvie\\fonts\\" + file;
        if (GetFileAttributesA((scripts + rel).c_str()) == INVALID_FILE_ATTRIBUTES) {
            said += std::string(said.empty() ? "" : "; ") + kFaceKey[f] + " " + rel + " not found (setup copies it)";
            continue;
        }
        int sizes = 0;
        for (float scale : kLadder[f]) {
            if (scale <= 0) continue;
            float px = std::round(scale * 0.06f * H * 2.0f) * 0.5f;  // VISE rounds to half pixels
            px = px < 6.0f ? 6.0f : px > 128.0f ? 128.0f : px;
            if (std::uint32_t id = g_ui.load_font(g_ui.ctx, rel.c_str(), px)) {
                g_faceSizes[f].push_back(FontSize{id, px});
                ++sizes;
            }
        }
        said += std::string(said.empty() ? "" : "; ") + kFaceKey[f] + " " + file +
                (sizes ? " at " + std::to_string(sizes) + " sizes" : " refused (no asset folder: vise-luau.asi not loaded)");
        g_fontsOn = g_fontsOn || sizes > 0;
    }
    Log("menu fonts (asset folder %s): %s", scripts.c_str(), said.empty() ? "all off in ui.ini" : said.c_str());
}

// The menu's planned width of `s` at `px` in face `face`, in pixels (hcv::ui::TextWidth's tables)
float PlannedWidth(const std::string& s, float px, int face) {
    const auto& adv = hcv::ui::detail::kAdvance[face >= 0 && face < kFaces ? face : 0];
    std::uint32_t sum = 0;
    for (unsigned char ch : s) {
        if (ch >= 32 && ch <= 126) sum += adv[ch - 32];
        else if (ch >= 0xC0 || ch < 0x80) sum += 450;
    }
    return static_cast<float>(sum) / 1000.0f * px;
}

// Pushes the face's font for a line `px` tall; the scale to give the public draw_text, or 0 (nothing pushed)
float FontPush(const DrawItem& it, float px) {
    const int f = it.face >= 0 && it.face < kFaces ? it.face : 0;
    const auto& sizes = g_faceSizes[f].empty() ? g_faceSizes[0] : g_faceSizes[f];
    if (sizes.empty()) return 0.0f;
    const FontSize* use = &sizes.back();
    for (const FontSize& s : sizes)
        if (s.px >= px * 0.97f) { use = &s; break; }
    float w = 0.0f, h = 0.0f;
    g_ui.measure_text(g_ui.ctx, it.s.c_str(), use->id, &w, &h);  // 0 x 0 until the font is built
    if (!(h > 0.0f) || !g_ui.push_font(g_ui.ctx, use->id)) return 0.0f;
    float scale = px / use->px;
    const float drawn = w * scale, planned = PlannedWidth(it.s, px, it.face);
    if (planned > 0.0f && drawn > planned * 1.02f) scale *= planned / drawn;  // wider than the menu planned: narrowed
    if (!g_fontsSaid) {
        g_fontsSaid = true;
        Log("menu fonts: drawing in the loaded faces");
    }
    return scale;
}

void VISE_CALL Hud(void*, const vise_draw_api_v1* d) {
    if (!d || !d->draw_rect || !d->draw_text) return;
    std::shared_ptr<const DrawFrame> frame;
    {
        std::lock_guard<std::mutex> lock(g_frontLock);
        frame = g_front;
    }
    if (!frame || frame->empty()) return;
    const float W = d->viewport_width, H = d->viewport_height;
    if (!g_fontsTried && H > 0.0f) FontsLoad(H);
    static float base = 0.0f;  // the overlay font's size at scale 1
    if (base <= 0.0f && d->measure_text) {
        float w = 0.0f, h = 0.0f;
        d->measure_text(d->ctx, vise_str_view_t{"Ag", 2}, 1.0f, &w, &h);
        base = h > 1.0f ? h : 13.0f;
    }
    if (base <= 0.0f) base = 13.0f;
    for (const DrawItem& it : *frame) {
        const float r = ((it.rgba >> 24) & 255) / 255.0f, g = ((it.rgba >> 16) & 255) / 255.0f,
                    b = ((it.rgba >> 8) & 255) / 255.0f, a = (it.rgba & 255) / 255.0f;
        if (!it.text) {
            d->draw_rect(d->ctx, it.x * W, it.y * H, it.w * W, it.h * H, r, g, b, a, it.round > 0.0f ? it.round * H : 0.0f);
            continue;
        }
        const float px = it.scale * H * 0.06f;  // ScriptHook VI's text size (kTextScale)
        if (!(px >= 1.0f) || it.s.empty()) continue;
        const int align = it.align < 0 || it.align > 2 ? 0 : it.align;
        const float pushed = g_fontsOn ? FontPush(it, px) : 0.0f;
        d->draw_text(d->ctx, it.x * W, it.y * H, vise_str_view_t{it.s.data(), it.s.size()}, pushed > 0.0f ? pushed : px / base,
                     r, g, b, a, align);
        if (pushed > 0.0f) g_ui.pop_font(g_ui.ctx);
    }
}

// ---------------------------------------------------------------- the game's own UI (VISE proposal D1)
// VISE builds a table of the game's own UI (vise_gameui_api_v1: notices, prompts, pages, pause rows, pictures, and the
// game atlas, the game's font glyphs and button icons drawn into one picture) and hands it to vise-luau.asi only.
// Proposal D1 (letilav0/VISE PR #227) exports it as vise_core_get_gameui_api. When a VISE has it, this takes the table
// on the script fiber (its calls want the game thread), logs which surfaces verified, and asks for the atlas until it
// is ready: the icons for the prompts once the overlay can draw from the atlas (proposal D5, VISE issue #228). A VISE
// without the export: nothing happens. Nothing is added to the game's UI yet, so there is nothing to release.
vise_gameui_api_v1 g_gameUi{};
const vise_gameui_atlas* g_atlas = nullptr;
DWORD g_atlasAskAt = 0;
bool g_gameUiTried = false, g_gameUiOn = false, g_atlasDone = false;

template <class F>
bool GameUiHas(F vise_gameui_api_v1::*field) {
    const std::size_t end = static_cast<std::size_t>(reinterpret_cast<const char*>(&(g_gameUi.*field)) -
                                                     reinterpret_cast<const char*>(&g_gameUi)) + sizeof(F);
    return g_gameUiOn && g_gameUi.size >= end && g_gameUi.*field != nullptr;
}

void GameUiTick() {
    if (!g_gameUiTried) {
        g_gameUiTried = true;
        HMODULE core = GetModuleHandleW(L"vise_core.dll");
        using GetApi = int(VISE_CALL*)(void*, std::uint32_t);
        auto get = core ? reinterpret_cast<GetApi>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
        if (!get) return;  // VISE 0.5.0: no export (proposal D1)
        if (!get(&g_gameUi, sizeof g_gameUi) || g_gameUi.version != VISE_GAMEUI_API_VERSION || !g_gameUi.ctx) {
            Log("game UI: VISE exports its table but has none for this game build");
            return;
        }
        g_gameUiOn = true;
        const char* status = nullptr;
        if (GameUiHas(&vise_gameui_api_v1::status)) g_gameUi.status(g_gameUi.ctx, &status);
        Log("game UI: VISE's table (%u bytes, available %u): %s", g_gameUi.size, g_gameUi.available, status ? status : "-");
    }
    if (g_atlasDone || !GameUiHas(&vise_gameui_api_v1::game_atlas)) return;
    const DWORD now = GetTickCount();
    if (g_atlasAskAt && now - g_atlasAskAt < 2000) return;
    g_atlasAskAt = now;
    const vise_gameui_atlas* atlas = nullptr;
    const char* why = nullptr;
    const vise_status_t st = g_gameUi.game_atlas(g_gameUi.ctx, &atlas, &why);
    if (st == VISE_OK && !atlas) return;                // building
    if (st == VISE_ERR_NOT_FOUND || st == VISE_ERR_UNAVAILABLE) return;  // not final: asked again
    g_atlasDone = true;
    if (st != VISE_OK) {
        Log("game UI: no game atlas this session (%d: %s)", static_cast<int>(st), why ? why : "-");
        return;
    }
    g_atlas = atlas;
    std::string fonts, icons;
    for (std::uint32_t i = 0; i < atlas->font_count; ++i)
        fonts += std::string(i ? ", " : "") + (atlas->fonts[i].face ? atlas->fonts[i].face : "?") + " " +
                 std::to_string(atlas->fonts[i].size) + " px (" + std::to_string(atlas->fonts[i].glyph_count) + " glyphs)";
    for (std::uint32_t i = 0; i < atlas->icon_count; ++i)
        icons += std::string(i ? " " : "") + (atlas->icons[i].name ? atlas->icons[i].name : "?");
    Log("game UI: the game atlas %ux%u: fonts %s; %u icons: %s", atlas->width, atlas->height, fonts.c_str(),
        atlas->icon_count, icons.c_str());
}

// The phone pages (1.3.4, feature/phone-native): the scene reader's hook (hotcofvie_host.cpp, RbfReaderDetour)
// through VISE's register_hook, only when the core asks (rphone), out again on rphone off; VISE also takes it out when
// the plugin stops. Registering stops the game's other threads for a moment (VISE docs/hooks.md: tens of ms).
vise_handle_t g_rpHook{};
bool Has(const char* capability);   // below

int RphoneHookVise(int on) {
    if (!g_vise) return VISE_ERR_UNAVAILABLE;
    if (!on) {
        if (!g_rpHook.id) return VISE_OK;
        const vise_status_t st = g_vise->unregister_hook ? g_vise->unregister_hook(g_vise->ctx, g_rpHook) : VISE_ERR_NOT_SUPPORTED;
        Log("rphone: the scene reader unhooked: %s", vise_status_name(st));
        if (st == VISE_OK) {
            g_rpHook = vise_handle_t{};
            RpMarkHooked(kFnReader, false);
        }
        return st;
    }
    if (g_rpHook.id) return VISE_OK;
    if (g_vise->abi_minor < 6 || g_vise->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(void*) ||
        !g_vise->register_hook || !Has("hooks")) {
        Log("rphone: this VISE has no game function hooks (ABI %u.%u)", g_vise->abi_major, g_vise->abi_minor);
        return VISE_ERR_NOT_SUPPORTED;
    }
    char why[256];
    if (!RpFnOk(kFnReader, why, sizeof(why))) {   // the game's own entry, judged before our hook goes in
        Log("rphone: the scene reader NOT hooked: %s", why);
        return VISE_ERR_NOT_FOUND;
    }
    vise_hook_desc_v1 desc{};
    desc.size = sizeof(desc);
    desc.target_rva = kRpFns[kFnReader].rva;
    desc.detour = reinterpret_cast<void*>(&RbfReaderDetour);
    desc.original = reinterpret_cast<void**>(&g_rbfOriginal);
    desc.expected = kRpFns[kFnReader].entry;
    desc.expected_len = static_cast<std::uint32_t>(kRpFns[kFnReader].n);
    const vise_status_t st = g_vise->register_hook(g_vise->ctx, &desc, &g_rpHook);
    Log("rphone: the scene reader %s (VISE register_hook at rva %llX: %s)", st == VISE_OK ? "hooked" : "NOT hooked",
        static_cast<unsigned long long>(kRpFns[kFnReader].rva), vise_status_name(st));
    if (st != VISE_OK) g_rpHook = vise_handle_t{};
    else RpMarkHooked(kFnReader, true);
    return st;
}

const void* RphoneGameUiVise(std::uint32_t* size) {
    if (!g_gameUiOn) return nullptr;
    if (size) *size = g_gameUi.size;
    return &g_gameUi;
}

std::string g_viseScripts;
const char* RphoneScriptsVise() {
    if (g_viseScripts.empty()) g_viseScripts = ViseScripts();
    return g_viseScripts.c_str();
}

// UI_DISABLE_MENU_CONTROLS: while the menu is open, the game's controls its keys and a pad's buttons overlap (after
// ScriptHook VI's kMenuControls). Not FRONTEND_RDOWN / RRIGHT: they are how a pad's A and B reach the menu (core_pad.inl
// reads them with IS_CONTROL_PRESSED, which a disabled control fails, and GTA VI has no IS_DISABLED_CONTROL_PRESSED).
// What the pad's buttons would do on foot is off instead: sprint, jump, dive, duck, enter, reload, cover, the context
// actions, and what vodka's B key also sends there (X: the light attack, the next camera; seen with ctlwatch,
// 2026-12-13), RB's character switch and LB's weapon wheel.
void NoMenuKeys() {
    static const std::uint64_t disable = Id("DISABLE_CONTROL_ACTION");
    if (!disable) return;
    static const char* const kControls[] = {
        "INPUT_FRONTEND_UP",    "INPUT_FRONTEND_DOWN",    "INPUT_FRONTEND_LEFT",   "INPUT_FRONTEND_RIGHT",
        "INPUT_FRONTEND_ACCEPT", "INPUT_FRONTEND_CANCEL",
        "INPUT_PHONE",          "INPUT_CHARACTER_WHEEL",  "INPUT_SELECT_WEAPON_UNARMED", "INPUT_ATTACK",
        "INPUT_AIM",            "INPUT_MELEE_ATTACK",
        "INPUT_SPRINT",         "INPUT_JUMP",             "INPUT_DIVE",            "INPUT_DUCK",
        "INPUT_ENTER",          "INPUT_RELOAD",           "INPUT_COVER",           "INPUT_TALK",
        "INPUT_CONTEXT",        "INPUT_CONTEXT_A",        "INPUT_CONTEXT_B",       "INPUT_CONTEXT_ACTION",
        "INPUT_CONTEXT_SECONDARY", "INPUT_INTERACTION_MENU", "INPUT_SPECIAL_ABILITY",
        "INPUT_CONTEXT_X",      "INPUT_CONTEXT_Y",        "INPUT_MELEE_ATTACK_LIGHT", "INPUT_NEXT_CAMERA",
        "INPUT_INTERACT_NEG",   "INPUT_INTERACT_POS",     "INPUT_PICKUP",          "INPUT_QUICK_THROW_AIM",
        "INPUT_SWITCH_CHARACTER", "INPUT_OPEN_WHEEL_MENU", "INPUT_INTERACT_LOCKON", "INPUT_INTERACT_LOCKON_NEG",
        "INPUT_INTERACT_LOCKON_POS", "INPUT_INTERACT_LOCKON_ROB"};
    for (const char* c : kControls) {
        vise_native_ctx_v1 call{};
        call.size = sizeof call;
        call.arg_count = 3;
        call.args[0] = 0;
        call.args[1] = hcv_engine_hash(c) & 0xFFFFFFFFull;   // the control's atStringHash
        call.args[2] = 0;
        g_vise->invoke_native(g_vise->ctx, disable, &call);
    }
}

// ---------------------------------------------------------------- the hcv_api the core sees

void NativeInit(std::uint64_t key) {
    g_key64 = key;
    g_call = vise_native_ctx_v1{};
    g_call.size = sizeof g_call;
    g_overflow = false;
}

void NativePush(std::uint64_t v) {
    if (g_call.arg_count < VISE_NATIVE_MAX_ARGS) g_call.args[g_call.arg_count++] = v;
    else g_overflow = true;
}

std::uint64_t* NativeCall() {
    if (g_key64 == kDrawRect) {
        if (g_call.arg_count >= 5 && g_back.size() < 4096) {
            DrawItem it;
            it.x = CellFloat(g_call.args[0]), it.y = CellFloat(g_call.args[1]);
            it.w = CellFloat(g_call.args[2]), it.h = CellFloat(g_call.args[3]);
            it.rgba = static_cast<std::uint32_t>(g_call.args[4]);
            if (g_call.arg_count >= 6) it.round = CellFloat(g_call.args[5]);
            g_back.push_back(std::move(it));
        }
        return g_call.returns;
    }
    if (g_key64 == kDrawText) {
        if (g_call.arg_count >= 7 && g_call.args[0] && g_back.size() < 4096) {
            DrawItem it;
            it.text = true;
            it.s = Latin1Text(reinterpret_cast<const char*>(g_call.args[0]));
            it.x = CellFloat(g_call.args[1]), it.y = CellFloat(g_call.args[2]), it.scale = CellFloat(g_call.args[3]);
            it.face = static_cast<int>(static_cast<std::int32_t>(g_call.args[4]));
            it.rgba = static_cast<std::uint32_t>(g_call.args[5]);
            it.align = static_cast<int>(static_cast<std::int32_t>(g_call.args[6]));
            g_back.push_back(std::move(it));
        }
        return g_call.returns;
    }
    if (g_key64 == kNoMenuKeys) {
        NoMenuKeys();
        return g_call.returns;
    }
    if (g_overflow || !g_vise) return g_call.returns;
    auto it = g_ids.find(g_key64);
    if (it != g_ids.end()) g_vise->invoke_native(g_vise->ctx, it->second, &g_call);
    else if (IsRawId(g_key64)) g_vise->invoke_native(g_vise->ctx, g_key64, &g_call);
    return g_call.returns;
}

int NativeExists(std::uint64_t key) {
    return key == kDrawRect || key == kDrawText || key == kNoMenuKeys || g_ids.count(key) || IsRawId(key) ? 1 : 0;
}

// ---------------------------------------------------------------- world_get_all: the peds near the player
// GET_PED_NEARBY_PEDS(player, &array, -1), as VISE's own menu lists them (plugins/vise-menu, trainer.cpp; the array's
// layout after ACDevkit/Kerosene, MIT): the native writes a pointer to a managed script array into the first cell:
// its element count at +0x10, the 16-byte references from +0x28. Read under SEH. Each call makes such an array, so the
// list is kept 300 ms (the Select page asks four times a second). Other kinds: unsupported (never objects: listing
// them makes a reference per object, see core_places.inl).
constexpr std::uint64_t kNearbyPeds = 0x8173B594DC070A03ull;  // PED::GET_PED_NEARBY_PEDS (VISE natives.1.0.2.1.json)

int ReadRefs(std::uintptr_t arr, hcv_entity_ref* out, int max) {  // SEH only: nothing here needs unwinding
    __try {
        const std::uint64_t count = *reinterpret_cast<const std::uint64_t*>(arr + 0x10);
        if (count > 512) return -1;
        int n = 0;
        for (std::uint64_t i = 0; i < count && n < max; ++i) {
            const std::uint64_t* p = reinterpret_cast<const std::uint64_t*>(arr + 0x28 + i * 16);
            if (p[0] || p[1]) {
                out[n].lo = p[0];
                out[n].hi = p[1];
                ++n;
            }
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int WorldGetAll(std::uint32_t kind, hcv_entity_ref* out, int max) {
    if (kind != HCV_ENTITY_PED) return HCV_E_UNSUPPORTED;
    static hcv_entity_ref cache[512];
    static int cached = 0;
    static DWORD at = 0;
    static bool have = false;
    const DWORD now = GetTickCount();
    if (!have || now - at > 300) {
        have = true;
        at = now;
        cached = 0;
        static const std::uint64_t player = Id("PLAYER_PED_ID");
        if (!player || !g_vise) return 0;
        vise_native_ctx_v1 me{};
        me.size = sizeof me;
        if (g_vise->invoke_native(g_vise->ctx, player, &me) != VISE_OK || !(me.returns[0] || me.returns[1])) return 0;
        alignas(16) std::uint64_t buf[8] = {};
        vise_native_ctx_v1 call{};
        call.size = sizeof call;
        call.arg_count = 4;
        call.args[0] = me.returns[0];
        call.args[1] = me.returns[1];
        call.args[2] = reinterpret_cast<std::uint64_t>(buf);
        call.args[3] = ~0ull;  // ignore type -1: every ped
        if (g_vise->invoke_native(g_vise->ctx, kNearbyPeds, &call) != VISE_OK || buf[0] < 0x10000) return 0;
        cached = (std::max)(0, ReadRefs(static_cast<std::uintptr_t>(buf[0]), cache, 512));
    }
    for (int i = 0; i < cached && i < max; ++i) out[i] = cache[i];
    return cached;
}

// The core's own waits only wait: what it drew so far stays in the back list and the last whole frame stays on screen.
// The frame is published once, at the end of each tick (Script's loop). Publishing at every wait showed the half-drawn
// frame of a tick that waits inside (the scene's start loading its clips behind the Cinematic black): the black went,
// for a moment, while the pair undressed (2026-12-12).
void ScriptWait(std::uint32_t ms) {
    g_vise->script_wait(g_vise->ctx, static_cast<double>(ms));
}

std::uint32_t Build() { return kBuild; }
const char* Game() { return "GTA VI via VISE"; }
void ApiLog(const char* m) { LogLine(m); }

hcv_api g_api{};

void BuildApi() {
    g_api.size = sizeof g_api;
    g_api.abi_major = HCV_ABI_MAJOR;
    g_api.abi_minor = HCV_ABI_MINOR;
    g_api.log = &ApiLog;
    g_api.game_name = &Game;
    g_api.game_build = &Build;
    g_api.script_wait = &ScriptWait;
    g_api.native_init = &NativeInit;
    g_api.native_push64 = &NativePush;
    g_api.native_call = &NativeCall;
    g_api.native_exists = &NativeExists;
    g_api.world_get_all = &WorldGetAll;
}

// ---------------------------------------------------------------- keys, the script

void VISE_CALL Key(void*, std::uint32_t vk, std::int32_t down, std::uint32_t) {
    OnKey(vk, down ? 1 : 0, nullptr);
}

void VISE_CALL Script(void*) {
    // the game image (the hooks and the core's patches need it): VISE matches it once the title is mapped
    for (;;) {
        vise_target_image_info_v1 image{};
        image.size = sizeof image;
        if (g_vise->target_image(g_vise->ctx, &image) == VISE_OK && image.base_address) {
            if (image.coff_timestamp != kBuild) {
                Log("the game is build %u, not %u: Hot CofVIe stays off", image.coff_timestamp, kBuild);
                return;
            }
            g_base = static_cast<std::uintptr_t>(image.base_address);
            RpVerifyAll();   // the phone pages: every function's own entry judged before anything of ours is hooked
            break;
        }
        g_vise->script_wait(g_vise->ctx, 250.0);
    }
    std::string why = HookApply();
    Log("game image at %p (VISE); outfit tracking: %s", reinterpret_cast<void*>(g_base), why.empty() ? "on" : why.c_str());
    SetupHost(&g_api);
    g_hostApi.hook_ok = why.empty() ? 1 : 0;
    CleanRuntime();
    if (!LoadCore()) Log("core: none running; it loads when %s appears or changes", g_coreFile.c_str());
    for (;;) {   // never returns: the core's frame, the frame published, a wait
        BridgeBefore();   // a script's next command for the core
        HostFrame();
        BridgeAfter();    // its results, and the core's texts for the scripts
        Publish();
        GameUiTick();
        g_vise->script_wait(g_vise->ctx, 0.0);
    }
}

std::string ModuleDir() {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&ModuleDir), &self);
    char path[MAX_PATH] = {};
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    std::string dir(path, n);
    std::size_t slash = dir.find_last_of("\\/");
    dir = slash == std::string::npos ? std::string() : dir.substr(0, slash + 1);
    // VISE's plugin hot reload loads a copy from plugins\.vise-hot\ (vise.ini enable_plugin_watch, or
    // vise_core_reload_plugin): the mod's folder is still plugins\hotcofvie\ (a teammate's review, 2026-12-13)
    const std::string hot = ".vise-hot\\";
    if (dir.size() > hot.size()) {
        std::string tail = dir.substr(dir.size() - hot.size());
        for (char& ch : tail) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (tail == hot) dir.resize(dir.size() - hot.size());
    }
    return dir;
}

vise_str_view_t View(const char* s) { return vise_str_view_t{s, std::strlen(s)}; }

bool Has(const char* capability) {
    std::int32_t present = 0;
    return g_vise->query_capability(g_vise->ctx, View(capability), &present) == VISE_OK && present;
}

}  // namespace vise_host

extern "C" VISE_PLUGIN_EXPORT vise_status_t VISE_CALL vise_plugin_init(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    using namespace vise_host;
    // our own test, not vise_host_compatible: the header is VISE v0.6.0's (ABI 1.7) for its hook calls, but the mod
    // runs on ABI 1.5 and up (VISE v0.5.0); what a newer ABI adds is asked for where it is used
    if (!host || host->size < offsetof(vise_host_api_v1, return_to_pause_entry) + sizeof(void*) ||
        host->abi_major != VISE_ABI_MAJOR || host->abi_minor < 5)
        return VISE_ERR_ABI_MISMATCH;
    if (!info || !host->register_script || !host->script_wait || !host->invoke_native || !host->target_image ||
        !host->register_key || !host->query_capability)
        return VISE_ERR_INVALID_ARG;
    if (g_vise) return VISE_ERR_ALREADY_REGISTERED;
    g_vise = host;
    InitializeCriticalSection(&g_logLock);
    InitializeCriticalSection(&g_lookLock);
    InitializeCriticalSection(&g_keyLock);
    InitializeCriticalSection(&g_rpLock);
    // the phone pages (research/phone-native): what the host's rphone calls use (only when the core asks)
    g_rpHookImpl = &RphoneHookVise;
    g_rpGameUiImpl = &RphoneGameUiVise;
    g_rpScriptsImpl = &RphoneScriptsVise;
    g_dir = ModuleDir() + "hotcofvie\\";
    CreateDirectoryA(g_dir.c_str(), nullptr);
    g_log = std::fopen((g_dir + "hotcofvie.log").c_str(), "ab");
    Log("================ hotcofvie.asi (host) loaded in VISE (ABI %u.%u)", host->abi_major, host->abi_minor);
    BuildIds();
    BuildApi();
    hcv::api() = &g_api;
    if (!Has("fibers") || !Has("natives")) {
        Log("VISE lacks script fibers or natives: Hot CofVIe stays off");
        g_vise = nullptr;
        return VISE_ERR_NOT_SUPPORTED;
    }
    vise_status_t st = host->register_script(host->ctx, &Script, nullptr, &g_script);
    if (st != VISE_OK) {
        Log("VISE would not start the script fiber (%d)", static_cast<int>(st));
        g_vise = nullptr;
        return st;
    }
    BridgeSubscribe(host);
    if (Has("keyboard")) host->register_key(host->ctx, &Key, nullptr, &g_key);
    else Log("VISE has no keyboard events: the menu keys will not work");
    if (host->register_hud && Has("overlay_draw")) host->register_hud(host->ctx, &Hud, nullptr, &g_hud);
    else Log("VISE's overlay is off (vise.ini enable_overlay = true): the menu and HUD will not show");
    // the pose pass (hotcofvie_host.cpp): VISE's game function hooks (ABI 1.6, the "hooks" capability)
    if (host->abi_minor >= 6 && host->size >= offsetof(vise_host_api_v1, unregister_hook) + sizeof(void*) &&
        host->register_hook && Has("hooks")) {
        vise_hook_desc_v1 desc{};
        desc.size = sizeof(desc);
        desc.target_rva = kRvaEvalPose;
        desc.detour = reinterpret_cast<void*>(&PoseDetour);
        desc.original = reinterpret_cast<void**>(&g_poseOriginal);
        desc.expected = kEvalPoseStart;
        desc.expected_len = static_cast<std::uint32_t>(sizeof(kEvalPoseStart));
        vise_handle_t hook{};
        const vise_status_t hs = host->register_hook(host->ctx, &desc, &hook);
        g_hostApi.pose_hook_ok = hs == VISE_OK ? 1 : 0;
        Log("pose pass: %s (VISE register_hook at rva %llX: %s)", hs == VISE_OK ? "hooked" : "not hooked",
            static_cast<unsigned long long>(kRvaEvalPose), vise_status_name(hs));
    } else {
        Log("pose pass: not hooked (this VISE has no game function hooks: ABI %u.%u)", host->abi_major, host->abi_minor);
    }
    // the ABI the mod needs (1.5), not the header's: an older VISE must not turn the plugin away for it
    *info = vise_plugin_info_v1{sizeof(vise_plugin_info_v1), VISE_ABI_MAJOR, 5, View("Hot CofVIe"),
                                View(HOTCOFVIE_VERSION "-vise"), View("Hot CofVIe contributors")};
    return VISE_OK;
}

extern "C" VISE_PLUGIN_EXPORT void VISE_CALL vise_plugin_shutdown(const vise_host_api_v1* host) {
    using namespace vise_host;
    if (!g_vise || host != g_vise) return;
    BridgeUnsubscribe(host);
    RphoneArm(0, nullptr, 0, nullptr, 0);   // the phone pages: the scene reader's hook passes everything on (VISE takes it out)
    g_rpHook = vise_handle_t{};
    RpMarkHooked(kFnReader, false);   // VISE takes our hook out as the plugin stops (the UI root stays: the host is pinned)
    if (g_hud.id && host->unregister_hud) host->unregister_hud(host->ctx, g_hud);
    if (g_key.id && host->unregister_key) host->unregister_key(host->ctx, g_key);
    if (g_script.id && host->unregister_script) host->unregister_script(host->ctx, g_script);
    std::string unhooked = UnhookApply();   // the game's apply handler as it was (a reload of the plugin hooks it anew)
    if (!unhooked.empty()) Log("hotcofvie.asi: the apply hook left in place: %s", unhooked.c_str());
    Log("hotcofvie.asi: VISE shut down");
    g_vise = nullptr;
}
