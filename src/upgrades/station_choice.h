// Ours: the choice of a Teleport Station on the whole map, by buttons, in the place of the lower screen's map to touch. docs/map-view.md, "The choice of a Teleport Station".
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "game/base/string_id.h"
#include "game/input/input_source.h"
#include "game/world/entity.h"

namespace msr {

class StationChoice {
public:
    struct Station {
        std::string name, level;
        StringId map;                     // the first level that has the map with it
        size_t area = 0;                  // of kWorldMapAreas
        int32_t column = 0, row = 0;      // on that map
    };

    ~StationChoice() { close(); }
    // Once a step, before the game's next frame. It opens when a station asks, and closes as the player has chosen or goes back.
    void step(const game::PadSample& pad);
    bool is_open() const { return is_open_; }
    const std::vector<Station>& stations() const { return stations_; }   // those that she can go to
    const Station& chosen() const { return stations_[at_]; }

private:
    void open(game::CEntity& from, const game::PadSample& pad);
    void close();                   // the map is that of her level again
    void show_map() const;          // of the chosen one's area

    std::vector<Station> stations_;
    size_t at_ = 0;
    game::EntityHandle from_;
    bool is_open_ = false;
    uint32_t held_before_ = 0;
    int way_before_ = 0;
    int32_t her_column_ = 0, her_row_ = 0;   // on the map of her level, while another is shown
};

// What says which button does what, in the player's language. Not set: nothing is said.
extern std::function<std::u16string()> g_station_choice_help;

}  // namespace msr
