#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"

namespace msr::game {

void GameObject::ask_for_scenario(const String& level, const String& scenario, const String& start_point, const StringId& player_name,
                                  uint8_t fade_in, const String& a5C, const String& camera) {
    m_request.m_asked = true;
    m_request.m_level = level;
    m_request.m_scenario = scenario;
    m_request.m_start_point = start_point;
    m_request.m_player_name = player_name;
    m_request.m_camera = camera;
    m_request.m_fade_in = fade_in;
    m_request.m59 = false;
    m_request.m5C = a5C;
    m_request.m5A = true;
    m_request.m70 = false;
    m_request.m71 = false;
    script::call("guicallbacks.OnLoadScenarioRequest", {level.c_str(), scenario.c_str(), player_name.c_str(), m_request.m59});
    show_minimap_board();
    m_board.lock(true);
}

}  // namespace msr::game
