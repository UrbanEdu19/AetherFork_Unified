// AetherPlus.cpp — Addon nativo para AetherMenu (F4) / Kerosene ABI 1.3
// Compilado para runtime\bin\mods\AetherPlus.asi
// Adiciona: Velocimetro & Telemetria HUD Aether Cyan, Frota/Escolta Rapida,
// Rampa Sandbox, Locais Extras em Teleporte e Hotkeys configuraveis no F4.

#include "kerosene_addon.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <mutex>

KEROSENE_ADDON_MANIFEST("com.aetherfork.plus", "AetherPlus Extras", "1.0.0", 0);

struct SpawnedRef {
    uint64_t handle[2];
};

static const KeroseneApiV1* g_api = nullptr;
static std::mutex g_spawn_mtx;
static std::vector<SpawnedRef> g_spawned;

// Menus e itens
static KeroMenu g_menu_root = 0;
static KeroMenu g_menu_hud = 0;
static KeroMenu g_menu_fleet = 0;
static KeroMenu g_menu_pos = 0;
static KeroHud  g_hud_speedo = 0;

// Estado do HUD
static int32_t g_hud_enabled = 1;
static int32_t g_hud_unit_mph = 0; // 0 = km/h, 1 = mph
static int32_t g_hud_show_coords = 1;
static int32_t g_hud_show_bar = 1;
static int32_t g_in_vehicle = 0;

// Calculo de velocidade por delta de posicao
static float g_prev_x = 0.0f, g_prev_y = 0.0f, g_prev_z = 0.0f;
static double g_prev_time = 0.0;
static int g_has_prev_pos = 0;
static float g_speed_kmh = 0.0f;
static float g_cur_x = 0.0f, g_cur_y = 0.0f, g_cur_z = 0.0f, g_cur_h = 0.0f;

static KeroHotkey g_hk_spawn_car = 0;
static KeroHotkey g_hk_spawn_ramp = 0;

static void record_spawn(const uint64_t h[2]) {
    std::lock_guard<std::mutex> lk(g_spawn_mtx);
    SpawnedRef r;
    r.handle[0] = h[0];
    r.handle[1] = h[1];
    g_spawned.push_back(r);
}

static const char* heading_cardinal(float rad) {
    // Em GTA: heading 0 = Norte (+Y), sentido anti-horario
    float deg = std::fmod(-rad * (180.0f / 3.14159265f), 360.0f);
    if (deg < 0.0f) deg += 360.0f;
    static const char* dirs[] = {"N", "NE", "L", "SE", "S", "SO", "O", "NO"};
    int idx = static_cast<int>((deg + 22.5f) / 45.0f) & 7;
    return dirs[idx];
}

static void KEROSENE_CALL on_tick(void* /*user*/, double dt_seconds) {
    if (!g_api || !KEROSENE_API_HAS(g_api, get_player_position)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) == KEROSENE_OK) {
        g_cur_x = pos[0];
        g_cur_y = pos[1];
        g_cur_z = pos[2];
        g_cur_h = pos[3];

        if (g_has_prev_pos && dt_seconds > 0.001) {
            float dx = g_cur_x - g_prev_x;
            float dy = g_cur_y - g_prev_y;
            float dz = g_cur_z - g_prev_z;
            float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            float raw_kmh = static_cast<float>((dist / dt_seconds) * 3.6);
            // Filtro anti-teleporte e suavizacao
            if (raw_kmh < 600.0f) {
                g_speed_kmh = g_speed_kmh * 0.70f + raw_kmh * 0.30f;
            }
        }
        g_prev_x = g_cur_x;
        g_prev_y = g_cur_y;
        g_prev_z = g_cur_z;
        g_has_prev_pos = 1;
    }

    if (g_hud_speedo && KEROSENE_API_HAS(g_api, hud_set_visible)) {
        g_api->hud_set_visible(g_api->context, g_hud_speedo, g_hud_enabled ? 1 : 0);
    }
}

