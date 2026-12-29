// Samus pulls at what the Grapple Beam holds, hangs or swings from it, on the requests of tests/world/samus_pulls.py, samus_hangs_at_points.py and samus_swings.py, which have the original's side. stdin: a command to a line; stdout: what was started and told, how she, her beam and the point
// are after it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/math/vector2.h"
#include "game/reflection/class.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/combat/guns.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

enum Tag : uint32_t { kGrapples = 1, kSpins = 2, kNotPulled = 4, kSmallest = 8, kCrouches = 16, kRuns = 32, kKeepsPush = 64, kNoSpin = 128 };
uint32_t tags = 0;                                   // what her action says, and the point's
const CEntity* point_entity = nullptr;
ActionCall::Span span;
bool hangs = false, swings = false;                  // the point is one to hang or swing from; to swing from
std::string action;                                  // of hers
bool names_end = false, names_push = false;          // the action says what comes after it, and with a push
std::string out;

void add(uint32_t value) {
    char text[12];
    std::snprintf(text, sizeof text, " %x", value);
    out += text;
}
void add(float value) { add(std::bit_cast<uint32_t>(value)); }
void add(const Vector3& of) { add(of.x), add(of.y), add(of.z); }
void add(const Matrix& of) {
    for (int i = 0; i < 3; ++i)
        for (const float each : of.rows[i]) add(each);
}

struct Told : EffectObject {                         // an effect that is only on or off
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    void end_after_last() override { m_ended |= m_on; }
    bool m_ended = false;
};
struct Node : CAnimatedNode {                        // says what is started
    void play(float seconds, const Action& action, uint32_t flags) override { out += std::string("plays ") + action.name.c_str(), add(seconds), add(flags), out += "\n", ::action = action.name.c_str(), m_playing.m28 = nullptr, m_playing.m14 = 1, m_tree->m144 = this; }   // so what is kept of a motion stays
};

constexpr const char* kActions[] = {"relaxshot", "grapplerelaxwide", "grappledragwide", "relax", "grapplerelaxwideturn", "relaxshot2drag", "fall", "another drag", "an event's",
                                      "grappleinit", "grapplehanginit", "grapplehanginitshort", "grapplehang",
                                      "grappleupinit", "grappleloopend", "grappleturn", "grappleendforward", "grapplerelax", "grapplestartforward", "grapplebackward", "grappleforward2backward", "grapplebackward2forward",
                                      "grappleforward", "grapplebrake", "grappleinstantimpulse", "spinjumpinit", "relaxanalogwide", "crouchanalogwide", "fallanalog", "relaxanalogwideinvert", "crouchanalogwideinvert", "fallanaloginvert", "grapple2fall"};

struct Her {
    CEntity entity, actor, point_of;
    CSamusMovement moves;
    CInputComponent input;
    CAimComponent aim;
    CCharClassAimComponent aim_says;
    CAnimationComponent plays;
    CSamusGunComponent guns;
    CFXComponent effects, its_effects, dusts;
    CCollisionComponent body, own_body;
    Collider marked;
    CCharClassGrapplePointComponent says;
    CGrapplePointComponent point;
    CCharClassComponent beam_says;
    std::unique_ptr<HeldEffect> dust = std::make_unique<HeldEffect>(std::make_unique<Told>(), HeldEffect::kOfParticles | kNoPass);
    AnimationTreeFile::Part part;
    ActionGroup group{StringId("Default")};
    std::vector<Action*> actions;                    // the group's
    ActionSet* set = nullptr;                        // knows the last of them only if she swings
    Collider wall;
    std::unique_ptr<LevelShapes> level;
    AnimationTree::Named& whole = *new AnimationTree::Named;   // these three stay to the end
    Node& node = *new Node;
    std::unique_ptr<CGrappleBeamComponent> beam = std::make_unique<CGrappleBeamComponent>();
    CGrappleBeamGun* gun = nullptr;

