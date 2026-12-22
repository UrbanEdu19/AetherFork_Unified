// Part of hotcofvie_core.cpp: the afterglow. A satisfied finish (hot coffee's state 1) gives both of them what eating
// and drinking give in the game: health and stamina filled at once, then for a while (10 minutes, 15 after a run with
// no misses) stamina drains at half its rate and health recharges twice as fast; the old rates come back after.
//
// Natives (names from the guides, each checked to sit between alphabetical neighbours in the build's handler order,
// which follows the real names): GET_ENTITY_MAX_HEALTH / SET_ENTITY_HEALTH (verified-medium), _GET_PED_MAX_STAMINA /
// _CHANGE_PED_STAMINA (checked live 2026-12-08 by hot coffee), _GET_/_SET_STAMINA_DEPLETION_MULTIPLIER,
// _SET_HEALTH_RECHARGE_MULTIPLIER. Focus, the game's special ability: VI_CHARGE_SPECIAL_ABILITY(ped, 0, amount, true,
// false) charges ability 0 up to its full 20 (VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT). Checked in game 2026-12-10 (hcbonus
// state / hurt / focus): health 57 -> 190 (190 is full: the game's own crash report gives 190.00/190.00), stamina
// 33 -> 61.2 full, depletion x1.00 -> x0.50 read back, focus 19 -> 20.

bool g_hcBonus = false;
HC_OPTION("bonus", g_hcBonus)   // saved in hotcoffee_options.ini (core_frame.inl)

namespace bonus {

struct Boost {
    std::uint64_t lo, hi;    // the ped
    float oldDepletion;      // its stamina depletion multiplier before (0: not changed)
    int healthRate;          // 1: health recharge multiplier changed (back to 1)
};

std::vector<Boost> g_boosts;
DWORD g_until = 0;           // GetTickCount when the boosts end (0: none)

float F(std::uint64_t v) { return hcv_u2f(v); }

void Fill(const PedKey& p) {
    std::uint64_t r[4] = {}, m[4] = {};
    if (Call("GET_ENTITY_MAX_HEALTH", {p.first, p.second, 0}, m) && Call("GET_ENTITY_HEALTH", {p.first, p.second}, r)) {
        int most = static_cast<std::int32_t>(m[0] & 0xFFFFFFFF), now = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
        if (most > 0 && most < 100000 && now > 0 && now < most)
            Call("SET_ENTITY_HEALTH", {p.first, p.second, static_cast<std::uint32_t>(most), 0, 0, 0, 0}, r);
    }
    if (Call("_GET_PED_MAX_STAMINA", {p.first, p.second}, m)) {
        float most = F(m[0]);
        if (std::isfinite(most) && most > 0.0f && most < 10000.0f) Call("_CHANGE_PED_STAMINA", {p.first, p.second, hcv_f2u(most)}, r);
    }
}

void Restore(const char* why) {
    std::uint64_t r[4] = {};
    for (const Boost& b : g_boosts) {
        PedKey p{b.lo, b.hi};
        if (!PedAlive(p)) continue;
        if (b.oldDepletion > 0.0f) Call("_SET_STAMINA_DEPLETION_MULTIPLIER", {b.lo, b.hi, hcv_f2u(b.oldDepletion)}, r);
        if (b.healthRate) Call("_SET_HEALTH_RECHARGE_MULTIPLIER", {b.lo, b.hi, hcv_f2u(1.0f)}, r);
    }
    if (!g_boosts.empty()) Log("bonus: rates back (%s)", why);
    g_boosts.clear();
    g_until = 0;
}

}  // namespace bonus

// A satisfied finish: both filled, the rates boosted for `minutes`.
void HcBonusGive(const std::vector<PedKey>& peds, int minutes) {
    using namespace bonus;
    Restore("a new bonus");
    std::uint64_t r[4] = {};
    for (const PedKey& p : peds) {
        if (!PedAlive(p)) continue;
        Fill(p);
        Boost b{p.first, p.second, 0.0f, 0};
        if (Call("_GET_STAMINA_DEPLETION_MULTIPLIER", {p.first, p.second}, r)) {
            float old = F(r[0]);
            if (std::isfinite(old) && old > 0.01f && old < 20.0f) {
                Call("_SET_STAMINA_DEPLETION_MULTIPLIER", {p.first, p.second, hcv_f2u(old * 0.5f)}, r);
                b.oldDepletion = old;
            }
        }
        Call("_SET_HEALTH_RECHARGE_MULTIPLIER", {p.first, p.second, hcv_f2u(2.0f)}, r);
        b.healthRate = 1;
        if (p == PlayerPed()) Call("VI_CHARGE_SPECIAL_ABILITY", {p.first, p.second, 0, hcv_f2u(20.0f), 1, 0}, r);  // focus full
        g_boosts.push_back(b);
    }
    g_until = GetTickCount() + static_cast<DWORD>(minutes) * 60000u;
    Log("bonus: %zu filled; stamina drains at half rate, health recharges twice as fast for %d min", g_boosts.size(), minutes);
    Status("Satisfied: health, stamina and focus full; for %d minutes stamina lasts longer and health comes back faster", minutes);
}

