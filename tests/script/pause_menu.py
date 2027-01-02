#!/usr/bin/env python3
"""The pause menu that START opens, ours against the original's: the menu made by its script from your own dump (MSR_DUMP), its state 7 with the five buttons, state 3, the options,
the questions 19 and 20 before a restart, and the HUD's going and coming back, step by step, with what each button does and what becomes of each answer.

The map names its area and says what was found in it and how many marks are on it (0x46DB44, 0x485FD0), for each of the nine, one that isn't among them, and none.

Stood in for: whether START may open it now (0x24FB80), the change of the game's mode, the rest of the map, the two restarts, and what she has and what is unlocked. The rest is as in hud.py.
Run by the test ledger (docs/testing.md)."""
import hud
import ingame_menu as im
import menu_scripts as ms
from ingame_menu import menu
from menu_scripts import allocate, arg, call, name_id, put, sc, text_at, uc, word

im.ROWS = (*im.ROWS, 0xB2C, 0xB8C, 0xBEC, 0xC4C, 0xCAC)
im.LATE = (*im.LATE, "restart")
TOP, BOTTOM = "TopComposition.", "BotComposition."
SMALL = (*(f"{TOP}ButtonSelect{button}{part}" for button in ("Abilities", "Status") for part in ("Base", "IconA", "IconB")),
         *(f"{BOTTOM}Button{button}{part}" for button in ("WorldMap", "Amiibo", "Preferences", "MarkersEditor", "Legend") for part in ("Base", "Icon")))
WHOLE = (*im.WHOLE, "UpperComposition", "LowerComposition", "SideComposition", "PercentComposition", "PercentComposition.PercentLabel", "PercentComposition.PlacedMarkersLabel", *(TOP + name for name in ("LabelTitleAlt", "StandardOrnamentTL", "StandardOrnamentTR")), *SMALL)
im.WHOLE = WHOLE
unlocked = [0]
MAP, SHOWN, FILE, KEPT = (allocate(size) for size in (0x400, 0x240, 0xA4, 0x10))
AREAS = {"s000_surface": "SURFACE", "s010_area1": "AREA_1", "s020_area2": "AREA_2", "s030_area3": "AREA_3", "s040_area4": "AREA_4", "s060_area6": "AREA_5", "s070_area7": "AREA_6",
         "s090_area9": "AREA_7", "s100_area10": "AREA_8"}
OF_AREAS = 0x708C04, 0x708C08, 0x708C0C, 0x708C18, 0x708C24, 0x708C2C, 0x708C38, 0x708C3C, 0x708C40
OF_TITLES = 0x707A64, 0x707A24, 0x707A2C, 0x707A34, 0x707A3C, 0x707A44, 0x707A4C, 0x707A54, 0x707A5C


def reads_board():
    if text_at(word(word(arg(2)))) == "AMIIBO_MENU_UNLOCKED":
        uc.mem_write(arg(3), bytes(unlocked))
    return 0


def make():
    hud.make()
    stands = {0x16C948: im.sound, 0x24FB80: lambda: 1, 0x24F168: im.told(lambda: "mode MAP_MENU"), 0x1EDC10: reads_board, 0x27067C: im.told(lambda: "restart from the checkpoint"),
              0x270CB8: im.told(lambda: "restart from the save"), **dict.fromkeys((0x49D7E4, 0x47AD90, 0x5CCF9C, 0x5CD3B0), lambda: 0)}
    names = {0x707C38: "_PROGRESS", 0x707C9C: "#SCENARIO_", **dict(zip(OF_AREAS, AREAS)), **dict(zip(OF_TITLES, (f"#GUI_AREA_{name}_TITLE" for name in AREAS.values())))}
    for at, name in names.items():
        put(at, word(name_id(name)))
    put(word(ms.GAME) + 0x318, SCENARIO := allocate(0x20))
    put(SCENARIO + 0xC, word(name_id("s010_area1")))
    put(word(word(ms.DEVICES)), 0x6E6B88)             # a pad with nothing held
    uc.mem_write(word(ms.TEXTS) + 0x3D, b"\1")        # started, with no texts: a key comes out as itself
    for address, does in stands.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def knows(pulse, amiibo):
    hud.amounts["ITEM_SPECIAL_ENERGY_SCANNING_PULSE"], unlocked[0] = pulse, amiibo


def side(forward):
    call(0x495E64 if forward else 0x492610, menu())
    im.kept()


def has_map(*at):
    """While the two functions run that read the map, and not for the rest, which moves and draws it."""
    if at[1] == 0x485FD0:
        others[:] = [word(menu() + 0x550)]
    put(menu() + 0x550, KEPT if at[1] == 0x485FD0 else others[0])


others = []
for reads in 0x485FD0, 0x49FC44:                  # up to where the state's entrance goes on
    uc.hook_add(sc.UC_HOOK_CODE, has_map, begin=reads, end=reads)


def shows(area, found, *marks):
    """The map of the level that is there; without an area there is none."""
    put(FILE + 8, word(name_id(area or "none")))
    put(SHOWN + 0x134, FILE)
    uc.mem_write(SHOWN + 0x1E0, bytes(marks))
    put(MAP + 0x1D8, SHOWN if area else 0)
    put(KEPT + 8, MAP)
    call(0x503A44, im.part(TOP + "LabelTitleAlt"), word(name_id("-")))   # without the game's texts a key is an empty one, and a text that stays as it was isn't taken
    if area:
        at, value = allocate(4), allocate(4)
        put(at, word(word(name_id("GAME")) + 0x10))
        put(value, found)
        call(0x1DB444, word(ms.GAME) + 0x4A8, at, name_id(area + "_PROGRESS"), value)


