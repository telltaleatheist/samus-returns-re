// The game itself, without a window, with the first Gamma Metroid of Area 2. Samus comes to where it is, and the fight begins. It flies along its paths. A missile hurts it at its core alone, and beams
// without ice do nothing. It lands and comes near her. An ice beam at its core freezes it, it thaws, and in the end it is in the air again. Then missiles take all its life: its DNA comes out, and once
// Samus has it the Metroid is counted and the doors open.
#include <cmath>
#include <cstring>

#include "gamma_in_play.h"

#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/action_tags.h"
#include "game/world/blocks.h"
#include "game/world/death_scene.h"
#include "game/world/dna_taking.h"
#include "game/world/inventory_component.h"

namespace {

using Taking = CADNScannerUserComponent::State;

CADNScannerUserComponent& takes() { return *dna_taking_of(*game_entities().m_first_player.get()); }
float amount(const char* item) { return items_of_player()->amount(StringId(item)); }

float takes_from(const Gamma& it, uint32_t kinds, const char* part) {
    const float before = it.life->life();
    shoot({it.own, nullptr, it.life}, kinds, part);
    return before - it.life->life();
}

int32_t counted(const StringId& kind) {
    int32_t its = 0;
    g_game->m_board.get(StringId("DEFEATED_ENEMIES").hash(), kind, &its);
    return its;
}

const char* death_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    const auto* const its = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
    return its && std::strstr(its->m_file.c_str(), "death") ? its->m_file.c_str() : nullptr;
}

StringId its_class;
std::string camera_shown;
bool dna_came = false, early = false;

bool stands(const Gamma& it) { return !it.moves->in_air && it.moves->kept_touch.m_collider && it.ai->m_path.lines() && !it.ai->m_path_is_old; }

// The farthest from it, as a Gamma hears of any that had closed a part of the creatures' ways.
void a_block_breaks(const Gamma& it) {
    Block* its = nullptr;
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& each : group->m_blocks)
            if (each.m_fills && !each.m_fills->m_open && (!its || std::fabs(each.m_at.x - it.at().x) > std::fabs(its->m_at.x - it.at().x))) its = &each;
    if (!its) return check(false, "there is a block that closes a part of the creatures' ways");
    g_level_blocks->set_state(*its, BlockState::kBroken, true);
    check(its->m_fills->m_open && it.ai->m_path_is_old && !it.moves->in_air && it.moves->kept_touch.m_collider, "as a block breaks that had closed a part of the creatures' ways, its path is old, and it still stands");
}

