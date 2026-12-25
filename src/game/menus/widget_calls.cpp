// A widget's functions by name. docs/menus.md, "Properties and calls by name".
#include <cmath>

#include "crt/arm_float.h"
#include "game/menus/display_container.h"
#include "game/menus/effects.h"
#include "game/menus/menu_calls.h"

namespace msr::game {

using crt::canonical;

bool CallArguments::are(std::string_view letters) const {
    if (values.size() != letters.size()) return false;
    for (size_t i = 0; i < letters.size(); ++i)
        if ("bfso"[values[i].index()] != letters[i]) return false;
    return true;
}

namespace {

Box box_of(const Look& it) {
    const Vector2 smallest = it.place_of_edge(Edge::kNear, Edge::kNear);
    return {smallest, {canonical(smallest.x + it.m_size.x * it.m_scale.x), canonical(smallest.y + it.m_size.y * it.m_scale.y)}};
}

}  // namespace

CallAnswer CDisplayObject::move_to(const Look& to, float seconds, uint16_t curve, uint32_t what, Edge across) {
    move().start(seconds, to, curve, what, across, Edge::kNear);
    list_for_redraw();
    return NoAnswer{};
}

// A name it knows with values of other types does nothing and has no answer, like a name it doesn't know.
CallAnswer CDisplayObject::call(uint32_t name, const CallArguments* arguments) {
    const auto wants = [&](const char* letters) { return !arguments || arguments->are(letters); };
    const auto given = [&](size_t i) { return arguments->number(i); };
    const char* letters = nullptr;
    switch (name) {
        case "ForceRedrawNoUpdate"_name:
        case "ForceRedraw"_name:
        case "ApplyAutosize"_name:
        case "GetAABB"_name:
        case "CalculateGlobalAABB"_name: letters = ""; break;
        case "IsCenterInAABB"_name:
        case "SetColor"_name: letters = "ffff"; break;
        case "SetState"_name: letters = "sb"; break;
        case "SetEnabled"_name:
        case "ResetCurrentState"_name:
        case "CleanSortKeyOverride"_name: letters = "b"; break;
        case "InterpolatePosTo"_name: letters = "fff"; break;
        case "ScrollUp"_name:
        case "InterpolateAngTo"_name: letters = "ff"; break;
        case "Shake"_name: letters = "sff"; break;
        case "SetEventHandler"_name: letters = "ss"; break;
        case "SetSortKeyOverride"_name: letters = "fb"; break;
        default: return NoAnswer{};
    }
    if (!wants(letters)) return NoAnswer{};
    if (!arguments) return WhatIsOnTop{};
    switch (name) {
        case "ForceRedrawNoUpdate"_name: redraw(); break;
        case "ForceRedraw"_name:
            step(0);
            redraw();
            break;
        case "ApplyAutosize"_name:
            on_stage();
            fit_size();
            break;
        // The point it looks at isn't the center: it goes half the size back from the origin, not forward.
        case "IsCenterInAABB"_name: {
            const Placement& now = on_stage();
            const Vector2 origin = now.origin_in({1, 1});
            const Vector2 at{canonical(origin.x - now.m_size.x * now.m_scale.x * 0.5f), canonical(origin.y - now.m_size.y * now.m_scale.y * 0.5f)};
            return at.x >= given(0) && at.x <= given(2) && at.y >= given(1) && at.y <= given(3);
        }
        case "SetColor"_name: set_color({given(0), given(1), given(2), given(3)}); break;
        case "SetState"_name: set_state(String(arguments->text(0)), true, arguments->yes(1)); break;
        case "SetEnabled"_name: set_enabled(arguments->yes(0)); break;
        case "InterpolatePosTo"_name: {
            Look to = m_own;
            to.m_across = to.m_down = Edge::kNear;
            to.m_position = {given(0), given(1)};
            return move_to(to, given(2), MoveEffect::kSlowingDown, kPlaceChanged, Edge::kNear);
        }
        case "ScrollUp"_name: {
            Look to = m_own;
            to.m_position.y = given(0);
            return move_to(to, given(1), MoveEffect::kStraight, kPlaceChanged, Edge::kNear);
        }
        case "InterpolateAngTo"_name: {
            Look to = m_own;
            to.m_angle = given(0);
            return move_to(to, given(1), MoveEffect::kSlowingDown, kAngleChanged, Edge::kMiddle);
        }
        case "Shake"_name: shake(String(arguments->text(0)), given(1), given(2)); break;
        case "ResetCurrentState"_name: break;   // starts the state it is in anew; no widget has states
        case "SetEventHandler"_name:
            add_handler(event_called(arguments->text(0)), script_handler(arguments->text(1)), nullptr,
                        uint32_t(EventPhase::kAtWidget) | uint32_t(EventPhase::kGoingUp));
            break;
        case "SetSortKeyOverride"_name: set_order(crt::to_s32(given(0) + 0.5f), arguments->yes(1)); break;
        case "CleanSortKeyOverride"_name: set_order(INT32_MAX, arguments->yes(0)); break;
        case "GetAABB"_name: return box_of(m_own);
        case "CalculateGlobalAABB"_name: return box_of(on_stage());
    }
    return NoAnswer{};
}

CallAnswer CDisplayObjectContainer::call(uint32_t name, const CallArguments* arguments) {
    const auto is = [&](uint32_t wanted, const char* letters) { return name == wanted && (!arguments || arguments->are(letters)); };
    const auto widget = [](CDisplayObject* found) { return found ? CallAnswer(found) : CallAnswer(NoAnswer{}); };
    if (is("AddChild"_name, "o")) {
        if (!arguments) return WhatIsOnTop{};
        CDisplayObject* const child = arguments->widget(0);
        if (child) add(*child);
        return child != nullptr;   // also when a child had that name already, and nothing was added
    }
    if (is("DestroyChildrenWithoutPreffix"_name, "s")) {
        if (!arguments) return WhatIsOnTop{};
        delete_children_but(String(arguments->text(0)));
        return true;
    }
    if (is("DestroyChildren"_name, "")) {
        if (!arguments) return WhatIsOnTop{};
        delete_children();
        return true;
    }
    if (is("GetNumChildren"_name, "")) {
        if (!arguments) return WhatIsOnTop{};
        return static_cast<int32_t>(m_children.m_count);
    }
    if (is("LogChildren"_name, "")) {   // goes through the children and does nothing with them
        if (!arguments) return WhatIsOnTop{};
        return NoAnswer{};
    }
    if (is("FindChild"_name, "s")) return arguments ? widget(child(StringId(arguments->text(0)))) : WhatIsOnTop{};
    if (is("FindDescendant"_name, "s")) return arguments ? widget(find(String(arguments->text(0)))) : WhatIsOnTop{};
    return CDisplayObject::call(name, arguments);
}

}  // namespace msr::game
