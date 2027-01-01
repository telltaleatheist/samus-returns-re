#include "game/minimap/minimap_drawing.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <string_view>

#include "crt/arm_float.h"
#include "game/math/ease.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kPart = 0x1.4p-6f, kPartDown = 0x1.4p-5f;    // a square's picture on the texture, 10 pixels each way
constexpr float kPixel = 1.0f / 320, kPixelDown = 1.0f / 240;
constexpr Vector2 kWaysSize{0.03125f, 0x1.555532p-5f};        // in 0x0016B2D4
constexpr Vector2 kLongElevatorSize{0.0125f, 2.0f};          // in 0x0016AD58: two screens
constexpr Vector2 kHerMarkSize{0.09375f, 0.125f};            // 0x00755EA0, three squares; the light over an ability too

// Which of the 16 pictures of a square has these walls. @ 0x006C85C4
constexpr std::array<uint8_t, 16> kPictureOfWalls{5, 1, 9, 13, 4, 0, 8, 12, 6, 2, 10, 14, 7, 3, 11, 15};

// @ 0x007C418C, 0x007C419C, 0x007C41AC
constexpr Color kWaysUsual{0.14453125f, 0.296875f, 0.41015625f, 1}, kWaysHot{0.40625f, 0.19921875f, 0.28125f, 1}, kWaysPoisoned{0.278431f, 0.188235f, 0.458823f, 1};

const StringId kLong("elevatorfulllength");

const StringId& name_of_ways(uint8_t ways) {                 // @ 0x007C4278
    static const std::array<StringId, 16> kNames = [] {
        std::array<StringId, 16> names;
        for (uint32_t i = 0; i < names.size(); ++i) {
            char name[] = "secret0000";
            for (uint32_t bit = 0; bit < 4; ++bit) name[9 - bit] = static_cast<char>('0' + (i >> bit & 1));
            names[i] = StringId(name);
        }
        return names;
    }();
    return kNames[ways & 15];
}

bool is_unseen(const MinimapCell& cell) { return cell.m_state == 0 || cell.m_state == 4 || cell.m_state == 8; }

enum class Shade { kPoisoned, kHot, kUsual };
Shade shade_of(const Minimap& map, const MinimapSquare& square) {
    const uint8_t looks = square.m_looks;
    if (looks & 1) return Shade::kUsual;
    if (looks & 2) return Shade::kHot;
    return map.is_poisoned(square) ? Shade::kPoisoned : Shade::kUsual;
}

std::string_view text_of(const String& of) { return of.c_str() ? of.c_str() : ""; }

Vector2 size_of(const SpriteItem& item) {
    const Vector2 pixels = item.size();
    return {canonical(pixels.x * kPixel), canonical(pixels.y * kPixelDown)};
}

const SpriteItem* item_of(const StringId& name) { return *name.c_str() ? sprite_sheets().item(String(name.c_str())) : nullptr; }

}  // namespace

Vector2 size_of_sign(const StringId& picture) {
    const SpriteItem* const its = item_of(picture);
    return its ? size_of(*its) : kMapSquare;
}

Color square_color(const MinimapCell& cell, float progress, bool is_steady) {
    constexpr float kLit = 0.3f, kRate = 0x1.aaaaa8p+1f, kDim = 0.6f;
    const uint8_t state = cell.m_state;
    if (!is_steady && state > 3) {
        if (std::bit_cast<int32_t>(progress) <= std::bit_cast<int32_t>(kLit)) return {1, 1, 1, canonical(canonical(progress * 0.5f) * kRate)};
        const float at = canonical(canonical(progress - kLit) * kRate);
        return {1, 1, 1, canonical(kLit + canonical(ease(there_and_back(at)) * 0.2f))};
    }
    const float bright = canonical(1 + canonical(canonical(1 - progress) * (is_steady ? 0.52f : 4.0f)));
    float its = 1;
    if (!cell.m_square) {
        if (state == 2) its = bright;
    } else if (state == 1 || state == 3) {
        its = bright;
    } else if (state == 2) {
        its = canonical(bright * kDim);
    } else if (state == 6 || state == 10) {
        its = kDim;
    }
    return {its, its, its, 1};
}

