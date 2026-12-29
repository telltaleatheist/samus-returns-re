// The ramulken, on the requests of tests/world/ramulkens.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/ramulken_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }
std::string tags;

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
template <class Of>
struct Turning : Of {
    bool turn_round(bool only_after) override { return std::printf("turns %d\n", only_after), true; }
};
struct Creature {                                    // the settings belong to it
    CCharClassRamulkenAIComponent settings;
    Turning<CEnemyMovement> moves;
    Turning<CSideEnemyMovement> side;
    CRamulkenAIComponent ai;
    CAINavigationComponent navigation;
    CFrozenComponent ice;
    CAIAttackComponent attacks;
    CRamAttack other;
};

void say_state(Creature& now) {
    static const StringId kSide("fDirX");
    const CRamulkenRushAttack& rush = now.ai.m_rush;
    std::printf("rush");
    say(rush.m_at), std::printf(" %x", bits(rush.m_gone)), say(rush.m_to);
    std::printf(" ends %d left %x hears %u\n", rush.m_is_ending, uint32_t(rush.m_left), now.moves.listeners.size() + now.side.listeners.size());
    float side = 0;
    now.ai.m_values.get(CAIComponent::section(), kSide, &side);
    std::printf("side %x since %x as '%s' '%s'\n", bits(side), bits(now.ai.m_since_impact), now.ice.m_action.c_str(), now.ice.m_thaw_action.c_str());
}

constexpr float kBefore = 99.0f;                     // where it was told to look before: an order that is all there is has it forget that

