// The AI part on the requests of tests/world/ai.py, patrol.py, crawl.py, gotos.py and within.py, which have the original's side. stdin: a command to a line; stdout: what was played, the part, its states and
// what it keeps, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/behavior/autoad_behaviors.h"
#include "game/behavior/behavior_tree.h"
#include "game/behavior/behaviors.h"
#include "game/behavior/composites.h"
#include "game/behavior/goto_behaviors.h"
#include "game/behavior/larva_behaviors.h"
#include "game/behavior/level_path_behaviors.h"
#include "game/behavior/path_behaviors.h"
#include "game/behavior/path_return_behaviors.h"
#include "game/behavior/target_distance_condition.h"
#include "game/behavior/tsumuri_behaviors.h"
#include "game/behavior/value_behaviors.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/screen_point.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/attack_component.h"
#include "game/world/gullugg_ai.h"
#include "game/world/held_player.h"
#include "game/world/player_info.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/ai_steering.h"
#include "game/world/ai_within_path.h"
#include "game/world/animation_component.h"
#include "game/world/autoad_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/actor_class.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/entity_lists.h"
#include "game/world/larva_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/model_joint.h"
#include "game/world/nav_mesh.h"
#include "game/world/ball_movement.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"
#include "seen_near.h"

using namespace msr;
using namespace msr::game;

// In the place of what the library has: effects without a file, and what is asked of them is said.
namespace msr::game {

void CFXComponent::show_with_joint(const StringId& name, const StringId& path, const char* joint, const Vector3& at, const Vector3& angles) {
    if (effect(name)) return;
    std::printf("shows %s %s %s", name.c_str(), path.c_str(), joint);
    for (const float each : {at.x, at.y, at.z, angles.x, angles.y, angles.z}) std::printf(" %x", std::bit_cast<uint32_t>(each));
    std::puts("");
    auto* const its = new HeldEffect(std::make_unique<EffectInPass>(), HeldEffect::kOfParticles);
    its->m_object.m_on = true;
    m_kept.push_back({.m_effect = its, .m_name = name});
}

void CFXComponent::end_and_let_go(const StringId& name) {
    HeldEffect* const its = effect(name);
    if (!its) return;
    if (!its->m_object.m_on) std::puts("off at once");
    std::printf("lets go %s\n", name.c_str());
    forget(*its);
}

}  // namespace msr::game

namespace {
std::set<std::string> tags;
bool on_screen_now = false;
Vector3 joint_now{0, 0, 0};

struct Looks : CComponent {
    bool out = false;
    bool is_out_of_view() const override { return out; }
};
struct Life : CCharacterLifeComponent {
    HitResult hit([[maybe_unused]] Hit& by) override {
#ifdef LARVAE
        std::printf("hurt %x %x '%s' %d by %d %d edge %x at", by.m_kinds, std::bit_cast<uint32_t>(by.m_damage), by.m_damage_name.c_str(), by.m_without_reaction, by.m_by != nullptr, by.m_touched != nullptr, by.m_edge);
        for (const Vector3& each : {by.m_contact.m_at, by.m_contact.m_toward, by.m_contact.m_normal})
            for (const float value : {each.x, each.y, each.z}) std::printf(" %x", std::bit_cast<uint32_t>(value));
        std::printf(" %x\n", unsigned(by.m_contact.m_says));
#endif
        return {};
    }
};

#ifdef AUTOADS                                        // for autoad_probe.cpp: an autoad with its settings, its movement and Samus's
using KindOfAI = CAutoadAIComponent;
using KindOfSettings = CCharClassAutoadAIComponent;
using KindOfMovement = CSideEnemyMovement;
struct HerMoves : CPlayerMovement {
    void let_run(bool) override {}
    void landed() override {}
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    bool is_jumping() const override { return tags.contains("Jumps"); }
};
#elif defined(LARVAE)                                 // for larva_ai_probe.cpp: a Metroid, and what it keeps off
using KindOfAI = CMetroidAIComponent;
using KindOfSettings = CCharClassMetroidAIComponent;
using KindOfMovement = CEnemyMovement;
using HerMoves = CEnemyMovement;
#else
using KindOfAI = CGulluggAIComponent;
using KindOfSettings = CCharClassBehaviorTreeAIComponent;
using KindOfMovement = CEnemyMovement;
using HerMoves = CEnemyMovement;
#endif

// Says what it is asked for.
struct Walks : KindOfMovement {
    void ask_to_go(const Vector3* way, const Vector3* look, const float* much) override {
        std::printf("asks");
        for (const float each : {way->x, way->y, way->z, look->x, look->y, look->z, *much}) std::printf(" %x", std::bit_cast<uint32_t>(each));
        std::puts("");
    }
    // Two tags of the test's own: it has an action for that, and that plays.
    bool turn_round(bool) override {
        std::puts("turns round");
        if (tags.contains("Can Turn") && tags.contains("Turns")) tags.insert("Turn");
        return tags.contains("Can Turn");
    }
};
// An AI that goes by its actions alone, or by its settings' speed.
struct TheAI : KindOfAI {
    bool by_speed = false, says_path = false;
    void find_path_along_ground() override { if (says_path) std::puts("path anew"); else KindOfAI::find_path_along_ground(); }
    bool goes_by_motion_speed() const override { return by_speed; }
};

// Every file is the one that was sent.
struct OneFile : file::Device {
    struct Open : file::File {
        explicit Open(const std::vector<uint8_t>& its) : data(its) {}
        file::Bytes bytes() const override { return data; }
        std::vector<uint8_t> data;
    };
    OneFile() : Device(StringId("one")) {}
    bool open() override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    file::Status info(const StringId&, file::Info*) override { return file::Status::Ok; }
    file::Status open_file(const StringId&, file::FilePtr* out) override { return *out = std::make_unique<Open>(data), file::Status::Ok; }
    std::vector<uint8_t> data;
};

std::vector<uint8_t> bytes_in(const std::string& text) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < text.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoul(text.substr(i, 2), nullptr, 16)));
    return out;
}

CBehaviorTree* tree_of(const CAIComponent& ai) {
    const auto* const its = ai.m_states->m_states.size() > 1 ? dynamic_cast<const CAIBehaviorTreeState*>(ai.m_states->m_states[1].get()) : nullptr;
    return its ? its->m_tree.get() : nullptr;
}

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

void list(CBehavior& node, std::vector<CBehavior*>& all) {
    all.push_back(&node);
    if (auto* const its = dynamic_cast<CComposite*>(&node))
        for (CBehavior* const child : its->m_children) list(*child, all);
    if (auto* const its = dynamic_cast<CDecorator*>(&node)) list(*its->m_child, all);
}

