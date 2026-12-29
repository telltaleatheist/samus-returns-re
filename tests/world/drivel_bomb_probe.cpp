// The drops that a drivel lets fall, on the requests of tests/world/drivel_bomb.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/drivel_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/frozen_component.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

struct Creature {                                    // the settings belong to it
    CCharClassDrivelAIComponent settings;
    CDrivelAIComponent ai;
    CSideEnemyMovement moves;
    CFrozenComponent frozen;
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file("drivelacidbomb");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("drivelacidbomb"), "memory:drivelacidbomb");
    CEntity entity, hers;
    CAnimationComponent animation;
    Hers her_moves;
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
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen)}) each->entity = &entity;
            now->ai.m_bomb.m_entity = &entity;
            const CCharClassDrivelAcidBombAttack& its = now->settings.m_bomb;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers");
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance})
                std::printf(" %x", bits(each));
            std::printf("\npreset");
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_bomb, now->ai.m_bomb.m_its == &its, now->ai.m_bomb.m_its_bomb == &its, int(now->settings.m_follows),
                        now->settings.m_leaves_path, now->settings.m_same_from_both_sides);
            std::printf("bomb %x '%s' %x %x %x\n", bits(its.m_within), its.m_actor.c_str(), bits(its.m_offset.x), bits(its.m_offset.y), bits(its.m_offset.z));
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            now->settings.m_struck_frozen = Struck(words.next()), now->settings.m_bomb.m_within = words.real();
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            now->settings.m_bomb.m_offset = words.vector(), joint_now = words.vector();
            on_screen_now = how & 2, has_joint = how & 8;
            tags.clear();
            if (how & 1) tags.insert("Flying");
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kFrozen, now->frozen), give(Way::kAnimation, animation);
            hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            now->ai.m_reached = how & 16, now->ai.m2C8 = how & 32 ? 10.0f : 1.0f, now->ai.m_on_screen_for = 5, now->ai.m198 = 1;
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            std::printf("may %d\n", now->ai.m_bomb.may_be_chosen(asked, 0));
            std::printf("struck %d\n", int(now->settings.struck(entity)));
            std::printf("goes %d\n", now->ai.goes_by_motion_speed());
        } else if (what == "falls") {                // whether a wall is in its way, and where
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            const Walled level(is_wall, x, y);
            show_shot(now->ai.m_bomb, entity);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
