// The game itself, without a window: Samus with the Charge Beam holds a full charge and jumps in a spin. Its glow comes on, in the color of her beam; as she lands it goes, and the charge is still
// there to be fired. A hornoad that she meets so takes the charge's harm. One that lives on hurts her and throws her out of the spin; one that dies does nothing to her, and she spins on. In Area 2
// the same with a swarm of parabites. Then with the Screw Attack: it needs no charge, is heard as long as she spins, hurts her never, and she bounces off who lives on. In a passage of Area 2 with blocks across it a full charge
// in her spin does nothing to them; with the Screw Attack she goes through, and they come back. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/combat/shots.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/blocks.h"
#include "game/world/enemy_life.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/samus_movement.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/swarm_controller.h"
#include "platform/system/close_request.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}

constexpr Vector3 kFree{-1450, 2100, -450}, kOther{3400, 1950, -450}, kIn2{5600, -1373, 0};
constexpr uint32_t kRuns = 105, kJumps = 117;        // held as long as a charge takes, and a few steps to run

CSamusGunComponent& gun() { return *dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun)); }
HeldEffect& glow(const char* of = "spinattack") { return *static_cast<CFXComponent*>(who().way(Way::kFX))->effect(StringId(of)); }
bool screw_is_heard() { return sounds_heard_of(StringId("actors/samus/screwattack_loop.wav")) != 0; }
void give(const char* item, float amount) { static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId(item), amount); }
bool spins() { return action_has(who(), "Spin Jump"); }
bool is_charged() { return gun().mC8 && gun().m_charge >= gun().m_charge_full_at - 0.001f; }

// She charges, or has the Screw Attack, runs and jumps. True from the step on in which it is with her spin.
bool charges_and_spins(uint32_t since, const Vector3& from, bool screw = false) {
    if (!since) put(from), life().m_life = 99, give("ITEM_WEAPON_CHARGE_BEAM", 1);
    if (since < kJumps) life().m_not_hurt_for = 0.5f;   // nobody disturbs her
    if (!since) give("ITEM_SCREW_ATTACK", screw);
    if (since == 20 && !screw) press("y", true);
    if (since < 6 || since >= kRuns) push(1, 0);
    if (since == kJumps || since == kJumps + 30) press("b", since == kJumps);
    return gun().strikes_in_spin();
}

