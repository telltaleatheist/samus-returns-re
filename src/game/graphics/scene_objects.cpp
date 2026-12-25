#include "game/graphics/scene_objects.h"

#include "game/graphics/flat_objects.h"

namespace msr::game {

void PassObject::enter(SceneLayer& layer) {
    m_layer = &layer;
    tell_layer();
}

void PassObject::set_on(bool on) {
    if (m_on == on) return;
    m_on = on;
    if (m_layer) tell_layer();
}

void PassObject::set_order(int32_t order) {
    if (m_order == order) return;
    if (m_layer) m_layer->m_objects->order_changed();
    m_order = order;
}

void PassObject::tell_layer() {
    PassObjects& objects = *m_layer->m_objects;
    if (m_on && m_shown)   // @ 0x001B7B3C
        objects.show(*this);
    else
        objects.hide(*this);
    if (m_on && m_steps)   // @ 0x001B7B1C
        objects.start_steps(*this);
    else
        objects.stop_steps(*this);
}

SceneLayer::SceneLayer(bool world) : m_objects(world ? static_cast<PassObjects*>(new WorldObjects(this)) : new FlatObjects(this)) {}

SceneLayer::~SceneLayer() {
    delete m_groups;
    delete m_objects;
}

bool SceneLayer::add(PassObject* object) {
    if (!object) return false;
    object->enter(*this);
    return m_objects->add(*object);
}

bool SceneLayer::remove(PassObject* object) { return object && m_objects->remove(*object); }

void SceneLayer::set_camera(SceneCamera* camera) {
    m_camera = camera;
    if (camera) camera->set_on(true);
}

}  // namespace msr::game
