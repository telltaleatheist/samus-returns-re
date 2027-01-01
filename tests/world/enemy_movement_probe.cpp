// Movements of creatures on the requests of tests/world/enemy_movement.py, enemy_contacts.py, ground_walk.py, ground_steps.py and side_steps.py, which have the original's side. stdin: a command to a line; stdout: what was
// played, all that the movement keeps, where its entity is, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/world/action_asked.h"
#include "game/world/actor_actions.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/gullugg_ai.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/nav_mesh.h"
#include "game/world/player_movement.h"
#include "game/world/spawn_point.h"
#include "game/world/life_component.h"

using namespace msr;
using namespace msr::game;

namespace {
std::set<std::string> tags;
float factor = 1.0f;

struct Life : CCharacterLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};
struct Plain : CGulluggAIComponent {                 // of a creature that goes by its actions alone
    bool goes_by_motion_speed() const override { return false; }
};
struct Hears : StepListener {
    explicit Hears(int its) : number(its) {}
    void stepped(How how) override { std::printf("%d hears %d\n", number, int(how)); }
    int number;
} hears[] = {Hears(0), Hears(1)};
struct Player : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
bool shows_touches = false;                          // for enemy_contacts.py
bool shows_walk = false;                             // for ground_walk.py
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

void show(const char* what, const Touch& touch) {
    const Contact& its = touch.m_contact;
    std::printf("%s %s %x", what, touch.m_collider ? touch.m_collider->m_name.c_str() : "none", its.m_says);
    if (touch.m_collider) say(its.m_at), say(its.m_toward), say(its.m_normal), std::printf(" %x", bits(its.m_share));
    std::puts("");
}

std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> all;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) all.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return all;
}

CAIAttackComponent attack_part;                  // only hears what the creature runs into

void show(const GroundWalk& its, const CEnemyMovement& of, const CAIComponent& ai) {
    std::printf("walk %d %d %d %d %d %d lines", its.m_onward, int(its.m_ahead), int(its.m_behind), its.m_line, its.m_on_curve, its.m_goes_back);
    for (const float each : {its.m_at.x, its.m_at.y, its.m_radius, its.m_angle, its.m_least_angle, its.m_most_angle}) std::printf(" %x", bits(each));
    for (const GroundWalk::Line* const each : {&its.m_now, &its.m_next, &its.m_last}) std::printf(" %x %x %x %x", bits(each->from.x), bits(each->from.y), bits(each->to.x), bits(each->to.y));
    for (const Vector2* const each : {&its.m_way, &its.m_normal, &its.m_next_normal, &its.m_last_normal, &its.m_from}) std::printf(" %x %x", bits(each->x), bits(each->y));
    for (const float each : {its.m_cut_ahead, its.m_cut_behind, its.m_left, its.m_gone}) std::printf(" %x", bits(each));
    std::printf("\npath %d %d %d %x |", ai.m_path.m_closed, ai.m_path_is_old, of.looks_for_ground, bits(ai.m1B8));
    for (const GroundPath::Point& each : ai.m_path.m_points) std::printf(" %x %x %d", bits(each.at.x), bits(each.at.y), int(each.of));
    std::puts("");
}

