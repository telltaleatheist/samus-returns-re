// The attacks of a moheek, on the requests of tests/world/moheek_ram.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "moving_animation.h"
#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/moheek_ai.h"
#include "game/world/player_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }
float carried = 0;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};
struct Rams : CRamAttack {
    float carries() const override { return carried; }
};
struct Creature {                                    // the settings belong to it
    CCharClassMoheekAIComponent settings;
    CMoheekAIComponent ai;
    Rams ram;                                        // in the place of its AI's own
    CAINavigationComponent navigation;
    CEnemyMovement moves;
    CSideEnemyMovement side;
};

void say_settings(const CCharClassAttack& its, const CCharClassRamAttack* ram) {
    std::printf("'%s' '%s' %d %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
    for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance}) std::printf(" %x", bits(each));
    if (ram) {
        for (const float each : {ram->m_least, ram->m_most, ram->m_reached_for}) std::printf(" %x", bits(each));
        std::printf(" %d %d %d", ram->m_only_as_far, ram->m_only_ahead, ram->m_not_at_corners);
    }
    std::printf("\npreset");
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
}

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
    ActionGroup actions(StringId("Default"));                          // one action, whose movement is given
    auto* const set = new ActionSet(StringId("FullBody"), 1, &actions);
    auto* const action = new Action(1);
    actions.sets.add(set->name, set);
    action->set = set, action->seconds = 1, action->frames = 30, action->m04 = Action::kStays, action->m14 = -1, action->events.resize(31);
    LevelShapes level;                               // nothing in it is in the way
    CCharClassEnemyMovement walks;
    walks.along_ground = true;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->side)}) each->entity = &entity;
            now->navigation.pre_begin_play();
            now->ai.m_electricity.m_entity = now->ram.m_entity = &entity, now->ram.take_settings(&now->settings.m_ram);
            now->moves.its = now->side.its = &walks;
            const CCharClassRamAttack& its = now->settings.m_ram;
            const CCharClassElectrifyFloorAttack& other = now->settings.m_electricity;
            say_settings(its, &its), say_settings(other, nullptr);
            const CRamAttack& ram = now->ai.m_ram;
            std::printf("%u %d %d %d follows %d\n", its.m_presets.size(), now->ai.m_attacks.begin()[0] == &ram, ram.m_its == &its, ram.m_its_ram == &its, int(now->settings.m_follows));
            const CMoheekElectricAttack& electric = now->ai.m_electricity;
            std::printf("%u %u %d %d %d\n", other.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[1] == &electric, electric.m_its == &other, electric.m_its_electric == &other);
        } else if (what == "around") {
            const uint32_t how = words.next();
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector(), look = words.vector();
            hers.place.put_at(there);
            Matrix stands = entity.place.matrix();
            for (int row = 0; row < 3; ++row) stands.rows[row][2] = (&look.x)[row];
            entity.place.m_matrix = stands;
            entity.place.put_at(here);
            entity.place.m_angles = angles, entity.place.m_known |= ObjectPlace::kAngles | ObjectPlace::kMatrix;
            CEnemyMovement& moves = how & 1 ? now->side : now->moves;
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, moves), give(Way::kEnemyMovement, moves), give(Way::kAnimation, animation);
            if (how & 4) give(Way::kAINavigation, now->navigation);
            game_entities().m_player = EntityHandle(&hers);
            g_level_shapes = how & 2 ? &level : nullptr;
            moves.look = look, moves.walk.m_onward = how & 8, moves.walk.m_goes_back = how & 16;
            now->ai.m_reached = how & 32, now->ai.m_on_screen_for = 5, now->ai.m198 = 2;
            CCharClassRamAttack& its = now->settings.m_ram;
            its.m_only_as_far = how & 64, its.m_only_ahead = how & 128, its.m_not_at_corners = how & 256;
            carried = words.real(), now->ai.m_reached_for = words.real();
            its.m_least = words.real(), its.m_most = words.real(), its.m_reached_for = words.real();
            moves.walk.m_line = int32_t(words.next());
            now->ai.m_path.clear();
            now->ai.m_path.m_closed = how & 512;
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                now->ai.m_path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = words.next(); left--;) now->ai.m_path.m_lengths.append(words.real());
        } else if (what == "moves") {                // so far does that action carry it
            const Vector3 way = words.vector();
            action->animations.clear();
            action->animations.add(StringId("Default"), {moving_by(30, way), StringId("")});
            const Matrix moved = animation.motion(0, 1, action, false, true, kMotionPlace);
            std::printf("%x %x %x\n", bits(moved.rows[0][3]), bits(moved.rows[1][3]), bits(moved.rows[2][3]));
        } else if (what == "carries") {
            const bool plays = words.next();
            entity.place.take_angles(words.vector());
            entity.ways[size_t(Way::kAnimation)] = plays ? &animation : nullptr;
            action->name = now->settings.m_ram.m_action;
            if (!set->actions.find(action->name)) set->actions.add(action->name, action);
            animation.m_actions = &actions;
            std::printf("carries %x\n", bits(now->ram.CRamAttack::carries()));
            animation.m_actions = nullptr;
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            asked.m_minds_look = words.next();
            std::printf("may %d\n", now->ram.may_be_chosen(asked, 0));
        } else if (what == "electrifies") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            asked.m_minds_look = words.next();
            shared_effects().m_electric_ground.m_taken = words.next();
            now->settings.m_electricity.m_sight = Sight::kPosition;   // it has no shape here whose sides could be asked
            std::printf("electrifies %d\n", now->ai.m_electricity.may_be_chosen(asked, 0));
        } else if (what == "step") {
            now->navigation.m_has_order = false;
            now->ram.step(0);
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
