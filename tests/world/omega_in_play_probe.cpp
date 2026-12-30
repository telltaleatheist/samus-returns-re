// The game itself, without a window, with the Omega Metroid of Area 7. Samus opens the area's first seal, as after the Zeta, shoots the Omega's door open and walks in. The scene in which it comes plays to its end, the fight begins, and it walks to her. While its shell is whole
// only a hit in its open mouth takes life from it; what hits its chest wears the shell, which breaks, and its chest is open. Once it was hurt enough there the shell is back, and the next time it breaks it stays
// broken. A shot at the open chest after a counter begins the hold. It turns round for her. Then it dies: its DNA comes out, she takes it to the area's second seal, and the pool there drains.
// It doesn't attack yet, so the counter's action is started here. The argument is what the random numbers begin with, and
// moves when she comes and where she stands.
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/dna_seal.h"
#include "game/world/dna_taking.h"
#include "game/world/grab_component.h"
#include "game/world/hazardous_pool.h"
#include "game/world/inventory_component.h"
#include "game/world/omega_ai.h"

namespace {

using Door = CDoorLifeComponent::State;
using Taking = CADNScannerUserComponent::State;

uint32_t first_number = 0;

struct Omega {
    CEntity* own = nullptr;
    COmegaAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

Omega omega() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<COmegaAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

bool its_door_is(Door state) {
    const CEntity* const door = thing("Door015");
    const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    return life && life->state() == state;
}

CADNScannerUserComponent& takes() { return *dna_taking_of(*game_entities().m_first_player.get()); }
float amount(const char* item) { return items_of_player()->amount(StringId(item)); }

// What a hit of 100 takes from its life, and from its shell's.
struct Took {
    float life = 0, shell = 0;
    HitResult result{};
};
Took hits(const Omega& it, uint32_t kinds, const char* part, float damage = 100) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds;
    hit.m_by = game_entities().m_player.get();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("it has a ") + part);
    const float life = it.life->life(), shell = it.ai->m_shell_life;
    const HitResult result = it.life->hit(hit);
    return {life - it.life->life(), shell - it.ai->m_shell_life, result};
}

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool is(const char* one, const char* other) { return std::strcmp(one, other) == 0; }

const char* death_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    const auto* const its = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
    return its && std::strstr(its->m_file.c_str(), "death") ? its->m_file.c_str() : nullptr;
}

int32_t counted(const StringId& kind) {
    int32_t its = 0;
    g_game->m_board.get(StringId("DEFEATED_ENEMIES").hash(), kind, &its);
    return its;
}

void stays(const Omega& it) { it.ai->m_ignored_for_time = true, it.ai->m_ignored_for = 1; }

bool drained(const char* pool) {
    const CEntity* const its = thing(pool);
    const auto* const acid = its ? dynamic_cast<const CHazarousPoolComponent*>(its->part(StringId("HAZAROUSPOOL"))) : nullptr;
    return acid && acid->m_is_drained;
}

StringId its_class;
std::string camera_shown;
bool dna_came = false;

