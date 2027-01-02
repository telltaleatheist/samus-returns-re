// The stronger drivel and its bombs, on the requests of tests/world/drivel_stronger.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <optional>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/drivel_stronger.h"
#include "game/world/enemy_movement.h"
#include "game/world/frozen_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/tsumuri_trail.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

namespace {

int32_t random_now = 0;
std::string goes_on;

struct Creature {                                    // the settings belong to it
    CCharClassDrivelStrongerAIComponent settings;
    CDrivelStrongerAIComponent ai;
    CEnemyMovement moves;
    CFrozenComponent frozen;
};

struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return HitResult::kHurt; }
};

// Where it is seen that it bursts is another test's.
struct Bomb : CDrivelStrongAcidBombMovement {
    void show_hit(const Vector3&, const Vector3&, const Vector3&, const StringId&) override {}
};

// The file of a cloud: an actor with nothing but its attack.
struct CloudFile : Actor {
    CloudFile() : Actor("drivelaciddrool") {}
};

int says_name(lua_State* L) { return std::printf("hears %s\n", lua_tostring(L, lua_upvalueindex(1))), 0; }
void make_script() {
    lua_State* const L = lua::g_state;
    lua_newtable(L);
    for (const char* const each : {"OnDestroy", "OnFloorDestroy"}) lua_pushstring(L, each), lua_pushcclosure(L, says_name, 1), lua_setfield(L, -2, each);
    lua_setglobal(L, "Bomb");
}

void say(std::initializer_list<float> all) { for (const float each : all) std::printf(" %x", bits(each)); }
void say_vector(const Vector3& of) { say({of.x, of.y, of.z}); }

void say_state(const CDrivelStrongerAIComponent& ai) {
    const CDrivelStrongerAcidBombAttack& its = ai.m_bomb;
    std::printf("attack"), say({its.m_was_at, its.m_left}), std::printf(" reach"), say({its.m_reach.m_least, its.m_reach.m_most, its.m_reach.m_highest});
    std::printf(" %d %x drools %x %d\n", its.m_knows_path, bits(its.m_was_above), ai.m_drools, ai.m_drops_at_once);
}

}  // namespace

