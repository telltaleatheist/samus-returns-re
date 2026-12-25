// What the original writes over other pointers or reads after freeing it (docs/fixes.md): a fourth and fifth effect on one
// widget, and a picture taken off its sheet while a sprite shows it.
#include <cstdio>

#include "game/menus/display_container.h"
#include "game/menus/effects.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"

using namespace msr;
using namespace msr::game;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}
}  // namespace

int main() {
    MenuManager menus;   // which the widgets ask to be drawn anew
    g_menus = &menus;
    CDisplayObjectContainer parent;
    CSprite widget;
    parent.start();
    widget.start();
    widget.m_name = StringId("Widget");
    parent.add(widget);
    Effect* const made[] = {&widget.blink(), &widget.fade(), &widget.move()};
    widget.shake(String("s"), 1, 1);
    check(widget.m_parent == &parent, "the parent stays");
    check(widget.m_effect_count == 4, "all four are there");
    check(widget.effect(BlinkEffect::kName) == made[0] && widget.effect(FadeEffect::kName) == made[1] &&
              widget.effect(MoveEffect::kName) == made[2],
          "the first three stay");
    auto* const shake = static_cast<ShakeEffect*>(widget.effect(ShakeEffect::kName));
    check(shake && !shake->is_over(), "the fourth is found by its name");
    widget.shake(String("s"), 2, 1);
    check(widget.m_effect_count == 4 && widget.effect(ShakeEffect::kName) == shake, "started anew, it is the same one");
    widget.step(0.25f);
    check(shake && shake->m_time == 0.25f, "the fourth is stepped with the others");
    FramesEffect& frames = widget.frames();
    check(widget.m_effect_count == 5 && widget.m_parent == &parent && !widget.m_states, "the fifth has a place too");
    check(&widget.frames() == &frames, "the fifth is found by its name");

    NamedValues whole;
    SpriteSheets& sheets = sprite_sheets();
    sheets.add_sheet(String("sheet"), 64, 32);
    SpriteItem* const picture = sheets.add_item(String("sheet"), String("picture"), whole);
    picture->set_frame(1, whole);
    widget.set_property("SpriteSheetItem"_name, String("picture"));
    check(widget.m_picture == picture && picture->m_sprites == 1, "the sprite has the picture");
    sheets.remove_item(String("sheet"), String("picture"), false);
    check(!sheets.item(String("picture")) && widget.m_picture == picture && picture->m_frames.size() == 2, "off its sheet, it stays for the sprite");
    widget.let_go();
    check(!widget.m_picture && !*widget.m_texture.c_str(), "the sprite lets go");

    parent.remove(widget);
    widget.take_apart();
    check(widget.m_effect_count == 0, "taken apart, none is left");
    if (!failed) std::printf("effects: ok\n");
    return failed != 0;
}