void show_tree(const CBehaviorTree& tree) {
    std::vector<CBehavior*> nodes;
    list(*tree.m_root, nodes);
    const auto number = [&nodes](const CBehavior* node) { return node ? std::to_string(std::ranges::find(nodes, node) - nodes.begin()) : "end"; };
    std::printf("tasks");
    for (const auto& each : tree.m_tasks) std::printf(" %d:%s", int(each.status), number(each.node).c_str());
    for (const CBehavior* const each : nodes) {
        std::printf("\nnode %s %s", number(each).c_str(), each->get_class()->name);
        if (const auto* its = dynamic_cast<const CBaseCondition*>(each)) std::printf(" %d %d %d", its->negate, int(its->on_true), int(its->on_false));
        if (const auto* its = dynamic_cast<const CParallel*>(each)) {
            std::printf(" %d %d %d %d", int(its->m_then), its->m_succeeded, its->m_failed, its->m_waits_for);
            for (const CBehavior* const active : its->m_active) std::printf(" %s", number(active).c_str());
        }
        if (const auto* its = dynamic_cast<const CSelector*>(each)) std::printf(" %d %d", its->m_at, int(its->m_last));
        if (const auto* its = dynamic_cast<const CSequence*>(each)) std::printf(" %d %d", its->m_at, int(its->m_last));
        if (const auto* its = dynamic_cast<const CRepeat*>(each)) std::printf(" %d %d %d", its->m_waits, its->m_begun, its->m_child_runs);
        if (const auto* its = dynamic_cast<const CRepeatIfFailed*>(each)) std::printf(" %d %d %d", its->m_waits, its->m_begun, its->m_child_runs);
        if (const auto* its = dynamic_cast<const CRepeatIfSuccess*>(each)) std::printf(" %d %d %d", its->m_waits, its->m_begun, its->m_child_runs);
        if (const auto* its = dynamic_cast<const CSuppressDecorator*>(each)) std::printf(" %d %d", int(its->m_status), its->m_child_runs);
        if (const auto* its = dynamic_cast<const CStringEqualsCondition*>(each)) std::printf(" '%s' '%s'", its->m_text.c_str(), its->m_value.c_str());
        if (const auto* its = dynamic_cast<const CFloatCondition*>(each)) std::printf(" %x '%s' %x '%s' %d", bits(its->m_a), its->m_a_name.c_str(), bits(its->m_b), its->m_b_name.c_str(), int(its->m_compare));
        if (const auto* its = dynamic_cast<const CBoolCondition*>(each)) std::printf(" %d '%s'", its->m_usual, its->m_value.c_str());
        if (const auto* its = dynamic_cast<const CMultiplyBlackboardValueAction*>(each)) std::printf(" '%s' %x", its->m_value.c_str(), bits(its->m_by));
        if (const auto* its = dynamic_cast<const CTimeBetweenImpactsGreaterThan*>(each)) std::printf(" %x '%s'", bits(its->m_seconds), its->m_seconds_name.c_str());
        if (const auto* its = dynamic_cast<const CTurnAction*>(each)) std::printf(" %d %d", its->m_turns, its->m_waits);
        if (const auto* its = dynamic_cast<const CGotoSideAction*>(each))
            std::printf(" %d %x %x '%s' %d %d", its->m_looks_along, bits(its->m_goes), bits(its->m_side), its->m_side_name.c_str(), its->m_by_path, its->m_stopped);
        if (const auto* its = dynamic_cast<const CSetPathLimitAction*>(each))
            std::printf(" %x '%s' '%s' %x '%s' '%s'", bits(its->m_after), its->m_after_name.c_str(), its->m_after_place.c_str(), bits(its->m_before), its->m_before_name.c_str(), its->m_before_place.c_str());
        if (const auto* its = dynamic_cast<const CIsTargetInFront*>(each)) std::printf(" %d %d %d", its->m_by_distance, its->m_by_navigation, its->m_by_path);
        if (const auto* its = dynamic_cast<const CIsTargetReachableCondition*>(each))
            std::printf(" %x '%s' %x '%s' %d %d %d %d", bits(its->m_seconds), its->m_seconds_name.c_str(), bits(its->m_most_distance), its->m_most_distance_name.c_str(), its->m_only_ahead, its->m_in_front, its->m_behind,
                        int(its->m_sight));
        if (const auto* its = dynamic_cast<const CSetFXAction*>(each)) std::printf(" '%s' %d %d %d", its->m_effect.c_str(), its->m_on, its->m_ends, its->m_done);
        if (const auto* its = dynamic_cast<const CStorePosInBlcAction*>(each)) std::printf(" '%s' '%s'", its->m_value.c_str(), its->m_entity_name.c_str());
        if (const auto* its = dynamic_cast<const CWasImpacted*>(each)) std::printf(" %x %d", bits(its->m_within), its->m_from_behind);
        if (const auto* its = dynamic_cast<const CTurnWhenImpacted*>(each)) std::printf(" %x", bits(its->m_within));
        if (const auto* its = dynamic_cast<const CCheckDamageAndTurnAction*>(each))
            std::printf(" %x '%s' %x '%s'", bits(its->m_damage), its->m_damage_name.c_str(), bits(its->m_seconds), its->m_seconds_name.c_str());
        if (const auto* its = dynamic_cast<const CPatrolBlcPosAction*>(each)) {
            std::printf(" %d", its->m_looks_along);
            for (const float value : {its->m_left_offset.x, its->m_left_offset.y, its->m_left_offset.z, its->m_right_offset.x, its->m_right_offset.y, its->m_right_offset.z, its->m_left_path_offset,
                                      its->m_right_path_offset})
                std::printf(" %x", bits(value));
            for (const StringId* const name : {&its->m_left_offset_name, &its->m_right_offset_name, &its->m_left_path_offset_name, &its->m_right_path_offset_name}) std::printf(" '%s'", name->c_str());
            std::printf(" %d %d", its->m_stopped, int(its->m_going));
        }
        if (const auto* its = dynamic_cast<const CGotoTargetAction*>(each)) {
            const auto put = [](const Vector3& at) { std::printf(" %x %x %x", bits(at.x), bits(at.y), bits(at.z)); };
            std::printf(" %d", its->m_looks_along), put(its->m_offset);
            std::printf(" '%s' %d %d %x %x %d %d %x %d", its->m_offset_name.c_str(), its->m_keeps_off, int(its->m_when_there), bits(its->m_stays_within), bits(its->m_there_within), its->m_keeps_x, its->m_keeps_y,
                        bits(its->m_speed), its->m_is_there);
            put(its->m_to_side), put(its->m_from_target), put(its->m_was_at);
        }
        if (const auto* its = dynamic_cast<const CGotoSpawnPointAction*>(each))
            std::printf(" %d %d %x %x %d %x %x %x", its->m_looks_along, int(its->m_when_there), bits(its->m_stays_within), bits(its->m_there_within), its->m_is_there, bits(its->m_was_at.x), bits(its->m_was_at.y),
                        bits(its->m_was_at.z));
        if (const auto* its = dynamic_cast<const CGotoBlcPosAction*>(each))
            std::printf(" %d '%s' %x %x %x %x '%s' %d %x '%s' %d", its->m_looks, its->m_place.c_str(), bits(its->m_there_within), bits(its->m_offset.x), bits(its->m_offset.y), bits(its->m_offset.z),
                        its->m_offset_name.c_str(), its->m_looks_to_player, bits(its->m_speed), its->m_speed_name.c_str(), its->m_stopped);
        if (const auto* its = dynamic_cast<const CAutoadSetTargetDetected*>(each)) std::printf(" %d", its->m_value);
        if (const auto* its = dynamic_cast<const CAutoadStalkTarget*>(each))
            std::printf(" %d %d %x '%s' %x %x %x %d", its->m_looks_along, its->m_stopped, bits(its->m_side), its->m_side_name.c_str(), bits(its->m_goes), bits(its->m_stalks_within), bits(its->m_waits_within), its->m_is_going);
        if (const auto* its = dynamic_cast<const CTimeNotInFrustumMoreThan*>(each)) std::printf(" %x", bits(its->m_seconds));
        if (const auto* its = dynamic_cast<const CTimeNotInLOSMoreThan*>(each)) std::printf(" %x", bits(its->m_seconds));
        if (const auto* its = dynamic_cast<const CSpeedModifierAction*>(each)) std::printf(" %x", bits(its->m_speed));
        if (const auto* its = dynamic_cast<const CRotateToPlayer*>(each)) std::printf(" %d", its->m_goes_on);
        if (const auto* its = dynamic_cast<const CIsTargetUnderPathCondition*>(each)) std::printf(" %x %d %x %x", unsigned(its->m_side), its->m_on_screen, bits(its->m_wider), bits(its->m_higher));
        if (const auto* its = dynamic_cast<const CGotoFarthestPathSideFromPlayer*>(each))
            std::printf(" %d %x %x %x %x '%s' %d %x '%s' %x %x %x %d", its->m_looks, bits(its->m_there_within), bits(its->m_offset.x), bits(its->m_offset.y), bits(its->m_offset.z), its->m_offset_name.c_str(),
                        its->m_looks_to_player, bits(its->m_speed), its->m_speed_name.c_str(), bits(its->m_goal.x), bits(its->m_goal.y), bits(its->m_goal.z), its->m_stopped);
        if (const auto* its = dynamic_cast<const CFollowInPathAction*>(each))
            std::printf(" %x '%s' %x '%s' %d %s %x %x %x %x %d %x %x %x %x", bits(its->m_change_after), its->m_type.c_str(), bits(its->m_speed), its->m_action.c_str(), its->m_goes_to_last,
                        its->m_path ? its->m_path->name.c_str() : "none", bits(its->m_time), bits(its->m_share), bits(its->m_brakes_at), bits(its->m_by_brake), its->m_across, unsigned(its->m_along),
                        bits(its->m_goal.x), bits(its->m_goal.y), bits(its->m_goal.z));
        if (const auto* its = dynamic_cast<const CStoreBoolInBlcAction*>(each)) std::printf(" '%s' %d", its->m_value.c_str(), its->m_is);
        if (const auto* its = dynamic_cast<const CStoreStringInBlcAction*>(each)) std::printf(" '%s' '%s'", its->m_value.c_str(), its->m_text.c_str());
        if (const auto* its = dynamic_cast<const CRandomCondition*>(each)) std::printf(" %x '%s'", bits(its->m_chance), its->m_chance_name.c_str());
        if (const auto* its = dynamic_cast<const CElectrifiedTimeLeftLessEqualsThan*>(each)) std::printf(" %x '%s'", bits(its->m_seconds), its->m_seconds_name.c_str());
        if (const auto* its = dynamic_cast<const CLogAction*>(each)) std::printf(" %d '%s' %d", its->m_count, its->m_text.c_str(), its->m_so_far);
        if (const auto* its = dynamic_cast<const CDebugAttackAction*>(each)) std::printf(" '%s'", its->m_attack.c_str());
        if (const auto* its = dynamic_cast<const CTargetDistanceCondition*>(each)) {
            std::printf(" %x '%s'", bits(its->distance), its->distance_property.c_str());
            for (const float number : {its->offset.x, its->offset.y, its->offset.z}) std::printf(" %x", bits(number));
            std::printf(" %d %d %d", int(its->compare), int(its->side), int(its->axis));
        }
        if (const auto* its = dynamic_cast<const CTargetDistanceBoxCondition*>(each))
            std::printf(" %x '%s' %x '%s' %x %x %x '%s' %d", bits(its->m_height), its->m_height_name.c_str(), bits(its->m_width), its->m_width_name.c_str(), bits(its->m_offset.x), bits(its->m_offset.y), bits(its->m_offset.z),
                        its->m_offset_name.c_str(), int(its->m_mode));
        if (const auto* its = dynamic_cast<const CDoNothingAction*>(each)) std::printf(" %d %d %d", its->m_waits, its->m_waits_forever, int(its->m_next));
        if (const auto* its = dynamic_cast<const CIsNavPathRegenerated*>(each)) std::printf(" %x", bits(its->m_seconds));
        if (const auto* its = dynamic_cast<const CPosOnPathCondition*>(each)) std::printf(" '%s' %x", its->m_place.c_str(), bits(its->m_within));
        if (const auto* its = dynamic_cast<const CIsNewHomeEstablished*>(each)) std::printf(" '%s' '%s'", its->m_value.c_str(), its->m_entity_name.c_str());
        if (const auto* its = dynamic_cast<const CHasTrackAtCondition*>(each)) std::printf(" '%s'", its->m_tag.c_str());
        if (const auto* its = dynamic_cast<const CCanAttackCondition*>(each)) std::printf(" '%s' %d %d %d", its->m_attack.c_str(), its->m_minds_turn, its->m_any_distance, its->m_takes_other);
        if (const auto* its = dynamic_cast<const CIdleAction*>(each)) std::printf(" %d", its->m_looks_at_target);
        if (const auto* its = dynamic_cast<const CWaitAction*>(each))
            std::printf(" %x '%s' %x %x %d %d", bits(its->m_seconds), its->m_seconds_name.c_str(), bits(its->m_most), bits(its->m_waited), its->m_at_least_a_step, its->m_first);
        if (const auto* its = dynamic_cast<const CWaitRandomAction*>(each)) std::printf(" %x", bits(its->m_by));
        if (const auto* its = dynamic_cast<const CReturnToPathAction*>(each)) {
            std::printf(" %d %x %x %x way", int(its->m_goes), bits(its->m_goal.x), bits(its->m_goal.y), bits(its->m_goal.z));
            for (const auto& line : its->m_way.lines) for (const Vector3& at : line) std::printf(" %x %x", bits(at.x), bits(at.y));
        }
        if (const auto* its = dynamic_cast<const CGotoMiddleOfPathAction*>(each)) std::printf(" %d", its->m_to_far_end);
        if (const auto* its = dynamic_cast<const CCanMetroidAttackCondition*>(each)) std::printf(" %x '%s'", bits(its->m_in_view_for), its->m_in_view_for_name.c_str());
        if (const auto* its = dynamic_cast<const CFollowTargetAction*>(each)) {
            std::printf(" '%s' '%s' %d '%s' %d %x %x", its->m_joint.c_str(), its->m_damage.c_str(), its->m_is_ready, its->m_is_ready_name.c_str(), int(its->m_state), its->m_own_polygon, its->m_goal_polygon);
            for (const float value : {its->m_change_after, its->m_above, its->m_above_without_joint, its->m_speed, its->m_change_a_second, its->m_goal.x, its->m_goal.y, its->m_hurts_every, its->m_first_speed, its->m_first_change,
                                      its->m_grows_after, its->m_speed_draining, its->m_ignores_bombs, its->m_speed_now, its->m_change_now, its->m_for, its->m_since_hurt, its->m_circles_for, its->m_turns_first ? 1.0f : 0.0f, its->m_heeds_no_bomb})
                std::printf(" %x", bits(value));
            std::printf(" way");
            for (const auto& line : its->m_way.lines) for (const Vector3& at : line) std::printf(" %x %x", bits(at.x), bits(at.y));
        }
        if (const auto* its = dynamic_cast<const CSetEndAnimAction*>(each))
            std::printf(" %d %d %d %d %d", its->m_forced, its->m_waits_for_end, its->m_waits_if_frozen, its->m_started, its->m_goes_on_from);
        if (const auto* its = dynamic_cast<const CAttackAction*>(each)) std::printf(" '%s' '%s' %d", its->m_attack.c_str(), its->m_attack_name.c_str(), its->m_ends_it_first);
        if (const auto* its = dynamic_cast<const CFollowPathAction*>(each))
            std::printf(" %x %x %d %d %d %d", bits(its->m_change_after), bits(its->m_radius), its->m_looks_to_first, int(its->m_type), its->m_begins_toward_player, its->m_ignores_collision),
            std::printf(" %s %x %x %d", its->m_path ? its->m_path->name.c_str() : "none", bits(its->m_time), bits(its->m_share), its->m_goes_on);
    }
    std::puts("");
}

