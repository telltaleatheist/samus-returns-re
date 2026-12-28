#include "game/graphics/model_effect_in_pass.h"

#include "game/graphics/model_object.h"
#include "game/math/unit.h"

namespace msr::game {

// The place is told again in every step: m_moved stays.
void ModelEffectInPass::step(float seconds) {
    if (!m_on) return;
    if (m_moved) {
        m_item->move(m_place);
        m_bounds.set_center(m_place.place());
    }
    seconds = own_time(seconds);
    if (fade(seconds) && m_item->model()) {            // FIX (A): without a model the original reads through null
        const auto& materials = m_item->model()->m_materials;
        for (uint32_t i = 0; i < materials.size(); ++i) {
            const float* const now = materials[i].m_mix[0];
            m_item->set_mix_color(i, 0, {now[0], now[1], now[2], m_alpha});
        }
    }
    turn_later(seconds);
    m_item->step_at_once(seconds, false);
}

void ModelEffectInPass::set_angles(const Vector3& angles) {
    if (m_place.turn_to(angles)) m_moved = true;
}

void ModelEffectInPass::set_scale(const Vector3& scale) {
    if (m_place.scale_to(scale)) m_moved = true;
}

void ModelEffectInPass::set_on(bool on) {
    if (m_on == on) return;
    PassObject::set_on(on);
    m_until_turned = 0.0f;
}

void ModelEffectInPass::set_mix_color(uint32_t which, const float (&color)[4]) {
    for (uint32_t i = 0; m_item->model() && i < m_item->model()->m_materials.size(); ++i) m_item->set_mix_color(i, which, color);   // FIX (A): as in step()
}

void ModelEffectInPass::set_alpha(float alpha) {
    m_alpha = alpha;
    for (uint32_t i = 0; m_item->model() && i < m_item->model()->m_materials.size(); ++i) {   // FIX (A): as in step()
        const float* const now = m_item->model()->m_materials[i].m_mix[0];
        m_item->set_mix_color(i, 0, {now[0], now[1], now[2], unit(alpha)});
    }
}

// The original then takes the radius that the file names BSphereRadius; none of the game's names one.
void ModelEffectInPass::show_file(resource::Resource* file) {
    m_item->show(file);
    stand_as_item();
}

void ModelEffectInPass::stand_as_item() {
    m_bounds = m_item->m_bounds;
    const Vector3 middle = m_bounds.m_center;
    set_place(middle);
    if (const ModelObject* const model = m_item->model(); model && !model->m_materials.empty()) m_alpha = unit(model->m_materials[0].m_mix[0][3]);   // FIX (A): as in step()
}

}  // namespace msr::game
