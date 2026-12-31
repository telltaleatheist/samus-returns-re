// The Diggernaut's vortex, in the game itself. In the second stage it draws Samus in from its right, from under it and from its left, takes of her energy and lets go of her. Then it draws in her missiles, which do nothing to it, and
// her bombs, which hurt its head until it goes down out of that attack. In the last stage her bombs stun it once more. The argument is as in `diggernaut_in_play`.
#include "diggernaut_in_play.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "game/camera/animated_camera.h"
#include "game/world/ai_attack_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario_entities.h"

namespace {

const CAttack* attack_of(const Machine& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }
bool is_held() { const CGrabComponent* const its = grab_of(her()); return its && its->is_in_grab(); }
bool draws(const Machine& it) { return action_has(*it.own, "Manic Miner Bot Absorption Vortex"); }
float its_reach(const Machine& it) { return it.colliders().find_kind(StringId("absorptionvortex"))->m_place.rows[0][3]; }   // the middle of what takes hold of her
ScenarioEntities& level() { return *game_entities().m_scenario; }

// Its head is whole, broken, or gone but for its core, which is always there.
bool head_is(const Machine& it, bool whole, bool broken) {
    ModelObject* const drawn = it.own->way(Way::kModelUpdater)->drawn_model()->model();
    const auto shown = [&](const char* name) { const ObjectMeshId* const its = drawn->find_id(StringId(name).hash()); return its && its->m_shown; };
    return shown("C01_Head_Ch") == whole && shown("C01_HeadBroken_Ch") == broken && shown("C01_HeadCore_Ch");
}

// Between two attacks, or in another one: on her feet, or as the ball, at that place beside it.
void waits_at(const Machine& it, uint32_t since, float aside, bool as_ball) {
    keeps_her_well();
    if (is_ball() != as_ball || (!as_ball && begins(plays(her()), "crouch"))) return press(since % 16 < 8 ? std::vector{as_ball ? kDown : kUp} : kNone);
    press(kNone);
    if (since % 12 == 0) stands_at(her(), it.at().x + aside, kGround);
}

// Bombs in its way, and she is behind it before it is there. True once it is stunned.
bool bombs_hurt_it(uint32_t since, const char* down, const char* picture) {
    static float head = 0, side = 1;
    static int32_t held = 0, hits_made = 0, others = 0;
    static size_t most = 0;
    static bool was = false, away = false, seen = false, chose = false;
    const Machine it = machine();
    CManicMinerBotAbsorptionVortexAttack& vortex = it.ai->m_vortex;
    if (since == 0) head = it.ai->m_head_life = 400, held = hits_made = others = 0, most = 0, was = away = seen = chose = false;
    const bool now = attack_of(it) == &vortex;
    if (now && !was) away = false;
    was = now;
    if (it.ai->is_stunned()) {
        press(kNone), keeps_her_well();
        if (std::exchange(seen, true)) {
            chose |= attack_of(it) || it.ai->m_chosen || !vortex.m_bombs.empty();
            if (!takes_bombs(it) && (it.ai->m_preset != 2 || !begins(plays(*it.own), "finalstun") || begins(plays(*it.own), down))) return false;
            check(!chose, "that ends the attack, and it chooses no other while it lies there");
            return true;
        }
        std::printf("  %u: %s; %d bombs hurt its head, %zu at once on their way\n", since, plays(*it.own), hits_made, most);
        save(picture);
        check(begins(plays(*it.own), down), std::string("it goes down with ") + down);
        check(hits_made >= 2 && held >= 2 && !is_held(), "bombs of hers that it draws in wear its head");
        return false;
    }
    if (it.ai->m_head_life < head) {
        ++(now ? hits_made : others);
        std::printf("    %u: its head from %.0f to %.0f, in %s\n", since, double(head), double(it.ai->m_head_life), plays(*it.own));
        if (now) save(std::string(picture) + "_hit_" + std::to_string(since));
        head = it.ai->m_head_life;
    }
    if (!now) return waits_at(it, since, 900 * side, true), false;
    most = std::max(most, vortex.m_bombs.size());
    for (const CBombMovement* const bomb : level().m_bombs) held += bomb->m_is_held;
    keeps_her_well();
    if (!is_ball()) return press(since % 16 < 8 ? std::vector{kDown} : kNone), false;
    const float left = std::fabs(its_reach(it) - (it.at().x + 900 * side));
    away |= draws(it) && left < 330;
    if (since % 12 == 0 || away) stands_at(her(), it.at().x + (away ? -900 : 900) * side, kGround);
    press(!away && since % 8 < 4 ? std::vector{kFires} : kNone);
    return false;
}

// The first of its last stuns has a camera's file of its own around it, and she hears no buttons for as long as that goes on.
bool file_goes_on(const Machine& it) {
    const auto* const file = dynamic_cast<const CAnimatedCameraCtrl*>(game_camera(game_entities())->first());
    return file && !file->is_over() && file->m_around.get() == it.own && file->m_file == StringId("actors/characters/manicminerbot/cameras/finalstun.bccam");
}
bool last_stun_is_seen(uint32_t since) {
    static uint32_t lies = 0, around = 0, deaf_around = 0, deaf_else = 0;
    if (since == 0) lies = around = deaf_around = deaf_else = 0;
    const bool now = file_goes_on(machine());
    around += now, (now ? deaf_around : deaf_else) += is_ignored();
    lies += machine().ai->is_stunned();
    if (lies == 10 || lies == 40 || lies == 70 || lies == 110) save("last_stun_" + std::to_string(lies));
    if (!bombs_hurt_it(since, "finalstuninit", "vortex_bombs_last")) return false;
    std::printf("  its file for %u steps, she hears no buttons in %u of them and in %u others\n", around, deaf_around, deaf_else);
    check(around > 40 && deaf_around + 2 > around, "the camera shows its last stun, and her buttons do nothing meanwhile");
    return true;
}

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"it is stunned", 4000, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "vortex_stunned"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"it draws her in", 9000, [](uint32_t since) {
        constexpr float kAsides[] = {950, 100, -950};
        constexpr const char* kHows[] = {"grabmanicminerbotsamusright", "grabmanicminerbotsamusmid", "grabmanicminerbotsamusleft"};
        static int32_t round = 0;
        static bool held = false;
        static float had = 0, from = 0;
        static uint32_t at = 0;
        static std::string how;
        const Machine it = machine();
        if (since == 0) check(head_is(it, false, true), "its head is seen broken since it lost an arm");
        if (is_held()) {
            press(kNone);
            if (!held) held = true, how = plays(her()), at = since, from = here().x - it.at().x, had = energy(), save("vortex_holds_" + how);
            if (since == at + 20 || since == at + 60) save("vortex_holds_" + how + "_" + std::to_string(since - at));
            return false;
        }
        if (held) {
            held = false;
            const float took = had - energy(), off = here().x - it.at().x;
            std::printf("  %u: %s from %.0f, held for %u steps, let go at %.0f, took %.0f\n", since, how.c_str(), double(from), since - at, double(off), double(took));
            check(how == kHows[round], std::string("it holds her with ") + kHows[round]);
            check(took > 0 && std::fabs(off) < 150 && since - at > 60, "she is taken to its middle, it takes of her energy, and she is free again");
            if (++round == 3) return true;
        }
        if (attack_of(it) == &it.ai->m_vortex && since % 40 == 0) save("vortex_" + std::to_string(round) + "_" + std::to_string(since));
        waits_at(it, since, kAsides[round], first_number == 3);
        return false;
    }},
    {"her missiles", 4000, [](uint32_t since) {
        static size_t most = 0;
        static bool was = false;
        static float head = 0;
        const Machine it = machine();
        const bool now = attack_of(it) == &it.ai->m_vortex;
        if (now && !was) head = it.ai->m_head_life;
        if (!now && std::exchange(was, now)) {
            size_t still = 0;
            for (const CMissileMovement* const each : level().m_missiles) still += each->m_stands_still && each->enabled();
            std::printf("  %zu missiles at once on their way\n", most);
            check(most >= 2 && it.ai->m_head_life == head, "it draws in her missiles, and they do nothing to it");
            check(it.ai->m_vortex.m_missiles.empty() && still == 0, "after the attack none is left");
            return true;
        }
        was = now;
        if (!now || is_ball() || is_held()) return waits_at(it, since, 1000, false), false;
        keeps_her_well();
        most = std::max(most, it.ai->m_vortex.m_missiles.size());
        if (since % 40 == 0) save("vortex_missiles_" + std::to_string(since));
        press(since % 24 < 12 ? std::vector{kFreely, kLeft, kMissiles, kFires} : std::vector{kFreely, kLeft, kMissiles});
        return false;
    }},
    {"her bombs", 14000, [](uint32_t since) { return bombs_hurt_it(since, first_left() ? "stunstage2initfromvortexright" : "stunstage2initfromvortexleft", "vortex_bombs"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"in the last stage", 12000, last_stun_is_seen},
    {"it goes on", 3000, [](uint32_t since) {
        static std::set<std::string> seen;
        static uint32_t file_over = 0, hears = 0;
        const Machine it = machine();
        if (!file_over && !file_goes_on(it)) file_over = since;
        if (!hears && !is_ignored()) hears = since;
        if (since == 0) check(head_is(it, false, false), "since it lost the other one only the core of its head is seen");
        waits_at(it, since, 900, false);
        if (const CAttack* const its = attack_of(it); its && !it.ai->is_stunned()) seen.insert(its->name().c_str());
        if (seen.size() < 2) return false;
        std::printf("  the file is over at %u, and she hears buttons at %u\n", file_over, hears);
        check(file_over && file_over == hears && !is_ignored(), "she has her camera and her buttons back as the file is over");
        check(true, "stunned, it gets up again and goes on attacking");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 50000;
const int kChecks = 30;

}  // namespace
