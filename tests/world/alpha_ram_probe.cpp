// An Alpha's ram, on the requests of tests/world/alpha_ram.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/resource/model_file.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/aerial_ramming.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "seen_near.h"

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
    std::string text() { std::string its; return line >> its, its; }
};

Vector3 dropped{0, 0, 0};
struct Samus : CSamusMovement {
    Vector3 drop_from(const Vector3&, float, bool*, Touch*) override { return dropped; }
};
struct Ball : CMorphBallMovement {
    Vector3 drop_from(const Vector3&, float, bool*, Touch*) override { return dropped; }
};
struct Moves : CEnemyMovement {
    void has(Collider* one) { m_usual = one; }
};

// What one Alpha has, and the level around it; the settings belong to it.
struct Creature {
    CCharClassAlphaAIComponent settings;
    CAlphaAIComponent ai;
    CAINavigationComponent navigation;
    CAIAttackComponent part;
    CCharClassEnemyMovement moving_settings;
    Moves moves;
    Samus samus;
    Ball ball;
    LevelShapes level;
};

struct Shake : CCameraFX {
    void start() override { std::printf("shakes '%s'", id.c_str()), say(direction), std::puts(""); }
};

std::set<std::string> its_tags, her_tags, may_start;
const CEntity* she = nullptr;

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

template <class T> void say(const char* name, const std::optional<T>& what) {
    std::printf(" %s", name);
    if (!what) return void(std::printf(" -"));
    if constexpr (std::is_same_v<T, Vector3>) say(*what);
    else if constexpr (std::is_same_v<T, float>) std::printf(" %x", bits(*what));
    else if constexpr (std::is_enum_v<T>) std::printf(" %x", unsigned(*what));
    else std::printf(" 1");
}

bool triple;                                         // it is the triple ram's turn
CAerialRammingAttack& ram_of(CAlphaAIComponent& ai) { return triple ? static_cast<CAerialRammingAttack&>(ai.m_triple_ram) : ai.m_ram; }
CCharClassAerialRammingAttack& ram_of(CCharClassAlphaAIComponent& its) { return triple ? static_cast<CCharClassAerialRammingAttack&>(its.m_triple_ram) : its.m_ram; }

