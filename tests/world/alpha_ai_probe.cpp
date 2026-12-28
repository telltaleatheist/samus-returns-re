// An Alpha's AI out of a fight, on the requests of tests/world/alpha_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <list>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/behavior/boss_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/alpha_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

uint32_t tags = 0;

struct Moves : CEnemyMovement {
    void has(Collider* one) { m_usual = one; }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return HitResult::kNothing; }
};

struct Alpha : CAlphaAIComponent {
    using CAlphaAIComponent::preset_changed;
};

struct Creature {                                    // the settings belong to it
    CCharClassAlphaAIComponent settings;
    Alpha ai;
    CCharClassBehaviorTreeAIComponent plain_settings;
    CBehaviorTreeAIComponent plain;
    Moves moves;
    std::vector<std::unique_ptr<Collider>> floors;
    std::list<Polygon> shapes;                       // of its arena's layers
    CAlphaCheckMultiLayerChangeAction watch;
};

int ground_of(const Creature& of) {
    for (size_t i = 0; i < of.floors.size(); ++i)
        if (of.ai.m_ground.m_collider.get() == of.floors[i].get()) return int(i);
    return -1;
}

void show(const Creature& of) {
    const CAlphaAIComponent& ai = of.ai;
    const int ground = ground_of(of);
    std::printf("is %d %x %x %x %d %x %d %d ground %s mines ", ai.m_is_inside, bits(ai.m_inside_for), bits(ai.m_outside_for), bits(ai.m_since_attack), ai.m_fights, bits(ai.m_fights_for), ai.m_uses_group_edges,
                ai.m_mines_if_hanging, ground < 0 ? "none" : std::to_string(ground).c_str());
    for (uint32_t i = 0; i < ai.m_mine_paths.size(); ++i) {
        if (i) std::printf("/");
        bool any = false;
        for (const String& each : ai.m_mine_paths.begin()[i]) std::printf("%s%s", std::exchange(any, true) ? " " : "", each.c_str());
    }
    std::puts("");
}

// Its numbers and texts are as the constructor leaves them: what a file has none of is set after that (`registrations` has it).
void show_settings(const CCharClassAlphaAIComponent& its, const CCharClassAlphaAIComponent& read) {
    const auto whole = [](int32_t value) { return std::bit_cast<float>(value); };
    std::printf("words");
    for (const float each : {its.m_missiles, its.m_super_missiles, its.m_power_bombs, its.m_special_energy, its.m_energy, whole(its.m_camera_from), its.m_camera_comes_for, its.m_camera_goes_for, its.m_recovers,
                             its.m_missile_sound_chance, its.m_missile_sound_pause, its.m_mine_offset.x, its.m_mine_offset.y, its.m_mine_offset.z, its.m_mines_most_pause, its.m_mines_most_distance,
                             its.m_mines_least_distance, its.m_mines_apart, its.m_ram_wall_distance, its.m_ram_slope_distance, whole(int32_t(its.m_type)), its.m_stagger, its.m_death_impulse, its.m_frozen_for,
                             its.m_frozen_speed, its.m_frozen_charged_for, its.m_frozen_charged_speed, its.m_frozen_charged_damage, its.m_fight_box.x, its.m_fight_box.y, its.m_fight_box.z, its.m_hit_speed_chance,
                             its.m_hit_speed, its.m_hit_speed_for, its.m_mines_after})
        std::printf(" %x", bits(each));
    std::printf("\nflags %d %d %d %d %d %d %d %d %d %d %d %d\ntexts", read.m_sleeps_out_of_view, read.m_dies_of_spider_boost, int(read.m_follows), read.m_struck_only_ahead, read.m_chooses_ahead, read.m_camera_in_view,
                read.m_gets_angry, read.m_leaves_turns_itself, read.m_shows_life, read.m_death_stops_input, read.m_death_guards_player, read.m_presets);
    for (const StringId* const each : {&its.m_missile_sound_1, &its.m_missile_sound_2, &its.m_mine, &its.m_mines_effect, &its.m_death_camera, &its.m_death_close_camera, &its.m_hit_speed_curve, &its.m_plasma_effect,
                                       &its.m_missile_plasma_effect})
        std::printf(" '%s'", each->c_str());
    std::puts("");
}

