// Ours: the new HUD's letters, out of a font file's bytes, each made at the size in pixels that it is drawn at, as a text first asks for it. docs/new-hud.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

#include "game/text/more_letters.h"

namespace msr::hud {

// Two .ttf files, and who draws a letter that they lack, if anyone does.
struct FontFiles {
    std::vector<uint8_t> bold, medium;
    std::function<bool(char16_t which, const text::LetterLike& like, text::DrawnLetter* out)> more{};
};

enum class Weight { kBold, kMedium };

struct Letter {
    int x = 0, y = 0, width = 0, height = 0;   // in the sheet, in pixels
    int left = 0, top = 0;                     // from where the pen is on the line
    float advance = 0;
};

class Letters {
public:
    explicit Letters(FontFiles files);
    ~Letters();
    Letters(const Letters&) = delete;
    Letters& operator=(const Letters&) = delete;

    bool is_ready() const;                                   // both files are fonts
    bool has(char32_t which) const;                          // both fonts have it, or `more` draws it
    int size_for(Weight weight, float capital) const;        // at which a capital letter is that high, in pixels
    // One that the font lacks is its empty box.
    const Letter& letter(Weight weight, int size, char32_t which);
    float kerning(Weight weight, int size, char32_t a, char32_t b) const;
    // Before a picture: when the sheet was full, or has sizes from before this one, it begins anew.
    void begin_picture(int height);

    // One sheet with all of them, white with how much each pixel is covered as its alpha. Its first corner is a white spot, for what has no letter.
    static constexpr float kSpot = 2;                        // the spot's middle, across and down
    const uint8_t* pixels() const { return sheet_.data(); }
    int width() const { return side_; }
    int height() const { return side_; }
    uint64_t serial() const { return serial_; }              // another when something was added

private:
    void clear(int side);
    bool find_room(int width, int height, int* x, int* y);

    struct Font;
    bool is_in_fonts(char32_t which) const;
    bool draw_more(const Font& font, int size, char32_t which, text::DrawnLetter* out) const;
    void keep(Letter& its, int width, int height, const std::vector<uint8_t>& covered);
    std::unique_ptr<Font> fonts_[2];
    std::function<bool(char16_t, const text::LetterLike&, text::DrawnLetter*)> more_;
    mutable std::map<char32_t, bool> has_more_;              // those that were asked for and aren't in the fonts
    std::map<std::tuple<Weight, int, char32_t>, Letter> made_;
    std::vector<uint8_t> sheet_;
    int side_ = 0, row_y_ = 0, row_height_ = 0, row_x_ = 0, picture_height_ = 0;
    bool is_full_ = false;
    uint64_t serial_ = 0;
};

}  // namespace msr::hud
