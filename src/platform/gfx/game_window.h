// The game's two screens in one picture, and that picture in a window. docs/renderer.md, "The window".
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "platform/gfx/full_screen.h"
#include "platform/gfx/graphics_card.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/gfx/slow_card.h"

namespace msr::gfx {

// Where the screens are in the picture that the window shows, in the console's points. The picture's proportions are kept in any window.
struct ScreenLayout {
    int width = 400, height = 480;
    Rect top = {0, 0, 400, 240};
    Rect touch = {40, 240, 320, 240};
    // The touch screen has no place of its own: `draw_over` puts parts of it where it likes (draw_touch). It is seen through where the game draws nothing on it, and is as sharp as the picture.
    bool touch_lies_over = false;
};

// The top screen fills the picture.
inline constexpr ScreenLayout kOneView = {400, 240, {0, 0, 400, 240}, {}, true};
// And is so many points longer at each side than on the 3DS (game/graphics/beside_view.h).
constexpr ScreenLayout wide_view(int beside) { return {400 + 2 * beside, 240, {0, 0, 400 + 2 * beside, 240}, {}, true}; }

// A picture of ours as large as the window, in rows from the top: RGBA, its colors not multiplied by its alpha. `serial` is another when the picture is.
struct WindowPicture {
    const uint8_t* pixels = nullptr;
    int width = 0, height = 0, pitch = 0;
    uint64_t serial = 0;
};

// A finer picture of one of the game's textures, all its sizes one after the other, each half the one before.
struct FinerTexture {
    const uint8_t* rgba = nullptr;
    int width = 0, height = 0, sizes = 1;
};

class GameWindow {
public:
    // `shown` false: no window, only the picture. `full_screen`: it opens over the whole screen. Null when the graphics card or the window can't be had, and `why` says so.
    static std::unique_ptr<GameWindow> open(bool shown, bool vsync, const char* title, std::string* why, const ScreenLayout& layout = {}, bool full_screen = false);
    ~GameWindow();
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;

    SettingsRenderer& renderer() { return *renderer_; }   // what the game draws with
    // For the game's draws and for those that put the screens together. SettingsRenderer::on_refused_texture
    void on_refused_texture(const std::function<void(const RefusedTexture& texture)>& told) { renderer_->on_refused_texture = together_->on_refused_texture = told; }
    // GraphicsCard::on_late_way
    void on_late_way(const std::function<void(const Way& way)>& told) { card_->on_late_way = told; }
    // Asked each time the screens have been put together: draws over them. Where the top one lies, and the picture's height, in pixels.
    std::function<void(Renderer& renderer, const Rect& top, int height)> draw_over;
    // For `draw_over`: that part of the touch screen, in the console's points, over what is there, at `to` in the picture's pixels, and how much of it is seen, 0 to 1.
    void draw_touch(const Rect& part, const Rect& to, float seen = 1);
    // For `draw_over`: the part of it that lies over the game's picture, which is in the window's middle.
    void draw_picture(const WindowPicture& picture);
    // For `draw_over`: the picture as a texture for the draws there, its rows from the top, sent to the card only as its serial changes. What their TextureUnit has as `texels`; null: it can't be had.
    const void* keep_texture(const WindowPicture& picture);
    // Wherever the game or `draw_over` reads the texture at `texels`, that one is read from now on. Without `rgba` its own again. False: the card has no room for it, and the one before stays.
    bool lend_letters(const void* texels, const FinerTexture& finer);
    // How fine such a texture is to be for the window: so many pixels for each of the console's points, 1 to kMostTimes.
    int letter_times() const;
    SDL_Window* window() const { return window_; }   // null when none is shown
    FullScreen* full_screen() { return full_screen_ ? &*full_screen_ : nullptr; }   // the same
    bool handle_event(const SDL_Event& event) { return full_screen_ && full_screen_->handle_event(event); }   // each one, before anything else has it. True: nothing else is to
    void show();   // what the game drew last. With `vsync` it may wait for the screen's refresh
    // Of the screen the window is on. 0 without `vsync` or a window.
    double refreshes_a_second() const;
    // The game's screens have so many pixels for each of the console's points, across and down. If 0, as many as it takes to fill the window: up to kMostAtFirst, up to
    // kMostTimes once the card is seen to have the time, and fewer for good once it falls behind. 1 until it is told, as on the console.
    void draw_finer(int times);
    // Where the game is drawn finer than on the console: GraphicsCard::draw_with_own_programs. Not until it is told.
    void draw_with_own_programs(bool on);
    void on_no_own_program(const std::function<void(const std::string& why)>& told) { card_->on_no_own_program = told; }
    std::function<void(int times)> on_less_fine;   // told how fine it is from then on
    std::function<void(int times)> on_finer;       // and this when it is finer
    static constexpr int kMostAtFirst = 4, kMostTimes = 9;   // what 0 comes to: 960 rows, and the 2160 of a 4K screen (docs/renderer.md, "How sharp")
    int times() const { return times_; }   // now
    // The picture gets as many pixels as it takes in a window of that size. `show` asks for its own.
    void fit(int width, int height);
    // The same picture, read back.
    bool read(Image* out);
    const std::string& problem() const { return card_->problem(); }

private:
    GameWindow() = default;
    bool put_together();
    bool fit_touch();
    int filling_times() const;   // the fewest that fill the window
    void fit_screens();
    void spare_slow_card();
    void use_fast_card();

    ScreenLayout first_;    // as it was asked for
    ScreenLayout layout_;   // and in the picture's pixels now
    SDL_Window* window_ = nullptr;
    std::optional<FullScreen> full_screen_;
    bool vsync_ = false;
    int wanted_times_ = 1, times_ = 1, most_times_ = kMostAtFirst;
    bool wants_own_programs_ = false;
    SlowCard slow_card_;
    SpareTime spare_time_;
    bool was_slow_ = false;   // so it never gets finer again
    std::unique_ptr<GraphicsCard> card_;
    std::unique_ptr<SettingsRenderer> renderer_, together_;
    GraphicsCard::Picture top_ = -1, touch_ = -1, whole_ = -1;
    struct Kept {
        GraphicsCard::Texture texture = -1;
        uint64_t serial = 0;
    };
    bool keep(const WindowPicture& picture, Kept* in);
    Kept over_, lent_;   // draw_picture's, keep_texture's
    GraphicsCard::Texture letters_ = -1;   // lend_letters'
};

}  // namespace msr::gfx
