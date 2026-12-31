// The sign for a Metroid nearby, on the requests of tests/world/metroid_radar.py, which has the original's side. stdin: a command to a line; stdout: what it is afterwards, and a line with a dot.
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
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/melee_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/metroid_radar.h"
#include "game/menus/sprite.h"
#include "game/minimap/minimap.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/alpha_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Radar : MetroidRadar {
    using MetroidRadar::m_white, MetroidRadar::m_colored, MetroidRadar::m_base, MetroidRadar::m_flare, MetroidRadar::m_grows, MetroidRadar::m_shows, MetroidRadar::m_finds, MetroidRadar::m_waits_for_fight,
        MetroidRadar::m_group, MetroidRadar::m_nearness, MetroidRadar::m_light, MetroidRadar::m_forced, MetroidRadar::m_forced_nearness, MetroidRadar::m_forced_is_heard, MetroidRadar::m_looked_in;
};

template <class Part>
struct One {
    CCharClassComponent settings;
    CEntity entity;
    Part* its;
    One(const std::string& name, const char* part) {
        settings.name = StringId(part);
        entity.name = StringId(name.c_str());
        auto made = std::make_unique<Part>();
        its = made.get();
        its->take_settings(&settings, false);
        its->is_enabled = false;
        entity.add(std::move(made));
        entity.on = false;
    }
};
struct Creature {
    CEntity entity;
    CCharClass kind;
    CAlphaAIComponent ai;
};
struct Group {
    std::unique_ptr<One<CSpawnGroupComponent>> own;
    std::vector<std::unique_ptr<One<CSpawnPointComponent>>> points;
    std::vector<std::unique_ptr<Creature>> creatures;
};

