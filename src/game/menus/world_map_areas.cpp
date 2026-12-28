#include "game/menus/world_map_areas.h"

#include <algorithm>
#include <string>

#include "game/base/string_id.h"
#include "game/engine/game_object.h"

namespace msr::game {

namespace {

constexpr Color grey(float light) { return {light, light, light, 1}; }

// `off` is also how one looks that comes back from having been chosen.
constexpr WorldMapArea area(const char* name, const char* levels, const char* picture, const char* text, const Vector2& samus, const Color& off, const Color& on, const Color& faint, int32_t items) {
    return {name, levels, picture, text, samus, {off, off, off, on, faint, {4, 4, 4, 1}, grey(0.75f), grey(1), grey(0.9f), grey(2)}, items};
}

}  // namespace

const std::array<WorldMapArea, 9> kWorldMapAreas = {{
    area("s000_surface", "s000_surface", "Surface_Normal", "#GUI_AREA_SURFACE", {0.41875f, 0}, {1.5f, 1.5f, 0, 1}, {3.375f, 3.375f, 3, 1}, {2.75f, 2.75f, 2, 1}, 14),
    area("s010_area1", "s010_area1", "Area01_Normal", "#GUI_AREA_AREA_1", {0.765625f, 0.104166f}, {0, 1.25f, 1, 1}, {3, 3.3125f, 3.25f, 1}, {2, 2.625f, 2.5f, 1}, 14),
    area("s020_area2", "s020_area2|s025_area2b|s028_area2c", "Area02_Normal", "#GUI_AREA_AREA_2", {0.496875f, 0.220833f}, {1.5f, 0.25f, 0.2f, 1}, {3.375f, 3.0625f, 3.05f, 1}, {2.75f, 2.125f, 2.1f, 1}, 18),
    area("s030_area3", "s030_area3|s033_area3b|s036_area3c", "Area03_Normal", "#GUI_AREA_AREA_3", {0.821875f, 0.254166f}, {1.5f, 0.75f, 0, 1}, {3.375f, 3.1875f, 3, 1}, {2.75f, 2.375f, 2, 1}, 21),
    area("s040_area4", "s040_area4|s050_area5", "Area04-05_Normal", "#GUI_AREA_AREA_4", {0.721875f, 0.4375f}, {0.6f, 0.5f, 1.8f, 1}, {3.15f, 3.125f, 3.45f, 1}, {2.3f, 2.25f, 2.9f, 1}, 21),
    area("s060_area6", "s060_area6|s065_area6b|s067_area6c", "Area06_Normal", "#GUI_AREA_AREA_5", {0.475f, 0.466666f}, {0.25f, 1, 0.5f, 1}, {3.0625f, 3.25f, 3.125f, 1}, {2.125f, 2.5f, 2.25f, 1}, 23),
    area("s070_area7", "s070_area7", "Area07-08_Normal", "#GUI_AREA_AREA_6", {0.446875f, 0.629166f}, {0.82f, 0.22f, 1, 1}, {3.205f, 3.055f, 3.25f, 1}, {2.41f, 2.11f, 2.5f, 1}, 12),
    area("s090_area9", "s090_area9", "Area09_Normal", "#GUI_AREA_AREA_7", {0.215625f, 0.5375f}, {0.25f, 1, 1.5f, 1}, {3.0625f, 3.25f, 3.375f, 1}, {2.125f, 2.5f, 2.75f, 1}, 13),
    area("s100_area10", "s100_area10", "Area10_Normal", "#GUI_AREA_AREA_8", {0.075f, 0.3f}, {1.5f, 0.25f, 0.75f, 1}, {3.375f, 3.0625f, 3.1875f, 1}, {2.75f, 2.125f, 2.375f, 1}, 14),
}};

namespace {

bool is_kept(const char* section, const std::string& name) {
    bool is_there = false;
    return g_game && g_game->m_board.get(StringId(section).hash(), StringId((name + "_discovered").c_str()), &is_there) && is_there;
}

}  // namespace

const WorldMapArea* world_map_area(const StringId& first_level) {
    const auto found = std::ranges::find_if(kWorldMapAreas, [&](const WorldMapArea& area) { return first_level == StringId(area.m_name); });
    return found == kWorldMapAreas.end() ? nullptr : &*found;
}

bool is_known(const WorldMapArea& area) { return is_kept(area.m_levels, area.m_name); }
bool is_second_surface_known() { return is_kept("s000_surface", "s110_surfaceb"); }

void keep_as_known(const StringId& map, const StringId& first_level) {
    if (g_game) g_game->m_board.set(map.hash(), StringId((std::string(first_level.c_str()) + "_discovered").c_str()), true);
}

}  // namespace msr::game
