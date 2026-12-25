#include "game/menus/stage.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/graphics/scene_layers.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"

namespace msr::game {

using crt::canonical;

namespace {

const MenuStage& stage_of(int32_t number) {
    if (const MenuStage* const stage = g_menus->stage(number)) return *stage;
    static const MenuStage& none = *new MenuStage;   // never deleted: that would reach into the scene
    return none;
}

float whole(float x) { return canonical(std::floor(0.5f + x)); }

}  // namespace

MenuStage::~MenuStage() {
    if (m_camera && m_owns_camera) {
        if (sees_through(m_camera, m_number)) show_through(nullptr, m_number);
        delete_object(m_camera, m_number);
    }
    m_camera = nullptr;
    empty_pass(m_number);
}

void MenuStage::set_up(const StringId& name, int32_t number) {
    m_name = name;
    m_number = number;
    empty_pass(number);
    fill_pass(number);
    int32_t width = 0, height = 0;
    pass_size(number, width, height);
    m_width = float(width);
    m_height = float(height);
    m_pixel_width = canonical(1.0f / m_width);
    m_pixel_height = canonical(1.0f / m_height);
    m_width_by_height = canonical(m_width / m_height);
    m_height_by_width = canonical(1.0f / m_width_by_height);
    m_twice_height_by_width = canonical(m_height_by_width * 2.0f);
    m_rest_of_height = canonical((2.0f - m_twice_height_by_width) * 0.5f);
    make_camera(*this);
    show();
}

void MenuStage::set_on(bool on) {
    if (m_on == on) return;
    m_on = on;
    if (on) show();
}

void MenuStage::show() {
    if (m_camera) show_through(m_camera, m_number);
}

Vector2 in_pixels(int32_t stage, const Vector2& parts) {
    const MenuStage& s = stage_of(stage);
    return {whole(parts.x * s.m_width), whole(parts.y * s.m_height)};
}

Vector2 from_pixels(int32_t stage, const Vector2& pixels) {
    const MenuStage& s = stage_of(stage);
    return {canonical(s.m_pixel_width * pixels.x), canonical(s.m_pixel_height * pixels.y)};
}

Vector2 at_whole_pixels(int32_t stage, const Vector2& parts) {
    const MenuStage& s = stage_of(stage);
    return {canonical(whole(parts.x * s.m_width) * s.m_pixel_width), canonical(whole(parts.y * s.m_height) * s.m_pixel_height)};
}

Vector2 at_half_pixels(int32_t stage, const Vector2& parts) {
    const MenuStage& s = stage_of(stage);
    return {canonical(whole(parts.x * (s.m_width * 2.0f)) * s.m_pixel_width * 0.5f),
            canonical(whole(parts.y * (s.m_height * 2.0f)) * s.m_pixel_height * 0.5f)};
}

Vector2 down_in_widths(int32_t stage, const Vector2& parts) {
    return {parts.x, canonical(stage_of(stage).m_height_by_width * parts.y)};
}

Vector2 down_in_heights(int32_t stage, const Vector2& widths) {
    return {widths.x, canonical(stage_of(stage).m_width_by_height * widths.y)};
}

Vector2 in_camera(int32_t stage, const Vector2& parts) {
    const MenuStage& s = stage_of(stage);
    return {canonical(-1.0f + parts.x * 2.0f), canonical(s.m_rest_of_height + -1.0f + parts.y * s.m_twice_height_by_width)};
}

}  // namespace msr::game
