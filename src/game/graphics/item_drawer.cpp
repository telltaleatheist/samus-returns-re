#include "game/graphics/item_drawer.h"

#include "game/graphics/beside_view.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"

namespace msr::game {

void FlatItemDrawer::draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) {
    if (g_draw_defaults.m_off || count <= 1)
        return;
    Drawer& drawer = *g_drawer;
    choose_screen(m_screen == 1 ? 2 : 0);
    drawer.m_camera = view;   // 0x0058A758, without the matrices, which neither pictures nor texts read
    drawer.m_clears_color = look.clears_color;
    drawer.m_clears_depth = look.clears_depth;
    set_clear_color(drawer, look.clear_color);
    drawer.m_clear_depth = look.clear_depth;
    PassView view_now = *look.view;
    if (m_screen != 1) view_now.m_x += g_points_beside;   // in the middle of a wider picture
    begin_view(drawer, view_now);
    clear_screen(drawer);
    draw_items(drawer, items, count);
    if (m_screen == 1)
        draw_home_sign(drawer);
    end_view(drawer);
    if (m_resets_after)
        reset_drawing(drawer);
}

}  // namespace msr::game
