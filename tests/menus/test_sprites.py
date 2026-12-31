"""The sprite against the original's: made, its values and calls by name, and the small functions; and the step through its frames."""
import math
import struct

from engine.calls import PAGE
from harness.differential import Array, Block, Case, Object
from harness.memory import name_place
from menus import calling
from menus.calling import pack
from menus.names import GLUE as NAMES_GLUE, fill, hashed, names
from menus.widgets import container, placement, tested, text, widget

NAMES = dict(UOffset=0x708F24, VOffset=0x708F6C, UScale=0x708F40, VScale=0x708F7C, UVAngleOffset=0x708F50, FlipX=0x7082F4, FlipY=0x7082F8,
             SpriteScaleTilesTexture=0x708DB8, SpriteSheetItem=0x708DBC, Image=0x7085E4, BlendMode=0x707EDC, USelMode=0x708F4C, VSelMode=0x708F80,
             UVAnimFX=0x708F54, x=0x708FA8, y=0x708FB8)
# what the one test starts, by number: its place, whether it takes the thing in r1, whether it answers
FUNCTIONS = dict(start=(0x505C50, False, False), on_take_apart=(0x504E30, False, False), order_is_known=(0x504C24, False, False), v3C=(0x50665C, True, False),
                 stage_changed=(0x504FA8, False, False), redrawn=(0x50656C, False, False), yes_or_no=(0x504C7C, False, True), number=(0x504E94, False, True),
                 text=(0x505CF0, False, True), call=(0x505F48, False, True), set_smooth=(0x506468, False, False), set_shown_to=(0x506540, False, False),
                 set_per_eye=(0x5065DC, False, False), set_second_color=(0x50660C, False, False), fit_size=(0x504E6C, False, False))
