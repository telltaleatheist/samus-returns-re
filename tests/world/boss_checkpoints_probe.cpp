// Ours for boss_checkpoints.py, which has what is asked: where Samus comes back to before a boss and after it. Each request is answered with what is kept, and with what is so then.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/door_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/enemy_life.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Told : BossCheckpoints {
    void keep(const char* key, const String& start_point, const GameObject::Keeping& how) override {
        std::printf("keeps '%s' at '%s' %d %d %d from %u to %u\n", key, start_point.c_str(), how.same_too, how.all, how.writes, uint32_t(how.from), uint32_t(how.to));
    }
};

struct Door {
    CEntity entity;
    CDoorLifeComponent life;
    Door() {
        life.entity = &entity, entity.ways[size_t(Way::kLife)] = &life;
        life.m_state = CDoorLifeComponent::State::kLocked, life.m_unlocks_in = 0.6f;     // open, or soon
    }
};

// A spawn point, its group and what it made last.
struct Point {
    CCharClassComponent of_point, of_group;
    CEntity entity, group_entity, made;
    CSpawnPointComponent point;
    CSpawnGroupComponent group;
    CEnemyLifeComponent life;
    Point() {
        of_point.name = StringId("SPAWNPOINT"), of_group.name = StringId("SPAWNGROUP");
        point.entity = &entity, point.settings = &of_point, entity.parts.append(&point);
        group.entity = &group_entity, group.settings = &of_group, group_entity.parts.append(&group);
        life.entity = &made;
        group_entity.waits_for_group = false;
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    Blackboard& aside = g_game->kept(GameObject::Kept::kFourth);
    const uint32_t kPlayer = StringId("PLAYER").hash();
    const StringId kStart("StartPoint");
    CEntity player;
    CEnemyLifeComponent life;
    life.entity = &player, player.ways[size_t(Way::kLife)] = &life;
    game_entities().m_player = EntityHandle(&player);
    Told its;
    const auto scenario = std::make_unique<ScenarioEntities>(game_entities());
    Door* doors = nullptr;                           // these stay until the end: an entity deletes its parts
    Point* points = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        const auto text = [&] {
            std::string one;
            words >> one;
            return one == "-" ? std::string() : one;
        };
        const std::string what = text();
        if (what == "new") {
            its.~Told(), new (&its) Told;
            new (&aside) Blackboard;
            doors = new Door[4], points = new Point[4];
        } else if (what == "point") {
            uint32_t which, has_group, again, count, state, on, waits, in_scenario;
            words >> std::hex >> which >> has_group >> again >> count >> state >> on >> waits >> in_scenario;
            Point& one = points[which];
            one.point.m_group = EntityHandle(has_group ? &one.group_entity : nullptr);
            one.point.m_count = int32_t(count);
            one.point.m_last = EntityHandle(state ? &one.made : nullptr);
            one.made.ways[size_t(Way::kLife)] = state != 9 ? &one.life : nullptr;
            one.life.m_state = CLifeComponent::State(state);
            one.group.m_again = again;
            one.group_entity.on = on, one.group_entity.waits_for_group = waits, one.group_entity.group = in_scenario ? scenario.get() : nullptr;
        } else if (what == "shut") {
            std::vector<EntityHandle> shut, from;
            for (const char each : text())
                if (each != '.') shut.emplace_back(each == 'x' ? nullptr : &doors[each - '0'].entity);
            for (const char each : text())
                if (each != '.') from.emplace_back(each == 'x' ? nullptr : &points[each - '0'].entity);
            its.shut_doors(shut, from);
        } else if (what == "one_died") {
            its.open_doors_if_all_died();
        } else if (what == "open") {
            its.open_doors();
        } else if (what == "forget") {
            its.forget_doors();
        } else if (what == "life") {
            uint32_t state = 0, left = 0;
            words >> std::hex >> state >> left;
            life.m_state = CLifeComponent::State(state), life.m_life = std::bit_cast<float>(left);
        } else if (what == "aside") {
            aside.set(kPlayer, kStart, String(text().c_str()));
        } else if (what == "near") {
            std::string all[5];
            for (std::string& each : all) each = text();
            its.near(all[0].c_str(), all[1].c_str(), all[2].c_str(), all[3].c_str(), all[4].c_str());
        } else if (what == "began") {
            its.fight_began(StringId(text().c_str()));
        } else if (what == "died") {
            its.boss_died();
        } else if (what == "arrived") {
            its.arrived(StringId(text().c_str()));
        }
        String start("");
        const bool any = aside.get(kPlayer, kStart, &start);
        std::printf("'%s' '%s' '%s' %d aside %s doors ", its.m_before.c_str(), its.m_after.c_str(), its.m_boss.c_str(), its.m_is_dead, any ? start.c_str() : "none");
        for (int i = 0; doors && i < 4; ++i) std::printf("%d", !(doors[i].life.m_unlocks_in > 0));
        std::printf(" %zu %zu\n.\n", its.m_points.size(), its.m_doors.size());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
