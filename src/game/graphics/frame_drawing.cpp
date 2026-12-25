#include "game/graphics/frame_drawing.h"

#include "game/engine/frame_steps.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/quad_buffers.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

FrameDrawing* g_frame_drawing = nullptr;

void FrameDrawing::start() {
    g_drawer = m_drawer = new Drawer;
    g_quads.start();
    g_large_items = new LargeItemPool;
    g_large_items->reset();
    g_small_items = new SmallItemPool;
    g_small_items->reset();
    m_scene = new Scene;
    m_on = true;
}

FrameDrawing::~FrameDrawing() {
    delete m_scene;
    delete g_small_items;
    delete g_large_items;
    g_small_items = nullptr;
    g_large_items = nullptr;
    g_quads.end();
    delete m_drawer;
    g_drawer = nullptr;
}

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
    if (m_on)
        show_pictures();
}

void zero_layer_vector(unsigned layer) { g_frame_drawing->m_scene->set_clear_color(layer, 0.0f, 0.0f, 0.0f); }
void begin_scene(bool) { g_frame_drawing->begin(); }
void prepare_drawing(float delta) { g_frame_drawing->prepare(delta); }
void draw_scene() { g_frame_drawing->draw(); }
void present() { g_frame_drawing->present(); }

}  // namespace msr::game
