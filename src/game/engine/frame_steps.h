// What a frame calls that isn't ported: each a function with the original's address, that does nothing or gives the answer
// the game has at rest. They stand in the original's order. One that is ported moves to its own file, and its line goes.
#pragma once

namespace msr::game {

struct Vector3 {
    float x, y, z;
};

// Called by run_frame (0x001099AC).
void zero_layer_vector(unsigned layer);        // 0x0012A7C4: sets +0x5C, +0x60 and +0x64 of the renderer's layer to 0
float game_speed();                            // the game object's +0x374: 1, less in slow motion
void step_sub_areas(float delta);              // 0x00146300
void step_lighting(float delta);               // 0x00110718: the blend of the lights and the fog
bool scenario_is_loading();                    // 0x001300C8, which the scripts know as IsLoadingScenario
void step_prompt(float delta);                 // 0x00113760: hands on the answer of the object at *0x0076F308
void step_input(float delta);                  // 0x001136C4
void begin_scene(bool playing);                // 0x0013EFC8
void drop_unused_resources(bool now);          // 0x0010FE58: when not now, 20 frames after the last load
void step_game(float delta);                   // 0x0010C688
bool player_position(Vector3* position);       // 0x001A5654, then Samus's +0x70, +0x80 and +0x90; false without Samus
void set_layer_player_position(unsigned layer, const Vector3& position);   // 0x0013D93C, the shader constant at 0x0070461C
bool loading_screen_is_active();               // 0x001755F0, which the scripts know as IsLoadingScreenActive
void gate_menu_input(float delta);             // 0x0010C5C8

// Called by draw_frame (0x00112B80).
bool drawing_is_held();                        // the byte +0x44 of the object at 0x00113CE8
bool game_is_paused();                         // 0x001406A0, which the scripts know as IsGamePaused
bool free_camera_stops_time();                 // the game object's +0x1804, set at 0x0026E894
bool pause_lets_drawing_move();                // the game mode's vtable +0x24
void prepare_drawing(float delta);             // 0x0012BAB0
void draw_scene();                             // 0x0012BA84, which holds the view test (0x005827F4)
void present();                                // 0x0012BB0C, without its wait (0x00156450): docs/main-loop.md

}  // namespace msr::game