static void KEROSENE_CALL on_hud_draw(void* /*user*/, const KeroHudFrameV1* frame) {
    if (!g_api || !KEROSENE_API_HAS(g_api, draw_box)) return;

    const bool editing = (frame->flags & KEROSENE_FRAME_EDITING) != 0;
    if (!g_hud_enabled && !editing) return;

    float w = frame->width;
    float h = frame->height;

    // Painel estilo Aether Noir (Preto Translucido #070709C8 + Ambar Dourado #F59E0B)
    KeroBoxStyleV1 box = {};
    box.size = sizeof(KeroBoxStyleV1);
    box.fill = 0x070709C8u;
    box.fill_to = 0x0E0E13D4u;
    box.horizontal = 0;
    box.radius = 12.0f;
    box.border = 0xF59E0B88u;
    box.border_width = 1.5f;
    box.shadow = 0x00000090u;
    box.shadow_size = 10.0f;
    box.shadow_y = 3.0f;
    g_api->draw_box(g_api->context, 0.0f, 0.0f, w, h, &box);

    // Barra superior de destaque Aether Ambar
    g_api->draw_rect(g_api->context, 12.0f, 0.0f, w - 24.0f, 2.5f, 0xF59E0BFFu);

    float spd = g_hud_unit_mph ? (g_speed_kmh * 0.621371f) : g_speed_kmh;
    if (editing && spd < 1.0f) spd = 128.0f;
    const char* unit_str = g_hud_unit_mph ? "MPH" : "KM/H";

    char spd_buf[32];
    std::snprintf(spd_buf, sizeof(spd_buf), "%d", static_cast<int>(spd + 0.5f));

    // Arco de velocidade a esquerda
    if (g_hud_show_bar && KEROSENE_API_HAS(g_api, draw_arc)) {
        float cx = 54.0f;
        float cy = 58.0f;
        float rad = 36.0f;
        g_api->draw_arc(g_api->context, cx, cy, rad, 6.0f, -125.0f, 125.0f, 0x1E293BAAu);
        float max_spd = g_hud_unit_mph ? 180.0f : 280.0f;
        float frac = spd / max_spd;
        if (frac > 1.0f) frac = 1.0f;
        if (frac > 0.01f) {
            float end_deg = -125.0f + frac * 250.0f;
            uint32_t arc_col = (frac > 0.80f) ? 0xF87171FFu : 0xF59E0BFFu;
            g_api->draw_arc(g_api->context, cx, cy, rad, 6.0f, -125.0f, end_deg, arc_col);
        }
    }

    // Numero grande da velocidade
    KeroTextStyleV1 num_st = KEROSENE_TEXT_STYLE(40.0f, 0xFFFFFFFFu);
    num_st.font = KEROSENE_FONT_CONDENSED;
    num_st.flags = KEROSENE_TEXT_RIGHT | KEROSENE_TEXT_MIDDLE | KEROSENE_TEXT_SHADOW;
    g_api->draw_text_ex(g_api->context, w - 62.0f, 44.0f, spd_buf, &num_st);

    // Unidade + Rumo cardeal
    char unit_buf[32];
    std::snprintf(unit_buf, sizeof(unit_buf), "%s  %s", unit_str, heading_cardinal(g_cur_h));
    KeroTextStyleV1 unit_st = KEROSENE_TEXT_STYLE(16.0f, 0xF59E0BFFu);
    unit_st.font = KEROSENE_FONT_CONDENSED;
    unit_st.flags = KEROSENE_TEXT_LEFT | KEROSENE_TEXT_MIDDLE;
    g_api->draw_text_ex(g_api->context, w - 56.0f, 48.0f, unit_buf, &unit_st);

    // Coordenadas
    if (g_hud_show_coords) {
        char pos_buf[64];
        std::snprintf(pos_buf, sizeof(pos_buf), "X: %.0f   Y: %.0f   Z: %.0f", g_cur_x, g_cur_y, g_cur_z);
        KeroTextStyleV1 pos_st = KEROSENE_TEXT_STYLE(14.0f, 0x94A3B8FFu);
        pos_st.flags = KEROSENE_TEXT_LEFT | KEROSENE_TEXT_BOTTOM;
        g_api->draw_text_ex(g_api->context, 14.0f, h - 10.0f, pos_buf, &pos_st);
    }
}

// Jobs de Spawn (devem rodar dentro de post_job!)
static void KEROSENE_CALL job_spawn_convoy(void* /*user*/) {
    if (!g_api || !KEROSENE_API_HAS(g_api, spawn_vehicle)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) != KEROSENE_OK) return;

    const char* cars[3] = {"cheetah", "coquette", "banshee"};
    float fx = -std::sin(pos[3]);
    float fy = std::cos(pos[3]);
    float rx = fy;
    float ry = -fx;

    int made = 0;
    for (int i = 0; i < 3; ++i) {
        uint64_t key = g_api->model_key(g_api->context, cars[i]);
        if (!key) continue;
        float dist_fwd = 5.5f + i * 5.0f;
        float side = (i == 1) ? 2.5f : ((i == 2) ? -2.5f : 0.0f);
        uint64_t h[2] = {0, 0};
        if (g_api->spawn_vehicle(g_api->context, key, pos[0] + fx * dist_fwd + rx * side,
                                 pos[1] + fy * dist_fwd + ry * side, pos[2] + 0.5f, pos[3], h) == KEROSENE_OK) {
            record_spawn(h);
            made++;
        }
    }
    char msg[96];
    std::snprintf(msg, sizeof(msg), "AetherPlus: Comboio criado (%d veiculos).", made);
    g_api->notify(g_api->context, msg);
}