template <class Camera>
struct Quiet : Camera {
    void begin(CameraObject&) override {}
    void end() override {}
    void came() override {}
    void went() override {}
};
struct QuietBoss : Quiet<CBossCameraCtrl> {
    using CBossCameraCtrl::m_boss;
};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    listen_to_sounds();
    CTunableMetroidRadar::s_tunable.detection_distance_in_tiles = 3, CTunableMetroidRadar::s_tunable.unit_length = 800;
    EntityLists& lists = game_entities();
    CEntity samus, eye;
    CCameraComponent view;
    view.entity = &eye, eye.ways[size_t(Way::kCamera)] = &view;
    lists.m_waiting.push_back(&eye);
    QuietBoss boss;
    Quiet<CAnimatedCameraCtrl> animated;
    Quiet<CMeleeCameraCtrl> melee;
    Quiet<CSynchronizedBlockCameraCtrl> synchronized;
    Quiet<CCameraCtrl> other;
    CCameraCtrl* const cameras[] = {nullptr, &boss, &animated, &melee, &synchronized, &other};
    std::unique_ptr<Scenario> level;
    std::unique_ptr<Minimap> map;
    std::unique_ptr<Radar> radar;
    std::unique_ptr<CSprite> pictures[4];
    std::vector<Group> groups;
    std::set<std::string> flags;
    const auto clear = [&] {
        radar.reset(), g_minimap = nullptr, map.reset();
        view.m_at_play.clear(), boss.m_boss = {};
        if (level) level->m_actors.clear();
        groups.clear(), level.reset(), flags.clear();
    };
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto text = [&words] { std::string its; return words >> its, its; };
        const auto id = [&text] { return StringId(text().c_str()); };
        if (what == "new") {
            clear();
            g_game->m_board.~Blackboard();
            new (&g_game->m_board) Blackboard;
            g_game->m_metroids_after_her = 0;
            g_step_count = 1;
            crt::seed_random(next());
            level = std::make_unique<Scenario>(lists, StringId("level"), id());
            lists.m_scenario = level.get();
            lists.m_player = EntityHandle(&samus);
            radar = std::make_unique<Radar>();
            PartRef<CSprite>* const refs[] = {&radar->m_white, &radar->m_colored, &radar->m_base, &radar->m_flare};
            for (int i = 0; i < 4; ++i) pictures[i] = std::make_unique<CSprite>(), *refs[i] = pictures[i].get();
            radar->reset();
        } else if (what == "map") {                  // behind the groups: each has its sign on a square of its own
            MinimapData data;
            data.m_columns = 8, data.m_rows = 2, data.m_name = StringId("map");
            data.m_square_size = {real(), real()};
            const uint32_t on = next();
            data.m_offsets[on] = {real(), real()};
            for (uint8_t i = 0; i < 2; ++i) {
                MinimapSquare& each = data.m_squares.emplace_back();
                each.m_column = i, each.m_low = {real(), real()}, each.m_high = {real(), real()};
            }
            for (size_t i = 0; i < groups.size(); ++i) {
                MinimapSquare& each = data.m_squares.emplace_back();
                each.m_column = static_cast<uint8_t>(i), each.m_row = 1;
                MinimapSign& sign = each.m_signs.emplace_back();
                sign.m_entity = String(groups[i].own->entity.name.c_str()), sign.m_is = MinimapSign::kMetroid;
            }
            map = std::make_unique<Minimap>();
            map->m_maps.emplace_back(std::move(data));
            map->m_shown = &map->m_maps.back();
            map->m_shown->m_level = on;
            g_minimap = map.get();
        } else if (what == "mark") {                 // as the Metroid finder does
            g_game->m_board.set(StringId("GAME").hash(), StringId("CurrentMetroidID"), String(text().c_str()));
            g_game->m_board.set(StringId("GAME").hash(), StringId("CurrentMetroidScenario"), String("map"));
        } else if (what == "square") {
            map->m_last_column = static_cast<int32_t>(next()), map->m_last_row = static_cast<int32_t>(next());
        } else if (what == "shown") {
            map->m_shown = next() ? &map->m_maps.back() : nullptr;
        } else if (what == "group") {
            Group its;
            const std::string name = text(), arena = text();
            its.own = std::make_unique<One<CSpawnGroupComponent>>(name, "SPAWNGROUP");
            its.own->its->m_arena = StringId(arena == "-" ? "" : arena.c_str());
            its.own->its->m_deaths = StringId(("entity_" + name + "_deaths").c_str());
            flags.insert("entity_" + name + "_discovered");
            groups.push_back(std::move(its));
        } else if (what == "point") {
            Group& of = groups.at(next());
            auto its = std::make_unique<One<CSpawnPointComponent>>(text(), "SPAWNPOINT");
            its->its->makes = id();
            its->its->m_group = EntityHandle(&of.own->entity);
            its->entity.place.put_at({real(), real(), 0});
            if (next()) {
                its->its->m_area = std::make_unique<Collider>();
                its->its->m_area->m_bounds = {{real(), real()}, {real(), real()}};
                its->its->m_area->m_bounds_are_old = false;
            }
            level->m_actors.emplace_back(&its->entity);
            of.own->its->m_points.push_back(its->its);
            of.points.push_back(std::move(its));
        } else if (what == "creature") {
            Group& of = groups.at(next());
            auto its = std::make_unique<Creature>();
            its->kind.name = id(), its->entity.actor_class = &its->kind;
            if (const std::string by = text(); by != "-") its->entity.made_by = StringId(by.c_str());
            its->ai.entity = &its->entity;
            if (next()) its->entity.ways[size_t(Way::kAI)] = &its->ai;
            of.own->its->m_made.emplace_back(&its->entity);
            of.creatures.push_back(std::move(its));
        } else if (what == "add") {                  // as its first Metroid has come
            CSpawnGroupComponent& its = *groups.at(next()).own->its;
            level->m_metroid_groups.emplace_back(&its);
            if (*its.arena()) level->m_arenas.add(its);
        } else if (what == "select") {
            const StringId arena = id();
            level->m_arenas.find(arena)->m_selected = Arena::Group(groups.at(next()).own->its);
        } else if (what == "over") {
            const StringId arena = id();
            level->m_arenas.find(arena)->m_all_dead = next();
        } else if (what == "deaths") {
            const std::string name = "entity_" + text() + "_deaths";
            g_game->m_board.set(section_of_level(), StringId(name.c_str()), static_cast<int32_t>(next()));
        } else if (what == "flag") {
            const std::string name = text();
            flags.insert(name);
            g_game->m_board.set(section_of_level(), StringId(name.c_str()), next() != 0);
        } else if (what == "her") {
            samus.place.put_at({real(), real(), 0});
        } else if (what == "player") {
            lists.m_player = next() ? EntityHandle(&samus) : EntityHandle();
        } else if (what == "inside") {
            CSpawnGroupComponent& its = *groups.at(next()).own->its;
            its.m_player_inside = next();
        } else if (what == "fights") {
            Group& of = groups.at(next());
            CAlphaAIComponent& its = of.creatures.at(next())->ai;
            its.m_target_inside = next();
        } else if (what == "camera") {
            view.m_at_play.clear();
            if (CCameraCtrl* const first = cameras[next()]) view.m_at_play.append(first);
        } else if (what == "boss") {
            Group& of = groups.at(next());
            boss.m_boss = EntityHandle(&of.creatures.at(next())->entity);
        } else if (what == "larvae") {
            g_game->m_metroids_after_her = static_cast<int32_t>(next());
        } else if (what == "later") {
            ++g_step_count;
        } else if (what == "look") {
            radar->look(next());
        } else if (what == "step") {
            const float seconds = real();
            radar->step(seconds, next());
        } else if (what == "dies") {
            Group& of = groups.at(next());
            radar->metroid_dies(of.creatures.at(next())->entity);
        } else if (what == "force") {
            const auto finds = static_cast<int32_t>(next());
            const float nearness = real();
            const bool is_heard = next(), at_fight = next();
            radar->force(finds, nearness, is_heard, at_fight);
        } else if (what == "go") {
            radar->let_go();
        } else if (what == "silent") {
            radar->m_is_silent = next();
        } else if (what == "scream") {
            std::printf("screams in %x\n", bits(radar->seconds_to_scream()));
        } else if (what == "reset") {
            radar->reset();
        }
        const CSpawnGroupComponent* const group = radar->m_group.get();
        std::printf("radar %d %d %d %d %s %x %x forced %d %x %d %d at %u\n", radar->m_grows, radar->m_shows, radar->m_finds, radar->m_waits_for_fight, group ? group->entity->name.c_str() : "-", bits(radar->m_nearness),
                    bits(radar->m_light), radar->m_forced, bits(radar->m_forced_nearness), radar->m_forced_is_heard, radar->m_is_silent, radar->m_looked_in);
        std::fputs("colors", stdout);
        for (const auto& each : pictures) {
            const Color& its = each->m_own.m_color;
            for (const float part : {its.r, its.g, its.b, its.a}) std::printf(" %x", bits(part));
        }
        std::puts("");
        for (const std::string& each : flags)
            if (bool its = false; g_game->m_board.get(section_of_level(), StringId(each.c_str()), &its)) std::printf("kept %s %d\n", each.c_str(), its);
        for (size_t i = 0; map && i < groups.size(); ++i) {
            MinimapCell& cell = *map->m_maps.back().cell(static_cast<int32_t>(i), 1);
            if (cell.m_state) std::printf("map %s\n", groups[i].own->entity.name.c_str());
            cell.m_state = 0;
        }
        if (String its; g_game->m_board.get(StringId("GAME").hash(), StringId("CurrentMetroidID"), &its) && *its.c_str()) std::printf("marked %s\n", its.c_str());
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    clear();
}