void BonusTick() {
    if (bonus::g_until && static_cast<std::int32_t>(GetTickCount() - bonus::g_until) >= 0) bonus::Restore("time is up");
}

// Kept across core reloads (the rates stay in the game; the next core puts them back when the time is up).
void BonusSave() {
    std::vector<std::uint64_t> v{bonus::g_until};
    for (const auto& b : bonus::g_boosts) {
        v.push_back(b.lo), v.push_back(b.hi);
        v.push_back((static_cast<std::uint64_t>(hcv_f2u(b.oldDepletion)) << 32) | static_cast<std::uint32_t>(b.healthRate));
    }
    g_host->state_set("bonus", v.data(), static_cast<int>(v.size() * sizeof(std::uint64_t)));
}

void BonusLoad() {
    std::uint64_t v[1 + 3 * 8] = {};
    int n = g_host->state_get("bonus", v, sizeof(v)) / static_cast<int>(sizeof(std::uint64_t));
    if (n < 1 || !v[0]) return;
    bonus::g_until = static_cast<DWORD>(v[0]);
    for (int i = 1; i + 2 < n; i += 3)
        bonus::g_boosts.push_back({v[i], v[i + 1], hcv_u2f(v[i + 2] >> 32), static_cast<int>(v[i + 2] & 0xFFFFFFFF)});
}

// hcbonus [minutes] | hcbonus focus <amount> [ability] | hcbonus off: tests without a scene
void BonusCommand(const std::string& arg) {
    std::istringstream is(arg);
    std::string a;
    is >> a;
    PedKey me = PlayerPed();
    std::uint64_t r[4] = {};
    if (a == "state") {  // health, stamina, the rates and focus of the player and the partner, read-only
        bool story = false;
        for (const PedKey& p : {me, Partner(story)}) {
            if (!p.first) continue;
            std::uint64_t h[4] = {}, hm[4] = {}, st[4] = {}, sm[4] = {}, dep[4] = {}, rec[4] = {}, fo[4] = {};
            Call("GET_ENTITY_HEALTH", {p.first, p.second}, h);
            Call("GET_ENTITY_MAX_HEALTH", {p.first, p.second, 0}, hm);
            Call("_GET_PED_STAMINA", {p.first, p.second}, st);
            Call("_GET_PED_MAX_STAMINA", {p.first, p.second}, sm);
            Call("_GET_STAMINA_DEPLETION_MULTIPLIER", {p.first, p.second}, dep);
            Call("_GET_STAMINA_RECHARGE_MULTIPLIER", {p.first, p.second}, rec);
            Call("VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT", {p.first, p.second, 0}, fo);
            Log("hcbonus state %s: health %d / %d, stamina %.1f / %.1f, depletion x%.2f, recharge x%.2f, focus %.3f",
                p == me ? "player" : "partner", static_cast<std::int32_t>(h[0] & 0xFFFFFFFF), static_cast<std::int32_t>(hm[0] & 0xFFFFFFFF),
                hcv_u2f(st[0]), hcv_u2f(sm[0]), hcv_u2f(dep[0]), hcv_u2f(rec[0]), hcv_u2f(fo[0]));
        }
        Log("hcbonus state: boosts %zu, %d s left", bonus::g_boosts.size(),
            bonus::g_until ? static_cast<int>((static_cast<std::int32_t>(bonus::g_until - GetTickCount())) / 1000) : 0);
    } else if (a == "hurt") {  // tests: take some health and stamina off the player (to see the bonus fill them)
        std::uint64_t h[4] = {}, st[4] = {};
        Call("GET_ENTITY_HEALTH", {me.first, me.second}, h);
        int now = static_cast<std::int32_t>(h[0] & 0xFFFFFFFF);
        if (now > 60) Call("SET_ENTITY_HEALTH", {me.first, me.second, static_cast<std::uint32_t>(now - 40), 0, 0, 0, 0}, r);
        Call("_GET_PED_STAMINA", {me.first, me.second}, st);
        Call("_CHANGE_PED_STAMINA", {me.first, me.second, hcv_f2u(-0.5f * hcv_u2f(st[0]))}, r);
        Log("hcbonus hurt: health %d -> %d, stamina halved", now, now - 40);
    } else if (a == "off") {
        bonus::Restore("hcbonus off");
    } else if (a == "focus") {
        float amount = 0.0f;
        int ability = 0;
        is >> amount >> ability;
        Call("VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT", {me.first, me.second, static_cast<std::uint32_t>(ability)}, r);
        float before = hcv_u2f(r[0]);
        Call("VI_CHARGE_SPECIAL_ABILITY", {me.first, me.second, static_cast<std::uint32_t>(ability), hcv_f2u(amount), 1, 0}, r);
        r[0] = 0;
        Call("VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT", {me.first, me.second, static_cast<std::uint32_t>(ability)}, r);
        Log("hcbonus focus: ability %d amount %.3f -> %.3f (charged %.3f)", ability, before, hcv_u2f(r[0]), amount);
    } else {
        int minutes = a.empty() ? 10 : std::max(1, std::atoi(a.c_str()));
        std::vector<PedKey> peds{me};
        bool story = false;
        PedKey partner = Partner(story);
        if (partner.first) peds.push_back(partner);
        HcBonusGive(peds, minutes);
    }
}
