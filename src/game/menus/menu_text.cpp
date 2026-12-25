#include "game/menus/menu_text.h"

#include "crt/arm_float.h"
#include "game/menus/label.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/reflection/declare.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

namespace msr::game {

using crt::canonical;

constinit CClass CText::s_class = a_class<CText, CDisplayObject>("CText");

void CText::declare(Declare<CText>&) {}
CText::~CText() = default;   // its item goes with take_apart()

void CText::start() {
    CDisplayObject::start();
    m_item = nullptr;
    m_text_size = {0, 0};
    m_shift = m_down = 0;
    m_font_name.set("digital_hefty");
    m_font = nullptr;
    m_align = 1;
    m_blending = 0;
    m_text.clear();
    m_given.clear();
    m_autosize = true;
    m_needs_item = true;
}

void CText::on_take_apart() {
    if (m_item) take_off(m_item, m_item_stage);
    m_item = nullptr;
}

void CText::redraw() {
    CDisplayObject::redraw();
    if (m_needs_item)
        if (const text::Font* const with = font()) make_item(*with);
    if (!m_needs_item || m_font) place_item();
    m_needs_item = false;
}

void CText::order_is_known() {
    CDisplayObject::order_is_known();
    if (m_item) items::set_order(*m_item, m_order == INT32_MAX ? m_order_in_tree : m_order);
}

void CText::stage_changed() {
    CDisplayObject::stage_changed();
    m_needs_item = true;
}

void CText::fit_size() { set_size(m_text_size); }

void CText::on_entered(const WidgetEvent& event) {
    CDisplayObject::on_entered(event);
    stage_changed();
}

void CText::on_left(const WidgetEvent& event) {
    stage_changed();
    CDisplayObject::on_left(event);
}

void CText::set_text(const String& text) { set_text(text::widen({text.c_str(), size_t(text.length())})); }

void CText::set_text(const std::u16string& text) {
    if (text == m_given || text == m_text) return;
    m_text = m_given = text;
    stage_changed();
}

void CText::set_font(const String& name) {
    if (m_font_name == name.c_str()) return;
    m_font_name = name;
    m_font = nullptr;
    stage_changed();
}

void CText::set_align(int32_t align) {
    m_align = align;
    needs_redraw();
}

const text::Font* CText::font() {
    if (!m_font) {
        const int32_t stage = on_stage().m_stage;
        if (stage != Placement::kParentsStage && m_font_name.length() && text::g_fonts) m_font = text::g_fonts->get(stage, m_font_name.c_str());
    }
    return m_font;
}

void CText::make_item(const text::Font& font) {
    on_take_apart();
    const int32_t stage = on_stage().m_stage;
    if (stage == Placement::kParentsStage) return;
    m_item = put_text_on(m_item_stage = stage, font);
    if (m_item) items::set_text(*m_item, m_text);
    m_text_size = scale_of(stage).parts({float(text::width_in(m_text, font)), float(uint32_t(font.line_height()))});
}

void CText::place_item() {
    const Placement& now = on_stage();
    if (now.m_stage != Placement::kParentsStage && now.m_enabled) {
        font();
        const bool shows = now.m_visible && now.m_color.a > 0.0f;
        // FIX (A): nothing without an item, where the original reads through null.
        if (m_item) items::set_shown(*m_item, shows);
        if (m_item && shows) {
            const float room = canonical(now.m_size.x * now.m_scale.x - m_text_size.x);
            m_shift = m_align == 1 ? room * 0.5f : m_align == 2 ? room : 0;
            items::set_glyphs_shown(*m_item, text::glyphs_in(m_text));
            items::set_blending(*m_item, m_blending);
            const Vector2 at = at_whole_pixels(now.m_stage, {canonical(now.m_position.x + m_shift), now.m_position.y + 0.0f});
            items::set_place(*m_item, in_camera(now.m_stage, {at.x + 0.0f, canonical(at.y + m_down)}), now.m_depth, g_menus->m_screen_scale);
            items::set_color(*m_item, on_screen(now.m_color));
        }
        order_is_known();
    }
    redrawn();
}

}  // namespace msr::game