static void KEROSENE_CALL job_spawn_heli(void* /*user*/) {
    if (!g_api || !KEROSENE_API_HAS(g_api, spawn_vehicle)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) != KEROSENE_OK) return;

    const char* candidates[3] = {"maverick", "buzzard", "frogger"};
    float fx = -std::sin(pos[3]);
    float fy = std::cos(pos[3]);
    for (int i = 0; i < 3; ++i) {
        uint64_t key = g_api->model_key(g_api->context, candidates[i]);
        if (!key) continue;
        uint64_t h[2] = {0, 0};
        if (g_api->spawn_vehicle(g_api->context, key, pos[0] + fx * 8.0f, pos[1] + fy * 8.0f, pos[2] + 1.0f, pos[3], h) == KEROSENE_OK) {
            record_spawn(h);
            g_api->notify(g_api->context, "AetherPlus: Helicoptero de apoio pronto!");
            return;
        }
    }
    g_api->notify(g_api->context, "AetherPlus: Nao foi possivel spawnar helicoptero aqui.");
}

static void KEROSENE_CALL job_spawn_quick_car(void* /*user*/) {
    if (!g_api || !KEROSENE_API_HAS(g_api, spawn_vehicle)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) != KEROSENE_OK) return;

    uint64_t key = g_api->model_key(g_api->context, "cheetah");
    if (!key) key = g_api->model_key(g_api->context, "comet2");
    if (!key) return;

    float fx = -std::sin(pos[3]);
    float fy = std::cos(pos[3]);
    uint64_t h[2] = {0, 0};
    if (g_api->spawn_vehicle(g_api->context, key, pos[0] + fx * 4.5f, pos[1] + fy * 4.5f, pos[2] + 0.4f, pos[3], h) == KEROSENE_OK) {
        record_spawn(h);
        g_api->notify(g_api->context, "AetherPlus: Esportivo rapido spawnado!");
    }
}

static void KEROSENE_CALL job_spawn_escort(void* /*user*/) {
    if (!g_api || !KEROSENE_API_HAS(g_api, spawn_ped)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) != KEROSENE_OK) return;

    const char* peds[2] = {"s_m_m_fibsec_01", "s_m_y_swat_01"};
    int made = 0;
    for (int i = 0; i < 4; ++i) {
        float ang = pos[3] + (i * 1.570796f);
        float px = pos[0] + std::cos(ang) * 2.5f;
        float py = pos[1] + std::sin(ang) * 2.5f;
        uint64_t key = g_api->model_key(g_api->context, peds[i % 2]);
        if (!key) continue;
        uint64_t h[2] = {0, 0};
        if (g_api->spawn_ped(g_api->context, key, px, py, pos[2] + 0.2f, pos[3], h) == KEROSENE_OK) {
            record_spawn(h);
            made++;
        }
    }
    char msg[96];
    std::snprintf(msg, sizeof(msg), "AetherPlus: %d agentes de escolta spawnados!", made);
    g_api->notify(g_api->context, msg);
}

static void KEROSENE_CALL job_spawn_ramp(void* /*user*/) {
    if (!g_api || !KEROSENE_API_HAS(g_api, spawn_object)) return;
    float pos[4] = {0, 0, 0, 0};
    if (g_api->get_player_position(g_api->context, pos) != KEROSENE_OK) return;

    const char* ramps[2] = {"prop_mp_ramp_01", "prop_mp_ramp_02"};
    float fx = -std::sin(pos[3]);
    float fy = std::cos(pos[3]);
    for (int i = 0; i < 2; ++i) {
        uint64_t key = g_api->model_key(g_api->context, ramps[i]);
        if (!key) continue;
        uint64_t h[2] = {0, 0};
        if (g_api->spawn_object(g_api->context, key, pos[0] + fx * 6.5f, pos[1] + fy * 6.5f, pos[2] - 0.3f, pos[3], h) == KEROSENE_OK) {
            record_spawn(h);
            g_api->notify(g_api->context, "AetherPlus: Rampa de salto posicionada!");
            return;
        }
    }
    g_api->notify(g_api->context, "AetherPlus: Modelo de rampa indisponivel neste local.");
}

