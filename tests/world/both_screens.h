// Pictures of both screens of the 3DS, for a test in play that has no Samus to look at: with MSR_PICTURES, a folder, they are saved there, which asks the graphics card.
#pragma once
#include <utility>

#include "by_keys.h"

#include "game/menus/menu_manager.h"

namespace {

struct DrawnMenus : gfx::Renderer {
    struct Told {
        bool clears = false;
        gfx::ScreenClear clear;
        gfx::DrawSettings settings;
        gfx::Draw draw;
    };
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({false, {}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({true, what, {}, {}}); }
};

// The level with what lies over it, and the lower screen.
void save_both(const std::string& name) {
    if (!pictures) return;
    DrawnMenus drawn;
    gfx::Renderer* const before = std::exchange(g_renderer, &drawn);
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop, kPassTouch}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength), touch = card->make_picture(kAcross, gfx::SettingsRenderer::kBottomLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture, touch);
        for (const bool below : {false, true}) renderer.clear({below, true, true, {0, 0, 0, 1}, 1});
        for (DrawnMenus::Told& one : drawn.told) {
            one.settings.changed = ~0u;
            one.clears ? renderer.clear(one.clear) : renderer.draw(one.settings, one.draw);
        }
    }
    for (const auto& [from, which] : {std::pair{picture, ""}, std::pair{touch, "_touch"}}) {
        gfx::Image out;
        if (!card->read(from, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + which + ".png")) check(false, "a picture is saved");
    }
}

}  // namespace
