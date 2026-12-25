#include "platform/gfx/settings_renderer.h"

#include "platform/gfx/texture_decoder.h"

namespace msr::gfx {

SettingsRenderer::~SettingsRenderer() {
    for (const auto& [key, texture] : textures_)
        card_->forget_texture(texture);
}

void SettingsRenderer::read_as_picture(const void* texels, GraphicsCard::Picture picture) {
    if (picture < 0)
        pictures_.erase(texels);
    else
        pictures_[texels] = picture;
}

void SettingsRenderer::texture_changed(const void* texels) {
    for (auto at = textures_.lower_bound(Key{texels, 0, 0, 0, 0}); at != textures_.end() && std::get<0>(at->first) == texels; at = textures_.erase(at))
        card_->forget_texture(at->second);
}

bool SettingsRenderer::find_source(const TextureUnit& unit, GraphicsCard::Source* out) {
    if (const auto picture = pictures_.find(unit.texels); picture != pictures_.end()) {
        out->picture = picture->second;
        return true;
    }
    const auto [at, fresh] = textures_.try_emplace(Key{unit.texels, unit.format, unit.width, unit.height, unit.last_size}, -1);
    if (fresh) {
        // The sizes lie one after the other, the largest first.
        std::vector<uint8_t> rgba;
        const uint8_t* from = static_cast<const uint8_t*>(unit.texels);
        for (int size = 0; size <= unit.last_size; ++size) {
            const uint32_t width = uint32_t(unit.width) >> size, height = uint32_t(unit.height) >> size;
            const auto one = decode_texture(unit.format, width, height, from);
            rgba.insert(rgba.end(), one.begin(), one.end());
            from += texture_bytes(unit.format, width, height);
        }
        at->second = card_->make_texture(unit.width, unit.height, rgba.data(), unit.last_size + 1);
    }
    out->texture = at->second;
    if (out->texture < 0)
        textures_.erase(at);
    return out->texture >= 0;
}

void SettingsRenderer::draw(const DrawSettings& settings, const Draw& draw) {
    if (settings.changed & kProgram)
        program_ = find_program(settings.program);
    if (program_ == Program::kNone)
        ++unknown_programs_[settings.program ? settings.program : ""];
    const uint32_t missing = find_missing(settings, draw, program_);
    for (size_t i = 0; i < left_out_.size(); ++i)
        left_out_[i] += missing >> i & 1;
    if (missing) {
        ++refused_;
        return;
    }
    GraphicsCard::Source sources[3];
    const uint32_t read = textures_read(settings);
    const GraphicsCard::Picture target = settings.touch_screen ? touch_ : top_;
    bool found = target >= 0;
    for (int i = 0; i < 3 && found; ++i)
        found = !(read >> i & 1) || find_source(settings.textures[i], &sources[i]);
    if (!found || !card_->draw(target, make_shader_draw(settings, draw, program_, uint32_t(card_->height(target))), sources))
        ++failed_, ++refused_;
    else
        ++drawn_;
}

void SettingsRenderer::clear(const ScreenClear& what) {
    const GraphicsCard::Picture target = what.touch_screen ? touch_ : top_;
    if (target < 0 || !card_->clear(target, {what.color, what.depth, {what.rgba[0], what.rgba[1], what.rgba[2], what.rgba[3]}, what.to_depth}))
        ++failed_;
}

}  // namespace msr::gfx
