"""The light that goes along with the player (src/game/graphics/player_light.cpp): made, and going after her; and what a level's file does to it.
What colors and ranges do to it is in test_surroundings.py."""
from engine.calls import PAGE
from graphics.layers import GLUE as LAYERS, SOURCES
from graphics.no_object import NoObject
from harness.differential import Case, Global, Object, differential
from harness.floats import SPECIAL, of
from harness.names import Names

WORLD, PLAYER, HELD = 0x0076F314, PAGE + 0x3000, PAGE + 0x3400
GLUE = LAYERS + """
#include "game/graphics/drawer.h"
#include "game/graphics/lights.h"
#include "game/graphics/player_light.h"
#include "game/graphics/surroundings.h"
namespace msr::game {
Lights g_lights;
MaterialLight g_material_light;
float g_falloff_values[2][256];
void Drawer::set_overall_light(const float (&)[4]) {}
void Drawer::set_depth_color(const float (&)[4]) {}
bool put_in_pass(uint32_t& marks, PassObject&, int32_t pass) { return note("in pass %d, marks %08X", pass, marks), true; }
void take_from_pass(uint32_t&, PassObject&) {}
bool has_pass(int32_t) { return true; }
bool Drawer::set_picture_color(uint32_t, const float (&)[4]) { return true; }
bool Drawer::set_picture_strength(uint32_t, float) { return true; }
void turn_world_fog(bool on) { note("fog %d", on); }
void turn_own_light_off() { note("the first light off"); }
void set_world_fog_color(const float (&)[4]) {}
void set_world_fog_reach(float) {}
void set_world_fog_range(float, float) {}
void tell_world_effect(EffectNumber, const float (&)[4]) {}
void world_fog_color(float (&)[4]) {}
float world_fog_reach() { return 0; }
}
"""
SOURCES = [*(each for each in SOURCES if not each.endswith(("scene_layers.cpp", "stage_camera.cpp"))), *("src/game/graphics/" + name for name in ("player_light.cpp", "surroundings.cpp")), "src/game/math/interpolate.cpp"]


class Player(NoObject):
    """With a player in the game, or none, and the time since its start."""

    def _begin(self, *_):
        if self._ready:
            return
        self._ready = True
        if light := self.word(self.reg("r0") + 0x1DC):
            self.write(light + 0xF4, self.word(light + 0x14 + 0xD8), 0)      # its item once more, and it hangs on nothing
        her = self.case.given["answers"]
        self.write(WORLD, PLAYER)
        self.write(0x00704D2C, 1)               # a static is made already: the way from her, once more, which nothing reads
        self.write(PLAYER + 0xFC, HELD if her["is there"][0] else 0)
        self.write(HELD + 8, HELD + 0x40)
        for i, number in enumerate(her["place"]):
            self.write(HELD + 0x40 + 0x70 + 0x10 * i, number)


def held_light(rng, near):
    at = {a: x + rng.uniform(-300, 300) for a, x in zip("xyz", near)}
    ball = dict(m_radius=25.0, m_center=at, m14=[0.0, 25.0, 0.0, 25.0], m_whole_radius=250000, m_whole_center=[0, 0, 0], m_has_none=0, m_hid_by=3)
    light = Object("SceneLight", m_kind=3, m_place=at, m_farthest=rng.choice((0.0, 700.0)))
    item = Object("DrawnLight", m_kind=0x10, m_part=0x200, m_drawn=light, m_bounds=ball)
    room = dict(m_matrix=dict(rows=[1.0, 0.0, 0.0, at["x"], 0.0, 1.0, 0.0, at["y"], 0.0, 0.0, 1.0, at["z"], 0.0, 0.0, 0.0, 1.0]), m_known=7)
    return Object("PlayerLight", m_marks=1, m_object=dict(m_item=item, m_layer=None, m_place=room, m_bounds=ball, m_on=1, m_shape=1))


STEP = """extern "C" void ours(Surroundings* p, float delta) {
    float at[3];
    for (float& each : at) each = std::bit_cast<float>(given("place"));
    const msr::Vector3 her{at[0], at[1], at[2]};
    step_player_light(*p, delta, given("is there") ? &her : nullptr, std::bit_cast<float>(given("now")));
}"""


@differential(0x00120964, takes=["pointer", "f32"], returns="void", sources=SOURCES, glue=GLUE + STEP,
              additions=[Player({0x1BD4FC: lambda calls: calls.set("s0", calls.given("now"))}, at=0x00120964, before=True), Names()])
def player_light_goes_along_00120964(rng):
    for i in range(160):
        def number(reach=3000):
            return rng.choice(SPECIAL) if rng.random() < 0.3 else rng.uniform(-reach, reach)
        plain = [rng.uniform(-3000, 3000) for _ in range(3)]
        there = plain if i % 4 else [number() for _ in range(3)]
        now = rng.uniform(0, 5000)
        since = rng.choice((1 / 30, 1 / 30, 0.0, -5.0, 0.99, 1.0, 1.01, 30.0))
        on, is_there = i % 16 != 2, i % 16 != 7
        around = Object("Surroundings", m_light=held_light(rng, plain) if on and is_there or i % 32 < 16 else None, m_has_light=int(on))
        yield Case(around, rng.choice((1 / 30, 1 / 30, 1 / 7, 0.2, 0.0, -0.1, number(1))),
                   uses=[Global("g_player_light_place", **dict(zip("xyz", (each + rng.uniform(-300, 300) for each in plain)))), Global("g_player_light_stepped", value=now - since)],
                   answers={"is there": [int(is_there)], "place": [of(each) for each in there], "now": [of(now if i % 11 else float("nan"))]})


