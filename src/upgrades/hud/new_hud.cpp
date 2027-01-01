#include "upgrades/hud/new_hud.h"

#include "upgrades/hud/values.h"

namespace msr::hud {

void NewHud::draw(gfx::Renderer& renderer, const View& view, int height, const std::function<const void*(const Letters& sheet)>& keep) {
    const HudValues values = read_hud();
    if (values.upper_seen <= 0 && values.lower_seen <= 0) return;
    canvas_.begin(height);
    draw_visor(canvas_, values, settings_, view);
    canvas_.draw(renderer, keep(letters_), view.x, view.y, view.width, view.height);
}

}  // namespace msr::hud
