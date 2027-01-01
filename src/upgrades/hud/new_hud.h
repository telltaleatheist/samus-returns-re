// Ours: what Samus has, in two corners of the view, drawn by us in place of the 3DS's parts ([view] new_hud). It only reads the game. docs/new-hud.md.
#pragma once
#include <functional>
#include <utility>

#include "platform/settings/settings.h"
#include "upgrades/hud/canvas.h"
#include "upgrades/hud/visor.h"

namespace msr::hud {

class NewHud {
public:
    NewHud(FontFiles fonts, const NewHudSettings& settings) : settings_(settings), letters_(std::move(fonts)), canvas_(letters_) {}
    bool is_ready() const { return letters_.is_ready(); }    // false: without letters it can't be used
    // `keep` makes the letters' sheet a texture, as GameWindow::keep_texture does. `height`: the whole picture's.
    void draw(gfx::Renderer& renderer, const View& view, int height, const std::function<const void*(const Letters& sheet)>& keep);

private:
    NewHudSettings settings_;
    Letters letters_;
    Canvas canvas_;
};

}  // namespace msr::hud
