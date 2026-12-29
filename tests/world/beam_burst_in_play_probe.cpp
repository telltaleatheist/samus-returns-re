// The game itself, without a window, in Area 3: Samus chooses the Beam Burst by a gamepad and has it on and off by its button. With the Power Beam it changes nothing. With the Wave Beam shot follows
// shot while the button to fire is held, each for some Aeion, until there is none. It kills an adamant gravitt, whose shield no other beam gets through, and a ramulken. The
// test gives her the ability and the beam, puts her where they are, and keeps her energy and, but for one look at it, her Aeion. With MSR_PICTURES, a folder, pictures are saved there.
#include "used_in_play.h"

#include "game/combat/shots.h"
#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/energy_wave.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/gun_component.h"
#include "game/world/gravitt_ai.h"
#include "game/world/ramulken_ai.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"

namespace {

constexpr const char *kLevel = "s033_area3b", *kGravitt = "SP_GravittAdamant_001";
constexpr Vector2 kRamulken{-6074, 3200};            // where its point is
constexpr Vector3 kBelow{-5900, 2950, 0};            // on the ground of its niche

void press(const std::string& control, bool down) {
    if (control.starts_with("key ")) {
        SDL_Event key{};
        key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        key.key.scancode = SDL_GetScancodeFromName(control.c_str() + 4), key.key.down = down;
        SDL_PushEvent(&key);
        return;
    }
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
void tap(const std::string& control, uint32_t since, uint32_t from) {
    if (since == from || since == from + 4) press(control, since == from);
}
void fire(bool held) {
    static bool is_held = false;
    if (std::exchange(is_held, held) != held) press("key J", held);
}

CAbilityComponent& abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
CSamusGunComponent& guns() { return *dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun)); }
CSpecialEnergyComponent& aeion() { return *aeion_of(who()); }
void is_well() { life().set_life(life().most(), false), aeion().set_amount(aeion().m_most); }
int shots_in_the_air() { return int(std::ranges::count_if(g_shots.m_shots, &Shot::m_flies)); }
CLifeComponent* life_of_it(const CEntity* of) { return of ? dynamic_cast<CLifeComponent*>(of->way(Way::kLife)) : nullptr; }

CEntity* gravitt() {
    const CEntity* const its = one_called(kGravitt);
    auto* const part = its ? dynamic_cast<CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    return part ? part->m_last.get() : nullptr;
}
CEntity* ramulken() {
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && dynamic_cast<CRamulkenAIComponent*>(one->way(Way::kAI)) && std::hypot(one->place.place().x - kRamulken.x, one->place.place().y - kRamulken.y) < 1500) return one;
    return nullptr;
}

