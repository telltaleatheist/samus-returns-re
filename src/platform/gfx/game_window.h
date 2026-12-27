// The game's two screens in one picture, and that picture in a window. docs/renderer.md, "The window".
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "platform/gfx/graphics_card.h"
#include "platform/gfx/settings_renderer.h"

namespace msr::gfx {

// Where the screens are in the picture that the window shows, in the console's points. The picture's proportions are kept in any window.
struct ScreenLayout {
    int width = 400, height = 480;
    Rect top = {0, 0, 400, 240};
    Rect touch = {40, 240, 320, 240};
};

class GameWindow {
public:
    // `shown` false: no window, only the picture. Null when the graphics card or the window can't be had, and `why` says so.
    static std::unique_ptr<GameWindow> open(bool shown, bool vsync, const char* title, std::string* why, const ScreenLayout& layout = {});
    ~GameWindow();
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;

    SettingsRenderer& renderer() { return *renderer_; }   // what the game draws with
    // Asked each time the screens have been put together: draws over them. Where the top one lies, and the picture's height, in pixels.
    std::function<void(Renderer& renderer, const Rect& top, int height)> draw_over;
    // Shows what the game drew last. True when it waited for the screen's refresh; false without `vsync`, or when nothing was shown.
    bool show();
    // The picture gets as many pixels as it takes in a window of that size. `show` asks for its own.
    void fit(int width, int height);
    // The same picture, read back.
    bool read(Image* out);
    const std::string& problem() const { return card_->problem(); }

private:
    GameWindow() = default;
    bool put_together();

    ScreenLayout first_;    // as it was asked for
    ScreenLayout layout_;   // and in the picture's pixels now
    SDL_Window* window_ = nullptr;
    bool vsync_ = false;
    std::unique_ptr<GraphicsCard> card_;
    std::unique_ptr<SettingsRenderer> renderer_, together_;
    GraphicsCard::Picture top_ = -1, touch_ = -1, whole_ = -1;
};

}  // namespace msr::gfx