int32_t msr::crt::random() { return random_now; }
void msr::crt::seed_random(uint32_t) {}
bool msr::game::action_goes_on(const CEntity&, const StringId& name) { return name == StringId(goes_on.c_str()); }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate(), make_script();
    Actor file("drivelstrongacidbomb", "CDrivelStrongAcidBombMovement");
    Actor cloud_file("drivelaciddrool", "CTsumuriAttackComponent", "ATTACK");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    files.add(std::make_unique<file::StorageDevice>(StringId("clouds"), &cloud_file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("drivelstrongacidbomb"), "memory:drivelstrongacidbomb");
    classes.load(StringId("drivelaciddrool"), "clouds:drivelaciddrool");
    CEntity entity, hers, other, flies;
    CAnimationComponent animation;
    Hers her_moves;
    Life life;
    CScriptComponent script;
    script.entity = &flies, script.m_name = String("Bomb");
    CCharClassDrivelStrongAcidBombMovement its_flight;
    Scenario& scenario = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    scenario.m_paths.push_back({StringId("PATH"), {}});
    std::unique_ptr<Creature> now;
    std::unique_ptr<Bomb> bomb;
    std::optional<Vector2> ground_from, ground_to;
    bool is_round = false;
    const auto met = [](Words& words) {
        Touch touch;
        touch.m_contact.m_at = words.vector(), touch.m_contact.m_normal = words.vector(), touch.m_contact.m_says = words.next();
        return touch;
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        plays_are_said = true;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            CCharClassDrivelStrongerAIComponent& own = now->settings;
            own.set_defaults();
            own.add_attacks();
            now->ai.take_settings(&own, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen)}) each->entity = &entity;
            now->ai.m_bomb.m_entity = &entity;
            now->ai.m_preset = 0;
            now->ai.m_preset_paths.clear(), now->ai.m_preset_paths.append(List<String>()), now->ai.m_preset_paths.begin()[0].append(String("PATH"));
            bomb = std::make_unique<Bomb>();
            bomb->take_settings(&its_flight, false), bomb->entity = &flies;
            flies.ways[size_t(Way::kMovement)] = bomb.get(), flies.ways[size_t(Way::kScript)] = &script;
            bomb->m_shooter = EntityHandle(&entity);
            const CCharClassDrivelStrongerAcidBombAttack& its = own.m_bomb;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers");
            say({its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance});
            std::printf("\npreset");
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            say({preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far});
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_bomb, now->ai.m_bomb.m_its == &its, now->ai.m_bomb.m_its_bomb == &its, int(own.m_follows),
                        own.m_leaves_path, own.m_same_from_both_sides);
            std::printf("bomb"), say({its.m_above_for, its.m_from_edge, its.m_ahead}), std::printf(" '%s'", its.m_actor.c_str()), say_vector(its.m_offset), std::printf(" '%s' drools %x", its.m_swings.c_str(), own.m_most_drools);
            say({own.m_least_between, own.m_most_between});
            std::printf("\nflight '%s' '%s' %d made with %d %d\n", its_flight.m_drool.c_str(), its_flight.m_cloud.c_str(), 1, now->ai.m_drools, now->ai.m_drops_at_once);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            now->settings.m_struck_frozen = Struck(words.next());
            CCharClassDrivelStrongerAcidBombAttack& its = now->settings.m_bomb;
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            its.m_offset = words.vector(), joint_now = words.vector(), now->moves.look = words.vector();
            for (float* const each : {&its.m_flies_first, &its.m_above_for, &its.m_from_edge, &its.m_ahead}) *each = words.real();
            on_screen_now = how & 2, has_joint = how & 8, goes_on = how & 64 ? "attackacidbombingflying" : "";
            tags.clear();
            if (how & 1) tags.insert("Flying");
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kFrozen, now->frozen), give(Way::kAnimation, animation);
            hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            now->ai.m_reached = how & 16, now->ai.m2C8 = how & 32 ? 10.0f : 1.0f, now->ai.m_on_screen_for = 5, now->ai.m198 = 1;
        } else if (what == "goes") {
            for (CEntity* const each : {&entity, &hers}) {
                const float x = words.real(), y = words.real();
                each->place.put_at({x, y, each->place.place().z});
            }
            goes_on = words.next() ? "attackacidbombingflying" : "";
        } else if (what == "path") {
            LevelPath& path = scenario.m_paths.front();
            path.lines.clear();
            if (const uint32_t count = words.next()) {
                path.lines.resize(1), path.lines[0].resize(count);
                for (Vector3& at : path.lines[0]) at.x = words.real(), at.y = words.real();
            }
            game_entities().m_scenario = &scenario;
        } else if (what == "ground") {
            const uint32_t kind = words.next();
            const float left = words.real(), right = words.real(), top = words.real();
            ground_from.reset(), is_round = kind == 2;
            if (kind) ground_from = {left, top}, ground_to = {right, top};
        } else if (what == "drools") {
            now->ai.m_drools = int32_t(words.next()), now->ai.m_drops_at_once = words.next();
            now->settings.m_most_drools = int32_t(words.next()), now->settings.m_least_between = words.real(), now->settings.m_most_between = words.real();
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            std::printf("may %d\n", now->ai.m_bomb.may_be_chosen(asked, 0));
            std::printf("struck %d\n", int(now->settings.struck(entity)));
            std::printf("goes %d\n", now->ai.goes_by_motion_speed());
            std::printf("action '%s'\n", now->settings.m_bomb.action(entity).c_str());
        } else if (what == "begins") {
            random_now = int32_t(words.next()), now->ai.m_bomb.begins(), say_state(now->ai);
        } else if (what == "step") {
            LevelShapes level;
            Collider ground;
            if (ground_from) {
                const Vector2 from = *ground_from, to = *ground_to;
                if (is_round) {
                    auto box = std::make_unique<BoxShape>();
                    box->m_least = {from.x, from.y - 50}, box->m_most = to;
                    ground.m_shape = std::move(box);
                } else {
                    auto shape = std::make_unique<PolygonsShape>();
                    Polygon its;
                    its.m_closed = true;
                    for (const Vector2& each : {Vector2{from.x, from.y - 50}, from, to, Vector2{to.x, to.y - 50}}) its.m_corners.append({each, 1});
                    shape->m_polygons.append(its);
                    ground.m_shape = std::move(shape);
                }
                ground.set_layers(0xFFFF), ground.m8A = true, ground.m_whose = Whose::kLevels;
                level.m_space.add(ground), level.m_space.sort();
            }
            g_level_shapes = &level;
            now->ai.m_bomb.step(words.real()), say_state(now->ai);
            g_level_shapes = nullptr;
        } else if (what == "ends") {
            now->ai.m_bomb.ends(), say_state(now->ai);
        } else if (what == "falls") {                // whether a wall is in its way, and where
            random_now = int32_t(words.next());
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            const Walled level(is_wall, x, y);
            show_shot(now->ai.m_bomb, entity), say_state(now->ai);
        } else if (what == "tree") {
            now->settings.m_turn_distance = words.real();
            now->ai.came_from_point();
            float is = 0;
            now->ai.m_values.get(CAIComponent::section(), StringId("fTurnDistance"), &is);
            std::printf("tree %x\n", bits(is));
        } else if (what == "gone") {
            CEntity its;
            CTsumuriAttackComponent part;
            part.entity = &its;
            if (words.next()) part.m_dropped_by = &entity;
            part.put_away();
            std::printf("drools %x %d\n", now->ai.m_drools, now->ai.m_drops_at_once);
        } else {
            const uint32_t how = words.next();
            const Touch touch = met(words);
            entity.ways[size_t(Way::kAI)] = how & 16 ? nullptr : &now->ai;
            CEntity& whom = how & 1 ? entity : how & 2 ? hers : other;
            life.m_cannot_be_hurt = how & 8, life.entity = &whom;
            whom.ways[size_t(Way::kLife)] = how & 4 ? nullptr : &life;
            auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
            waiting.clear(), going.clear();
            const bool ends = what == "wall" ? bomb->hit_wall(touch) : what == "block" ? bomb->hit_blocks(touch) : bomb->hit_entity(touch, whom);
            whom.ways[size_t(Way::kLife)] = nullptr, entity.ways[size_t(Way::kAI)] = &now->ai;
            std::printf("ends %d\n", ends);
            if (const CEntity* const cloud = waiting.empty() ? nullptr : waiting[0]) {
                std::printf("cloud"), say_vector(cloud->place.place());
                std::printf(" its %d seen at", dynamic_cast<const CTsumuriAttackComponent&>(*cloud->way(Way::kAIAttack)).m_dropped_by.get() == &entity);
                say_vector(touch.m_contact.m_at), std::printf(" turned"), say_vector(angles_of_cloud(touch.m_contact)), std::puts("");
            } else {
                std::puts("no cloud");
            }
            std::printf("drools %x %d\n", now->ai.m_drools, now->ai.m_drops_at_once);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
