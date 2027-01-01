// What stands behind the title and where it is seen from, in words: after play it has to be what it was as the program began.
#pragma once
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "game/camera/camera_component.h"
#include "game/camera/camera_controller.h"
#include "game/engine/game_steps.h"
#include "game/world/entity_lists.h"

inline std::string title_now() {
    using namespace msr::game;
    EntityLists& lists = game_entities();
    std::vector<std::string> names;
    for (const auto* const list : {&lists.m_stepped.m_entities, &lists.m_idle.m_entities})
        for (const CEntity* const each : *list) names.emplace_back(each->name.c_str());
    std::ranges::sort(names);
    std::string all = lists.m_first_player.get() || lists.m_second_player.get() || lists.m_third_player.get() ? "a player," : "no player,";
    for (const std::string& each : names) all += " " + each;
    CCameraComponent* const camera = game_camera(lists);
    if (!camera || !camera->first()) return all + ", no camera";
    const auto& now = camera->first()->m_now;
    char seen[160];
    std::snprintf(seen, sizeof seen, ", seen by %s from %.1f %.1f %.1f along %.3f %.3f %.3f, %.1f wide", camera->first()->m_name.c_str(), double(now.position.x), double(now.position.y), double(now.position.z),
                  double(now.direction.x), double(now.direction.y), double(now.direction.z), double(now.field));
    return all + seen;
}