void begin_order(CAINavigationComponent& navigation) {
    auto& mode = dynamic_cast<StandingMode&>(const_cast<NavigationMode&>(*navigation.mode()));
    mode.m_order.look = Vector3{kBefore, 0, 0}, mode.m_to_stand.how_much.reset();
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

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) {
    std::string name(tag);
    for (char& each : name) if (each == ' ') each = '_';
    return tags == name;
}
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
    LevelShapes level;                               // nothing in it is in the way
    CCharClassEnemyMovement walks;
    walks.along_ground = true;
    CCollisionComponent colliders;
    colliders.m_rows.resize(2);
    for (ColliderRow& row : colliders.m_rows) row.m_collider = std::make_unique<Collider>();
    Collider stranger;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto give = [&entity](Way way, CComponent* part) { entity.ways[size_t(way)] = part; };
        const auto around_hit = [&](uint32_t how) {
            give(Way::kCollision, how & 1 ? &colliders : nullptr), give(Way::kAIAttack, how & 2 ? &now->attacks : nullptr);
            now->attacks.m_attack = how & 8 ? &now->ai.m_rush : how & 16 ? static_cast<CAttack*>(&now->other) : nullptr;
            now->settings.m_dies_of_spider_boost = how & 32;
            now->ice.m_state = how & 64 ? CFrozenComponent::State::kFrozen : CFrozenComponent::State::kNot;
        };
        if (now) begin_order(now->navigation);
        if (what == "new") {
            entity.ways = {}, hers.ways = {}, tags = "";
            now = std::make_unique<Creature>();
            CCharClassRamulkenAIComponent& own = now->settings;
            own.set_defaults();
            for (float* const each : {&own.m_goes, &own.m_goes_last, &own.m_after_thrown, &own.m_near_after_thrown, &own.m_reached_behind}) *each = words.real();
            own.m_rushes = int32_t(words.next()), own.m_least_before_turn = words.real(), own.m_past_before_turn = words.real();
            own.add_attacks();
            now->ai.take_settings(&own, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->side), static_cast<CComponent*>(&now->ice)}) each->entity = &entity;
            now->navigation.pre_begin_play();
            now->navigation.order({.kind = NavigationOrder::Kind::kStand}, true);
            now->ai.m_rush.m_entity = &entity;
            now->ai.m_values.set(CAIComponent::section(), StringId("fDirX"), 1.0f);
            now->moves.its = now->side.its = &walks;
            const CCharClassRamulkenRushAttack& its = own.m_rush;
            const CRamulkenRushAttack& rush = now->ai.m_rush;
            std::printf("'%s' '%s' %d %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance,
                                     its.m_least, its.m_most, its.m_reached_for, its.m_goes, its.m_goes_last, its.m_reached_behind}) std::printf(" %x", bits(each));
            std::printf(" %x %x %x %d %d %d\npreset", uint32_t(its.m_rushes), bits(its.m_least_before_turn), bits(its.m_past_before_turn), its.m_only_as_far, its.m_only_ahead, its.m_not_at_corners);
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &rush, rush.m_its == &its, rush.m_its_ram == &its, rush.m_its_rush == &its);
            std::printf("ai %d %d %d\n", own.m_leaves_path, own.m_same_from_both_sides, int(own.m_follows));
        } else if (what == "around") {
            const uint32_t how = words.next();
            tags = words.text();
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector(), look = words.vector();
            hers.place.put_at(there);
            Matrix stands = entity.place.matrix();
            for (int row = 0; row < 3; ++row) stands.rows[row][2] = (&look.x)[row];
            entity.place.m_matrix = stands;
            entity.place.put_at(here);
            entity.place.m_angles = angles, entity.place.m_known |= ObjectPlace::kAngles | ObjectPlace::kMatrix;
            CEnemyMovement& moves = how & 1 ? static_cast<CEnemyMovement&>(now->side) : now->moves;
            give(Way::kAI, &now->ai), give(Way::kMovement, how & 4096 ? &moves : nullptr), give(Way::kEnemyMovement, &moves), give(Way::kAnimation, &animation);
            give(Way::kAINavigation, how & 4 ? &now->navigation : nullptr), give(Way::kFrozen, how & 2048 ? &now->ice : nullptr);
            game_entities().m_player = EntityHandle(how & 1024 ? &hers : nullptr);
            g_level_shapes = how & 2 ? &level : nullptr;
            for (CEnemyMovement* const each : {static_cast<CEnemyMovement*>(&now->moves), static_cast<CEnemyMovement*>(&now->side)}) each->look = look, each->walk.m_onward = how & 8, each->walk.m_goes_back = how & 16;
            now->ai.m_reached = how & 32, now->ai.m_on_screen_for = 5, now->ai.m198 = 2, now->ai.m_since_impact = 5;
            now->ai.m_reached_for = words.real();
            moves.walk.m_line = int32_t(words.next());
            now->ai.m_path.clear();
            now->ai.m_path.m_closed = how & 512;
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                now->ai.m_path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = words.next(); left--;) now->ai.m_path.m_lengths.append(words.real());
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            asked.m_minds_look = words.next();
            now->ai.m_rush.m_left = int32_t(words.next());
            const bool may = now->ai.m_rush.may_be_chosen(asked, 0);
            std::printf("may %d minds %d\n", may, asked.m_minds_look);
        } else if (what == "begins" || what == "step" || what == "ends") {
            const float x = words.real(), y = words.real();
            now->moves.walk.m_at = now->side.walk.m_at = {x, y};
            CRamulkenRushAttack& rush = now->ai.m_rush;
            if (what == "begins") rush.begins(); else if (what == "step") rush.step(0); else rush.ends();
            say_order(now->navigation), say_state(*now);
        } else if (what == "stepped") {
            now->ai.m_rush.stepped(StepListener::How(words.next()));
            say_order(now->navigation), say_state(*now);
        } else if (what == "hit") {
            const uint32_t how = words.next();
            around_hit(how);
            Hit hit;
            hit.m_kinds = words.next();
            const std::string kind = words.text();
            colliders.m_rows[1].m_kind = StringId(kind.c_str());
            hit.m_touched = how & 4 ? kind.empty() ? &stranger : colliders.m_rows[1].m_collider.get() : nullptr;
            now->ai.m_was_impacted = false;
            const HitResult comes = now->ai.met_hit(hit);
            std::printf("comes %d was hit %d\n", int(comes), now->ai.m_was_impacted);
            now->ice.m_state = CFrozenComponent::State::kNot;
            say_order(now->navigation), say_state(*now);
        } else if (what == "struck") {
            around_hit(words.next());
            std::printf("struck %d\n", int(now->settings.struck(entity)));
            now->ice.m_state = CFrozenComponent::State::kNot;
        } else if (what == "thrown") {
            now->settings.m_follows = CCharClassAIComponent::Follows(words.next());
            entity.place.m_matrix.rows[0][1] = words.real(), entity.place.m_matrix.rows[1][1] = words.real();
            CComponent* const moves = entity.way(Way::kEnemyMovement);
            give(Way::kEnemyMovement, nullptr);
            game_entities().m_player = EntityHandle(&hers);
            now->ai.thrown_back(hers, words.next());
            give(Way::kEnemyMovement, moves);
            now->settings.m_follows = CCharClassAIComponent::Follows::kWalls;
            say_order(now->navigation);
            std::printf("thrown %x %x\n", bits(now->ai.m2C4), now->ai.m_thrown_by);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
