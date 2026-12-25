// What a frame calls that isn't ported, but for the drawing: each a function with the original's address, that does nothing or gives the answer
// the game has at rest. They stand in the original's order. One that is ported moves to its own file, and its line goes.
#pragma once

#include "game/math/vector3.h"

namespace msr::game {

// Called by run_frame (0x001099AC).
void step_sub_areas(float delta);              // 0x00146300, a crossing's
void step_lighting(float delta);               // 0x00110718, the surroundings' step
void drop_unused_resources(bool now);          // 0x0010FE58: when not now, 20 frames after the last load
bool player_position(Vector3* position);       // 0x001A5654, then Samus's +0x70, +0x80 and +0x90; false without Samus
void set_layer_player_position(unsigned layer, const Vector3& position);   // 0x0013D93C, the shader constant at 0x0070461C
bool loading_screen_is_active();               // 0x001755F0, which the scripts know as IsLoadingScreenActive
void gate_menu_input(float delta);             // 0x0010C5C8

// In graphics/frame_drawing.cpp, with the drawing's one object.
void zero_layer_vector(unsigned layer);        // @ 0x0012A7C4 with 0, 0, 0: the pass's clear color
void begin_scene(bool playing);                // its argument only chooses how the graphics chip is fed
void prepare_drawing(float delta);
void draw_scene();                             // holds the view test (0x005827F4)
void present();

// Called by InputQueue::hand_out (0x00135EFC).
void nothing_was_pressed();                    // 0x00136214: when the camera is a CAnimatedCameraCtrl, calls its vtable +0x2C

}  // namespace msr::game
