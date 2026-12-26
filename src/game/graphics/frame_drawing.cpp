#include "game/graphics/frame_drawing.h"

#include "game/engine/frame_steps.h"
#include "game/engine/game_steps.h"
#include "game/engine/system_steps.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/quad_buffers.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

FrameDrawing* g_frame_drawing = nullptr;

void FrameDrawing::begin() {
    m_scene->begin();
    free_put_off();
    show_pictures();
}

void FrameDrawing::prepare(float delta) {
    if (!m_on)
        return;
    m_drawer->m_speed = m_paused ? 0.0f : m_speed;
    free_let_go();
    m_scene->step(delta);
}

void FrameDrawing::draw() {
    if (!m_on)
        return;
    m_drawer->tell_frame();
    m_scene->draw();
}

void FrameDrawing::present() {
    if (!m_on) return;
    show_pictures();
    g_quads.next_frame();
}

void zero_layer_vector(unsigned layer) { g_frame_drawing->m_scene->set_clear_color(layer, 0.0f, 0.0f, 0.0f); }
void begin_scene(bool) { g_frame_drawing->begin(); }
void prepare_drawing(float delta) { g_frame_drawing->prepare(delta); }
void draw_scene() { g_frame_drawing->draw(); }
void present() { g_frame_drawing->present(); }
void show_home_refused() { show_home_sign(*g_frame_drawing->m_drawer); }
void let_world_move(bool moves) { g_frame_drawing->m_scene->m_passes[kPassWorld]->m_steps = moves; }
void step_world(float delta) { g_frame_drawing->m_scene->m_passes[kPassWorld]->step(delta); }

}  // namespace msr::game