Vector2 square_part(const Minimap& map, const MinimapCell& cell, bool is_steady) {
    constexpr float kLooks = 0.078125f, kBelow = 0.15625f;
    if (is_unseen(cell)) return {is_steady || cell.m_state < 4 ? kPart : kPartDown, kBelow};
    if (!cell.m_square) return {0, kBelow};
    const uint8_t walls = cell.m_square->m_walls;
    const uint8_t which = kPictureOfWalls[(walls | walls >> 4) & 15];
    return {canonical(static_cast<float>(which & 3) * kPart + static_cast<float>(shade_of(map, *cell.m_square)) * kLooks), canonical(static_cast<float>(which >> 2) * kPartDown)};
}

Color ways_color(const Minimap& map, const MinimapCell& cell, const Color& of_square) {
    if (is_unseen(cell)) return {of_square.r, of_square.g, of_square.b, 0};
    const Shade shade = shade_of(map, *cell.m_square);
    const Color& its = shade == Shade::kUsual ? kWaysUsual : shade == Shade::kHot ? kWaysHot : kWaysPoisoned;
    return {canonical(its.r * of_square.r), canonical(its.g * of_square.g), canonical(its.b * of_square.b), canonical(its.a * of_square.a)};
}

Vector2 square_place(const MinimapData& map, const MinimapSquare& square) {
    return {canonical(kMapSquare.x * static_cast<float>(square.m_column)), canonical(static_cast<float>(map.m_rows - square.m_row - 1) * kMapSquare.y)};
}

Vector2 in_the_middle(const Vector2& of_square, const Vector2& size) {
    return {canonical(of_square.x - canonical(canonical(size.x - kMapSquare.x) * 0.5f)), canonical(of_square.y - canonical(canonical(size.y - kMapSquare.y) * 0.5f))};
}

Vector2 sign_place(const MinimapData& map, const MinimapSquare& square, const MinimapSign& sign, const Vector2& size) {
    const float aside = canonical(kMapSquare.x * 0.3f);
    Vector2 shift{0, 0};
    if (sign.m_is & MinimapSign::kElevator) {
        const bool goes_down = sign.m_is & MinimapSign::kDoorOnRight, is_long = sign.m_placed_as == kLong;
        shift = {is_long ? aside : 0, goes_down ? kMapSquare.y : is_long ? -kLongElevatorSize.y : -kMapSquare.y};
    } else if (const std::string_view kind = text_of(sign.m_kind); kind.find("door") != kind.npos) {
        shift.x = kind.find("left") != kind.npos ? aside : kind.find("right") != kind.npos ? -aside : 0;
    }
    const Vector2 at{canonical(kMapSquare.x * static_cast<float>(square.m_column) + shift.x), canonical(static_cast<float>(map.m_rows - square.m_row - 1) * kMapSquare.y + shift.y)};
    return in_the_middle(at, size);
}

Color sign_color(const MinimapSquare& square, const MinimapSign& sign, const Color& of_square) {
    for (const MinimapSign& each : square.m_signs) {
        if (!each.m_has_picture) break;
        if (&each == &sign) return of_square;
    }
    const float bright = sign.m_is_dim ? 0.5f : 1.0f;
    return {bright, bright, bright, 1};
}

Color her_mark_color(float seconds) {
    constexpr Color kFaint{1, 1, 1, 2}, kFull{1, 1, 1, 0.1f};   // @ 0x00797ED0, 0x00797EE0
    const float to = ease(there_and_back(canonical(seconds * 1.5f)));
    if (to >= 1) return kFull;
    if (to < 0) return kFaint;
    const float from = canonical(1 - to);
    const auto mix = [&](float a, float b) { return canonical(canonical(a * from) + canonical(b * to)); };
    return {mix(kFaint.r, kFull.r), mix(kFaint.g, kFull.g), mix(kFaint.b, kFull.b), mix(kFaint.a, kFull.a)};
}

Vector2 her_mark_place(const MinimapData& map, int32_t column, int32_t row) {
    return {canonical(kMapSquare.x * static_cast<float>(column) - kMapSquare.x), canonical(kMapSquare.y * static_cast<float>(map.m_rows - row - 1) - kMapSquare.y)};
}

Vector2 pulse_place(const Minimap& map) {
    const int32_t column = map.m_pulse_stays ? map.m_pulse_column : map.her_column(), row = map.m_pulse_stays ? map.m_pulse_row : map.her_row();
    return {canonical(canonical(kMapSquare.x * static_cast<float>(column)) - 0.125f), canonical(canonical(kMapSquare.y * static_cast<float>(map.m_shown->m_data.m_rows - row - 1)) - 0.166666f)};   // @ 0x00755E70
}

float flash_share(float seconds) {
    const float at = canonical(seconds * 1.5f);
    return canonical(at - std::floor(at));
}

