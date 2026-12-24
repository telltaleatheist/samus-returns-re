#include "game/engine/frame_steps.h"

namespace msr::game {

void zero_layer_vector(unsigned) {}
float game_speed() { return 1.0f; }
void step_sub_areas(float) {}
void step_lighting(float) {}
bool scenario_is_loading() { return false; }
void step_prompt(float) {}
void step_input(float) {}
void begin_scene(bool) {}
void drop_unused_resources(bool) {}
void step_game(float) {}
bool player_position(Vector3*) { return false; }
void set_layer_player_position(unsigned, const Vector3&) {}
bool loading_screen_is_active() { return false; }
void gate_menu_input(float) {}

bool drawing_is_held() { return false; }
bool game_is_paused() { return false; }
bool free_camera_stops_time() { return false; }
bool pause_lets_drawing_move() { return false; }
void prepare_drawing(float) {}
void draw_scene() {}
void present() {}

}  // namespace msr::game
