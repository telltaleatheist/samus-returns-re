#!/usr/bin/env python3
"""The pause menu's two questions after Samus's death, ours against the original's: the menu made by its script from your own dump (MSR_DUMP),
the ways into and out of the states 25 and 6, all that they show, step by step, what the buttons do there, and what becomes of each answer.

The original runs in Unicorn with what menu_scripts.py sets up for it. Run by the test ledger (docs/testing.md)."""
import struct

import menu_scripts as ms
from menu_scripts import GAME, MENUS, allocate, arg, call, out, put, sc, signed, text_at, uc, word

ms.WIDGETS = (*ms.WIDGETS, 0x6A1490, 0x5F4704)   # the static initializers of CHUD and CIngameMenu
INGAME = allocate(0x100)
AFTER_DEATH, ROWS = 25, (0xFE8, 0x1048, 0x10A8, 0x1108)

# The HUD's own work, which reads the whole game: its container's is done in its place.
OWN = {}
for own, base in (0x4FB1E8, 0x4F07EC), (0x4FC894, 0x4F1150), (0x4F6D5C, 0x4F0098), (0x4FC7AC, 0x4A8408):
    OWN[own] = uc.hook_add(sc.UC_HOOK_CODE, lambda *a: uc.reg_write(sc.PC, a[-1]), user_data=base, begin=own, end=own)


def fades_out():
    seconds, alpha = (uc.reg_read(sc.S0 + i) for i in range(2))
    if alpha != 0x3F800000:
        raise SystemExit("the picture doesn't fade out whole")
    out.append(f"fades out {seconds:08x} {word(arg(1)):08x} {word(arg(1) + 4):08x} {word(arg(1) + 8):08x}\n")
    return 0


def sound():
    out.append(f"call 16c948 {ms.sound_told(None)}\n")
    return 0


def told(what):
    def tell():
        out.append(what() + "\n")
        return 0
    return tell


# What becomes of the sounds is left out in ours. The renderer says that a cutscene plays, so that the menu rests.
sc.CALLED[0x16C948] = sound   # which menu_scripts.py has hooked
for address, does in {0x14369C: fades_out, 0x13FA98: lambda: 1, 0x250980: told(lambda: "end is over"), 0x24F23C: told(lambda: "goes on"),
                      0x12F7C8: told(lambda: f"mode {text_at(word(arg(1)))}"),
                      **dict.fromkeys((0x1BCF10, 0x1510D8, 0x57A988, 0x172CA4, 0x51CA14), lambda: 0)}.items():
    sc.CALLED[address] = does
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def menu():
    return word(word(INGAME + 0x60) + 8)


parts = {}                                       # as they were found, until the menu is made anew


def make():
    parts.clear()
    uc.mem_write(INGAME, bytes(0x100))
    call(0x250CAC, INGAME)


def go(state, by_a, at_once, waits_longer):
    call(0x49E630, menu(), state, by_a, at_once, waits_longer)


def rest():
    call(0x451400, menu())


def color_top(*color):
    at = allocate(16)
    uc.mem_write(at, struct.pack("<4f", *color))
    call(0x47A678, menu(), at)


BUTTONS = {"a": 0x44FD3C, "b": 0x49E5B0, "start": 0x488C30, "r": 0x476DD0, "l": 0x476C04, "left": 0x484FD4, "right": 0x488A0C, "up": 0x4796E0, "down": 0x484368}


def press(button):
    event = allocate(0x20)
    uc.mem_write(event, bytes(0x20))
    call(BUTTONS[button], menu(), event)
    out.append(f"stopped {uc.mem_read(event + 0xE, 1)[0]}\n")
    kept()


def keeps(number):
    """What was kept while the menu went from one state to the next, by its number, and what is done with it (0x471904)."""
    put(menu() + 0x14C, number)
    call(0x471904, menu())
    kept()


def came_from(state):
    put(menu() + 0x138, state)


def row(number, at_once, accepted, down):
    call(0x474468, menu(), menu() + ROWS[number], at_once, accepted, down)


# Whole: what the two states move, color and write. The others: whether they are there.
SCREEN = "CircleBackground", "BackgroundLogo", "TopScreenFade", "TopComposition", "BotComposition", "MidComposition"
TOP, INFO = "TopComposition.", "TopComposition.UpperButtonlessInfoComposition"
BOTTOM = [f"BotComposition.{name}" for name in ("ButtonOrnament", "StandardOrnamentBL", "StandardOrnamentBR", *(
    f"ButtonSelect{button}{part}" for button in ("Back", "Accept") for part in ("Base", "IconA", "IconB")))]
