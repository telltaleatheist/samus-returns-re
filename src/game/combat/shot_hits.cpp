#include "game/combat/shot_hits.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_component.h"
#include "game/combat/shots.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/scene.h"
#include "game/graphics/shared_effects.h"
#include "game/math/interpolate.h"
#include "game/math/matrix.h"
#include "game/math/unit.h"
#include "game/engine/game_steps.h"

namespace msr::game {

using crt::canonical;

namespace {

// Which two of the three it is between, and how far on.
struct Between {
    int first;
    float share;
};
Between between(float now, float middle) {
    if (now < middle) return {0, canonical(now / middle)};
    return {1, canonical(canonical(now - middle) / canonical(1.0f - middle))};
}

// @ 0x002A7618
void color_at(const HitLook& look, float now, float (&color)[4]) {
    const auto [first, share] = between(now, look.m_colors_middle);
    const float (&from)[4] = look.m_colors[first], (&to)[4] = look.m_colors[first + 1];
    for (int i = 0; i < 4; ++i) {
        if (std::bit_cast<int32_t>(share) >= 0x3F800000)
            color[i] = unit(to[i]);
        else if (share < 0)
            color[i] = unit(from[i]);
        else
            color[i] = unit(canonical(unit(canonical(from[i] * canonical(1.0f - share))) + unit(canonical(to[i] * share))));
    }
}

int8_t low_byte(float x) { return static_cast<int8_t>(crt::to_s32(x)); }

bool is_animated() {
    static const StringId kAnimated("ANIMATED");
    const CCameraComponent* const camera = game_camera(game_entities());
    const CCameraCtrl* const controller = camera ? camera->first() : nullptr;
    return controller && controller->m_name == kAnimated;
}

}  // namespace

ShotHits::ShotHits() = default;
ShotHits::~ShotHits() = default;
ShotHits& ShotHits::operator=(ShotHits&&) = default;

float HitLook::seconds() const {
    if (m_way == Way::kNone || !(m_seconds < 0)) return std::max(m_seconds, 0.0f);
    return m_way == Way::kPictures ? canonical(float(m_columns * (m_one_row ? 1 : m_rows)) * (1.0f / 30.0f)) : 0.0f;
}

void ShotHits::draw_chances() {
    for (ShotHit& hit : m_hits) hit.m_chance = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
}

void ShotHits::begin(Beam beam, uint8_t look, const Vector3& at, const Vector3& angles) {
    const auto hit = std::find_if(m_hits.begin(), m_hits.end(), [](const ShotHit& each) { return !each.m_seen; });
    if (hit == m_hits.end()) return;
    hit->m_seen = true;
    hit->m_at = at, hit->m_angles = angles;
    hit->m_beam = uint8_t(beam), hit->m_look = look;
    hit->m_seconds = m_looks[hit->m_beam][look].seconds(), hit->m_since = 0;
}

// It is larger or smaller by its chance, and as much nearer or farther from the place that was hit.
bool ShotHits::show(const HitLook& look, ShotHit& hit, Billboard& picture) {
    if (look.m_way == HitLook::Way::kEffect && !hit.m_fired) {
        shared_effects().fire(look.m_effect, hit.m_at, hit.m_angles, 1.0f, {1, 1, 1});
        hit.m_fired = true;
    }
    if (look.m_way != HitLook::Way::kPictures) return false;
    const float now = canonical(hit.m_since / hit.m_seconds);
    const auto [first, share] = between(now, look.m_sizes_middle);
    const float size = interpolate(look.m_sizes[first], look.m_sizes[first + 1], share);
    color_at(look, now, picture.m_color);

    const float more = interpolate(-1.0f, 1.0f, hit.m_chance);
    const float far = canonical(interpolate(0.5f, 1.0f, more) * 10.0f);
    float angle = canonical(hit.m_angles.z + more * 2.0f);
    if (angle < 0) angle = canonical(0x1.921fb6p+2f - angle);   // the original's slip: it means to add
    const Vector3 way = placed(turn_about_z(-angle), {0, 1, 0});
    picture.m_at = {canonical(hit.m_at.x + canonical(way.x * far)), canonical(hit.m_at.y + canonical(way.y * far)),
                    canonical(canonical(hit.m_at.z + canonical(way.z * far)) + (is_animated() ? 15.0f : 50.0f))};
    picture.m_turn = static_cast<uint8_t>(crt::to_u32(interpolate(0, 255.0f, canonical(hit.m_angles.z * 0x1.45f306p-3f))));

    const int32_t columns = int32_t(look.m_columns);
    const int32_t frame = crt::to_s32(interpolate(0, float(columns * int32_t(look.m_one_row ? 1 : look.m_rows) - 1), now));
    const int32_t column = look.m_one_row ? frame : frame % columns;
    picture.m_column = static_cast<uint8_t>(column);
    picture.m_row = static_cast<uint8_t>(look.m_one_row ? 0 : (frame - column) / columns);

    const float added = canonical(float(look.m_across) * 0.25f);   // to the height too
    picture.m_across = low_byte(canonical(float(low_byte(canonical(float(look.m_across) + added * more))) * size));
    picture.m_up = low_byte(canonical(float(low_byte(canonical(float(look.m_up) + added * more))) * size));
    return true;
}

void ShotHits::step(float delta) {
    for (ShotHit& hit : m_hits) {
        if (!hit.m_seen) continue;
        uint32_t &count = m_counts[hit.m_beam][hit.m_look], &glows = m_glow_counts[hit.m_beam][hit.m_look];
        if (show(m_looks[hit.m_beam][hit.m_look], hit, m_lists[hit.m_beam][hit.m_look][count])) ++count;
        if (m_shown_glows[hit.m_beam][hit.m_look] && show(m_glow_looks[hit.m_beam][hit.m_look], hit, m_glow_lists[hit.m_beam][hit.m_look][glows])) ++glows;
        if (hit.m_since > hit.m_seconds) hit.m_since = 0, hit.m_fired = hit.m_seen = false;   // @ 0x0024A038
        hit.m_since = canonical(hit.m_since + delta);
    }
    const auto give = [](HeldBillboards* shown, const Billboard* all, uint32_t count) {
        if (shown) shown->m_object.set_on(count != 0), shown->give(all, count);
    };
    for (uint32_t beam = 0; beam < kBeams; ++beam)
        for (uint32_t look = 0; look < kLooks; ++look) {
            give(m_shown_glows[beam][look].get(), m_glow_lists[beam][look], m_glow_counts[beam][look]);
            give(m_shown[beam][look].get(), m_lists[beam][look], m_counts[beam][look]);
            m_counts[beam][look] = m_glow_counts[beam][look] = 0;
        }
}

void ShotHits::start() {
    struct Pictures {
        const char* texture;
        float piece[2], times;
        float second[4], cover[4];              // its second color, and the one that it covers what is behind it with
        HitLook look;
    };
    struct Set {
        Beam beam;
        Pictures plain, plain_glow;
        const char *effect, *charged;
    };
    using enum HitLook::Way;
    constexpr const char *kFlare = "system/fx/textures/flare.bctex", *kImpact = "actors/weapons/powerbeam/models/textures/impactboost_l.bctex";
    const auto look = [](uint32_t size, uint32_t columns, uint32_t rows, const float (&sizes)[3], float middle, const float (&colors)[3][4], float colors_middle, float seconds) {
        HitLook made{kPictures, size, size, columns, rows};
        std::copy_n(sizes, 3, made.m_sizes), made.m_sizes_middle = middle;
        for (int i = 0; i < 3; ++i) std::copy_n(colors[i], 4, made.m_colors[i]);
        made.m_colors_middle = colors_middle, made.m_seconds = seconds;
        return made;
    };
    const Set sets[] = {
        {Beam::kPower,
         {"system/fx/textures/powbexplobb.bctex", {0.25f, 0.5f}, 1.5f, {0.9f, 0.5f, 0.23f, 1}, {1, 1, 1, 0.4f},
          look(10, 4, 2, {1, 2, 4}, 0.13f, {{1, 0.62f, 0.21f, 0}, {1, 0.62f, 0.21f, 1}, {1, 0.35f, 0, 1}}, 0.1f, 0.25f)},
         {"system/fx/textures/explosion.bctex", {1, 1}, 1.5f, {1, 0.18f, 0, 1}, {1, 1, 1, 0.7f},
          look(80, 1, 1, {0.2f, 0.8f, 2}, 0.54f, {{1, 0.1f, 0, 0}, {1, 0.1f, 0, 1}, {1, 0.1f, 0, 0}}, 0.5f, 0.25f)},
         "actors/weapons/powerbeam/fx/explosion.bcptl", "actors/weapons/powerbeam/fx/explosioncharge.bcptl"},
        {Beam::kIce,
         {"system/fx/textures/icebexplobb.bctex", {0.25f, 0.5f}, 1, {1, 1, 1, 1}, {1, 1, 1, 0.4f},
          look(75, 4, 2, {1, 1, 1.25f}, 0, {{0, 0.3f, 1, 1}, {0, 0.3f, 1, 1}, {0, 0.3f, 1, 1}}, 0.5f, 0.4f)},
         {kFlare, {1, 1}, 1, {0, 0, 0, 1}, {1, 1, 1, 0.3f}, look(80, 1, 1, {0, 0.5f, 1.25f}, 0.3f, {{0, 0, 0.7f, 0.5f}, {0, 0, 0.7f, 0.5f}, {0, 0, 0.7f, 0}}, 0.1f, 0.4f)},
         "actors/weapons/icebeam/fx/explosion.bcptl", "actors/weapons/icebeam/fx/explosioncharge.bcptl"},
        {Beam::kWave,
         {"system/fx/textures/wavebexplobb.bctex", {0.25f, 0.5f}, 1, {0.27f, 0.122f, 0.51f, 1}, {1, 1, 1, 0.25f},
          look(30, 4, 2, {0.1f, 1, 2}, 0.5f, {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 0}}, 0.9f, 0.35f)},
         {kFlare, {1, 1}, 2, {0.53f, 0, 0.86f, 1}, {1, 1, 1, 0.5f},
          look(120, 1, 1, {0.1f, 0.5f, 1}, 0.3f, {{0.31f, 0.01f, 0.84f, 1}, {0.31f, 0.01f, 0.84f, 1}, {0.31f, 0.01f, 0.84f, 0}}, 0.8f, 0.35f)},
         "actors/weapons/wavebeam/fx/explosion.bcptl", "actors/weapons/wavebeam/fx/chargeexplosion.bcptl"},
        {Beam::kSpazer,
         {"system/fx/textures/wavebexplobb.bctex", {0.25f, 0.5f}, 1, {0.27f, 0.122f, 0.51f, 1}, {1, 1, 1, 0.25f},
          look(30, 4, 2, {0.1f, 1, 2}, 0.5f, {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 0}}, 0.9f, 0.351f)},
         {kFlare, {1, 1}, 2, {0.53f, 0, 0.86f, 1}, {1, 1, 1, 0.5f},
          look(120, 1, 1, {0.1f, 0.5f, 1}, 0.3f, {{0.31f, 0.01f, 0.84f, 1}, {0.31f, 0.01f, 0.84f, 1}, {0.31f, 0.01f, 0.84f, 0}}, 0.8f, 0.351f)},
         "actors/weapons/wavebeam/fx/explosion.bcptl", "actors/weapons/wavebeam/fx/chargeexplosion.bcptl"},
        {Beam::kPlasma,
         {"system/fx/textures/plasmbexplobb.bctex", {0.25f, 0.5f}, 1, {0.11f, 0.7f, 0.14f, 1}, {1, 1, 1, 0.5f},
          look(90, 4, 2, {0.1f, 0.5f, 1}, 0.5f, {{0, 1, 0, 1}, {0.57f, 0.8f, 1, 1}, {0, 1, 0.18f, 0}}, 0.5f, 0.4f)},
         {kFlare, {1, 1}, 2, {0.41f, 1, 0.52f, 1}, {1, 1, 1, 0.25f},
          look(120, 1, 1, {0.1f, 0.5f, 1}, 0.3f, {{0.31f, 0.77f, 0, 1}, {0.31f, 0.77f, 0, 1}, {0.31f, 0.77f, 0, 0}}, 0.5f, 0.4f)},
         "actors/weapons/plasmabeam/fx/explosion.bcptl", "actors/weapons/plasmabeam/fx/chargeexplosion.bcptl"},
    };
    // The same for all beams.
    const Pictures no_harm{"system/fx/textures/minor_explosion.bctex", {0.25f, 0.5f}, 1, {1, 0.89f, 0.58f, 1}, {1, 1, 1, 0.7f},
                           look(7, 4, 2, {0.1f, 5, 7}, 0.5f, {{1, 0.2f, 0, 1}, {1, 0.2f, 0, 1}, {1, 0.2f, 0, 0}}, 0.8f, 0.25f)};
    const Pictures no_harm_glow{kFlare, {1, 1}, 1, {0, 0.5f, 0, 1}, {1, 1, 1, 0.5f},
                                look(50, 1, 1, {0.1f, 0.5f, 1}, 0.3f, {{1, 0.2f, 0, 1}, {1, 0.2f, 0, 0.5f}, {1, 0.2f, 0, 0}}, 0.5f, 0.25f)};
    // One of three: the power beam's and the ice beam's have an effect.
    Pictures one_of_three{kImpact, {1.0f / 3.0f, 0.5f}, 2, {0.2f, 0.2f, 0.2f, 1}, {1, 1, 1, 0.7f},
                          look(50, 4, 2, {0.1f, 0.5f, 1}, 0.5f, {{1, 1, 1, 1}, {1, 0.7f, 0, 1}, {1, 0.1f, 0, 1}}, 0.5f, 0.25f)};
    one_of_three.look.m_one_row = true;

    const auto hold = [](std::unique_ptr<HeldBillboards>& shown, HitLook& its, const Pictures& from) {
        its = from.look;
        shown.reset(hold_billboards(StringId(from.texture), kPassWorld));
        if (!shown) return;                     // FIX (A): the original goes on without it
        BillboardItem& item = *shown->m_object.m_item;
        std::copy_n(from.piece, 2, item.m_piece);
        item.m_times = from.times;
        item.set_room(125);
        item.set_adds(true);
        item.m_turned = item.m_twice = true;
        item.set_mix_color(1, from.second), item.set_mix_color(2, from.cover);
    };
    for (const Set& set : sets) {
        const auto beam = uint32_t(set.beam);
        HitLook(&looks)[kLooks] = m_looks[beam];
        hold(m_shown[beam][kPlain], looks[kPlain], set.plain), hold(m_shown_glows[beam][kPlain], m_glow_looks[beam][kPlain], set.plain_glow);
        hold(m_shown[beam][kNoHarm], looks[kNoHarm], no_harm), hold(m_shown_glows[beam][kNoHarm], m_glow_looks[beam][kNoHarm], no_harm_glow);
        if (set.beam == Beam::kPower) m_shown[beam][kOneOfThree].reset(hold_billboards(StringId(kImpact), kPassWorld)), looks[kOneOfThree].m_way = kEffect;   // it has no room for a picture
        else if (set.beam == Beam::kIce) looks[kOneOfThree].m_way = kEffect;
        else hold(m_shown[beam][kOneOfThree], looks[kOneOfThree], one_of_three);
        looks[kCharged].m_way = kEffect;
        looks[kPlain].m_effect = StringId(set.effect), looks[kCharged].m_effect = StringId(set.charged);   // @ 0x00133A38
        looks[kOneOfThree].m_effect = StringId("actors/weapons/weaponboost/fx/weaponimpact.bcptl"), looks[kNoHarm].m_effect = StringId("actors/weapons/powerbeam/fx/minor_explosion.bcptl");
    }
}

void ShotHits::end() {
    for (auto* const all : {&m_shown, &m_shown_glows})
        for (auto& beam : *all)
            for (auto& each : beam) each.reset();
}

}  // namespace msr::game