static void clear_all_spawned() {
    if (!g_api || !KEROSENE_API_HAS(g_api, delete_spawned)) return;
    std::lock_guard<std::mutex> lk(g_spawn_mtx);
    int removed = 0;
    for (const auto& r : g_spawned) {
        if (g_api->delete_spawned(g_api->context, r.handle) == KEROSENE_OK) {
            removed++;
        }
    }
    g_spawned.clear();
    char msg[96];
    std::snprintf(msg, sizeof(msg), "AetherPlus: %d entidades removidas.", removed);
    g_api->notify(g_api->context, msg);
}

// Callbacks de UI
static void KEROSENE_CALL act_convoy(void*) { if (g_api) g_api->post_job(g_api->context, "aetherplus.convoy", job_spawn_convoy, nullptr); }
static void KEROSENE_CALL act_heli(void*) { if (g_api) g_api->post_job(g_api->context, "aetherplus.heli", job_spawn_heli, nullptr); }
static void KEROSENE_CALL act_quick_car(void*) { if (g_api) g_api->post_job(g_api->context, "aetherplus.car", job_spawn_quick_car, nullptr); }
static void KEROSENE_CALL act_escort(void*) { if (g_api) g_api->post_job(g_api->context, "aetherplus.escort", job_spawn_escort, nullptr); }
static void KEROSENE_CALL act_ramp(void*) { if (g_api) g_api->post_job(g_api->context, "aetherplus.ramp", job_spawn_ramp, nullptr); }
static void KEROSENE_CALL act_clear(void*) { clear_all_spawned(); }

static void KEROSENE_CALL tog_hud(void*, int32_t v) { g_hud_enabled = v; }
static void KEROSENE_CALL list_unit(void*, int32_t idx) { g_hud_unit_mph = idx; }
static void KEROSENE_CALL tog_coords(void*, int32_t v) { g_hud_show_coords = v; }
static void KEROSENE_CALL tog_bar(void*, int32_t v) { g_hud_show_bar = v; }

static void KEROSENE_CALL info_spawn_count(void*, char* out, uint32_t cap) {
    std::lock_guard<std::mutex> lk(g_spawn_mtx);
    std::snprintf(out, cap, "%zu", g_spawned.size());
}

static void KEROSENE_CALL info_cur_pos(void*, char* out, uint32_t cap) {
    std::snprintf(out, cap, "%.1f, %.1f, %.1f (%s)", g_cur_x, g_cur_y, g_cur_z, heading_cardinal(g_cur_h));
}

static void KEROSENE_CALL info_cur_speed(void*, char* out, uint32_t cap) {
    float spd = g_hud_unit_mph ? (g_speed_kmh * 0.621371f) : g_speed_kmh;
    std::snprintf(out, cap, "%.0f %s", spd, g_hud_unit_mph ? "mph" : "km/h");
}

static void KEROSENE_CALL on_hotkey_car(void*, KeroHotkey, uint32_t ev) {
    if (ev == KEROSENE_HOTKEY_DOWN && g_api) {
        g_api->post_job(g_api->context, "aetherplus.hk.car", job_spawn_quick_car, nullptr);
    }
}

static void KEROSENE_CALL on_hotkey_ramp(void*, KeroHotkey, uint32_t ev) {
    if (ev == KEROSENE_HOTKEY_DOWN && g_api) {
        g_api->post_job(g_api->context, "aetherplus.hk.ramp", job_spawn_ramp, nullptr);
    }
}

static void KEROSENE_CALL on_event(void*, const KeroEventV1* ev) {
    if (!ev) return;
    if (ev->type == KEROSENE_EVENT_EFFECTS_OFF) {
        g_hud_enabled = 0;
        clear_all_spawned();
    } else if (ev->type == KEROSENE_EVENT_VEHICLE_ENTERED) {
        g_in_vehicle = 1;
    } else if (ev->type == KEROSENE_EVENT_VEHICLE_EXITED) {
        g_in_vehicle = 0;
    }
}

