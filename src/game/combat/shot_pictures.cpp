#include "game/combat/shot_pictures.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/shots.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/scene.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"

namespace msr::game {

using crt::canonical;

namespace {

uint32_t group_of(Beam beam) { return beam == Beam::kIce ? 1 : 0; }

int8_t half_size(uint32_t size, float times) { return static_cast<int8_t>(crt::to_s32(std::floor(0.5f + canonical(float(size) * times)))); }

// 255 is once round here, but 256 where it is drawn.
uint8_t turn_of(const Shot& shot) {
    const float part = canonical(shot.m_angle * 0x1.45f306p-3f);
    if (std::bit_cast<int32_t>(part) >= 0x3F800000) return 255;
    return part >= 0 ? static_cast<uint8_t>(crt::to_u32(canonical(255.0f * part))) : 0;
}

// The numbers written out by each of the three classes, by a shot's look.
constexpr ShotGrowth kGrowths[] = {
    {{{{0.5f, 1.5f}, {0.5f, 1}, {1, 1}}, {{3, 0.7f}, {4, 0.6f}, {1, 1}}}, {{1, 1, 1}, {0.6f, 0.2f, 1}}, 0.3f, 4, {{0.5f, 1.1f}, {3, 0.7f}}},
    {{{{0.5f, 1.5f}, {0.5f, 1}, {1, 1}}, {{3, 0.7f}, {4, 0.6f}, {1, 1}}}, {{1, 1, 1}, {0.6f, 0.5f, 1}}, 0.3f, 4, {{0.5f, 1.1f}, {3, 0.7f}}},
    {{{{1, 1}, {0.5f, 1}, {1, 1}}, {{3, 0.7f}, {4, 0.6f}, {1, 1}}}, {{1, 1, 1}, {0.6f, 1, 1}}, 0.2f, 4, {{0.5f, 1.1f}, {3, 0.7f}}},
};

// Quick at first, slow at last.
float eased(float share) {
    const float left = 1.0f - share, done = canonical(1.0f - canonical(left * left));
    return canonical(done * done);
}

}  // namespace

float ShotGrowth::share(float seconds) const {
    const float share = canonical(seconds / m_seconds);
    return share <= 0 ? 0 : share >= 1 ? 1 : share;
}

ShotGrowth::Size ShotGrowth::size(float seconds, uint32_t part) const {
    if (part >= kParts) return {1, 1};
    const float by = eased(share(seconds));
    const Size &from = m_sizes[0][part], &to = m_sizes[1][part];
    return {interpolate(from.across, to.across, by), interpolate(from.up, to.up, part == 0 ? canonical(by * by) : by)};
}

float ShotGrowth::alpha(float seconds, uint32_t part) const {
    if (part >= kParts) return 1;
    const float by = share(seconds);
    return interpolate(m_alphas[0][part], m_alphas[1][part], canonical(canonical(by * by) * by));
}

ShotGrowth::Size ShotGrowth::glow_size(float seconds) const {
    const float by = eased(share(seconds));
    return {interpolate(m_glow_sizes[0].across, m_glow_sizes[1].across, by), interpolate(m_glow_sizes[0].up, m_glow_sizes[1].up, by)};
}

ShotPictures::ShotPictures() = default;
ShotPictures::~ShotPictures() = default;
ShotPictures& ShotPictures::operator=(ShotPictures&&) = default;

// The first time, and for as long as it grows, it is where the look has it; then it keeps its place by the shot, its size and its color, and only its picture
// goes on. The picture it begins with is the one that whoever had this place in the list last had.
bool ShotPictures::fill(const ShotLook& look, uint32_t part, Billboard& picture, Shot& shot) {
    if (part >= look.m_parts.size()) return false;
    const ShotPart& from = look.m_parts[part];
    const ShotGrowth* const growth = look.m_growth;
    const bool grows = growth && !(shot.m_seconds > growth->m_seconds);   // 0x005ABA34
    if (!grows && part < Shot::kMostPictures && shot.m_kept & 1u << part) {
        picture = shot.m_pictures[part];
        std::transform(picture.m_color, picture.m_color + 4, picture.m_color, unit);
    } else {
        const ShotGrowth::Size times = growth ? growth->size(shot.m_seconds, part) : ShotGrowth::Size{1, 1};
        picture.m_across = half_size(from.m_across, times.across), picture.m_up = half_size(from.m_up, times.up);
        picture.m_turn = turn_of(shot);
        std::transform(from.m_color, from.m_color + 4, picture.m_color, unit);
        picture.m_color[3] = canonical(picture.m_color[3] * (growth ? growth->alpha(shot.m_seconds, part) : 1.0f));
        const float back = canonical(canonical(float(picture.m_across) * (growth ? growth->m_behind : 0.0f)) * 0.5f);
        picture.m_at = placed(shot.m_turn, {canonical(from.m_shift.x - back), from.m_shift.y, from.m_shift.z});
    }
    const bool was_first = picture.m_column == 0;
    picture.m_column = static_cast<uint8_t>((picture.m_column + 1u) % from.m_columns);
    const bool next_row = !was_first && picture.m_column == 0;
    if (picture.m_row == 0) picture.m_row = static_cast<uint8_t>(from.m_first_row);
    picture.m_row = static_cast<uint8_t>((picture.m_row - from.m_first_row + next_row) % from.m_rows + from.m_first_row);
    if (part < Shot::kMostPictures) shot.m_pictures[part] = picture, shot.m_kept |= 1u << part;   // 0x00547128
    const Vector3& at = shot.m_at;
    picture.m_at = {canonical(picture.m_at.x + at.x), canonical(picture.m_at.y + at.y), canonical(picture.m_at.z + at.z)};
    return true;
}

void ShotPictures::fill_glow(const ShotLook& look, Billboard& picture, const Shot& shot) {
    picture.m_turn = turn_of(shot);
    std::transform(look.m_glow_color, look.m_glow_color + 4, picture.m_color, unit);
    picture.m_column = picture.m_row = 0;
    const ShotGrowth* const growth = look.m_growth;
    const ShotGrowth::Size times = growth ? growth->glow_size(shot.m_seconds) : ShotGrowth::Size{1, 1};
    picture.m_across = half_size(look.m_glow_across, times.across), picture.m_up = half_size(look.m_glow_up, times.up);
    const Vector3 back = placed(shot.m_turn, {canonical((growth ? growth->m_behind : 0.0f) * float(picture.m_across)), 0, 0});
    picture.m_at = {canonical(shot.m_at.x - back.x), canonical(shot.m_at.y - back.y), canonical(shot.m_at.z - back.z)};
}

void ShotPictures::add(Shot& shot) {
    const uint32_t beam = uint32_t(shot.m_beam), kind = shot.m_look, group = group_of(shot.m_beam);
    // The original asks for the group's room where it would want the beam's: ice looks at wave's.
    if (m_counts[group][kind] >= kRoom || m_glow_counts[group][kind] >= kRoom) return;
    const ShotLook& look = m_looks[beam][kind];
    uint32_t& count = m_counts[beam][kind];
    for (uint32_t part = 0; part < look.m_parts.size(); ++part)
        fill(look, part, m_lists[group][kind][count++], shot);
    fill_glow(look, m_glow_lists[group][kind][m_glow_counts[beam][kind]++], shot);
}

void ShotPictures::show() {
    for (uint32_t beam = 0; beam < kBeams; ++beam)
        for (uint32_t kind = 0; kind < kLooks; ++kind) {
            const uint32_t group = group_of(Beam(beam));
            if (HeldBillboards* const shown = m_shown[beam][kind].get()) shown->give(m_lists[group][kind], m_counts[beam][kind]);
            if (HeldBillboards* const shown = m_shown_glows[beam][kind].get()) shown->give(m_glow_lists[group][kind], m_glow_counts[beam][kind]);
            m_counts[beam][kind] = m_glow_counts[beam][kind] = 0;
        }
}

void ShotPictures::start() {
    struct Shown {
        Beam beam;
        uint8_t look;
        const char* texture;
        float piece_up;                         // of the texture; across it is always a half
        float times, glow_times;
        bool wide_glow, glow_first;             // the texture of the glow; and whether it is made before the shot, which is how they lie in the pass
        bool twice, glow_adds;                  // drawn twice, and with its glow wherever the camera looks; the glow's light is added
        float glow_mix_green;
    };
    static constexpr char kPower[] = "actors/weapons/powerbeam/models/textures/powerbeam_rgb.bctex", kPowerCharged[] = "actors/weapons/powerbeam/models/textures/chargepowerbeam_rgba.bctex",
                          kIce[] = "actors/weapons/icebeam/models/textures/icebeam_rgba.bctex", kIceCharged[] = "actors/weapons/icebeam/models/textures/chargeicebeam_l.bctex",
                          kWave[] = "actors/weapons/wavebeam/models/textures/wavebeam_rgba.bctex", kPlasma[] = "actors/weapons/plasmabeam/models/textures/plasmabeam_rgba.bctex";
    constexpr float kSixth = 1.0f / 6;
    static constexpr Shown kShown[] = {
        {Beam::kPower, 0, kPower, 0.125f, 1.2f, 1.2f, false, false, true, true, 0},
        {Beam::kPower, 1, kPowerCharged, 0.125f, 2, 2, true, false, true, true, 0},
        {Beam::kIce, 0, kIce, 0.25f, 1.2f, 1.2f, false, false, true, true, 0},
        {Beam::kIce, 1, kIceCharged, 0.25f, 1.8f, 1.8f, true, false, true, true, 0},
        {Beam::kWave, 0, kWave, kSixth, 4, 4, true, false, true, true, 0},
        {Beam::kWave, 1, kWave, kSixth, 4, 4, true, false, true, true, 0},
        {Beam::kWave, 2, kWave, kSixth, 4, 4, true, false, true, true, 0.3f},
        {Beam::kSpazer, 0, kWave, kSixth, 4, 4, true, false, true, true, 0},
        {Beam::kSpazer, 1, kWave, kSixth, 4, 4, true, false, true, true, 0},
        {Beam::kSpazer, 2, kWave, kSixth, 4, 3.5f, true, true, false, false, 0.3f},
        {Beam::kPlasma, 0, kPlasma, kSixth, 4, 4, true, true, true, false, 0},
        {Beam::kPlasma, 1, kPlasma, kSixth, 4, 4, true, false, true, true, 0},
        {Beam::kPlasma, 2, kPlasma, kSixth, 4, 4, true, true, false, false, 0.3f},
    };
    const auto make = [](const char* texture, float across, float up, float times, bool adds, bool always) {
        std::unique_ptr<HeldBillboards> made(hold_billboards(StringId(texture), kPassWorld));
        if (!made) return made;   // FIX (A): the original goes on without it
        BillboardItem& item = *made->m_object.m_item;
        item.m_piece[0] = across, item.m_piece[1] = up;
        item.set_room(kRoom);
        item.set_adds(adds);
        item.m_turned = true;
        item.m_times = times;
        if (always) made->m_object.set_can_be_unseen(false);
        return made;
    };
    const auto make_glow = [&](const Shown& its) {
        auto made = make(its.wide_glow ? "system/fx/textures/beamglow_l.bctex" : "system/fx/textures/glow.bctex", 1, 1, its.glow_times, its.glow_adds, its.twice);
        if (made) made->m_object.m_item->set_mix_color(1, {0, its.glow_mix_green, 0, 1});   // behind most is nothing of a second color
        m_shown_glows[size_t(its.beam)][its.look] = std::move(made);
    };
    for (const Shown& its : kShown) {
        if (its.glow_first) make_glow(its);
        auto made = make(its.texture, 0.5f, its.piece_up, its.times, true, its.twice);
        if (made && its.twice) {
            made->m_object.m_item->m_twice = true;
            made->m_object.m_item->set_mix_color(2, {1, 1, 1, 0.7f});
        }
        if (made && its.beam == Beam::kIce && its.look == 1) made->m_object.m_item->set_mix_color(1, {0.5f, 0.5f, 0.5f, 1});
        m_shown[size_t(its.beam)][its.look] = std::move(made);
        if (!its.glow_first) make_glow(its);
    }

    // Each part: where, color, its rows on the texture, half its size. Then the glow: color, half its size.
    const auto of_two = [](float back, uint32_t across, uint32_t up, uint32_t tail_across, uint32_t tail_up, uint32_t glow_across, uint32_t glow_up) {
        return ShotLook{{{{0, 0, 0}, {1, 1, 1, 1}, 0, 2, 2, across, up}, {{back, 0, 0}, {1, 1, 1, 1}, 2, 2, 4, tail_across, tail_up}}, {1, 0.35f, 0, 0.5f}, glow_across, glow_up};
    };
    auto& power = m_looks[size_t(Beam::kPower)];
    power[0] = of_two(-30, 60, 15, 100, 25, 100, 40), power[1] = of_two(-100, 50, 20, 50, 12, 60, 30);
    auto& ice = m_looks[size_t(Beam::kIce)];
    ice[0] = {{{{0, 0, 0}, {1, 1, 1, 1}, 0, 2, 4, 65, 30}}, {0, 0.55f, 1, 0.5f}, 100, 40};
    ice[1] = {{{{0, 0, 0}, {0.1f, 0.75f, 1, 1}, 0, 2, 4, 65, 30}}, {0, 0.55f, 1, 0.5f}, 100, 40};
    // The other three have a core, a wave that is left behind, and a tail.
    struct Three { uint32_t across, up, wave_across, wave_up, tail_across, tail_up; float glow[4]; uint32_t glow_across, glow_up; };
    static constexpr Three kThree[][kLooks] = {
        {{16, 8, 20, 20, 45, 14, {0.92f, 0.27f, 1, 0.1f}, 18, 10}, {16, 12, 15, 60, 38, 24, {0.92f, 0.27f, 1, 0.3f}, 22, 10}, {8, 8, 10, 20, 23, 11, {0.92f, 0.15f, 0, 0.5f}, 11, 10}},
        {{16, 8, 20, 10, 45, 15, {0.2f, 0.89f, 0.09f, 0.5f}, 18, 8}, {16, 12, 20, 15, 38, 24, {0.2f, 0.89f, 0.09f, 0.5f}, 22, 10}, {8, 8, 10, 10, 23, 11, {0.92f, 0.35f, 0, 0.35f}, 11, 10}},
        {{16, 8, 20, 20, 45, 14, {0.92f, 0.27f, 1, 0.5f}, 18, 8}, {16, 12, 15, 60, 38, 24, {0.92f, 0.27f, 1, 0.3f}, 22, 10}, {8, 8, 10, 20, 23, 11, {0.92f, 0.15f, 0, 0.5f}, 11, 10}},
    };
    for (const Beam beam : {Beam::kWave, Beam::kPlasma, Beam::kSpazer})
        for (uint32_t look = 0; look < kLooks; ++look) {
            const Three& its = kThree[size_t(beam) - size_t(Beam::kWave)][look];
            const float blue = look == 2 ? 0.0f : 1.0f;
            ShotLook& to = m_looks[size_t(beam)][look];
            to.m_parts = {{{0, 0, 0}, {1, 1, 1, 1}, 0, 2, 4, its.across, its.up}, {{0, 0, 0}, {1, 1, blue, 1}, 5, 2, 1, its.wave_across, its.wave_up},
                          {{0, 0, 0}, {1, 1, 1, 1}, 4, 2, 1, its.tail_across, its.tail_up}};
            std::copy_n(its.glow, 4, to.m_glow_color);
            to.m_glow_across = its.glow_across, to.m_glow_up = its.glow_up;
            to.m_growth = &kGrowths[look];
        }
    const auto any = [] { return static_cast<uint8_t>((crt::random() & 0x7FFF) % 7); };
    for (uint32_t i = 0; i < kRoom; ++i)
        for (auto& group : m_lists)
            for (auto& list : group) list[i].m_column = any(), list[i].m_row = any();
}

void ShotPictures::end() {
    for (auto* const all : {&m_shown, &m_shown_glows})
        for (auto& beam : *all)
            for (auto& each : beam) each.reset();
}

}  // namespace msr::game
