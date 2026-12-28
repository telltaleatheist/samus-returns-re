// The game itself, without a window, in Area 1, with the Lightning Armor on: what becomes of creatures as Samus is put where they are. One that comes near is pushed, one in its attack or after a push is
// shocked, with lightning on it, until it dies and leaves nothing; a chute leech is thrown away. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/combat/damage_source.h"
#include "game/world/ability_component.h"
#include "game/world/ai_component.h"
#include "game/world/energy_shield.h"
#include "game/world/enemy_life.h"
#include "game/world/fx_component.h"
#include "game/world/special_energy_component.h"
#include "platform/system/close_request.h"

namespace {

constexpr const char *kLevel = "s010_area1", *kArmor = "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD";

bool is_in_level() { return std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
CAbilityComponent& its_abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }

CEntity* one_called_kind(const char* kind) {         // the nearest of that kind in play
    CEntity* found = nullptr;
    const auto far = [](const CEntity& one) { return std::abs(one.place.place().x - who().place.place().x); };
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one->on && one->way(Way::kAI) && one->actor_class && one->actor_class->name == StringId(kind) && (!found || far(*one) < far(*found))) found = one;
    return found;
}
CLifeComponent& who_lives() { return *dynamic_cast<CLifeComponent*>(who().way(Way::kLife)); }
CEntity* gullugg() {
    static CEntity* const it = one_called_kind("gullugg");
    return it;
}
CEnemyLifeComponent& life_of(CEntity& it) { return *dynamic_cast<CEnemyLifeComponent*>(it.way(Way::kLife)); }
const CAIComponent& mind_of(CEntity& it) { return *dynamic_cast<const CAIComponent*>(it.way(Way::kAI)); }

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || !is_in_level()) return false;
        script::call("Game.SetItemAmount", {"Samus", kArmor, 1.0f});
        its_abilities().unlock_ability("EnergyShield", true), its_abilities().choose_any();
        lightning_armor_of_player()->turn_on();
        return true;
    }},
    {"it is pushed", 300, [](uint32_t since) {
        if (since < 30) return false;
        if (since == 30) who().put_at(gullugg()->place.place());
        const auto& its = life_of(*gullugg());
        if (actions_of(*gullugg()).find("push") == std::string::npos) return false;
        check(its.m_life == 150 && mind_of(*gullugg()).m_electrified_for <= 0, "a gullugg that touches her is pushed away, unhurt");
        return true;
    }},
    {"it is shocked", 400, [](uint32_t since) {
        static bool saved = false;
        CEntity& it = *gullugg();
        aeion_of(who())->fill();
        if (since % 40 == 39) who().put_at(it.place.place());
        if (mind_of(it).m_electrified_for <= 0 || actions_of(it) != "electrifiedloop") return false;
        auto& effects = *dynamic_cast<CFXComponent*>(it.way(Way::kFX));
        if (!std::exchange(saved, true)) return check(effects.effect(StringId("lightning")) && life_of(it).m_life < 150, "one that stays at her is shocked and hurt, with lightning on it"), false;
        if (since % 40 != 6) return false;
        save("shocked");
        return true;
    }},
    {"it dies of it", 900, [](uint32_t since) {
        CEntity& it = *gullugg();
        aeion_of(who())->fill();
        if (since % 40 == 39 && it.on) who().put_at(it.place.place());
        if (life_of(it).m_life > 0) return false;
        check(life_of(it).m_died_of == kEnergyShield, "and dies of it in the end");
        return true;
    }},
    {"a leech", 400, [](uint32_t since) {
        static CEntity* it = nullptr;
        static uint32_t thrown = 0;
        static float energy = 0;
        if (!since) who().put_at({4500, 927, 0});
        if (since < 60) return false;
        if (since == 60) it = one_called_kind("chuteleech"), energy = who_lives().m_life, who().put_at(it->place.place());
        if (!thrown && actions_of(*it) == "impact") {
            thrown = since;
            check(life_of(*it).m_died_of == kEnergyShield && who_lives().m_life == energy, "a chute leech is thrown away, and she is unhurt");
        }
        if (thrown && since == thrown + 4) save("leech");
        if (!thrown || (it->on && actions_of(*it) == "impact")) return false;
        check(true, "and it is gone");
        return true;
    }},
};

void each_step() {
    if (wrong) request_close();                      // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("armor-shocks-in-play", 9000, 6); }
