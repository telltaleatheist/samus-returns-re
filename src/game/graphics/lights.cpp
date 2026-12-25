#include "game/graphics/lights.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/color_mixing.h"
#include "game/graphics/drawer.h"
#include "game/math/matrix.h"

namespace msr::game {

using crt::canonical;

Lights g_lights;
MaterialLight g_material_light;
gfx::LightStep g_light_steps[kLightTableCount][256];
float g_falloff_values[2][256];

namespace {

constexpr float kPi = 0x1.921fb6p+1f;

// A number as the 3DS's chip keeps it: fewer bits of exponent and fraction, the rest cut off. One too small becomes 0; one too large loses the
// top bits of its exponent, and the lowest of those lands on the sign.
template <int kExponentBits, int kFractionBits>
float as_chip_keeps(float x) {
    constexpr int kLess = 128 - (1 << (kExponentBits - 1));
    constexpr uint32_t kSign = 1u << (kExponentBits + kFractionBits);
    const uint32_t bits = std::bit_cast<uint32_t>(x), magnitude = bits & 0x7FFFFFFF;
    uint32_t kept = 0;
    if (const int exponent = int(magnitude >> 23) - kLess; magnitude != 0 && exponent >= 0)
        kept = (magnitude & 0x7FFFFF) >> (23 - kFractionBits) | uint32_t(exponent) << kFractionBits;
    kept |= bits >> 31 ? kSign : 0;
    const uint32_t sign = kept & kSign ? 0x80000000 : 0;
    kept &= kSign - 1;
    return std::bit_cast<float>(kept == 0 ? sign : sign | (kept << (23 - kFractionBits)) + (uint32_t(kLess) << 23));
}

// The same for a direction's part: whole 2048ths, from -2 to 2.
float in_2048ths(float x) {
    if (x == 0.0f || !std::isfinite(x))
        return 0.0f;
    const float moved = std::clamp((x + 2.0f) * 2048.0f, 0.0f, 8191.0f);
    const uint32_t bits = crt::to_u32(moved < 4096.0f ? moved + 4096.0f : moved - 4096.0f) & 0x1FFF;
    return float(bits < 0x1000 ? int(bits) : int(bits) - 0x2000) / 2048.0f;
}

Vector3 negative(const Vector3& v) { return {-v.x, -v.y, -v.z}; }

Matrix view_of(const Drawer& drawer) {
    Matrix view;
    std::copy(&drawer.m_view[0][0], &drawer.m_view[0][0] + 16, &view.rows[0][0]);
    return view;
}

uint32_t told_count() { return std::max(g_kept_mixing.m_light_count, 1u); }

void copy_steps(LightTableName from, gfx::LightStep (&to)[256]) { std::copy(std::begin(g_light_steps[from]), std::end(g_light_steps[from]), to); }

// Whether the chip has a table at hand in this setup (libctru's list of its GPU_LIGHTLUT layers).
bool at_hand(LightTableName table, uint8_t setup) {
    constexpr uint8_t kLeftOut[] = {0b0000'0010, 0b0010'0011, 0b0001'0101};   // a bit for each setup: the first highlight's, the second's, Fresnel's
    return (kLeftOut[table] >> (setup & 7) & 1) == 0;
}

uint8_t mixed(uint8_t light, uint8_t material) { return uint8_t(crt::to_u32(float(light) * float(material) * 0x1.010102p-8f)); }

void mix(const uint8_t* light, MaterialLightColor color, uint8_t (&to)[3]) {
    for (int i = 0; i < 3; ++i)
        to[i] = mixed(light[i], g_material_light.m_colors[color][i]);
}

void drop_colors(ToldLight& light) {
    for (uint8_t (*color)[3] : {&light.m_diffuse, &light.m_ambient, &light.m_highlights[0], &light.m_highlights[1]})
        std::fill_n(*color, 3, uint8_t(0));
}

// @ 0x0054BC34, 0x0054C2C4, 0x0054C298
void settle_light(int i, gfx::DrawSettings& told) {
    const GivenLight& given = g_lights.m_given[i];
    g_lights.m_counts[i] = i == 0 || given.m_on;
    g_lights.m_is_spot[i] = given.m_kind == kSpotLight;
    g_lights.m_told[i].m_number = uint8_t(i);
    const float scale = canonical(1.0f / canonical(given.m_farthest - given.m_nearest));
    gfx::Light& light = told.lighting.lights[i];
    light.falloff_scale = as_chip_keeps<7, 12>(scale);
    light.falloff_offset = as_chip_keeps<7, 12>(-canonical(given.m_nearest * scale));
    g_kept_mixing.m_light_count = uint32_t(i) + 1;
}

// @ 0x0054BEE8, 0x0054BDAC, 0x0054BDF0
void drop_light(int i) {
    GivenLight& given = g_lights.m_given[i];
    if (given.m_on)
        given.m_on = given.m_changed = false;
    if (given.m_kind != kNoLight) {
        given.m_kind = kNoLight;
        given.m_changed = true;
    }
    g_lights.m_counts[i] = i == 0;
    g_lights.m_told[i].m_number = uint8_t(i);
    drop_colors(g_lights.m_told[i]);
}

}  // namespace

void start_lights() {
    for (int i = 0; i < 256; ++i)
        g_falloff_values[0][i] = g_falloff_values[1][i] = 1.0f - float(i) * 0.00390625f;
    make_light_table(-0.00390625f, g_falloff_values[0], g_light_steps[kFalloff]);
    make_light_table(-0.00390625f, g_falloff_values[1], g_light_steps[kSpot]);
    g_lights.m_falloff_changed = g_lights.m_spot_changed = true;
    g_kept_mixing.m_spot[0] = g_kept_mixing.m_spot[1] = -1.0f;
    g_lights.m_uses[2] = {4, 1, 0};
    for (int i = 3; i < 7; ++i)
        g_lights.m_uses[i] = {0, 1, 0};
    g_lights.m_fresnel_alphas = 0;
}

void restart_lights() {
    g_lights.m_falloff_changed = g_lights.m_spot_changed = true;
    for (GivenLight& light : g_lights.m_given) {
        light.m_on = false;
        light.m_changed = true;
    }
    g_lights.m_fresnel_for_first = g_lights.m_fresnel_for_second = 0;
    for (MaterialTable& table : g_material_light.m_tables)
        table.m_changed = true;
    g_material_light.m_colors_changed = true;
    g_kept_mixing.m_light_count = 0;
}

void make_light_table(float last_step, const float (&values)[256], gfx::LightStep (&steps)[256]) {
    for (int i = 0; i < 256; ++i) {
        const float value = values[i], step = i < 255 ? values[i + 1] - value : last_step;
        uint32_t whole = 0;
        int32_t way = 0;
        if (value > 0.0f && std::isfinite(value))
            whole = value * 4096.0f < 4096.0f ? crt::to_u32(value * 4096.0f) : 4095;
        if (std::isfinite(step)) {
            way = int32_t(crt::to_u32(std::min(std::fabs(step * 2048.0f), 2047.0f)));
            if (step < 0.0f)
                way = -way;
        }
        steps[i] = {uint16_t(whole), int16_t(way)};
    }
}

void set_light_setup(uint8_t setup) { g_lights.m_setup = setup; }

void set_light_table_on(LightTableName table, uint8_t on) {
    MaterialTable& kept = g_material_light.m_tables[table];
    if (kept.m_on != on) {
        kept.m_on = on;
        kept.m_changed = true;
    }
    if (table == kFirstHighlight)
        g_lights.m_first_on = on;
    else if (table == kSecondHighlight)
        g_lights.m_second_on = on;
}

void set_light_table_use(LightTableName table, const LightTableUse& use) { g_lights.m_uses[table == kFresnel ? 3 : int(table)] = use; }

void set_light_table(LightTableName table, const float (&values)[256]) {
    make_light_table(0.0f, values, g_light_steps[table]);
    g_material_light.m_tables[table].m_changed = true;
}

void set_weakened_highlight(int highlight, int light, uint8_t on) { g_lights.m_told[light].m_weakens[highlight] = on; }

void set_fresnel_for_first(uint8_t on) {
    if (g_lights.m_fresnel_for_first == on)
        return;
    g_lights.m_fresnel_for_first = on;
    g_lights.m_fresnel_alphas = uint8_t((on ? 1 : 0) | (g_lights.m_fresnel_for_second ? 2 : 0));
}

void set_fresnel_for_second(uint8_t on) {
    if (g_lights.m_fresnel_for_second == on)
        return;
    g_lights.m_fresnel_for_second = on;
    g_lights.m_fresnel_alphas = uint8_t((g_lights.m_fresnel_for_first ? 1 : 0) | (on ? 2 : 0));
}

void set_material_light(MaterialLightColor which, const uint8_t (&color)[3]) {
    uint8_t (&kept)[4] = g_material_light.m_colors[which];
    if (std::equal(color, color + 3, kept))
        return;
    std::copy(color, color + 3, kept);
    g_material_light.m_colors_changed = true;
}

void set_spot(float from, float to, int i) {
    if (g_lights.m_given[i].m_kind != kSpotLight)
        return;
    float (&kept)[2] = g_kept_mixing.m_spot;
    const auto close = [](float was, float now) { return std::bit_cast<int32_t>(std::fabs(canonical(was - now))) <= std::bit_cast<int32_t>(0.001f); };
    if (close(kept[0], from) && close(kept[1], to))
        return;
    kept[0] = from, kept[1] = to;
    const float last = canonical(kPi - from * 0.25f), first = canonical(kPi - to * 0.5f), between = canonical(last - first);
    for (int step = 0; step < 256; ++step) {
        const float x = float(step) * 0.00390625f * kPi;
        float share = 1.0f;
        if (x < first)
            share = 0.0f;
        else if (x >= first && x <= last) {
            share = canonical((x - first) / between);
            share = crt::gt_or_nan(share, 0.0f) ? (share >= 1.0f ? 1.0f : share) : 0.0f;
        }
        g_falloff_values[1][step] = share;
    }
    make_light_table(-0.00390625f, g_falloff_values[1], g_light_steps[kSpot]);
    g_lights.m_spot_changed = true;
}

void set_light(const Drawer& drawer, int i, const SceneLight& light, gfx::DrawSettings& told) {
    GivenLight& given = g_lights.m_given[i];
    given.m_on = light.m_kind != kNoLight;
    g_lights.m_falls_off[i] = light.m_kind == kSpotLight || light.m_kind == kPointLight;
    if (light.m_kind == kDirectionLight || light.m_kind == kSpotLight || light.m_kind == kPointLight)
        given.m_kind = light.m_kind;
    if (light.m_kind == kSpotLight || light.m_kind == kPointLight) {
        const bool in_order = light.m_nearest < light.m_farthest;
        given.m_nearest = in_order ? light.m_nearest : light.m_farthest;
        given.m_farthest = in_order ? light.m_farthest : light.m_nearest;
        given.m_place = {canonical(light.m_place.x + drawer.m_shift.x), canonical(light.m_place.y + drawer.m_shift.y), canonical(light.m_place.z + drawer.m_shift.z)};
    }
    if (light.m_kind == kSpotLight) {
        const bool in_order = light.m_angles[0] < light.m_angles[1];
        const auto cosine = [](float degrees) { return crt::f32_cos(degrees * 0.5f * 0x1.1df46ap-6f); };
        set_spot(cosine(light.m_angles[in_order ? 0 : 1]), cosine(light.m_angles[in_order ? 1 : 0]), i);
    }
    if (light.m_kind == kDirectionLight || light.m_kind == kSpotLight)
        given.m_direction = light.m_direction;
    std::copy_n(light.m_diffuse, 3, given.m_diffuse);
    for (int highlight = 0; highlight < 2; ++highlight)
        std::copy_n(light.m_highlights[highlight], 3, given.m_highlights[highlight]);
    std::fill_n(given.m_ambient, 3, uint8_t(0));
    given.m_changed = true;
    settle_light(i, told);
}

void choose_lights(Drawer& drawer, DrawnItem* const* items, uint32_t count, gfx::DrawSettings& told) {
    drawer.m_pixel_lights = drawer.m_corner_lights = drawer.m_found_pixel_lights = drawer.m_found_corner_lights = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (items[i]->m_kind != kLightItem)
            continue;
        const auto* const light = static_cast<const SceneLight*>(items[i]->m_holder->m_drawn);
        const float strength = canonical(light->m_strength * light->m_strength_too);
        if (light->m_kind == kLightOnEverything || !(strength > 0.0f))
            continue;
        if (light->m_at_corners == 0) {
            if (drawer.m_found_pixel_lights < std::size(drawer.m_for_pixels))
                drawer.m_for_pixels[drawer.m_found_pixel_lights++] = {light, strength};
        } else if (drawer.m_found_corner_lights < std::size(drawer.m_for_corners)) {
            drawer.m_for_corners[drawer.m_found_corner_lights++] = {light, strength};
        }
    }
    while (drawer.m_pixel_lights < drawer.m_found_pixel_lights && drawer.m_pixel_lights < drawer.m_most_pixel_lights) {
        const uint32_t i = drawer.m_pixel_lights++;
        set_light(drawer, int(i), *drawer.m_for_pixels[i].m_light, told);
    }
    tell_light_places(drawer, told);
    tell_falloff(told);
    for (uint32_t i = drawer.m_found_pixel_lights; i < drawer.m_most_pixel_lights; ++i)
        drop_light(int(i));
}

void tell_light_places(const Drawer& drawer, gfx::DrawSettings& told) {
    if (g_kept_mixing.m_light_count == 0)
        return;
    const Matrix view = view_of(drawer);
    const auto put = [](const Vector3& from, float (&to)[3], float (*as)(float)) { to[0] = as(from.x), to[1] = as(from.y), to[2] = as(from.z); };
    for (uint32_t i = 0; i < g_kept_mixing.m_light_count; ++i) {
        const GivenLight& given = g_lights.m_given[i];
        gfx::Light& light = told.lighting.lights[i];
        light.is_point = given.m_kind != kDirectionLight;
        put(light.is_point ? placed(view, given.m_place) : negative(turned(view, given.m_direction)), light.place, as_chip_keeps<5, 10>);
        if (given.m_kind == kSpotLight)
            put(negative(turned(view, given.m_direction)), light.spot_direction, in_2048ths);
        for (int highlight = 0; highlight < 2; ++highlight)
            light.weakens_highlights[highlight] = g_lights.m_told[i].m_weakens[highlight] != 0;
    }
    told.changed |= gfx::kLights;
}

void tell_falloff(gfx::DrawSettings& told) {
    for (uint32_t i = 0; i < told_count(); ++i) {
        const int32_t kind = g_lights.m_given[i].m_kind;
        if ((kind == kSpotLight || kind == kPointLight) && g_lights.m_falloff_changed)
            copy_steps(kFalloff, told.lighting.falloff);
        if (kind == kSpotLight && g_lights.m_spot_changed)
            copy_steps(kSpot, told.lighting.spot);
    }
    told.changed |= gfx::kLights;
}

void tell_light_uses(gfx::DrawSettings& told) {
    gfx::Lighting& lighting = told.lighting;
    lighting.count = 0;
    for (int i = 0; i < kLightCount; ++i) {
        const bool counts = g_lights.m_counts[i] != 0;
        lighting.lights[i].is_spot = counts && g_lights.m_is_spot[i];
        lighting.lights[i].falls_off = counts && g_lights.m_falls_off[i];
        if (counts)
            lighting.order[lighting.count++] = uint8_t(i);
    }
    std::copy_n(g_lights.m_told_overall, 3, lighting.overall);
    lighting.highlights[0].on = g_lights.m_first_on != 0 && at_hand(kFirstHighlight, g_lights.m_setup);
    lighting.highlights[1].on = g_lights.m_second_on != 0 && at_hand(kSecondHighlight, g_lights.m_setup);
    lighting.fresnel.on = g_lights.m_fresnel_alphas != 0 && at_hand(kFresnel, g_lights.m_setup);
    lighting.fresnel_alpha[0] = g_lights.m_fresnel_alphas & 1;
    lighting.fresnel_alpha[1] = g_lights.m_fresnel_alphas & 2;
    told.changed |= gfx::kLights;
}

void tell_light_tables(gfx::DrawSettings& told) {
    gfx::LightTable* const tables[] = {&told.lighting.highlights[0], &told.lighting.highlights[1], &told.lighting.fresnel};
    for (int i = 0; i < 3; ++i) {
        bool& changed = g_material_light.m_tables[i].m_changed;
        if (!changed)
            continue;
        copy_steps(LightTableName(i), tables[i]->steps);
        told.changed |= gfx::kLights;
        changed = false;
    }
}

void tell_light_colors(gfx::DrawSettings& told) {
    MaterialLight& material = g_material_light;
    for (int i = 0; i < 3; ++i)   // a sum above 255 starts again from 0
        g_lights.m_told_overall[i] = uint8_t(mixed(g_lights.m_on_everything[i], material.m_colors[kOverallColor][i]) + material.m_colors[kOwnColor][i]);
    std::copy_n(g_lights.m_told_overall, 3, told.lighting.overall);
    for (uint32_t i = 0; i < told_count(); ++i) {
        GivenLight& given = g_lights.m_given[i];
        if (!given.m_changed && !material.m_colors_changed)
            continue;
        ToldLight& light = g_lights.m_told[i];
        if (given.m_on) {
            mix(given.m_ambient, kOverallColor, light.m_ambient);
            mix(given.m_diffuse, kDiffuseColor, light.m_diffuse);
            mix(given.m_highlights[0], kFirstHighlightColor, light.m_highlights[0]);
            mix(given.m_highlights[1], kSecondHighlightColor, light.m_highlights[1]);
        } else {
            drop_colors(light);
        }
        given.m_changed = false;
        gfx::Light& out = told.lighting.lights[i];
        std::copy_n(light.m_diffuse, 3, out.diffuse);
        for (int highlight = 0; highlight < 2; ++highlight)
            std::copy_n(light.m_highlights[highlight], 3, out.highlights[highlight]);
    }
    g_lights.m_falloff_changed = g_lights.m_spot_changed = false;
    material.m_colors_changed = false;
    told.changed |= gfx::kLights;
}

}  // namespace msr::game
