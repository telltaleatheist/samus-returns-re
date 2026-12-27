// The player's one settings file, settings.toml. docs/config.md, "Settings".
#pragma once
#include <string>
#include <vector>

#include "platform/input/controls.h"
#include "platform/text/strings.h"

namespace msr {

// Where the window with a message that teaches the player something stands, in whole percents. The original's place as it is here.
struct MessagePlace {
    int across = 0, down = 0;   // moved from there, by parts of the view
    int size = 100;             // of its own size
};

// The map over the game's view, ours: a small one while playing, and the whole one on the map's button. In whole percents; docs/config.md has the bounds.
struct MapSettings {
    bool small = true;                            // the small one is there
    int small_width = 22, small_height = 24;      // of the view
    int small_across = 2, small_down = 3;         // from its right and upper edges
    int small_zoom = 80;                          // of the squares as large as on the 3DS
    int small_ground = 55;                        // how much its background hides
    int whole_width = 92, whole_height = 90;
    int whole_zoom = 160;                         // the largest that it gets to fill its place
    int whole_ground = 88;
};

struct Settings {
    std::string dump;   // [game] dump: the player's dump, "" when none is chosen
    int language = 1;   // [game] language, by the number the 3DS has for it: 1 is English
    ControlSettings controls;   // [keyboard] and [gamepad]
    bool vsync = true;          // [video] vsync: each picture waits for the screen's refresh
    MessagePlace messages;      // [messages]
    MapSettings map;            // [map]
};

// Reads the file, writing the commented default one first when there is none. What is wrong in it goes to `problems`,
// and each setting it doesn't give, or gives wrongly, keeps its default. `path` is UTF-8.
Settings load_settings(const std::string& path, std::vector<Message>* problems);

// Changes [game] dump in the file and leaves every other line and comment as it is. False when the file can't be read
// or written; it is then as it was.
bool remember_dump(const std::string& path, const std::string& dump);

}  // namespace msr
