// A tsumuri without its trail, on the requests of tests/world/tsumuri.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_movement.h"
#include "game/world/tsumuri_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::set<std::string> tags;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};
struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
struct Creature {                                    // the settings belong to it
    CCharClassTsumuriAIComponent settings;
    CTsumuriAIComponent ai;
    CEnemyMovement moves;
    CFrozenComponent frozen;
};

void say_settings(const CCharClassTrailAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d %d %d '%s' '%s'\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight),
                its.m_actor.c_str(), its.m_effect.c_str());
    for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance,
                             its.m_length, its.m_lasts, its.m_goes_at, its.m_reached_for})
        std::printf(" %x", bits(each));
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    std::printf("\npreset %u", its.m_presets.size());
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
}

}  // namespace

int32_t drawn = 0;                                   // the one random number that is asked for
int left = 0;
int32_t msr::crt::random() { return --left, drawn; }
void msr::crt::seed_random(uint32_t) {}

struct Attacks : CAttackComponent {
    bool start_attack(float, const StringId& action, uint32_t flags, bool, int32_t frame) override { return std::printf("attacks %s %x %d\n", action.c_str(), flags, frame), true; }
};

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return std::string(name) == "attackramrecoil" && tags.contains("Plays"); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    CAnimationComponent animation;
    CCollisionComponent collision;
    Hers her_moves;
    const Handle<Collider> floor(new Collider);
    Collider hittable, usual, by_action, touched[3];
    touched[0].m_name = StringId("body"), touched[1].m_name = StringId("protection"), touched[2].m_name = StringId("other");
    LevelShapes level;                               // nothing in it is in the way
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.m_trail_length = words.real(), now->settings.m_trail_lasts = words.real(), now->settings.m_trail_goes_at = words.real();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen)}) each->entity = &entity;
            now->ai.is_enabled = false;                  // so that the step of every AI, which isn't in this, does nothing
            now->ai.m_rams[0].m_entity = &entity;
            say_settings(now->settings.m_drool), say_settings(now->settings.m_scared);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector();
            her_moves.kept_touch.m_contact.m_at = words.vector();
            hittable.m_bounds.least.y = words.real(), hittable.m_bounds.most.y = words.real(), hittable.m_bounds_are_old = false;
            hers.mCC.y = words.real(), entity.mD8 = words.real();
            entity.place.put_at(here), hers.place.put_at(there), entity.place.take_angles(angles);
            tags.clear();
            std::string all;
            words.line >> all;
            std::istringstream each_of(all);
            for (std::string tag; std::getline(each_of, tag, ',');) tags.insert(tag);
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kFrozen, now->frozen), give(Way::kCollision, collision);
            if (how & 4) give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves);
            if (how & 8) give(Way::kAnimation, animation);
            if (how & 64) hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            g_level_shapes = how & 2 ? &level : nullptr;
            now->moves.m_usual = &usual, now->moves.m_by_action = how & 16 ? &by_action : nullptr;
            for (Collider* const each : {&usual, &by_action}) each->m_shape = how & 32 ? std::make_unique<BoxShape>() : nullptr;
            her_moves.kept_touch.m_collider = how & 128 ? floor : Handle<Collider>();
            her_moves.m_hittable = how & 256 ? &hittable : nullptr;
            now->ai.m_reached = how & 512;
        } else if (what == "path") {
            GroundPath& path = now->ai.m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = path.lines(); left--;) path.m_lengths.append(words.real());
        } else if (what == "far") {
            const bool only_ahead = words.next(), unreached_too = words.next();
            std::printf("far %x\n", bits(now->ai.path_distance(only_ahead, unreached_too)));
        } else if (what == "step") {
            now->ai.step(words.real());
            std::printf("sees %d %x\n", now->ai.m_sees, bits(now->ai.m_sees_for));
        } else if (what == "hit") {
            Hit hit;
            hit.m_kinds = words.next();
            const uint32_t which = words.next();
            hit.m_touched = which < 3 ? &touched[which] : nullptr;
            hit.m_contact.m_says = words.next(), hit.m_contact.m_normal = words.vector();
            std::printf("answer %d\n", int(now->ai.met_hit(hit)));
        } else if (what == "struck") {
            std::printf("struck %d\n", int(now->settings.struck(entity)));
        } else if (what == "mirrored") {
            NamedValues says;
            says.set(StringId("Raw").hash(), words.next() != 0);
            entity.place.take_angles(words.vector());
            now->moves.look = {0, 0, 0};
            animation.entity = &entity, animation.happened(147, says);
            const Vector3& angles = entity.place.angles();
            std::printf("turned %x %x %x %x\n", bits(angles.x), bits(angles.y), bits(angles.z), bits(now->moves.look.x));
        } else if (what == "along") {
            NamedValues says;
            says.set(StringId("Raw").hash(), words.next() != 0);
            entity.place.take_angles(words.vector());
            now->moves.look = words.vector();
            animation.entity = &entity, animation.happened(66, says);
            const Vector3 &angles = entity.place.angles(), &look = now->moves.look;
            std::printf("along %x %x %x %x %x %x\n", bits(angles.x), bits(angles.y), bits(angles.z), bits(look.x), bits(look.y), bits(look.z));
        } else if (what == "another") {
            std::string name;
            words.line >> name;
            Attacks attacks;
            entity.ways[size_t(Way::kAttack)] = words.next() ? &attacks : nullptr;
            NamedValues says;
            says.set(StringId("Action").hash(), name == "-" ? "" : name.c_str());
            says.set(StringId("Force").hash(), words.next() != 0), says.set(StringId("Is Attack").hash(), words.next() != 0);
            says.set(StringId("Frame").hash(), int32_t(words.next())), says.set(StringId("Probability").hash(), words.real());
            drawn = int32_t(words.next()), left = 1;
            animation.entity = &entity, animation.happened(20, says);
            entity.ways[size_t(Way::kAttack)] = nullptr;
            std::printf("left %d\n", left);
        } else if (what == "hurts") {
            Hit hit;
            now->ai.m_rams[0].has_hurt(entity, hers, hit);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