// From 0x00797E70 to 0x00797E80, from 0x00797E90 to 0x00797EA0, or from 0x00797EB0 to 0x00797EC0
Color flash_color(float seconds, Flash of) {
    const float other = of == Flash::kSeal ? 1.0f : 0.5f, fades = canonical(1 - flash_share(seconds));
    return of == Flash::kMetroid ? Color{1, other, other, fades} : Color{other, 1, other, fades};
}

Vector2 flash_size(float seconds) {
    constexpr float kSmall = 0.3f, kLarge = 0.7f, kSteps = 20, kStep = 0.05f;             // @ 0x00755E80, 0x00755E88
    const float rest = canonical(flash_share(seconds) - 1), to = canonical(1 + canonical(canonical(rest * rest) * rest));   // the curve 0x001B2734
    const float scale = to >= 1 ? kLarge : canonical(canonical(kSmall * canonical(1 - to)) + canonical(kLarge * to));
    const float whole = canonical(std::floor(canonical(scale * kSteps)) * kStep);
    return {canonical(0.125f * whole), canonical(0.166666f * whole)};
}

Vector2 flash_place(const Vector2& of_sign, const Vector2& size) {
    return {canonical(canonical(of_sign.x + 0.0125f) - canonical(size.x * 0.5f)), canonical(canonical(of_sign.y + 0.016666f) - canonical(size.y * 0.5f))};   // @ 0x00755E90
}

Color pin_color(uint8_t kind) {
    switch (kind) {                                          // @ 0x00794C14 to 0x00794C54
        case 0x81: return {1, 0.33f, 0.33f, 1};
        case 0x82: return {0.25f, 0.9f, 0.25f, 1};
        case 0x84: return {1, 1, 0.33f, 1};
        case 0x88: return {0.5f, 0.75f, 1, 1};
        case 0x90: return {0.33f, 0.33f, 1, 1};
        default: return {1, 1, 1, 1};
    }
}

Vector2 pin_place(const MinimapData& map, int32_t column, int32_t row) {
    return {canonical(static_cast<float>(column) * kMapSquare.x), canonical(canonical(static_cast<float>(map.m_rows - row - 1) * kMapSquare.y) - 0.020833f)};
}

std::vector<std::pair<const MinimapSquare*, const MinimapSign*>> glowing_signs(const MinimapScenario& map) {
    static const StringId kSphere("itemsphere"), kOther("itemspherehspec");
    const auto is_one = [](const StringId& name) { return name == kSphere || name == kOther; };
    std::vector<std::pair<const MinimapSquare*, const MinimapSign*>> all;
    for (const MinimapSquare& square : map.m_data.m_squares)
        for (const MinimapSign& sign : square.m_signs)
            if (all.size() < 4 && sign.m_has_picture && sign.m_is_shown && is_one(StringId(sign.m_kind.c_str())) && is_one(sign.m_shows)) all.emplace_back(&square, &sign);
    return all;
}

