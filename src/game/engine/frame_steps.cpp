#include "game/engine/frame_steps.h"

#include "game/graphics/surroundings.h"
#include "game/world/sub_areas.h"

namespace msr::game {

void step_sub_areas(float seconds) { if (g_sub_areas) g_sub_areas->step(seconds); }
void step_lighting(float delta) { if (g_surroundings) g_surroundings->step(delta); }
void drop_unused_resources(bool) {}
bool player_position(Vector3*) { return false; }
void set_layer_player_position(unsigned, const Vector3&) {}
bool loading_screen_is_active() { return false; }
void gate_menu_input(float) {}

void nothing_was_pressed() {}

}  // namespace msr::game
