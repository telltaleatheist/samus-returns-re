"""The stages, and how the menus' manager is made and started, against the original's."""
from engine.calls import PAGE, Calls
from harness.differential import Array, Block, Case, Global, Name, Object, Pointers, differential
from harness.heap import Heap
from harness.names import Names
from menus.widgets import MANAGER, SOURCES, container, pair, widget

DEVICES, LISTENERS, SCRIPTS = PAGE + 0x4000, PAGE + 0x4100, PAGE + 0x4200
SCREENS = [(1000, 7), (320, 240), (400, 240), (400, 240), (320, 240)]
STATIC_NAMES = {0x708BC4: "Root", 0x708E4C: "SystemErrorMessageScene"}


def scene_call(what, camera=False, answers=False, passes="r1"):
    def answer(calls):
        shown = f" {calls.word(calls.reg('r1')) if calls.reg('r1') else 0:08X}" if camera else ""
        calls.note(f"{what}{shown} {calls.reg(passes)}")
        return calls.given(what) if answers else 0
    return answer


def fills(calls):
    for register in ("r1", "r2", "r3"):
        calls.expect(register, calls.reg(register), 0)
    calls.expect("last argument", calls.word(calls.reg("sp") + 4), 1)
    calls.note(f"fill_pass {calls.word(calls.reg('sp'))}")


def makes_camera(calls):
    calls.note(f"make_camera {calls.word(calls.reg('r0') + 4)}")


def pass_size(calls):
    width, height = SCREENS[calls.reg("r3")] if not calls.case.given.get("size") else calls.case.given["size"]
    calls.note(f"pass_size {calls.reg('r3')}")
    calls.write(calls.reg("r1"), width)
    calls.write(calls.reg("r2"), height)
    return 1


def listens(calls):
    calls.note(f"listen {calls.reg('r1') - calls.object:X}")


def loads(calls):
    calls.expect("fourth argument", calls.reg("r3"), 0)
    calls.note(f"load {calls.string(calls.reg('r1'))} {calls.string(calls.reg('r2'))} {calls.word(calls.reg('sp'))}")


def redraw_later(calls):
    at = calls.reg("r1")
    calls.note(f"redraw_later {calls.text(calls.word(calls.word(at + 0xD0)))}")
    calls.uc.mem_write(at + 0xEF, b"\1")


SCENE = {0x175A28: scene_call("empty_pass"), 0x175B10: fills, 0x150770: makes_camera,
         0x15548C: scene_call("show_through", camera=True, passes="r2"), 0x158FFC: scene_call("sees_through", camera=True, answers=True, passes="r2"),
         0x19B120: scene_call("delete_camera", camera=True, passes="r2"), 0x1C9F88: redraw_later, 0x122150: listens, 0x134F7C: loads, 0x17AC0C: pass_size}
STAGE_SOURCES = [*SOURCES, "src/game/menus/stage.cpp", "src/game/menus/menu_manager.cpp", "src/game/base/list.cpp",
                 "tests/menus/manager_outside.cpp"]
GLUE = """
#include "crt/arm_float.h"
#include "game/base/pair_list.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/reflection/declare.h"
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
void set_buttons(uint64_t back, uint64_t accept);
void noted_listen(InputListener* listener) { note("listen %X", listener == &g_menus->m_input ? 0x2C8 : 0); }
void noted_load(const char* path, const char* name, bool run_main) { note("load %s %s %d", path, name, run_main); }
namespace msr {
std::span<CClass* const> all_classes() { return {}; }
namespace game {
static uint32_t number(const SceneCamera* camera) { return camera ? *reinterpret_cast<const uint32_t*>(camera) : 0; }
void pass_size(int32_t pass, int32_t& width, int32_t& height) {
    note("pass_size %d", pass);
    constexpr int32_t kSizes[][2] = {{1000, 7}, {320, 240}, {400, 240}, {400, 240}, {320, 240}};
    width = given("width") ? int32_t(given("width")) : kSizes[pass][0];
    height = given("height") ? int32_t(given("height")) : kSizes[pass][1];
}
void empty_pass(int32_t pass) { note("empty_pass %d", pass); }
void fill_pass(int32_t pass) { note("fill_pass %d", pass); }
void make_camera(MenuStage& stage) { note("make_camera %d", stage.m_number); }
void show_through(const SceneCamera* camera, int32_t pass) { note("show_through %08X %d", number(camera), pass); }
bool sees_through(const SceneCamera* camera, int32_t pass) { note("sees_through %08X %d", number(camera), pass); return given("sees_through"); }
void delete_camera(const SceneCamera* camera, int32_t pass) { note("delete_camera %08X %d", number(camera), pass); }
void redraw_later(CDisplayObject& w) { note("redraw_later %s", w.m_name.c_str()); w.m_is_on_redraw_list = true; }
void sort_widgets() { std::abort(); }
void add_to_focus_list(CDisplayObject&) { std::abort(); }
void take_from_focus_list(CDisplayObject&) { std::abort(); }
void focus_number_changed(CDisplayObject&) { std::abort(); }
void send_event(CDisplayObject&, EventKind) { std::abort(); }
bool holds_point(const TouchShape&, const Vector2&) { std::abort(); }
void delete_widget(CDisplayObject&) { std::abort(); }
}
}
"""


