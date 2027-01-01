// Ours: what is drawn over the game's view into one rectangle, and cut off at its edges. docs/map-view.md.
#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

#include "game/graphics/texture_pool.h"
#include "game/menus/placement.h"
#include "game/menus/sprite_sheet.h"
#include "game/text/font.h"
#include "platform/gfx/draw_settings.h"

namespace msr {

struct ViewRect {
    int x, y, width, height;   // in pixels, from the upper left corner
};

class Panel {
public:
    // `cut`: so many pixels are missing at its lower right corner, along both edges.
    explicit Panel(const ViewRect& at, float cut = 0) : at_(at), cut_(cut) {}
    // In pixels from the rectangle's upper left corner.
    void add(float x, float y, float width, float height, const game::SpriteFrame& part, const game::Color& color);
    // `texture` null: the colors alone. `is_light`: added to what is there. `height`: the whole picture's.
    void draw(gfx::Renderer& renderer, const game::Texture* texture, int height, bool is_light = false) { draw(renderer, texture, height, false, is_light); }
    // One line of text in that color, its middle there and `size` pixels high. Its letters come out as draw_text draws them, with that font's texture.
    void add_text(const text::Font& font, std::u16string_view text, float middle, float top, float size, const game::Color& color);
    void draw_text(gfx::Renderer& renderer, const text::Font& font, int height);
    static float width_of(const text::Font& font, std::u16string_view text, float size);   // of such a line

private:
    void draw(gfx::Renderer& renderer, const game::Texture* texture, int height, bool only_its_alpha, bool is_light);

    struct Corner {
        float place[2], uv[2], color[4];
    };
    void add_cut(float x, float y, float width, float height, const game::SpriteFrame& part, const game::Color& color);

    ViewRect at_;
    float cut_;
    std::vector<Corner> corners_;
    std::vector<uint16_t> indices_, of_pictures_;    // the second: the font's pictures of buttons, which have colors of their own
};

// The dark ground of a map, and the line around it. `view_height` says how wide the line is, `stays` how much of its color there is.
inline constexpr game::Color kDarkGround{0.01f, 0.03f, 0.06f, 1};
void draw_ground(gfx::Renderer& renderer, const ViewRect& at, float hides, int height, const game::Color& color = kDarkGround, float cut = 0);
void draw_edge(gfx::Renderer& renderer, const ViewRect& at, int view_height, int height, float stays = 1);

}  // namespace msr
