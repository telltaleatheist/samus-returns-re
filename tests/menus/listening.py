"""A widget that notes which of its functions are called, as the hooks on the original's do for the functions they stand for."""
SLOTS = {   # what is overridden: where the original's is
    "on_selected(const WidgetEvent&)": 0, "on_unselected(const WidgetEvent&)": 0,
    "on_touch_pressed": 0x4A8A64, "on_touch_unpressed": 0x4A6068, "on_activated": 0x4A6060, "on_activate_released": 0x4A80C0, "on_touch_click": 0x4A6310,
    "on_cancel": 0x4A885C, "on_start_button": 0x4A87D4, "on_r_trigger": 0x4A5604, "on_l_trigger": 0x4A5600, "on_r_button": 0x4A8A68, "on_l_button": 0x4A8A60,
    "on_go_left": 0x4A6D64, "on_go_right": 0x4A6E68, "on_go_up": 0x4A606C, "on_go_down": 0x4A6D58, "on_left_stick_left": 0x4A7FC4,
    "on_left_stick_right": 0x4A7FD0, "on_left_stick_up": 0x4A6D60, "on_left_stick_down": 0x4A7FC0, "on_x": 0x4A5670, "on_y": 0x4A5678,
    "on_start_dragged": 0x4A7FD4, "on_end_dragged": 0x4A6DDC, "on_update_dragged": 0x4A7FDC}
SLOTS = {name: at for name, at in SLOTS.items() if at}
OTHERS = {"v18": 0x4A6D5C, "v58": 0x4A80CC, "v100": 0x4A7FCC, "fit_size": 0x4A6378}
GLUE = """
namespace msr::game {
// vtable 0x006E513C
struct Listening : CDisplayObject {
    ~Listening() override;
""" + "".join(f'    void {name}(WidgetEvent&) override {{ note("{at:X}"); }}\n' for name, at in SLOTS.items()) + "".join(
    f'    void {name}() override {{ note("{at:X}"); }}\n' for name, at in OTHERS.items()) + """
    void set_state(const String& name, bool children_too, bool anew) override { note("set_state %s %d %d", name.c_str(), children_too, anew); }
};
Listening::~Listening() = default;
}
"""


def set_state(calls):
    calls.note(f"set_state {calls.string(calls.reg('r1'))} {calls.reg('r2')} {calls.reg('r3')}")
    return 0


def noted(at):
    return lambda calls: calls.note(f"{at:X}")


CALLS = {**{at: noted(at) for at in (*SLOTS.values(), *OTHERS.values())}, 0x4A892C: set_state}
