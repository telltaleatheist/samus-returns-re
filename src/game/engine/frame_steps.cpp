#include "game/engine/frame_steps.h"

namespace msr::game {

void zero_layer_vector(unsigned) {}
void step_sub_areas(float) {}
void step_lighting(float) {}
void begin_scene(bool) {}
void drop_unused_resources(bool) {}
bool player_position(Vector3*) { return false; }
void set_layer_player_position(unsigned, const Vector3&) {}
bool loading_screen_is_active() { return false; }
void gate_menu_input(float) {}

void prepare_drawing(float) {}
void draw_scene() {}
void present() {}

void nothing_was_pressed() {}

}  // namespace msr::game
