#include "game/graphics/cover_in_pass.h"

#include <algorithm>

#include "game/resource/resource_manager.h"

namespace msr::game {

void CoverItem::show(resource::Resource* file) {
    if (!file) return;
    file->add_use();
    auto made = std::make_unique<ModelObject>();
    made->set_resource(file);
    if (made->m_materials.empty()) {   // it isn't a model's file. FIX (A): the original goes on with null
        file->manager().give_back(file);
        return;
    }
    m_model = std::move(made);
    m_cover.set_material(&m_model->m_materials[0]);
}

void CoverItem::stop() {
    m_parts.clear();
    m_cover.set_material(nullptr);
    if (!m_model) return;
    resource::Resource* const from = m_model->m_resource;
    m_model.reset();
    if (from) from->manager().give_back(from);
}

void CoverItem::restart() {
    if (!m_model) return;   // FIX (A): the original reads through null
    for (const auto& animation : m_model->m_material_animations)
        if (animation) animation->m_time = 0.0f;
}

void CoverItem::add_part(const StringId& name) {
    if (std::find(m_parts.begin(), m_parts.end(), name) == m_parts.end()) m_parts.push_back(name);
}

void CoverItem::lay_on(ModelObject& model, bool by_parts) {
    if (!m_cover.m_material) return;   // FIX (A): the original reads through null
    if (!by_parts || m_parts.empty()) return m_cover.lay_on(model, StringId());
    for (const StringId& part : m_parts)
        if (model.find_id(part.hash())) m_cover.lay_on(model, part);
}

void CoverInPass::step(float seconds) {
    if (!m_on) return;
    seconds = own_time(seconds);
    if (fade(seconds)) m_item.m_cover.m_color[3] = m_alpha;
    turn_later(seconds);
    m_item.step(seconds);
}

void CoverInPass::set_on(bool on) {
    if (m_on == on) return;
    PassObject::set_on(on);
    m_until_turned = 0.0f;
    if (!on) m_item.m_cover.take_off_all();
}

void CoverInPass::show_file(resource::Resource* file) {
    m_item.show(file);
    m_bounds.set_radius(0.0f);
    m_alpha = m_item.m_cover.m_color[3];
}

}  // namespace msr::game