// She crouches, as they are low, and looks at it.
void looks_at(const CEntity& it) {
    const float way = at().x > it.place.place().x ? -1.0f : 1.0f;
    const bool turned = who().place.angles().y * way > 0;
    push(turned ? 0 : way, turned ? -1 : 0);
}
// She stands beside it on its ground, on that side if there is ground, and looks at it; again whenever one of them has gone too far.
void keeps_by(const CEntity& it, float off, uint32_t since) {
    const Vector3 there = it.place.place();
    const float now = at().x - there.x;
    if (since % 30 == 0 && (std::fabs(now) < 150 || std::fabs(now) > 700 || std::fabs(at().y - there.y) > 100)) {
        const auto is_ground = [&](float to) { return std::fabs(ground_under(who(), {there.x + to, there.y + 60, 0}).y - there.y - 60) > 0.1f; };
        for (const float to : {off, -off, off * 0.6f, -off * 0.6f})
            if (is_ground(to)) {
                put({there.x + to, there.y + 60, 0}, to > 0 ? -1.0f : 1.0f);
                break;
            }
    }
    looks_at(it);
}

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str() || !one_called(kGravitt)) return false;
        for (const char* const each : {"ScanningPulse", "EnergyWave"}) abilities().unlock_ability(each, true);
        abilities().choose_any();
        who().put_at({at().x + 150, at().y + 100, 0});   // off the place where she arrives: there she waits, and fires nothing
        return true;
    }},
    {"she chooses", 60, [](uint32_t since) {
        tap("right", since, 25);
        if (since < 35) return false;
        check(abilities().m_chosen && abilities().m_chosen->m_kind->m_name == StringId("EnergyWave"), "right on the directional pad chooses it");
        return true;
    }},
    {"the Power Beam", 200, [](uint32_t since) {
        static int most = 0;
        tap("a", since, 5);
        if (since < 60) return false;
        if (since == 60) check(beam_burst_is_on(), "its button turns it on");
        fire(since < 90), most = std::max(most, shots_in_the_air());
        if (since == 80) save("power");
        if (since < 120) return false;
        check(most == 1 && aeion().m_amount == aeion().m_most, "with the Power Beam one shot flies while the button is held, and it costs no Aeion");
        return true;
    }},
    {"the Wave Beam", 400, [](uint32_t since) {
        static uint32_t costs = 0;
        static float before = 0;
        static int most = 0;
        if (since == 0) {
            static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_WAVE_BEAM"), 1);
            script::call("Game.OnPrimaryGunsPropertiesChanged");
            guns().use_strongest();
            check(guns().in_use()->m_name == StringId("WaveBeam"), "she has the Wave Beam");
        }
        if (since == 25) save("ready"), before = aeion().m_amount;
        if (since < 30) return false;
        if (aeion().m_amount < before) ++costs, before = aeion().m_amount;
        fire(since < 90), most = std::max(most, shots_in_the_air());
        if (since >= 40 && since < 46) save("fires_" + std::to_string(since));
        if (since == 89) std::printf("  %u shots in 60 steps, %d in the air at once, for %.0f Aeion\n", costs, most, double(aeion().m_most - before)), check(costs > 20 && most > 3, "with the Wave Beam shot follows shot, each for Aeion");
        if (since < 140) return false;
        check(shots_in_the_air() == 0, "and none once she lets go");
        return true;
    }},
    {"no Aeion", 400, [](uint32_t since) {
        if (since == 0) aeion().set_amount(100);
        fire(since < 120);
        if (since < 130) return false;
        check(!beam_burst_is_on() && aeion().m_amount == 0, "without Aeion it goes off");
        save("off");
        return true;
    }},
    {"an adamant gravitt", 1500, [](uint32_t since) {
        static EntityHandle its;
        static uint32_t out = 0, on = 0;
        static float whole = 0, hottest = 0;
        is_well();
        if (since == 0) fire(false), who().put_at({one_called(kGravitt)->place.place().x + 1600, one_called(kGravitt)->place.place().y, 0});
        if (since == 30) put({one_called(kGravitt)->place.place().x + 400, one_called(kGravitt)->place.place().y + 60, 0}, -1);
        if (since < 60) return false;
        if (!its.get() && !out) its = EntityHandle(gravitt());
        CEntity* const it = its.get();
        static bool hums = false;
        hums |= on && sounds_heard_of(StringId("generic/wboost_enemyheat.wav")) > 0;
        if (!it) return check(on, "the Beam Burst kills it"), check(hums, "its hot shield hums"), std::printf("  after %u steps of the Beam Burst\n", since - on), fire(false), out > 0;
        if (action_has(*it, "Buried")) return false;
        keeps_by(*it, 400, since);
        if (!out) out = since, whole = life_of_it(it)->life();
        if (!on) hottest = std::max(hottest, shield_of(*it)->m_heat);
        // First the Wave Beam alone, shot by shot; then with the Beam Burst.
        if (since < out + 150) return fire(since % 10 < 3), false;
        if (!on) {
            fire(false);
            std::printf("  its shield was heated to %.2f\n", double(hottest));
            check(life_of_it(it)->life() == whole && hottest > 0 && hottest < 0.5f, "the Wave Beam alone warms its shield, and does it no harm");
            abilities().ability(StringId("EnergyWave"))->turn_on(), on = since;
        }
        fire(since > on + 20);
        if (since > on + 25 && since < on + 75 && since % 5 == 0) save("gravitt_" + std::to_string(since - on));
        static bool dies = false;
        if (life_of_it(it)->is_dead() && !std::exchange(dies, true)) save("gravitt_dies"), std::printf("  dead %u steps after\n", since - on);
        return false;
    }},
    {"a ramulken", 2400, [](uint32_t since) {
        static EntityHandle its;
        static uint32_t there = 0, on = 0;
        static float whole = 0;
        is_well();
        if (since == 0) abilities().ability(StringId("EnergyWave"))->turn_off(false), who().put_at({kRamulken.x + 300, kRamulken.y + 500, at().z});
        if (since < 60) return false;
        if (!there) {
            CEntity* const it = ramulken();
            if (!it) return check(false, "there is a ramulken"), true;
            its = EntityHandle(it), there = since, whole = life_of_it(it)->life();
        }
        CEntity* const it = its.get();
        if (!it) return check(on, "the Beam Burst kills it"), fire(false), true;
        // It goes over walls and ceilings: she waits in the air until it is on the ground, and stands before it.
        if (!on && !(it->place.place().y < 3000 && std::fabs(it->place.angles().z) < 0.1f)) return who().put_at({kRamulken.x + 300, kRamulken.y + 500, at().z}), false;
        if (!on) on = since, abilities().ability(StringId("EnergyWave"))->turn_on(), std::printf("  it is at %.0f %.0f\n", double(it->place.place().x), double(it->place.place().y));
        if (since % 30 == 0 && std::fabs(at().x - kBelow.x) + std::fabs(at().y - kBelow.y) > 200) put(kBelow);
        looks_at(*it);
        fire(true);
        if (since < on + 90 && since % 6 == 0) save("ramulken_" + std::to_string(since - on));
        static bool dies = false;
        if (life_of_it(it)->is_dead() && !std::exchange(dies, true)) save("ramulken_dies"), std::printf("  dead %u steps after, with %.0f to begin with\n", since - on, double(whole));
        return false;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("beam-burst", 6500, 12); }
