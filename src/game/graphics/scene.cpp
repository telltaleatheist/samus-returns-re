#include "game/graphics/scene.h"

#include <bit>
#include <iterator>
#include <utility>

#include "crt/arm_float.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

namespace {

// Every object's item, in order. FIX (A): those past the room are left out.
void draw_all(PassObjects* objects, const PassLook& look, const SceneCamera* camera, ItemDrawer& drawer) {
    uint32_t count = 0;
    const CameraView* view = nullptr;
    if (objects) {
        uint32_t all = 0;
        PassObject* const* const object = objects->all(&all);
        for (uint32_t i = 0; i < all; ++i) {
            object[i]->make_ready(true);
            DrawnItem* const item = object[i]->item();
            if (count < std::size(g_pass_items))
                g_pass_items[count++] = item;
        }
        view = camera->m_view;
    }
    drawer.draw(look, view, g_pass_items, count);
}

}  // namespace

ShownRange g_shown;
DrawnItem* g_pass_items[0x400];

FlatKind::FlatKind(uint32_t screen) : m_drawer(make_item_drawer(screen, false, false)), m_screen(screen) {}
FlatKind::~FlatKind() { delete m_drawer; }
void FlatKind::draw(PassObjects* objects, const PassLook& look, bool, bool) { draw_all(objects, look, m_camera, *m_drawer); }

OverlayKind::OverlayKind(uint32_t screen) : m_drawer(make_item_drawer(screen, false, true)), m_screen(screen) {}
OverlayKind::~OverlayKind() { delete m_drawer; }
void OverlayKind::draw(PassObjects* objects, const PassLook& look, bool, bool) { draw_all(objects, look, m_camera, *m_drawer); }

WorldKind::WorldKind(uint32_t screen) : m_gatherer(new ItemGatherer), m_screen(screen), m_drawer(make_item_drawer(screen, true, false)) {}
WorldKind::~WorldKind() {
    delete m_gatherer;
    delete m_drawer;
}
void WorldKind::start() {
    m_gatherer->start();
    m_drawer->start();
}
void WorldKind::stop() {
    m_gatherer->stop();
    m_drawer->stop();
}

void WorldKind::draw(PassObjects* objects, const PassLook& look, bool only_seen, bool m141) {
    const CameraView* const view = m_camera->m_view;
    m_items.clear();
    if (!objects)
        return;
    if (!only_seen) {
        draw_all(objects, look, m_camera, *m_drawer);
        return;
    }
    m_gatherer->set_camera(m_camera);
    m_gatherer->gather(*objects, m_items, m141);
    m_drawer->draw(look, view, m_items.begin(), m_items.size());
}

ScenePass::ScenePass(uint32_t number, PassKind* kind, uint32_t room)
    : m_number(number), m_kind(kind), m_view{0, 0, kind->screen() == 1 ? 320u : 400u, 240, 0.0f, 1.0f}, m_is_world(kind->is_world()),
      m_room(room), m_aspect(float(m_view.m_width) / 240.0f), m_aspect_inverse(1.0f / m_aspect) {}

void ScenePass::begin() {
    if (m_layer)
        m_layer->m_objects->begin_frame();
}

void ScenePass::step(float delta) {
    if (m_layer && m_steps && m_layer->m_camera)
        m_layer->m_objects->step(delta);
}

void ScenePass::draw() {
    if (m_layer && m_draws)
        draw_layer(*m_layer, m_kind, {{m_clear_color[0], m_clear_color[1], m_clear_color[2]}, m_clear_depth, &m_view, m_clears_color, m_clears_depth});
}

void ScenePass::set_only_seen(bool on) {
    m_only_seen = on;
    if (m_layer)
        m_layer->m_only_seen = on;
}

void ScenePass::set_camera(SceneCamera* camera) {
    m_camera = camera;
    if (camera) camera->m_view->m_width_by_height = crt::canonical(float(m_view.m_width) / float(m_view.m_height));
    if (m_layer) m_layer->set_camera(camera);
}

void ScenePass::add(PassObject* object) {
    m_objects.append(object);
    if (m_layer) m_layer->add(object);
}

void ScenePass::remove(PassObject* object) {
    m_objects.remove(object);
    if (m_layer) m_layer->remove(object);
}

void ScenePass::set_layer(SceneLayer* layer) {
    if (m_layer == layer) return;
    if (m_layer) {
        m_layer->remove(m_first_object);
        m_layer->remove(m_second_object);
        for (PassObject* object : m_objects) m_layer->remove(object);
        m_layer->set_camera(nullptr);
        m_layer->m_pass = nullptr;
    }
    m_layer = layer;
    if (!layer) return;
    layer->m_pass = this;
    layer->set_camera(m_camera);
    layer->m_only_seen = m_only_seen;
    for (PassObject* object : m_objects) layer->add(object);
    for (PassObject* object : {m_first_object, m_second_object})
        if (object) {
            layer->add(object);
            object->v38(false);
            object->step(0.0f);
        }
}

void ScenePass::new_layer() {
    set_layer(new SceneLayer(m_is_world));
}

void SceneLayer::leave_out(bool out) {
    if (g_large_items) g_large_items->set_on(!out);
    m_objects->leave_out(out);
}

