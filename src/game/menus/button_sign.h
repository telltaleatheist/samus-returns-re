// The player's own button in place of a picture of the 3DS's: another picture of the same sheet, or a short text. FIX (A), docs/menus.md, "Buttons".
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/string.h"
#include "game/menus/placement.h"

namespace msr::game {

class SpriteItem;

// What a sprite has beside its picture when that is a button's.
class ButtonSign {
 public:
    virtual ~ButtonSign() = default;
    virtual void read() = 0;                      // which button the player has for it, as the controls are now
    virtual bool is_text() const = 0;             // it stands where the picture was
    virtual SpriteItem* other_picture() const = 0;   // to show in place of the sprite's; null: its own
    virtual void show(const Placement& now, int32_t order) = 0;   // the text, if it is one
    virtual void hide() = 0;
};

// Null for a picture of anything else, and while nobody has told the buttons' signs (text::g_button_sign).
std::unique_ptr<ButtonSign> button_sign(const String& picture);

}  // namespace msr::game
