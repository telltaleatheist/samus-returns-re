// The halzyn, on the requests of tests/world/halzyns.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_motion.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/halzyn_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }
std::set<std::string> tags;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() {
        std::string its;
        line >> its;
        return its == "-" ? "" : its;
    }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};
struct Moves : CEnemyMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Shake : CCameraFX {
    void start() override { std::printf("shakes '%s'", id.c_str()), std::printf(" %x %x %x\n", bits(direction.x), bits(direction.y), bits(direction.z)); }
};
struct Creature {                                    // the settings belong to it
    CCharClassHalzynAIComponent settings;
    Moves moves;
    CHalzynAIComponent ai;
    CAINavigationComponent navigation;
    CFrozenComponent ice;
    CAIAttackComponent attacks;
    CSamusMovement samus;
    CMorphBallMovement ball;
};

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

Action* action_of(ActionSet* set, const char* name, float seconds, const Vector3& way) {
    auto* const its = new Action(1);
    its->set = set, its->name = StringId(name), its->seconds = seconds, its->frames = 30, its->m04 = Action::kStays, its->events.resize(31);
    its->animations.add(StringId("Default"), {moving_by(way), StringId("")});
    set->actions.add(its->name, its);
    return its;
}

constexpr float kBefore = 99.0f;                     // where it was told to look before: an order that is all there is has it forget that

void begin_order(CAINavigationComponent& navigation) {
    auto& mode = dynamic_cast<StandingMode&>(const_cast<NavigationMode&>(*navigation.mode()));
    mode.m_order.look = Vector3{kBefore, 0, 0}, mode.m_to_stand.how_much.reset(), mode.m_to_stand.place.reset();
    navigation.m_has_order = false;
}

void say_order(CAINavigationComponent& navigation) {
    if (!navigation.m_has_order) return;
    const auto& mode = dynamic_cast<const StandingMode&>(*navigation.mode());
    std::printf("order 1 all %d look", !mode.m_order.look);
    if (mode.m_order.look && mode.m_order.look->x != kBefore) say(*mode.m_order.look); else std::printf(" -");
    std::printf(" much");
    if (mode.m_to_stand.how_much) std::printf(" %x", bits(*mode.m_to_stand.how_much)); else std::printf(" -");
    std::printf(" place");
    if (mode.m_to_stand.place) say(*mode.m_to_stand.place); else std::printf(" -");
    std::puts("");
}