ms.COMMANDS.update({"pause_map": shows, "pause": make, "pause_knows": knows, "pause_side": side, "pause_alone": lambda: None, "pause_alone_unlocks": lambda alone: uc.mem_write(im.menu() + 0x24D8, bytes([alone]))})


def commands():
    everything = ("ingame_look", *WHOLE), ("ingame_others", *im.OTHERS)

    def presses(*buttons, then=24):
        for button in buttons:
            yield "ingame_press", button
            yield "ingame_steps", then

    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "pause",
    yield "hud_life", 99, 99
    yield "hud_fires", "-", 0, 0, 0, 0, 0, 0
    yield "pause_knows", 0, 0
    yield "pause_map", "", 0
    yield from everything
    yield "hud_play",
    yield "ingame_steps", 30
    yield from presses("a", "b", "l", "r", then=1)           # none of these does anything in play
    yield "ingame_press", "start"                            # opened and closed
    yield "ingame_steps", 6
    yield "ingame_press", "start"                            # nothing is kept as play makes way
    yield "ingame_steps", 40
    yield from everything
    yield from presses("start")
    yield from everything
    yield from presses("start")
    for forward in (1, 1, 1, 1, 0, 0, 0, 0, 0):              # all around, both ways
        yield "pause_side", forward
        yield "ingame_steps", 3
    yield from presses("b")
    yield from everything
    # While the panels are locked it isn't opened. What locks them as the pause menu is there is over with it, whoever was to unlock them.
    for lit in (0, 0, 0, 0), (1, 1, 1, 1):
        yield "hud_lock", *lit
        yield from presses("start", then=3)
        yield from everything
        yield "hud_lock",
    yield from presses("start")
    yield "hud_lock", 0, 1, 0, 0
    yield "pause_alone_unlocks", 1
    yield from presses("start")
    yield "hud_lock", 1
    yield from everything
    # Each area, from nothing found to all of it.
    counts = 14, 14, 18, 21, 21, 23, 12, 13, 14
    for area, there_are, found in *((area, n, i) for i, (area, n) in enumerate(zip(AREAS, counts))), *((area, n, n) for area, n in zip(AREAS, counts)), ("s110_surfaceb", 0, 1), ("", 0, 0):
        yield "pause_map", area, found, *(0x80 * (i < found) + i % 3 for i in range(10))
        yield "ingame_press", "start"
        yield "ingame_steps", 24
        yield "ingame_look", TOP + "LabelTitleAlt", "PercentComposition", "PercentComposition.PercentLabel", "PercentComposition.PlacedMarkersLabel"
        yield from presses("start")
    # With the Scan Pulse and the amiibo's page, and a side that is asked for as it comes.
    yield "pause_knows", 1, 1
    yield "ingame_press", "start"
    yield "ingame_steps", 11
    yield "pause_side", 1
    yield "pause_side", 0
    yield "ingame_steps", 14
    yield from everything
    for forward in (1, 1, 1, 1, 1, 0, 0, 0, 0, 0):
        yield "pause_side", forward
        yield "ingame_steps", 2
    yield "ingame_go", 3, 1, 0, 1                            # to the options and back
    yield "ingame_steps", 24
    yield from everything
    yield from presses("up", "down", "down", "down", "up", then=3)
    yield from presses("b")
    yield from everything
    yield "ingame_go", 3, 1, 0, 1
    yield "ingame_steps", 24
    # Each question: no by the button, and by B.
    for row in 1, 2, 3:
        for how in ("up", "down", "a"), ("b",):
            yield "ingame_row", row, 0, 0, 1
            yield "ingame_steps", 5
            yield from presses("a")
            yield from everything
            yield from presses(*how)
            yield from everything
    # And yes, to the two restarts.
    for row in 1, 2:
        yield "ingame_go", 3, 1, 1, 0
        yield "ingame_steps", 4
        yield "ingame_row", row, 0, 0, 1
        yield "ingame_steps", 4
        yield from presses("a")
        yield from presses("up", then=3)
        yield "pause_alone",
        yield from presses("a", then=36)
        yield "hud_life", 99, 99
        yield from everything
        yield "hud_play",
        yield "ingame_steps", 30
    # Each input that the menu keeps, done in each of its states; the numbers between them are for nothing, or for touches, which ours leaves out. And as the menu still goes to that state, where none is done.
    yield "pause_knows", 1, 1                                # ours forgot it with the restart
    for state in 2, 7, 3, 19, 20:
        for number in 0, 1, 2, 3, 9, 10, 17, 18, 19, 20, 21, 24, 26, 27, 30:
            if state == 7 and number in (1, 9, 10):          # to the pages, which status_page.py and world_map_page.py have
                continue
            yield "ingame_go", 2, 0, 1, 0
            yield "ingame_steps", 2
            if state != 2:
                yield "ingame_go", 7, 1, 1, 0
                yield "ingame_steps", 2
            if state not in (2, 7):
                yield "ingame_go", state, 1, 1, 0
                yield "ingame_steps", 2
            if state == 3 and number == 1:                   # the first is the page for the controls, which ours has its own of
                yield "ingame_row", 1, 1, 0, 1
            yield "ingame_keeps", number
            yield "ingame_steps", 3
            yield "ingame_keeps", number
            yield "ingame_steps", 24


if __name__ == "__main__":
    ms.compare(commands(), True)