static void register_extra_locations() {
    if (!g_api || !KEROSENE_API_HAS(g_api, add_location)) return;
    struct Loc { const char* name; float x, y, z; const char* cat; };
    static const Loc locs[] = {
        {"Vice Beach - Orla Central", 1245.0f, -1580.0f, 12.0f, "AetherPlus"},
        {"Aeroporto Internacional (Pista)", -1120.0f, -2850.0f, 14.0f, "AetherPlus"},
        {"Porto de Vice City (Docas)", 850.0f, -2950.0f, 6.0f, "AetherPlus"},
        {"Centro Financeiro (Downtown)", 210.0f, -890.0f, 32.0f, "AetherPlus"},
        {"Grassrivers (Pantano Norte)", -1850.0f, 2150.0f, 8.0f, "AetherPlus"},
        {"Gellhorn / Port Gellhorn", -2650.0f, -450.0f, 12.0f, "AetherPlus"}
    };
    for (const auto& l : locs) {
        g_api->add_location(g_api->context, l.name, l.x, l.y, l.z, "Leonida", nullptr, l.cat);
    }
}

extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out || out->size < sizeof(KeroseneAddonInfoV1)) return KEROSENE_BAD_ARG;
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 0; // Compativel com ABI 1.0+ (usa KEROSENE_API_HAS para 1.1/1.2/1.3)
    out->flags = 0;
    std::snprintf(out->id, sizeof(out->id), "com.aetherfork.plus");
    std::snprintf(out->name, sizeof(out->name), "AetherPlus Extras & HUD");
    std::snprintf(out->version, sizeof(out->version), "1.0.0");
    return KEROSENE_OK;
}

extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (!api) return KEROSENE_BAD_ARG;
    g_api = api;

    g_menu_root = api->menu_create(api->context, "AetherPlus (Extras & HUD)");
    g_menu_hud = api->menu_create(api->context, "Velocimetro & Telemetria HUD");
    g_menu_fleet = api->menu_create(api->context, "Frota, Escolta & Sandbox");
    g_menu_pos = api->menu_create(api->context, "Posicao & Atalhos");

    // Raiz do AetherPlus
    api->add_link(api->context, g_menu_root, "Velocimetro & Telemetria HUD", "HUD Aether Cyan na tela (km/h, arco, coordenadas).", g_menu_hud);
    api->add_link(api->context, g_menu_root, "Frota, Escolta & Sandbox", "Spawnar comboio, helicoptero, escolta e rampa de salto.", g_menu_fleet);
    api->add_link(api->context, g_menu_root, "Posicao & Atalhos Rapidos", "Ver coordenadas em tempo real e configurar atalhos.", g_menu_pos);
    if (KEROSENE_API_HAS(api, add_header)) {
        api->add_header(api->context, g_menu_root, "Acoes Instantaneas");
    }
    if (KEROSENE_API_HAS(api, spawn_vehicle)) {
        api->add_action(api->context, g_menu_root, "Spawnar Esportivo Rapido", "Cria um esportivo na sua frente imediatamente.", act_quick_car, nullptr);
        api->add_action(api->context, g_menu_root, "Limpar Entidades do AetherPlus", "Remove veiculos, aliados e rampas criados pelo addon.", act_clear, nullptr);
    }

    // Submenu HUD
    KeroItem it_hud = api->add_toggle(api->context, g_menu_hud, "Ativar Velocimetro Aether HUD", "Mostra o painel digital/arco no canto da tela.", g_hud_enabled, tog_hud, nullptr);
    const char* units[2] = {"km/h", "mph"};
    KeroItem it_unit = api->add_list(api->context, g_menu_hud, "Unidade de Velocidade", "Alterna entre quilometros e milhas por hora.", units, 2, g_hud_unit_mph, list_unit, nullptr);
    KeroItem it_coords = api->add_toggle(api->context, g_menu_hud, "Mostrar Coordenadas (X/Y/Z)", "Exibe posicao atual dentro do painel HUD.", g_hud_show_coords, tog_coords, nullptr);
    KeroItem it_bar = api->add_toggle(api->context, g_menu_hud, "Mostrar Arco de Velocidade", "Exibe o medidor circular estilo Aether Cyan.", g_hud_show_bar, tog_bar, nullptr);
    if (KEROSENE_API_HAS(api, item_set_saved)) {
        api->item_set_saved(api->context, it_hud, 1);
        api->item_set_saved(api->context, it_unit, 1);
        api->item_set_saved(api->context, it_coords, 1);
        api->item_set_saved(api->context, it_bar, 1);
    }

    // Submenu Frota & Sandbox
    if (KEROSENE_API_HAS(api, spawn_vehicle)) {
        api->add_action(api->context, g_menu_fleet, "Spawnar Comboio Esportivo (3x)", "Cria 3 carros esportivos alinhados a sua frente.", act_convoy, nullptr);
        api->add_action(api->context, g_menu_fleet, "Spawnar Helicoptero de Apoio", "Cria um helicoptero a sua frente.", act_heli, nullptr);
        api->add_action(api->context, g_menu_fleet, "Spawnar Escolta Armada (4 Peds)", "Cria 4 segurancas ao redor do jogador.", act_escort, nullptr);
        api->add_action(api->context, g_menu_fleet, "Spawnar Rampa de Salto", "Posiciona uma rampa de acrobacias na sua frente.", act_ramp, nullptr);
        api->add_action(api->context, g_menu_fleet, "Limpar Frota & Objetos", "Remove tudo que foi criado pelo AetherPlus.", act_clear, nullptr);
        api->add_info(api->context, g_menu_fleet, "Entidades Ativas", "Quantidade criada nesta sessao.", info_spawn_count, nullptr);
    }

    // Submenu Posicao & Atalhos
    api->add_info(api->context, g_menu_pos, "Coordenadas Atuais", "Posicao X, Y, Z e rumo cardinal.", info_cur_pos, nullptr);
    api->add_info(api->context, g_menu_pos, "Velocidade Estimada", "Velocidade calculada em tempo real.", info_cur_speed, nullptr);

    if (KEROSENE_API_HAS(api, register_hotkey) && KEROSENE_API_HAS(api, add_hotkey_row)) {
        KeroHotkeyDescV1 hk1 = {};
        hk1.size = sizeof(KeroHotkeyDescV1);
        hk1.id = "aetherplus.quick_car";
        hk1.name = "Spawnar Esportivo Rapido";
        hk1.description = "Atalho para criar um carro esportivo a sua frente.";
        hk1.flags = KEROSENE_HOTKEY_OFF_BY_DEFAULT;
        hk1.callback = on_hotkey_car;
        g_hk_spawn_car = api->register_hotkey(api->context, &hk1);
        if (g_hk_spawn_car) api->add_hotkey_row(api->context, g_menu_pos, g_hk_spawn_car);

        KeroHotkeyDescV1 hk2 = {};
        hk2.size = sizeof(KeroHotkeyDescV1);
        hk2.id = "aetherplus.quick_ramp";
        hk2.name = "Spawnar Rampa de Salto";
        hk2.description = "Atalho para posicionar uma rampa a sua frente.";
        hk2.flags = KEROSENE_HOTKEY_OFF_BY_DEFAULT;
        hk2.callback = on_hotkey_ramp;
        g_hk_spawn_ramp = api->register_hotkey(api->context, &hk2);
        if (g_hk_spawn_ramp) api->add_hotkey_row(api->context, g_menu_pos, g_hk_spawn_ramp);
    }

    // Widget HUD (ABI 1.3)
    if (KEROSENE_API_HAS(api, hud_create)) {
        KeroHudDescV1 hd = {};
        hd.size = sizeof(KeroHudDescV1);
        hd.id = "aetherplus.speedo";
        hd.name = "Velocimetro AetherPlus";
        hd.description = "Velocimetro digital e coordenadas com visual Aether Cyan.";
        hd.width = 270.0f;
        hd.height = 112.0f;
        hd.anchor = KEROSENE_ANCHOR_BOTTOM_RIGHT;
        hd.x = -36.0f;
        hd.y = -36.0f;
        hd.scale = 1.0f;
        hd.redraw_hz = 15.0f;
        hd.flags = KEROSENE_HUD_HIDE_IN_MENU;
        hd.draw = on_hud_draw;
        g_hud_speedo = api->hud_create(api->context, &hd);
    }

    // Eventos (ABI 1.1 / 1.3)
    if (KEROSENE_API_HAS(api, subscribe)) {
        api->subscribe(api->context, KEROSENE_EVENT_EFFECTS_OFF, on_event, nullptr);
        api->subscribe(api->context, KEROSENE_EVENT_VEHICLE_ENTERED, on_event, nullptr);
        api->subscribe(api->context, KEROSENE_EVENT_VEHICLE_EXITED, on_event, nullptr);
    }

    register_extra_locations();
    api->register_tick(api->context, on_tick, nullptr);
    api->log(api->context, KEROSENE_LOG_INFO, "AetherPlus Extras & HUD v1.0.0 inicializado no Menu F4.");
    return KEROSENE_OK;
}

extern "C" KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    g_api = nullptr;
}
