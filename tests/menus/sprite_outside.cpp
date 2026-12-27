// What a sprite reaches of the labels, for its tests: apart from their glue, because the harness lays out every class that the
// glue sees.
#include "game/math/unit.h"
#include "game/menus/button_sign.h"
#include "game/menus/label.h"

namespace msr::game {
text::StageScale scale_of(int32_t stage) { return {0, 0.25f * static_cast<float>(stage), 0, 0.5f * static_cast<float>(stage), {1, 1}}; }
Color on_screen(const Color& c, float shade) { return {unit(c.r * shade * 0.25f), unit(c.g * shade * 0.25f), unit(c.b * shade * 0.25f), unit(c.a * 0.25f)}; }
std::unique_ptr<ButtonSign> button_sign(const String&) { return nullptr; }   // the original's pictures
}  // namespace msr::game

namespace msr::text {
Vector2 StageScale::parts(const Vector2& pixels) const { return {m_across * pixels.x, m_down * pixels.y}; }
}  // namespace msr::text