void show(const CEnemyMovement& its, CEntity& entity, const CAIComponent& ai) {
    std::printf("numbers");
    for (const Vector3* const each : {&its.way, &its.last_way, &its.look, &its.last_look}) say(*each);
    std::printf(" %x %x", bits(its.how_much), bits(its.last_how_much));
    for (const Vector3* const each : {&its.origin, &its.origin_angles}) say(*each);
    std::printf(" %x %x", bits(its.through_creatures_seconds), bits(its.last_ground_height));
    say(its.real_speed);
    std::printf(" %x %x", bits(its.real_speed_length), bits(its.farthest));
    for (const Vector3* const each : {&its.speed, &its.more_speed}) say(*each);
    std::printf(" %x %x", bits(its.seconds_in_air), bits(its.seconds_on_ground));
    for (const Vector3* const each : {&its.added, &its.asked_way, &its.asked_look}) say(*each);
    std::printf(" %x %x %x %x %x", bits(its.asked_how_much), bits(its.since_turn), bits(its.seconds_flying), bits(its.seconds_not_flying), bits(its.push_seconds));
    const CInterpolationComponent& seen = *interpolation_of(entity);
    std::printf("\nflags %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d state %d turns %d %x\n", its.was_asked, its.m80, its.in_air, its.was_in_air, its.has_gravity, its.through_creatures, its.on_ground,
                its.was_on_ground, its.fall_has_no_end, its.has_ground_height, its.may_fall, its.shows, its.is_limited, its.walk.m_onward, its.takes_class_scale, its.shows_fall, int(its.state), int(seen.m_how_turned), bits(seen.m_turn_speed));
    if (const auto* const side = dynamic_cast<const CSideEnemyMovement*>(&its)) std::printf("side"), say(side->first_angles), std::puts("");
    ObjectPlace& at = entity.place;
    std::printf("at %x", at.m_known);
    say(at.place());
    if (at.m_known & ObjectPlace::kAngles) say(at.m_angles);
    if (at.m_known & ObjectPlace::kScale) say(at.m_scale);
    if (at.m_known & ObjectPlace::kMatrix)
        for (int row = 0; row < 3; ++row) say({at.m_matrix.rows[row][0], at.m_matrix.rows[row][1], at.m_matrix.rows[row][2]});
    std::printf(" %d %d again %d\n", entity.was_placed, entity.was_turned, ai.m49);
    if (shows_walk) show(its.walk, its, ai);
    if (shows_touches) show("kept", its.kept_touch), show("smart", its.smart_object), std::printf("turned %x met %d%d\n", ai.m810, attack_part.m_met, attack_part.m_met_wall);
}
}  // namespace

bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const ActionAsked& asked) {
    std::printf("plays '%s' %x %d %d %d\n", asked.name.c_str(), bits(asked.seconds), asked.keeps_seconds, asked.only_after, asked.frame);
    return !tags.contains("Refused");
}
const ActionCall::Span* msr::game::action_tag(const CEntity& entity, const char* tag) {
    static ActionCall::Span its;
    its.arguments = std::make_unique<NamedValues>();
    if (tags.contains("Factor")) its.arguments->set(name_hash("Factor"), factor);
    if (tags.contains("Names Other")) its.arguments->set(name_hash("Action"), "other");
    if (tags.contains("Keeps")) its.arguments->set(name_hash("Maintain Frame"), true);
    return action_has(entity, tag) ? &its : nullptr;
}
bool msr::game::names_action(NamedValues&, StringId* name) { return tags.contains("Names Other") && (*name = StringId("other"), true); }
// The rest of the file that those are of, so that it isn't linked.
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return tags.contains(std::string("Plays ") + name); }
bool msr::game::has_action(const CEntity&, const char*) { return tags.contains("Has A Turn"); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    GameClock clock;
    g_clock = &clock;
    GameObject game;
    g_game = &game;
    CCharClassAIComponent ai_settings;
    const AnimationTreeFile tree_file(StringId("none"));
    CCharClass actor_class;
    Life life;
    Collider floor;
    floor.m_shape = std::make_unique<CapsuleShape>();
    std::unique_ptr<CAnimationComponent> animation;
    std::unique_ptr<CCharClassEnemyMovement> settings;
    std::unique_ptr<CEntity> entity;
    std::unique_ptr<CAIComponent> ai;
    std::unique_ptr<CInterpolationComponent> seen;
    std::unique_ptr<CEnemyMovement> movement;
    std::unique_ptr<LevelShapes> level;              // these are for enemy_contacts.py
    std::unique_ptr<CCollisionComponent> body;
    std::unique_ptr<CAINavigationComponent> navigation;
    std::vector<ColliderRow> hers, edge;
    std::unique_ptr<NavMesh> mesh;                   // these are for ground_walk.py
    Collider plain;
    ActionGroup running_group{StringId("Default")};
    ActionSet running_set(StringId("FullBody"), 1, &running_group);
    Action running(1);
    running.set = &running_set;
    CAnimatedNode runs;
    runs.m_runs = true, runs.m_playing.m28 = &running;
    std::unique_ptr<ActionGroup> actions;            // for ground_steps.py
    CEntity player;
    Player her_movement;
    Life her_life;
    player.ways[size_t(Way::kLife)] = &her_life;
    player.ways[size_t(Way::kPlayerMovement)] = &her_movement;
    auto* const maker = new CEntity;                 // the lists' own
    CCharClassComponent maker_settings;
    maker_settings.name = StringId("SPAWNPOINT");
    maker->name = StringId("maker");
    CSpawnPointComponent* point = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        const auto name = [&words, &text] { words >> text; return StringId(text == "-" ? "" : text.c_str()); };
        CEnemyMovement* its = movement.get();
        if (what == "new") {
            if (entity) entity->actor_class = nullptr;   // the program's own, so nobody lets go of it
            movement.reset(), animation.reset();
            ai_settings.m_leaves_path = true;
            const uint32_t kind = next();
            movement.reset(kind == 0 ? new CEnemyMovement : kind == 1 ? new CSideEnemyMovement : new CGulluggMovement);
            its = movement.get();
            entity = std::make_unique<CEntity>();
            ai.reset(next() ? new CGulluggAIComponent : new Plain);
            ai_settings.m_follows = CCharClassAIComponent::Follows::kNothing;
            ai->take_settings(&ai_settings, false);
            ai->entity = entity.get();
            animation = std::make_unique<CAnimationComponent>();
            animation->entity = entity.get();
            animation->m_tree = new AnimationTree(tree_file);
            entity->ways[size_t(Way::kMovement)] = its, entity->ways[size_t(Way::kEnemyMovement)] = its, entity->ways[size_t(Way::kAI)] = ai.get();
            entity->ways[size_t(Way::kAIAttack)] = &attack_part;
            attack_part.m_met = attack_part.m_met_wall = false;
            entity->ways[size_t(Way::kAnimation)] = animation.get();
            seen = std::make_unique<CInterpolationComponent>();
            entity->ways[size_t(Way::kInterpolation)] = seen.get();
            entity->on = true;
            settings = std::make_unique<CCharClassEnemyMovement>();
            settings->motion_speed = real(), settings->friction = real(), settings->can_fall = next();
            settings->initial_state = CCharClassEnemyMovement::State(next());
            settings->flying_relax = name(), settings->flying_front = name(), settings->flying_back = name(), settings->flying_up = name(), settings->flying_down = name();
            settings->flying_blend = real(), settings->flying_up_from = real(), settings->flying_down_from = real();
            settings->turns_as_it_moves = next(), settings->least_speed_to_turn = real(), settings->full_speed_to_turn = real();
            settings->most_turn_y = real(), settings->usual_turn_y = real(), settings->most_turn_z = real(), settings->usual_turn_z = real();
            its->take_settings(settings.get(), false);
            its->entity = entity.get();
            tags.clear();
        } else if (what == "there") {            // how things are around it
            entity->on = next(), its->is_enabled = next(), entity->waits_for_group = next();
            entity->ways[size_t(Way::kAnimation)] = next() ? animation.get() : nullptr;
            entity->ways[size_t(Way::kAI)] = next() ? ai.get() : nullptr;
            const uint32_t state = next();
            entity->ways[size_t(Way::kLife)] = state ? &life : nullptr;
            life.m_state = CLifeComponent::State(state);
            factor = real(), entity->mC0 = real(), clock.m_delta = real(), actor_class.scale = real();
            entity->actor_class = &actor_class;
            tags.clear();
            while (words >> text) {
                for (char& c : text) c = c == '_' ? ' ' : c;
                tags.insert(text);
            }
            animation->m_tree->m_animated.clear();
            if (tags.contains("To Run")) {       // the one tag here that is asked of the action itself
                ActionCall& call = running.calls.emplace_back();
                call.name = StringId("To Run"), call.spans.resize(1), call.whole = true;
                call.spans[0].arguments = std::make_unique<NamedValues>();
                if (tags.contains("Keeps")) call.spans[0].arguments->set(name_hash("Maintain Frame"), true);
                if (running.calls.size() > 1) running.calls.pop_front();
                animation->m_tree->m_animated.push_back(&runs);
            }
        } else if (what == "poke") {
            its->in_air = next(), its->on_ground = next(), its->shows = static_cast<uint8_t>(next()), its->takes_class_scale = next(), its->has_ground_height = next(), its->may_fall = next();
            its->has_gravity = next(), its->shows_fall = next(), ai->m49 = false;
            if (auto* const side = dynamic_cast<CGulluggMovement*>(its)) side->looks_along = next();
            else next();
            its->speed = three(), its->way = three(), its->look = three(), its->how_much = real(), its->through_creatures_seconds = real(), its->real_speed_length = real();
            ai->m_speed_factor = real();
            const Vector3 place = three(), angles = three();
            entity->place.put_at(place);
            entity->place.take_angles(angles);
            its->ground.m_collider = next() ? Handle<Collider>(&floor) : Handle<Collider>();
            its->ground.m_contact.m_at.z = real();
        } else if (what == "turning") {
            animation->m_tree->m149 = next(), settings->has_flying_turn_speed = next(), settings->flying_turn_speed = real();
        } else if (what == "motion") {           // that an action left behind: a turn about y, and a way
            const float cosine = real(), sine = real();
            const Vector3 way = three();
            animation->m_motion = {{{cosine, 0, sine, way.x}, {0, 1, 0, way.y}, {-sine, 0, cosine, way.z}, {0, 0, 0, 1}}};
            animation->mA8 = 3;
        } else if (what == "push") {
            its->push = three(), its->push_leaves = three(), its->push_seconds = real();
        } else if (what == "faces") {            // who plays, there: it turns to her, by a navigation of its own
            CAINavigationComponent looks;
            looks.entity = entity.get(), looks.pre_begin_play();
            entity->ways[size_t(Way::kAINavigation)] = &looks;
            player.place.put_at({real(), real(), 0});
            game_entities().m_player = EntityHandle(&player);
            its->turn_to_player();
            entity->ways[size_t(Way::kAINavigation)] = nullptr, game_entities().m_player = EntityHandle();
            std::printf("ordered %d", looks.mode() ? int(looks.mode()->m_kind) : -1), say(looks.m_look), std::puts("");
            CSideEnemyMovement side;
            side.its = its->its, side.walk = its->walk, side.entity = entity.get();
            std::printf("stands"), say(its->angles_on_path()), say(side.angles_on_path()), std::puts("");
        } else if (what == "level") {
            if (entity) entity->ways[size_t(Way::kCollision)] = nullptr;
            if (movement) movement->kept_touch = movement->smart_object = {};
            level = std::make_unique<LevelShapes>(), g_level_shapes = level.get();
            words >> text;
            if (!level->read_walls(bytes_of(text))) return 1;
            for (ColliderRow& row : level->m_walls) level->m_space.add(*row.m_collider);
            level->m_space.sort();
            shows_touches = true;
            std::puts(".");
            std::fflush(stdout);
            continue;
        } else if (what == "shows_walk") {
            shows_walk = true;
            continue;
        } else if (what == "body") {             // its own colliders, how it meets them, and where it turns round
            words >> text;
            body = std::make_unique<CCollisionComponent>();
            read_colliders(bytes_of(text), false, body->m_rows);
            for (const ColliderRow& row : body->m_rows) row.m_collider->m_part = body.get(), row.m_collider->m_whose = Whose::kEntitys;
            body->entity = entity.get();
            entity->ways[size_t(Way::kCollision)] = body.get();
            settings->turn_180 = CCharClassEnemyMovement::Turn180(next()), settings->collision_rounds = static_cast<int32_t>(next());
            settings->stops_in_last_round = next(), settings->only_its_scenery = next(), settings->ground_tolerance = real();
            its->find_collider();
        } else if (what == "player") {           // whether there is one, whether she can be hurt, where she is, her size, and the box that can be hit
            const bool is = next();
            her_life.m_cannot_be_hurt = next(), her_life.m_not_hurt_for = real();
            player.place.put_at(three());
            player.mCC = three(), player.mD8 = real();
            words >> text;
            read_colliders(bytes_of(text), false, hers);
            her_movement.m_hittable = next() ? hers[0].m_collider.get() : nullptr;
            game_entities().m_player = is ? EntityHandle(&player) : EntityHandle();
        } else if (what == "within") {           // the point that made it, with a shape that it stays within, or without
            if (!point) {
                auto part = std::make_unique<CSpawnPointComponent>();
                point = part.get(), part->take_settings(&maker_settings, false), maker->add(std::move(part));
                game_entities().m_stepped.add(maker->name, maker);
            }
            entity->made_by = maker->name;
            if (point->m_edge) (void)point->m_edge->m_shape.release(), point->m_within.reset(), point->m_edge.reset();
            words >> text;
            if (text != "-") read_colliders(bytes_of(text), false, edge), point->stay_within(*edge[0].m_collider->m_shape);
        } else if (what == "mesh") {             // the level's polygons that creatures can go through
            words >> text;
            mesh = std::make_unique<NavMesh>(), g_nav_mesh = mesh.get(), shows_walk = true;
            if (!mesh->read(bytes_of(text), nullptr)) return 1;
            std::puts(".");
            std::fflush(stdout);
            continue;
        } else if (what == "walker") {           // what it walks along, whether by a path, and upright; its collider's half side and how high that is; its point's route
            ai_settings.m_follows = CCharClassAIComponent::Follows(next());
            settings->along_ground = next(), settings->on_two_legs = next();
            const float half = real();
            plain.m_shape = std::make_unique<BoxShape>(), plain.m_shape->m_place.rows[1][3] = real();
            plain.m_bounds = {{-half, -half}, {half, half}}, plain.m_bounds_are_old = false;
            its->m_usual = next() ? &plain : nullptr;
            point->m_route = name();
            ai->m_most_after = real(), ai->m_most_before = real();
        } else if (what == "walks") {            // on two legs, when it is turned, whether it may leave its path and how far, its seven actions, and those that there are
            settings->along_ground = true, settings->on_two_legs = next(), settings->turn_180 = CCharClassEnemyMovement::Turn180(next());
            ai_settings.m_leaves_path = next(), ai_settings.m_past_path = real();
            for (StringId* const each : {&settings->walking_relax, &settings->walking_front, &settings->walking_back, &settings->walking_front_begins, &settings->walking_back_begins,
                                         &settings->walking_front_ends, &settings->walking_back_ends})
                *each = name();
            actions = std::make_unique<ActionGroup>(StringId("Default"));
            auto* const whole = new ActionSet(StringId("FullBody"), 8, actions.get());
            while (words >> text) whole->actions.add(StringId(text.c_str()), new Action(1));
            actions->sets.add(whole->name, whole);
            animation->m_actions = actions.get();
        } else if (what == "stands") {           // on something, there
            its->kept_touch.m_collider = next() ? Handle<Collider>(&floor) : Handle<Collider>();
            its->kept_touch.m_contact.m_at = three(), its->kept_touch.m_contact.m_normal = three();
        } else if (what == "path") {             // of its AI: whether closed, how long each line is, the corners
            GroundPath& path = ai->m_path;
            path.clear();
            path.m_closed = next();
            for (uint32_t i = next(); i > 0; --i) path.m_lengths.append(real());
            for (uint32_t i = next(); i > 0; --i) {
                const float x = real(), y = real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "along") {            // which way it goes, how much of its line is left and gone, on which side it is, whether it keeps its path, the angle
            its->walk.m_goes_back = next(), its->walk.m_left = real(), its->walk.m_gone = real(), animation->m_place = next(), ai->m_keeps_path = next();
            its->walk.m_angle = real();
        } else if (what == "sided" || what == "side") {   // for side_steps.py: on which side it is, and its two actions; and which way it looks along its line
            if (what == "sided") animation->m_place = next(), settings->side_relax = name(), its->side_walk = settings->side_walk = name();   // which it takes as it goes over to that
            const Vector3 looks = ai->looks_along(*its);
            std::printf("side %d looks", animation->m_place), say(looks), std::puts("");
        } else if (what == "shows") {            // for side_steps.py: what it shows as it goes one way now, and went another
            its->way.x = real(), its->last_way.x = real(), its->how_much = real(), its->in_air = next();
            const ActionAsked asked = its->action_to_show();
            std::printf("shows '%s' %d side %d\n", asked.name.c_str(), its->shows, animation->m_place);
        } else if (what == "by") {               // the numbers of the polygons that its path goes by
            ai->m_path.m_polygons.clear();
            for (uint32_t i = next(); i > 0; --i) ai->m_path.m_polygons.append(static_cast<uint16_t>(next()));
        } else if (what == "changes") {          // that polygon closes or opens, and whether its AI hears of all
            ai_settings.m_hears_all_blocks = next();
            ai->polygon_changed(static_cast<uint16_t>(next()));
        } else if (what == "action_ends") {      // whoever wanted to know of its action's end is told
            const std::vector<ActionEndListener*> told = animation->m_ends_told;
            std::printf("told %zu\n", told.size());
            for (ActionEndListener* const each : told) each->action_ended(running);
        } else if (what == "find_path") {
            ai->find_path_along_ground();
        } else if (what == "take_path") {
            its->take_path(ai->m_path);
        } else if (what == "past") {
            if (its->walk.go_past_corner(ai->m_path, settings->on_two_legs)) its->way = {0, 0, 0};   // as whoever asks does
        } else if (what == "turn") {
            its->walk.turn_round(ai->m_path);
        } else if (what == "toward") {
            const float x = real(), y = real();
            its->walk.turn_toward(ai->m_path, {x, y});
        } else if (what == "angle") {
            its->walk.take_angle(settings->on_two_legs);
        } else if (what == "goal") {             // whether it has a navigation, which goes to that place
            navigation = next() ? std::make_unique<CAINavigationComponent>() : nullptr;
            entity->ways[size_t(Way::kAINavigation)] = navigation.get();
            if (navigation) navigation->entity = entity.get(), navigation->pre_begin_play(), const_cast<NavigationMode*>(navigation->mode())->m_place = three();
        } else if (what == "how") {              // what else counts: more speed, half of what falls, the tree's word on a turn, whether it is stopped, and limits
            its->m80 = next(), animation->m_tree->m149 = next(), its->is_limited = next(), its->added = three(), its->more_speed = three();
        } else if (what == "electric") {         // whether a blow with the Lightning Armor on pushed it, and from now on
            std::printf("electric %d\n.\n", its->pushed_by_electric_blow);
            its->pushed_by_electric_blow = next();
            std::fflush(stdout);
            continue;
        } else if (what == "pre_begin_play") {
            its->pre_begin_play();
        } else if (what == "begin_play") {
            its->begin_play();
        } else if (what == "renew") {
            its->renew();
        } else if (what == "put_away") {
            its->put_away();
        } else if (what == "air_changed") {
            its->air_changed();
        } else if (what == "step") {
            attack_part.m_met = attack_part.m_met_wall = false;
            its->take_step(real());
        } else if (what == "hears") {            // from now on, or no longer
            Hears& who = hears[next()];
            if (next()) its->tells(who);
            else its->no_longer_tells(who);
        } else if (what == "ask_to_go" || what == "ask_for") {
            const uint32_t given = next();
            const Vector3 way = three(), look = three();
            const float much = real();
            const Vector3* const to = given & 1 ? &way : nullptr;
            const Vector3* const to_look = given & 2 ? &look : nullptr;
            if (what == "ask_for") its->ask_for(to, to_look, given & 4 ? &much : nullptr);
            else its->ask_to_go(to, to_look, given & 4 ? &much : nullptr);
        } else if (what == "on_walls") {         // it begins as one that walks on walls
            ai_settings.m_follows = CCharClassAIComponent::Follows::kWalls;
            its->begin_play();
            ai_settings.m_follows = CCharClassAIComponent::Follows::kNothing;
            const GroundWalk& on = its->walk;
            std::printf("stands %x %x %x %x %d %d\n", bits(on.m_at.x), bits(on.m_at.y), bits(on.m_normal.x), bits(on.m_normal.y), on.m_on_curve, its->looks_for_ground);
        } else if (what == "calls") {            // "SetState", with what an actor file or a script gives it
            FunctionCall call;
            words >> text;
            call.arguments.write(text.c_str(), static_cast<uint32_t>(text.size()) + 1);
            call.arguments.move_to(0);
            call_function(*its, StringId("SetState"), call.arguments);
        }
        show(*its, *entity, *ai);
        std::puts(".");
        std::fflush(stdout);
    }
    if (entity) entity->actor_class = nullptr;
    if (point && point->m_edge) (void)point->m_edge->m_shape.release();
    game_entities().m_player = EntityHandle();
}