void show(Creature& of) {
    const CAerialRammingAttack& a = ram_of(of.ai);
    std::printf("state %d %d %d%d to", int(a.m_state), int(a.m_she), a.m_to_left, a.m_stopped), say(a.m_to), std::printf(" from"), say(a.m_from), std::printf(" much %x stopped", bits(a.m_how_much));
    say(a.m_stopped_at), std::printf(" for %x %x %x turns %x\nway ", bits(a.m_rams_for), bits(a.m_braked_for), bits(a.m_glided_for), bits(a.m_turns_with));
    const char* between = "";
    for (const auto& line : of.part.m_way.lines) {
        std::printf("%s", std::exchange(between, " / "));
        const char* space = "";
        for (const Vector3& at : line) std::printf("%s%x %x %x", std::exchange(space, " "), bits(at.x), bits(at.y), bits(at.z));
    }
    const NavigationMode& mode = *of.navigation.mode();
    std::printf("\ngoes %d", int(mode.m_kind));
    say("look", mode.m_order.look), say("much", mode.m_order.how_much), say("when", mode.m_order.when_there);
    if (const auto* const stands = dynamic_cast<const StandingMode*>(&mode)) say("stands", stands->m_to_stand.how_much), say("place", stands->m_to_stand.place);
    if (const auto* const follows = dynamic_cast<const FollowingMode*>(&mode)) {
        const PathOrder& its = follows->m_follow;
        say("follows", follows->wanted()), say("path", its.path), say("type", its.type), say("reached", its.reached_at), say("ahead", its.looks_ahead), say("change", its.change_a_second);
        say("up", its.looks_up), say("full", its.full_look_up_at), say("most", its.most_look_up);
        if (its.path && *its.path != &of.part.m_way) std::printf(" which isn't its own");
    }
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& of, const char* tag) { return (&of == she ? her_tags : its_tags).contains(tag); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) {
    std::printf("starts '%s' bf800000 %x %d\n", name, flags, frame);
    return may_start.contains(name);
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    CInterpolationComponent seen;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity& entity = *new CEntity;                  // these stay to the end
    CEntity& hers = *new CEntity;
    she = &hers;
    CAnimationComponent &animation = *new CAnimationComponent, &her_animation = *new CAnimationComponent;
    animation.entity = &entity, her_animation.entity = &hers;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CCollisionComponent &her_part = *new CCollisionComponent, &others_part = *new CCollisionComponent;
    others_part.entity = new CEntity;
    model.entity = her_part.entity = &hers;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree& tree = *new AnimationTree(no_file);
    Node& node = *new Node;
    Action& playing = *new Action(1);
    node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &playing;
    tree.m_animated.push_back(&node);
    auto whole = std::make_unique<AnimationTree::Named>();
    whole->nodes.push_back(&node), whole->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole));
    animation.m_tree = &tree;
    CEntity& camera = *new CEntity;
    camera.ways[size_t(Way::kCamera)] = new CCameraComponent;
    game_entities().m_waiting.push_back(&camera);
    g_camera_presets.push_back(new Shake);
    g_camera_presets.back()->id = StringId("a shake");
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        bool shows = false;
        if (what == "new") {
            triple = words.next();
            const std::string hex = words.text();
            std::vector<uint8_t> walls(hex.size() / 2);
            for (size_t i = 0; i < walls.size(); ++i) walls[i] = uint8_t(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
            entity.ways = hers.ways = {};
            now = std::make_unique<Creature>();
            g_level_shapes = &now->level;
            if (!now->level.read_walls(walls)) return 1;
            for (int i = 0; i < 2; ++i) now->level.m_space.add(*now->level.m_walls.begin()[i].m_collider);
            auto& polygons = dynamic_cast<PolygonsShape&>(*now->level.m_walls.begin()[0].m_collider->m_shape);
            polygons.m_bounds_are_old = true;
            for (Polygon& each : polygons.m_polygons) each.m_bounds_are_old = true;
            now->level.m_walls.begin()[1].m_collider->m_part = &her_part;
            now->level.m_walls.begin()[3].m_collider->m_part = &others_part;
            now->level.m_space.add(*now->level.m_walls.begin()[3].m_collider);
            now->moves.has(now->level.m_walls.begin()[2].m_collider.get());
            now->moves.its = &now->moving_settings, now->moves.settings = &now->moving_settings;
            now->moving_settings.flying_relax = StringId("relaxes");
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->part), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->samus.entity = now->ball.entity = &hers;
            now->navigation.pre_begin_play();
            now->ai.m_ram.m_entity = now->ai.m_triple_ram.m_entity = &entity;
            entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves, entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAIAttack)] = &now->part;
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation, entity.ways[size_t(Way::kAnimation)] = &animation;
            hers.ways[size_t(Way::kAnimation)] = &her_animation, hers.ways[size_t(Way::kModelUpdater)] = &model;
            auto& actions = *new ActionGroup(StringId("Default"));
            auto* const set = new ActionSet(StringId("FullBody"), 1, &actions);
            auto* const warns = new Action(1);
            warns->set = set, warns->name = StringId(triple ? "attacktripleaerialramminginit" : "attackaerialramminginit"), warns->seconds = 1, warns->frames = 30, warns->m04 = Action::kStays;
            warns->events.resize(31);
            warns->animations.add(StringId("Default"), {moving_by(words.vector()), StringId("")});
            set->actions.add(warns->name, warns), actions.sets.add(set->name, set);
            animation.m_actions = &actions;
            const Matrix moved = animation.motion(0, 1, warns, false, true, kMotionPlace);
            std::printf("%x %x %x\n", bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
        } else if (what == "settings") {
            now->settings.m_type = CCharClassAlphaAIComponent::Type(words.next());
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            now->ai.entity = &entity;
            const CCharClassAerialRammingAttack& its = ram_of(now->settings);
            for (const StringId* const each : {&its.m_name, &its.m_action, &its.m_turn, &its.m_end, &its.m_impact, &its.m_shake, &its.m_crazy_end, &its.m_loop_end}) std::printf("'%s' ", each->c_str());
            std::printf("%d %d\nnumbers", int(its.m_flying), its.m_on_screen);
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance,
                                     its.m_least_above, its.m_most_above, its.m_least_aside, its.m_most_aside, its.m_brakes_for, its.m_warns_look.x, its.m_warns_look.y, its.m_warns_look.z, its.m_speed, its.m_speeds_up,
                                     its.m_glides, its.m_glides_for, its.m_ends_after, its.m_ends_after_impact, its.m_ground_within, its.m_bounce.x, its.m_bounce.y, its.m_bounce.z, its.m_near})
                std::printf(" %x", bits(each));
            std::puts("");
            for (uint32_t i = 0; i < its.m_presets.size(); ++i) {
                const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(int32_t(i)));
                std::printf("preset");
                for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                    std::printf(" %x", bits(each));
                std::printf(" %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, int(preset.m_player_is));
            }
        } else if (what == "numbers") {
            CCharClassAerialRammingAttack& its = ram_of(now->settings);
            now->moving_settings.motion_speed = words.real();
            now->settings.m_ram_wall_distance = words.real(), now->settings.m_ram_slope_distance = words.real();
            for (float* const each : {&its.m_least_above, &its.m_most_above, &its.m_least_aside, &its.m_most_aside, &its.m_glides_for, &its.m_ends_after, &its.m_ends_after_impact, &its.m_ground_within, &its.m_bounce.x,
                                      &its.m_bounce.y})
                *each = words.real();
            its.m_turn = StringId(!words.next() ? "" : triple ? "attacktripleaerialrammingturn" : "attackaerialrammingturn");
            its.m_shake = StringId(words.next() ? "a shake" : "");
        } else if (what == "around") {
            const uint32_t how = words.next(), edge = words.next();
            const float turn = words.real(), share = words.real();
            model.m_floor = words.real(), now->samus.space_jump_seconds = words.real();
            const Vector3 here = words.vector(), her = words.vector(), foot = words.vector(), normal = words.vector(), speed = words.vector();
            dropped = words.vector();
            const auto tags = [&](std::set<std::string>& into, int bit, std::initializer_list<const char*> names) {
                into.clear();
                for (const char* const name : names)
                    if (how >> bit++ & 1) into.insert(name);
            };
            tags(its_tags, 1, {"Turn", "Attack"}), tags(her_tags, 3, {"Hang", "Grapple"}), triple ? tags(may_start, 6, {"attacktripleaerialrammingend", "attacktripleaerialrammingimpact", "relaxes"}) : tags(may_start, 6, {"attackaerialrammingend", "attackaerialrammingimpact", "relaxes"});
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            playing.name = StringId(how >> 5 & 1 ? "crazy" : "other");
            const bool is_ball = how >> 9 & 1;
            CPlayerMovement& plays = is_ball ? static_cast<CPlayerMovement&>(now->ball) : now->samus;
            hers.ways[size_t(Way::kMovement)] = &plays;
            hers.ways[size_t(Way::kSamusMovement)] = is_ball ? nullptr : &now->samus, hers.ways[size_t(Way::kMorphBallMovement)] = is_ball ? &now->ball : nullptr;
            plays.in_air = how >> 10 & 1;
            Collider* const wall = now->level.m_walls.begin()[0].m_collider.get();
            plays.kept_touch.m_collider = how >> 11 & 1 ? Handle<Collider>(wall) : Handle<Collider>();
            plays.kept_touch.m_edge = edge, plays.kept_touch.m_contact.m_at = foot, plays.kept_touch.m_contact.m_normal = normal;
            now->ai.m_target_inside = how >> 12 & 1;
            entity.place = {}, hers.place = {};
            entity.place.put_at(here), hers.place.put_at(her);
            entity.place.take_angles({0, turn, 0});
            put_seen_near(entity, seen);
            entity.was_turned = false;
            now->moves.real_speed = speed, now->moves.real_speed_length = share, now->moves.speed = {0, 0, 0}, now->moves.in_air = true;
            const auto move = [&](int which, const Vector3& to) {
                Collider& its = *now->level.m_walls.begin()[which].m_collider;
                its.m_place = place_and_scale({to.x, to.y, 0}, {1, 1, 1}), its.m_bounds_are_old = true;
            };
            move(1, her), move(2, here);
            now->level.m_space.m_tree_is_old = true;
        } else if (what == "another") {
            Collider& its = *now->level.m_walls.begin()[3].m_collider;
            const float x = words.real(), y = words.real();
            its.m_place = place_and_scale({x, y, 0}, {1, 1, 1}), its.m_bounds_are_old = true, now->level.m_space.m_tree_is_old = true;
        } else if (what == "layers") {
            ArenaLayers& its = now->ai.m_layers;
            its.m_shapes.clear();
            for (uint32_t left = words.next(); left--;) its.m_shapes.append(nullptr);
            now->ai.m_mines_if_hanging = words.next(), its.m_here_for = words.real();
            for (int32_t* const each : {&its.m_next, &its.m_now, &its.m_own, &its.m_hers}) *each = int32_t(words.next());
        } else if (what == "she") {
            std::printf("she %d\n", int(now->ai.m_she = now->ai.where_she_is()));
        } else if (what == "may") {
            const CCharClassAttack none;             // that all attacks ask for is asked in vain
            now->ai.m_on_screen_for = 5;
            ram_of(now->ai).m_its = &none;
            std::printf("may %d\n", ram_of(now->ai).may_be_chosen({.m_own = &entity, .m_done = &now->ai.m_done}, 0));
            ram_of(now->ai).m_its = &ram_of(now->settings);
        } else if (what == "action") {
            std::printf("action '%s'\n", ram_of(now->ai).action(entity).c_str());
        } else {
            CAerialRammingAttack& ram = ram_of(now->ai);
            shows = true;
            if (what == "begins") ram.begins();
            if (what == "goes") ram.event_148();
            if (what == "step") ram.step(words.real());
            if (what == "ends") ram.ends();
            if (what == "met") {
                Touch touch;
                touch.m_contact.m_toward = words.vector(), touch.m_contact.m_normal = words.vector();
                now->ball.moves_as = BallWay::kHolds, now->ball.no_hold_seconds = 0, now->ball.holds_what_is_new = true;
                ram.met(entity, touch);
                std::printf("ball %d %x %d\n", int(now->ball.moves_as), bits(now->ball.no_hold_seconds), now->ball.holds_what_is_new);
                now->ball.moves_as = BallWay::kRolls;
            }
            if (what == "past") ram.past_her(entity);
            if (what == "again") ram.event_142();
            if (triple && (what == "begins" || what == "goes" || what == "past" || what == "again")) std::printf("rams %d\n", now->ai.m_triple_ram.m_rams);
        }
        if (shows) {
            show(*now);
            std::printf("\nturned");
            if (entity.was_turned) say(entity.place.angles()); else std::printf(" -");
            std::printf(" speed"), say(now->moves.speed), std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
