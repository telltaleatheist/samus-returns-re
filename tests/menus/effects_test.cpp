// A fourth effect on one widget, which the original writes over the pointer to the widget's parent (docs/fixes.md).
#include <cstdio>

#include "game/menus/display_container.h"
#include "game/menus/effects.h"

using namespace msr;
using namespace msr::game;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}
}  // namespace

int main() {
    CDisplayObjectContainer parent;
    CDisplayObject widget;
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
    parent.remove(widget);
    widget.take_apart();
    check(widget.m_effect_count == 0, "taken apart, none is left");
    if (!failed) std::printf("effects: ok\n");
    return failed != 0;
}
