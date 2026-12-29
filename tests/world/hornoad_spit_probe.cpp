// The spit of a stronger hornoad, on the requests of tests/world/hornoad_spit.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <array>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/hornoad_stronger_ai.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

std::vector<int32_t> drawn;
struct Creature {                                    // the settings belong to it
    CCharClassHornoadStrongerAIComponent settings;
    CHornoadStrongerAIComponent ai;
    CEnemyMovement moves;
};
// Two of polygons, and one that is none.
struct Grounds {
    Collider all[3];
    Handle<Collider> of[3];
    Grounds() {
        for (int i = 0; i < 3; ++i) {
            if (i == 2) all[i].m_shape = std::make_unique<BoxShape>();
            else {
                auto shape = std::make_unique<PolygonsShape>();
                shape->m_polygons.resize(3);
                all[i].m_shape = std::move(shape);
            }
            of[i] = Handle<Collider>(&all[i]);
        }
    }
    void put(Touch& at, uint32_t which, uint32_t edge) const { at.m_collider = which ? of[which - 1] : Handle<Collider>(), at.m_edge = edge; }
};

}  // namespace

// In place of the game's: the numbers that both sides are given.
int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file("hornoadspit");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("hornoadspit"), "memory:hornoadspit");
    CEntity entity, hers;
    CAnimationComponent animation;
    Hers her_moves;
    const Grounds& grounds = *new Grounds;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto wall = [&words] {
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            return Walled(is_wall, x, y);
        };
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults();
            now->settings.add_attacks();
            now->settings.m_short_distance = 300, now->settings.m_long_distance = 600;
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            now->ai.m_spit.m_entity = now->ai.m_jump.m_entity = &entity;
            now->moves.stopping = 3;
            const CCharClassHornoadSpitAttack& its = now->settings.m_spit;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers");
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance,
                                     its.m_most_distance, its.m_line.m_from.x, its.m_line.m_from.y, its.m_line.m_to.x, its.m_line.m_to.y, its.m_highest, its.m_up_from, its.m_front_up_from, its.m_lowest,
                                     its.m_offset.x, its.m_offset.y, its.m_offset.z})
                std::printf(" %x", bits(each));
            std::printf(" %d '%s' '%s' '%s' '%s'\npreset", its.m_line.m_pieces, its.m_actor.c_str(), its.m_up.c_str(), its.m_front_up.c_str(), its.m_front.c_str());
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            const CHornoadSpitAttack& spit = now->ai.m_spit;
            std::printf("%u %u %d %d %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_jump, now->ai.m_attacks.begin()[1] == &spit, spit.m_its == &its,
                        spit.m_its_spit == &its, int(now->settings.m_follows), now->settings.m_leaves_path, now->settings.m_chooses_ahead);
        } else if (what == "around") {
            const uint32_t how = words.next();
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            entity.place.take_angles(words.vector());
            joint_now = words.vector();
            const Vector3 toward = words.vector();
            hers.mC0 = words.real();
            now->settings.m_spit.m_offset = words.vector();
            now->moves.look = words.vector();
            on_screen_now = how & 1, has_joint = how & 4;
            Contact& ground = now->moves.kept_touch.m_contact;
            ground.m_toward = toward, ground.m_says = how & 2 ? Contact::kToward : 0;
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kAnimation, animation);
            hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            now->ai.m2C8 = how & 8 ? 10.0f : 1.0f, now->ai.m_on_screen_for = 5, now->ai.m198 = 1;
            now->ai.m_chosen = how & 16 ? &now->ai.m_spit : nullptr, now->moves.shows = how & 32 ? 6 : 0;
        } else if (what == "sees") {
            const uint32_t how = words.next(), pieces = words.next();
            SightLine its{int32_t(pieces), {}, {}};
            for (float* const each : {&its.m_from.x, &its.m_from.y, &its.m_to.x, &its.m_to.y}) *each = words.real();
            const Walled level = wall();
            std::printf("sees %d\n", now->ai.sees(Sight(how), its));
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            const Walled level = wall();
            std::printf("may %d\n", now->ai.m_spit.may_be_chosen(asked, 0));
        } else if (what == "action") {
            std::printf("action '%s'\n", now->ai.m_spit.action(entity).c_str());
        } else if (what == "spits") {                // whether a wall is in its way, and where
            const Walled level = wall();
            show_shot(now->ai.m_spit, entity);
        } else if (what == "made") {
            now->ai.remember(words.next() ? static_cast<const CAttack&>(now->ai.m_spit) : now->ai.m_jump);
        } else if (what == "order") {                // which may begin, the first first; where each stands; the number drawn
            const uint32_t which = words.next(), jumps_name = words.next();
            now->settings.m_jump.m_name = StringId(std::array{"RABIDJUMP", "SMALLRABIDJUMP", "MEDIUMRABIDJUMP", "OTHER"}[jumps_name]);
            for (Touch* const each : {&now->moves.kept_touch, &her_moves.kept_touch}) {
                const uint32_t on = words.next();
                grounds.put(*each, on, words.next());
            }
            drawn = {int32_t(words.next())};
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            CAttack* const all[] = {&now->ai.m_jump, &now->ai.m_spit};
            if (which & 1) asked.m_may.append(all[which >> 2 & 1]);
            if (which & 2) asked.m_may.append(all[~which >> 2 & 1]);
            now->ai.order_attacks(asked, 0, false);
            std::printf("order ");
            for (const CAttack* const each : asked.m_may) std::printf("%d", each == all[1]);
            std::printf(" drawn %zu\n", 1 - drawn.size());
            now->settings.m_jump.m_name = StringId("RABIDJUMP");
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
