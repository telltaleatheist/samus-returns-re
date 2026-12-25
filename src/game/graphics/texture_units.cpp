#include "game/graphics/texture_units.h"

namespace msr::game {

TextureStates g_textures = {.m_first = {.m_kind = 5}, .m_second = {}, .m_third = {}};
TextureRequest g_texture_requests[3] = {{.m_kind = 0}, {}, {}};
const Texture* g_current_textures[3];
TextureChanges g_texture_changes;

namespace {

TextureState& state_of(int unit) {
    return unit == 0 ? g_textures.m_first : unit == 1 ? g_textures.m_second : g_textures.m_third;
}

void changed(int unit) { g_texture_changes.m_unit[unit] = g_texture_changes.m_any = true; }

// A number the setters don't know leaves the chip with the low byte of the one before.
void set_wrap(int unit, int32_t& kept, uint8_t& chip, int wrap) {
    if (kept == wrap)
        return;
    chip = static_cast<uint8_t>(wrap >= 0 && wrap <= 3 ? wrap : kept);
    kept = wrap;
    changed(unit);
}

void tell(int unit, const TextureState& s, gfx::DrawSettings& told) {
    const bool sizes = s.m_minify != 0 && s.m_minify != 3;
    gfx::TextureUnit& t = told.textures[unit];
    t = {s.m_kind, s.m_texels, s.m_width, s.m_height, s.m_format, s.m_wrap_s, s.m_wrap_t, s.m_magnify != 0, s.m_minify,
         sizes ? s.m_size_bias : 0.0f, sizes ? s.m_first_size : uint8_t{0}, sizes ? s.m_last_size : uint8_t{0},
         {s.m_border[0], s.m_border[1], s.m_border[2], s.m_border[3]}};
    told.changed |= gfx::kTexture0 << unit;
}

void settle_kind(int unit) {
    constexpr uint8_t kOff[3] = {5, 0, 0};
    const TextureRequest& request = g_texture_requests[unit];
    state_of(unit).m_kind = request.m_on ? request.m_kind : kOff[unit];
}

void tell_request(int unit, gfx::DrawSettings& told) {
    settle_kind(unit);
    g_texture_requests[unit].m_restarted = false;
    g_texture_changes.m_unit[unit] = false;
    tell(unit, state_of(unit), told);
}

}  // namespace

uint8_t chip_texture_format(int format) {
    if (format == 0x10 || format == 0x20)
        return 0;
    return static_cast<uint8_t>(format >= 0 && format <= 13 ? format : 1);
}

void set_texture(int unit, const Texture* texture) {
    if (g_current_textures[unit] == texture)
        return;
    if (!texture) {
        TextureRequest& request = g_texture_requests[unit];
        if (request.m_on) {
            request.m_on = false;
            request.m_restarted = true;
            changed(unit);
        }
        return;
    }
    g_current_textures[unit] = texture;
    TextureState& state = state_of(unit);
    state.m_texels = texture->m_texels;
    state.m_format = chip_texture_format(texture->m_format);
    state.m_width = texture->m_width;
    state.m_height = texture->m_height;
    state.m_first_size = 0;
    state.m_last_size = static_cast<uint8_t>(texture->m_sizes ? texture->m_sizes - 1 : 0);
    state.m_size_bias = g_texture_changes.m_size_bias;
    changed(unit);
}

void forget_texels(const uint8_t* texels) {
    static constexpr Texture kGone{};   // not null: setting null still turns the unit off
    for (int unit = 0; unit < 3; ++unit) {
        if (state_of(unit).m_texels == texels) {
            state_of(unit).m_texels = nullptr;
            g_current_textures[unit] = &kGone;
        }
    }
}

void set_texture_on(int unit, bool on) {
    TextureRequest& request = g_texture_requests[unit];
    if (request.m_on == on)
        return;
    request.m_on = on;
    request.m_restarted = true;
    changed(unit);
}

void set_texture_wrap_t(int unit, int wrap) { set_wrap(unit, g_texture_requests[unit].m_wrap_t, state_of(unit).m_wrap_t, wrap); }
void set_texture_wrap_s(int unit, int wrap) { set_wrap(unit, g_texture_requests[unit].m_wrap_s, state_of(unit).m_wrap_s, wrap); }

void set_texture_magnify(int unit, int filter) {
    int32_t& kept = g_texture_requests[unit].m_magnify;
    if (kept == filter)
        return;
    state_of(unit).m_magnify = static_cast<uint8_t>(filter == 0 || filter == 1 ? 0 : filter == 2 || filter == 3 ? 1 : kept);
    kept = filter;
    changed(unit);
}

void set_texture_minify(int unit, int filter) {
    int32_t& kept = g_texture_requests[unit].m_minify;
    if (kept == filter)
        return;
    state_of(unit).m_minify = static_cast<uint8_t>(filter == 0 || filter == 1 ? 1 : filter == 2 ? 4 : kept);
    kept = filter;
    changed(unit);
}

void set_texture_border(int unit, int color) {
    int32_t& kept = g_texture_requests[unit].m_border;
    if (kept == color)
        return;
    kept = color;
    for (int i = 0; i < 4; ++i)
        state_of(unit).m_border[i] = static_cast<uint8_t>(static_cast<uint32_t>(color) >> 8 * i);
    changed(unit);
}

std::unique_ptr<TextureStates> keep_textures() {
    for (int unit = 0; unit < 3; ++unit) settle_kind(unit);
    return std::make_unique<TextureStates>(g_textures);
}

void use_kept_textures(const TextureStates& kept) { g_texture_changes.m_kept = &kept; }

void drop_kept_textures() { g_texture_changes.m_kept = nullptr; }

void restart_textures() {
    g_texture_changes.m_kept_told = nullptr;
    for (int unit = 0; unit < 3; ++unit) {
        g_current_textures[unit] = nullptr;
        g_texture_requests[unit].m_on = false;
        g_texture_requests[unit].m_kind = unit == 0 ? 0 : 1;
        g_texture_requests[unit].m_restarted = true;
        changed(unit);
    }
}

void tell_textures(gfx::DrawSettings& told) {
    TextureChanges& changes = g_texture_changes;
    if (changes.m_kept) {
        if (changes.m_kept_told == changes.m_kept)
            return;
        tell(0, changes.m_kept->m_first, told);
        tell(1, changes.m_kept->m_second, told);
        tell(2, changes.m_kept->m_third, told);
        changes.m_kept_told = changes.m_kept;
        return;
    }
    if (!changes.m_any)
        return;
    for (int unit = 0; unit < 3; ++unit)
        if (changes.m_unit[unit])
            tell_request(unit, told);
    changes.m_any = false;
}

void tell_first_texture(gfx::DrawSettings& told) {
    if (g_texture_changes.m_any && g_texture_changes.m_unit[0])
        tell_request(0, told);
}

}  // namespace msr::game
