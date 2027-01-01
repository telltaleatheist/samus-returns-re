// Draws what the game's settings say, in pictures of our own: the top screen, the bottom screen, and any other the game draws in.
// docs/renderer.md.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "platform/gfx/draw_rules.h"
#include "platform/gfx/draw_settings.h"
#include "platform/gfx/graphics_card.h"

namespace msr::gfx {

struct RefusedTexture {
    uint32_t width, height;   // of the first size that can't be read; the others are halves
    uint8_t format;
    bool is_known_format;     // then it is the size
    auto operator<=>(const RefusedTexture&) const = default;
};

class SettingsRenderer : public Renderer {
public:
    // The console's sizes, its pictures lying on their sides.
    static constexpr int kAcross = 240, kTopLength = 400, kBottomLength = 320;

    explicit SettingsRenderer(GraphicsCard* card) : card_(card) {}
    ~SettingsRenderer() override;   // before the card goes: it lets go of the textures that it made there
    SettingsRenderer(const SettingsRenderer&) = delete;
    SettingsRenderer& operator=(const SettingsRenderer&) = delete;

    // Every draw goes there, or each screen's to its own.
    void draw_in(GraphicsCard::Picture picture) { top_ = touch_ = picture; }
    void draw_in(GraphicsCard::Picture top, GraphicsCard::Picture touch) { top_ = top, touch_ = touch; }
    // The pictures have so many pixels for each of the console's points, across and down, and so have the copies that the draws read. A touch screen that is seen through goes by its own picture.
    void draw_finer(int times) { times_ = times; }
    // The touch screen's picture keeps how much each pixel hides, for one who puts it over something: its colors are then multiplied by that. It may also have more pixels than the console's.
    void see_through_touch(bool on) { sees_through_ = on; }
    void draw(const DrawSettings& settings, const Draw& draw) override;
    void clear(const ScreenClear& what) override;
    bool copy_picture(const PictureCopy& what) override;

    // A texture whose texels are at this address is that picture, for the effects that read what was drawn. -1: no longer.
    void read_as_picture(const void* texels, GraphicsCard::Picture picture);
    // The same for a texture of the card's, which stays whose it is.
    void read_as_texture(const void* texels, GraphicsCard::Texture texture);
    // The same for one that is finer than what it stands for: whatever the draw says, it is read smoothly, and in the one of its sizes that fits.
    void read_as_finer(const void* texels, GraphicsCard::Texture texture, int sizes);
    // The texture's bytes changed, or are gone.
    void texture_changed(const void* texels) override;

    // How many draws were left out for each Missing. One draw may count for several.
    const std::array<uint64_t, size_t(Missing::kCount)>& left_out() const { return left_out_; }
    // Told once for each size and format of a texture that can't be read, at the first draw that is left out for it.
    std::function<void(const RefusedTexture& texture)> on_refused_texture;
    // The vertex programs asked for that have none of ours, by name, and how many draws were left out for each.
    const std::map<std::string, uint64_t>& unknown_programs() const { return unknown_programs_; }
    // Draws that reached the picture, and draws left out for any reason.
    uint64_t drawn() const { return drawn_; }
    uint64_t refused() const { return refused_; }
    // Draws that the graphics card refused; its problem() has the last one's reason.
    uint64_t failed() const { return failed_; }

private:
    using Key = std::tuple<const void*, uint8_t, uint16_t, uint16_t, uint8_t>;   // texels, format, width, height, last size

    void tell_refused(const DrawSettings& settings);
    bool find_source(const TextureUnit& unit, GraphicsCard::Source* out);

    GraphicsCard* card_;
    GraphicsCard::Picture top_ = -1, touch_ = -1;
    std::map<Key, GraphicsCard::Texture> textures_;
    struct Copy {
        GraphicsCard::Picture picture;
        int width, height;   // in points
        int times;           // so many pixels for each
    };
    bool copy_smaller(const Copy& from, const Copy& to);
    std::map<const void*, GraphicsCard::Picture> pictures_;
    std::map<const void*, Copy> copies_;
    std::vector<Copy> between_;   // on the way from a finer picture to one of its copies
    struct Lent {
        GraphicsCard::Texture texture;
        int finer_sizes = 0;   // 0: it is read as the draw says
    };
    std::map<const void*, Lent> lent_;
    std::array<uint64_t, size_t(Missing::kCount)> left_out_ = {};
    std::map<std::string, uint64_t> unknown_programs_;
    std::set<RefusedTexture> refused_textures_;
    Program program_ = Program::kNone;
    bool sees_through_ = false;
    int times_ = 1;
    uint64_t failed_ = 0, drawn_ = 0, refused_ = 0;
};

}  // namespace msr::gfx
