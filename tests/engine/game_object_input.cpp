// The input that the game object's tests give it. Apart from their glue, because the harness reads every class that sees, and
// the devices' say nothing of their size.
#include "game/engine/game_object.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"

void listener_added(const msr::game::InputListener* listener);
void set_accept(uint64_t input) { msr::game::g_input_devices->m_pad.m_accept = input; }

namespace msr::game {
static InputDevices devices;
InputDevices* g_input_devices = &devices;
InputQueue* g_input_queue;
void InputQueue::listen(InputListener* listener) { listener_added(listener); }
void InputQueue::stop_listening(InputListener*, bool) {}
}  // namespace msr::game