const Part kParts[] = {
    {"the first seal", 1500, [](uint32_t since) {
        if (since == 0) {
            crt::seed_random(first_number);
            for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_ADN", 1.0f}, {"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_WAVE_BEAM", 1.0f}, {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}})
                dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId(item), how_many);
        }
        press(since > 40 && here().x < -250 && !is_ignored() ? std::vector{kRight} : std::vector<SDL_Scancode>{});
        if (since < 100 || !drained("LE_HazarousPool_001") || is_ignored()) return false;
        check(amount("ITEM_ADN") == 0 && !drained("LE_HazarousPool_002"), "the Zeta's DNA opens the first seal, and the Omega's room becomes another one");
        stands_at(her(), 2450, 7650);
        return true;
    }},
    {"through the door", 700, [](uint32_t since) {
        if (since < 23 * first_number) return press({}), false;   // so that all comes at another moment
        since -= 23 * first_number;
        press(since < 30 ? std::vector<SDL_Scancode>{} : since < 33 ? std::vector{kLeft} : since > 45 && since < 48 ? std::vector{kFires} : since < 110 ? std::vector<SDL_Scancode>{} : std::vector{kLeft});
        if (!g_cutscenes.plays()) return false;
        press({});
        check(here().x < 1000 && omega(), "she comes through the door, and the scene begins");
        return true;
    }},
    {"it comes", 900, [](uint32_t since) {
        const Omega it = omega();
        if (since % 60 == 0) save("omega_comes_" + std::to_string(since));
        static float from = 0;
        static bool stands = true;
        if (since == 0) from = it.at().x;
        if (g_cutscenes.plays()) return stands &= it.at().x == from && is(plays(*it.own), "relax"), false;
        std::printf("  the scene: %u steps; she at %.0f %.0f, it at %.0f %.0f\n", since, double(here().x), double(here().y), double(it.at().x), double(it.at().y));
        check(since > 300 && stands, "the scene plays to its end, and it waits so long where it is");
        return true;
    }},
    {"the fight begins", 60, [](uint32_t) {
        const Omega it = omega();
        if (!it.ai->m_fights || !fight_camera()) return false;
        check(its_door_is(Door::kLocked) && fight_camera()->boss() == it.own, "the fight is on: the door is locked, and the camera is the fight's");
        check(it.ai->own()->m_presets == 2 && it.life->life() == 4000 && it.life->most() == 4000, "it has two ways to fight, and all its life");
        check(it.ai->m_has_shell && it.ai->m_shell_life == it.ai->settings().m_shell_life && it.ai->m_shell_life == 5000, "and a whole shell with a life of its own");
        return true;
    }},
    {"it walks to her", 900, [](uint32_t since) {
        const Omega it = omega();
        static float far = 0;
        static bool walked = false;
        const float now = std::fabs(it.at().x - here().x);
        if (since == 0) far = now;
        walked |= is(plays(*it.own), "walk");
        if (now > 480 || is(plays(*it.own), "walk")) return false;
        std::printf("  from %.0f to %.0f in %u steps\n", double(far), double(now), since);
        save("omega_whole");
        check(walked && far > 700 && it.own->place.angles().y < 0, "it walks to where she is, and looks at her");
        return true;
    }},
    {"she shoots", 800, [](uint32_t since) {
        constexpr uint32_t kEach = 50, kShots = 12;
        const Omega it = omega();
        stays(it);
        static float shell = 0, life = 0;
        static uint32_t in = 0;
        const uint32_t step = since % kEach, shot = since / kEach;
        if (step == 0) shell = it.ai->m_shell_life = 5000, life = it.life->life();
        if (step < 23) stands_at(her(), it.at().x - 460 - 3 * float(first_number) + 20 * float(shot), 7650);
        std::vector<SDL_Scancode> keys{kFreely, kMissiles, kRight, kUp};
        if (step == 21) keys.push_back(kFires);
        press(step < 3 ? std::vector<SDL_Scancode>{} : keys);
        if (step == kEach - 1) in += it.ai->m_shell_life < shell && it.life->life() == life;
        if (since < kEach * kShots - 1) return false;
        press({});
        std::printf("  %u of %u missiles took from its shell\n", in, kShots);
        check(in > 4, "her missiles from below hit its chest and wear the shell, and take none of its life");
        return true;
    }},
    {"its shell", 100, [](uint32_t since) {
        const Omega it = omega();
        stays(it);
        if (since == 0) {
            const Took missile = hits(it, kMissile, "chest"), super = hits(it, game::kSuperMissile, "chest"), ice = hits(it, kIceBeam, "chest"), bomb = hits(it, kBomb, "chest"), screw = hits(it, kSpinAttack, "chest");
            std::printf("  a missile takes %.0f, a Super Missile %.0f, an ice beam %.0f\n", double(missile.shell), double(super.shell), double(ice.shell));
            check(missile.shell > 0 && super.shell > 0 && ice.shell > 0 && missile.life + super.life + ice.life == 0, "what hits its chest wears the shell, each weapon by its own factor");
            check(bomb.shell == 0 && bomb.result == HitResult::kCannotBeHurt && screw.shell == 0 && screw.result == HitResult::kHurt, "bombs do nothing to it, nor does the Screw Attack");
            const Took neck = hits(it, kMissile, "neck"), leg = hits(it, kMissile, "body");
            check(neck.life + neck.shell + leg.life + leg.shell == 0 && neck.result == HitResult::kNoHarm, "nor does anything at its neck or its body");
        }
        if (since == 10) {
            auto* const attacks = dynamic_cast<COmegaAttackComponent*>(it.own->way(Way::kAttack));
            const auto goes_through = [&](const char* part) {
                Hit hit;
                hit.m_damage = 1, hit.m_by = it.own;
                hit.m_by_collider = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
                attacks->hurt(her(), hit, nullptr);
                return (hit.m_kinds & kAntiScrewAttack) != 0;
            };
            check(attacks && goes_through("plasma") && goes_through("plasmastream") && !goes_through("slap"), "the Screw Attack is no help against its plasma");
        }
        return since == 60;
    }},
    {"its mouth", 300, [](uint32_t) {
        const Omega it = omega();
        if (!action_has(*it.own, "Omega Mouth Opened")) return false;
        const Took its = hits(it, kMissile, "mouth");
        check(its.life == 30 && its.shell == 0, "a missile in its open mouth takes some of its life, though its shell is whole");
        return true;
    }},
    {"its shell breaks", 300, [](uint32_t since) {
        const Omega it = omega();
        static bool broke = false;
        if (since == 0) hits(it, kMissile, "chest", 5000);
        broke |= is(plays(*it.own), "breakcore");
        static bool shut = false;
        if (is(plays(*it.own), "breakcore") && !action_has(*it.own, "Omega Mouth Opened") && !shut) {
            const Took mouth = hits(it, kMissile, "mouth");
            shut = true;
            check(mouth.life == 0 && mouth.result == HitResult::kNoHarm, "its mouth shuts for a moment, and nothing hurts it there");
        }
        if (since == 30) save("omega_breaks");
        if (is(plays(*it.own), "breakcore") || since < 5) return false;
        save("omega_open");
        check(broke && !it.ai->m_has_shell && it.life->life() > 3500, "with its life gone the shell breaks, and the Metroid lives on");
        const Took missile = hits(it, kMissile, "chest"), beam = hits(it, kPowerBeam, "chest"), ice = hits(it, kIceBeam, "chest");
        std::printf("  its open chest: a missile takes %.0f, an ice beam %.0f\n", double(missile.life), double(ice.life));
        check(missile.life == 60 && ice.life == 140 && beam.life == 0 && beam.result == HitResult::kNoHarm, "now what hits its chest takes its life, but for beams without ice");
        return true;
    }},
    {"its shell comes back", 600, [](uint32_t since) {
        const Omega it = omega();
        static bool came = false;
        if (since == 0) {
            check(!is(plays(*it.own), "recovercore") && it.ai->m_shell_recovered == 0, "it stays open for now");
            while (it.ai->m_hurt_without_shell < it.ai->settings().m_shell_recovers_at) hits(it, kMissile, "chest");
        }
        came |= is(plays(*it.own), "recovercore");
        if (since == 40) save("omega_recovers");
        if (!came || is(plays(*it.own), "recovercore")) return false;
        check(it.ai->m_has_shell && it.ai->m_shell_life == 5000 && it.ai->m_shell_recovered == 1, "hurt enough, it has its shell again, as whole as before");
        return true;
    }},
    {"and breaks for good", 2400, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) hits(it, kMissile, "chest", 5000);
        if (since < 300) return false;
        if (since == 300) hits(it, kMissile, "chest", 1200), it.life->set_life(3000, false);
        if (is(plays(*it.own), "recovercore")) check(false, "a second time it doesn't come back");
        if (since < 2300) return false;                                             // more than the 30 seconds after which it would
        check(!it.ai->m_has_shell && it.ai->m_shell_recovered == 1, "broken again, it stays so");
        return true;
    }},
    {"she takes hold of it", 500, [](uint32_t since) {
        const Omega it = omega();
        const CGrabComponent& holds = *grab_of(*it.own);
        static uint32_t began = 0;
        static float before = 0;
        if (since == 0) {
            stands_at(her(), it.at().x + (it.own->place.angles().y > 0 ? 1.0f : -1.0f) * (400 + 12 * float(first_number)), 7650);
            press({it.at().x > here().x ? kRight : kLeft});
        }
        if (since == 1) press({});
        if (since < 20) return false;
        if (since == 20) {
            check(start_action(*it.own, "attacksynchrofail"), "struck back it staggers");
            grab_of(*it.own)->be_ready_for(her());
        }
        if (since == 24) hits(it, kMissile, "neck"), check(!holds.is_in_grab(), "a hit at its neck doesn't begin the hold");
        if (since == 26) hits(it, kMissile, "chest"), before = it.life->life();
        if (!began && holds.is_in_grab()) began = since;
        press(began && since % 8 < 3 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
        if (began && (since - began) % 20 == 0) save("omega_held_" + std::to_string(since - began));
        if (!began || holds.is_in_grab()) {
            if (since == 40) check(began && is(plays(*it.own), "grabsamusomega") && is(plays(her()), "grabsamusomega"), "one in its open chest does, and both play it");
            return false;
        }
        std::printf("  held for %u steps, and it loses %.0f\n", since - began, double(before - it.life->life()));
        check(since - began > 150 && it.life->life() < before && !it.life->is_dead(), "what she fires there hurts it, until it shakes her off");
        press({});
        return true;
    }},
    {"it turns round", 900, [](uint32_t since) {
        const Omega it = omega();
        static float side = 0;
        static bool turned = false;
        if (since < 60) return false;
        if (since == 60) side = it.own->place.angles().y, stands_at(her(), it.at().x + (side > 0 ? -600.0f : 600.0f), 7650);
        turned |= is(plays(*it.own), "turn180");
        if (it.own->place.angles().y * side >= 0) return false;
        check(turned && (it.at().x < here().x) == (it.own->place.angles().y > 0), "she is behind it, and it turns round to her");
        return true;
    }},
    {"it dies", 1200, [](uint32_t since) {
        const Omega it = omega();
        if (since < 100) return false;
        if (since == 100) {
            its_class = it.ai->own()->m_defeated_class;
            int took = 0;
            for (; took < 200 && !it.life->is_dead(); ++took) hits(it, kMissile, "chest");
            std::printf("  missiles: %d\n", took);
            check(it.life->is_dead() && its_door_is(Door::kLocked) && counted(its_class) == 0 && took > 20, "missiles in its open chest kill it; its door is still locked, and nobody counts it yet");
        }
        if (const char* const file = death_camera()) camera_shown = file;
        if (since % 30 == 0) save("omega_dies_" + std::to_string(since));
        dna_came |= takes().m_dna.get() != nullptr;
        if (it && !it.own->is_going) return false;
        std::printf("  the camera: %s\n", camera_shown.c_str());
        check(camera_shown == "actors/characters/omega/cameras/death.bccam" || camera_shown == "actors/characters/omega/cameras/deathclose.bccam", "a camera shows how it dies, from afar or from near by");
        return true;
    }},
    {"its DNA", 700, [](uint32_t since) {
        dna_came |= takes().m_dna.get() != nullptr;
        if (takes().m_state != Taking::kIdle || since < 5) return false;
        check(dna_came && amount("ITEM_ADN") == 1 && amount("ITEM_METROID_COUNT") == 1 && counted(its_class) == 1 && is(its_class.c_str(), "Omega"), "its DNA comes out of it, she has it, and an Omega is counted");
        return true;
    }},
    {"after it", 200, [](uint32_t since) {
        if (since < 60) return false;
        check(!omega() && its_door_is(Door::kClosed) && !fight_camera(), "it is gone, the door is no longer locked, and the usual camera is back");
        her().put_at({5960, -440, here().z});
        return true;
    }},
    {"the second seal", 1500, [](uint32_t since) {
        const auto* const uses = dynamic_cast<const CMetroidDNAUsableComponent*>(thing("LE_ChozoUnlockAreaDNA_002")->part(StringId("USABLE")));
        if (since == 40) check(!drained("LE_HazarousPool_002") && !uses->m_has_all, "the second seal's pool is full");
        press(since > 40 && here().x > 5750 && !is_ignored() ? std::vector{kLeft} : std::vector<SDL_Scancode>{});
        if (since < 60 || !drained("LE_HazarousPool_002")) return false;
        std::printf("  %u steps\n", since);
        save("omega_seal");
        check(uses->m_has_all && amount("ITEM_ADN") == 0, "the seal takes the Omega's DNA, and the pool drains");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.m_board.set(StringId("GAME").hash(), StringId("DNAMechIntroDone"), true);   // the seal of the first area did it
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s070_area7"), String("ST_ChozoUnlockAreaDNA_Checkpoint_001"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(12000, 31);
}