MIDDLE = [f"MidComposition.{name}" for name in ("LabelInfo", "SelectionHighlightTop", "SelectionHighlightBot", *(
    f"ButtonMenuBig{i}{part}" for i in range(1, 5) for part in ("Base", "Label")))]
WHOLE = (*SCREEN, INFO, f"{INFO}.LabelTitle", f"{INFO}.TopButtonlessLeftComposition", f"{INFO}.TopButtonlessRightComposition", *BOTTOM, *MIDDLE)
OTHERS = ("UpperComposition", "LowerComposition", "SideComposition", "PercentComposition", "PopUpBotComposition", "AmiiboReader",
          *(TOP + name for name in ("LabelTitleAlt", "OrnamentRight", "OrnamentLeft", "StatusData", "StandardOrnamentTL", "StandardOrnamentTR", "AmiiboTitle", *(
              f"ButtonSelect{button}{part}" for button in ("Abilities", "Status", "MapRight", "MapLeft", "AmiiboHelpLeft", "AmiiboHelpRight")
              for part in ("Base", "IconA", "IconB")))),
          *(f"BotComposition.{name}" for name in ("LabelInfoBig", "MenuTextIndicator", "LabelTuto", "TeleporterSelectButtons", "DescriptionOrnament01",
                                                  "DescriptionOrnament02",
                                                  "NumMarkers", "NumMarkersFlare", "MarkersComposition", "MarkerComposition", "MarkerCell", "DeleteComposition", *(
              f"{button}{part}" for button in ("ButtonSelectMarkers", "ButtonWorldMap", "ButtonAmiibo", "ButtonPreferences", "ButtonMarkersEditor", "ButtonLegend")
              for part in ("Base", "Icon")), *(f"ButtonSelect{way}{part}" for way in ("Up", "Down") for part in ("Base", "IconA", "IconB")))),
          *(f"MidComposition.{name}" for name in ("AbilitiesCore", "WorldMapComposition", "StatusCore", "ControlsComposition")))


def part(path):
    if path not in parts:
        parts[path] = ms.find_path(f"IngameMenuRoot.IngameMenuComposition.{path}")
    if not parts[path]:
        raise SystemExit(f"the original has no {path}")
    return parts[path]


def look(*paths):
    for path in paths:
        at = part(path)
        kind, on = text_at(word(ms.slot(at, 8))), uc.mem_read(at + 0x84, 1)[0]
        said = f"{path} {on} {word(at + 0x48)} {word(at + 0x4C)} {signed(word(at + 0x80))}"
        said += "".join(f" {word(at + o):08x}" for o in (0x50, 0x54, 0x58, 0x5C, 0x60, 0x70, 0x74, 0x78, 0x7C))
        if kind == "CSprite":
            flags = uc.mem_read(at + 0x15D, 5)
            said += f" '{text_at(word(at + 0x140))}' {flags[0]}{flags[1]}{flags[4]} {signed(word(at + 0xDC))}"
        elif kind == "CLabel":
            said += f" {ms.swapped(ms.wide(at + 0x108))} {uc.mem_read(at + 0x198, 1)[0]}"
        elif kind == "CText":
            said += f" {ms.swapped(ms.wide(at + 0x128))}"
        out.append(said + "\n")


# These a step shows from now on, as the probe does.
looked = WHOLE


def look_at(*paths):
    global looked
    looked = paths
    look(*paths)


def tells(on):
    call(0x49A2C8 if on else 0x499D34, menu())


def others(*paths):
    out.append("there " + "".join(str(uc.mem_read(part(path) + 0x84, 1)[0]) for path in paths) + "\n")


def kept():
    at = menu()
    chosen = word(at + 0x2488)
    out.append("menu " + " ".join(str(signed(word(at + o))) for o in (0x134, 0x138, 0x13C, 0x148, 0x14C)) + " "
               + "".join(str(uc.mem_read(at + o, 1)[0]) for o in (0x140, 0x141, 0x142, 0x150, 0x2400))
               + "".join(f" {word(at + o):08x}" for o in (0x144, 0x23FC, 0x2498, 0x249C))
               + f" {ROWS.index(chosen - at) if chosen else -1} {int(word(word(MENUS) + 0x270) and word(word(word(MENUS) + 0x270) + 8) == at)}\n")
    for hint in 0x964, 0x9FC:
        out.append(f"hint {word(at + hint + 0xC) & 0xFFFF:x} {word(at + hint + 0x10):08x}\n")


