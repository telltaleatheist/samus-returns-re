#include "game/graphics/surroundings.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "game/graphics/drawer.h"
#include "game/graphics/picture_effects.h"
#include "game/graphics/player_light.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"

namespace msr::game {
namespace {

using crt::canonical;

void copy(const float (&from)[4], float (&to)[4]) { std::copy_n(from, 4, to); }

// @ 0x001B8724, 0x001B87C8
void copy_held(const float (&from)[4], float (&to)[4]) { std::transform(from, from + 4, to, unit); }

// @ 0x00158D8C
Vector3 mix(const Vector3& from, const Vector3& to, float at) {
    return {interpolate(from.x, to.x, at), interpolate(from.y, to.y, at), interpolate(from.z, to.z, at)};
}

template <typename Row>
const Row* row_of(const List<Row>& rows, const StringId& name) {
    const Row* const row = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.m_name == name; });
    return row == rows.end() ? nullptr : row;
}

}  // namespace

Surroundings* g_surroundings;

void mix(const float (&from)[4], const float (&to)[4], float at, float (&out)[4]) {
    for (int i = 0; i < 4; ++i) out[i] = unit(interpolate(from[i], to[i], at));
}

void SurroundingValues::set_off(SurroundingNumber which, float speed) {
    m_done[which] = false;
    m_speed[which] = speed;
    const bool at_once = !crt::gt_or_nan(speed - 0.001f, 0.0f) && speed + 0.001f >= 0.0f;
    m_at[which] = at_once ? 1.0f : 0.0f;
}

void SurroundingValues::move_on(SurroundingNumber which, float delta) {
    const float at = canonical(m_at[which] + m_speed[which] * delta);
    m_done[which] = std::bit_cast<int32_t>(at) >= 0x3F7D70A4;   // 0.99; a NaN with its sign clear too
    m_at[which] = m_done[which] ? 1.0f : at;
}

void SurroundingValues::step(float delta) {
    float color[4];
    if (!m_done[kFogColor]) {
        move_on(kFogColor, delta);
        mix(m_fog_from, m_fog_to, m_at[kFogColor], color);
        set_world_fog_color(color);
    }
    if (!m_done[kFogReach]) {
        move_on(kFogReach, delta * (m_reach_to - m_reach_from > 0.0f ? 8.0f : 0x1.555476p-2f));
        set_world_fog_reach(interpolate(m_reach_from, m_reach_to, m_at[kFogReach]));
    }
    if (!m_done[kOverallLight]) {
        move_on(kOverallLight, delta);
        mix(m_overall_from, m_overall_to, m_at[kOverallLight], color);
        g_drawer->set_overall_light(color);
    }
    if (!m_done[kDepthColor]) {
        move_on(kDepthColor, delta);
        const Vector3 now = mix(m_depth_color_from, m_depth_color_to, m_at[kDepthColor]);
        g_drawer->set_depth_color({now.x, now.y, now.z, m_depth_to});
    }
    if (!m_done[kPictureColor]) {
        move_on(kPictureColor, delta);
        mix(m_picture_from, m_picture_to, m_at[kPictureColor], color);
        g_drawer->set_picture_color(1, color);
    }
    if (!m_done[kPictureStrength]) {
        move_on(kPictureStrength, delta);
        g_drawer->set_picture_strength(1, interpolate(m_strength_from, m_strength_to, m_at[kPictureStrength]));
    }
    if (!m_done[kPlayerColors]) {
        move_on(kPlayerColors, delta);
        float colors[3][4];
        for (int i = 0; i < 3; ++i) mix(m_player_colors[i].from, m_player_colors[i].to, m_at[kPlayerColors], colors[i]);
        color_player_light(colors);
    }
    if (!m_done[kPlayerRange]) {
        move_on(kPlayerRange, delta);
        const float at = m_at[kPlayerRange];
        set_player_light_range(interpolate(m_player_range_from[0], m_player_range_to[0], at), interpolate(m_player_range_from[1], m_player_range_to[1], at));
    }
    if (!m_done[kSky]) {
        move_on(kSky, delta);
        g_drawer->m_sky = mix(m_sky_from, m_sky_to, m_at[kSky]);
    }
    if (!m_done[kGround]) {
        move_on(kGround, delta);
        g_drawer->m_ground = mix(m_ground_from, m_ground_to, m_at[kGround]);
    }
    if (!m_done[kBloom]) {
        move_on(kBloom, delta);
        m_bloom = mix(m_bloom_from, m_bloom_to, m_at[kBloom]);
        tell_world_effect(EffectNumber::kBloomColor, {m_bloom.x, m_bloom.y, m_bloom.z, 0});
    }
}

void SurroundingValues::go_to_fog_color(const float (&to)[4], float speed) {
    set_off(kFogColor, speed);
    float now[4] = {};
    world_fog_color(now);
    copy_held(now, m_fog_set_off);
    copy(m_fog_set_off, m_fog_from);
    copy_held(to, m_fog_to);
}

void SurroundingValues::go_to_fog_reach(float to, float speed) {
    set_off(kFogReach, speed);
    m_reach_set_off = m_reach_from = world_fog_reach();
    m_reach_to = to;
}

void SurroundingValues::go_to_overall_light(const float (&to)[4], float speed) {
    set_off(kOverallLight, speed);
    copy_held(g_drawer->m_light, m_overall_from);
    copy_held(to, m_overall_to);
}

