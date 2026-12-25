"""A widget's values set and read by name, and the setting up, against the original's."""
import struct

from base.named_values import stream
from engine.calls import PAGE
from harness.differential import Array, Block, Case, Name, Object
from harness.memory import name_place
from menus import listening
from menus.names import GLUE as NAMES_GLUE, PLACES, fill, hashed, names
from menus.made_effects import MAKERS
from menus.widgets import container, tested, text, widget

GLUE = '#include "game/menus/effects.h"\n' + NAMES_GLUE + listening.GLUE
RECORD = PAGE + 0x3000


def stage_called(calls):
    calls.note(f"stage_called {calls.text(calls.word(calls.word(calls.reg('r1'))))}")
    number = calls.given("stage")
    calls.write(RECORD, 0, number)
    return RECORD if number else 0


def stage_name(calls):
    calls.note(f"stage_name {calls.reg('r1') - (calls.reg('r1') >> 31 << 32)}")
    calls.write(RECORD, name_place(hashed("Down")))
    return RECORD if calls.given("stage_name") else 0


def touch_shape(calls):
    calls.note(f"touch_shape {calls.reg('r1'):08X}")
    return 0


CALLS = {**listening.CALLS, 0x44C880: stage_called, 0x18C730: stage_name, 0x44BB80: touch_shape}


def family(rng):
    """A widget two below a root, with some effects at work."""
    one = widget(rng, "One", "Listening", m_touch_shape=rng.choice([None, Object("TouchShape", m_any=1)]))
    running = rng.sample(MAKERS, rng.randrange(3))
    one.rows[0].update(m_effect_count=len(running), m_effects=[*(m(rng, one) for m in running), *[None] * (3 - len(running))])
    if rng.random() < 0.2:
        one.rows[0]["m_own"]["m_stage"] = -1
    if rng.random() < 0.2:
        return one, one
    root = container(rng, "Root", [container(rng, "Box", [one])])
    return one, root


def property_test(address, call, value, name, known, takes=("pointer", "u32", "pointer"), returns="bool"):
    """Every name once, those it knows three times."""
    def cases(rng):
        for prop in (*PLACES, "NoSuchName", "enabled"):
            for _ in range(3 if prop in known else 1):
                one, root = family(rng)
                yield Case(one, hashed(prop), value(rng, one.rows[0]), uses=[root, names()],
                           answers={"stage": [rng.choice([0, 1, 2])], "stage_name": [rng.randrange(2)]})
    cases.__name__ = f"property_{name}_{address:08X}"
    return tested(address, call, takes=takes, returns=returns, calls=CALLS, before=fill, more_glue=GLUE)(cases)


NUMBERS = [n for n in PLACES if n[-1] in "XYRGBA" and not n.startswith(("Global", "Scaled"))] + ["Depth", "Angle", "Blink", "TimeToDisableBlink", "FadeTime"]


def a_float(rng, one):
    own = one["m_own"]
    return Block(struct.pack("<f", rng.choice([0.0, 0.5, 1.0, -1.0, rng.uniform(-2, 2), *own["m_position"], *own["m_size"], *own["m_scale"]])))


def a_text(rng, _one):
    return text(rng.choice(["", "Down", "Up", "Selected"]))


property_test(0x004A60C8, "return w->set_property(a, *static_cast<const bool*>(b));", lambda rng, _: Block(bytes([rng.randrange(2)])), "set_yes_or_no",
              ("Enabled", "Visible", "Focusable", "DragDropEnabled", "Autosize"))
property_test(0x004A6008, "return w->set_property(a, *static_cast<const int32_t*>(b));",
              lambda rng, _: Block(struct.pack("<i", rng.randrange(-1, 4))), "set_whole_number",
              ("FocusIdx",))
property_test(0x004A6480, "return w->set_property(a, *static_cast<const float*>(b));", a_float, "set_number", NUMBERS)
property_test(0x004A6EE0, "return w->set_property(a, *static_cast<const String*>(b));", a_text, "set_text", ("StageID", "State", "ClickableAreaShapeID"))


def empty_table(rng, _one):
    return Object("NamedValues", entries_={"data_": None, "count_": 0, "room_": 0, "step_": 10, "grows_on_access_": True},
                  names_={"data_": None, "count_": 0, "room_": 0, "step_": 10, "grows_on_access_": True}, values_=stream(None))


property_test(0x004A567C, "w->get_property(a, *static_cast<NamedValues*>(const_cast<void*>(b)));", empty_table, "read",
              ("StageID", "GlobalStageID", "Parent", "Path", "FadeTime"), returns="void")


# --- set up ---
KINDS = {"b": ("Enabled", "Visible", "Focusable", "X", "Autosize"), "i": ("FocusIdx", "NoSuchName"),
         "f": ("X", "Y", "SizeX", "ScaleY", "Angle", "Enabled", "ColorR"), "s": ("StageID", "State", "X")}


def table(rng, count):
    drawn = {}
    for _ in range(count):
        kind = rng.choice("bifs")
        drawn.setdefault(rng.choice(KINDS[kind]), kind)
    entries, data = [], b""
    for prop, kind in drawn.items():
        entries.append({"id": hashed(prop), "place": len(data), "kind": ord(kind)})
        data += {"b": bytes([rng.randrange(2)]), "i": struct.pack("<i", rng.randrange(4)), "f": struct.pack("<f", rng.uniform(-1, 1)),
                 "s": rng.choice([b"Down", b"Up"]).ljust(0x100, b"\0")}[kind]
    n = len(entries)
    none = {"data_": None, "count_": 0, "room_": 0, "step_": 10, "grows_on_access_": True}
    return Object("NamedValues", entries_={**none, "data_": Array("NamedValues::Entry", entries) if n else None, "count_": n, "room_": n}, names_=none,
                  values_=stream(data if n else None))


@tested(0x004A6D68, "w->set_properties(*static_cast<NamedValues*>(const_cast<void*>(a)));", takes=("pointer", "pointer"),
        calls=CALLS, before=fill, more_glue=GLUE)
def widget_set_properties_004A6D68(rng):
    for i in range(12):
        one, root = family(rng)
        yield Case(one, table(rng, i % 6), uses=[root, names()], answers={"stage": [rng.choice([0, 1])]})


@tested(0x0018CE4C, "w->set_up(*static_cast<const StringId*>(a), static_cast<NamedValues*>(const_cast<void*>(b)));", takes=("pointer", "pointer", "pointer"),
        calls=CALLS, before=fill, more_glue=GLUE)
def widget_set_up_0018CE4C(rng):
    for i in range(12):
        one = widget(rng, rng.choice(["", "Old"]), "Listening", m_is_set_up=rng.randrange(2))
        running = rng.sample(MAKERS, rng.randrange(3))
        one.rows[0].update(m_effect_count=len(running), m_effects=[*(m(rng, one) for m in running), *[None] * (3 - len(running))])
        uses = [names(), *([container(rng, "Root", [one])] if i % 2 else [])]
        yield Case(one, Name("New"), table(rng, i % 6) if i % 4 else None, uses=uses, answers={"stage": [rng.choice([0, 1])]})