    Her() {
        const auto way = [](CEntity& of, Way which, CComponent& part) { of.ways[size_t(which)] = &part, part.entity = &of; };
        way(entity, Way::kMovement, moves), way(entity, Way::kSamusMovement, moves), way(entity, Way::kInput, input), way(entity, Way::kAim, aim), way(entity, Way::kAnimation, plays);
        way(entity, Way::kGun, guns), way(entity, Way::kFX, effects), way(actor, Way::kFX, its_effects), way(point_of, Way::kFX, dusts), way(point_of, Way::kCollision, body);
        aim.settings = &aim_says;
        static const AnimationTreeFile no_file{StringId("made up")};
        plays.m_tree = new AnimationTree(no_file);
        plays.m_tree->m_entity = &entity;
        plays.m_actions = &group;
        plays.m_default = StringId("relax");
        part.name = whole.name = StringId("FullBody");
        node.m_part = &part, node.m_tree = plays.m_tree, node.m_runs = true, node.m_playing.m30 = &node;
        whole.nodes.push_back(&node);
        plays.m_tree->m_named.emplace_back(&whole);
        plays.m_tree->m_animated.push_back(&node);
        set = new ActionSet(part.name, int32_t(std::size(kActions)), &group);
        for (const char* const name : kActions) {
            Action& one = *actions.emplace_back(new Action(1));
            one.name = StringId(name), one.m14 = 0.75f, one.seconds = 10.0f / float(actions.size()), one.frames = 300, one.flags = actions.size() <= 13 || actions.size() % 2 ? Action::kTurnsIt : 0, one.set = set;
            if (actions.size() <= 13) set->actions.add(one.name, &one);
        }
        group.sets.add(part.name, set);
        dust->m_object.m_on = false;
        dusts.m_kept.push_back({.m_effect = dust.get(), .m_name = StringId("dust")});
        for (CEntity* const each : {&entity, &actor, &point_of}) each->on = true, each->waits_for_group = false;
        guns.m_groups.resize(1);
        auto its = std::make_unique<CGrappleBeamGun>();
        gun = its.get(), guns.m_groups[0].push_back(std::move(its));
        gun->m_name = StringId("grapplebeam"), gun->m_entity = &entity, guns.m_gun = gun;
        beam_says.name = StringId("MOVEMENT"), beam->settings = &beam_says, beam->entity = &actor, actor.parts.append(beam.get());
        beam->m_samus = EntityHandle(&entity), beam->m_gun = gun, gun->m_beam = EntityHandle(&actor);
        says.name = StringId("GRAPPLEPOINT"), point.settings = &says, point.entity = &point_of;
        point_of.parts.append(&point);
        beam->pre_begin_play();
        point_entity = &point_of;
        moves.lets_go_seconds = 1000;                // she takes hold of no edge
    }
    ~Her() {
        g_level_shapes = nullptr;
        gun->m_beam = {};
        actor.parts.remove_at(0), point_of.parts.remove_at(0);
        dusts.m_kept.clear(), guns.m_gun = nullptr;
        plays.m_tree->m_named[0].release(), plays.m_tree->m_named.clear(), plays.m_tree->m_animated.clear();
        plays.m_actions = nullptr;
    }
};

}  // namespace

