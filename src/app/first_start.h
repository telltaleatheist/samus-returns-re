// The page that asks for the player's own copy of the game, in the game's window, before any file of the game is open: so it has the setup kit's letters and
// colors. docs/config.md, "The first start".
#pragma once
#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>

#include "platform/gfx/game_window.h"
#include "platform/input/pc_input.h"
#include "platform/text/strings.h"

namespace msr {

class FirstStart {
public:
    // Takes the file at that path (UTF-8) as the player's copy, or says why not.
    using Take = std::function<bool(const std::string& path, Message* why)>;

    // The controller's button that works the page's: its name, empty when none plays, and SDL's number.
    struct PadButton {
        std::string name;
        int button = -1;
    };

    // `across` by `high` are the proportions of the picture that the window shows (gfx::ScreenLayout). `window` is what the system's file window belongs to.
    FirstStart(const Strings& strings, int across, int high, SDL_Window* window, Take take, std::function<PadButton()> pad_button = {});
    ~FirstStart();

    void refuse(const Message& why);   // what the page says about a file. One that can't be read (dump.no_file) can be tried again
    void handle_event(const SDL_Event& event);
    // Takes what was chosen, and draws the page again if it is another now. The window's size in pixels, and how many of them a point of the mouse's has.
    void step(int width, int height, float density);
    bool is_done() const { return m_done; }
    const gfx::WindowPicture& picture() const { return m_picture; }
    SDL_FRect button() const { return m_buttons[0]; }      // in the window's pixels: it never moves
    SDL_FRect try_again() const { return m_buttons[1]; }   // empty when it isn't there

    struct Words {
        std::string heading, problem, body, button, try_again, drop, pad;
    };
    Words words() const;   // what stands on it now

private:
    struct Drawing;
    struct Answer;
    void press(int button);
    void open_file_window();
    void take(const std::string& path);
    void draw();

    const Strings& m_strings;
    const int m_across, m_high;
    SDL_Window* const m_window;
    const Take m_take;
    std::unique_ptr<Drawing> m_drawing;
    std::shared_ptr<Answer> m_answer;   // the file window's, which may answer on another thread, and after the page is gone
    const std::function<PadButton()> m_pad_button;
    gfx::WindowPicture m_picture;
    std::string m_problem;
    std::string m_again;        // the file that can be tried again
    PadButton m_pad;
    SDL_FRect m_buttons[2] = {};   // one to choose a file, one to try again
    int m_lit = 0, m_held = -1;    // which of them; -1: none
    int m_width = 0, m_height = 0;
    float m_density = 1;
    bool m_done = false, m_changed = true;
};

// Shows the page until a file is taken: true. False when the window was closed.
bool ask_for_copy(FirstStart& page, gfx::GameWindow& window, PcInput& input);

}  // namespace msr
