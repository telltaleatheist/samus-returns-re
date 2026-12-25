#include "game/graphics/item_drawer.h"

#include "crt/arm_float.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"

namespace msr::game {

namespace {

class QuietItemDrawer : public ItemDrawer {
    void draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) override {}
};

// Not cut to a byte: a color past 1 goes over into the one beside it, as in the original.
uint32_t byte_of(float x) { return crt::to_u32(x * 255.0f); }

}  // namespace

void FlatItemDrawer::draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) {
    if (g_draw_defaults.m_off || count <= 1)
        return;
    Drawer& drawer = *g_drawer;
    choose_screen(m_screen == 1 ? 2 : 0);
    drawer.m_camera = view;   // 0x0058A758, without the matrices, which neither pictures nor texts read
    drawer.m_clears_color = look.clears_color;
    drawer.m_clears_depth = look.clears_depth;
    drawer.m_clear_color = byte_of(look.clear_color[0]) << 24 | byte_of(look.clear_color[1]) << 16 | byte_of(look.clear_color[2]) << 8 | 0xFF;   // @ 0x00589AF4
    drawer.m_clear_depth = look.clear_depth;
    begin_view(drawer, *look.view);
    clear_screen(drawer);
    draw_items(drawer, items, count);
    if (m_screen == 1)
        draw_home_sign(drawer);
    end_view(drawer);
    if (m_resets_after)
        reset_drawing(drawer);
}

ItemDrawer* make_item_drawer(uint32_t screen, bool world, bool overlay) {
    if (world || overlay)
        return new QuietItemDrawer;
    return new FlatItemDrawer(screen);
}

}  // namespace msr::game
