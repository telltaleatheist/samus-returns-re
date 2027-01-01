// What the setup menu shows besides the controls: our settings on its pages. docs/config.md, "The setup menu".
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "platform/settings/settings.h"
#include "platform/text/strings.h"

namespace msr {

struct SetupMenu {
    std::string dump;                     // the one in use
    std::string report_url;
    std::function<void()> choose_dump;    // the program closes and asks for another
    std::function<bool()> reset;          // the settings to their defaults, in the file, and at once those that can be changed in play; the controls are the page's
    struct Choice {
        std::string label;
        std::vector<std::string> names;
        std::function<int()> current;             // -1: none of them
        std::function<std::string(int)> choose;   // what the menu says of it, or nothing
    };
    std::vector<Choice> display;          // 5 at most, of 8 names each
};

// `view` is read and changed by them; `keep` is called after each change, `fill_screen` for the whole screen (false: the system refuses) and `draw_finer` for the sharpness; these two count at once.
std::vector<SetupMenu::Choice> display_choices(const Strings& strings, ViewSettings& view, std::function<void()> keep, std::function<bool(bool on)> fill_screen,
                                                std::function<void(int times)> draw_finer);

}  // namespace msr
