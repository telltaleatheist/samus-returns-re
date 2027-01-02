// How a Gamma gets on along the ground, on the requests of tests/world/gamma_goes.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/gamma_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

enum Has { kNavigation, kTarget, kAnimation, kMovement, kCollider, kHerMovement, kHerCollider };
enum Flag { kClimbing, kTurns, kTurning, kFrozen, kReached, kSees, kHerInAir, kFloorBlocks, kRockBlocks, kAI };

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

struct Moves : CGammaMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Samus : CSamusMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Node : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

// What one Gamma has, and the level around it.
struct Creature {
    CCharClassGammaAIComponent settings;
    CGammaAIComponent ai;
    Moves moves;
    CAINavigationComponent navigation;
    LevelShapes level;
};

uint32_t flags = 0;
bool is(Flag what) { return flags >> what & 1; }
std::vector<int32_t> drawn;                          // what comes next of random numbers
const CEntity* she = nullptr;

void show(const char* name, std::initializer_list<float> all) {
    std::printf(" %s", name);
    for (const float each : all) std::printf(" %x", bits(each));
}

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return &who != she && ((is(kClimbing) && std::string(tag) == "Climbing") || (is(kTurns) && std::string(tag) == "Turn")); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t with, int32_t) { return std::printf("plays %s %u\n", name, with), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity &entity = *new CEntity, &hers = *new CEntity;                    // these stay to the end
    she = &hers;
    Samus& samus = *new Samus;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CAnimationComponent& animation = *new CAnimationComponent;
    animation.entity = model.entity = &entity, samus.entity = &hers;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action &turns = *new Action(1), &others = *new Action(1);
    turns.notes[1].emplace_back().kind = 0x93;
    node.m_tree = &tree, node.m_runs = true;
    tree.m_animated.push_back(&node);
    animation.m_tree = &tree;
    std::unique_ptr<Creature> now;
    std::unique_ptr<CGammaChaseTargetAction> chase;
    std::unique_ptr<CGammaFleeAction> flees;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "level") {
            const std::string hex = in.text();
            std::vector<uint8_t> walls(hex.size() / 2);
            for (size_t i = 0; i < walls.size(); ++i) walls[i] = uint8_t(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
            entity.ways = hers.ways = {};
            now = std::make_unique<Creature>();
            g_level_shapes = &now->level;
            if (!now->level.read_walls(walls)) return 1;
            Collider &floor = *now->level.m_walls.begin()[0].m_collider, &rock = *now->level.m_walls.begin()[2].m_collider;
            auto& polygons = dynamic_cast<PolygonsShape&>(*floor.m_shape);
            polygons.m_bounds_are_old = true;
            for (Polygon& each : polygons.m_polygons) each.m_bounds_are_old = true;
            const float x = in.real(), y = in.real();
            rock.m_place = place_and_scale({x, y, 0}, {1, 1, 1}), rock.m_bounds_are_old = true;
            now->level.m_space.add(floor), now->level.m_space.add(rock);
            now->level.m_space.m_tree_is_old = true;
            now->settings.set_defaults();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->navigation.pre_begin_play();
        } else {
            const bool is_chase = in.text() == "chase";
            auto& [settings, ai, moves, navigation, level] = *now;
            CBaseAction* const its = is_chase ? static_cast<CBaseAction*>(chase.get()) : flees.get();
            if (what == "new") {
                chase = std::make_unique<CGammaChaseTargetAction>(), flees = std::make_unique<CGammaFleeAction>();
                chase->m_entity = flees->m_entity = &entity;
            } else if (what == "is") {
                flees->m_way.x = in.real(), flees->m_way.y = in.real(), flees->m_way.z = in.real();
                flees->m_climbs = int32_t(in.next()), flees->m_most_climbs = int32_t(in.next());
            } else {
                const uint32_t has = in.next();
                const auto there = [has](Has one) { return bool(has >> one & 1); };
                flags = in.next();
                in.next();                           // how many numbers follow
                const float x = in.real(), y = in.real(), angle = in.real();
                model.m_floor = in.real();
                const float her_x = in.real(), her_y = in.real();
                samus.real_speed.x = in.real();
                settings.m_climbs_up_from = in.real(), settings.m_climbs_down_from = in.real(), settings.m_flees_most = in.real(), settings.m_thaws_for_fleeing = in.real();
                ai.m_thaws_in = in.real();
                settings.m_least_chase = in.real(), settings.m_most_chase = in.real();
                in.next();
                settings.m_flees_least_climbs = int32_t(in.next()), settings.m_flees_most_climbs = int32_t(in.next());
                drawn = {int32_t(in.next())};
                ai.m_path.m_closed = in.next();
                ai.m_path.m_points.clear();
                for (uint32_t left = in.next() / 2; left--;) {
                    const float at_x = in.real(), at_y = in.real();
                    ai.m_path.m_points.append({{at_x, at_y}, GroundPath::Of::kWall});
                }
                entity.ways[size_t(Way::kAINavigation)] = there(kNavigation) ? &navigation : nullptr;
                entity.ways[size_t(Way::kAnimation)] = there(kAnimation) ? &animation : nullptr;
                entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = there(kMovement) ? &moves : nullptr;
                entity.ways[size_t(Way::kModelUpdater)] = &model;
                entity.ways[size_t(Way::kAI)] = is(kAI) ? &ai : nullptr;
                moves.has(there(kCollider) ? level.m_walls.begin()[1].m_collider.get() : nullptr), moves.look = {1, 0, 0};
                game_entities().m_player = EntityHandle(there(kTarget) ? &hers : nullptr);
                hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = there(kHerMovement) ? &samus : nullptr;
                samus.has(there(kHerCollider) ? level.m_walls.begin()[3].m_collider.get() : nullptr), samus.in_air = is(kHerInAir);
                node.m_playing.m28 = is(kTurning) ? &turns : &others;
                entity.place = {}, hers.place = {};
                entity.place.put_at({x, y, 0}), entity.place.take_angles({0, angle, 0}), hers.place.put_at({her_x, her_y, 0});
                ai.m_is_frozen = is(kFrozen), ai.m_reached = is(kReached), ai.m_sees_target = is(kSees), ai.m_begins_to_thaw = false, ai.m_thaws_on_ground = true;
                ai.m_climb = CGammaAIComponent::Climb::kNothing;
                level.m_walls.begin()[0].m_collider->m_whose = is(kFloorBlocks) ? Whose::kBlocks : Whose::kLevels, level.m_walls.begin()[2].m_collider->m_whose = is(kRockBlocks) ? Whose::kBlocks : Whose::kLevels;
                NavigationOrder none;
                none.kind = NavigationOrder::Kind::kStand;
                navigation.order(none, true);
                if (what == "begin") its->begin();
                if (what == "run") {
                    const int how = int(its->run(1 / 30.0f));
                    std::printf("is %d\n", how);
                }
                if (what == "ends") its->ends(BehaviorStatus::kRunning);
                const auto& mode = dynamic_cast<const StandingMode&>(*navigation.mode());
                std::printf("goes");
                mode.m_order.look ? show("look", {mode.m_order.look->x, mode.m_order.look->y, mode.m_order.look->z}) : void(std::printf(" look -"));
                mode.m_order.how_much ? show("much", {*mode.m_order.how_much}) : void(std::printf(" much -"));
                const auto& place = mode.m_to_stand.place;
                place ? show("place", {place->x, place->y, place->z}) : void(std::printf(" place -"));
                std::printf("\nits %d %d %d %x drawn %zu\n", int(ai.m_climb), ai.m_begins_to_thaw, ai.m_thaws_on_ground, bits(ai.m_thaws_in), 1 - drawn.size());
            }
            std::printf("node");
            if (is_chase) {
                const auto& n = *chase;
                for (const float each : {n.m_how_much, n.m_look.x, n.m_look.y, n.m_look.z, n.m_goal.x, n.m_goal.y, n.m_goal.z, n.m_time}) std::printf(" %x", bits(each));
                std::printf(" %x %x %x\n", unsigned(n.m_does), bits(n.m_goes_least), bits(n.m_goes_most));
            } else {
                const auto& n = *flees;
                for (const float each : {n.m_from.x, n.m_from.y, n.m_from.z, n.m_way.x, n.m_way.y, n.m_way.z}) std::printf(" %x", bits(each));
                std::printf(" %d %d %d %d\n", n.m_goes_on, n.m_climbs, n.m_most_climbs, int(n.m_does));
            }
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
