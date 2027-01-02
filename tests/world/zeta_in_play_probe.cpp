// The game itself, without a window, with the first Zeta Metroid of Area 4. Samus shoots the door open and walks in. The scene in which it comes plays to its end, the fight begins, and it stands in its
// room, where the test keeps it from there on. A missile hurts it at its core and in its mouth and nowhere else, those that she shoots too; beams without ice and bombs do nothing; the Screw Attack does
// nothing either.
// Then missiles take all its life: its DNA comes out, and once Samus has it the Metroid is counted and the door opens.
#include "zeta_in_play.h"
#include "death_told_in_play.h"

#include <cstring>

#include "game/camera/animated_camera.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/dna_taking.h"
#include "game/world/inventory_component.h"
#include "game/world/sub_areas.h"

namespace {

using Taking = CADNScannerUserComponent::State;
using Surface = CZetaMovement::Surface;

CADNScannerUserComponent& takes() { return *dna_taking_of(*game_entities().m_first_player.get()); }
float amount(const char* item) { return items_of_player()->amount(StringId(item)); }

float takes_from(const Zeta& it, uint32_t kinds, const char* part, HitResult* result = nullptr) {
    Hit hit;
    hit.m_damage = 100, hit.m_kinds = kinds;
    hit.m_by = game_entities().m_player.get();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("it has a ") + part);
    const float before = it.life->life();
    const HitResult was = it.life->hit(hit);
    if (result) *result = was;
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

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}

StringId its_class;
std::string camera_shown;
bool dna_came = false, early = false;
DeathTold told;
Vector3 stood;

