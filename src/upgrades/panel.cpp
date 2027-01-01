#include "upgrades/panel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/graphics/texture_units.h"

namespace msr {

using namespace game;

void Panel::add(float x, float y, float width, float height, const SpriteFrame& part, const Color& color) {
    if (x >= float(at_.width) || y >= float(at_.height) || x + width <= 0 || y + height <= 0) return;
    if (cut_ > 0 && x + width + y + height > float(at_.width) + float(at_.height) - cut_) return add_cut(x, y, width, height, part, color);
    const auto first = static_cast<uint16_t>(corners_.size());
    for (const auto& [right, down] : {std::pair{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        corners_.push_back({{(x + float(right) * width) / float(at_.width) * 2 - 1, 1 - (y + float(down) * height) / float(at_.height) * 2},
                            {part.u + float(right) * part.width, part.v + float(down) * part.height}, {color.r, color.g, color.b, color.a}});
    for (const int each : {0, 1, 2, 2, 1, 3}) indices_.push_back(static_cast<uint16_t>(first + each));
}

// What of it is on the near side of the cut, as a fan of triangles.
void Panel::add_cut(float x, float y, float width, float height, const SpriteFrame& part, const Color& color) {
    struct Share { float right, down; };
    constexpr Share kAround[] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    const auto beyond = [&](const Share& at) { return x + at.right * width + y + at.down * height - (float(at_.width) + float(at_.height) - cut_); };
    std::vector<Share> left;
    for (size_t i = 0; i < std::size(kAround); ++i) {
        const Share a = kAround[i], b = kAround[(i + 1) % std::size(kAround)];
        const float from = beyond(a), to = beyond(b);
        if (from <= 0) left.push_back(a);
        if ((from <= 0) != (to <= 0)) left.push_back({std::lerp(a.right, b.right, from / (from - to)), std::lerp(a.down, b.down, from / (from - to))});
    }
    if (left.size() < 3) return;
    const size_t first = corners_.size();
    for (const Share& at : left)
        corners_.push_back({{(x + at.right * width) / float(at_.width) * 2 - 1, 1 - (y + at.down * height) / float(at_.height) * 2},
                            {part.u + at.right * part.width, part.v + at.down * part.height}, {color.r, color.g, color.b, color.a}});
    for (size_t i = 2; i < left.size(); ++i)
        for (const size_t each : {size_t(0), i - 1, i}) indices_.push_back(static_cast<uint16_t>(first + each));
}

void Panel::draw(gfx::Renderer& renderer, const Texture* texture, int height, bool only_its_alpha, bool is_light) {
    if (indices_.empty()) return;
    gfx::DrawSettings s = {};
    s.changed = ~0u;
    s.program = "shader_hud_ctr";
    s.viewport = {uint32_t(at_.x), uint32_t(height - at_.y - at_.height), uint32_t(at_.width), uint32_t(at_.height)};
    s.blend = {0, 0, 6, 1, uint8_t(is_light ? 1 : 7), 7, {}};    // by its alpha
    s.alpha_test.compare = 1;
    s.depth = {false, false, 1, 15};
    s.target_writes = {true, false, false};
    s.textures[0].kind = 5;
    if (texture) s.textures[0] = {0, texture->m_texels, texture->m_width, texture->m_height, chip_texture_format(texture->m_format), 0, 0, false, 0, 0, 0, 0, {}};
    for (gfx::Stage& stage : s.stages) stage.color_sources[0] = stage.alpha_sources[0] = 15;   // the stage before
    gfx::Stage& first = s.stages[0];
    first.color_sources[0] = first.alpha_sources[0] = 0;         // the corners' color
    if (texture) {
        first.combine[1] = 1;                                    // times
        first.alpha_sources[1] = 3;                              // the texture
        if (!only_its_alpha) first.combine[0] = 1, first.color_sources[1] = 3;
    }
    s.numbers.rows[25][1] = -1;                                  // as GameWindow puts the screens together
    s.numbers.rows[26][0] = 1;
    const auto bytes = static_cast<uint32_t>(corners_.size() * sizeof(Corner));
    s.inputs[0] = {2, 3, corners_[0].place, sizeof(Corner), bytes, {}};
    s.inputs[1] = {4, 3, corners_[0].color, sizeof(Corner), bytes - uint32_t(offsetof(Corner, color)), {}};
    s.inputs[2] = {2, 3, corners_[0].uv, sizeof(Corner), bytes - uint32_t(offsetof(Corner, uv)), {}};
    renderer.draw(s, {indices_.data(), static_cast<uint32_t>(indices_.size()), true});
}

void Panel::draw_text(gfx::Renderer& renderer, const text::Font& font, int height) {
    draw(renderer, font.texture(), height, true, false);
    std::swap(indices_, of_pictures_);
    draw(renderer, font.texture(), height, false, false);
    std::swap(indices_, of_pictures_);
}

float Panel::width_of(const text::Font& font, std::u16string_view text, float size) {
    float width = 0;
    for (const char16_t each : text)
        if (const auto* const its = font.glyph(font.glyph_of(each))) width += its->advance;
    return font.line_height() > 0 ? width * size / font.line_height() : 0;
}

void Panel::add_text(const text::Font& font, std::u16string_view text, float middle, float top, float size, const Color& color) {
    if (!font.texture() || !(font.line_height() > 0)) return;
    const float scale = size / font.line_height();
    float pen = middle - width_of(font, text, size) / 2;
    for (const char16_t each : text) {
        const auto* const its = font.glyph(font.glyph_of(each));
        if (!its) continue;
        const SpriteFrame part{its->u, its->v, its->width / float(font.texture_width()), its->height / float(font.texture_height())};
        const bool is_picture = (each >= 0x2600 && each < 0x2700) || (each >= text::kShapes && each < text::kShapes + text::kShapeCount);
        if (is_picture) std::swap(indices_, of_pictures_);
        add(pen + its->x * scale, top + (font.base() - its->y) * scale, its->width * scale, its->height * scale, part, color);
        if (is_picture) std::swap(indices_, of_pictures_);
        pen += its->advance * scale;
    }
}

float Words::width_of(std::u16string_view text, float size) const { return is_other(text) ? others_->width_of(text, size, height_) : Panel::width_of(font_, text, size); }

void Words::add(std::u16string_view text, float left, float top, float size, const Color& color) {
    if (is_other(text)) in_others_.push_back({std::u16string(text), left, top, size, color});
    else in_games_.add_text(font_, text, left + Panel::width_of(font_, text, size) / 2, top, size, color);
}

void Words::draw(gfx::Renderer& renderer) {
    in_games_.draw_text(renderer, font_, height_);
    if (!in_others_.empty()) others_->draw(renderer, at_, height_, in_others_);
}

void draw_ground(gfx::Renderer& renderer, const ViewRect& at, float hides, int height, const Color& color, float cut) {
    Panel ground(at, cut);
    ground.add(0, 0, float(at.width), float(at.height), {}, {color.r, color.g, color.b, hides});
    ground.draw(renderer, nullptr, height);
}

void draw_edge(gfx::Renderer& renderer, const ViewRect& at, int view_height, int height, float stays) {
    const Color color{0.35f, 0.62f, 0.78f, 0.8f * stays};
    const auto wide = float(at.width), high = float(at.height), line = std::max(1.0f, std::round(float(view_height) / 480));   // half a point of the console's
    Panel edge(at);
    edge.add(0, 0, wide, line, {}, color), edge.add(0, high - line, wide, line, {}, color);
    edge.add(0, line, line, high - 2 * line, {}, color), edge.add(wide - line, line, line, high - 2 * line, {}, color);
    edge.draw(renderer, nullptr, height);
}

}  // namespace msr