void show(const CAIComponent& ai, const CEntity& entity) {
    std::printf("part %d %d %d %x %x %d %d %x %x %d %d %x %d %x", ai.m_placeholder, ai.m_reached, ai.m_target_there, bits(ai.m_reached_for), bits(ai.m_unreached_for), ai.m_target_there,
                ai.m_target_side, bits(ai.m_there_for), bits(ai.m_not_there_for), ai.m_was_impacted, ai.m49, bits(ai.m198), ai.m1A0, bits(ai.m1A4));
    for (const float each : {ai.m_since_hurt, ai.m_since_impact, ai.m_before_impact, ai.m1B4, ai.m1B8, ai.m1D4, ai.m_ignored_for, ai.m228, ai.m_began_at.x, ai.m_began_at.y, ai.m_began_at.z, ai.m_most_after, ai.m_most_before, ai.m2C4,
                             ai.m2C8, ai.m2CC, ai.m_since_electrified, ai.m_electrified_for, ai.m_on_screen_for, ai.m_off_screen_for, ai.m8C4, ai.m8CC})
        std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d %d %d %d %d '%s' %d %d %d %d %d\n", ai.m_may_sleep, ai.m_ignored, ai.m_ignored_for_time, ai.m_path_is_limited, ai.m_uses_polygons, ai.m810, ai.m8C0, ai.m_no_attacks, ai.m8C8,
                ai.m_forced_attack.c_str(), ai.m_forced_preset, ai.m_shows_crazy, entity.sleeps, entity.m38, ai.m_tells_point);
    for (const auto& each : ai.m_landmarks) std::printf("landmark %s %s\n", each.name.c_str(), each.place.c_str());
    for (const auto& names : ai.m_preset_paths) {
        std::printf("paths");
        for (const String& each : names) std::printf(" %s", each.c_str());
        std::puts("");
    }
    std::printf("idle paths");
    for (const String& each : ai.m_idle_paths) std::printf(" %s", each.c_str());
    std::puts("");
    if (!ai.m_states) return;
    const auto name = [](const CAIBaseState* state) { return state ? state->m_name.c_str() : "none"; };
    std::printf("states %s after %s\n", name(ai.m_states->m_now.get()), name(ai.m_states->m_before.get()));
    for (const auto& each : ai.m_states->m_states) std::printf("state %s %x next %s\n", each->m_name.c_str(), bits(each->m_for), name(each->m_next.get()));
    if (const CBehaviorTree* const its = tree_of(ai)) show_tree(*its);
}

