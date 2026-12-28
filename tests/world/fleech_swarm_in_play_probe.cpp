// The game itself, without a window: the fleech swarm of Area 2's tunnel. It comes out of its nest at Samus once she is near, goes over to her and sucks at her, also as the ball, until she is in water; the
// Lightning Armor keeps them off for Aeion, and with the Gravity Suit there are none. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/energy_shield.h"
#include "game/world/fleech_swarm.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"
#include "platform/system/close_request.h"

namespace {

bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void go_to(const char* level, const char* start) { g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String("")); }

bool shows(const CEntity& whose, const char* effect) {
    HeldEffect* const its = dynamic_cast<CFXComponent*>(whose.way(Way::kFX))->effect(StringId(effect));
    return its && its->m_object.m_on;
}
CEntity* swarm() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->on && !one->is_going && one->actor_class && one->actor_class->name == StringId("fleechswarm")) return one;
    return nullptr;
}
CEntity& nest() { return *game_entities().find(StringId("FleechSwarm_001"), EntityLists::kAsScripts); }

void trace(uint32_t since) {
    if (!std::getenv("MSR_TRACE") || since % 15) return;
    CEntity* const it = swarm();
    const CFleechSwarmEffectsComponent& leeches = *leeches_on(who());
    std::printf("  %u: she %.0f %.0f \"%s\" energy %.1f waters %d leeches %d", since, double(at().x), double(at().y), actions_of(who()).c_str(), double(life().m_life), g_game->m_waters, int(leeches.m_state));
    if (it) std::printf(" swarm %.0f %.0f mist %d", double(it->place.place().x), double(it->place.place().y), shows(*it, "swarm"));
    std::puts("");
}

// The nest's own stone, full or empty.
bool nest_shows(const char* mesh) {
    DrawnModel* const model = nest().way(Way::kModelUpdater)->drawn_model();
    const ObjectMeshId* const its = model ? model->model()->find_id(name_hash(mesh)) : nullptr;
    return its && its->m_shown;
}
void to_nest() { put(nest().place.place()); }                        // on the stone above the shaft
CFleechSwarmEffectsComponent::State leeches() { return leeches_on(who())->m_state; }

constexpr Vector3 kWater{11746, -2493, 0};           // a pool of the great cave

const std::vector<Part> kParts = {
    {"Area 2", 900, [](uint32_t since) {
        if (!since) go_to("s028_area2c", "StartPoint0");
        if (since < 60 || !is_in("s028_area2c")) return false;
        if (since < 90) push(1, 0);                  // or she stands as the game begins, and heeds nothing
        if (since < 130) return false;
        put({nest().place.place().x, nest().place.place().y - 150, 0});   // below its area
        return true;
    }},
    {"it waits", 200, [](uint32_t since) {
        trace(since);
        if (since < 90) return false;
        const CEntity* const it = swarm();
        check(it && shows(*it, "swarm") && it->place.place().x == nest().place.place().x && it->place.place().y == nest().place.place().y, "the swarm stays at its nest while she is out of its area");
        check(nest_shows("spawnpointflechswarm") && !nest_shows("spawnpointflechswarmb"), "which is a full one");
        return true;
    }},
    {"it comes", 300, [](uint32_t since) {
        static float before = 0, first = 0;
        static uint32_t came = 0;
        trace(since);
        if (!since) life().m_life = 99, to_nest(), before = 99;
        if (since == 12) save("comes");
        if (!came && leeches() == CFleechSwarmEffectsComponent::State::kSucks) came = since;
        if (first == 0 && life().m_life < before) first = before - life().m_life;
        if (came && since == came + 20) save("sucks");
        if (!came || since < came + 40) return false;
        check(first == CTunableCharClassAttackComponent::s_tunable.fleech_swarm_default, "once she is in it, it comes over to her and hurts her");
        check(!swarm() && shows(who(), "swarm"), "the swarm itself is gone, and is about her");
        return true;
    }},
    {"the ball", 300, [](uint32_t since) {
        static float before = 0;
        if (!since) script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
        if (since <= 60) life().m_life = 99, before = 99;
        if ((since >= 10 && since < 14) || (since >= 30 && since < 34)) push(0, -1);
        if (since < 90) return false;
        trace(0);
        save("ball");
        check(&who() == game_entities().m_second_player.get() && shows(who(), "swarm") && leeches() == CFleechSwarmEffectsComponent::State::kSucks && life().m_life < before, "as the ball she has them, too");
        return true;
    }},
    {"the Lightning Armor", 300, [](uint32_t since) {
        static float before = 0;
        CAbilityComponent& abilities = *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY")));
        if (!since) {
            script::call("Game.SetItemAmount", {"Samus", "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", 1.0f});
            abilities.unlock_ability("EnergyShield", true), abilities.choose_any(), lightning_armor_of_player()->turn_on();
        }
        if (since <= 5) life().m_life = 99, before = 99, aeion_of(who())->fill();
        if (since < 50) return false;
        save("armor");
        std::printf("  after 45 steps with the armor: %.0f energy, %.0f Aeion\n", double(life().m_life), double(aeion_of(who())->amount()));
        check(life().m_life == before && aeion_of(who())->amount() < 1000, "with the Lightning Armor they take Aeion and no energy");
        check(lightning_armor_of_player()->m_crackle != 0, "which crackles");
        lightning_armor_of_player()->turn_off(true);
        return true;
    }},
    {"water", 400, [](uint32_t since) {
        static uint32_t in = 0;
        static float then = 0;
        if (!since) put(kWater);
        if (!in) life().m_life = 99;
        if (!in && g_game->m_waters > 0) in = since;
        if (in && since == in + 3) save("water"), then = life().m_life, check(leeches() == CFleechSwarmEffectsComponent::State::kDies && !shows(who(), "swarmdeath"), "in water they die");
        if (!in || leeches() != CFleechSwarmEffectsComponent::State::kNone || since < in + 60) return false;
        check(life().m_life == then && !leeches_on(who())->is_enabled, "and then hurt her no more");
        static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_GRAVITY_SUIT"), 1);
        if (CEntity* const it = swarm()) game_entities().delete_later(*it);   // the next, if it is there already
        to_nest();
        return true;
    }},
    {"the Gravity Suit", 400, [](uint32_t since) {
        trace(since);
        if (since == 100) save("suit");
        if (since < 200) return false;
        check(!swarm() && !dynamic_cast<CSpawnPointComponent*>(nest().part(StringId("SPAWNPOINT")))->is_enabled, "for one with the Gravity Suit there is no swarm");
        check(!nest_shows("spawnpointflechswarm") && nest_shows("spawnpointflechswarmb"), "and the nest is an empty one");
        return true;
    }},
};

void each_step() {
    if (wrong && !std::getenv("MSR_TRACE")) request_close();   // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("fleech-swarm-in-play", 2600, 12); }
