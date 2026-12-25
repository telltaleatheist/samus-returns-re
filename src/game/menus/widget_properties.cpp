// A widget's values by name. docs/menus.md, "Properties and calls by name".
#include <string>

#include "crt/arm_float.h"
#include "game/menus/display_container.h"
#include "game/menus/effects.h"
#include "game/menus/menu_calls.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

using crt::canonical;

void CDisplayObject::v58() {}    // @ 0x004A80CC
void CDisplayObject::v100() {}   // @ 0x004A7FCC

void CDisplayObject::set_up(const StringId& name, NamedValues* values) {
    if (m_is_set_up) take_apart();
    m_is_set_up = true;
    m_parent = nullptr;
    m_name = name;
    start();
    if (values) set_properties(*values);
    v100();
    v18();
}

void CDisplayObject::set_properties(NamedValues& values) {
    bool any = false;
    for (const NamedValues::Entry& entry : values.entries()) any |= values.hand_over(entry, *this);
    if (any) v58();
}

bool CDisplayObject::set_property(uint32_t name, bool value) {
    switch (name) {
        case "Enabled"_name: set_enabled(value); return true;
        case "Visible"_name: set_visible(value); return true;
        case "Focusable"_name: set_focusable(value); return true;
        case "DragDropEnabled"_name: m_can_be_dragged = value; return true;
        case "Autosize"_name: set_autosize(value); return true;
        default: return false;
    }
}

bool CDisplayObject::set_property(uint32_t name, int32_t value) {
    if (name != "FocusIdx"_name) return false;
    set_focus_number(value);
    return true;
}

// The place's other number and edge stay as they are. A depth, an angle and a part of the color have the widget drawn anew
// even if they are the same as before.
bool CDisplayObject::set_property(uint32_t name, float value) {
    Placement& own = m_own;
    const auto across = [&](Edge edge) { set_position({value, own.m_position.y}, edge, own.m_down); };
    const auto down = [&](Edge edge) { set_position({own.m_position.x, value}, own.m_across, edge); };
    const auto put = [&](float& place, uint32_t change) {
        place = value;
        changed(change);
    };
    const auto put_in_effect = [&](float& place) {
        place = value;
        needs_redraw();
    };
    switch (name) {
        case "X"_name: across(Edge::kOrigin); return true;
        case "LeftX"_name: across(Edge::kNear); return true;
        case "RightX"_name: across(Edge::kFar); return true;
        case "CenterX"_name: across(Edge::kMiddle); return true;
        case "Y"_name: down(Edge::kOrigin); return true;
        case "TopY"_name: down(Edge::kNear); return true;
        case "BottomY"_name: down(Edge::kFar); return true;
        case "CenterY"_name: down(Edge::kMiddle); return true;
        case "Depth"_name: put(own.m_depth, kDepthChanged); return true;
        case "ScaleX"_name: set_scale({value, own.m_scale.y}); return true;
        case "ScaleY"_name: set_scale({own.m_scale.x, value}); return true;
        case "Angle"_name: put(own.m_angle, kAngleChanged); return true;
        case "ColorR"_name: put(own.m_color.r, kColorChanged); return true;
        case "ColorG"_name: put(own.m_color.g, kColorChanged); return true;
        case "ColorB"_name: put(own.m_color.b, kColorChanged); return true;
        case "ColorA"_name: put(own.m_color.a, kColorChanged); return true;
        case "SizeX"_name: set_size({value, own.m_size.y}); return true;
        case "SizeY"_name: set_size({own.m_size.x, value}); return true;
        case "BlinkColorR"_name: put_in_effect(blink().m_color.r); return true;
        case "BlinkColorG"_name: put_in_effect(blink().m_color.g); return true;
        case "BlinkColorB"_name: put_in_effect(blink().m_color.b); return true;
        case "BlinkColorA"_name: put_in_effect(blink().m_color.a); return true;
        case "Blink"_name: set_blink_period(value); return true;
        case "TimeToDisableBlink"_name: blink().m_seconds_left = value; return true;
        case "FadeColorR"_name: put_in_effect(fade().m_to.r); return true;
        case "FadeColorG"_name: put_in_effect(fade().m_to.g); return true;
        case "FadeColorB"_name: put_in_effect(fade().m_to.b); return true;
        case "FadeColorA"_name: put_in_effect(fade().m_to.a); return true;
        case "FadeTime"_name: start_fading(value); return true;
        default: return false;
    }
}

