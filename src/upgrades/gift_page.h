// Ours: the page behind the pause menu's second button, where the original has amiibo's. It lists the gift bags that wait, says what each does, and uses them. docs/gift-bags.md, "The page".
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "game/input/input_source.h"
#include "upgrades/gift_bags.h"
#include "upgrades/held_way.h"
#include "upgrades/panel.h"

namespace msr {

class GiftPage {
public:
    explicit GiftPage(GiftBags& bags);
    ~GiftPage();
    GiftPage(const GiftPage&) = delete;
    GiftPage& operator=(const GiftPage&) = delete;

    // Once a step. `cancelled`: the button that goes back in a menu.
    void step(const game::PadSample& pad, bool cancelled);
    bool is_open() const { return is_open_; }         // the game stands still
    const std::vector<Gift>& kinds() const { return kinds_; }   // those that are listed
    size_t chosen() const { return chosen_; }
    std::string says() const;                         // the name of the line at the bottom: "use", "sure" while it asks, or why it can't be used
    const std::string& did() const { return did_; }   // the name of what is said of the bag that was used with the last press, in place of what the chosen one does: "opened", "marked", "in_file"; empty: nothing
    bool menu_changed();                              // since the last time that this was asked: the menu behind the page has to be drawn once more
    void draw(gfx::Renderer& renderer, const ViewRect& view, int height) const;

private:
    void open();
    void list();

    GiftBags& bags_;
    bool is_open_ = false, is_asked_for_ = false;
    bool menu_changed_ = false;
    bool asks_ = false;                               // whether the chosen one is to be used
    std::string did_;
    std::vector<Gift> kinds_;
    std::array<bool, kGifts> new_{};                  // not looked at before this time
    size_t chosen_ = 0;
    uint32_t held_before_ = 0;
    HeldWay way_;
};

// What is said there, in the player's language: "title", "none", "use", "sure", "full", "not_now", "none_left", "is_marked", "put_in", "opened", "marked", "in_file", and for each kind its name in the save and the same with "_does". Not set: nothing.
extern std::function<std::u16string(const std::string&)> g_gift_words;

extern const GiftPage* g_gift_page;   // the one of the game that runs, or null

}  // namespace msr
