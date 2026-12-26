// A hornoad's jump, on the requests of tests/world/hornoad_jump.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/enemy_movement.h"
#include "game/world/hornoad_ai.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};
struct Creature {                                    // the settings belong to it
    CCharClassHornoadAIComponent settings;
    CHornoadAIComponent ai;
    CAINavigationComponent navigation;
    CEnemyMovement moves;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return true; }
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
    CMorphBallMovement ball;
    const Handle<Collider> floor(new Collider);
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->navigation.pre_begin_play();
            now->ai.m_jump.m_entity = &entity;
            const CCharClassAttack& its = now->settings.m_jump;
            std::printf("'%s' '%s' %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            const float numbers[] = {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance, now->settings.m_jump.m_past_end};
            std::printf("numbers");
            for (const float each : numbers) std::printf(" %x", bits(each));
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            const float more[] = {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far};
            std::printf("\npreset");
            for (const float each : more) std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            const CFinishInLimitsAttack& jump = now->ai.m_jump;
            std::printf("%u %u %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &jump, jump.m_its == &its, jump.m_its_limits == &its);
            std::printf("ai %d %d %d\n", now->settings.m_leaves_path, now->settings.m_chooses_ahead, int(now->settings.m_follows));
        } else if (what == "around") {
            const uint32_t how = words.next();
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector();
            entity.place.put_at(here), hers.place.put_at(there);
            entity.place.take_angles(angles);
            now->moves.look = words.vector();
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](bool has, Way way, CComponent& part) { entity.ways[size_t(way)] = has ? &part : nullptr; };
            give(true, Way::kAI, now->ai), give(how & 1, Way::kMovement, now->moves), give(how & 1, Way::kEnemyMovement, now->moves);
            give(how & 2, Way::kAINavigation, now->navigation), give(how & 4, Way::kAnimation, animation);
            hers.ways[size_t(Way::kMorphBallMovement)] = how & 8 ? &ball : nullptr;
            now->moves.kept_touch.m_collider = how & 16 ? floor : Handle<Collider>();
            game_entities().m_player = EntityHandle(how & 32 ? &hers : nullptr);
            now->ai.m_reached = how & 64;
            now->ai.m_on_screen_for = 5;
            entity.mC0 = words.real(), hers.mC0 = words.real();
            now->settings.m_short_jump = words.real(), now->settings.m_medium_jump = words.real(), now->settings.m_long_jump = words.real();
            now->ai.m_path.clear();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                now->ai.m_path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            asked.m_minds_look = words.next();
            std::printf("may %d\n", now->ai.m_jump.may_be_chosen(asked, 0));
        } else if (what == "action") {
            std::printf("action '%s'\n", now->ai.m_jump.action(entity).c_str());
            std::printf("carries %x\n", bits(now->ai.m_jump.carries()));
        } else if (what == "step") {
            now->navigation.m_has_order = false;
            now->ai.m_jump.step(0);
            if (now->navigation.m_has_order) {
                const auto& mode = dynamic_cast<const StandingMode&>(*now->navigation.mode());
                std::printf("order 1 all 0 look");
                if (mode.m_order.look) say(*mode.m_order.look); else std::printf(" -");
                std::printf(" much");
                if (mode.m_to_stand.how_much) std::printf(" %x", bits(*mode.m_to_stand.how_much)); else std::printf(" -");
                std::printf(" place");
                if (mode.m_to_stand.place) say(*mode.m_to_stand.place); else std::printf(" -");
                std::puts("");
            }
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
