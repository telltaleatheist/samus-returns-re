// The game itself, without a window, in Area 3, at the blob thrower on the ground under its level's middle. It grows as Samus comes near and does nothing more until her beam strikes it, which it keeps off; then it lets a swarm of bees out,
// which grows as it comes, spreads out and flies along the path on her side. As she goes to the other side they come after her by the path between. The Beam Burst with the Wave Beam heats through its shield, and it
// dies; its bees fly on along the path for a dead one's. Another by the hall of the Beam Burst, which the script made peaceful, sends none, struck or not. The test puts her there, gives her the ability and the beam, and keeps her
// energy and Aeion. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/bee_swarm.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/blob_thrower_ai.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/gun_component.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"

namespace {

using Bees = CBeeSwarmControllerComponent;
constexpr const char *kLevel = "s030_area3", *kPoint = "Blobthrower_003", *kPeaceful = "Blobthrower_002";

void fire(bool held) {
    static bool is_held = false;
    if (std::exchange(is_held, held) == held) return;
    SDL_Event key{};
    key.type = held ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    key.key.scancode = SDL_SCANCODE_J, key.key.down = held;
    SDL_PushEvent(&key);
}
CEntity* thrower(const char* of = kPoint) {
    const CEntity* const its = one_called(of);
    auto* const part = its ? dynamic_cast<CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    return part ? part->m_last.get() : nullptr;
}
CBlobThrowerAIComponent& ai_of_it(const CEntity& it) { return *dynamic_cast<CBlobThrowerAIComponent*>(it.way(Way::kAI)); }
Bees* bees_of(const CEntity* it) {
    const CEntity* const swarm = it ? ai_of_it(*it).m_swarm.get() : nullptr;
    return swarm ? dynamic_cast<Bees*>(swarm_controller_of(*swarm)) : nullptr;
}
std::string path_of(const Bees& bees) {
    const std::string name = bees.m_logic_path ? bees.m_logic_path->name.c_str() : "";
    return name.substr(name.rfind('_') + 1);
}
const BillboardGroup& first(const Bees& bees) { return bees.m_billboards->m_groups[0]; }
// On the ground that far from it, looking at it; again whenever she is pushed off.
void stands(const char* of, float off, bool now) {
    const Vector3 there = one_called(of)->place.place();
    if (now || std::fabs(at().x - there.x - off) > 90) put({there.x + off, there.y + 300, 0}, off > 0 ? -1.0f : 1.0f);
}
void is_well() {
    life().set_life(life().most(), false);
    aeion_of(who())->set_amount(aeion_of(who())->m_most);
}
EntityHandle swarm;                                  // that it let out

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        return since > 60 && !g_game->m_scenario_is_loading && std::string(kLevel) == g_game->m_scenario.c_str() && one_called(kPoint) && one_called(kPeaceful);
    }},
    {"it grows", 300, [](uint32_t since) {
        static bool grew = false;
        is_well(), stands(kPoint, 550, since == 0);
        const CEntity* const it = thrower();
        grew |= it && actions_of(*it) == "grow";
        if (since < 250) return false;
        check(it && grew && actions_of(*it) == "relaxtop" && !bees_of(it), "it grows as she comes, and sends no bees while nothing strikes it");
        return true;
    }},
    {"her beam", 600, [](uint32_t since) {
        static bool small = false, spread = false, at_plant = false;
        static uint32_t out = 0;
        is_well(), stands(kPoint, 550, false);
        fire(since % 40 >= 5 && since % 40 < 9 && !swarm.get());   // again, as one may meet somebody else
        const CEntity& it = *thrower();
        const Bees* const bees = bees_of(&it);
        if (!bees) return false;
        if (!out) out = since, swarm = ai_of_it(it).m_swarm, at_plant = std::fabs(first(*bees).place().x - it.place.place().x) < 300;
        if (since == out + 12 || since == out + 25 || since == out + 45 || since == out + 90) save("out_" + std::to_string(since - out));
        small |= first(*bees).m_scale < 0.6f;
        spread |= bees->m_flight == Bees::Flight::kSpreads;
        if (since < out + 120) return false;
        check(life_of(it)->life() == life_of(it)->most(), "her beam does it no harm");
        check(small && at_plant && spread && bees->m_flight == Bees::Flight::kUsual && path_of(*bees) == "RightPath", "but then its bees come out, grow, spread and fly on her side");
        return true;
    }},
    {"the other side", 900, [](uint32_t since) {
        static uint32_t over = 0;
        is_well(), stands(kPoint, -400, since == 0);
        const Bees* const bees = bees_of(thrower());
        if (!bees) return check(false, "it has its bees"), true;
        if (since % 40 == 20) save("over_" + std::to_string(since));
        over += bees->m_flight == Bees::Flight::kChangesPath;
        if (path_of(*bees) != "LeftPath" || since < 200) return false;
        std::printf("  they are on the way for %u steps\n", over);
        check(over > 30 && bees->m_flight == Bees::Flight::kUsual, "they come after her to the other side");
        return true;
    }},
    {"the Beam Burst", 1500, [](uint32_t since) {
        static uint32_t warm = 0, hurt = 0;
        is_well(), stands(kPoint, -400, false);
        auto& abilities = *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY")));
        if (since == 0) {
            abilities.unlock_ability("EnergyWave", true);
            static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_WAVE_BEAM"), 1);
            script::call("Game.OnPrimaryGunsPropertiesChanged");
            dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun))->use_strongest();
        }
        if (since == 20) abilities.ability(StringId("EnergyWave"))->turn_on();
        const CEntity* const it = thrower();
        if (!it) return check(false, "it is there"), true;
        fire(since > 40);
        const CLifeComponent& its = *life_of(*it);
        if (!warm && actions_of(*it) == "impact") warm = since, check(its.life() == its.most() && shield_of(*it)->m_heat > 0, "the first shots of the Beam Burst are kept off, but it twitches");
        if (!hurt && its.life() < its.most()) hurt = since, save("hurt");
        static bool hums = false;
        hums |= sounds_heard_of(StringId("generic/wboost_enemyheat.wav")) > 0;
        if (!its.is_dead()) return false;
        fire(false);
        std::printf("  twitches at %u, is hurt at %u and dead at %u\n", warm, hurt, since);
        check(warm && hurt > warm, "hot through it is hurt, and dies");
        check(!hums, "its shield doesn't hum, as its file doesn't load that sound");
        return true;
    }},
    {"it is dead", 200, [](uint32_t since) {
        is_well();
        if (since == 10 || since == 40) save("dead_" + std::to_string(since));
        if (since == 5) {
            const auto* const bees = swarm.get() ? dynamic_cast<Bees*>(swarm_controller_of(*swarm.get())) : nullptr;
            check(bees && path_of(*bees) == "DeadPath" && !bees_of(thrower()), "its bees fly along the path for a dead one's");
        }
        if (since < 190) return false;
        check(!thrower() || is_dead(thrower()), "it is gone");
        return true;
    }},
    {"a peaceful one", 700, [](uint32_t since) {
        static bool sends = false;
        is_well(), stands(kPeaceful, 400, since == 0);
        const CEntity* const it = thrower(kPeaceful);
        if (since == 100 && it) {
            Hit one{};
            one.m_by = &who(), one.m_kinds = kPowerBeam, one.m_damage = 30;
            life_of(*it)->hit(one);
        }
        sends |= bees_of(it) != nullptr;
        if (since == 150) save("peaceful");
        if (since < 400) return false;
        check(it && actions_of(*it) == "relaxtop" && !sends, "the peaceful one sends no bees, though it is struck");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("blob-thrower", 5500, 11); }