void ScenePass::leave_out(bool out) {
    if (m_layer) m_layer->leave_out(out);
    if (m_first_object) m_first_object->m_left_out = false;
}

void ScenePass::delete_layer() {
    SceneLayer* const layer = m_layer;
    if (!layer) return;
    set_layer(nullptr);
    layer->leave_out(false);
    delete std::exchange(layer->m_groups, nullptr);
    layer->m_objects->delete_all();
    delete layer;
}

void draw_layer(SceneLayer& layer, PassKind* kind, const PassLook& look) {
    if (!kind || !layer.m_camera)
        return;
    if (layer.m_first_items + layer.m_second_items != 0)
        find_seen_large_items(layer.m_camera->m_view);
    kind->set_camera(layer.m_camera);
    kind->draw(layer.m_objects, look, layer.m_only_seen, layer.m141);
    g_small_items->end_layer();
    g_large_items->end_layer();
}

Scene::Scene()
    : m_overlay_top(new OverlayKind(0)), m_overlay_touch(new OverlayKind(1)), m_flat_top(new FlatKind(0)), m_flat_touch(new FlatKind(1)),
      m_world(new WorldKind(0)) {
    m_passes.resize(kPassCount);
    m_shown.resize(3);
    const struct {
        PassKind* kind;
        uint32_t room;
        bool runs, only_seen, clears_color, clears_depth;
    } passes[kPassCount] = {
        {m_world, 0x800, true, true, true, true},
        {m_flat_touch, 0x800, true, false, true, false},
        {m_flat_top, 0x100, true, false, false, false},
        {m_overlay_top, 0x80, false, false, true, true},
        {m_overlay_touch, 0x40, false, false, true, true},
    };
    for (uint32_t i = 0; i < kPassCount; ++i) {
        ScenePass* const pass = m_passes[i] = new ScenePass(i, passes[i].kind, passes[i].room);
        pass->m_draws = pass->m_steps = passes[i].runs;
        pass->set_only_seen(passes[i].only_seen);
        pass->m_clears_color = passes[i].clears_color;
        pass->m_clears_depth = passes[i].clears_depth;
    }
    m_shown[0] = m_passes[kPassWorld];
    m_shown[1] = m_passes[kPassTop];
    m_shown[2] = m_passes[kPassTouch];
    g_shown.m_scene = this;
}

Scene::~Scene() {
    for (ScenePass* pass : m_passes)
        delete pass;
    delete m_own_light;
    for (PassKind* kind : {m_overlay_top, m_overlay_touch, m_flat_top, m_flat_touch, m_world})
        delete kind;
    g_shown.m_scene = nullptr;
}

void Scene::start() {
    for (PassKind* const kind : {m_world, m_overlay_top, m_overlay_touch, m_flat_top, m_flat_touch}) kind->start();
    m_own_light = new LightInPass;
    m_own_light->set_shape(LightInPass::kDirection);
    m_own_light->set_on(false);
    SceneLight& light = *m_own_light->m_item->light();
    light.m_strength = 1.0f;
    light.set_diffuse({1, 1, 1, 1});
    light.set_highlight(0, {1, 1, 1, 1});
    light.set_highlight(1, {1, 1, 1, 1});
    light.set_ambient({0, 0, 0, 0});
    light.m_direction = {-0x1.608afep-1f, -0x1.608afep-1f, -0x1.d15b5p-3f};
    light.m_at_corners = 0;
    m_passes[kPassWorld]->m_first_object = m_own_light;   // 0x0013D68C
}

void Scene::set_own_light(bool on) {
    if (m_own_light) m_own_light->set_on(on);
}

bool Scene::own_light_is_on() const { return m_own_light && m_own_light->m_on; }

void Scene::begin() {
    const uint32_t count = m_passes.size();
    for (uint32_t i = 0; i < count; ++i)
        if (ScenePass* const pass = m_passes[i])
            pass->begin();
}

void Scene::step(float delta) {
    if (std::bit_cast<int32_t>(delta) < 0x358637BD)   // 0.000001, compared as whole numbers: a NaN without its sign steps
        return;
    const int32_t count = int32_t(m_shown.size());
    for (int32_t i = 0; i < count; ++i)
        if (ScenePass* const pass = m_shown[uint32_t(i)])
            pass->step(delta);
}

void Scene::draw() {
    if (const SceneCamera* const camera = m_passes[kPassWorld]->m_camera)
        g_small_items->find_seen(camera->m_view);
    if (!(g_shown.m_last_is_made & 1)) {
        g_shown.m_last_is_made = 1;
        g_shown.m_last = m_shown.size() - 1;
    }
    for (uint32_t i = g_shown.m_first; i <= g_shown.m_last; ++i)
        if (ScenePass* const pass = m_shown[i])
            pass->draw();
}

void Scene::set_clear_color(uint32_t pass, float r, float g, float b) {
    if (pass >= m_passes.size())
        return;
    float (&color)[3] = m_passes[pass]->m_clear_color;
    color[0] = r, color[1] = g, color[2] = b;
}

bool Scene::size_of(uint32_t pass, int32_t& width, int32_t& height) const {
    if (pass >= m_passes.size()) return false;
    const PassView& view = m_passes.begin()[pass]->m_view;
    width = crt::to_s32(float(view.m_width));
    height = crt::to_s32(float(view.m_height));
    return true;
}

}  // namespace msr::game
