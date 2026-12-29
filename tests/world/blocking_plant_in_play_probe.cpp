// The game itself, without a window, in Area 2, at the plant under the ceiling by the Teleport Station, before a missile tank in the rock. The ball doesn't get past it; beams,
// missiles, bombs and the Screw Attack do nothing to it. Shots of the Beam Burst have it twitch, and hot through it is hurt and dies: then the ball is where it stood, a bomb
// opens the rock, and the tank is hers. It is still dead when she comes back to the level. She fires the Beam Burst with the Wave Beam from the ground by the Station; the test gives
// her both, and all the Aeion, and puts her there. The hits of other weapons are made up. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/world/ability_component.h"
#include "game/world/blocking_plant_ai.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/gun_component.h"
#include "game/world/player_change.h"
#include "game/world/special_energy_component.h"
#include "game/sound/game_sounds.h"

namespace {

constexpr const char *kLevel = "s020_area2", *kTank = "HiddenPowerup001", *kMost = "ITEM_WEAPON_MISSILE_MAX";
constexpr Vector3 kBelow{-14200, -7600, 0}, kBefore{-14240, -7350, 0};
constexpr Vector3 kByStation{-13950, -7600, 0};      // on the ground there
constexpr Vector2 kToPlant{-0.61f, 0.79f};           // of the stick, from there
constexpr float kEdge = -14300, kIn = -14340;        // of the rock that it stands on, and where the ball is when the plant is not in its way

CEntity* plant() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (dynamic_cast<CBlockingPlantAIComponent*>(one->way(Way::kAI)) && !one->is_going) return one;
    return nullptr;
}
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
HitResult hit(CEntity& it, uint32_t kinds, float damage, float heat = 0, float share = 0) {
    Hit one{};
    one.m_by = &who(), one.m_kinds = kinds, one.m_damage = damage, one.m6C = heat, one.m70 = share;
    return life_of(it)->hit(one);
}
bool enter_level(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since > 60 && std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading;
}
bool becomes_ball(uint32_t since) {
    if (!since) put(kBelow, -1);
    if ((since >= 20 && since < 24) || (since >= 40 && since < 44)) push(0, -1);
    return since > 100;
}
// How far the ball gets to the left from before the plant, while it isn't below the rock's edge.
float gets_to(uint32_t since) {
    static float least = 0;
    if (!since) least = 0;
    if (since % 40 == 0) who().put_at(kBefore);      // twice, as she may be falling fast at first
    push(-1, 0);
    if (at().y > -7420) least = std::min(least, at().x);
    return least;
}
void drop_bomb(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[3][0]), on);
    SDL_UpdateJoysticks();
}
void hold(const char* control, bool on) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string_view(each.name) == control; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), on);
    SDL_UpdateJoysticks();
}
void fire(bool held) {
    static bool is_held = false;
    if (std::exchange(is_held, held) == held) return;
    SDL_Event key{};
    key.type = held ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    key.key.scancode = SDL_SCANCODE_J, key.key.down = held;
    SDL_PushEvent(&key);
}
float whole = 0;

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!enter_level(since)) return false;
        for (const char* const item : {"ITEM_VARIA_SUIT", "ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB"}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
        return true;
    }},
    {"down below", 200, [](uint32_t since) { return becomes_ball(since) && (check(is_ball(), "she is the ball"), true); }},
    {"it stands in her way", 200, [](uint32_t since) {
        const float to = gets_to(since);
        if (since == 5) save("plant_blocks");
        if (since < 79) return false;
        std::printf("  the ball gets to %.0f\n", double(to));
        CEntity* const it = plant();
        if (!it) return check(false, "it is there"), true;
        check(to > kEdge, "the ball doesn't get past it");
        whole = life_of(*it)->life();
        bool none = true;
        for (const uint32_t kinds : {uint32_t(kPowerBeam), uint32_t(kMissile), uint32_t(kBomb), uint32_t(kScrewAttack)}) none &= hit(*it, kinds, 100) == HitResult::kNoHarm;
        check(none && life_of(*it)->life() == whole && shield_of(*it)->m_heat == 0 && actions_of(*it) == "relax", "beams, missiles, bombs and the Screw Attack do nothing to it");
        return true;
    }},
    {"the Beam Burst", 400, [](uint32_t since) {
        static uint32_t warm = 0, hurt = 0, dead = 0;
        static bool heard = false;
        if (since == 0) ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(), false);
        if (since < 10) return false;
        auto& abilities = *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY")));
        CSpecialEnergyComponent& aeion = *aeion_of(who());
        aeion.set_amount(aeion.m_most);
        if (since == 10) {
            abilities.unlock_ability("EnergyWave", true);
            static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_WAVE_BEAM"), 1);
            script::call("Game.OnPrimaryGunsPropertiesChanged");
            dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun))->use_strongest();
            put(kByStation, -1);
        }
        if (since == 30) abilities.ability(StringId("EnergyWave"))->turn_on();
        CEntity* const it = plant();
        if (!it) return check(false, "it is there"), true;
        const bool over = since >= 250;
        hold("l", since > 35 && !over), fire(since > 60 && !over);
        if (since > 40 && !over) push(kToPlant.x, kToPlant.y);
        if (!warm && shield_of(*it)->m_heat > 0 && actions_of(*it) == "impact") warm = since, check(life_of(*it)->life() == whole, "the first of its shots is kept off, but has it twitch");
        if (!hurt && life_of(*it)->life() < whole) hurt = since, save("plant_hot");
        if (!dead && life_of(*it)->is_dead() && actions_of(*it) == "death") dead = since, save("plant_dies");
        for (const char* const each : {"props/blockingplant/bplant_boom_01.wav", "props/blockingplant/bplant_boom_02.wav"}) heard |= sounds_heard_of(StringId(each)) > 0;
        if (since < 260) return false;
        std::printf("  it is warm at %u, hurt at %u and dead at %u\n", warm, hurt, dead);
        check(warm && hurt > warm + 10, "hot through, it is hurt");
        check(dead, "and dies");
        check(heard, "with its sound");
        return true;
    }},
    {"below its place", 200, [](uint32_t since) { return becomes_ball(since); }},
    {"its place is free", 200, [](uint32_t since) {
        const float to = gets_to(since);
        if (since < 79) return false;
        std::printf("  the ball gets to %.0f\n", double(to));
        CEntity* const it = plant();
        check(to < kIn, "the ball is where it stood");
        check(it && actions_of(*it) == "relaxdeath", "with what is left of it");
        save("plant_dead");
        return true;
    }},
    {"the tank", 300, [](uint32_t since) {
        static float before = 0;
        if (!since) before = has(kMost);
        drop_bomb(since >= 5 && since < 9);
        if (since > 60) push(-1, 0);
        if (since == 50) save("plant_tank");
        press_a(since > 100 && since % 8 < 4 && one_called(kTank));   // the message about it
        if (has(kMost) == before && since < 280) return false;
        std::printf("  at %u missiles %.0f, before %.0f\n", since, double(has(kMost)), double(before));
        check(has(kMost) > before, "a bomb opens the rock behind it, and the missile tank is hers");
        return true;
    }},
    {"back in the level", 900, [](uint32_t since) { return enter_level(since); }},
    {"down below again", 200, [](uint32_t since) { return becomes_ball(since); }},
    {"it is still dead", 200, [](uint32_t since) {
        const float to = gets_to(since);
        if (since < 79) return false;
        const CEntity* const it = plant();
        std::printf("  the ball gets to %.0f; %s\n", double(to), it ? actions_of(*it).c_str() : "no plant");
        check(it && actions_of(*it) == "relaxdeath", "it is dead when she comes back");
        check(to < kIn, "and not in her way");
        save("plant_again");
        return true;
    }},
};

void each_step() {
    if (std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading) life().set_life(life().m_most, false);
}
const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("blocking-plant-in-play", 4400, 13); }
