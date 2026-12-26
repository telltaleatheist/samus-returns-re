// A gullugg's dive, on the requests of tests/world/gullugg_dive.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/gullugg_ai.h"
#include "game/world/level_shapes.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};
struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() {
        std::string its;
        line >> its;
        return its == "-" ? "" : its;
    }
};
struct OtherMovement : CMovementComponent {};

// What one creature has; the settings belong to it.
struct Creature {
    CCharClassGulluggAIComponent settings;
    CGulluggAIComponent ai;
    CAINavigationComponent navigation;
    OtherMovement no_creature;
    CEnemyMovement plain;
    CGulluggMovement gullugg;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays '%s' bf800000 %x %d\n", name, flags, frame), true; }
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
    animation.entity = &entity;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);   // these stay to the end
    Node& node = *new Node;
    Action& action = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &action;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    animation.m_tree = &tree;
    std::unique_ptr<Creature> now;
    std::unique_ptr<LevelShapes> level;
    CMovementComponent* moves = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = std::make_unique<Creature>();
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->no_creature),
                                           static_cast<CComponent*>(&now->plain), static_cast<CComponent*>(&now->gullugg)})
                each->entity = &entity;
            now->navigation.pre_begin_play();
            now->ai.m_dive.m_entity = &entity;
        } else if (what == "settings") {
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            now->ai.entity = &entity;
            const CCharClassAttack& its = now->settings.m_dive;
            std::printf("'%s' '%s' %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            const float numbers[] = {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance};
            std::printf("numbers");
            for (const float each : numbers) std::printf(" %x", bits(each));
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            const float more[] = {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far};
            std::printf("\npreset");
            for (const float each : more) std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_dive, now->ai.m_dive.m_its == &its, now->ai.m_dive.m_its_own == &its);
        } else if (what == "around") {
            const uint32_t how = words.next();
            CGulluggDiveAttack& dive = now->ai.m_dive;
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            moves = &now->no_creature;
            if (how & 2) moves = how & 4 ? &now->gullugg : &now->plain;
            entity.ways[size_t(Way::kMovement)] = moves, entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
            entity.ways[size_t(Way::kAnimation)] = &animation;
            moves->in_air = how & 8;
            now->ai.m_is_on_path = how & 16;
            dive.m_its_own = how & 64 ? &now->settings.m_dive : nullptr;
            now->ai.m_no_attacks = how & 128, now->ai.m_on_screen_for = 5;
            entity.was_turned = false;
            action.name = StringId(words.text().c_str());
            entity.mC0 = words.real(), hers.mC0 = words.real();
            const Vector3 here = words.vector(), there = words.vector(), wall = words.vector();
            entity.place.put_at(here), hers.place.put_at(there);
            const float speed = words.real();
            moves->speed = moves->real_speed = {speed, speed, speed}, moves->real_speed_length = speed;
            level = how & 32 ? std::make_unique<LevelShapes>() : nullptr;
            g_level_shapes = level.get();
            static std::unique_ptr<Collider> round;
            round = std::make_unique<Collider>();
            auto shape = std::make_unique<CircleShape>();
            shape->m_radius = wall.z;
            round->m_shape = std::move(shape), round->m8A = true;
            round->m_place.rows[0][3] = wall.x, round->m_place.rows[1][3] = wall.y;
            if (level) level->m_space.add(*round);
        } else if (what == "may") {
            const CCharClassAttack none;
            now->ai.m_dive.m_its = &none;
            std::printf("may %d\n", now->ai.m_dive.may_be_chosen({.m_own = &entity, .m_done = &now->ai.m_done}, 0));
            now->ai.m_dive.m_its = &now->settings.m_dive;
        } else if (what == "action") {
            entity.ways[size_t(Way::kAnimation)] = words.next() ? &animation : nullptr;
            std::printf("action '%s'\n", now->ai.m_dive.action(entity).c_str());
            entity.ways[size_t(Way::kAnimation)] = &animation;
        } else if (what == "ai") {
            const uint32_t there = words.next(), kind = words.next();
            const int32_t at = int32_t(words.next());
            CAINavigationComponent navigation;
            navigation.entity = &entity;
            if (there & 2) {
                navigation.pre_begin_play();
                NavigationOrder order;
                order.kind = NavigationOrder::Kind(kind);
                navigation.order(order, true);
                if (auto* const follows = dynamic_cast<const FollowingMode*>(navigation.mode())) const_cast<FollowingMode*>(follows)->m_at = at;
            }
            entity.ways[size_t(Way::kAINavigation)] = there & 1 ? &navigation : nullptr;
            entity.on = false;                       // what all AIs do isn't done
            now->ai.step(0);
            entity.on = true;
            std::printf("on its path %d\n", now->ai.m_is_on_path);
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
        } else {
            CGulluggDiveAttack& dive = now->ai.m_dive;
            now->navigation.m_has_order = false;
            if (what == "begins") dive.begins();
            if (what == "step") dive.step(0);
            CFrozenComponent ice;
            ice.m_state = what == "ends" && words.next() == 2 ? CFrozenComponent::State::kInFrame : CFrozenComponent::State::kNot;
            if (what == "ends") entity.ways[size_t(Way::kFrozen)] = &ice, dive.ends(), entity.ways[size_t(Way::kFrozen)] = nullptr;
            if (what == "met") dive.met(entity, Touch());
            if (what == "stepped") dive.stepped(StepListener::How(words.next()));
            if (now->navigation.m_has_order) {
                const auto& mode = dynamic_cast<const StandingMode&>(*now->navigation.mode());
                std::printf("order 1 all 1 look");
                if (mode.m_order.look) say(*mode.m_order.look); else std::printf(" -");
                std::printf(" much");
                if (mode.m_to_stand.how_much) std::printf(" %x", bits(*mode.m_to_stand.how_much)); else std::printf(" -");
                std::printf(" place");
                if (mode.m_to_stand.place) say(*mode.m_to_stand.place); else std::printf(" -");
                std::puts("");
            }
            std::printf("phase %d from", dive.m_phase), say(dive.m_from), std::printf(" to"), say(dive.m_to);
            std::printf(" hears %d\nturned", dive.m_moves.get() ? 1 : 0);
            if (entity.was_turned) say(entity.place.angles()); else std::printf(" -");
            std::printf(" along %d speed", now->gullugg.looks_along), say(moves->speed), std::printf(" real"), say(moves->real_speed), std::printf(" %x air %d\n", bits(moves->real_speed_length), moves->in_air);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
