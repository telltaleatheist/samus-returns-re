// What the menus' manager reaches of the input and the scripts, for its tests: apart from their glue, because the harness lays
// out every class that the glue sees.
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/script/script_host.h"

void noted_listen(msr::game::InputListener* listener);
void noted_load(const char* path, const char* name, bool run_main);

namespace msr::game {
static InputDevices devices;
InputDevices* g_input_devices = &devices;
InputQueue* g_input_queue;
void InputQueue::listen(InputListener* listener) { noted_listen(listener); }
}  // namespace msr::game

namespace msr::script {
ScriptHost* g_script_host;
ScriptHost::Load ScriptHost::load(const std::string& path, const std::string& name, bool run_main) {
    noted_load(path.c_str(), name.c_str(), run_main);
    return Load::kLoaded;
}
}  // namespace msr::script

void set_buttons(uint64_t back, uint64_t accept) {
    msr::game::devices.m_pad.m_back = back;
    msr::game::devices.m_pad.m_accept = accept;
}
