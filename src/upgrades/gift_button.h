// Ours: what the pause menu's second button shows while gift bags are won: a bag in place of amiibo's sign, how many wait, and a soft pulse while one of them is new. docs/gift-bags.md, "The button".
#pragma once
#include <cstdint>

#include "game/menus/label.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"
#include "upgrades/gift_bags.h"

namespace msr::game {
class CIngameMenu;
}

namespace msr {

class GiftButton {
public:
    explicit GiftButton(const GiftBags& bags);
    ~GiftButton();
    GiftButton(const GiftButton&) = delete;
    GiftButton& operator=(const GiftButton&) = delete;

    const game::CSprite* sign() const { return sign_.get(); }    // null until the menu is opened with bags
    const game::CLabel* number() const { return number_.get(); }
    bool is_pulsing() const { return is_new_; }
    float pulse() const;                                         // how much of its other color the sign has, from 0 to 1

private:
    void dress(game::CIngameMenu& menu);
    void make(game::CDisplayObjectContainer& in, const game::Placement& like);

    const GiftBags& bags_;
    game::PartRef<game::CSprite> sign_;
    game::PartRef<game::CLabel> number_;
    bool is_new_ = false;
    uint32_t steps_ = 0;                                         // since the button is there, by which it pulses
};

extern const GiftButton* g_gift_button;   // the one of the game that runs, or null

}  // namespace msr