void show_way(const CAINavigationComponent& its, const CEnemyMovement& movement) {
    const auto put = [](const Vector3& each) { std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z)); };
    std::printf("goes %d", its.m_has_order);
    put(its.m_place), put(its.m_way), put(its.m_look);
    std::printf(" %x %d", bits(its.m_how_much), its.m_is_held);
    if (const NavigationMode* const mode = its.mode()) std::printf(" by %d", int(mode->m_kind)), put(mode->m_place), put(mode->m_look), std::printf(" %x", bits(mode->m_how_much));
    std::printf(" held '%s'", its.m_joint.c_str()), put(its.m_joint_at), std::printf(" %x", bits(its.m_held_for));
    if (const auto* const on = dynamic_cast<const FollowingMode*>(its.mode())) {
        const auto place = [](int32_t number) { return number == FollowingMode::kNowhere ? std::string("none") : std::to_string(number); };
        std::printf(" on %s %s %d %d %d", place(on->m_at).c_str(), place(on->m_at == FollowingMode::kNowhere ? on->m_at : on->m_before).c_str(),   // the original leaves it unset at first
                     on->m_way, on->m_has_next, movement.through_all);
        for (const float each : {on->m_ahead.x, on->m_ahead.y, on->m_to.x, on->m_to.y, on->m_way_there.x, on->m_way_there.y, on->m_share}) std::printf(" %x", bits(each));
        std::printf(" %s", !on->m_follow.path ? "-" : *on->m_follow.path ? (*on->m_follow.path)->name.c_str() : "none");
        if (on->m_at < 0 && on->m_at != FollowingMode::kNowhere) {
            std::printf("\nway to %s", place(on->m_first).c_str());
            for (const Vector3& each : on->m_way_to_path) std::printf(" %x %x", bits(each.x), bits(each.y));
        }
    }
    if (const auto* const in = dynamic_cast<const WithinMode*>(its.mode())) {
        const auto number = [](uint32_t value) { char text[9]; std::snprintf(text, sizeof text, "%x", value); return std::string(text); };
        std::printf("\nwithin %s %s %s %s %s", in->m_wanted ? number(bits(*in->m_wanted)).c_str() : "-", !in->m_within.path ? "-" : *in->m_within.path ? (*in->m_within.path)->name.c_str() : "none",
                    in->m_within.along ? number(uint32_t(*in->m_within.along)).c_str() : "-", !in->m_within.to_place ? "-" : *in->m_within.to_place ? "1" : "0", in->m_within.place ? "" : "-");
        if (const auto& at = in->m_within.place) std::printf("%x %x %x", bits(at->x), bits(at->y), bits(at->z));
    }
    if (const auto* const steers = dynamic_cast<const SteeringMode*>(its.mode())) {
        std::printf(" steers %x %x %x %x back", bits(steers->m_speed.x), bits(steers->m_speed.y), bits(steers->m_wanted_speed.x), bits(steers->m_wanted_speed.y));
        for (const float below : {-0.9f, 0.0f, 0.3f, 1.0f}) std::printf(" %d", steers->turns_back(below));
    }
    std::puts("");
}

void show_values(CAIComponent& ai, const std::set<std::string>& names) {
    for (const std::string& name : names) {
        const StringId id(name.c_str());
        const char kind = ai.m_values.has_section(CAIComponent::section()) ? ai.m_values.kind_of(CAIComponent::section(), id) : 'n';
        bool yes = false;
        int32_t whole = 0;
        float number = 0;
        String text;
        Vector3 place{0, 0, 0};
        if (kind == 'v') ai.m_values.get(CAIComponent::section(), id, &place), std::printf("kept %s v %x %x %x\n", name.c_str(), bits(place.x), bits(place.y), bits(place.z));
        if (kind == 'b') ai.m_values.get(CAIComponent::section(), id, &yes), std::printf("kept %s b %d\n", name.c_str(), yes);
        if (kind == 'i') ai.m_values.get(CAIComponent::section(), id, &whole), std::printf("kept %s i %d\n", name.c_str(), whole);
        if (kind == 'f') ai.m_values.get(CAIComponent::section(), id, &number), std::printf("kept %s f %x\n", name.c_str(), bits(number));
        if (kind == 's') ai.m_values.get(CAIComponent::section(), id, &text), std::printf("kept %s s %s\n", name.c_str(), text.c_str());
    }
}
}  // namespace

bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) { return entity.way(Way::kAnimation) && std::printf("plays %s %x %d\n", name, flags, frame) && !tags.contains("Refused"); }
const ActionCall::Span* msr::game::action_tag(const CEntity& entity, const char* tag) {
    static ActionCall::Span its;
    its.arguments = std::make_unique<NamedValues>();
    if (tags.contains("Names Joint")) its.arguments->set(name_hash("SpeedSampleNode"), tags.contains("Names Other") ? "one" : "another");
    return action_has(entity, tag) ? &its : nullptr;
}
#ifdef LARVAE                                         // two more tags of the test's own
bool msr::game::action_goes_on(const CEntity& entity, const StringId& name) { return entity.way(Way::kAnimation) && tags.contains(std::string("Plays ") + name.c_str()); }
bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3* out) { return tags.contains("Has Joint") && (*out = joint_now, true); }
#else
bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3* out) { return *out = joint_now, true; }
#endif
const msr::StringId* msr::game::second_joint(const CEntity&) { return nullptr; }
bool msr::game::plays_action(const CEntity& entity, const char*) { return entity.way(Way::kAnimation) && tags.contains("Plays"); }
bool msr::game::names_action(NamedValues&, StringId* name) { return tags.contains("Names Other") && (*name = StringId("other"), true); }
// The rest of the two files that those are of, so that they aren't linked.
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
msr::game::ScreenPoint msr::game::on_screen(const CameraView&, const PassView&, const Vector3&) { return {}; }
bool msr::game::find_on_screen(const Vector3&, uint32_t, ScreenPoint&) { return on_screen_now; }
bool msr::game::is_on_screen(const Vector3&) { return on_screen_now; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    CInterpolationComponent seen;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CCharClassAIComponent idle;
    KindOfSettings tree;
    CAnimationComponent animation;
    const AnimationTreeFile no_file{StringId("none")};   // for within.py: a tree with one action at play
    auto& plays = *new AnimationTree{no_file};       // it is the animation part's from then on
    CAnimatedNode played;
    Action action{1};
    played.m_runs = true, played.m_playing.m28 = &action, plays.m_animated = {&played};
    Looks looks;
    std::unique_ptr<CEntity> entity, hers;
    std::unique_ptr<Life> life, her_life;
    std::unique_ptr<TheAI> ai;
    std::unique_ptr<CAINavigationComponent> navigation;
    std::unique_ptr<Walks> walks;
    CCharClassEnemyMovement walks_so;
    CCharClassAINavigationComponent goes_so;
    std::set<std::string> names;
    file::Registry devices;
    auto* const sent = static_cast<OneFile*>(devices.add(std::make_unique<OneFile>()));
    devices.set_default(StringId("one"));
    std::unique_ptr<BehaviorTreeFiles> files;
    std::unique_ptr<Scenario> scenario;
    Collider body;
    std::unique_ptr<NavMesh> ways;
    LevelShapes level;                               // for crawl.py: one wall in it, and the boxes of the creature and its target
    Collider wall, own_box, her_box;
    HerMoves her_moves;
    for (Collider* const each : {&wall, &own_box, &her_box}) each->m_shape = std::make_unique<BoxShape>();
    const auto box = [](Collider& of, const Vector2& least, const Vector2& most) { auto& its = static_cast<BoxShape&>(*of.m_shape); its.m_least = least, its.m_most = most, of.m_bounds_are_old = true; };
    auto& maker = *new CEntity;                      // for gotos.py: its spawn point
    auto& point = *new CSpawnPointComponent;
    auto& point_so = *new CCharClassComponent;
    point_so.name = StringId("SPAWNPOINT");
    point.settings = &point_so, point.entity = &maker, maker.name = StringId("its point"), maker.parts.append(&point);
    game_entities().m_waiting.push_back(&maker);
    wall.m8A = true;
    level.m_space.add(wall);
#ifdef LARVAE
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    new (&g_game->m_board) Blackboard, g_game->m_board.lock(true), new (&g_game->m_scenario) StringId("a");
    LevelShapes cave;                                // a rock, and circles that fly about; its own part has the first of them
    auto& own_circle = *new Collider;                // the row's from then on
    Collider rock, one_of_its, small_one, another;
    Collider* const circles[] = {&own_circle, &one_of_its, &small_one, &another};
    CCollisionComponent its_colliders;
    CFrozenComponent ice;
    CLarvaMetroidLifeComponent its_life;
    CMorphBallMovement* const ball = new CMorphBallMovement;
    CCharClass kind;
    Looks her_looks;
    rock.m_shape = std::make_unique<PolygonsShape>(), rock.m_layers = 9, rock.m8A = true, cave.m_space.add(rock);
    for (Collider* const each : circles) each->m_shape = std::make_unique<CircleShape>(), each->m8A = each != &own_circle, each->m_layers = 0x80, cave.m_space.add(*each);
    own_circle.m_name = StringId("SteeringRepulsion"), own_circle.m_part = one_of_its.m_part = &its_colliders, small_one.m_layers = 0x20;
    its_colliders.m_rows.emplace_back(), its_colliders.m_rows.back().m_name = own_circle.m_name, its_colliders.m_rows.back().m_collider.reset(&own_circle);
    std::vector<Collider*> all{&rock};
    all.insert(all.end(), std::begin(circles), std::end(circles));
    point.m_area = std::make_unique<Collider>(), point.m_area->m_shape = std::make_unique<CircleShape>(), point.m_area->m_place.rows[0][3] = 1e6f;
#endif
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {
#ifdef LARVAE
            CPlayerInfo& kept = player_info();
            kept.m_held_by = nullptr, kept.m_free_for = 0, kept.m_panics = kept.m_is_drained = false, kept.m_drains_from = -1;
#endif
            ai = std::make_unique<TheAI>(), walks = std::make_unique<Walks>();
            if (hers) game_entities().m_stepped.forget(*hers);
            entity = std::make_unique<CEntity>(), hers = std::make_unique<CEntity>();
            hers->name = StringId("some"), game_entities().m_stepped.add(hers->name, hers.get());
            life = std::make_unique<Life>(), her_life = std::make_unique<Life>();
            auto& effects = *new CFXComponent;               // these stay
            effects.entity = entity.get(), entity->ways[size_t(Way::kFX)] = &effects;
            entity->ways[size_t(Way::kLife)] = life.get(), entity->ways[size_t(Way::kAI)] = ai.get(), hers->ways[size_t(Way::kLife)] = her_life.get();
            CCharClassAIComponent& its = next() ? static_cast<CCharClassAIComponent&>(tree) : idle;
            its.m_sleeps_out_of_view = next();
            its.m_crazy_place = {1, 2, 3}, its.m_crazy_angles = {4, 5, 6}, its.m_electrified_place = {7, 8, 9}, its.m_electrified_angles = {10, 11, 12};
            navigation = next() ? std::make_unique<CAINavigationComponent>() : nullptr;
            ai->by_speed = next(), walks_so.motion_speed = real();
            walks->take_settings(&walks_so, false), walks->entity = entity.get();
            entity->ways[size_t(Way::kMovement)] = entity->ways[size_t(Way::kEnemyMovement)] = walks.get(), entity->ways[size_t(Way::kAINavigation)] = navigation.get();
            if (navigation) navigation->take_settings(&goes_so, false), navigation->entity = entity.get();
            files.reset(), files = std::make_unique<BehaviorTreeFiles>(devices);
            tree.m_tree = StringId("");
            tree.m_presets = idle.m_presets = 0;
            if (words >> text) sent->data = bytes_in(text), tree.m_tree = StringId("a.bmtre"), tree.after_reading();
            ai->take_settings(&its, false);
            ai->entity = entity.get();
            names = {"", "bImpacted", "bDamaged", "bEntityImpacted", "fAccumulatedDamage", "fEnough", "fCrazyTime", "iCount", "bYes", "sText", "sNew", "eKind", "vPlace", "InitialPos", "fLeft", "fRight", "fDirX"};
            tags.clear(), joint_now = {0, 0, 0};
        } else if (what == "there") {            // how things are around it
            entity->on = next(), ai->is_enabled = next(), entity->waits_for_group = next();
            entity->ways[size_t(Way::kAnimation)] = next() ? &animation : nullptr;
            entity->ways[size_t(Way::kModelUpdater)] = next() ? &looks : nullptr;
            looks.out = next(), on_screen_now = next();
            life->m_state = CLifeComponent::State(next()), her_life->m_state = CLifeComponent::State(next());
            const uint32_t who = next();
            game_entities().m_player = who == 0 ? EntityHandle() : EntityHandle(who == 1 ? hers.get() : entity.get());
            entity->steps_taken = next();
#ifdef LARVAE
            its_life.m_state = life->m_state, entity->ways[size_t(Way::kLife)] = &its_life;
#endif
            const float x = real(), y = real(), z = real();
            entity->place.put_at({x, y, z});
            const float her_x = real(), her_y = real(), her_z = real();
            hers->place.put_at({her_x, her_y, her_z});
            tags.clear();
            while (words >> text) {
                for (char& c : text) c = c == '_' ? ' ' : c;
                tags.insert(text);
            }
        } else if (what == "level") {            // its paths: how many presets there are, a seed, and for each path a name, how many lines, and for each how many places
            idle.m_presets = tree.m_presets = next(), crt::seed_random(next());
            scenario = next() ? std::make_unique<Scenario>(game_entities(), StringId("a"), StringId("b")) : nullptr;
            game_entities().m_scenario = scenario.get();
            for (uint32_t left = next(); left--;) {
                words >> text;
                LevelPath path{StringId(text.c_str()), std::vector<std::vector<Vector3>>(next())};
                for (auto& line : path.lines) {
                    line.resize(next());
                    for (Vector3& at : line) at.x = real(), at.y = real(), at.z = real();
                }
                if (scenario) scenario->m_paths.push_back(std::move(path));
            }
        } else if (what == "ways") {             // where the level's creatures can go, as its file has it, and which polygons are closed; whether it goes through those; its collider
            words >> text;
            ways = std::make_unique<NavMesh>(), g_nav_mesh = ways.get();
            if (!ways->read(bytes_in(text), nullptr)) return 1;
            idle.m_through_blocks = tree.m_through_blocks = next();
            const bool has_one = next();
            body.m_bounds.least.x = real(), body.m_bounds.least.y = real(), body.m_bounds.most.x = real(), body.m_bounds.most.y = real();
            body.m_bounds_are_old = false;
            walks->m_usual = has_one ? &body : nullptr;
            for (uint32_t left = next(); left--;) ways->m_polygons[next()].m_open = false;
        } else if (what == "closes") {           // or opens: a polygon; whether it follows one that is good, and how many hear of the next
            NavPolygon& its = ways->m_polygons[next()];
            its.set_open(next());
            const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
            std::printf("heard %d %zu\n", follows && follows->path(), ways->m_told.size());
        } else if (what == "choose") {
            ai->m_preset = next();
            const LevelPath* const path = ai->choose_path();
            std::printf("chose %s\n", path ? path->name.c_str() : "none");
        } else if (what == "ground") {           // its path along the ground, whether that is closed, how far it was to go, whether the target is reached, and a setting that is a place
            ai->m_path.clear();
            ai->m_reached = next(), ai->m_most_after = real(), ai->m_most_before = real();
            tree.m_crazy_place.x = real(), tree.m_crazy_place.y = real(), tree.m_crazy_place.z = real();
            ai->m_path.m_closed = next();
            for (uint32_t left = next(); left--;) {
                const float x = real(), y = real();
                ai->m_path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "thinks") {           // its tree alone, as one that goes along the ground
            tree.m_follows = CCharClassAIComponent::Follows::kGround;
            if (CBehaviorTree* const its = tree_of(*ai)) its->step(real());
            tree.m_follows = CCharClassAIComponent::Follows::kNothing;
            std::printf("looks %x %d\n", bits(entity->place.angles().y), entity->was_turned);
        } else if (what == "crawl") {            // all that goes by its path: what its settings, its AI, its movement and its target's keep, the boxes, the wall between them, and the path
            g_level_shapes = &level, ai->says_path = true;
            tree.m_follows = CCharClassAIComponent::Follows(next()), walks_so.along_ground = next();
            ai->m_reached = next(), ai->m_reached_for = real(), ai->m_target_side = int32_t(next()), ai->m_path_is_limited = next(), ai->m_before_impact = real();
            walks->walk.m_line = int32_t(next()), walks->walk.m_onward = next(), walks->walk.m_goes_back = next(), walks->look = {real(), real(), real()};
            her_moves.kept_touch.m_collider = next() ? Handle<Collider>(&her_box) : Handle<Collider>();
            her_moves.kept_touch.m_contact.m_at.x = real(), her_moves.kept_touch.m_contact.m_at.y = real();
            hers->ways[size_t(Way::kMovement)] = hers->ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = hers.get();
            const float half = real(), high = real(), her_half = real(), her_high = real();
            box(own_box, {-half, 0}, {half, high}), box(her_box, {-her_half, 0}, {her_half, her_high});
            walks->m_usual = &own_box, her_moves.m_usual = &her_box;
            const float left = real(), down = real(), right = real(), up = real();
            box(wall, {left, down}, {right, up}), wall.find_bounds();
            level.m_space.sort();
            ai->m_path.clear();
            ai->m_path.m_closed = next();
            for (uint32_t each = next(); each--;) {
                const float x = real(), y = real();
                ai->m_path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t each = next(); each--;) ai->m_path.m_lengths.append(real());
        } else if (what == "crawls") {           // its tree alone
            if (CBehaviorTree* const its = tree_of(*ai)) its->step(real());
            std::printf("looks %x %d\n", bits(entity->place.angles().y), entity->was_turned);
        } else if (what == "lately") {           // for gotos.py: a seed, seconds since its path was made and left of its being electrified, how wide the two are, which lines of its path are blocks, and whether and where its spawn point is; its target has its parts too
            crt::seed_random(next());
            ai->m1B8 = real(), ai->m_electrified_for = real(), entity->mC0 = real(), hers->mC0 = real();
            for (uint32_t blocks = next(), i = 0; i < ai->m_path.m_points.size(); ++i) ai->m_path.m_points.begin()[i].of = blocks >> i & 1 ? GroundPath::Of::kBlock : GroundPath::Of::kWall;
            entity->made_by = StringId(next() ? "its point" : "");
            {
                const float x = real(), y = real();
                maker.place.put_at({x, y, 0});
            }
            tree.m_electrified_end_action = StringId("ends");
            hers->ways[size_t(Way::kAI)] = ai.get(), hers->ways[size_t(Way::kEnemyMovement)] = walks.get();
        } else if (what == "flies") {            // for within.py: how it turns, how fast it is, whether its AI is ignored, and the name of what plays
            walks_so.turns_as_it_moves = next(), walks_so.least_speed_to_turn = real(), walks_so.full_speed_to_turn = real(), walks_so.most_turn_y = real(), walks_so.most_turn_z = real();
            walks->how_much = real(), ai->m_speed_factor = real(), ai->m_ignored = next();
            words >> text;
            action.name = StringId(text.c_str()), animation.m_tree = &plays;
        } else if (what == "within") {           // an order to stay within a path: whether it is all, and what it says, each or not
            NavigationOrder order;
            order.kind = NavigationOrder::Kind::kWithinPath;
            const bool every = next(), much = next();
            const float how_much = real();
            words >> text;
            if (much) order.how_much = how_much;
            const LevelPath* const path = find(scenario->m_paths, StringId(text.c_str()));
            if (next()) order.within.path = path;
            const auto along = WithinOrder::Along(next());
            if (next()) order.within.along = along;
            const bool to_place = next();
            if (next()) order.within.to_place = to_place;
            const float x = real(), y = real(), z = real();
            if (next()) order.within.place = Vector3{x, y, z};
            navigation->order(order, every);
        } else if (what == "speed") {
            const Vector3& turned = entity->place.angles();
            std::printf("speed %x turned %x %x %x\n", bits(ai->m_speed_factor), bits(turned.x), bits(turned.y), bits(turned.z));
#ifdef LARVAE
        } else if (what == "circle") {           // asked by the other side, so that both are told of the same: what its own meets
            ShortTouchList touches;
            cave.m_space.test_shape(uint16_t(next()), *own_circle.m_shape, own_circle.m_place, &touches);
            for (uint32_t i = 0; i < touches.m_count; ++i) {
                const Touch& each = touches.m_touches[i];
                std::printf("%d %x", int(std::ranges::find(all, each.m_collider.get()) - all.begin()), each.m_edge);
                for (const float value : {each.m_contact.m_at.x, each.m_contact.m_at.y, each.m_contact.m_at.z, each.m_contact.m_normal.x, each.m_contact.m_normal.y, each.m_contact.m_normal.z}) std::printf(" %x", bits(value));
                std::printf(" %x\n", unsigned(each.m_contact.m_says));
            }
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "damage") {
            words >> text;
            std::printf("%x\n.\n", bits(attack_damage(text.c_str()))), std::fflush(stdout);
            continue;
        } else if (what == "line") {
            const uint32_t layers = next();
            const Vector2 from{real(), real()}, to{real(), real()};
            std::printf("%d\n.\n", cave.m_space.test_line(uint16_t(layers), {from, to, plane::minus(to, from)}, nullptr)), std::fflush(stdout);
            continue;
        } else if (what == "cave") {             // the rock's corners, and of each circle where it is and how large
            g_level_shapes = &cave, entity->group = scenario.get();
            entity->ways[size_t(Way::kCollision)] = &its_colliders, its_colliders.entity = entity.get();
            entity->ways[size_t(Way::kFrozen)] = &ice, ice.entity = entity.get(), hers->ways[size_t(Way::kModelUpdater)] = &her_looks, entity->actor_class = &kind;
            its_life.entity = entity.get();
            auto& polygons = static_cast<PolygonsShape&>(*rock.m_shape);
            polygons.m_polygons.clear(), polygons.m_polygons.append(Polygon{}), polygons.m_bounds_are_old = true;
            Polygon& one = polygons.m_polygons.begin()[0];
            one.m_closed = true;
            for (uint32_t left = next(); left--;) {
                Polygon::Corner corner;
                corner.at.x = real(), corner.at.y = real();
                one.m_corners.append(corner);
            }
            for (Collider* const each : circles) {
                each->m_place.rows[0][3] = real(), each->m_place.rows[1][3] = real();
                static_cast<CircleShape&>(*each->m_shape).m_radius = real();
            }
            for (Collider* const each : all) each->m_bounds_are_old = true, each->find_bounds();
            cave.m_space.sort();
        } else if (what == "held") {             // who holds her: 1 itself, 2 another; since when nobody does, whether she panics, from when on she is drained, whether she was told that she is, the time, and whether a bomb met it
            forget_kept_player();
            const uint32_t by = next();
            CPlayerInfo& kept = player_info();
            kept.m_held_by = by == 1 ? entity.get() : by ? hers.get() : nullptr, kept.m_free_for = real(), kept.m_panics = next(), kept.m_drains_from = real(), kept.m_is_drained = next();
            g_game->m_game_time = real(), its_life.was_bombed();
            if (next()) its_life.lets_through(kBomb, nullptr);
        } else if (what == "ball") {             // how she goes about as the ball; 0: she isn't
            const uint32_t way = next();
            ball->entity = hers.get(), ball->moves_as = BallWay(way);
            hers->ways[size_t(Way::kMorphBallMovement)] = way ? ball : nullptr;
        } else if (what == "larva") {            // whether it is frozen, what its class says, what its movement stops at, whether its target may be somewhere else than its point says, and the Metroids after her
            ice.m_state = CFrozenComponent::State(next()), kind.mE8 = real(), walks->stopping_too = uint16_t(next());
            entity->made_by = StringId(next() ? "its point" : "");
            g_game->m_metroids_after_her = int32_t(next()), own_circle.m_place.rows[0][3] = entity->place.place().x, own_circle.m_place.rows[1][3] = entity->place.place().y, own_circle.find_bounds();
        } else if (what == "repels") {           // an order to steer: whether it is all, the path, and what else it says
            NavigationOrder order;
            order.kind = NavigationOrder::Kind::kSteer;
            const bool every = next();
            words >> text;
            const LevelPath* const path = find(scenario->m_paths, StringId(text.c_str()));
            const auto some = [&](auto& it) { const bool given = next(); const float its = real(); if (given) it = its; };
            const auto flag = [&](auto& it) { const bool given = next(); const uint32_t its = next(); if (given) it = its; };
            if (next()) order.follow.path = path;
            if (next()) order.follow.type = PathOrder::Type(next()); else next();
            some(order.how_much), some(order.follow.reached_at), some(order.follow.change_a_second);
            SteerOrder& so = order.steer;
            some(so.turns_back_by), some(so.turns_back_below), flag(so.turns_at_once), flag(so.ends), flag(so.keeps_off), some(so.keeps_off_beyond), some(so.keeps_off_by), flag(so.keeps_off_others), flag(so.others),
                some(so.keeps_off_others_by), flag(so.brakes_before), flag(so.is_slow_after), some(so.brakes_by), some(so.brakes_within), flag(so.stops_at_last);
            navigation->order(order, every);
        } else if (what == "met") {              // a hit: what of, how much, and seconds since the last
            auto& numbers = CTunableCharClassMetroidAIComponent::s_tunable;
            numbers.weapon_boost = 3, numbers.plasma_beam_charge = 0.3f, numbers.missile = 1.7f, numbers.super_missile = 5;
            Hit hit;
            hit.m_kinds = next(), hit.m_damage = real(), ai->m2C8 = real(), ai->m_doors_are_shut = next();
            const KindOfSettings its;
            std::printf("ignores %d asks %d struck %d passes %d\n", its.ignores(*entity, hit), its.asks_about(*entity, hit), int(its.struck(*entity)), int(its_life.lets_through(hit.m_kinds, nullptr)));
            const int answers = int(ai->met_hit(hit));
            std::printf("answers %d %x\n", answers, bits(hit.m_damage));
#endif
#ifdef AUTOADS
        } else if (what == "met") {              // the black one alone: a robot's is in tests/world/wallfires.py
            static CAutoadBlackAIComponent black;
            Hit hit;
            const bool slept = std::exchange(entity->sleeps, bool(next()));
            black.entity = entity.get(), black.m_may_sleep = next();
            const int answers = int(black.met_hit(hit));
            std::printf("answers %d sleeps %d %d\n", answers, entity->sleeps, black.m_may_sleep), entity->sleeps = slept;
        } else if (what == "knows") {            // what an autoad keeps, how high Samus's box is, whether she is the ball or jumps, and the line that it goes along
            static Collider her_body;
            tree.m_detection_radius = real();
            game_entities().m_second_player = next() ? EntityHandle(hers.get()) : EntityHandle();
            her_body.m_bounds.least.y = real(), her_body.m_bounds.most.y = real(), her_body.m_bounds_are_old = false;
            her_moves.m_hittable = &her_body;
            if (next()) tags.insert("Jumps");
            ai->m_unseen_for = real(), ai->m_off_screen_for = real();
            ai->m_last_reached.x = real(), ai->m_last_reached.y = real(), ai->m_last_reached.z = real();
            ai->m_detected = next();
            walks->walk.m_on_curve = next();
            for (Vector2* const each : {&walks->walk.m_way, &walks->walk.m_now.from, &walks->walk.m_now.to}) each->x = real(), each->y = real();
            animation.m_place = next() ? 1 : 0;
            ai->m_values.set(CAIComponent::section(), StringId("bDetected"), false), names.insert({"bDetected", "v3LastReachablePos", "fNowhere"});
        } else if (what == "detects") {
            ai->set_detected(next());
        } else if (what == "begins") {
            ai->begin_play();
        } else if (what == "lands") {
            ai->on_ground_again();
        } else if (what == "strikes") {          // its attack: the settings of it, whether it may be chosen when all that every attack asks is so, and the wave
            KindOfSettings its;
            its.m_detection_radius = real(), its.m_damage_radius = real(), its.m_expands_for = real(), its.m_stays_for = real(), its.m_reaction_radius = real();
            CTunableCharClassAttackComponent::s_tunable.set_defaults();
            its.m_damage = String("fDamageAutoadShockwave"), its.m_aeion = String("fDamageSEAutoadShockwave"), its.m_disables = String("fDamageAutoadDisableTime");
            its.add_attacks();
            const CCharClassAutoadShockwaveAttack& so = its.m_shockwave;
            std::printf("'%s' '%s' %d %x %d %d %x %d %d %x %x %x %x %x", so.m_name.c_str(), so.m_action.c_str(), int(so.m_flying), bits(so.m_after_begin), int(so.m_sight), so.m_on_screen, bits(so.m_on_screen_for), so.m_after_pause,
                        so.m_reaches_target, bits(so.m_most_distance), bits(so.m_radius), bits(so.m_expands_for), bits(so.m_stays_for), bits(so.m_reaction_radius));
            const auto& preset = dynamic_cast<const CAttackPreset_Default&>(**so.m_presets.begin());
            std::printf(" pauses %x %x %d\n", bits(preset.m_least_pause), bits(preset.m_most_pause), preset.m_looks_to_target);
            CAutoadShockwaveAttack attack;
            attack.m_entity = entity.get(), attack.take_settings(&so);
            const ShockWave wave = attack.wave();
            std::printf("wave '%s' %x all %d side %u at %x %x %x %d %x %x %x aeion %d %x disables %d %x\n", wave.m_actor.c_str(), bits(wave.m_hit.m_damage), wave.m_reaches_all, wave.m_side, bits(wave.m_at.x), bits(wave.m_at.y),
                        bits(wave.m_at.z), wave.m_on_floor, bits(wave.m_most), bits(wave.m_seconds), bits(wave.m_stays), wave.m_aeion.has_value(), bits(wave.m_aeion.value_or(0)), wave.m_disables_for.has_value(),
                        bits(wave.m_disables_for.value_or(0)));
            CAutoadAIComponent another;                  // of which every attack is allowed that a pause allows
            another.m198 = 1.0f, another.m1A4 = real();
            const EntityHandle player = std::exchange(game_entities().m_player, EntityHandle());
            CComponent* const has = std::exchange(entity->ways[size_t(Way::kAI)], &another);
            CComponent* const goes = std::exchange(entity->ways[size_t(Way::kMovement)], nullptr);
            AttackAsked asked;
            asked.m_own = entity.get();
            std::printf("may %d\n", attack.may_be_chosen(asked, 0));
            entity->ways[size_t(Way::kAI)] = has, entity->ways[size_t(Way::kMovement)] = goes, game_entities().m_player = player;
#endif
        } else if (what == "side") {             // a moheek is pushed
            keep_side(*ai);
        } else if (what == "asks") {             // how far off its target is along the path, whether it sees it, and whether that is there
            for (const bool only_ahead : {false, true})
                for (const bool unreached : {false, true}) std::printf("distance %x\n", bits(ai->path_distance(only_ahead, unreached)));
            std::printf("sees %d %d\n", ai->sees(Sight::kPosition), ai->sees(Sight::kFrontAndBack));
            bool reached = false, is_there = false;
            int32_t side = 0;
            ai->look_for_target(&reached, &is_there, &side);
            std::printf("target %d %d %d\n", reached, is_there, side);
        } else if (what == "was_hit") {          // seconds since then, and those in which its target could be reached
            ai->m_since_impact = real(), ai->m_reached_for = real();
        } else if (what == "hears") {            // of a step of its movement
            const auto how = StepListener::How(next());
            std::printf("told %u\n", walks->listeners.size());
            for (StepListener* const each : walks->listeners) each->stepped(how);
        } else if (what == "poke") {
            for (float* const each : {&ai->m1A4, &ai->m_since_hurt, &ai->m_since_impact, &ai->m1B4, &ai->m1B8, &ai->m1D4, &ai->m2C4, &ai->m2C8, &ai->m2CC, &ai->m_since_electrified, &ai->m_electrified_for, &ai->m8C4,
                                      &ai->m8CC, &ai->m_ignored_for})
                *each = real();
            ai->m_was_impacted = next(), ai->m49 = next(), ai->m8C0 = next(), ai->m8C8 = next(), ai->m_ignored_for_time = next();
        } else if (what == "link") {             // which state follows when: from, on what, to
            auto& states = ai->m_states->m_states;
            auto& from = dynamic_cast<CAIState&>(*states[1]);
            const uint32_t when = next();
            const Handle<CAIBaseState> to(states[next()].get());
            (when == 0 ? from.m_when_dead : when == 1 ? from.m_when_target_dead : when == 2 ? from.m_when_ignored : dynamic_cast<CAIIdleState&>(from).m_after) = to;
        } else if (what == "start") {
            ai->start();
        } else if (what == "pre_begin_play") {
            ai->pre_begin_play();
        } else if (what == "renew") {
            ai->renew();
        } else if (what == "came") {
            ai->came_from_point();
        } else if (what == "put_away") {
            ai->put_away();
        } else if (what == "step") {
            ai->step(real());
        } else if (what == "turned_off") {
            ai->turned_off();
        } else if (what == "died") {
            ai->died({});
        } else if (what == "goes") {
            navigation->step(real());
        } else if (what == "turned") {
            const Vector3 angles{0, real(), 0};
            entity->place.take_angles(angles), navigation->turned(angles);
        } else if (what == "order") {
            NavigationOrder order;
            order.kind = NavigationOrder::Kind(next());
            const bool every = next(), looks = next(), much = next(), where = next();
            Vector3 look, place;
            look.x = real(), look.y = real(), look.z = real();
            const float how_much = real();
            place.x = real(), place.y = real(), place.z = real();
            if (looks) order.look = look;
            if (much) order.how_much = how_much;
            if (where) order.place = place;
            navigation->order(order, every);
        } else if (what == "follow") {           // an order to follow a path: whether it is all, the path, and what else it says
            NavigationOrder order;
            order.kind = NavigationOrder::Kind::kFollowPath;
            const bool every = next();
            words >> text;
            const LevelPath* path = scenario ? find(scenario->m_paths, StringId(text.c_str())) : nullptr;
            const auto some = [&](auto& it) { const bool given = next(); const float its = real(); if (given) it = its; };
            if (next()) order.follow.path = path;
            if (next()) order.follow.type = PathOrder::Type(next()); else next();
            some(order.how_much), some(order.follow.reached_at), some(order.follow.looks_ahead), some(order.follow.change_a_second);
            if (next()) order.follow.looks_up = CCharClassAINavigationComponent::LooksUp(next()); else next();
            some(order.follow.full_look_up_at), some(order.follow.most_look_up);
            const bool toward = next();
            const float x = real(), y = real(), z = real();
            if (toward) order.follow.begins_toward = Vector3{x, y, z};
            if (next()) order.follow.ignores_collision = next(); else next();
            some(order.follow.radius_offset);
            if (next()) order.follow.looks_to_path = next(); else next();
            navigation->order(order, every);
        } else if (what == "acts") {             // the tags of another action
            tags.clear();
            while (words >> text) std::replace(text.begin(), text.end(), '_', ' '), tags.insert(text);
        } else if (what == "at") {               // where it is, which way it looks, how fast it was, and where its joint is
            const float x = real(), y = real(), z = real(), angle = real();
            entity->place.put_at({x, y, z}), entity->place.take_angles({0, angle, 0}), entity->was_turned = false;
            put_seen_near(*entity, seen, false);
            walks->real_speed_length = real();
            joint_now.x = real(), joint_now.y = real(), joint_now.z = real();
        } else if (what == "nav_begins") {
            navigation->pre_begin_play();
        } else if (what == "nav_renews") {
            navigation->renew();
        } else if (what == "may_go") {
            if (const NavigationMode* const mode = navigation->mode()) {
                Vector3 from = mode->m_place, to = from, out{0, 0, 0};
                from.x += real(), from.y += real(), from.z += real(), to.x += real(), to.y += real(), to.z += real();
                const bool yes = mode->may_go(from, to, &out);
                std::printf("may %d %x %x %x\n", yes, bits(out.x), bits(out.y), bits(out.z));
            }
        } else if (what == "electrify") {
            ai->electrify(real());
        } else if (what == "calls") {            // a function by its name, with what an actor file or a script gives it
            FunctionCall call;
            words >> text;
            call.function = StringId(text.c_str());
            words >> text;
            for (const uint8_t byte : bytes_in(text)) call.arguments.write(&byte, 1);
            call.arguments.move_to(0);
            call_function(*ai, call.function, call.arguments);
            if (words >> text) names.insert(text);
        }
        show(*ai, *entity);
        if (navigation) show_way(*navigation, *walks);
#ifdef AUTOADS
        std::printf("autoad %d %x %x %x %x goes by '%s'\n", ai->m_detected, bits(ai->m_unseen_for), bits(ai->m_last_reached.x), bits(ai->m_last_reached.y), bits(ai->m_last_reached.z), walks->side_walk.c_str());
#endif
#ifdef LARVAE
        std::printf("ball %d\n", hers && hers->ways[size_t(Way::kMorphBallMovement)] ? int(ball->moves_as) : 0);
        std::printf("larva %d %d %d %d drifts %x moves %x %x\n", ai->m_doors_are_shut, ai->m_is_counted, ai->m_is_after_her, g_game->m_metroids_after_her, bits(entity->drift_factor), bits(walks->real_speed.x), bits(walks->real_speed_length));
        const CPlayerInfo& kept = player_info();
        std::printf("held %d %x %d %x %d\n", !holds_player() ? 0 : holds_player() == entity.get() ? 1 : 2, bits(kept.m_free_for), kept.m_panics, bits(kept.m_drains_from), kept.m_is_drained);
#endif
        show_values(*ai, names);
        std::puts(".");
        std::fflush(stdout);
    }
}
