#include "game/graphics/model_cover.h"

#include <algorithm>

namespace msr::game {

namespace {

enum { kEqual = 2 };

void draw_where_covered(Material& material) {
    material.m_state.depth_write = 0;
    material.m_state.depth_compare = kEqual;
}

void draw_as_before(ModelObject& model) {
    for (Material& material : model.m_materials) {
        material.m_state.depth_write = material.m_from->state.depth_write;        // 0x0021C2AC
        material.m_state.depth_compare = material.m_from->state.depth_compare;    // 0x0021C2BC
    }
}

}  // namespace

void ModelCover::set_material(Material* material) {
    if (m_material) {
        m_material->m_mix[0] = m_material->m_from->colors.mix[0];
        m_material->take_mix_color(0);
    }
    m_material = material;
    if (!material || material->m_mix[0] != material->m_from->colors.mix[0]) return;
    std::copy_n(material->m_mix[0], 4, m_color);
    material->m_mix[0] = m_color;
    material->take_mix_color(0);
}

void ModelCover::lay_on(ModelObject& model, const StringId& part) {
    if (m_material->m_state.depth_write) {
        if (part.empty())
            for (Material& material : model.m_materials) draw_where_covered(material);
        else
            for (const ObjectNode& node : model.m_nodes)
                if (node.m_id && node.m_id->m_name == part && node.m_material) draw_where_covered(*node.m_material);   // FIX (A): the original reads through null
    }
    m_covered.push_back({&model, part});
}

void ModelCover::take_off(const ModelObject& model) {
    if (m_material && m_material->m_state.depth_write && ModelObject::is_there(&model))   // FIX (A): as for all
        draw_as_before(const_cast<ModelObject&>(model));
    std::erase_if(m_covered, [&](const CoveredModel& its) { return its.m_model == &model; });
}

void ModelCover::take_off_all() {
    if (m_material && m_material->m_state.depth_write)   // FIX (A): without one the original reads through null
        for (const CoveredModel& its : m_covered)
            if (ModelObject::is_there(its.m_model)) draw_as_before(*its.m_model);
    m_covered.clear();
}

ModelObject* ModelCover::begin(uint32_t index) {
    if (index >= m_covered.size()) return nullptr;
    const auto& [model, part] = m_covered[index];
    if (!ModelObject::is_there(model)) {
        m_covered.erase(m_covered.begin() + index);
        return nullptr;
    }
    if (!part.empty()) {
        for (ObjectMeshId& id : model->m_ids) id.m_shown_before = id.m_shown, id.m_shown = false;   // 0x00553FC0
        if (ObjectMeshId* const its = model->find_id(part.hash())) its->m_shown = true;             // 0x00553F20
    }
    return model;
}

void ModelCover::end(uint32_t index) {
    if (index >= m_covered.size()) return;
    const auto& [model, part] = m_covered[index];
    if (!ModelObject::is_there(model))
        m_covered.erase(m_covered.begin() + index);
    else if (!part.empty())
        for (ObjectMeshId& id : model->m_ids) id.m_shown = id.m_shown_before;
}

}  // namespace msr::game