GLUE = '#include <format>\n#include <string>\n#include "game/menus/sprite.h"\n#include "game/menus/label_items.h"\n#include "game/menus/menu_calls.h"\n#include "game/menus/stage.h"\n' + NAMES_GLUE + calling.GLUE + f"""
namespace msr::game {{
struct SpriteNames {{
    static constexpr uint32_t k3dsSize = {4 * len(NAMES)};
    StringId m_names[{len(NAMES)}];   // +0x00
}};
struct TestPicture {{
    static constexpr uint32_t k3dsSize = 0x13C;
    int32_t m_shown_to;     // +0x128
    int32_t m130;           // +0x130
    bool m_hidden;          // +0x138
    bool m_smooth;          // +0x139
    bool m_per_eye;         // +0x13B
}};
struct TestDrawn {{
    static constexpr uint32_t k3dsSize = 0x84;
    TestPicture* m_picture; // +0x44
    uint32_t m_width;       // +0x48
    uint32_t m_height;      // +0x4C
    float m_turning;        // +0x50
    SpriteFrame m_part;     // +0x5C, its angle aside
}};
struct PictureObject {{
    static constexpr uint32_t k3dsSize = 0x13C;
    uint32_t m_marks;       // +0x04
    bool m_refilled;        // +0xE3
    TestDrawn* m_drawn;     // +0x138
}};
static SpriteItem* found;
static SpriteSheets sheets;   // made here, not in a case: its tables take memory
SpriteSheets& sprite_sheets() {{ return sheets; }}
SpriteItem* SpriteSheets::item(const String& name) {{ note("find %s", name.c_str()); return found; }}
void take_off(PictureObject* item, int32_t stage) {{ if (item) note("take_off %d", int(stage)); }}
static PictureObject* made;
static void note_floats(const char* what, std::initializer_list<float> numbers) {{
    std::string line = what;
    for (const float x : numbers) line += std::format(" {{:08X}}", shown(x));
    note("%s", line.c_str());
}}
PictureObject* put_picture_on(int32_t stage, const char* texture) {{ note("make %s %d", texture, stage); return made; }}
Vector2 at_whole_pixels(int32_t, const Vector2& p) {{ return {{p.x * 0.5f, p.y * 0.5f}}; }}
Vector2 at_half_pixels(int32_t, const Vector2& p) {{ return {{p.x * 0.25f, p.y * 0.25f}}; }}
Vector2 in_camera(int32_t, const Vector2& p) {{ return {{p.x * 2.0f, p.y * 4.0f}}; }}
Vector2 down_in_widths(int32_t, const Vector2& p) {{ return {{p.x, p.y * 0.75f}}; }}
Vector2 down_in_heights(int32_t, const Vector2& p) {{ return {{p.x, p.y * 1.5f}}; }}
namespace items {{
int32_t stage_of(const PictureObject& item) {{ return (item.m_marks & 0xFFFF) >> 12; }}
Vector2 texture_size(const PictureObject& drawn) {{ return {{float(drawn.m_drawn->m_width), float(drawn.m_drawn->m_height)}}; }}
void set_order(PictureObject&, int32_t order) {{ note("order %u", uint32_t(order)); }}
void set_blending(PictureObject&, int32_t blending) {{ note("blending %d", int(blending)); }}
void set_turning(PictureObject& drawn, float turning) {{ drawn.m_drawn->m_turning = turning; }}
void set_smooth(PictureObject& drawn, bool smooth) {{ drawn.m_drawn->m_picture->m_smooth = smooth; note("smooth"); }}
void set_shown_to(PictureObject& drawn, int32_t shown_to) {{ drawn.m_drawn->m_picture->m_shown_to = shown_to; }}
void set_per_eye(PictureObject& drawn, bool per_eye) {{ drawn.m_drawn->m_picture->m_per_eye = per_eye; }}
void set_beside(PictureObject&, Beside) {{}}
void set_second_color(PictureObject& drawn, bool used) {{ note("second color %d", !used); }}
void set_shown(PictureObject&, bool on) {{ note("shown %d", on); }}
void set_texture(PictureObject&, const Texture&) {{}}
void set_frame(PictureObject& drawn, const SpriteFrame& f) {{
    drawn.m_drawn->m_part = {{f.u, f.v, f.width, f.height, drawn.m_drawn->m_part.angle}};
    drawn.m_refilled = true;
}}
void set_place(PictureObject&, const Vector2& at, float depth) {{ note_floats("place", {{at.x, at.y, depth}}); }}
void set_angle(PictureObject&, float angle) {{ note_floats("angles", {{0, 0, angle}}); }}
void set_size(PictureObject&, const Vector2& size) {{ note_floats("size", {{size.x, size.y}}); }}
void set_color(PictureObject&, const Color& c) {{ note_floats("color", {{c.r, c.g, c.b, c.a}}); }}
}}
}}
static void start(CSprite& s, uint32_t number, const void* thing, const void* picture, uint32_t which) {{
    found = static_cast<SpriteItem*>(const_cast<void*>(picture));
    new (&s.m_button) std::unique_ptr<ButtonSign>, s.m_own_texture = nullptr;
    switch (which) {{
        {"".join(f"case {i}: s.{name}({'number' if name.startswith('set_') else 'thing' if name == 'v3C' else ''}); return;" + chr(10) + "        "
                 for i, name in enumerate(FUNCTIONS) if name not in ("yes_or_no", "number", "text", "call"))}
        case {list(FUNCTIONS).index("yes_or_no")}: note("answers %d", s.set_property(number, *static_cast<const bool*>(thing))); return;
        case {list(FUNCTIONS).index("number")}: note("answers %d", s.set_property(number, *static_cast<const float*>(thing))); return;
        case {list(FUNCTIONS).index("text")}: note("answers %d", s.set_property(number, *static_cast<const String*>(thing))); return;
        default: note("answers %d", int(call(&s, number, thing, nullptr)));
    }}
}}
"""


OURS = dict(more_glue=GLUE, more_sources=["src/game/menus/sprite.cpp", "tests/menus/sprite_outside.cpp"])


# --- the original's side ---
def begins(calls, case):
    fill(calls)
    for name, place in NAMES.items():
        calls.write(place, name_place(hashed(name)))
    calls.write(0x76FF90, 1, 3, 1, 0)       # all of a picture's changes and none, which 0x6B5A8C works out at its first call
    if len(case.arguments) > 2:
        place, thing_first, _ = list(FUNCTIONS.values())[case.arguments[5]]
        if thing_first:
            calls.set("r1", calls.reg("r2"))
        calls.set("pc", place)


def ends(calls, case):
    if len(case.arguments) > 2 and list(FUNCTIONS.values())[case.arguments[5]][2]:
        calls.note(f"answers {calls.reg('r0')}")


def finds(calls):
    calls.note(f"find {calls.string(calls.reg('r1'))}")
    picture = calls.case.arguments[4]
    return calls.there(picture) if picture else 0


def to_parts(calls):
    for register, at, by in (("s0", 0, 0.25), ("s1", 4, 0.5)):
        pixels = struct.unpack("<f", struct.pack("<I", calls.word(calls.reg("r2") + at)))[0]
        calls.set(register, struct.unpack("<I", struct.pack("<f", pixels * by * calls.reg("r1")))[0])


