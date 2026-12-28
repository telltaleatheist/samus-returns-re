// The plant that fills a passage, on the requests of tests/world/blocking_plant.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/blocking_plant_ai.h"
#include "game/world/entity.h"
#include "game/world/level_loading.h"
#include "game/world/enemy_life.h"
#include "game/world/life_component.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Plant {
    explicit Plant(std::istringstream& given) {
        std::string name;
        bool animated = false;
        given >> name >> animated >> entity.sleeps >> ai.m_may_sleep;
        entity.made_by = StringId(name.c_str());
        ai.entity = life.entity = animation.entity = &entity;
        entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kLife)] = &life;
        if (animated) entity.ways[size_t(Way::kAnimation)] = &animation;
    }
    ~Plant() { entity.ways.fill(nullptr); }

    CEntity entity;
    CBlockingPlantAIComponent ai;
    CEnemyLifeComponent life;
    CAnimationComponent animation;
};

std::string kept(const std::string& name) {
    bool on = false;
    return g_game->m_board.get(section_of_level(), StringId(name.c_str()), &on) ? on ? "b1" : "b0" : "-";
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity& who, const char* name, uint32_t flags, int32_t frame) {
    return who.way(Way::kAnimation) && std::printf("plays %s bf800000 %x %d\n", name, flags, frame);
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    g_game->m_scenario = StringId("s000");
    std::unique_ptr<Plant> plant;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream given(line);
        std::string what, answer = "-";
        given >> what;
        given >> std::hex;
        Blackboard& board = g_game->m_board;
        Hit hit;
        uint32_t number = 0;
        if (what == "new") {
            board.lock(false), board.clear();
            plant = std::make_unique<Plant>(given);
            std::puts("."), std::fflush(stdout);
            continue;
        }
        CBlockingPlantAIComponent& ai = plant->ai;
        if (what == "board") {
            std::string name;
            given >> name >> number, board.set(section_of_level(), StringId(name.c_str()), number != 0);
        } else if (what == "locked") given >> number, board.lock(number);
        else if (what == "met") given >> number, hit.m_kinds = number, answer = std::to_string(int(ai.met_hit(hit)));
        else if (what == "hurt") given >> number, plant->life.m_state = static_cast<CLifeComponent::State>(number), ai.was_hurt(hit);
        else if (what == "comes") ai.came_from_point();
        else if (what == "renews") ai.renew();
        std::printf("answer %s '%s' sleeps %d %d kept %s %s\n.\n", answer.c_str(), hit.m_action.c_str(), plant->entity.sleeps, ai.m_may_sleep, kept(std::string(plant->entity.made_by.c_str()) + "_Active").c_str(), kept("Other_Active").c_str());
        std::fflush(stdout);
    }
}
