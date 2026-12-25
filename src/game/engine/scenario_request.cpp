#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"

namespace msr::game {

void GameObject::ask_for_scenario(const String& level, const String& scenario, const String& a2C, const StringId& start_point, bool a58,
                                  const String& a5C, const String& a44) {
    m_request.m_asked = true;
    m_request.m_level = level;
    m_request.m_scenario = scenario;
    m_request.m2C = a2C;
    m_request.m_start_point = start_point;
    m_request.m44 = a44;
    m_request.m58 = a58;
    m_request.m59 = false;
    m_request.m5C = a5C;
    m_request.m5A = true;
    m_request.m70 = false;
    m_request.m71 = false;
    script::call("guicallbacks.OnLoadScenarioRequest", {level.c_str(), scenario.c_str(), start_point.c_str(), m_request.m59});
    keep_before_scenario();
}

}  // namespace msr::game