int drawn_before = 0;                                // so many random numbers are drawn before the fight, which makes it another one
bool in_lightning = false;                           // it is frozen as it begins to make the floor electric, which goes on under the ice

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) {
        for (; drawn_before > 0; --drawn_before) crt::random();
        if (!goes_to_it(since)) return false;
        const Gamma it = gamma();
        check(doors_are(Door::kLocked) && fight_camera() && fight_camera()->boss() == it.own, "the fight is on: both doors are locked, and the camera is the fight's");
        check(it.ai->own()->m_presets == 3 && it.life->life() == it.life->most() && it.life->life() > 0, "it has three ways to fight, and all its life");
        std::printf("  life %.0f\n", double(it.life->life()));
        return true;
    }},
    {"it flies", 400, [](uint32_t since) {
        static float went = 0, left = 1e9f, right = -1e9f;
        static int gaps = 0;                         // a step between two ways to move is neither
        static Vector3 last;
        life_of(her())->m_cannot_be_hurt = true;
        const Gamma it = gamma();
        if (since) went += std::hypot(it.at().x - last.x, it.at().y - last.y);
        last = it.at();
        gaps += !(it.moves->is_flying() && action_has(*it.own, "Gamma FX Mouth"));
        left = std::min(left, last.x), right = std::max(right, last.x);
        if (since % 60 == 0) save("gamma_flies_" + std::to_string(since));
        if (since < 300) return false;
        std::printf("  it went %.0f, between %.0f and %.0f, at %.0f %.0f\n", double(went), double(left), double(right), double(last.x), double(last.y));
        check(gaps <= 3 && went > 750 && right - left > 400, "for ten seconds it flies about");
        const Touch* const under = it.ai->ground_touch();
        check(under == &it.ai->m_ground && under->m_collider.get() && under->m_contact.m_at.y < last.y, "it knows the ground under it");
        return true;
    }},
    {"it is hurt", 100, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) {
            check(takes_from(it, kMissile, "core") == 100, "a missile hurts it at its core");
            check(action_has(*it.own, "Gamma FX Mouth") && takes_from(it, kMissile, "mouth") == 0, "and not at its mouth, on which there is lightning while it flies");
            check(takes_from(it, kPowerBeam, "core") == 0 && takes_from(it, kWaveBeam, "core") == 0 && takes_from(it, kBomb, "core") == 0, "beams and bombs do nothing to it");
        }
        return since == 40;
    }},
    {"it lands", 3600, [](uint32_t since) {
        static uint32_t anew = 0;                    // its action for the pulse in the air names none to follow, so for a step it doesn't fly, and its time until it lands begins anew
        const Gamma it = gamma();
        if (plays_action(*it.own, "attackelectricpulseair")) anew = since;
        if (since > anew + 700) return check(false, "it lands within a quarter of a minute after its last pulse"), true;
        if (it.moves->is_flying() || it.moves->in_air || action_has(*it.own, "Landing") || it.ai->m_path.lines() == 0) return false;
        std::printf("  at %.0f %.0f, she at %.0f %.0f\n", double(it.at().x), double(it.at().y), double(her().place.place().x), double(her().place.place().y));
        check(!it.life->is_dead() && it.ai->m_landing_in < 0 && !it.ai->m_wants_to_land, "within a quarter of a minute it stands on the ground, and knows its path along it");
        return true;
    }},
    {"it chases her", 900, [](uint32_t since) {
        const Gamma it = gamma();
        static int block = 0;                        // one breaks as it walks, 1: in the step before this one
        if (block == 1) block = 2, check(!it.ai->m_path_is_old && it.ai->m_path.lines() && !it.moves->in_air, "in the next step it has a new one");
        if (!block && plays_action(*it.own, "walk") && stands(it)) block = 1, a_block_breaks(it);
        if (since % 60 == 0) save("gamma_chases_" + std::to_string(since));
        const float far = std::fabs(it.at().x - her().place.place().x);
        if (it.moves->is_flying()) return check(false, "it comes near her on the ground"), true;
        if (far > 520 || block != 2) return false;
        std::printf("  it is at %.0f %.0f, %.0f from her\n", double(it.at().x), double(it.at().y), double(far));
        check(true, "it comes near her on the ground");
        return true;
    }},
    {"its lightning", 2400, [](uint32_t) { return !in_lightning || plays_action(*gamma().own, "attackdischargeinit"); }},
    {"it is frozen", 100, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) {
            takes_from(it, kIceBeam, "core");
            check(!it.ai->m_is_frozen, "an ice beam that isn't charged doesn't freeze it");
            takes_from(it, kIceBeam | kChargeBeam, "core");
            check(it.ai->m_is_frozen && it.ai->m_frozen_left > 0 && !it.moves->is_flying(), "a charged one at its core does");
        }
        if (since == 20) save("gamma_frozen");
        return since == 30;
    }},
    {"it thaws", 1200, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) stands_at(her(), it.at().x + (it.at().x < -4800 ? 450.0f : -450.0f), -4600);   // out of its way: it doesn't thaw while it touches her
        // Its touch may hurt her and so throws her out of its way, as it doesn't thaw meanwhile. Its attacks may not: one on the floor takes all that she has here, and after her death everything stands still, its ice too.
        const Action* const plays = animation_of(*it.own)->action_in("FullBody");
        life_of(her())->m_cannot_be_hurt = plays && std::strncmp(plays->name.c_str(), "attack", 6) == 0;
        life_of(her())->set_life(life_of(her())->most(), false);
        if (static_cast<const IngameMode*>(g_game->m_mode)->m_end) return check(false, "she lives until it thaws"), true;
        if (it.ai->m_is_frozen) return false;
        check(it.ai->m_core_is_protected && (it.moves->is_flying() ? it.ai->m_protects_core || it.ai->m_core_protected_for > 0 : it.ai->m_core_protected_for > 0), "it thaws, and its core is protected for a moment");
        return true;
    }},
    {"it is in the air again", 1200, [](uint32_t since) {
        static uint32_t up = 0;
        const Gamma it = gamma();
        life_of(her())->m_cannot_be_hurt = true;     // its lightning takes all that she has here
        if (!it.moves->is_flying()) return up = 0, false;
        if (up == 0) up = since + 1;
        if (since < up + 60 || it.ai->m_core_is_protected) return false;
        check(true, "it takes off, and its core is open once more");
        return true;
    }},
    {"it dies", 500, [](uint32_t since) {
        static Vector3 fell, hers;
        const Gamma it = gamma();
        if (since == 0) {
            its_class = it.ai->own()->m_defeated_class;
            int took = 0;
            for (; took < 20 && !it.life->is_dead(); ++took) {   // not by shoot(), which counts each as a check
                Hit hit;
                hit.m_damage = 100, hit.m_kinds = kMissile;
                hit.m_by = game_entities().m_player.get();
                hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("core"));
                it.life->hit(hit);
            }
            fell = it.at(), hers = her().place.place();
            check(it.life->is_dead() && doors_are(Door::kLocked) && counted(its_class) == 0 && took > 5, "missiles kill it; its doors are still locked, and nobody counts it yet");
        }
        if (since == 10 && it) check((it.at().x - fell.x) * (fell.x - hers.x) + (it.at().y - fell.y) * (fell.y - hers.y) > 0, "it is thrown away from her");
        if (const char* const file = death_camera()) camera_shown = file;
        if (since && since % 20 == 0) save("gamma_dies_" + std::to_string(since));
        dna_came |= takes().m_dna.get() != nullptr;
        if (it && !it.own->is_going) return false;
        std::printf("  the camera: %s\n", camera_shown.c_str());
        check(camera_shown == "actors/characters/gamma/cameras/airdeath.bccam" || camera_shown == "actors/characters/gamma/cameras/deathclose.bccam", "a camera shows how it dies in the air, from afar or from near by");
        return true;
    }},
    {"its DNA", 700, [](uint32_t since) {
        dna_came |= takes().m_dna.get() != nullptr;
        if (takes().m_state != Taking::kTakesIn && takes().m_state != Taking::kIdle && takes().m_state != Taking::kSeesSeal) early |= amount("ITEM_ADN") != 0;
        if (takes().m_state != Taking::kIdle || since < 5) return false;
        check(dna_came && !early, "its DNA comes out of it");
        check(amount("ITEM_ADN") == 1 && amount("ITEM_METROID_COUNT") == 1 && counted(its_class) == 1 && std::string(its_class.c_str()) == "Gamma", "she has it, and a Gamma is counted");
        const auto& hud = *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
        check(hud.m_dna.m_wanted == 1 && hud.m_metroids.m_wanted == 39, "so does the HUD");
        return true;
    }},
    {"after it", 200, [](uint32_t since) {
        if (since < 60) return false;
        check(!gamma() && doors_are(Door::kClosed) && !fight_camera(), "it is gone, the doors are no longer locked, and the usual camera is back");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** arguments) {
    drawn_before = count > 1 ? std::atoi(arguments[1]) : 0;
    in_lightning = count > 2 && std::strcmp(arguments[2], "lightning") == 0;
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(5400, 30);
}