class Noted(Calls):
    """For a function whose first argument is a number, too."""

    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False
        self.object = case.memory._of[case.given["manager"]].there


class Unkept(Heap):
    """Where the original also makes blocks for tables that ours doesn't keep, which nothing of ours leads to: that many."""

    def __init__(self, count):
        super().__init__()
        self._count = count

    def key(self, case):
        return self._count, super().key(case)

    def after_original(self, original, case):
        theirs = super().after_original(original, case)
        return {**theirs, "blocks that nothing leads to": theirs["blocks that nothing leads to"] - self._count}


def tested(address, call, takes, returns="void", unkept=0):
    """`call` is C++ with the first argument as m, a manager, s, a stage, or n, a number, and the others as a and b."""
    types = {"pointer": "void*", "u32": "uint32_t"}
    parameters = ", ".join(f"{types[t]} {n}" for t, n in zip(takes, ("first", "a", "b")))
    gives = {"pointer": "const void*", "f32x2": "Vector2"}.get(returns, returns)

    def begin(calls, case):
        calls.write(MANAGER, calls.object)
        calls.write(0x7075E4, 1)                     # a static of 0x126CDC is made already
        calls.write(0x7075F4, 0x43C80000, 0x43700000)
        pad = DEVICES + 0x20
        calls.write(0x76F300, DEVICES)
        calls.write(DEVICES, pad)
        calls.write(pad + 8, calls.given("back"), 0, calls.given("accept"), 0)
        calls.write(0x76F298, LISTENERS)
        calls.write(0x76F280, SCRIPTS)
        for at, name in case.given.get("names", {}).items():
            calls.write(at, calls.word(calls.there(name)))
    first = "[[maybe_unused]] auto* const m = static_cast<MenuManager*>(first); [[maybe_unused]] auto* const s = static_cast<MenuStage*>(first);"
    if takes[0] == "u32":
        first = "const int32_t n = int32_t(first);"
    return differential(address, takes=takes, returns=returns, sources=STAGE_SOURCES, additions=[Noted(SCENE, at=address, before=begin), Names(), Unkept(unkept)],
                        glue=GLUE + f"""
extern "C" {gives} ours({parameters}) {{
    {first}
    {call}
}}
""")


# --- cases ---
def camera(rng):
    return Block(rng.randrange(1, 1 << 31).to_bytes(4, "little") + bytes(0xD8))


def stage(rng, name, number, **members):
    def size():
        return rng.choice([400.0, 320.0, 240.0, rng.uniform(1, 2000)])
    return {**dict(m_name=name, m_number=number, m_on=rng.randrange(2), m0C=1.0, m10=-1.0, m_camera=rng.choice([None, camera(rng)]),
                   m_owns_camera=rng.randrange(2), m_width=size(), m_pixel_width=1 / size(), m_height=size(), m_pixel_height=1 / size(),
                   m_width_by_height=rng.uniform(0.3, 3), m_height_by_width=rng.uniform(0.3, 3), m_twice_height_by_width=rng.uniform(0.3, 3),
                   m_rest_of_height=rng.uniform(-1, 1)), **members}


FIVE = [("Up", 2), ("Down", 1), ("LoadingUp", 3), ("LoadingDn", 4), ("SystemErrorMessageScene", 1)]


def manager(rng, stages=(), room=None, **members):
    room = len(stages) if room is None else room
    rows, names = [stage(rng, *s) for s in stages], [{"": name} for name, _ in stages]
    rows += [{} for _ in range(room - len(rows))]
    names += [{"": None} for _ in range(room - len(names))]
    held = dict(values_=Array("MenuStage", rows) if room else None, keys_=Array("StringId", names) if room else None,
                count_=len(stages), room_=room, step_=10)
    return Object("MenuManager", m_stages=held, **{"m_root": None, **members})


@tested(0x00111784, "return new (m) MenuManager;", ["pointer"], returns="pointer", unkept=16)
def menu_manager_new_00111784(rng):
    made = Object("MenuManager")
    yield Case(made, manager=made)


@tested(0x00111428, "g_menus = m; set_buttons(given(\"back\"), given(\"accept\")); m->start();", ["pointer"], unkept=1)
def menu_manager_start_00111428(rng):
    for i in range(3):
        made = manager(rng, room=(0, 10, 10)[i])
        names = {at: Name(text) for at, text in STATIC_NAMES.items()}
        yield Case(made, uses=[Global("g_menus"), *names.values()], manager=made, names=names,
                   answers={"back": [rng.randrange(1, 1 << 20)], "accept": [rng.randrange(1, 1 << 20)]})


