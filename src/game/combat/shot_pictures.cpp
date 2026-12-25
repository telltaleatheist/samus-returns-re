#include "game/combat/shot_pictures.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/shots.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/scene.h"
#include "game/math/unit.h"

namespace msr::game {

using crt::canonical;

namespace {

uint32_t group_of(Beam beam) { return beam == Beam::kIce ? 1 : 0; }

int8_t half_size(uint32_t size) { return static_cast<int8_t>(static_cast<int32_t>(std::floor(0.5f + float(size)))); }

// 255 is once round here, but 256 where it is drawn.
uint8_t turn_of(const Shot& shot) {
    const float part = canonical(shot.m_angle * 0x1.45f306p-3f);
    if (std::bit_cast<int32_t>(part) >= 0x3F800000) return 255;
    return part >= 0 ? static_cast<uint8_t>(crt::to_u32(canonical(255.0f * part))) : 0;
}

}  // namespace

ShotPictures::ShotPictures() = default;
ShotPictures::~ShotPictures() = default;
ShotPictures& ShotPictures::operator=(ShotPictures&&) = default;

// The first time it is where the look has it; then it keeps its place by the shot, its size and its color, and only its picture goes on. The picture it begins
// with is the one that whoever had this place in the list last had.
bool ShotPictures::fill(const ShotLook& look, uint32_t part, Billboard& picture, Shot& shot) {
    if (part >= look.m_parts.size()) return false;
    const ShotPart& from = look.m_parts[part];
    if (part < Shot::kMostPictures && shot.m_kept & 1u << part) {
        picture = shot.m_pictures[part];
        std::transform(picture.m_color, picture.m_color + 4, picture.m_color, unit);
    } else {
        picture.m_across = half_size(from.m_across), picture.m_up = half_size(from.m_up);
        picture.m_turn = turn_of(shot);
        std::transform(from.m_color, from.m_color + 4, picture.m_color, unit);
        picture.m_at = placed(shot.m_turn, from.m_shift);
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
    picture.m_across = half_size(look.m_glow_across), picture.m_up = half_size(look.m_glow_up);
    picture.m_at = shot.m_at;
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
    const auto make = [](const char* texture, const float (&part)[2], float times) {
        std::unique_ptr<HeldBillboards> made(hold_billboards(StringId(texture), kPassWorld));
        if (!made) return made;   // FIX (A): the original goes on without it
        BillboardItem& item = *made->m_object.m_item;
        item.m_piece[0] = part[0], item.m_piece[1] = part[1];
        item.set_room(kRoom);
        item.set_adds(true);
        item.m_turned = true;
        item.m_times = times;
        made->m_object.set_can_be_unseen(false);
        return made;
    };
    // The shot is drawn twice; behind the glow is nothing of a second color.
    const auto shot = [&](const char* texture, float times) {
        auto made = make(texture, {0.5f, 0.125f}, times);
        if (!made) return made;
        made->m_object.m_item->m_twice = true;
        made->m_object.m_item->set_mix_color(2, {1, 1, 1, 0.7f});
        return made;
    };
    const auto glow = [&](const char* texture, float times) {
        auto made = make(texture, {1, 1}, times);
        if (made) made->m_object.m_item->set_mix_color(1, {0, 0, 0, 1});
        return made;
    };
    const auto look = [](float back, uint32_t across, uint32_t up, uint32_t tail_across, uint32_t tail_up, uint32_t glow_across, uint32_t glow_up) {
        return ShotLook{{{{0, 0, 0}, {1, 1, 1, 1}, 0, 2, 2, across, up}, {{back, 0, 0}, {1, 1, 1, 1}, 2, 2, 4, tail_across, tail_up}},
                        {1, 0.35f, 0, 0.5f}, glow_across, glow_up};
    };
    m_shown[0][0] = shot("actors/weapons/powerbeam/models/textures/powerbeam_rgb.bctex", 1.2f), m_shown_glows[0][0] = glow("system/fx/textures/glow.bctex", 1.2f);
    m_looks[0][0] = look(-30, 60, 15, 100, 25, 100, 40);
    m_shown[0][1] = shot("actors/weapons/powerbeam/models/textures/chargepowerbeam_rgba.bctex", 2), m_shown_glows[0][1] = glow("system/fx/textures/beamglow_l.bctex", 2);   // charged
    m_looks[0][1] = look(-100, 50, 20, 50, 12, 60, 30);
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