def smooth(calls):
    calls.note("smooth")


CALLS = {**calling.CALLS, 0x1C9F5C: finds, 0x1E2F44: to_parts, 0x1F451C: lambda calls: calls.note(f"take_off {calls.reg('r2')}"), 0x5546A4: smooth,
         0x57F2B0: lambda calls: calls.note(f"order {calls.reg('r1')}"), 0x1D56A8: lambda calls: calls.note(f"blending {calls.reg('r1')}"),
         0x153A88: lambda calls: calls.note(f"second color {calls.reg('r1')}"), 0x1EB828: lambda calls: 1}


# --- cases ---
def sprite_names():
    return Object("SpriteNames", m_names=list(NAMES))


def frame(rng):
    return dict(zip(("u", "v", "width", "height", "angle"), (rng.choice([0.0, 0.25, 1.0, rng.random()]) for _ in range(5))))


def picture(rng, name="Face", sheet="faces", frames=1, size=(256, 128)):
    on = Object("SpriteSheet", m_name=text(sheet).rows[0], m_width=size[0], m_height=size[1])
    return Object("SpriteItem", m_name=text(name).rows[0], m_sheet=on, m_frames={"data_": Array("SpriteFrame", [frame(rng) for _ in range(frames)]),
                  "count_": frames, "room_": frames, "step_": 1, "grows_on_access_": True})


def drawn(rng, size=(64, 32)):
    shown = Object("TestPicture", m_shown_to=0, m130=0, m_hidden=0, m_smooth=0, m_per_eye=0)
    return Object("PictureObject", m_marks=0x2000, m_refilled=0, m_drawn=Object("TestDrawn", m_picture=shown, m_width=size[0], m_height=size[1], m_turning=0.0))


def sprite(rng, shows=None, by=None, **members):
    return widget(rng, "One", "CSprite", **{**dict(m_drawn=by, m_texture=text("faces").rows[0], m_frame=frame(rng), m_blending=0, m_turning=0.5, m_shown_to=0,
                  m_fit_across=0, m_fit_down=0, m_picture_name=text("Face" if shows else "").rows[0], m_picture=shows, m_picture_changes=0, m_scale_repeats=0,
                  m_flipped_across=0, m_flipped_down=0, m_smooth=0, m_per_eye=0, m_second_color=1, m_effect_count=0), **members})


@tested(0x001B152C, "return new (static_cast<void*>(w)) CSprite;", returns="pointer", calls=CALLS, before=begins, **OURS)
def sprite_new_001B152C(rng):
    yield Case(Object("CSprite"), uses=[names(), sprite_names()])


@tested(0x00505C50, "start(static_cast<CSprite&>(*w), a, b, e, f);", takes=("pointer", "u32", "pointer", "u32", "pointer", "u32"), calls=CALLS,
        before=begins, after=ends, **OURS)