void say_settings(const CCharClassHalzynStompAttack& its, const CHalzynStompAttack& stomp, const CHalzynAIComponent& ai, int place) {
    std::printf("'%s' '%s' '%s' '%s' %d %d %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), its.m_end.c_str(), its.m_stop.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause,
                its.m_reaches_target, int(its.m_target_is), int(its.m_sight), its.m_is_down);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance, its.m_reach,
                             its.m_estimated, its.m_most})
        std::printf(" %x", bits(each));
    std::printf("\npreset");
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
        std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
    std::printf("%u %u %d %d %d\n", its.m_presets.size(), ai.m_attacks.size(), ai.m_attacks.begin()[place] == &stomp, stomp.m_its == &its, stomp.m_its_own == &its);
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays '%s' bf800000 %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity &entity = *new CEntity, &hers = *new CEntity, &camera = *new CEntity;   // these stay to the end
    CAnimationComponent &animation = *new CAnimationComponent, &her_animation = *new CAnimationComponent;
    animation.entity = &entity, her_animation.entity = &hers;
    animation.m_tree = new AnimationTree(*new AnimationTreeFile{StringId("made up")});
    camera.ways[size_t(Way::kCamera)] = new CCameraComponent;
    game_entities().m_waiting.push_back(&camera);
    g_camera_presets.push_back(new Shake);
    g_camera_presets.back()->id = StringId("HALZYN_STOMP_SHAKE");
    LevelShapes& level = *new LevelShapes;           // nothing in it is in the way
    Scenario& scenario = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    scenario.m_paths.push_back({StringId("PATH"), {}});
    CCharClassEnemyMovement& walks = *new CCharClassEnemyMovement;
    CCollisionComponent& colliders = *new CCollisionComponent;
    colliders.m_rows.resize(2);
    for (ColliderRow& row : colliders.m_rows) row.m_collider = std::make_unique<Collider>();
    Collider &own_body = *new Collider, &hittable = *new Collider;
    own_body.m_bounds_are_old = hittable.m_bounds_are_old = false;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        const auto give = [](CEntity& to, Way way, CComponent* part) { to.ways[size_t(way)] = part; };
        const auto stomp = [&]() -> CHalzynStompAttack& { return words.next() ? now->ai.m_up : now->ai.m_down; };
        if (now) begin_order(now->navigation);
        if (what == "new") {
            entity.ways = {}, hers.ways = {}, tags.clear();
            now = std::make_unique<Creature>();
            CCharClassHalzynAIComponent& own = now->settings;
            own.set_defaults();
            for (float* const each : {&own.m_farthest_stomp, &own.m_reach, &own.m_estimated, &own.m_least_height}) *each = words.real();
            own.add_attacks();
            now->ai.take_settings(&own, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->ice)}) each->entity = &entity;
            now->samus.entity = now->ball.entity = &hers;
            now->navigation.pre_begin_play();
            now->navigation.order({.kind = NavigationOrder::Kind::kStand}, true);
            now->ai.m_down.m_entity = now->ai.m_up.m_entity = &entity;
            now->ai.m_preset = 0;
            now->ai.m_preset_paths.clear(), now->ai.m_preset_paths.append(List<String>()), now->ai.m_preset_paths.begin()[0].append(String("PATH"));
            now->moves.its = &walks;
            say_settings(own.m_down, now->ai.m_down, now->ai, 0), say_settings(own.m_up, now->ai.m_up, now->ai, 1);
            std::printf("ai %d %d %d\n", own.m_leaves_path, own.m_same_from_both_sides, int(own.m_follows));
        } else if (what == "around") {
            const uint32_t how = words.next();
            tags.clear();
            std::istringstream all(words.text());
            for (std::string each; std::getline(all, each, ',');) {
                for (char& c : each) if (c == '_') c = ' ';
                tags.insert(each);
            }
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector()), entity.place.take_angles(words.vector());
            give(entity, Way::kAI, &now->ai), give(entity, Way::kMovement, how & 1 ? &now->moves : nullptr), give(entity, Way::kEnemyMovement, &now->moves), give(entity, Way::kAnimation, &animation);
            give(entity, Way::kAINavigation, how & 4 ? &now->navigation : nullptr), give(entity, Way::kFrozen, &now->ice);
            CPlayerMovement& her_moves = how & 16 ? static_cast<CPlayerMovement&>(now->ball) : now->samus;
            give(hers, Way::kMovement, how & 128 ? nullptr : &her_moves), give(hers, Way::kPlayerMovement, how & 256 ? &her_moves : nullptr), give(hers, Way::kAnimation, &her_animation);
            her_moves.m_hittable = how & 512 ? &hittable : nullptr;
            now->ball.moves_as = how & 32 ? BallWay::kHolds : BallWay::kRolls;
            now->samus.m_grapple.m_as = how & 64 ? GrapplesAs::kHangs : GrapplesAs::kNone;
            her_moves.real_speed = words.vector();
            game_entities().m_player = EntityHandle(how & 8 ? &hers : nullptr);
            g_level_shapes = how & 2 ? &level : nullptr;
            now->ai.m_on_screen_for = 5, now->ai.m198 = 2, now->ai.m_since_impact = 5;
            const float half = words.real(), left = words.real(), right = words.real();
            own_body.m_bounds = {{-half, -1}, {half, 1}}, hittable.m_bounds = {{left, -10}, {right, 10}};
            now->moves.has(how & 1024 ? &own_body : nullptr);
        } else if (what == "path") {
            LevelPath& path = scenario.m_paths.front();
            path.lines.assign(words.next(), {});
            for (auto& each : path.lines) {
                each.resize(words.next());
                for (Vector3& at : each) at.x = words.real(), at.y = words.real();
            }
            game_entities().m_scenario = &scenario;
        } else if (what == "may") {
            CHalzynStompAttack& its = stomp();
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            std::printf("may %d\n", its.may_be_chosen(asked, 0));
        } else if (what == "past") {
            std::printf("past its end %d\n", now->ai.target_is_past_end());
        } else if (what == "estimate") {
            now->ai.m_seconds_before = words.real(), now->ai.m_up_before = words.real(), now->ai.m_up_a_second = words.real();
            const Vector3 there = words.vector(), speed = words.vector();
            std::printf("estimate %x\n", bits(now->ai.estimate(there, speed)));
        } else if (what == "begins" || what == "step") {
            CHalzynStompAttack& its = stomp();
            if (what == "begins") its.begins(); else its.step(0);
            say_order(now->navigation), std::printf("stomp"), say(its.m_from), std::printf(" back %d angles", its.m_goes_back), say(entity.place.angles()), std::puts("");
        } else if (what == "most") {
            now->settings.m_down.m_most = words.real(), now->settings.m_up.m_most = words.real();
        } else if (what == "met") {
            CHalzynStompAttack& its = stomp();
            Touch touch;
            touch.m_contact.m_normal.y = words.real();
            give(entity, Way::kAI, words.next() ? &now->ai : nullptr);
            its.met(entity, touch);
            give(entity, Way::kAI, &now->ai);
        } else if (what == "hit") {
            const uint32_t how = words.next();
            give(entity, Way::kCollision, how & 1 ? &colliders : nullptr);
            now->ice.m_state = how & 4 ? CFrozenComponent::State::kFrozen : CFrozenComponent::State::kNot;
            Hit hit;
            hit.m_kinds = words.next();
            colliders.m_rows[1].m_kind = StringId(words.text().c_str());
            hit.m_touched = how & 2 ? colliders.m_rows[1].m_collider.get() : nullptr;
            std::printf("ignores %d\n", now->settings.ignores(entity, hit));
            std::printf("struck %d\n", int(now->settings.struck(entity)));
            now->ice.m_state = CFrozenComponent::State::kNot;
        } else if (what == "acts") {
            const float seconds = words.real(), second = words.real();
            const uint32_t says = words.next();      // nothing of its speed, a number, or a whole one
            const float times = words.real();
            const Vector3 way = words.vector(), goes = words.vector();
            entity.place.take_angles(words.vector());
            give(entity, Way::kAnimation, &animation);
            auto& actions = *new ActionGroup(StringId("Default"));
            auto* const set = new ActionSet(StringId("FullBody"), 2, &actions);
            Action *const before = action_of(set, "attacktopinit", seconds, way), *const up = action_of(set, "attacktop", second, goes);
            actions.sets.add(set->name, set), animation.m_actions = &actions;
            float by = 1;
            if (says) {
                ActionCall& call = before->calls.emplace_back();
                call.name = StringId("Anim Speed"), call.whole = true;
                ActionCall::Span& span = call.spans.emplace_back();
                span.last = 30, span.arguments = std::make_unique<NamedValues>();
                if (says == 1) span.arguments->set(StringId("Speed Multiplier"), by = times);
                else span.arguments->set(StringId("Speed Multiplier"), int32_t(3)), by = 3;
            }
            const Matrix first = animation.motion(0, seconds / by, before, false, true, kMotionPlace), then = animation.motion(0, second, up, false, true, kMotionPlace);
            std::printf("%x %x %x %x %x %x\n", bits(first.rows[0][3]), bits(first.rows[1][3]), bits(first.rows[2][3]), bits(then.rows[0][3]), bits(then.rows[1][3]), bits(then.rows[2][3]));
            now->ai.pre_begin_play();
            std::printf("up %x %x %x\n", bits(now->ai.m_seconds_before), bits(now->ai.m_up_before), bits(now->ai.m_up_a_second));
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