CEntity* hornoad(bool other) {
    static const StringId kGroup("SPAWNGROUP");
    const StringId wanted(other ? "Hornoad_009" : "Hornoad_003");
    for (const EntityHandle& each : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
        if (CEntity* const one = each.get())
            if (const auto* const group = dynamic_cast<CSpawnGroupComponent*>(one->part(kGroup)))
                for (const CSpawnPointComponent* const point : group->m_points)
                    if (point->entity->name == wanted) return point->m_last.get();
    return nullptr;
}

// She spins into the hornoad, which has so much life.
bool meets_hornoad(uint32_t since, float its_life, bool screw = false, bool other = false) {
    static uint32_t met = 0;
    static float before = 0, its_harm = 0;
    static bool spun_on = false, thrown = false, with_it = false;
    CEntity* const its = hornoad(other);
    if (!since) met = 0, spun_on = false;
    if (!met && !its && since > kJumps) return check(false, "there is a hornoad"), true;
    const bool on = charges_and_spins(since, other ? kOther : kFree, screw);
    if (!met && on && its) {                                // she is put beside it, still in her spin
        CLifeComponent& of_it = *life_of(*its);
        const auto& gun_of_hers = CTunablePowerBeam::s_tunable;
        its_harm = (screw ? CTunableSamusGunComponent::s_tunable.screw_attack_damage : gun_of_hers.damage * gun_of_hers.charge_damage_factor) *
                   dynamic_cast<const CCharClassEnemyLifeComponent*>(of_it.settings)->factor(screw ? kScrewAttack : gun_of_hers.source.kinds | kChargeBeam | kSpinAttack);
        of_it.m_most = of_it.m_life = before = its_life, met = since, life().m_not_hurt_for = 0;
        const Vector3 there = its->place.place();
        who().put_at({there.x - 60, there.y + 60, there.z});
        return false;
    }
    if (!met) return false;
    const uint32_t past = since - met;
    if (past == 1 || past == 3 || past == 6 || past == 10) save((screw ? "screw_" : "") + std::string(its_life > 200 ? "survives" : "dies") + std::to_string(past));
    if (past == 3) spun_on = spins(), with_it = gun().has_screw() && glow("screwattack").m_object.m_on && screw_is_heard(), thrown = static_cast<CSamusMovement*>(who().way(Way::kSamusMovement))->speed.x < -1000;
    if (past == 90 && screw) check(!gun().has_screw() && !glow("screwattack").m_object.m_on && !screw_is_heard(), "on the ground it is over, and isn't heard any more");
    if (past != (screw ? 12 : 20)) return past > 90;
    press("y", false), press("b", false);
    CLifeComponent* const of_it = its ? life_of(*its) : nullptr;
    std::printf("  hornoad: %.1f of %.1f left, hers %.1f, %s; its harm %.1f\n", of_it ? double(of_it->m_life) : 0.0, double(before), double(life().m_life), actions_of(who()).c_str(), double(its_harm));
    if (screw) {
        if (its_life > 200) check(of_it && of_it->m_life == before - its_harm && life().m_life == 99 && with_it && spun_on && thrown, "with the Screw Attack she bounces off one that lives on, unhurt and still in her spin");
        else check((!of_it || of_it->is_dead()) && life().m_life == 99 && with_it && spun_on && !thrown, "and goes on through one that dies of it");
        return false;
    }
    check(!gun().strikes_in_spin() && !is_charged() && !glow().m_object.m_on, "the blow takes the charge, and the glow goes");
    if (its_life > 200) check(of_it && of_it->m_life == before - its_harm && life().m_life < 99 && !spun_on, "one that lives on has had the charge's harm, hurts her and ends her spin");
    else check((!of_it || of_it->is_dead()) && life().m_life == 99 && spun_on, "one with the life that it has as it comes dies of it, does nothing to her, and she spins on");
    return false;
}

CEntity* swarm() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->on && !one->is_going && one->actor_class && one->actor_class->name == StringId("parabite")) return one;
    return nullptr;
}
int left() {
    int all = 0;
    if (swarm())
        for (const auto& each : swarm_controller_of(*swarm())->m_groups) all += each.m_left;
    return all;
}