def sprite_functions_00505C50(rng):
    def case(function, number=0, thing=None, found=None, **members):
        one = sprite(rng, **members)
        return Case(one, number, thing, 0x1234, found, list(FUNCTIONS).index(function), uses=[container(rng, "Root", [one]), names(), sprite_names()])
    face = picture(rng)
    for by in (None, drawn(rng)):
        for function in ("start", "on_take_apart", "stage_changed", "redrawn"):
            yield case(function, shows=face, by=by, m_picture_changes=3)
        for order in (5, 0x7FFFFFFF):
            yield case("order_is_known", by=by, m_order=order, m_order_in_tree=-3)
        yield case("v3C", thing=face, shows=face, by=by)
        yield case("v3C", thing=face, shows=picture(rng), by=by)
        for function in ("set_smooth", "set_shown_to", "set_per_eye", "set_second_color"):
            for number in (0, 1):
                yield case(function, number, by=by)
        # sizes: of a picture, of what is drawn, of neither; a side too small; a widget on no stage
        for shows, on in ((face, 1), (picture(rng, size=(256, 0)), 1), (None, 2), (face, 0x7FFFFFFF)):
            worked_out = dict(m_out_of_date=False, m_worked_out={"m_stage": on})
            yield case("fit_size", on, shows=shows, by=by, **worked_out)
            yield case("call", hashed("GetSpriteImageLocalScale"), pack([]), shows=shows, by=by, **worked_out)
        for name in ("Face", "Mouth", ""):          # the picture that it has, another, none; found and not
            for shows in (face, None):
                for found in (picture(rng, name, "mouths"), None):
                    yield case("text", hashed("SpriteSheetItem"), text(name), found, shows=shows, by=by)
        for name, values in (("Image", ("faces", "mouths", "")), ("BlendMode", ("AlphaBlend", "Additive", "additive")),
                             ("USelMode", ("Scale", "Ini", "Center", "End", "")), ("VSelMode", ("End", "Middle")), ("State", ("On",)), ("NoSuchName", ("a",))):
            for value in values:
                yield case("text", hashed(name), text(value), by=by)
        for name, values in (("ReleaseSprite2D", []), ("SetAutoRotateVelocity", [0.75]), ("NoSuchCall", []), ("SetEnabled", [True])):
            for arguments in (pack(values), pack([True, True]), None):
                yield case("call", hashed(name), arguments, shows=face, by=by)
    for name in ("FlipX", "FlipY", "SpriteScaleTilesTexture", "Visible", "UOffset"):
        yield case("yes_or_no", hashed(name), Block(b"\1"))
    for name in ("UOffset", "VOffset", "UScale", "VScale", "UVAngleOffset", "Depth", "FlipX"):
        yield case("number", hashed(name), Block(struct.pack("<f", 0.375)))
    # from the start, from within, from past the end; without a picture; with an effect that is there
    for values in ([0.0, 8.0, True], [0.5, 8.0, False], [3.7, 5.0, True], [-1.0, 8.0, False], [2.0, 0.0, True], [1.0, 8.0], None):
        for shows in (picture(rng, frames=6), None):
            yield case("call", hashed("PlayUVAnimation"), values and pack(values), shows=shows)
    one = sprite(rng, picture(rng, frames=3))
    one.rows[0].update(m_effect_count=1, m_effects=[Object("FramesEffect", **going(one)), None, None])
    yield Case(one, hashed("PlayUVAnimation"), pack([0.1, 4.0, False]), 0x1234, None, list(FUNCTIONS).index("call"), uses=[names(), sprite_names()])


# --- how it is drawn ---
def floats(calls, at, count):
    return " ".join(f"{canonical(calls.word(at + 4 * i)):08X}" for i in range(count))


def canonical(bits):
    return 0x7FC00000 if bits & 0x7FFFFFFF > 0x7F800000 else bits


def scaled(across, down):
    """What 0x44A3F0 and the others like it make of a place, here a round part of it."""
    def answer(calls):
        for register, at, by in (("s0", 0, across), ("s1", 4, down)):
            value = struct.unpack("<f", struct.pack("<I", calls.word(calls.reg("r1") + at)))[0]
            calls.set(register, struct.unpack("<I", struct.pack("<f", value * by))[0])
    return answer


def tells(what, count):
    return lambda calls: calls.note(f"{what} {floats(calls, calls.reg('r1'), count)}")


def makes(calls):
    calls.note(f"make {calls.string(calls.word(calls.reg('r1')))} {calls.reg('r3')}")
    calls.write(calls.reg("r2"), calls.there(calls.case.arguments[1]) if calls.case.arguments[1] else 0)


def finds_drawn(calls):
    calls.note(f"find {calls.string(calls.reg('r1'))}")
    return calls.there(calls.case.arguments[2]) if calls.case.arguments[2] else 0


def starts_drawing(calls, case):
    begins(calls, Case(None))
    calls.write(0x76FFF8, 1, 7)             # a static of the function's is made already
    calls.write(STAGE + 0x2C, *struct.unpack("<2I", struct.pack("<2f", 1.5, 0.75)))


STAGE = PAGE + 0x2000
DRAWING = {**CALLS, 0x1C9F5C: finds_drawn, 0x449964: makes, 0x18C730: lambda calls: STAGE,
           0x44A3F0: scaled(0.5, 0.5), 0x44A464: scaled(0.5, 0.5), 0x44B4A8: scaled(0.25, 0.25), 0x44BBEC: scaled(2, 4), 0x44B230: scaled(1, 0.75),
           0x57F244: lambda calls: calls.note(f"shown {calls.reg('r1')}"), 0x57F458: tells("place", 3), 0x57F608: tells("size", 2), 0x57F2F4: tells("angles", 3),
           0x554638: tells("color", 4), 0x586E40: lambda calls: None}


