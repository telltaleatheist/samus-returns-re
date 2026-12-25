"""A widget's functions called by name, against the original's: what they do, what they give back and how many values."""
from harness.differential import Case, Object
from menus import calling, listening
from menus.calling import POINTER, pack
from menus.names import GLUE as NAMES_GLUE, fill, hashed, names
from menus.made_effects import MAKERS
from menus.widgets import AT_ONCE, container, tested, tree, widget

GLUE = NAMES_GLUE + listening.GLUE + calling.GLUE
CALLS = {**listening.CALLS, **calling.CALLS}


def begins(calls, case):
    fill(calls)
    calls.write(POINTER, calls.there(case.arguments[4]) if case.arguments[4] else 0)


def number(rng):
    return rng.choice([0.0, 0.5, 1.0, -0.25, rng.uniform(-1, 1)])


def yes(rng):
    return rng.random() < 0.5


# what each takes: right values, a row of them for each case
OWN = {"ForceRedrawNoUpdate": lambda rng: [], "ForceRedraw": lambda rng: [], "ApplyAutosize": lambda rng: [], "GetAABB": lambda rng: [],
       "CalculateGlobalAABB": lambda rng: [], "NoSuchCall": lambda rng: [],
       "SetColor": lambda rng: [number(rng) for _ in range(4)], "setcolor": lambda rng: [number(rng) for _ in range(4)],
       "SetState": lambda rng: ["On", yes(rng)], "SetEnabled": lambda rng: [yes(rng)], "ResetCurrentState": lambda rng: [yes(rng)],
       "CleanSortKeyOverride": lambda rng: [yes(rng)], "SetSortKeyOverride": lambda rng: [rng.choice([2.5, -1.5, 7.49, 3e9, -3e9]), yes(rng)],
       "InterpolatePosTo": lambda rng: [number(rng) for _ in range(3)], "ScrollUp": lambda rng: [number(rng), number(rng)],
       "InterpolateAngTo": lambda rng: [number(rng), number(rng)], "Shake": lambda rng: [rng.choice(["s", ""]), number(rng), number(rng)],
       "SetEventHandler": lambda rng: [rng.choice(["Selected", "ActivateReleased", "", "NoSuchEvent"]), "Menu.OnIt"]}
OF_CONTAINERS = {"DestroyChildrenWithoutPreffix": lambda rng: [rng.choice(["One", "T", "", "X"])], "DestroyChildren": lambda rng: [],
                 "GetNumChildren": lambda rng: [], "LogChildren": lambda rng: [], "FindChild": lambda rng: [rng.choice(["One", "Leaf", "", "Box.One"])],
                 "FindDescendant": lambda rng: [rng.choice(["One", "Leaf", "", "Box.One"])], "SetEnabled": lambda rng: [yes(rng)], "NoSuchCall": lambda rng: []}


def given(rng, right):
    """Three times the right values, then ones of other types, then too many for the original to pass on."""
    return [*(pack(right(rng)) for _ in range(3)), pack([True, 1.0, "a"]), None]


def call_test(address):
    return tested(address, "return call(w, a, b, d);", takes=("pointer", "u32", "pointer", "u32", "pointer"), names="abed", returns="u32", calls=CALLS,
                  delete=AT_ONCE["delete"], before=begins, more_glue=GLUE)


@call_test(0x004A7010)
def call_on_a_widget_004A7010(rng):
    for name, right in OWN.items():
        for arguments in given(rng, right):
            one = widget(rng, "One", "Listening")
            made = rng.sample(MAKERS, rng.randrange(3))
            one.rows[0].update(m_effect_count=len(made), m_effects=[*(m(rng, one) for m in made), *[None] * (3 - len(made))])
            yield Case(one, hashed(name), arguments, 0x1234, None, uses=[container(rng, "Root", [one]), names()])
    for left, top, right, bottom in ((-1, -1, 1, 1), (0, 0, 1, 1), (-1, -1, 0, 0), (0.1, -1, 1, 1), (-1, 0.1, 1, 1), (-1, -1, -0.1, 1), (-1, -1, 1, -0.1)):
        one = widget(rng, "One", "Listening", m_out_of_date=False)     # the point the original looks at is at 0.25, 0.5
        one.rows[0]["m_worked_out"].update(m_across=0, m_down=0, m_angle=0.0, m_position=[0.5, 0.75], m_size=[0.5, 0.25], m_scale=[1.0, 2.0])
        yield Case(one, hashed("IsCenterInAABB"), pack([0.25 + left, 0.5 + top, 0.25 + right, 0.5 + bottom]), 0x1234, None, uses=[names()])


@call_test(0x004F0854)
def call_on_a_container_004F0854(rng):
    for name, right in OF_CONTAINERS.items():
        for arguments in given(rng, right):
            all_ = tree(rng)
            yield Case(all_[rng.choice(["Root", "Box"])], hashed(name), arguments, 0x1234, None, uses=[all_["Root"], names()])
    for to, name, what in (("Root", "New", "there"), ("Empty", "New", "there"), ("Box", "One", "there"), ("Box", "New", "gone"), ("Box", "New", "none"),
                           ("Box", "New", "too many")):
        all_ = tree(rng)
        child = widget(rng, name)
        link = None if what == "none" else Object("Link", users=1, object=None if what == "gone" else child)
        yield Case(all_[to], hashed("AddChild"), None if what == "too many" else pack([None]), 0x1234, link, uses=[all_["Root"], child, names()])