bool CDisplayObject::set_property(uint32_t name, const String& value) {
    switch (name) {
        case "StageID"_name:
            if (const std::optional<int32_t> stage = stage_called(StringId(value.c_str(), value.hash()))) set_stage(*stage);
            return true;
        case "State"_name: set_state(value, false, false); return true;
        case "ClickableAreaShapeID"_name:   // an empty name leaves the shape there is
            if (*value.c_str()) m_touch_shape = touch_shape(name_hash(value.c_str()));
            return true;
        default: return false;
    }
}

void CDisplayObject::get_property(uint32_t name, NamedValues& out) {
    const Placement& own = m_own;
    const auto text = [](const char* found) { return found ? found : ""; };
    switch (name) {
        case "ID"_name: out.set(name, m_name.c_str()); return;
        case "StageID"_name: out.set(name, own.m_stage == -1 ? "" : text(stage_name(own.m_stage))); return;
        case "Parent"_name: out.set(name, m_parent ? m_parent->m_name.c_str() : ""); return;
        case "ScreenIdx"_name: out.set(name, own.m_stage); return;
        case "Enabled"_name: out.set(name, own.m_enabled); return;
        case "Visible"_name: out.set(name, own.m_visible); return;
        case "X"_name: out.set(name, own.m_position.x); return;
        case "Y"_name: out.set(name, own.m_position.y); return;
        case "ScaleX"_name: out.set(name, own.m_scale.x); return;
        case "ScaleY"_name: out.set(name, own.m_scale.y); return;
        case "SizeX"_name: out.set(name, own.m_size.x); return;
        case "SizeY"_name: out.set(name, own.m_size.y); return;
        case "ColorR"_name: out.set(name, own.m_color.r); return;
        case "ColorG"_name: out.set(name, own.m_color.g); return;
        case "ColorB"_name: out.set(name, own.m_color.b); return;
        case "ScaledSizeX"_name: out.set(name, canonical(own.m_size.x * own.m_scale.x)); return;
        case "ScaledSizeY"_name: out.set(name, canonical(own.m_size.y * own.m_scale.y)); return;
        case "GlobalStageID"_name: {
            const int32_t stage = on_stage().m_stage;
            out.set(name, stage == -1 ? "" : text(stage_name(stage)));
            return;
        }
        case "GlobalScreenIdx"_name: out.set(name, on_stage().m_stage); return;
        case "GlobalX"_name: out.set(name, on_stage().m_position.x); return;
        case "GlobalY"_name: out.set(name, on_stage().m_position.y); return;
        case "GlobalEnabled"_name: out.set(name, on_stage().m_enabled); return;
        case "GlobalVisible"_name: out.set(name, on_stage().m_visible); return;
        case "GlobalScaleX"_name: out.set(name, on_stage().m_scale.x); return;
        case "GlobalScaleY"_name: out.set(name, on_stage().m_scale.y); return;
        case "GlobalSizeX"_name: out.set(name, canonical(on_stage().m_size.x * m_worked_out.m_scale.x)); return;
        case "GlobalSizeY"_name: out.set(name, canonical(on_stage().m_size.y * m_worked_out.m_scale.y)); return;
        case "InDisplayList"_name: out.set(name, on_stage().m_in_tree); return;
        case "Angle"_name: out.set(name, own.m_angle); return;
        case "Path"_name: {
            std::string path = m_name.c_str();
            for (const CDisplayObject* above = m_parent; above; above = above->m_parent) path = above->m_name.c_str() + ('.' + path);
            out.set(name, path.c_str());
            return;
        }
        case "FadeTime"_name: out.set(name, fade().m_time); return;   // how far a fade is, not what was set
        default: return;
    }
}

}  // namespace msr::game