# What the probe sees of ours only once a step is over, in its order.
LATE = "goes on", "end is over", "mode", "fades out"


def steps(count):
    for _ in range(count):
        before = len(out)
        call(0x49DFDC, menu(), floats=struct.unpack("<I", struct.pack("<f", 0.0625)))   # which it doesn't go by
        said = out[before:]
        out[before:] = [one for one in said if not one.startswith(LATE)] + [one for late in LATE for one in said if one.startswith(late)]
        kept()
        look(*looked)


ms.COMMANDS.update({"ingame": make, "ingame_go": go, "ingame_from": came_from, "ingame_row": row, "ingame_look": look_at, "ingame_tells": tells, "ingame_others": others,
                    "ingame_kept": kept, "ingame_steps": steps, "ingame_rest": rest, "ingame_top": color_top, "ingame_press": press, "ingame_keeps": keeps})


# Each of the HUD's functions is there for scripts, and one that isn't its own isn't.
FUNCTIONS = b"""local hud = GUI.GetDisplayObject('IngameMenuRoot.IngameMenuComposition')
for name in ('LockEnabled UnlockEnabled UpdateAbilitySelector UpdateDNACounter UpdateSecondaryGunsInfo UpdateWeaponsSelector OnPlayerDead OnPlayerRevived UpdatePlayerEnergy '..
  'UpdatePlayerMaxEnergy OnContinuousDamageStart OnContinuousDamageEnd ResetContinuousDamage StartImpactDamageAnimation UpdatePlayerSpecialEnergy GetChild Nothing'):gmatch('%a+') do
  print(name, pcall(function() return type(hud[name]) end))
end"""


def commands():
    everything = ("ingame_look", *WHOLE), ("ingame_others", *OTHERS)
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "ingame",
    yield "file", "hud_functions.lc", FUNCTIONS
    yield "run", "hud_functions.lua"
    yield "ingame_kept",
    yield from everything
    # Shown once play is over, with a moment to rest in, and another row chosen, back and forth and then accepted.
    yield "ingame_go", AFTER_DEATH, 1, 0, 1
    yield "ingame_steps", 60
    yield from everything
    for number, accepted, down, then in (1, 0, 1, 3), (0, 0, 0, 6), (1, 0, 1, 12), (1, 1, 0, 0):
        yield "ingame_row", number, 0, accepted, down
        yield "ingame_steps", then
    # Is the player sure, no; and again, yes.
    yield "ingame_go", 6, 1, 0, 1
    yield "ingame_steps", 40
    yield from everything
    yield "ingame_go", AFTER_DEATH, 0, 0, 1
    yield "ingame_steps", 30
    yield from everything
    yield "ingame_go", 6, 1, 0, 0
    yield "ingame_steps", 24
    yield "ingame_row", 0, 0, 1, 0
    yield "ingame_go", 1, 0, 0, 1
    yield "ingame_steps", 19   # it leaves the game with each step at rest
    yield from everything
    # On with the game, at once and by a change; and the second question by another way than the first.
    yield "ingame_go", AFTER_DEATH, 0, 1, 0
    yield "ingame_steps", 5
    yield "ingame_go", 1, 1, 0, 0
    yield "ingame_steps", 9
    yield from everything
    yield "ingame_go", 6, 0, 1, 0
    yield "ingame_steps", 3
    yield "ingame_go", 1, 0, 0, 1
    yield "ingame_steps", 16
    yield "ingame_from", 3   # as after a state that isn't one of these: all that play shows comes back
    yield "ingame_go", 1, 0, 1, 0
    yield "ingame_kept",
    yield from everything
    yield from by_the_buttons()


    yield from start_skips()
    yield from after_the_ending()


POP_UP = ("PopUpBotComposition", *(f"PopUpBotComposition.{name}" for name in ("PopUpMessage", "ButtonSelectAcceptBase", "ButtonSelectAcceptIconA", "ButtonSelectAcceptIconB")))


