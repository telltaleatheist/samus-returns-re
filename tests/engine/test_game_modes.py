"""The nine modes against the original's: how each is made, and their short functions."""
import itertools

from engine.game_object_calls import CAMERA, CONTROLLER_CLASS, FREE_CAMERA, tested, text
from harness.differential import Case, Object

NONE = [None] * 4
CREATED = {"IngameMode": 0x115270, "MainMenuMode": 0x11EE84, "IngameMenuMode": 0x11F0A4, "MapMenuMode": 0x117ECC,
           "CutsceneMode": 0x11ECB4,
           "CreditsMode": 0x115D14, "IntroLogosMode": 0x11F100, "RecoveryMode": 0x11EF5C, "LoadingMode": 0x117E34}

# What the original leaves as it was until the mode is entered, and ours sets at once.
LEFT = {"CreditsMode": dict(m_first_wait=0.0, m_has_stepped=False, m_names_are_over=False, m_background=None, m_logo=None, m_scene=-1, m_cover_comes=False, m_cover_goes=False, m_cover_seconds=0.0, m_scene_seconds=0.0, m_next=0, m_last=None, m_shows_skip=False,
                             m_shows_time=False, m_as_hard=False, m_as_fusion=False, m_as_zero=False, m_without_helmet=False, m_picture=0, m_goes_to_picture=False, m_letters=0, m_picture_seconds=0.0,
                             m_clear_time=None, m_time_text=None, m_see_you=None, m_picture_step=0)}


def made(kind, address):
    def cases(rng):
        yield Case(Object(kind, **LEFT.get(kind, {})), *NONE)
    cases.__name__ = f"mode_new_{kind}_{address:08X}"
    tested(address, {}, f"return new (g) {kind};", takes=("pointer",),
           returns="pointer", before=None)(cases)


for kind, address in CREATED.items():
    made(kind, address)


def short(address, kind, call, *, returns="void", calls=None, answers=({},), **members):
    """A test of a mode's function without arguments, with every mix of the members' values."""
    def cases(rng):
        for values in itertools.product(*members.values()):
            for given in answers:
                yield Case(Object(kind, m_name=text("NAME"), **dict(zip(members, values))), *NONE, answers=given)
    cases.__name__ = f"mode_{call.split('(')[0]}_{kind}_{address:08X}"
    text_of_call = f"reinterpret_cast<{kind}*>(g)->{call};"
    tested(address, calls or {}, text_of_call if returns == "void" else f"return {text_of_call}", takes=("pointer",),
           returns=returns)(cases)


BOTH = (0, 1)
short(0x002A6554, "CutsceneMode", "toggle_pause()", returns="bool", m_paused=BOTH)
short(0x002726FC, "LoadingMode", "toggle_pause()", returns="bool", m_paused=BOTH)
short(0x002A6F3C, "CutsceneMode", "is_paused()", returns="bool", m_paused=BOTH)
short(0x00272BD4, "LoadingMode", "is_paused()", returns="bool", m_paused=BOTH)
short(0x002ADE24, "MainMenuMode", "set_up()", m_hears_start=BOTH, m48=(text("before"),))
short(0x0025DDB8, "CreditsMode", "set_up()", m_hears_start=BOTH)

MENUS = {0x0044A2FC: lambda calls: calls.given("menus_pause_game")}
short(0x00251BF0, "IngameMode", "is_paused()", returns="bool", calls=MENUS, m_paused=BOTH,
      answers=[{"menus_pause_game": [n]} for n in BOTH])


def world_moves(calls):
    calls.expect("last argument", calls.reg("r2"), 0)
    calls.note(f"let_world_move {calls.reg('r1')}")


short(0x0024F0B0, "IngameMode", "toggle_pause()", returns="bool", m_paused=BOTH,
      calls={**MENUS, 0x001802CC: lambda calls: CAMERA if calls.given("free_camera_has_controls") else 0,
             0x001826E8: lambda calls: CAMERA,
             CONTROLLER_CLASS: lambda calls: FREE_CAMERA, 0x0011F074: lambda calls: FREE_CAMERA if calls.given("other_camera") == 0 else 1,
             0x005E1160: lambda calls: 2,          # neither shown nor hidden: ours is told every time
             0x0019B2E4: world_moves},
      answers=[{"menus_pause_game": [a], "free_camera_has_controls": [b], "other_camera": [c]} for a, b,
               c in itertools.product(BOTH, repeat=3)])