// In place of src/game/world/action_tags.cpp.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity& entity, const char* tag) { return action_has(entity, tag) ? &span : nullptr; }
bool action_has(const CEntity& entity, const char* tag) {
    const std::string name = tag;
    if (&entity == point_entity) return name == "Ignore Grapple Pull" && tags & kNotPulled;
    return (name == "Grapple" && tags & kGrapples) || (name == "Spin Jump" && tags & kSpins) || (name == "Need Smallest Hittable" && tags & kSmallest) || (name == "Crouch" && tags & kCrouches) || (name == "Run" && tags & kRuns) ||
           (name == "Ignore Stop Grapple Impulse" && tags & kKeepsPush) || (name == "Ignore SpinJump" && tags & kNoSpin);
}
bool has_action(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char* name) { return swings && action == name; }
bool action_goes_on(const CEntity&, const StringId&) { return false; }
bool start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues& arguments, StringId* name) {
    String text;
    if (!arguments.get(name_hash("Action"), &text)) return false;
    *name = StringId(text.c_str());
    return true;
}
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::construct_at(&g_game->m_board);
    std::unique_ptr<Her> her;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { Vector3 its; return its.x = real(), its.y = real(), its.z = real(), its; };
        out.clear();
        if (what == "new") {
            her.reset(), her = std::make_unique<Her>();
            her->says.m_kind = GrappleKind(next());
            her->says.m_drag_action = next() ? StringId("another drag") : StringId("");
            her->point.m_used = int32_t(next());
            her->point_of.place.put_at(three());
            float wide = 50;
            swings = her->says.m_kind == GrappleKind::kSwing;
            if (hangs = swings || her->says.m_kind == GrappleKind::kHang) her->point_of.place.take_angles(three()), wide = real();
            for (const char* const name : {"GrapplePoint", hangs && wide > 0 ? "HangPoint" : "CollisionHitLeft", "CollisionHitRight"}) {
                ColliderRow row;
                row.m_collider = std::make_unique<Collider>();
                Collider& one = *row.m_collider;
                one.m_name = row.m_name = StringId(name);
                auto box = std::make_unique<BoxShape>();
                box->m_least = {-wide, -50}, box->m_most = {wide, 50}, one.m_shape = std::move(box);
                one.m_place = place_and_scale(three(), {1, 1, 1});
                one.m_part = &her->body, row.m_goes_along = false;
                her->body.m_rows.push_back(std::move(row));
            }
            if (swings) {                            // a wall that may be in the way
                for (size_t i = 13; i < her->actions.size(); ++i) her->set->actions.add(her->actions[i]->name, her->actions[i]);
                her->level = std::make_unique<LevelShapes>(), g_level_shapes = her->level.get();
                auto box = std::make_unique<BoxShape>();
                box->m_least = {-25, -25}, box->m_most = {25, 25}, her->wall.m_shape = std::move(box), her->wall.m8A = true;
                her->wall.m_place = place_and_scale(three(), {1, 1, 1});
                her->level->m_space.add(her->wall), her->level->m_space.sort();
            }
            continue;
        }
        CGrappleBeamComponent& beam = *her->beam;
        StepFrame frame;
        if (what == "holds") {                       // the beam has just taken hold
            beam.m_state = CGrappleBeamComponent::State::kHolds, beam.m_length = beam.m_seen_length = real();
            beam.m_held = ObjectRef(&her->point), her->point.m_holder = ObjectRef(&beam);
            continue;
        }
        if (what == "drops") {
            beam.m_state = CGrappleBeamComponent::State::kComesBack, her->point.m_holder.clear(), beam.m_held.clear();
            continue;
        }
        if (what == "step") {
            frame.seconds = hangs ? real() : 1.0f / 30, frame.turn = scale_matrix(2, 2, 2);
            const Vector3 at = three(), angles = three();
            for (ObjectPlace* const each : {&her->entity.place, &frame.from, &frame.to}) each->put_at(at), each->take_angles(angles);
            frame.to.put_at(three());
            her->input.m_x = real(), her->input.m_y = real();
            her->moves.speed = three();
            her->moves.on_ground = next(), her->moves.in_air = next(), her->aim.m_holds = next();
            tags = next();
            const uint32_t stage = next();
            span.arguments = std::make_unique<NamedValues>();
            if (names_end) span.arguments->set(name_hash("SwingEndAnim"), "grapplestartforward");
            if (names_push) span.arguments->set(name_hash("SwingAccelImpulseAnim"), "grapplebackward");
            if (stage != 9) span.arguments->set(StringId("PullStage"), int32_t(stage));
            her->node.m_playing.m28 = her->actions[next()], action = her->node.m_playing.m28->name.c_str();
            her->moves.step_state(frame);
        } else if (what == "dies") {
            her->moves.dies();
        } else if (what == "lives") {
            her->moves.lives_again();
        } else if (what == "tuned") {
            auto& its = CTunableSamusGrappleMovementState::s_tunable;
            for (float* const each : {&its.init_hang_distance, &its.going_to_grapple_min_speed, &its.going_to_grapple_max_speed, &its.going_to_hang_accel, &its.going_to_hang_perpendicular_friction, &its.hang_arrive_desired_time,
                                      &its.to_grapple_perpendicular_friction_interp_speed, &its.to_grapple_target_distance_interp_speed, &its.direction_max_speed_interp_speed}) *each = real();
        } else if (what == "numbers") {
            auto& its = CTunableSamusGrappleMovementState::s_tunable;
            for (float* const each : {&its.swing_short_distance, &its.swing_long_distance, &its.going_to_grapple_max_speed, &its.going_to_swing_accel, &its.going_to_swing_perpendicular_friction, &its.swing_arrive_desired_time,
                                      &its.swing_progressive_impulse_accel, &its.swing_progressive_max_time, &its.swing_max_angle_cos, &its.swing_short_perpendicular_friction, &its.swing_long_perpendicular_friction,
                                      &its.swing_long_perpendicular_friction_impulse, &its.swing_long_perpendicular_friction_impulse_braking, &its.swing_direction_max_speed, &its.swing_direction_accel, &its.swing_yaw_speed,
                                      &its.swing_input_desired_distance_time, &its.swing_exit_impulse_min_speed_x, &its.swing_exit_impulse_max_speed_x, &its.swing_exit_impulse_min_velocity_y, &its.gravity_multiplier}) *each = real();
            its.swing_play_animations = next();
        } else if (what == "plays") {                // the action before, how far the one at play is, whether it turns her, what it names, and how she aims
            her->node.m_playing.m2C = her->actions[next()], her->node.m_playing.m14 = int32_t(next()), her->node.m_playing.m10 = real();
            her->plays.m_tree->m149 = next(), her->plays.m_tree->m144 = &her->node;
            names_end = next(), names_push = next(), her->aim.m_free_angle = real();
        } else if (what == "hits") {                 // something in her way
            Touch touch;
            touch.m_contact.m_toward = {real(), 0, 0}, touch.m_contact.m_normal = {0, 1, 0};
            const MoveOptions options;
            const Motion motion;
            const MoveStep step;
            MoveState state;
            if (her->moves.m_moves_as == MovesAs::kGrapples && her->moves.swings_by_grapple()) her->moves.touched(touch, {{}, options, motion, step, state}), out += "goes on to touch 1\n";
        } else if (what == "ground") {               // it is met at the end of a round
            CSamusMovement& moves = her->moves;
            const MoveOptions options;
            const Motion motion;
            const MoveStep step;
            MoveState state;
            state.m_ground.m_collider = &her->wall;
            const bool in_air = std::exchange(moves.in_air, false);
            const auto kept = moves.kept_touch;
            moves.kept_touch.m_collider = {};
            if (moves.m_moves_as == MovesAs::kGrapples) moves.round_done({{}, options, motion, step, state}), out += moves.kept_touch.m_collider ? "the ground counts\n" : "the ground doesn't count\n";
            moves.in_air = in_air, moves.kept_touch = kept;
        } else if (what == "air") {
            her->moves.seconds_in_air = real(), her->moves.falling_seconds = real();
        } else if (what == "more") {                 // what is added to her speed, and what is kept of a motion
            her->moves.added = three();
            her->plays.mA8 = next();
            ObjectPlace kept;
            kept.put_at({5, 6, 7}), kept.take_angles(three());
            her->plays.m_motion = kept.matrix();
        } else if (what == "jump") {
            tags = next(), beam.m_lets_go = false, her->gun->jump_pressed();
            out += "lets go " + std::to_string(beam.m_lets_go) + "\n";
        } else if (what == "touch") {
            Touch touch;
            touch.m_contact.m_normal = {real(), real(), 0};
            const bool stops = CSamusMovement::stops_in_flight(touch.m_contact.m_normal);
            out += "stops " + std::to_string(stops) + "\n";
            const MoveOptions options;
            const Motion motion;
            const MoveStep step;
            MoveState state;
            if (!stops && her->moves.m_moves_as == MovesAs::kGrapples && her->moves.hangs_by_grapple()) out += "touched " + std::to_string(her->moves.touched(touch, {{}, options, motion, step, state})) + "\n";
        } else if (what == "hittable") {
            const char* const names[] = {"", "Spin Jump Collider", "To Morph Collider"};
            tags = next(), her->moves.m_hit_at = StringId(names[next()]), her->moves.m_hittable = &her->marked;
            her->entity.ways[size_t(Way::kCollision)] = &her->own_body, her->own_body.entity = &her->entity;
            her->moves.choose_hittable();
            her->entity.ways[size_t(Way::kCollision)] = nullptr;
            out += std::string("hit at ") + her->moves.m_hit_at.c_str() + (her->moves.m_hittable == &her->marked ? " as before" : "") + "\n";
            her->moves.m_hittable = nullptr;
        } else if (what == "event") {
            her->aim.m_holds = next();
            NamedValues with;
            const uint32_t which = next();
            if (which) with.set(StringId("Action").hash(), which == 1 ? "an event's" : "");
            her->moves.pull_event(with);
        }
        for (Noted& each : noted) out += each.line.replace(6, each.line.find(".bcptl"), "break") + "\n";
        noted.clear();
        const CSamusMovement& moves = her->moves;
        char text[160];
        std::snprintf(text, sizeof text, "moves %d %d pulls %d %d %d %d", int(moves.m_moves_as), int(moves.m_wanted), moves.m_grapple.m_pulls, moves.m_grapple.m_has_finished, moves.m_grapple.m_stage, moves.m_grapple.m_point.get() != nullptr);
        out += text;
        std::snprintf(text, sizeof text, "\naim %d %d\nbeam %d", int(her->aim.m_state), her->aim.m_direction, int(beam.m_state));
        out += text, add(beam.m_length), add(beam.m_seen_length);
        out += "\nlook", add(moves.look), out += " speed", add(moves.speed);
        if (hangs) {
            const SamusGrapple& its = moves.m_grapple;
            const GrapplePull& how = its.m_draws;
            std::snprintf(text, sizeof text, "\nhangs %d %d locked %d", int(its.m_as), int(its.m_hang), her->guns.m_is_locked);
            out += text, add(its.m_hangs_at), add(its.m_turn), add(its.m_turn_seconds), add(its.m_turn_left);
            for (const float each : {how.m_added, how.m_friction, how.m_distance, how.m_arrives, how.m_most}) add(each);
            out += " added", add(moves.added), out += " air " + std::to_string(moves.in_air), add(moves.seconds_in_air), add(moves.falling_seconds);
            if (what == "step") out += "\nframe", add(frame.m60), add(frame.carried), add(frame.turn);
        }
        if (what == "step") {
            out += "\nto", add(frame.to.place()), add(frame.to.angles()), out += " turn", add(frame.turn.rows[0][0]);
        }
        std::snprintf(text, sizeof text, "\npoint %d %d %d dust %d %d\n", her->point_of.on, her->point.m_used, her->point.m_holder.get() != nullptr, her->dust->m_object.m_on, static_cast<const Told&>(her->dust->m_object).m_ended);
        out += text;
        if (swings) {
            const GrappleSwing& its = moves.m_grapple.m_swing;
            std::snprintf(text, sizeof text, "swing %d %d push %d %d stick %d %d %d hit %d waits %d %d", int(its.m_state), its.m_swings, its.m_may_push, int(its.m_push), int(its.m_asked), int(its.m_length), its.m_stick_was_level, its.m_has_hit, its.m_waits, int(its.m_next));
            out += text, add(its.m_push_side), add(its.m_push_seconds), add(its.m_push_waits), add(its.m_asked_seconds), add(its.m_turns_to);
            out += " rises", add(moves.other_rise), add(moves.other_rise_seconds), add(moves.to_other_rise), add(moves.to_usual_rise);
            out += " faces", add(her->entity.place.angles()), out += " motion", add(her->plays.mAC), out += "\n";
        }
        std::printf("%s.\n", out.c_str());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