# The two messages of the first finished game, and then the title: accepted once they are there, as they come, and with other buttons tried.
def after_the_ending():
    seen = "TopComposition", "BotComposition", "MidComposition", "CircleBackground", "TopScreenFade", *POP_UP
    everything = ("ingame_look", *WHOLE, *POP_UP), ("ingame_others", *OTHERS)
    for early, at_once in (0, 0), (1, 0), (0, 1):
        yield "ingame_look", *seen
        yield "ingame_go", 28, 1, at_once, 1
        yield "ingame_steps", 11
        yield "ingame_press", "a"                            # in the first message's coming, or while the menu still leaves state 28
        yield "ingame_steps", 5 if early else 26
        yield from everything
        yield "ingame_look", *seen
        for button in () if early else BUTTONS:              # only A does anything
            if button != "a":
                yield "ingame_press", button
        yield "ingame_steps", 3
        yield "ingame_press", "a"
        yield "ingame_steps", 4
        yield "ingame_press", "a"                            # as it goes
        yield "ingame_steps", 30
        yield from everything
        yield "ingame_look", *seen
        yield "ingame_press", "a"
        yield "ingame_steps", 40                             # it leaves the game with each step at rest
        yield from everything
        yield "ingame_go", 6, 1, 1, 0                        # and the title is asked for in the other way only after that question
        yield "ingame_steps", 2
        yield "ingame_go", 1, 0, 1, 0
        yield "ingame_steps", 1
        yield "ingame_from", 3
        yield "ingame_go", 1, 0, 1, 0
        yield "ingame_steps", 2


# The text that START skips a cutscene: it comes, is there and goes; and goes at once when the menu leaves play.
def start_skips():
    yield "ingame_look", "PressStartToSkip", "BackgroundLogo", "TopScreenFade", "MidComposition"   # the probe wants four
    for on, count in (1, 24), (0, 6), (1, 4), (0, 24), (1, 12):
        yield "ingame_tells", on
        yield "ingame_steps", count
    yield "ingame_go", AFTER_DEATH, 1, 0, 1
    yield "ingame_steps", 20
    yield "ingame_look", *WHOLE
    yield "ingame_go", 1, 0, 1, 0
    yield "ingame_steps", 2


def by_the_buttons():
    everything = ("ingame_look", *WHOLE), ("ingame_others", *OTHERS)
    def presses(*buttons):
        for button in buttons:
            yield "ingame_press", button
            yield "ingame_steps", 2
    for button in BUTTONS:                                   # at rest none does anything
        yield "ingame_press", button
    yield "ingame_rest",
    for color in (1, 1, 1, 0.25), (0, 0.5, 1, 1):            # what her end does before it asks
        yield "ingame_top", *color
        yield "ingame_look", *WHOLE
    yield "ingame_go", AFTER_DEATH, 1, 0, 1
    yield "ingame_steps", 4
    yield "ingame_press", "a"                                # while the menu leaves the old state nothing is kept
    yield "ingame_steps", 8
    yield "ingame_press", "l"                                # and as the new one comes only the first
    yield "ingame_press", "down"
    yield "ingame_steps", 10
    yield from presses("up", "up", "up", "down", "down", "down", "b", "l", "r", "left", "right", "start")
    yield "ingame_press", "a"                                # to leave
    yield "ingame_steps", 12
    yield "ingame_press", "up"                               # kept until the second question is there
    yield "ingame_steps", 10
    yield from presses("down", "down", "up", "l", "left")
    yield "ingame_press", "a"                                # no
    yield "ingame_steps", 24
    yield "ingame_press", "a"                                # to leave once more, and back
    yield "ingame_steps", 12
    yield "ingame_press", "b"
    yield "ingame_steps", 40
    yield "ingame_press", "a"                                # and then really
    yield "ingame_steps", 24
    yield "ingame_press", "up"
    yield "ingame_steps", 3
    yield "ingame_press", "a"
    yield "ingame_steps", 20
    yield from everything
    yield "ingame_go", AFTER_DEATH, 1, 0, 1                  # or on with the game
    yield "ingame_steps", 24
    yield "ingame_press", "up"
    yield "ingame_steps", 3
    yield "ingame_press", "a"
    yield "ingame_steps", 24
    yield from everything
    yield "ingame_go", AFTER_DEATH, 1, 1, 1
    yield "ingame_steps", 4
    yield "ingame_rest",
    yield "ingame_steps", 20


if __name__ == "__main__":
    ms.compare(commands(), True)