@tested(0x00504FE4, "made = static_cast<PictureObject*>(const_cast<void*>(a)); found = static_cast<SpriteItem*>(const_cast<void*>(b)); new (&static_cast<CSprite*>(w)->m_button) std::unique_ptr<ButtonSign>, static_cast<CSprite*>(w)->m_own_texture = nullptr; w->redraw();",
        takes=("pointer", "pointer", "pointer"), calls=DRAWING, before=starts_drawing, **OURS)
def sprite_redraw_00504FE4(rng):
    def case(changes=0, by=True, made=None, found=None, shows=True, on={}, **members):
        """One that stands still and is drawn already, but for what is said."""
        there = {**dict(m_across=0, m_down=0, m_position=[0.25, -0.375], m_angle=0.0, m_size=[0.7, 0.3], m_scale=[1.5, 1.25], m_depth=2.0,
                        m_color=[0.5, 1.0, 2.0, 0.75], m_stage=2, m_enabled=1, m_visible=1, m_in_tree=1), **on}
        one = sprite(rng, **{**dict(shows=picture(rng) if shows else None, by=drawn(rng) if by else None, m_out_of_date=0, m_worked_out=there, m_changes=changes,
                                    m_autosize=0, m_texture=text("Faces.bctex").rows[0], m_frame=dict(u=0.125, v=0.25, width=0.5, height=0.3, angle=0.0),
                                    m_own=placement(rng, m_scale=[2.0, 0.6])), **members})
        return Case(one, drawn(rng) if made else None, found, uses=[container(rng, "Root", [one]), names(), sprite_names()])
    for change in (0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0xFF):
        yield case(change)
        yield case(change, m_frame=dict(u=0.0, v=0.0, width=1.0, height=1.0, angle=0.5), on=dict(m_angle=rng.choice([0.0, 0.25])))
    # not shown: off, not in the tree, hidden, clear; on no stage; without a texture
    for on in (dict(m_enabled=0), dict(m_in_tree=0), dict(m_visible=0), dict(m_color=[1.0, 1.0, 1.0, 0.0]), dict(m_color=[1.0, 1.0, 1.0, math.nan]),
               dict(m_stage=0x7FFFFFFF)):
        for by in (False, True):
            yield case(0xFF, by, True, on=on)
    yield case(0xFF, False, True, m_texture=text("").rows[0])
    # made for the first time or again, or nothing comes of it; its picture found now, or not
    for made, changed in ((True, 1), (True, 0), (False, 1)):
        for by in (False, True):
            yield case(0, by, made, m_picture_changes=changed, m_blending=1, m_smooth=1, m_turning=0.5, m_per_eye=1, m_shown_to=2, m_second_color=by)
    for found in (picture(rng, "Face", "FACES"), None):
        yield case(0, False, True, found, shows=False, m_picture_name=text("Face").rows[0])
    yield case(0x20, m_second_color=0)
    # sized by its picture, by its texture, or not
    for changed, frame_changed, shows in ((4, 0, True), (0, 2, True), (0, 2, False), (1, 0, True)):
        yield case(changed, shows=shows, m_autosize=1, m_picture_changes=frame_changed, m_own=placement(rng, m_scale=[1.0, 1.0]))
    for fit in range(4):
        yield case(0, m_picture_changes=2, m_fit_across=fit, m_fit_down=3 - fit)
        yield case(4, m_fit_across=fit, m_fit_down=(fit + 1) % 4, m_scale_repeats=1, m_flipped_across=fit == 1, m_flipped_down=fit == 2)
    yield case(0x10, m_flipped_across=1, m_flipped_down=1)


def going(one, **members):
    return {**dict(m_sprite=one, m_frames_per_second=8.0, m_speed=1.0, m_over_and_over=1, m_is_running=1, m_time=0.0, m_shown=-1), **members}


@tested(0x00516DCC, "static_cast<FramesEffect*>(static_cast<void*>(w))->step(a);", takes=("pointer", "f32"), calls=CALLS, before=begins, **OURS)
def sprite_frames_step_00516DCC(rng):
    for members in (dict(), dict(m_shown=0), dict(m_time=0.2, m_shown=1), dict(m_time=0.36), dict(m_time=0.36, m_over_and_over=0), dict(m_time=9.0),
                    dict(m_time=-1.0), dict(m_is_running=0), dict(m_frames_per_second=0.0), dict(m_speed=2.0, m_time=0.1), dict(m_frames_per_second=-8.0)):
        for shows in (3, 1, 0) if not members else (3,):
            one = sprite(rng, picture(rng, frames=shows) if shows else None)
            yield Case(Object("FramesEffect", **going(one, **members)), 1 / 60, uses=[one, names(), sprite_names()])
