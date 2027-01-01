// Ours: the letters that the game writes are as sharp as the window is, by a finer picture of its fonts' texture in that one's place. docs/texts.md, "Sharp letters".
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "game/graphics/texture_units.h"

namespace msr {

// The window that shows them.
struct LettersWindow {
    std::function<int()> times;                                              // how fine they are to be: so many pixels for each of the 3DS's, across and down
    std::function<std::vector<uint8_t>(const game::Texture& texture)> read;   // as RGBA by rows from the top. Empty: it can't be read
    std::function<bool(const void* texels, const uint8_t* rgba, int width, int height, int sizes)> lend;   // GameWindow::lend_letters
};

class SharpLetters {
 public:
    // `at_once`: the picture is waited for, so that the same step always shows the same. Otherwise it is drawn on a thread, and the game's own letters are seen until it is done.
    SharpLetters(LettersWindow window, bool at_once) : window_(std::move(window)), at_once_(at_once) {}
    ~SharpLetters();
    SharpLetters(const SharpLetters&) = delete;
    SharpLetters& operator=(const SharpLetters&) = delete;

    void step();   // once for each picture, while the fonts are there

 private:
    struct Wanted {
        const void* texels = nullptr;
        size_t letters = 0;   // in all fonts
        int times = 0;
        bool operator==(const Wanted&) const = default;
    };
    struct Drawn {
        int width = 0, height = 0, sizes = 0;
        std::vector<uint8_t> rgba;
        std::atomic<bool> is_done = false, stop = false;
    };
    Wanted wanted() const;
    void begin();
    void stop();
    void take();

    LettersWindow window_;
    bool at_once_;
    Wanted asked_;
    const void* lent_ = nullptr;
    std::unique_ptr<Drawn> drawn_;   // the thread's
    std::thread thread_;
};

}  // namespace msr
