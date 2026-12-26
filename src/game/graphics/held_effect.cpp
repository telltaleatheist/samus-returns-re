#include "game/graphics/held_effect.h"

#include <memory>

#include "game/graphics/cover_in_pass.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

HeldEffect::~HeldEffect() {
    if ((m_marks & kNoPass) != kNoPass) take_from_pass(m_marks, m_object);
    if (m_file) m_file->manager().give_back(m_file);
}

namespace {
std::unique_ptr<HeldEffect> made(EffectKind kind) {
    switch (kind) {
        case EffectKind::kModel: return std::make_unique<HeldEffect>(std::make_unique<ModelEffectInPass>(), HeldEffect::kModel);
        case EffectKind::kCover: return std::make_unique<HeldEffect>(std::make_unique<CoverInPass>(), HeldEffect::kCover);
        default: return std::make_unique<HeldEffect>();
    }
}
}  // namespace

HeldEffect* hold_effect(const StringId& name, int32_t pass, EffectKind kind) {
    auto held = made(kind);
    if (!name.empty()) {
        held->m_file = g_shader_list->resources().load(name, resource::Group::Graphics, uint8_t(held->m_marks >> 16));
        if (!held->m_file) return nullptr;
        held->m_object.show_file(held->m_file);
    }
    put_in_pass(held->m_marks, held->m_object, pass);
    return held.release();
}

}  // namespace msr::game
