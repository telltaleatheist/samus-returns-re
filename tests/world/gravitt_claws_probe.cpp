// A gravitt's claws and shell, on the requests of tests/world/gravitt_claws.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/gravitt_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/player_movement.h"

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
    CCharClassGravittAIComponent settings;
    CGravittAIComponent ai;
    CCharClassGravittAdamantAIComponent adamant_settings;
    CGravittAdamantAIComponent adamant;
    CSideEnemyMovement moves;
    CFrozenComponent frozen;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), !tags.contains("Refused"); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    CAnimationComponent animation;
    Hers her_moves;
    Collider floor;
    LevelShapes level;                               // nothing in it is in the way
    CCharClassEnemyMovement walks;
    walks.along_ground = true;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen), static_cast<CComponent*>(&now->adamant)}) each->entity = &entity;
            now->ai.m_claws.m_entity = &entity;
            now->moves.its = &walks;
            const CCharClassAttack& its = now->settings.m_claws;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers");
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance})
                std::printf(" %x", bits(each));
            std::printf("\npreset");
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_claws, now->ai.m_claws.m_its == &its, int(now->settings.m_follows),
                        now->settings.m_leaves_path, now->settings.m_same_from_both_sides);
            auto& adamant = now->adamant_settings;
            adamant.set_defaults(), adamant.add_attacks();
            std::printf("adamant %d %d %d '%s' %x %u\n", int(adamant.m_follows), adamant.m_leaves_path, adamant.m_same_from_both_sides, adamant.m_claws.m_name.c_str(), bits(adamant.m_claws.m_most_distance), adamant.m_claws.m_presets.size());
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            animation.m_place = words.next();
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            GroundWalk& walk = now->moves.walk;
            walk.m_now.from.x = words.real(), walk.m_now.from.y = words.real(), walk.m_now.to.x = words.real(), walk.m_now.to.y = words.real();
            her_moves.kept_touch.m_contact.m_normal = {0, words.real(), 0};
            her_moves.in_air = how & 4, her_moves.kept_touch.m_collider = how & 8 ? Handle<Collider>(&floor) : Handle<Collider>();
            tags.clear();
            std::string all;
            words.line >> all;
            std::istringstream each_of(all);
            for (std::string tag; std::getline(each_of, tag, ',');) tags.insert(tag);
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kFrozen, now->frozen);
            if (how & 1) give(Way::kAnimation, animation);
            hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            g_level_shapes = how & 2 ? &level : nullptr;
            now->ai.m_reached = how & 16, now->ai.m_on_screen_for = 5, now->ai.m198 = 1;
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            asked.m_minds_look = words.next();
            std::printf("may %d\n", now->ai.m_claws.may_be_chosen(asked, 0));
        } else if (what == "hit") {
            Hit hit;
            hit.m_kinds = words.next(), hit.m_contact.m_toward.y = words.real(), hit.m_contact.m_normal.y = words.real();
            const int answer = int(now->ai.met_hit(hit));
            std::printf("answer %d\n", answer);
            CGravittAdamantAIComponent& adamant = now->adamant;
            entity.sleeps = adamant.m_may_sleep = words.next(), adamant.m_was_impacted = false;
            const int its_answer = int(adamant.met_hit(hit));
            std::printf("adamant %d without turn %d sleeps %d %d noted %d\n", its_answer, hit.m_without_turn, entity.sleeps, adamant.m_may_sleep, adamant.m_was_impacted);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