SURROUNDINGS, RECORDS, NEW = PAGE + 0x4000, PAGE + 0x4800, PAGE + 0x3E0


def room(calls):
    at = calls.room
    calls.room += 0x200
    return at


class Maker(Player):
    """Without a light yet: the table of all such things has one row, and there is memory."""

    def _begin(self, *_):
        if not self._ready:
            self.room = PAGE + 0x6000
            self.write(self.reg("r0") + 0x1DC, 0, 1)
            self.write(0x0076F360, RECORDS)
            self.write(RECORDS + 0x210, RECORDS + 0x300)
            self.write(RECORDS + 0x300, 0, RECORDS + 0x400, 0, 0, RECORDS + 0x440, 1, 1, *[0] * 9)
            self.write(RECORDS + 0x400, RECORDS + 0x480)
            self.write(RECORDS + 0x480, *[NEW] * 16)
            self.write(RECORDS + 0x440, 0)
            self.write(0x0076F338, RECORDS + 0x100)     # and one for what is drawn
            self.write(RECORDS + 0x100, 0, 0, RECORDS + 0x400, 0x33, 0, RECORDS + 0x1F0, 1, 1, *[0] * 8)
        super()._begin()


def as_made(calls, _case):
    """The original's light, in the words of the C++ below."""
    held = calls.word(SURROUNDINGS + 0x1DC)
    thing, item = held + 0x14, calls.word(held + 0x14 + 0xD8)
    light = calls.word(item + 0x44)
    calls.note(f"on {calls.byte(thing + 0xD1)} shape {calls.byte(thing + 0xDC)} part {calls.word(item) >> 16:X} kind {calls.byte(light + 0x14)} corners {calls.byte(light + 0xC8)}")
    calls.note(" ".join(f"{calls.word(at):08X}" for at in (*range(light + 0x18, light + 0x24, 4), *(thing + 0x18 + 0x10 * i for i in range(3)), light + 0x7C, light + 0x80)))


def in_pass(calls):
    calls.note(f"in pass {calls.reg('r2')}, marks {calls.word(calls.reg('r1') + 4):08X}")


@differential(0x00120964, takes=["u32", "f32"], returns="void", sources=SOURCES,
              additions=[Maker({0x19E928: room, NEW: room, 0x19B1B4: in_pass, 0x307608: (None, "")}, at=0x00120964, before=True, after=as_made), Names()], glue=GLUE + """
extern "C" void ours(uint32_t, float delta) {
    Surroundings around;
    around.m_has_light = true;
    float at[3];
    for (float& each : at) each = std::bit_cast<float>(given("place"));
    const msr::Vector3 her{at[0], at[1], at[2]};
    step_player_light(around, delta, &her, 0.0f);
    const LightInPass& thing = around.m_light->m_object;
    const SceneLight& light = *thing.m_item->light();
    note("on %d shape %d part %X kind %d corners %d", thing.m_on, thing.m_shape, thing.m_item->m_part, light.m_kind, light.m_at_corners);
    const auto& rows = thing.m_place.m_matrix.rows;
    note("%08X %08X %08X %08X %08X %08X %08X %08X", shown(light.m_place.x), shown(light.m_place.y), shown(light.m_place.z), shown(rows[0][3]), shown(rows[1][3]), shown(rows[2][3]),
         shown(light.m_nearest), shown(light.m_farthest));
    delete_player_light(around);
}""")
def player_light_is_made_00120964(rng):
    for _ in range(12):
        yield Case(SURROUNDINGS, 1 / 30, uses=[Global("g_player_light_place", x=0.0, y=0.0, z=0.0)], answers={"is there": [1], "place": [of(rng.uniform(-3000, 3000)) for _ in range(3)]})


LOOKS, LIST = PAGE + 0x3800, PAGE + 0x3900


class Level(NoObject):
    """With a file read already, of so many looks."""

    def _begin(self, *_):
        if self._ready:
            return
        self._ready = True
        around = self.reg("r0")
        if light := self.word(around + 0x1DC):
            self.write(light + 0xF4, self.word(light + 0x14 + 0xD8), 0)
        self.write(around, LOOKS)
        self.write(LOOKS, LIST, self.case.given["looks"], 10, 10)


@differential(0x001644F4, takes=["pointer", "u32"], returns="void", sources=SOURCES,
              glue=GLUE + 'extern "C" void ours(Surroundings* p, uint32_t looks) { p->begin_level(looks != 0); }',
              additions=[Level({0x1872EC: (None, ""), 0x1BE198: lambda calls: calls.case.given["looks"] == 0,      # the fog is as the level before had it
                                0x1B73A8: lambda calls: calls.note(f"fog {calls.reg('r1')}"), 0x1B7478: lambda calls: calls.note("the first light off")}, at=0x001644F4, before=True), Names()])
def level_begins_with_its_light_001644F4(rng):
    for i in range(24):
        light = held_light(rng, [0, 0, 0]) if i % 3 else None
        if light:
            its = light.rows[0]["m_object"]["m_item"].rows[0]["m_drawn"].rows[0]
            its.update(m_diffuse_color=[rng.uniform(-0.2, 1.2) for _ in range(4)], m_highlight_colors=[rng.uniform(-0.2, 1.2) for _ in range(8)], m_nearest=rng.choice((0.0, 200.0, 900.0)))
        looks = (0, 1, 0, 18)[i % 4]
        around = Object("Surroundings", m_light=light, m_has_light=0)
        yield Case(around, looks, looks=looks, uses=[Global("g_surroundings", value=around)])
