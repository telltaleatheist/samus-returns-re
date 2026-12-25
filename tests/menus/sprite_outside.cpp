// What a sprite reaches of the labels, for its tests: apart from their glue, because the harness lays out every class that the
// glue sees.
#include "game/menus/label.h"

namespace msr::game {
text::StageScale scale_of(int32_t stage) { return {0, 0.25f * static_cast<float>(stage), 0, 0.5f * static_cast<float>(stage), {1, 1}}; }
}  // namespace msr::game

namespace msr::text {
Vector2 StageScale::parts(const Vector2& pixels) const { return {m_across * pixels.x, m_down * pixels.y}; }
}  // namespace msr::text
