// The fights that go from cave to cave, on the requests of tests/world/arenas.py, which has the original's side. stdin: a command to a line; stdout: what is kept, the arenas and the groups, and a line with a dot.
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
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/minimap/minimap.h"
#include "game/tunables/world_tunables.h"
#include "game/world/arenas.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/trigger_component.h"

using namespace msr;
using namespace msr::game;

namespace {

struct One {
    CCharClassComponent settings;
    CEntity entity;
    One(const std::string& name, const char* part, std::unique_ptr<CComponent> its) {
        settings.name = StringId(part);
        entity.name = StringId(name.c_str());
        its->take_settings(&settings, false);
        its->is_enabled = false;
        entity.add(std::move(its));
        entity.on = false;
    }
};
struct Group {
    std::unique_ptr<One> own, trigger;
    std::vector<std::unique_ptr<One>> points;
    CSpawnGroupComponent& part() const { return static_cast<CSpawnGroupComponent&>(*own->entity.parts[0]); }
};

struct Seen : Arenas {
    using Arenas::m_all;
};

std::string named(const Arena::Group& its) { return its ? its->entity->name.c_str() : "-"; }

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    EntityLists& lists = game_entities();
    std::unique_ptr<Scenario> level;
    Minimap map;                                     // without a square: it is asked only for the Metroid finder's mark
    map.m_maps.emplace_back(MinimapData{}).m_data.m_name = StringId("map");
    map.m_shown = &map.m_maps.back();
    g_minimap = &map;
    Seen* arenas = nullptr;                          // the level's own
    std::vector<Group> groups;
    std::set<std::string> flags, texts;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto text = [&words] { std::string its; return words >> its, its; };
        const auto id = [&text] { return StringId(text().c_str()); };
        if (what == "new") {
            if (level) level->m_actors.clear();
            groups.clear(), level.reset(), flags.clear(), texts.clear();
            g_game->m_board.~Blackboard();
            new (&g_game->m_board) Blackboard;
            crt::seed_random(next());
            CTunableArenaManager::s_tunable.select_previous_arena_probability = std::bit_cast<float>(next());
            level = std::make_unique<Scenario>(lists, StringId("level"), StringId("scenario"));
            lists.m_scenario = level.get();
            arenas = static_cast<Seen*>(&level->m_arenas);
        } else if (what == "group") {
            Group its;
            const std::string name = text(), arena = text();
            its.own = std::make_unique<One>(name, "SPAWNGROUP", std::make_unique<CSpawnGroupComponent>());
            its.part().m_arena = StringId(arena == "-" ? "" : arena.c_str());
            if (next()) {
                its.trigger = std::make_unique<One>("TG" + name.substr(2), "TRIGGER", std::make_unique<CColliderTriggerComponent>());
                level->m_actors.emplace_back(&its.trigger->entity);
            }
            for (std::string point = text(); !point.empty(); point = text()) {
                its.points.push_back(std::make_unique<One>(point, "SPAWNPOINT", std::make_unique<CSpawnPointComponent>()));
                its.part().m_points.push_back(static_cast<CSpawnPointComponent*>(its.points.back()->entity.parts[0]));
            }
            flags.insert("entity_" + name + "_discovered");
            if (arena != "-")
                for (const char* const each : {"_AllDead", "_UseIntro"}) flags.insert("Arena_" + arena + each);
            for (const char* const each : {"_SG", "_PREV_SG"}) texts.insert("Arena_" + arena + each);
            groups.push_back(std::move(its));
        } else if (what == "add") {
            arenas->add(groups.at(next()).part());
        } else if (what == "remove") {
            arenas->remove(groups.at(next()).part());
        } else if (what == "dies") {
            arenas->last_died(groups.at(next()).part());
        } else if (what == "begin") {
            arenas->begin();
        } else if (what == "default" || what == "select") {
            const StringId arena = id(), group = id();
            what == "select" ? arenas->select(arena, group) : arenas->set_default(arena, group);
        } else if (what == "another") {
            arenas->select_another(id());
        } else if (what == "mark") {
            g_game->m_board.set(StringId("GAME").hash(), StringId("CurrentMetroidID"), String(text().c_str()));
            g_game->m_board.set(StringId("GAME").hash(), StringId("CurrentMetroidScenario"), String("map"));
        } else if (what == "flag") {
            const StringId name = id();
            g_game->m_board.set(section_of_level(), name, next() != 0);
        } else if (what == "text") {
            const StringId name = id();
            g_game->m_board.set(section_of_level(), name, String(text().c_str()));
        }
        std::vector<std::string> kept;
        for (const std::string& each : flags)
            if (bool its = false; g_game->m_board.get(section_of_level(), StringId(each.c_str()), &its)) kept.push_back(each + (its ? " 1" : " 0"));
        for (const std::string& each : texts)
            if (String its; g_game->m_board.get(section_of_level(), StringId(each.c_str()), &its)) kept.push_back(each + " " + its.c_str());
        if (String its; g_game->m_board.get(StringId("GAME").hash(), StringId("CurrentMetroidID"), &its) && *its.c_str()) std::printf("marked %s\n", its.c_str());
        std::ranges::sort(kept);
        for (const std::string& each : kept) std::printf("kept %s\n", each.c_str());
        for (const Arena& each : arenas->m_all) {
            std::printf("arena %s first '%s' now %s over %d of", each.m_name.c_str(), each.m_default.c_str(), named(each.m_selected).c_str(), each.m_all_dead);
            for (const Arena::Group& one : each.m_groups) std::printf(" %s", named(one).c_str());
            std::puts("");
        }
        for (const Group& each : groups) {
            std::printf("group %s %d trigger %s", each.own->entity.name.c_str(), each.part().m_on, each.trigger ? each.trigger->entity.parts[0]->is_enabled ? "1" : "0" : "-");
            for (const auto& point : each.points) std::printf(" %d", point->entity.on);
            std::puts("");
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