std::vector<MapPicture> map_pictures(const Minimap& map, float seconds) {
    static const StringId kNoWays("secret0000"), kHerMark("playericon"), kFlash("DNAHighlight"), kGlow("itemsphereicon");
    std::vector<MapPicture> layers[4];
    if (!map.m_shown) return {};
    MinimapScenario& its = *map.m_shown;
    const SpriteItem* const no_ways = item_of(kNoWays);
    const auto look_of = [&](const MinimapCell& cell) {      // the last of its lights is what the original leaves it with
        const auto its_light = std::find_if(its.m_lit.rbegin(), its.m_lit.rend(), [&](const LitSquare& each) { return each.m_cell == &cell; });
        return its_light == its.m_lit.rend() ? LitSquare{} : *its_light;
    };
    for (int32_t row = 0; row < its.m_data.m_rows; ++row)
        for (int32_t column = 0; column < its.m_data.m_columns; ++column) {
            const MinimapCell& cell = *its.cell(column, row);
            const LitSquare look = look_of(cell);
            const Vector2 part = square_part(map, cell, look.m_is_steady), place{canonical(kMapSquare.x * static_cast<float>(column)), canonical(kMapSquare.y * static_cast<float>(its.m_data.m_rows - row - 1))};
            layers[0].push_back({place, kMapSquare, {part.x, part.y, kPart, kPartDown, 0}, square_color(cell, look.m_progress, look.m_is_steady)});
        }
    for (const MinimapSquare& square : its.m_data.m_squares) {
        const MinimapCell* const cell = its.cell(square.m_column, square.m_row);
        if (!cell || cell->m_square != &square) continue;
        const LitSquare look = look_of(*cell);
        const Color color = square_color(*cell, look.m_progress, look.m_is_steady);
        for (const MinimapSign& sign : square.m_signs) {
            if (!sign.m_has_picture || !sign.m_is_shown) continue;
            const SpriteItem *const shows = item_of(sign.m_shows), *const first = item_of(sign.m_placed_as);
            if (!shows) continue;
            const Vector2 place = sign_place(its.m_data, square, sign, first ? size_of(*first) : kMapSquare);
            layers[sign.m_layer + 2].push_back({place, sign.m_picture == kLong ? kLongElevatorSize : size_of(*shows), *shows->m_frames.begin(), sign_color(square, sign, color), false, false, false, &sign});
        }
        if (!(square.m_walls >> 4)) continue;
        const SpriteItem* const ways = item_of(name_of_ways(square.m_ways));
        if (ways && !is_unseen(*cell))
            layers[1].push_back({in_the_middle(square_place(its.m_data, square), no_ways ? size_of(*no_ways) : kMapSquare), kWaysSize, *ways->m_frames.begin(), ways_color(map, *cell, color)});
    }
    static const StringId kPin(kPinPicture);
    if (const SpriteItem* const pin = item_of(kPin))
        for (size_t i = 0; i < MinimapScenario::kPins; ++i)
            if (its.m_pin_kinds[i] >= 0x80) layers[3].push_back({pin_place(its.m_data, its.m_pin_columns[i], its.m_pin_rows[i]), kPinSize, *pin->m_frames.begin(), pin_color(its.m_pin_kinds[i])});
    static const StringId kHusk("husk");
    const MinimapSign* const flashing = map.flashing_sign();
    const Vector2 about = flashing ? sign_place(its.m_data, *map.m_flashing, *flashing, size_of_sign(flashing->m_placed_as)) : Vector2{0, 0};
    if (const SpriteItem* const husk = flashing && !map.m_flash_is_seal ? item_of(kHusk) : nullptr) layers[3].push_back({about, kHuskSize, *husk->m_frames.begin()});
    static const StringId kMetroid("Metroid_A");
    const MinimapSign* const marked = map.m_mark_flashes_for >= 0 ? map.m_marked : nullptr;
    const Vector2 at_mark = marked ? sign_place(its.m_data, *map.m_marked_in, *marked, size_of_sign(marked->m_placed_as)) : Vector2{0, 0};
    if (const SpriteItem* const metroid = marked ? item_of(kMetroid) : nullptr) layers[3].push_back({at_mark, kHuskSize, *metroid->m_frames.begin()});
    if (const SpriteItem* const glow = item_of(kGlow))
        for (const auto& [square, sign] : glowing_signs(its)) {
            const Vector2 at = sign_place(its.m_data, *square, *sign, size_of_sign(sign->m_placed_as));
            layers[3].push_back({{canonical(at.x + kGlowFromSign.x), canonical(at.y + kGlowFromSign.y)}, kHerMarkSize, *glow->m_frames.begin(), {1, 1, 1, 1}, false, false, false, sign});
        }
    if (map.her_column() >= 0 && map.her_row() >= 0)
        if (const SpriteItem* const mark = item_of(kHerMark)) {
            Color color = her_mark_color(seconds);
            color.a = std::clamp(color.a, 0.0f, 1.0f);
            layers[3].push_back({her_mark_place(its.m_data, map.her_column(), map.her_row()), kHerMarkSize, *mark->m_frames.begin(), color, true});
        }
    const auto flash = [&](const Vector2& at, float seconds_of_it, Flash of) {
        const SpriteItem* const picture = item_of(kFlash);
        const Vector2 size = flash_size(seconds_of_it);
        if (picture) layers[3].push_back({flash_place(at, size), size, *picture->m_frames.begin(), flash_color(seconds_of_it, of), false, true});
    };
    if (flashing) flash(about, map.m_flashes_for, map.m_flash_is_seal ? Flash::kSeal : Flash::kHusk);
    if (marked) flash(at_mark, map.m_mark_flashes_for, Flash::kMetroid);
    if (const float alpha = map.pulse_alpha(); alpha > 0) layers[3].push_back({.m_place = pulse_place(map), .m_size = kPulseSize, .m_color = {1, 1, 1, alpha}, .m_is_plain = true});
    std::vector<MapPicture> all;
    for (const auto& layer : layers) all.insert(all.end(), layer.begin(), layer.end());
    return all;
}

}  // namespace msr::game
