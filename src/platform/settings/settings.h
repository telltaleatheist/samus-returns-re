// The player's one settings file, settings.toml. docs/config.md, "Settings".
#pragma once
#include <string>
#include <vector>

#include "platform/input/controls.h"
#include "platform/text/strings.h"

namespace msr {

struct Settings {
    std::string dump;   // [game] dump: the player's dump, "" when none is chosen
    int language = 1;   // [game] language, by the number the 3DS has for it: 1 is English
    ControlSettings controls;   // [keyboard] and [gamepad]
    bool vsync = true;          // [video] vsync: each picture waits for the screen's refresh
};

// Reads the file, writing the commented default one first when there is none. What is wrong in it goes to `problems`,
// and each setting it doesn't give, or gives wrongly, keeps its default. `path` is UTF-8.
Settings load_settings(const std::string& path, std::vector<Message>* problems);

// Changes [game] dump in the file and leaves every other line and comment as it is. False when the file can't be read
// or written; it is then as it was.
bool remember_dump(const std::string& path, const std::string& dump);

}  // namespace msr