@tested(0x00126CDC, "m->screen_changed();", ["pointer"])
def menu_manager_screen_changed_00126CDC(rng):
    for i in range(20):
        root = container(rng, "Root", [widget(rng, "One"), container(rng, "Box", [widget(rng, "Two")])]) if i else None
        made = manager(rng, FIVE if i % 3 else FIVE[1:3] + FIVE[:1], m_root=root)
        yield Case(made, manager=made)


@tested(0x00127068, "return &m->add_stage(*static_cast<const StringId*>(a), int32_t(b));", ["pointer", "pointer", "u32"], returns="pointer")
def menu_manager_add_stage_00127068(rng):
    for i in range(24):
        n = rng.randrange(5)
        made = manager(rng, FIVE[:n], room=n + rng.randrange(3))
        name, number = FIVE[n]
        yield Case(made, Name(name), number, manager=made, answers={"sees_through": [rng.randrange(2) for _ in range(5)]})


@tested(0x0044C880, "return m->stage(*static_cast<const StringId*>(a));", ["pointer", "pointer"], returns="pointer")
def menu_manager_stage_by_name_0044C880(rng):
    for name in ("Up", "Down", "LoadingUp", "LoadingDn", "SystemErrorMessageScene", "up", "", "Side"):
        made = manager(rng, FIVE, room=6)
        yield Case(made, Name(name), manager=made)
    made = manager(rng)
    yield Case(made, Name("Up"), manager=made)


@tested(0x0018C730, "return m->stage(int32_t(a));", ["pointer", "u32"], returns="pointer")
def menu_manager_stage_by_number_0018C730(rng):
    for number in (0, 1, 2, 3, 4, 5, -1):
        made = manager(rng, FIVE, room=6)
        yield Case(made, number, manager=made)


@tested(0x0013AC6C, "return new (s) MenuStage;", ["pointer"], returns="pointer")
def menu_stage_new_0013AC6C(rng):
    made = Object("MenuStage", m_name=None)
    yield Case(made, manager=made)


@tested(0x0013ACCC, "s->~MenuStage();", ["pointer"])
def menu_stage_end_0013ACCC(rng):
    for i in range(16):
        made = Object("MenuStage", **stage(rng, "Up", 2, m_owns_camera=i & 1, m_camera=camera(rng) if i & 2 else None))
        yield Case(made, manager=made, answers={"sees_through": [i >> 2 & 1]})


@tested(0x0013AB78, "s->set_up(*static_cast<const StringId*>(a), int32_t(b));", ["pointer", "pointer", "u32"])
def menu_stage_set_up_0013AB78(rng):
    for i in range(20):
        made = Object("MenuStage", **stage(rng, "Old", 1))
        size = [rng.randrange(1, 4000), rng.randrange(1, 4000)] if i > 4 else None
        yield Case(made, Name("New"), i % 5, manager=made, size=size, answers={"width": size[:1], "height": size[1:]} if size else {})


@tested(0x00127278, "s->set_on(a);", ["pointer", "u32"])
def menu_stage_set_on_00127278(rng):
    for i in range(16):
        made = Object("MenuStage", **stage(rng, "Up", 2, m_on=i & 1))
        yield Case(made, i >> 1 & 1, manager=made)


for address, function in ((0x0044B408, "in_pixels"), (0x0044B470, "from_pixels"), (0x0044A3F0, "at_whole_pixels"), (0x0044A464, "at_whole_pixels"),
                          (0x0044B4A8, "at_half_pixels"), (0x0044B230, "down_in_widths"), (0x0044B260, "down_in_heights"), (0x0044BBEC, "in_camera")):
    def cases(rng):
        for i in range(60):
            made = manager(rng, FIVE)
            x, y = (rng.choice([0.0, 1.0, 0.5, rng.uniform(-2, 2), rng.uniform(-500, 500), rng.randrange(-800, 800) / 800]) for _ in range(2))
            yield Case(rng.randrange(1, 5), pair(x, y), uses=[Global("g_menus", value=made)], manager=made)
    cases.__name__ = f"menu_stage_{function}_{address:08X}"
    tested(address, f"return {function}(n, *static_cast<const Vector2*>(a));", ["u32", "pointer"], returns="f32x2")(cases)


@tested(0x0018CE4C, "begin_widget(*static_cast<CDisplayObject*>(first), *static_cast<const StringId*>(a));", ["pointer", "pointer", "u32"])
def widget_begin_0018CE4C(rng):
    for i in range(12):
        made = container(rng, "Old", mE8=i & 1) if i & 2 else widget(rng, "Old", mE8=i & 1, m_focusable=0)
        made.rows[0]["m_focusable"] = 0
        yield Case(made, Name("New"), 0, manager=made)
