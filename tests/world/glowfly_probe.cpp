// A glowfly's AI, on the requests of tests/world/glowfly.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/behavior/behaviors.h"
#include "game/behavior/glowfly_behaviors.h"
#include "game/behavior/path_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/screen_point.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/glowfly_ai.h"
#include "game/world/glowfly_parts.h"
#include "game/world/level_shapes.h"
#include "game/world/player_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::set<std::string> tags;
std::string playing;
bool on_screen_now = false;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};
struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
struct Moves : CGlowflyMovementComponent {
    using CGlowflyMovementComponent::walking_action;
    bool turn_round(bool only_after) override { return std::printf("turns round %d\n", only_after), true; }
};
struct Life : CEnemyLifeComponent {
    void die(bool with_action, bool by_player) override { std::printf("dies %d %d\n", with_action, by_player); }
};
struct Creature {                                    // the settings belong to it
    CCharClassGlowflyAIComponent settings;
    CCharClassGlowflyMovementComponent moves_so;
    CGlowflyPuzzleAIComponent ai;
    Moves moves;
    CGlowflyFrozenComponent frozen;
    Life life;
};

void say_settings(const CCharClassGlowflyExplodeAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_sight));
    for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance,
                             its.m_bursts_within, its.m_unseen_most, its.m_unreached_most, its.m_seen_first})
        std::printf(" %x", bits(each));
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    std::printf("\npreset %u", its.m_presets.size());
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) { return entity.way(Way::kAnimation) && (std::printf("plays %s %x %d\n", name, flags, frame), true); }
bool msr::game::has_action(const CEntity&, const char* name) { return tags.contains(std::string("Has_") + name); }
bool msr::game::plays_action(const CEntity& entity, const char* name) { return entity.way(Way::kAnimation) && playing == name; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3&) { return on_screen_now; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    CAnimationComponent animation;
    CCollisionComponent colliders;
    colliders.entity = &entity;
    Collider& bomb = *(colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>());
    Collider hittable;
    for (Collider* const each : {&bomb, &hittable}) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = {-10, -10}, box->m_most = {10, 10};
        each->m_shape = std::move(box);
    }
    Hers her_moves;
    const Handle<Collider> floor(new Collider);
    Collider usual;
    usual.m_shape = std::make_unique<BoxShape>();
    LevelShapes level;                               // nothing in it is in the way
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        CGlowflyPuzzleAIComponent* const ai = now ? &now->ai : nullptr;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            CCharClassGlowflyAIComponent& its = now->settings;
            its.m_bursts_within = words.real(), its.m_unseen_most = words.real(), its.m_unreached_most = words.real(), its.m_seen_first = words.real();
            its.add_attacks();
            now->ai.take_settings(&its, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen), static_cast<CComponent*>(&now->life)}) each->entity = &entity;
            now->ai.m_explode.m_entity = &entity;
            now->ai.m_keeps_path = true;             // it is given one, and doesn't look for it
            now->moves_so.walking_front = StringId("walk"), now->moves_so.walking_relax = StringId("relax");
            now->moves.its = &now->moves_so;
            say_settings(its.m_explode);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector();
            now->moves.kept_touch.m_contact.m_at = words.vector(), her_moves.kept_touch.m_contact.m_at = words.vector();
            now->moves.speed.y = words.real();
            ai->m_on_screen_for = words.real();
            playing = words.text();
            tags.clear();
            std::istringstream each_of(words.text());
            for (std::string tag; std::getline(each_of, tag, ',');) tags.insert(tag);
            entity.place.put_at(here), hers.place.put_at(there), entity.place.take_angles(angles);
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, *ai), give(Way::kFrozen, now->frozen), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kLife, now->life), give(Way::kEnemyLife, now->life);
            if (how & 1) give(Way::kAnimation, animation);
            if (how & 2) hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            g_level_shapes = how & 4 ? &level : nullptr;
            on_screen_now = how & 8;
            now->moves.kept_touch.m_collider = how & 16 ? floor : Handle<Collider>();
            her_moves.kept_touch.m_collider = how & 32 ? floor : Handle<Collider>();
            ai->m_reached = how & 64;
            now->moves_so.along_ground = true;
            now->moves.m_usual = &usual;
        } else if (what == "path") {
            GroundPath& path = ai->m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = path.lines(); left--;) path.m_lengths.append(words.real());
        } else if (what == "goes") {
            GroundWalk& walk = now->moves.walk;
            walk.m_onward = words.next(), walk.m_goes_back = words.next(), walk.m_line = int32_t(words.next());
            walk.m_at.x = words.real(), walk.m_at.y = words.real(), walk.m_gone = words.real();
        } else if (what == "holes") {
            ai->m_has_second = words.next(), ai->m_hole = words.vector(), ai->m_second_hole = words.vector();
            ai->find_path_along_ground();
            std::printf("knows %d", ai->m_knows_hole);
            if (ai->m_knows_hole) std::printf(" line %d along %x", ai->m_hole_line, bits(ai->m_hole_along));
            std::puts("");
        } else if (what == "touch") {                // where "around" had it stand
            const uint32_t how = words.next();
            const float delta = words.real();
            ai->m_light_left = words.real(), ai->m_light_grows = 3, ai->m_light_size = 0, ai->m_light = nullptr;
            now->life.m_state = CLifeComponent::State(words.next());
            const std::set<std::string> others = std::exchange(tags, {});
            std::string tag;
            words.line >> tag;
            std::ranges::replace(tag, '_', ' ');
            tags.insert(tag);
            CComponent* const its_actions = std::exchange(entity.ways[size_t(Way::kAnimation)], how & 16 ? &animation : nullptr);
            entity.ways[size_t(Way::kCollision)] = &colliders;
            entity.ways[size_t(Way::kLife)] = how & 4 ? &now->life : nullptr;
            colliders.m_rows[0].m_name = StringId(how & 2 ? "ExplodeContact" : "other");
            her_moves.entity = &hers, hers.ways[size_t(Way::kPlayerMovement)] = &her_moves;
            her_moves.m_hittable = how & 1 ? &hittable : nullptr;
            const Vector3 here = entity.place.place();
            hittable.m_place.rows[0][3] = here.x + (how & 8 ? 0 : 1000.0f), hittable.m_place.rows[1][3] = here.y;
            entity.seconds_left = -1, ai->m_ignored = false, ai->m_ignored_for_time = true;
            ai->step(delta);
            std::printf("light %x left %x ignored %d %d\n", bits(ai->m_light_left), bits(entity.seconds_left), ai->m_ignored, ai->m_ignored_for_time);
            tags = others, entity.ways[size_t(Way::kAnimation)] = its_actions;
            ai->m_light_left = -1, ai->m_ignored = ai->m_ignored_for_time = false, her_moves.m_hittable = nullptr;
            now->life.m_state = CLifeComponent::State::kNew, entity.ways[size_t(Way::kLife)] = &now->life;
        } else if (what == "past") {
            CGlowflyShouldEnterBurrowCondition asks;
            asks.m_entity = &entity;
            std::printf("past %d\n", asks.holds());
        } else if (what == "begins" || what == "step" || what == "stepped" || what == "ends") {
            CGlowflyExplodeAttack& its = ai->m_explode;
            if (what == "begins") its.begins();
            if (what == "step") {
                const float delta = words.real();
                now->moves_so.along_ground = words.next();
                its.step(delta);
                now->moves_so.along_ground = true;
            }
            if (what == "stepped") its.stepped(StepListener::How(words.next()));
            if (what == "ends") its.ends();
            std::printf("turns %d for %x %x listens %d\n", its.m_turns, bits(its.m_unseen_for), bits(its.m_unreached_for), its.m_moves.get() != nullptr);
        } else if (what == "may") {
            CCharClassGlowflyExplodeAttack none;
            none.m_seen_first = now->settings.m_seen_first;
            CGlowflyExplodeAttack& its = ai->m_explode;
            its.m_its = its.m_its_own = &none;
            std::printf("may %d\n", its.may_be_chosen({.m_own = &entity, .m_done = &ai->m_done}, 0));
            its.m_its = its.m_its_own = &now->settings.m_explode;
        } else if (what == "event") {
            NamedValues none;
            ai->m_was_bursting = words.next(), ai->m_burst_frame = int32_t(words.next());
            ai->happened(int16_t(words.next()), &none);
            std::printf("was bursting %d\n", ai->m_was_bursting);
        } else if (what == "pushed") {
            ai->m_was_bursting = false;
            ai->push_begins(hers);
            std::printf("was bursting %d\n", ai->m_was_bursting);
        } else if (what == "ground") {
            now->moves.was_in_air = words.next();
            now->life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kNew;
            ai->m_keeps_path = ai->m49 = ai->m_path_is_old = false;
            ai->on_ground_again();
            std::printf("keeps %d %d %d\n", ai->m_keeps_path, ai->m49, ai->m_path_is_old);
            ai->m_keeps_path = true;
        } else if (what == "struck") {
            now->life.m_died_specially = false;
            const int how = int(now->settings.struck(entity));
            std::printf("struck %d %d\n", how, now->life.m_died_specially);
        } else if (what == "freezes") {
            ai->m_bursts = words.next();
            Hit hit;
            std::printf("hit %d\n", now->frozen.hit(hit) == HitResult::kCannotBeHurt);
        } else if (what == "walks") {
            ai->m_values.set(CAIComponent::section(), StringId("bPlatform"), words.next() != 0);
            now->moves.how_much = words.next() ? 1.0f : 0.0f;
            now->moves.way = now->moves.look = {1, 0, 0};
            std::printf("walks '%s'\n", now->moves.walking_action().name.c_str());
        } else if (what == "in_path") {
            const StringId name("vPlace");
            CDistanceInPathCondition asks;
            asks.m_entity = &entity, asks.m_place = name;
            ai->m_values.set(CAIComponent::section(), name, words.vector());
            asks.m_within = words.real(), asks.m_with_rest = words.next();
            std::printf("in path %d\n", asks.holds());
        } else if (what == "sees") {
            CIsTargetInLOSCondition asks;
            asks.m_entity = &entity, asks.m_sight = Sight::kPosition;
            std::printf("sees %d\n", asks.holds());
        } else if (what == "impact") {
            CSetAnimationForImpact does;
            does.m_entity = &entity, does.m_front = StringId("front"), does.m_back = StringId("back");
            now->life.m_hit_toward = words.vector(), now->moves.look = words.vector();
            does.begin();
            std::printf("impact %d\n", int(does.run(0)));
        }
        if (ai && ai->m_bursts) std::puts("bursts");
        if (ai) ai->m_bursts = false;
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
