#include "game/engine/frame.h"

#include "crt/arm_float.h"
#include "game/engine/frame_counts.h"
#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_devices.h"
#include "game/input/prompt.h"
#include "game/lua/script_garbage.h"

namespace msr::game {

using crt::canonical;

// Left out, because nothing uses what they give: a read of the renderer (0x0012B6FC), the player's position less the
// camera's (0x00109B00 to 0x00109B44), and the calls that only make sure an object exists.
bool run_frame() {
    zero_layer_vector(0);
    g_clock->step(game_speed(), StepLength::kFixed);
    const float delta = g_clock->m_delta;
    step_sub_areas(delta);
    step_lighting(delta);
    if (scenario_is_loading())
        return true;

    step_prompt(delta);
    step_input(delta);
    begin_scene(true);
    drop_unused_resources(false);
    step_game(delta);
    ++g_frame_counts.m_frames;
    count_frame(g_clock->elapsed_seconds());
    Vector3 position;
    if (player_position(&position)) {
        set_layer_player_position(0, position);
        set_layer_player_position(3, position);
    }
    if (!loading_screen_is_active())
        draw_frame(delta);

    g_frame_counts.m_garbage_seconds = canonical(g_frame_counts.m_garbage_seconds + delta);
    if (g_frame_counts.m_garbage_seconds >= 0.0f) {   // an interval of 0 (0x00109B98): every frame
        g_frame_counts.m_garbage_seconds = 0.0f;
        collect_script_garbage();
    }
    gate_menu_input(delta);
    return true;
}

void draw_frame(float delta) {
    if (cutscene_is_loading())
        return;
    if (game_is_paused() && (free_camera_stops_time() || !pause_lets_drawing_move()))
        delta = 0.0f;
    prepare_drawing(delta);
    draw_scene();
    present();
}

}  // namespace msr::game
