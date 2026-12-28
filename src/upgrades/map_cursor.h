// Ours: the cursor on the whole map, and the small list by which the player's pins are placed, changed and removed there. docs/map-view.md, "The cursor and the pins".
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "game/input/input_source.h"
#include "game/minimap/minimap.h"
#include "upgrades/panel.h"

namespace msr {

// Squares of a map's grid, the last ones with it.
struct MapSquares {
    int32_t left, right, bottom, top;    // columns, and rows from below
};

class MapCursor {
public:
    struct Row {
        enum class Does { kPin, kRemove, kRemoveAll, kYes, kNo };
        Does does;
        uint8_t kind = 0;                // of a pin
        bool can_be = true;              // otherwise it is dark, and passed over
    };

    explicit MapCursor(int squares_a_second) : squares_a_second_(squares_a_second) {}

    // On her square if it is among them, otherwise in their middle. What is held as it opens moves and answers nothing until it is let go.
    void open(const MapSquares& known, const game::PadSample& pad);
    // Once a step. False: B asks to leave the map; with the list open it only closes that.
    bool step(const MapSquares& known, const game::PadSample& pad, bool cancelled);
    int32_t column() const { return column_; }
    int32_t row() const { return row_; }
    const std::vector<Row>& list() const { return list_; }   // empty: it isn't open
    size_t chosen() const { return chosen_; }
    bool asks() const { return asks_; }                      // whether all are to go, with yes and no
    bool has_choice() const;                                 // A would open the list
    std::u16string signs() const;                            // what the legend calls the signs in its square. One that isn't in the legend, an elevator's for one, isn't named

    // The frame around the square, whose upper left corner is there, and the list beside it, above `bottom` if it is low enough. `row_height`: of the list, in pixels.
    void draw(gfx::Renderer& renderer, const ViewRect& at, float x, float y, float square, float bottom, float row_height, float light, const game::Texture& map_texture, int height) const;
    // What lies under it by the legend's words, and what the buttons do.
    void draw_words(gfx::Renderer& renderer, const ViewRect& at, float strip, int height) const;

private:
    std::vector<Row> rows() const;
    void choose(const Row& row);
    void move_in_list(int way);

    int squares_a_second_;
    int32_t column_ = 0, row_ = 0;
    std::vector<Row> list_;
    size_t chosen_ = 0;
    bool asks_ = false;
    uint8_t last_kind_ = game::MinimapScenario::kPinKinds[0];
    uint32_t held_before_ = 0;
    int across_before_ = 0, up_before_ = 0;
    bool waits_ = false;                 // for the direction that was held as it opened to be let go
    float to_next_ = 0;                  // steps until it moves on, while one is held
};

// Its words, in the player's language: "help" with the buttons' names, "remove", and a pin's name by its number, "pin.1" to "pin.5". Not set: nothing is said.
extern std::function<std::u16string(const std::string&)> g_map_words;

}  // namespace msr