const Part kParts[] = {
    {"through the door", 500, [](uint32_t since) {
        press(since % 40 == 30 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        if (!g_cutscenes.plays()) return false;
        press({});
        check(!zeta() && here().x < -8800, "she comes through the door, and the scene begins");
        return true;
    }},
    {"it comes", 600, [](uint32_t since) {
        static uint32_t there = 0;
        const Zeta it = zeta();
        if (it && !there) there = since;
        if (since % 60 == 0) save("zeta_comes_" + std::to_string(since));
        if (it && g_cutscenes.plays() && it.ai->m_fights) check(false, "it doesn't fight in the scene");
        if (g_cutscenes.plays()) return false;
        std::printf("  the scene: %u steps, there from %u on; she at %.0f %.0f, it at %.0f %.0f\n", since, there, double(here().x), double(here().y), double(it.at().x), double(it.at().y));
        check(since >= 500 && since <= 510 && there > 150 && it, "the scene plays its two parts, and it is there from the second on");
        return true;
    }},
    {"the fight begins", 60, [](uint32_t) {
        const Zeta it = zeta();
        if (!it.ai->m_fights || !fight_camera()) return false;
        check(its_door_is(Door::kLocked) && fight_camera()->boss() == it.own, "the fight is on: the door is locked, and the camera is the fight's");
        check(it.ai->own()->m_presets == 1 && it.life->life() == it.life->most() && it.life->life() > 0, "it has one way to fight, and all its life");
        check(it.ai->m_arena.least.x < -11000 && it.ai->m_arena.most.x > -9000 && it.ai->m_arena.most.y > it.ai->m_arena.least.y + 900, "it knows its arena, from the floor to the ceiling");
        stood = it.at();
        keep_from_attacks(it);
        return true;
    }},
    {"it stands", 200, [](uint32_t since) {
        const Zeta it = zeta();
        if (since < 100) return false;
        save("zeta_stands");
        check(it.moves->surface == Surface::kFloor && it.moves->off_floor_for == 0 && std::hypot(it.at().x - stood.x, it.at().y - stood.y) < 5 && std::strcmp(plays(*it.own), "relax") == 0, "it stands on the floor");
        check(it.ai->m_since_attack_here > 1.9f && it.ai->m_attacks_here == 0, "and counts the time since its last attack there");
        return true;
    }},
    {"she shoots", 200, [](uint32_t since) {
        const Zeta it = zeta();
        it.ai->m_ignored_for_time = true, it.ai->m_ignored_for = 1;   // so it stays
        std::vector<SDL_Scancode> keys{kFreely, kMissiles, since < 80 ? kRight : kLeft};
        if (since % 80 == 30) keys.push_back(kFires);
        press(since % 80 < 5 ? std::vector<SDL_Scancode>{} : keys);
        if (since == 37 || since == 116) save("zeta_shot_at_" + std::to_string(since));
        if (since == 79) {
            check(it.life->life() == it.life->most(), "her missile from the front goes off its head");
            life_of(her())->m_cannot_be_hurt = true;
            stands_at(her(), it.at().x + 60, 3950);   // among its legs, where the way to its core is open
        }
        if (since < 158) return false;
        press({});
        check(it.life->life() == it.life->most() - 70, "the next one, from between its legs, hits the core");
        stands_at(her(), -10075, 3950);
        return true;
    }},
    {"at its head", 500, [](uint32_t since) {
        constexpr uint32_t kEach = 47, kShots = 10;     // so that its head is somewhere else each time, as it breathes
        const Zeta it = zeta();
        it.ai->m_ignored_for_time = true, it.ai->m_ignored_for = 1;   // so it stays
        if (since == 0) it.life->set_life(it.life->most(), false);
        const uint32_t step = since % kEach;
        if (step < 23) stands_at(her(), -10075, 3950);
        std::vector<SDL_Scancode> keys{kFreely, kMissiles, kRight};
        if (step == 21) keys.push_back(kFires);
        press(step < 3 ? std::vector<SDL_Scancode>{} : keys);
        static float before = 0;
        static uint32_t in = 0;
        if (step == 0) before = it.life->life();
        if (step == kEach - 1) in += it.life->life() == before - 70, std::printf("  missile %u takes %.0f\n", since / kEach, double(before - it.life->life()));
        if (since < kEach * kShots - 1) return false;
        press({});
        check(in == 3, "its head is a tilted box, and stops her missiles; some get into its mouth beside it");
        return true;
    }},
    {"it is hurt", 100, [](uint32_t since) {
        const Zeta it = zeta();
        it.ai->m_ignored_for_time = true, it.ai->m_ignored_for = 1;   // so it stays
        if (since == 0) {
            HitResult result{};
            check(takes_from(it, kMissile, "core") == 70 && takes_from(it, kMissile, "mouth") == 70, "a missile hurts it at its core and in its mouth, for less than its worth");
            check(takes_from(it, kIceBeam | kChargeBeam, "core") == 300 && takes_from(it, kIceBeam, "core") == 150, "an ice beam does for more, and twice that when it is charged");
            check(takes_from(it, kMissile, "head", &result) == 0 && result == HitResult::kNoHarm && takes_from(it, kMissile, "tail") == 0, "nothing hurts it anywhere else");
            check(takes_from(it, kPowerBeam, "core", &result) == 0 && result == HitResult::kNoHarm && takes_from(it, kWaveBeam, "mouth") == 0 && takes_from(it, kBomb, "core") == 0, "beams without ice and bombs do nothing to it");
            check(takes_from(it, kSpinAttack, "core", &result) == 0 && result == HitResult::kHurt, "and the Screw Attack neither");
        }
        if (since == 5) save("zeta_hurt");
        return since == 40;
    }},
    {"it dies", 900, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) {
            its_class = it.ai->own()->m_defeated_class;
            int took = 0;
            for (; took < 60 && !it.life->is_dead(); ++took) takes_from(it, kMissile, "core");
            std::printf("  missiles: %d\n", took);
            told.killed(*it.own);
            check(it.life->is_dead() && its_door_is(Door::kLocked) && counted(its_class) == 0 && took > 5, "missiles kill it; its door is still locked, and nobody counts it yet");
        }
        told.look();
        if (const char* const file = death_camera()) camera_shown = file;
        if (it && since % 30 == 0) std::printf("  %u: %s, %s at %.0f %.0f\n", since, camera_shown.c_str(), plays(*it.own), double(it.at().x), double(it.at().y));
        if (since % 30 == 0) save("zeta_dies_" + std::to_string(since));
        dna_came |= takes().m_dna.get() != nullptr;
        if (it && !it.own->is_going) return false;
        std::printf("  the camera: %s\n", camera_shown.c_str());
        check(camera_shown == "actors/characters/zeta/cameras/death.bccam" || camera_shown == "actors/characters/omega/cameras/deathclose.bccam", "a camera shows how it dies, from afar or from near by");
        return true;
    }},
    {"its DNA", 700, [](uint32_t since) {
        told.look();
        dna_came |= takes().m_dna.get() != nullptr;
        if (since % 60 == 0) save("zeta_dna_" + std::to_string(since));
        if (takes().m_state != Taking::kTakesIn && takes().m_state != Taking::kIdle && takes().m_state != Taking::kSeesSeal) early |= amount("ITEM_ADN") != 0;
        if (takes().m_state != Taking::kIdle || since < 5) return false;
        check(dna_came && !early, "its DNA comes out of it");
        check(amount("ITEM_ADN") == 1 && amount("ITEM_METROID_COUNT") == 1 && counted(its_class) == 1 && std::string(its_class.c_str()) == "Zeta", "she has it, and a Zeta is counted");
        check(told.with_dna_alone(), "the place where it was made and the detector know of its death only from the DNA");
        return true;
    }},
    {"after it", 200, [](uint32_t since) {
        if (since < 60) return false;
        save("zeta_after");
        check(!zeta() && its_door_is(Door::kClosed) && !fight_camera(), "it is gone, the door is no longer locked, and the usual camera is back");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(4000, 22);
}
