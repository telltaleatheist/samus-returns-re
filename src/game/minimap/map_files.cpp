#include "game/minimap/map_files.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>

#include "crt/arm_float.h"
#include "game/data/file_reader.h"
#include "game/file/devices.h"

namespace msr::game {

namespace {

constexpr size_t kHeader = 8;                        // its letters and a version, which nobody looks at
constexpr int32_t kLongestSide = 256;                // a square's column and row have a byte each

// Where a level's own squares and signs lie on a map that it shares.
struct Shift {
    Vector2 offset;
    int32_t column, row;
};

// @ 0x001CA010. A name that isn't here leaves what is there.
void nudge(const StringId& level, Vector2& by) {
    struct Nudge {
        const char* level;
        Vector2 by;
    };
    static constexpr Nudge kNudges[] = {{"s028_area2c", {-600, 0}}, {"s033_area3b", {700, 0}}, {"s036_area3c", {700, 0}}, {"s050_area5", {100, 800}}, {"s065_area6b", {0, 800}}, {"s067_area6c", {0, 800}}};
    for (const Nudge& each : kNudges)
        if (level == StringId(each.level)) by = each.by;
}

// Inline at 0x001CDED4 and 0x001CE8B8
uint32_t what_it_is(const MinimapSign& sign) {
    const std::string_view kind = sign.m_kind.c_str(), entity = sign.m_entity.c_str();
    const auto has = [](std::string_view text, std::string_view part) { return text.find(part) != text.npos; };
    if (kind == "elevator") return MinimapSign::kElevator;
    if (has(kind, "door")) {
        const uint32_t closed = has(entity, "Shield") ? MinimapSign::kDoorWithShield : has(kind, "charge") ? MinimapSign::kDoorForCharge : 0;
        return MinimapSign::kDoor | closed | (kind[kind.size() - 2] == 'f' ? 0 : MinimapSign::kDoorOnRight);   // "left" or "right"
    }
    if (kind == "itemsphere" || kind == "itemspherehspec") return MinimapSign::kItemSphere;
    if (has(kind, "item_") || kind == "itemenabled" || kind == "itemenabledheat") return MinimapSign::kItem;
    if (kind == "teleporter") return MinimapSign::kTeleporter;
    if (kind == "Metroid_A") return MinimapSign::kMetroid;
    if (kind == "systemmechdna") return MinimapSign::kSeal;
    return 0;
}

Vector2 two(data::FileReader& from) {
    const auto x = from.take<float>(), y = from.take<float>();
    return {x, y};
}
Vector2 moved(const Vector2& place, const Shift& by, const Vector2& square) { return {place.x + by.offset.x * square.x, place.y + by.offset.y * square.y}; }

// A level's squares, added to the map's. The first level gives the map its edges, too. @ 0x001CD974 and, for a further one, 0x001CE270
bool read_level(data::Bytes bytes, const StringId& level, const Shift* shift, MinimapData& map) {
    data::FileReader from(bytes);
    from.skip(kHeader);
    const std::string name = from.text();
    map.m_name = StringId((shift ? std::string(map.m_name.c_str()) + "|" + name : name).c_str());
    map.m_square_size = two(from);
    from.skip(8);                                    // how many columns and rows this level has
    const Vector2 low = two(from), high = two(from);
    if (!shift) map.m_low = low, map.m_high = high;
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        MinimapSquare square;
        const auto column = from.take<int32_t>(), row = from.take<int32_t>();
        square.m_column = static_cast<uint8_t>(column + (shift ? shift->column : 0));
        square.m_row = static_cast<uint8_t>(row + (shift ? shift->row : 0));
        square.m_low = two(from), square.m_high = two(from);
        if (shift) square.m_low = moved(square.m_low, *shift, map.m_square_size), square.m_high = moved(square.m_high, *shift, map.m_square_size);
        square.m_walls = static_cast<uint8_t>(std::min(from.take<uint32_t>(), 255u));
        square.m_looks = static_cast<uint8_t>(std::min(from.take<uint32_t>(), 255u));
        const auto signs = from.take<int32_t>();
        for (int32_t j = 0; j < signs && from.good(); ++j) {
            MinimapSign& sign = square.m_signs.emplace_back();
            sign.m_entity.set(from.text());
            sign.m_text = StringId(from.text());
            sign.m_kind.set(from.text());
            sign.m2C = from.take<int32_t>();
            sign.m_place = from.take<Vector3>();
            sign.m_level = level;
            sign.m_is = what_it_is(sign);
        }
        map.m_squares.push_back(std::move(square));
    }
    return from.good();
}

}  // namespace

