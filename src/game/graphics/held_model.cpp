#include "game/graphics/held_model.h"

#include <memory>

#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

HeldModel::~HeldModel() {
    m_object.stop();
    if (m_file) m_file->manager().give_back(m_file);
}

void HeldModel::show_part(const StringId& name, bool shown) {
    ModelObject* const model = m_object.m_item->model();
    if (ObjectMeshId* const part = model ? model->find_id(name.hash()) : nullptr) part->m_shown = shown;
}

HeldModel* make_held_model(const StringId& model, const StringId& folder) {
    resource::ResourceManager& resources = g_shader_list->resources();
    auto held = std::make_unique<HeldModel>();
    resources.push_folder(folder);
    held->m_file = resources.load(model, resource::Group::Graphics, uint8_t(held->m_marks >> 16));
    resources.pop_folder();
    if (!held->m_file) return nullptr;
    held->m_object.show_file(held->m_file);
    return held->m_object.m_item->model() ? held.release() : nullptr;
}

HeldModel* hold_model(resource::Resource* file) {
    auto* const held = new HeldModel;
    file->add_use();
    held->change_model(file);
    return held;
}

}  // namespace msr::game
