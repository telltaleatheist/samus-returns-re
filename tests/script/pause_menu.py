#!/usr/bin/env python3
"""The pause menu that START opens, ours against the original's: the menu made by its script from your own dump (MSR_DUMP), its state 7 with the five buttons, state 3, the options,
the questions 19 and 20 before a restart, and the HUD's going and coming back, step by step, with what each button does and what becomes of each answer.

Stood in for: whether START may open it now (0x24FB80), the change of the game's mode, the map, the two restarts, and what she has and what is unlocked. The rest is as in hud.py.
Run by the test ledger (docs/testing.md)."""
import hud
import ingame_menu as im
import menu_scripts as ms
from ingame_menu import menu
from menu_scripts import arg, call, put, sc, text_at, uc, word

im.ROWS = (*im.ROWS, 0xB2C, 0xB8C, 0xBEC, 0xC4C, 0xCAC)
im.LATE = (*im.LATE, "restart")
TOP, BOTTOM = "TopComposition.", "BotComposition."
SMALL = (*(f"{TOP}ButtonSelect{button}{part}" for button in ("Abilities", "Status") for part in ("Base", "IconA", "IconB")),
         *(f"{BOTTOM}Button{button}{part}" for button in ("WorldMap", "Amiibo", "Preferences", "MarkersEditor", "Legend") for part in ("Base", "Icon")))
WHOLE = (*im.WHOLE, "UpperComposition", "LowerComposition", "SideComposition", "PercentComposition", *(TOP + name for name in ("LabelTitleAlt", "StandardOrnamentTL", "StandardOrnamentTR")), *SMALL)
im.WHOLE = WHOLE
unlocked = [0]


def reads_board():
    if text_at(word(word(arg(2)))) == "AMIIBO_MENU_UNLOCKED":
        uc.mem_write(arg(3), bytes(unlocked))
    return 0


def make():
    hud.make()
    stands = {0x16C948: im.sound, 0x24FB80: lambda: 1, 0x24F168: im.told(lambda: "mode MAP_MENU"), 0x1EDC10: reads_board, 0x27067C: im.told(lambda: "restart from the checkpoint"),
              0x270CB8: im.told(lambda: "restart from the save"), **dict.fromkeys((0x485FD0, 0x46DB44, 0x49D7E4, 0x47AD90, 0x5CCF9C, 0x5CD3B0), lambda: 0)}
    put(word(word(ms.DEVICES)), 0x6E6B88)             # a pad with nothing held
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


ms.COMMANDS.update({"pause": make, "pause_knows": knows, "pause_side": side, "pause_alone": lambda: None})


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


if __name__ == "__main__":
    ms.compare(commands(), True)