uint32_t MinimapData::number_of(const StringId& level) const {
    for (uint32_t i = 0; i < kLevels; ++i)
        if (m_levels[i] == level) return i;
    return 0;
}

bool MinimapData::has(const StringId& level) const { return std::ranges::find(m_levels, level) != m_levels.end(); }

const MinimapSquare* MinimapData::square(int32_t column, int32_t row) const {
    for (const MinimapSquare& each : m_squares)
        if (each.m_column == column && each.m_row == row) return &each;
    return nullptr;
}

bool MinimapData::holds(const MinimapSquare& square, const Vector2& from_low) const {
    return crt::le_or_nan(square.m_low.x - m_low.x, from_low.x) && crt::le_or_nan(square.m_low.y - m_low.y, from_low.y) && crt::ge_or_nan(square.m_high.x - m_low.x, from_low.x) &&
           crt::ge_or_nan(square.m_high.y - m_low.y, from_low.y);
}

bool MinimapData::holds(int32_t column, int32_t row, const Vector2& from_low) const {
    const MinimapSquare* const its = square(column, row);
    return its && holds(*its, from_low);
}

void MinimapData::find(const Vector2& place, uint32_t level, const MinimapSquare* last, int32_t last_column, int32_t last_row, int32_t& column, int32_t& row) const {
    const Vector2 from_low{place.x - m_low.x, place.y - m_low.y};
    column = last_column, row = last_row;
    if (last && holds(*last, from_low)) return;
    const Vector2& nudged = m_nudges[level];
    const int32_t x = crt::to_s32((from_low.x + nudged.x) / m_square_size.x), y = crt::to_s32((from_low.y + nudged.y) / m_square_size.y);
    // 0x001EC334 has the eight around it.
    static constexpr struct {
        int32_t x, y;
    } kTried[] = {{0, 0}, {1, 0}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& by : kTried) {
        const auto beside = [](int32_t from, int32_t step) { return static_cast<int32_t>(static_cast<uint32_t>(from) + static_cast<uint32_t>(step)); };
        if (!holds(beside(x, by.x), beside(y, by.y), from_low)) continue;
        column = beside(x, by.x), row = beside(y, by.y);
        return;
    }
}

std::vector<MinimapData> read_minimaps(const char* group, const OpenFile& open) {
    const std::string folder = std::string("gui/minimaps/") + group;
    std::vector<MinimapData> all;
    const file::FilePtr list = open((folder + ".bmsmd").c_str());
    if (!list) return all;
    data::FileReader from(list->bytes());
    from.skip(kHeader);
    const auto groups = from.take<int32_t>();
    for (int32_t i = 0; i < groups && from.good(); ++i) {
        from.text();                                 // its name
        const auto maps = from.take<int32_t>();
        for (int32_t j = 0; j < maps && from.good(); ++j) {
            MinimapData map;
            bool is_whole = true;
            const auto add = [&](uint32_t number, const Shift* shift, const char* level) {
                const StringId name(level);
                if (number >= MinimapData::kLevels) return void(is_whole = false);   // FIX (A)
                map.m_levels[number] = name;
                nudge(name, map.m_nudges[number]);
                if (shift) map.m_offsets[number] = shift->offset;
                const file::FilePtr file = is_whole ? open((folder + "/" + level + ".bmsmsd").c_str()) : nullptr;
                is_whole = file && read_level(file->bytes(), name, shift, map);
            };
            const std::string first = from.text();
            map.m44 = from.take<int32_t>(), map.m48 = from.take<int32_t>();
            map.m_offsets[0] = two(from);
            from.skip(20);                           // of these five the third is how many squares there are
            map.m_columns = from.take<int32_t>() + 1, map.m_rows = from.take<int32_t>() + 1;
            add(0, nullptr, first.c_str());
            const auto further = from.take<int32_t>();
            for (int32_t k = 0; k < further && from.good(); ++k) {
                const std::string level = from.text();
                Shift shift;
                shift.offset = two(from);
                shift.column = from.take<int32_t>(), shift.row = from.take<int32_t>();
                add(static_cast<uint32_t>(k) + 1, &shift, level.c_str());
            }
            const auto fits = [](int32_t side) { return side >= 0 && side <= kLongestSide; };
            if (is_whole && from.good() && fits(map.m_columns) && fits(map.m_rows)) all.push_back(std::move(map));
        }
    }
    return all;
}

}  // namespace msr::game
