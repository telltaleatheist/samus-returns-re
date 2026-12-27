// The map of the lower screen as its files have it: which levels share a map, its squares, and the signs in them. docs/minimap.md.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::file { class File; }

namespace msr::game {

// What a square shows besides its walls: an elevator, a door, an item, ...
struct MinimapSign {
    static constexpr uint32_t k3dsSize = 0x5C;
    // For an elevator kDoorOnRight says that it goes down.
    enum : uint32_t { kItem = 1, kItemSphere = 2, kElevator = 4, kDoorWithShield = 8, kDoorForCharge = 0x10, kDoor = 0x20, kDoorOnRight = 0x40, kTeleporter = 0x80, kMetroid = 0x100, kSeal = 0x200 };

    // +0x00 not kept, 4 bytes: its map
    String m_entity;                      // +0x04, whose sign it is
    String m_kind;                        // +0x18
    int32_t m2C = 0;                      // +0x2C
    Vector3 m_place{0, 0, 0};             // +0x30, in the level
    StringId m_level;                     // +0x3C
    uint32_t m_is = 0;                    // +0x40, by its kind
    StringId m_text;                      // +0x44
    StringId m_picture;                   // +0x48, by its kind and what is beside it. Without one, and for a husk, nothing of it is drawn as the others are
    // +0x4C not kept, 8 bytes: where on the screen, worked out once
    int32_t m_layer = 0;                  // +0x54, elevators -1, doors 0, all else 1
    // ours alone: what the original has in its picture on the screen (+0x58), and only for the map that is there
    StringId m_placed_as;                 // ours alone: its first picture, by whose size it was placed; a door's changes later
    StringId m_shows;                     // ours alone: what is drawn now
    bool m_is_shown = false;              // ours alone: whether it is
    bool m_is_dim = false;                // ours alone: half as bright
    bool m_has_picture = false;           // ours alone: whether it had one as the map was shown
};

struct MinimapSquare {
    static constexpr uint32_t k3dsSize = 0x1C;
    Vector2 m_low{0, 0};                  // +0x00, where it lies in the level
    Vector2 m_high{0, 0};                 // +0x08
    // +0x10 not kept, 4 bytes: its picture for the ways in the upper half of m_walls
    std::vector<MinimapSign> m_signs;     // +0x14
    uint8_t m_walls = 0;                  // +0x18, bits: docs/minimap.md, "Walls"
    uint8_t m_column = 0;                 // +0x19
    uint8_t m_row = 0;                    // +0x1A
    uint8_t m_looks = 1;                  // +0x1B, which picture: 1 usual, 2 hot, 4 and 8 poisoned
    uint8_t m_ways = 0;                   // ours alone: which of them are drawn as open, 8 to the right, 4 to the left, 2 down, 1 up

    bool has_a(uint32_t kind) const { return std::ranges::any_of(m_signs, [kind](const MinimapSign& sign) { return sign.m_is & kind; }); }
};

// One map. Up to three levels share it.
struct MinimapData {
    static constexpr uint32_t k3dsSize = 0xA4;
    static constexpr size_t kLevels = 3;

    // +0x00 not kept, 4 bytes: its group, "samus"
    StringId m_name;                      // +0x04, its levels' names with "|" between: the section of the blackboards that it is kept in
    std::array<StringId, kLevels> m_levels;         // +0x08
    std::array<Vector2, kLevels> m_offsets{};       // +0x14, where a level lies on the map, in squares
    std::array<Vector2, kLevels> m_nudges{};        // +0x2C, added to a place before its square is worked out
    int32_t m44 = 0;                      // +0x44
    int32_t m48 = 0;                      // +0x48
    Vector2 m_low{0, 0};                  // +0x54
    Vector2 m_high{0, 0};                 // +0x5C
    Vector2 m_square_size{0, 0};          // +0x64
    int32_t m_columns = 0;                // +0x6C
    int32_t m_rows = 0;                   // +0x70
    std::vector<MinimapSquare> m_squares; // +0x74
    // +0x8C not kept, 24 bytes: the signs of items, which their bit tells

    // The number of the level among its own; 0 for one that isn't there. @ 0x0018E0E8
    uint32_t number_of(const StringId& level) const;
    bool has(const StringId& level) const;
    // The first with that column and row, or null. @ 0x005CB934
    const MinimapSquare* square(int32_t column, int32_t row) const;
    // The column and row of a place on the map, for the level of that number. In the last square or on its edge she stays in it. One where there is no square belongs to
    // a square next to it that reaches there, and without such a one to the last column and row. @ 0x001D8C18
    void find(const Vector2& place, uint32_t level, const MinimapSquare* last, int32_t last_column, int32_t last_row, int32_t& column, int32_t& row) const;

 private:
    bool holds(const MinimapSquare& square, const Vector2& from_low) const;
    bool holds(int32_t column, int32_t row, const Vector2& from_low) const;   // @ 0x001FB954
};

using OpenFile = std::function<std::unique_ptr<file::File>(const char* path)>;

// All maps that belong to a group of levels ("c10_samus"). A map with a file that is missing isn't among them; FIX (A): so with one that is damaged. @ 0x001AE714
std::vector<MinimapData> read_minimaps(const char* group, const OpenFile& open);

}  // namespace msr::game