bool comes_to_swarm(uint32_t since) {
    if (!since) press("b", false), g_game->ask_for_scenario(String("c10_samus"), String("s028_area2c"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || !is_in("s028_area2c")) return false;
    if (since < 90) push(1, 0);
    return since > 130;
}

bool meets_swarm(uint32_t since, bool screw) {
    static uint32_t met = 0;
    static int before = 0;
    if (!since) met = 0;
    const bool on = charges_and_spins(since, {kIn2.x - 1100, kIn2.y, 0}, screw);
    if (!swarm()) return since > kJumps && (check(false, "there is a swarm"), true);
    if (!met && on) {
        const BillboardGroup* most = nullptr;
        for (const auto& group : swarm_controller_of(*swarm())->m_billboards->m_groups)
            if (group.m_shown && (!most || group.moved_place().y > most->moved_place().y)) most = &group;
        const Vector3 its = most->moved_place();
        who().put_at({its.x, its.y - 90, 0}), before = left(), met = since, life().m_not_hurt_for = 0;
    }
    if (!met) return false;
    if (since - met < 12 && (since - met) % 3 == 0) save((screw ? "screw_swarm" : "swarm") + std::to_string(since - met));
    if (since < met + 30) return false;
    press("y", false);
    std::printf("  %d of the swarm gone, her life %.1f, %s\n", before - left(), double(life().m_life), actions_of(who()).c_str());
    if (screw) check(before - left() > 4 && life().m_life == 99, "the Screw Attack takes more of the swarm, and she isn't hurt");
    else check(left() < before && !gun().strikes_in_spin(), "her spin takes some of the swarm");
    return true;
}

constexpr Vector3 kPassage{-2350, -1300, 0};         // a row of three blocks to the right of it, across the whole passage, and a shaft behind
int stand() {
    int all = 0;
    for (const auto& group : g_level_blocks->m_groups)
        for (const Block& each : group->m_blocks) all += each.m_kind == BlockKind::kScrewAttack && each.m_at.x == -1700 && each.m_state != BlockState::kBroken;
    return all;
}

bool meets_blocks(uint32_t since, bool screw) {
    static uint32_t began = 0, back = 0;
    static float ends_at = 0;
    if (!since) began = back = 0, ends_at = 0;
    const bool on = charges_and_spins(since, kPassage, screw);
    if (since > 10 && since < kRuns) return false;
    if (on && !began) began = since;
    if (began && since < began + 48 && (since - began) % 3 == 0) save((screw ? "screw_blocks" : "blocks") + std::to_string(since - began));
    if (since == kJumps + 60) {
        press("y", false), ends_at = at().x;
        std::printf("  she is at %.0f %.0f, %d blocks stand\n", double(at().x), double(at().y), stand());
        if (!screw) return check(began && stand() == 3 && ends_at < -1700, "a full charge in her spin does nothing to the blocks, and they stop her"), true;
        check(began && stand() == 0 && ends_at > -1600, "with the Screw Attack she goes through them, and all three break");
    }
    if (since == kJumps + 60) put(kPassage);             // else she falls down the shaft
    if (screw && since >= kJumps + 60) push(0, 0);
    if (!screw || since < kJumps + 60 || stand() < 3) return false;
    if (!back) std::printf("  they are back after %u steps\n", (back = since) - began);
    if (since < back + 30) return false;                 // until the camera is there again
    save("blocks_are_back");
    check(true, "and they come back");
    return true;
}

const std::vector<Part> kParts = {
    {"the spin", 400, [](uint32_t since) {
        static uint32_t began = 0, ended = 0;
        static bool colored = true, charged = false;
        static const Vector3 begin = at();
        const bool on = charges_and_spins(since, begin);
        if (since == kRuns) check(is_charged() && !on && !glow().m_object.m_on, "with a full charge alone nothing happens");
        if (on && !began) began = since;
        if (on) colored &= glow().m_object.m_on;
        if (on)
            for (const Material& each : glow().m_object.particles()->m_materials) colored &= std::equal(each.m_mix[0], each.m_mix[0] + 3, gun().in_use()->m_color);
        if (began && since < began + 40 && (since - began) % 5 == 0) save("spin" + std::to_string(since - began));
        if (began && !on && !ended) {
            ended = since, charged = is_charged() && !glow().m_object.m_on && !spins();
            std::printf("  the charge was with her spin from step %u to %u, then %s\n", began, ended, actions_of(who()).c_str());
        }
        if (!ended || since < ended + 10) return false;
        if (since == ended + 10) press("y", false);
        if (since < ended + 13) return false;
        check(began > kJumps && ended > began + 20 && colored, "in the spin the glow is on, in the color of her beam");
        check(charged, "as she lands it goes, and the charge stays");
        const bool fired = std::ranges::any_of(g_shots.m_shots, [](const Shot& each) { return each.m_flies && each.m_bits & Shot::kCharged; });
        check(fired && !gun().mC8, "which she can fire then");
        return true;
    }},
    {"one that survives", 400, [](uint32_t since) { return meets_hornoad(since, 1000); }},
    {"the Screw Attack at one that survives", 400, [](uint32_t since) { return meets_hornoad(since, 5000, true); }},
    {"one that dies", 400, [](uint32_t since) { return meets_hornoad(since, 200); }},
    {"the Screw Attack at one that dies", 400, [](uint32_t since) { return meets_hornoad(since, 50, true, true); }},
    {"Area 2", 900, comes_to_swarm},
    {"the swarm", 700, [](uint32_t since) { return meets_swarm(since, false); }},
    {"another part of Area 2", 900, [](uint32_t since) {
        if (!since) press("b", false), g_game->ask_for_scenario(String("c10_samus"), String("s025_area2b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        return since > 60 && is_in("s025_area2b") && since > 130;
    }},
    {"a full charge at blocks", 400, [](uint32_t since) { return meets_blocks(since, false); }},
    {"the Screw Attack at blocks", 1200, [](uint32_t since) { return meets_blocks(since, true); }},
    {"Area 2 again", 900, comes_to_swarm},               // her first spin may have taken the whole swarm
    {"the Screw Attack at the swarm", 700, [](uint32_t since) { return meets_swarm(since, true); }},
};

void each_step() { if (wrong && !std::getenv("MSR_TRACE")) request_close(); }
const std::vector<Part>& parts() { return kParts; }
}  // namespace

int main() { return play("spin-attack-in-play", 7000, 18); }