void SurroundingValues::go_to_depth_color(const float (&to)[3], float depth, float speed) {
    set_off(kDepthColor, speed);
    const float* const now = g_drawer->m_depth_color;
    m_depth_color_from = {now[0], now[1], now[2]};
    m_depth_from = now[3];
    m_depth_color_to = {to[0], to[1], to[2]};
    m_depth_to = depth;
}

void SurroundingValues::go_to_picture_color(const float (&to)[4], float speed) {
    set_off(kPictureColor, speed);
    const float* const now = g_drawer->m_picture_colors[1];
    copy_held({now[1], now[2], now[3], now[4]}, m_picture_from);
    copy_held(to, m_picture_to);
}

void SurroundingValues::go_to_picture_strength(float to, float speed) {
    set_off(kPictureStrength, speed);
    m_strength_from = g_drawer->m_picture_colors[1][0];
    m_strength_to = to;
}

void SurroundingValues::go_to_player_colors(const float (&to)[3][4], float speed) {
    set_off(kPlayerColors, speed);
    float now[3][4];
    const bool has_light = player_light_colors(now);
    for (int i = 0; i < 3; ++i) {
        copy_held(has_light ? now[i] : to[0], m_player_colors[i].from);   // without a light the first for all three
        copy_held(to[i], m_player_colors[i].to);
    }
}

void SurroundingValues::go_to_player_range(const float (&to)[2], float speed) {
    set_off(kPlayerRange, speed);
    if (!player_light_range(m_player_range_from)) std::copy_n(to, 2, m_player_range_from);
    std::copy_n(to, 2, m_player_range_to);
}

void SurroundingValues::go_to_sky(const Vector3& to, float speed) {
    set_off(kSky, speed);
    m_sky_from = g_drawer->m_sky;
    m_sky_to = to;
}

void SurroundingValues::go_to_ground(const Vector3& to, float speed) {
    set_off(kGround, speed);
    m_ground_from = g_drawer->m_ground;
    m_ground_to = to;
}

void SurroundingValues::go_to_bloom(const Vector3& to, float speed) {
    set_off(kBloom, speed);
    m_bloom_from = m_bloom;
    m_bloom_to = to;
}

void Surroundings::start() {
    set_world_fog_range(600.0f, 5000.0f);
    g_drawer->set_depth_color({1.0f, 1.0f, 1.0f, -150.0f});
}

void Surroundings::begin_level(bool has_looks) {
    turn_world_fog(has_looks);
    m_has_light = true;
    turn_own_light_off();
    if (has_looks) return;
    constexpr float kYellow[4] = {0.4f, 0.35f, 0.1f, 1.0f};
    m_values.go_to_player_colors({{kYellow[0], kYellow[1], kYellow[2], kYellow[3]}, {kYellow[0], kYellow[1], kYellow[2], kYellow[3]}, {kYellow[0], kYellow[1], kYellow[2], kYellow[3]}}, 0.0f);
    m_values.go_to_player_range({200.0f, 700.0f}, 0.0f);
}

void Surroundings::step(float delta, const Vector3* her, float now) {
    step_player_light(*this, delta, her, now);
    m_values.step(delta);
}

void Surroundings::apply(const SurroundingsPreset* preset, bool at_once) {
    if (!preset) return;
    const SurroundingsPreset& p = *preset;
    at_once |= m_name == StringId();   // the first one
    // The speed of a pair that this preset has for the one before it, or its own.
    const auto one = [&](const List<SurroundingsPreset::From>& rows, float own) {
        if (at_once) return 0.0f;
        const auto* const row = row_of(rows, m_name);
        return row ? row->m_speed : own;
    };
    struct Speeds { float first, second; };
    const auto both = [&](const List<SurroundingsPreset::FromBoth>& rows, float first, float second) -> Speeds {
        if (at_once) return {0.0f, 0.0f};
        const auto* const row = row_of(rows, m_name);
        return row ? Speeds{row->m_speed, row->m_second_speed} : Speeds{first, second};
    };
    const Speeds fog = both(p.m_fog_from, p.m_fog_speed, p.m_fog_reach_speed);
    m_values.go_to_fog_color(p.m_fog_color, fog.first);
    m_values.go_to_fog_reach(p.m_fog_reach, fog.second);
    m_values.go_to_overall_light(p.m_overall_light, one(p.m_overall_from, p.m_overall_speed));
    m_values.go_to_depth_color(p.m_depth_color, p.m_depth, one(p.m_depth_from, p.m_depth_speed));
    const Speeds picture = both(p.m_picture_from, p.m_picture_speed, p.m_picture_strength_speed);
    m_values.go_to_picture_color(p.m_picture_color, picture.first);
    m_values.go_to_picture_strength(p.m_picture_strength, picture.second);
    const Speeds player = both(p.m_player_from, p.m_player_speed, p.m_player_range_speed);
    m_values.go_to_player_colors(p.m_player_colors, player.first);
    m_values.go_to_player_range(p.m_player_range, player.second);
    const Speeds corner = both(p.m_corner_from, p.m_sky_speed, p.m_ground_speed);
    m_values.go_to_sky(p.m_sky, corner.first);
    m_values.go_to_ground(p.m_ground, corner.second);
    m_values.go_to_bloom(p.m_bloom, one(p.m_bloom_from, p.m_bloom_speed));
    m_name = p.m_name;
}

}  // namespace msr::game
