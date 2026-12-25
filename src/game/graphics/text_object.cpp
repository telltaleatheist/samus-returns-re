#include "game/graphics/text_object.h"

#include "game/graphics/scene.h"

namespace msr::game {

void TextInPass::stop() { m_text.m_item.m_drawn = nullptr; }   // ours goes with m_text

void TextInPass::step(float) {
    if (m_on) m_text.fill();
}

void TextInPass::enter(SceneLayer& layer) {
    PassObject::enter(layer);
    m_text.set_width_of_screen(layer.m_pass->m_view.m_width);
}

}  // namespace msr::game