std::unique_ptr<Collider> collider_of(std::unique_ptr<Shape> shape) {
    auto made = std::make_unique<Collider>();
    made->m_shape = std::move(shape);
    return made;
}
std::unique_ptr<Shape> circle(float x, float y, float radius) {
    auto its = std::make_unique<CircleShape>();
    its->m_middle = {x, y}, its->m_radius = radius;
    return its;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) { return (std::string(tag) == "Alpha Allow Push" && tags & 1) || (std::string(tag) == "Flying" && tags & 2); }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers, mine;
    LevelPoint lowest;
    Life life;
    CCharClassComponent point_settings;
    point_settings.name = StringId("SPAWNPOINT");
    auto* const place = new CEntity;                 // its spawn point
    auto* const point = new CSpawnPointComponent;
    place->name = entity.made_by = StringId("some");
    point->settings = &point_settings;
    place->add(std::unique_ptr<CComponent>(point));
    game_entities().add(place);
    game_entities().settle();
    std::unique_ptr<Collider> body;
    CCollisionComponent colliders;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            g_level_shapes = nullptr;
            now = std::make_unique<Creature>();
            now->settings.set_defaults(), now->settings.after_reading();
            now->plain_settings.set_defaults();
            now->ai.take_settings(&now->settings, false), now->plain.take_settings(&now->plain_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->plain), static_cast<CComponent*>(&now->moves)}) each->entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kLife)] = &life;
        } else if (what == "settings") {
            show_settings(CCharClassAlphaAIComponent(), now->settings);
            std::printf("begins %d ", now->ai.m_tells_point);
            show(*now);
        } else if (what == "renew") {
            now->ai.renew();
            show(*now);
        } else if (what == "around") {
            const uint32_t has = words.next();
            tags = words.next();
            const float x = words.real(), y = words.real(), radius = words.real();
            entity.place.put_at({x, y, 0});
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = has & 1 ? &now->moves : nullptr;
            body = collider_of(circle(x, y, radius));
            now->moves.has(has & 2 ? body.get() : nullptr);
            const uint32_t kind = words.next();
            point->m_area = nullptr;
            if (kind == 1) {
                const float at_x = words.real(), at_y = words.real(), far = words.real();
                point->m_area = collider_of(circle(at_x, at_y, far));
            } else if (kind == 2) {
                auto shape = std::make_unique<PolygonsShape>();
                for (uint32_t left = words.next(); left--;) {
                    Polygon its;
                    its.m_closed = words.next();
                    for (uint32_t corners = words.next(); corners--;) {
                        const float at_x = words.real(), at_y = words.real();
                        its.m_corners.append({{at_x, at_y}, 1});
                    }
                    shape->m_polygons.append(its);
                }
                point->m_area = collider_of(std::move(shape));
            }
        } else if (what == "asks") {
            for (const bool whole : {false, true}) std::printf("inside %d\n", now->ai.is_inside_spawn_shape(entity, whole));
            std::printf("struck %d\nflies %d\n", int(now->settings.struck(entity)), now->ai.goes_by_motion_speed());
            CIsInsideSpawnPointShapeCondition inside;
            CIsInCombatCondition fights;
            for (CAIComponent* const each : {static_cast<CAIComponent*>(&now->ai), static_cast<CAIComponent*>(&now->plain), static_cast<CAIComponent*>(nullptr)}) {
                entity.ways[size_t(Way::kAI)] = each;
                inside.m_entity = fights.m_entity = &entity;
                std::printf("node %d\nnode %d\n", inside.holds(), fights.holds());
            }
            inside.m_entity = fights.m_entity = nullptr;
            std::printf("node %d\nnode %d\n", inside.holds(), fights.holds());
            entity.ways[size_t(Way::kAI)] = &now->ai;
        } else if (what == "factors") {
            now->settings.m_type = CCharClassAlphaAIComponent::Type(words.next());
            g_time_speed = words.real();
            for (MetroidFactors* const all : {static_cast<MetroidFactors*>(&CTunableCharClassAlphaAIComponent::s_tunable), static_cast<MetroidFactors*>(&CTunableCharClassAlphaEvolvedAIComponent::s_tunable)}) {
                float* const first = &all->core_wave_beam_boost;
                for (uint32_t i = 0; i < 30; ++i) first[i] = words.real();
            }
        } else if (what == "hit") {
            const std::string part = words.text();
            entity.ways[size_t(Way::kCollision)] = part == "-" ? nullptr : &colliders;
            colliders.m_rows[0].m_kind = StringId(part.c_str());
            now->ai.m_fights = words.next();
            entity.sleeps = now->ai.m_may_sleep = words.next();
            now->ai.m_was_impacted = false;
            Hit hit;
            hit.m_kinds = words.next();
            hit.m_touched = !words.next() ? nullptr : part == "other" ? body.get() : colliders.m_rows[0].m_collider.get();
            hit.m_damage = words.real();
            CGrabComponent grab;
            const uint32_t held = words.next();      // it may have that part, and one of the two may hold the other
            if (held) entity.ways[size_t(Way::kGrab)] = &grab;
            if (held > 1) (held == 2 ? grab.m_holder : grab.m_target) = EntityHandle(&entity);
            const HitResult answer = now->ai.met_hit(hit);
            entity.ways[size_t(Way::kGrab)] = nullptr;
            std::printf("hit %d %x %d %d %d\n", int(answer), bits(hit.m_damage), now->ai.m_was_impacted, entity.sleeps, now->ai.m_may_sleep);
        } else if (what == "mines") {
            const float preset = words.real();
            const std::string name = words.text();
            Scenario level(game_entities(), StringId("a"), StringId("b"));
            if (words.next()) level.m_paths.push_back({StringId(name.c_str()), {}});
            game_entities().m_scenario = &level;
            now->ai.add_mine_path(preset, name.c_str());
            game_entities().m_scenario = nullptr;
            show(*now);
        } else if (what == "step") {
            now->ai.m_fights = words.next();
            now->ai.CBossAIComponent::step(words.real());
            show(*now);
        } else if (what == "attacked") {
            now->ai.attack_ended(nullptr);
            show(*now);
        } else if (what == "floors") {
            delete g_level_shapes;
            g_level_shapes = new LevelShapes;
            now->ai.m_ground.m_collider = {};
            now->floors.clear();
            for (float x; words.line >> std::ws && !words.line.eof();) {
                x = words.real();
                const float y = words.real(), radius = words.real();
                now->floors.push_back(collider_of(circle(x, y, radius)));
                now->floors.back()->m8A = now->floors.back()->m_in_tree = true;
                g_level_shapes->m_space.add(*now->floors.back());
            }
            g_level_shapes->m_space.sort();
        } else if (what == "layers") {
            ArenaLayers& its = now->ai.m_layers;
            its = ArenaLayers();
            now->shapes.clear();
            const uint32_t count = words.next();
            uint32_t told = words.next();
            for (uint32_t i = 0; i < count; ++i) {
                Polygon& shape = now->shapes.emplace_back();
                shape.m_closed = words.next();
                for (uint32_t corners = words.next(); corners--;) {
                    const float x = words.real(), y = words.real();
                    shape.m_corners.append({{x, y}, 1});
                }
            }
            for (const Polygon& each : now->shapes) its.m_shapes.append(&each);
            while (told--) {
                const uint32_t kind = words.next();
                const float layer = float(words.next());
                const std::string name = words.text();
                if (kind == 0) now->ai.add_layer_path(layer, name.c_str());
                if (kind == 1) now->ai.add_layer_idle_path(layer, name.c_str());
                if (kind == 2) now->ai.add_layer_mine_path(layer, name.c_str());
            }
        } else if (what == "under") {
            const float delta = words.real(), x = words.real(), y = words.real(), her_x = words.real(), her_y = words.real();
            const bool there = words.next();
            const float mine_y = words.real();
            lowest.at.y = words.real();
            game_entities().m_player = EntityHandle(&hers);
            entity.place.put_at({x, y, 0}), hers.place.put_at({her_x, her_y, 0}), mine.place.put_at({0, mine_y, 0});
            NavFloors floors;
            while (words.line >> std::ws && !words.line.eof()) {
                NavFloors::Floor floor;
                floor.m_from.x = words.real(), floor.m_from.y = words.real(), floor.m_to.x = words.real(), floor.m_to.y = words.real();
                floors.m_floors.append(floor);
            }
            now->ai.m_floors = &floors;
            now->ai.m_giant_mine = there ? EntityHandle(&mine) : EntityHandle();
            entity.ways[size_t(Way::kLife)] = nullptr;
            now->ai.step(delta);
            entity.ways[size_t(Way::kLife)] = &life;
            now->ai.m_floor = lowest.at.y != 0 ? &lowest : nullptr;
            const std::optional<float> low = now->ai.camera_floor();
            std::printf("floors %x %x\nmine %d %x low %d %x\n", uint32_t(now->ai.m_own_floor), uint32_t(now->ai.m_her_floor), now->ai.m_shows_mine, bits(now->ai.m_mine_low), low.has_value(),
                        bits(low.value_or(9999.0f)));
            game_entities().m_player = {};
            now->ai.m_floors = nullptr, now->ai.m_floor = nullptr;
            now->ai.m_giant_mine = {};
        } else if (what == "layer") {
            const bool has = words.next();
            now->ai.m_fights = words.next();
            const uint32_t preset = words.next();
            const float delta = words.real(), x = words.real(), y = words.real(), her_x = words.real(), her_y = words.real();
            game_entities().m_player = EntityHandle(has ? &hers : nullptr);
            entity.place.put_at({x, y, 0}), hers.place.put_at({her_x, her_y, 0});
            entity.ways[size_t(Way::kAI)] = &now->ai;
            now->watch.m_entity = &entity;
            if (preset != 9) {
                now->ai.m_preset = int32_t(preset);
                now->ai.preset_changed();
                now->watch.begin();
            }
            now->ai.m_layers.step(delta, entity, now->ai.m_fights);
            const ArenaLayers& its = now->ai.m_layers;
            CAlphaHasMultiLayerArenaCondition several;
            several.m_entity = &entity;
            std::printf("layers %x %x %x %x %x\nmay %d\nchanges %d\nseveral %d\ngoes on %d\n", uint32_t(its.m_next), uint32_t(its.m_now), bits(its.m_here_for), uint32_t(its.m_own), uint32_t(its.m_hers),
                        its.may_attack(), now->ai.changes_layer(), several.holds(), int(now->watch.run(0)));
            now->ai.m_preset = 0;
            const List<String>* const all[] = {&now->ai.paths_of_preset(), &now->ai.idle_paths(), &now->ai.mine_paths()};
            const List<List<String>>* const of[] = {&its.m_paths, &its.m_idle_paths, &its.m_mine_paths};
            for (int i = 0; i < 3; ++i) {
                if (!its.of_now(*of[i])) { std::puts("its own"); continue; }
                std::printf("paths ");
                const char* space = "";
                for (const String& each : *all[i]) std::printf("%s%s", std::exchange(space, " "), each.c_str());
                std::puts("");
            }
            game_entities().m_player = {};
        } else if (what == "falls") {
            const uint32_t state = words.next();
            entity.ways[size_t(Way::kLife)] = state ? &life : nullptr;
            life.m_state = CLifeComponent::State(state);
            now->ai.m_keeps_path = true, now->ai.m_path_is_old = false;      // so that it keeps to being asked for the path
            now->ai.step(words.real());
            const int ground = ground_of(*now);
            std::printf("%s\nground %s\n", now->ai.m_path_is_old ? "path" : "no path", ground < 0 ? "none" : std::to_string(ground).c_str());
            entity.ways[size_t(Way::kLife)] = &life;
            life.m_state = {};
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
