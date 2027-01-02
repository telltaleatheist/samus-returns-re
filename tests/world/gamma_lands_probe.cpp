// The attacks with which a Gamma goes another way, on the requests of tests/world/gamma_lands.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/reflection/class.h"
#include "game/resource/graphics_resource.h"
#include "game/world/actor_actions.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"
#include "game/world/shared_animations.h"

using namespace msr;
using namespace msr::game;

namespace {

enum Has { kAnimation, kTree, kLevel, kMovement, kCollider, kShape, kNavigation, kPart, kTarget, kAI, kAction };
enum Which { kClimb = 11, kLanding = 12, kTakeoff = 13 };
constexpr const char* kActionName = "attacklandinginit";

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

// Its own function that only its step calls.
template <auto kFunction, class Named> struct Opened {
    friend auto function_of(Named) { return kFunction; }
};
struct Near { friend auto function_of(Near); };
template struct Opened<&CGammaLandingAttack::is_near_ground, Near>;

struct Moves : CGammaMovement {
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
    CGammaAttackComponent part;
    LevelShapes level;
    std::unique_ptr<Shape> shape;
};

const CEntity* she = nullptr;
bool hangs = false;

// An animation of 30 frames in which its first joint goes that far.
KeptAnimation* moving_by(const Vector3& way) {
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(30), file[4] = 1, file[5] = name_hash("DC_RootMotion");
    const float far[] = {way.x, way.y, way.z};
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, 0.0f, far[axis] / 30, far[axis] / 30, 30.0f, far[axis], far[axis] / 30, far[axis] / 30}) file.push_back(bits(value));
    }
    static std::vector<std::vector<uint32_t>> kept;  // these stay to the end
    kept.push_back(std::move(file));
    auto* const read = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = read;
    return made;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) { return &who == she && hangs && std::string(tag) == "Hang"; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), true; }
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
    CSamusMovement& samus = *new CSamusMovement;
    CMorphBallMovement& ball = *new CMorphBallMovement;
    CInterpolationComponent& eases = *new CInterpolationComponent;
    CAnimationComponent& animation = *new CAnimationComponent;
    animation.entity = eases.entity = &entity, samus.entity = ball.entity = &hers;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action& playing = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &playing;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    ActionGroup *with = nullptr, *without = nullptr;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "new") {
            const std::string hex = in.text();
            std::vector<uint8_t> walls(hex.size() / 2);
            for (size_t i = 0; i < walls.size(); ++i) walls[i] = uint8_t(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
            entity.ways = {};
            ball.kept_touch.m_collider = Handle<Collider>();
            now = std::make_unique<Creature>();
            if (!now->level.read_walls(walls)) return 1;
            Collider &floor = *now->level.m_walls.begin()[0].m_collider, &rock = *now->level.m_walls.begin()[2].m_collider;
            auto& polygons = dynamic_cast<PolygonsShape&>(*floor.m_shape);
            polygons.m_bounds_are_old = true;
            for (Polygon& each : polygons.m_polygons) each.m_bounds_are_old = true;
            const float x = in.real(), y = in.real();
            in.next();                               // its radius, which the file has
            rock.m_place = place_and_scale({x, y, 0}, {1, 1, 1}), rock.m_bounds_are_old = true;
            now->level.m_space.add(floor), now->level.m_space.add(rock);
            now->level.m_space.m_tree_is_old = true;
            now->settings.set_defaults();
            now->settings.add_attacks();
            for (CCharClassAttack* const each : {static_cast<CCharClassAttack*>(&now->settings.m_climb_attack), static_cast<CCharClassAttack*>(&now->settings.m_landing), static_cast<CCharClassAttack*>(&now->settings.m_takeoff)})
                each->m_action = StringId(kActionName);
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->part), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->ai.m_climb_attack.m_entity = now->ai.m_landing.m_entity = now->ai.m_takeoff.m_entity = &entity;
            const float along = in.real(), up = in.real(), ahead = in.real();
            for (ActionGroup** const each : {&with, &without}) {
                auto& actions = *new ActionGroup(StringId("Default"));
                auto* const set = new ActionSet(StringId("FullBody"), 1, &actions);
                auto* const lands = new Action(1);
                lands->set = set, lands->name = StringId(each == &with ? kActionName : "another"), lands->seconds = 1, lands->frames = 30, lands->m04 = Action::kStays;
                lands->events.resize(31);
                lands->animations.add(StringId("Default"), {moving_by({along, up, ahead}), StringId("")});
                set->actions.add(lands->name, lands), actions.sets.add(set->name, set);
                *each = &actions;
            }
            animation.m_tree = &tree, animation.m_actions = with;
            const Matrix moved = animation.motion(0, 1, animation.find_action(StringId("FullBody"), StringId(kActionName), false), false, true, kMotionPlace);
            std::printf("%x %x %x\n", bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
        } else {
            auto& [settings, ai, moves, navigation, part, level, shape] = *now;
            const uint32_t has = in.next();
            const auto is = [has](Has one) { return bool(has >> one & 1); };
            Collider& own = *level.m_walls.begin()[1].m_collider;
            if (own.m_shape) shape = std::move(own.m_shape);
            if (is(kShape)) own.m_shape = std::move(shape);
            entity.ways[size_t(Way::kAnimation)] = is(kAnimation) ? &animation : nullptr;
            animation.m_tree = is(kTree) ? &tree : nullptr, animation.m_actions = is(kAction) ? with : without;
            g_level_shapes = is(kLevel) ? &level : nullptr;
            entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = is(kMovement) ? &moves : nullptr;
            moves.has(is(kCollider) ? &own : nullptr);
            entity.ways[size_t(Way::kAINavigation)] = is(kNavigation) ? &navigation : nullptr;
            entity.ways[size_t(Way::kAIAttack)] = is(kPart) ? &part : nullptr;
            entity.ways[size_t(Way::kAI)] = is(kAI) ? &ai : nullptr;
            entity.ways[size_t(Way::kInterpolation)] = &eases;
            game_entities().m_player = EntityHandle(is(kTarget) ? &hers : nullptr);
            const float x = in.real(), y = in.real(), angle = in.real(), seen = in.real();
            entity.place = {}, hers.place = {};
            entity.place.put_at({x, y, 0}), entity.place.take_angles({0, angle, 0});
            entity.on = true, entity.waits_for_group = false;
            eases.is_enabled = true, eases.m_place = {x, y, 0}, eases.m_angles = {0, seen, 0};
            navigation.m_look = {in.real(), 0, 0};
            settings.m_landing.m_least_height = in.real(), settings.m_landing.m_ends_from = in.real();
            const float her_x = in.real(), her_y = in.real();
            hers.place.put_at({her_x, her_y, 0});
            ball.kept_touch.m_contact.m_normal = {0, in.real(), 0};
            ai.m_landing_in = in.real(), ai.m_takeoff_in = in.real(), ai.m_takeoff_at_last_in = in.real();
            const uint32_t which = in.next();
            CGammaAttack& attack = which == kClimb ? static_cast<CGammaAttack&>(ai.m_climb_attack) : which == kLanding ? static_cast<CGammaAttack&>(ai.m_landing) : ai.m_takeoff;
            ai.m_forced_attack = in.next() ? attack.m_its_gamma->m_name : StringId("");
            CCharClassAttack none;           // what all attacks ask for is asked by this one, which asks for nothing but that it may attack at all
            none.m_name = attack.m_its_gamma->m_name;
            attack.m_its = &none;
            ai.m1A0 = in.next(), ai.m1A4 = 0, ai.m_on_screen_for = 5;
            ai.m_wants_to_land = in.next(), ai.m_wants_to_take_off = in.next(), ai.m_target_over_floor = in.next(), ai.m_is_frozen = in.next();
            ai.m_climb = CGammaAIComponent::Climb(in.next());
            const uint32_t kind = in.next();
            hers.ways[size_t(Way::kSamusMovement)] = kind == 0 ? &samus : nullptr, hers.ways[size_t(Way::kMorphBallMovement)] = kind == 1 ? &ball : nullptr;
            ball.in_air = in.next(), ball.moves_as = BallWay(in.next());
            ball.kept_touch.m_collider = in.next() ? Handle<Collider>(level.m_walls.begin()[0].m_collider.get()) : Handle<Collider>();
            hangs = in.next();
            playing.name = StringId(in.next() ? kActionName : "another");
            ai.m_landing.m_lands = in.next();
            const auto moving = CEnemyMovement::State(in.next());
            moves.has_states = true, moves.state = moving;
            ai.m_protects_core = in.next(), ai.m_begins_to_thaw = in.next();
            ai.m_core_protected_for = 0, ai.m_frozen_left = 1;
            if (what == "may") {
                AttackAsked asked;
                asked.m_own = &entity, asked.m_done = &ai.m_done;
                std::printf("may %u %d\n", which, attack.may_be_chosen(asked, 0));
            } else if (what == "near") {
                float height = -7;
                const bool is_near = (ai.m_landing.*function_of(Near()))(&height);
                std::printf("near %u %d %x\n", which, is_near, bits(height));
            } else {
                if (what == "begins") attack.begins();
                else attack.step(1 / 30.0f);
                if (ai.m_frozen_left == 0) std::puts("thaws 1");
                else if (moves.state != moving) std::printf("over to %d\n", int(moves.state));
                std::printf("%s %u 0\n", what.c_str(), which);
            }
            std::printf("then %d %d %d %x %x %x %x %d\n", ai.m_wants_to_land, ai.m_wants_to_take_off, ai.m_protects_core, bits(ai.m_landing_in), bits(ai.m_takeoff_in), bits(ai.m_takeoff_at_last_in), unsigned(ai.m_climb), ai.m_landing.m_lands);
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
