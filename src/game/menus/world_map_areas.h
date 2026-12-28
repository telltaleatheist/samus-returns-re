// The nine areas of the map of the whole world, which the pause menu and an elevator's ride show. docs/menus.md, "An elevator's ride"
#pragma once
#include <array>

#include "game/base/string_id.h"
#include "game/menus/placement.h"

namespace msr::game {

struct WorldMapArea {
    const char* m_name;        // the first of its levels, and its sprite
    const char* m_levels;      // all of them, the name of the section where the game keeps things of it
    const char* m_picture;
    const char* m_text;        // its name's
    Vector2 m_samus;           // where she is shown on it
    Color m_colors[10];        // as a large button's; the last four for the marks of its teleporters
    int32_t m_items;           // how many there are to be found in it. In 0x00485FD0
};

// @ 0x00794D24 and on; the names in 0x0045648C
extern const std::array<WorldMapArea, 9> kWorldMapAreas;

const WorldMapArea* world_map_area(const StringId& first_level);   // null for one that isn't there
bool is_known(const WorldMapArea& area);             // she has been there
bool is_second_surface_known();                      // the first level as it is at the game's end
void keep_as_known(const StringId& map, const StringId& first_level);   // the area of that map. In 0x00150980

}  // namespace msr::game
