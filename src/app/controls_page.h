// The setup kit's menu over the game, with our list of controls, and what it shows as the program starts. docs/config.md, "The setup menu".
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "app/over_game.h"
#include "app/setup_menu.h"
#include "platform/input/pc_input.h"
#include "platform/text/strings.h"

namespace msr {

// What the menu is for, and how `gamepad` opens it by the settings in `file`, if there is one. The kit shows it under the keys as the program starts.
std::string splash_line(const std::string& file, SDL_Gamepad* gamepad, const Strings& strings);

class ControlsPage final : public OverGame {
public:
    // `folder` has the settings file `file`, which the page reads and writes; `input` gets the game's events, and what was set up.
    // It opens by itself at the first step when no gamepad that SDL knows is there and the file has no keys, and once for each gamepad that SDL doesn't know.
    // Opened for want of a gamepad, it closes as one that SDL knows is connected.
    // Once it is closed the file has the keys, and a table for each of those that were there.
    // Without `menu` there is only the page for the controls, and nothing shows at the start: for a run that is counted in steps.
    ControlsPage(SDL_Window* window, const std::string& folder, const std::string& file, const Strings& strings, PcInput& input, const SetupMenu* menu = nullptr);
    ~ControlsPage() override;

    void handle_event(const SDL_Event& event) override;
    void step() override;
    bool holds_game() const override;
    void draw(gfx::GameWindow& window) override;
    void open() override;
    bool took_new_controls() override;

    static std::string keys();   // that open it, in words

private:
    void open_by_itself();
    void closed();

    struct Kit;
    std::string m_file;   // with its folder
    PcInput& m_input;
    std::map<std::string, std::string> m_asked;   // the unknown gamepads that it has opened for: SDL's GUID, and the name
    bool m_keyboard_asked = false, m_looked = false;
    bool m_waits_for_gamepad = false;   // it opened by itself, as there was none
    std::unique_ptr<Kit> m_kit;
    gfx::WindowPicture m_picture;
    bool m_took_new = false;
};

}  // namespace msr
