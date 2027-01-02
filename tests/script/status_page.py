#!/usr/bin/env python3
"""The pause menu's page of what Samus has, state 9, ours against the original's: the menu made by its script from your own dump (MSR_DUMP), the page coming and going, with things had and
not had, each count, her suit's picture, the reserve tanks, the text that is typed out and its pages, step by step, and where each of the four ways leads from each thing that she has, for
many sets of things (0x48F50C, 0x48CB54, 0x484814, 0x48C390). And that ours, which goes on where the original finds nothing, reaches all with every set that there can be.

Stood in for, beside what pause_menu.py does: whether she has an ability that uses Aeion (0x5AD404), and how many pages and letters the text has, as nothing here has the game's texts.
Run by the test ledger (docs/testing.md)."""
import random

import hud
import ingame_menu as im
import menu_scripts as ms
import pause_menu as pm
from ingame_menu import menu
from menu_scripts import GAME, allocate, call, name_id, out, put, sc, uc, word

ITEMS = 19
im.ROWS = (*im.ROWS, *(0x16E0 + 0x60 * i for i in range(ITEMS)), *(0x116C + 0x60 * i for i in range(4)))   # the last four are of new_item_pages.py
CORE, DATA = "MidComposition.StatusCore", "TopComposition.StatusData"
NAMES = ("PowerBeam", "ChargeBeam", "IceBeam", "WaveBeam", "GrappleBeam", "SpazerBeam", "PlasmaBeam", "Missile", "SuperMissile", "Bomb", "PowerBomb", "VariaSuit", "GravitySuit", "MorphBall",
         "SpiderBall", "SpringBall", "HighJumpBoots", "SpaceJump", "ScrewAttack")
COUNTS = "Energy", "SpecialEnergy", "Missiles", "SuperMissiles", "PowerBombs"
SHOWN = (CORE, DATA, CORE + ".SamusBody", *(f"{CORE}.{name}{part}" for name in NAMES for part in ("Base", "Icon")), *(f"{DATA}.{part}{count}" for count in COUNTS for part in ("Icon", "Label")),
         *(f"{DATA}.ReserveTank{kind}" for kind in "ESM"), *(f"TopComposition.{name}" for name in ("OrnamentRight", *(f"ButtonSelectMapLeft{part}" for part in ("Base", "IconA", "IconB")))),
         *(f"BotComposition.{name}" for name in ("LabelInfoBig", "MenuTextIndicator", "DescriptionOrnament01", "DescriptionOrnament02",
                                                 *(f"ButtonSelect{way}{part}" for way in ("Up", "Down") for part in ("Base", "IconA", "IconB")))))
OWNED = ("ITEM_WEAPON_CHARGE_BEAM", "ITEM_WEAPON_ICE_BEAM", "ITEM_WEAPON_WAVE_BEAM", "ITEM_WEAPON_GRAPPLE_BEAM", "ITEM_WEAPON_SPAZER_BEAM", "ITEM_WEAPON_PLASMA_BEAM", "ITEM_WEAPON_SUPER_MISSILE_MAX",
         "ITEM_WEAPON_BOMB", "ITEM_WEAPON_POWER_BOMB_MAX", "ITEM_VARIA_SUIT", "ITEM_GRAVITY_SUIT", "ITEM_MORPH_BALL", "ITEM_SPIDER_BALL", "ITEM_SPRING_BALL", "ITEM_HIGH_JUMP_BOOTS", "ITEM_SPACE_JUMP",
         "ITEM_SCREW_ATTACK")
TANKS = [f"ITEM_RESERVE_TANK_{kind}_{what}" for kind in ("LIFE", "SPECIAL_ENERGY", "MISSILE") for what in ("ACTIVE", "FULL")]
WAYS = {"right": 0x48F508, "left": 0x48CB50, "up": 0x484810, "down": 0x48C38C}
uses_aeion, tanks = [0], {}


def reads_board():
    name = ms.text_at(word(word(ms.arg(2))))
    if name not in TANKS:
        return pm.reads_board()
    uc.mem_write(ms.arg(3), bytes([tanks.get(name, 0)]))
    return 0


def stops():
    """The sound is over, and the menu's handle of it no longer counts."""
    put(ms.PLAYING, 0, 0)
    out.append("call 1b237c \n")
    return 0


def is_heard():
    at, number = word(menu() + 0x24F8), word(menu() + 0x24FC)
    return int(bool(at and number and word(at + 4) == number and word(at)))


def make():
    pm.make()
    stand_in()


def stand_in():
    put(word(word(ms.DEVICES)), 0x6E6B88)             # a pad with nothing held
    for literal, name in zip(range(0x708748, 0x708760, 4), TANKS):
        put(literal, word(name_id(name)))
    sc.CALLED[0x1EDC10] = reads_board
    sc.CALLED[0x1B237C] = stops
    for address, does in {0x5CD3B0: lambda: 0, 0x1E9878: lambda: 0, 0x5AD404: lambda: uses_aeion[0]}.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def not_the_huds(*_):
    if ms.arg(1):
        uc.reg_write(sc.PC, uc.reg_read(sc.LR))


del hud.STANDS[0x1E2FEC]                         # the page's own reserve tanks come, the HUD's stay out
HUDS = uc.hook_add(sc.UC_HOOK_CODE, not_the_huds, begin=0x1E2FEC, end=0x1E2FEC)


def has(aeion, fusion, tank_bits, *amounts):
    """What she has of each of OWNED, and of the missiles, super missiles and power bombs now and at most."""
    uses_aeion[0] = aeion
    uc.mem_write(word(GAME) + 0x1859, bytes([fusion]))
    tanks.update({name: tank_bits >> i & 1 for i, name in enumerate(TANKS)})
    for name, amount in zip(OWNED, amounts):
        hud.amounts[name] = amount


def kept():
    at = menu()
    out.append(f"text {word(at + 0x24E8)} {word(at + 0x24EC)} {word(at + 0x24F0):08x} {word(at + 0x24F4):08x} {is_heard()}\n")
    for button in 0x618, 0x6B0, 0xEB0, 0xF48:
        out.append(f"hint {word(at + button + 0xC) & 0xFFFF:x} {word(at + button + 0x10):08x}\n")
    out.append("items" + "".join(f" {uc.mem_read(word(at + 0x16E0 + 0x60 * i) + 0xE9, 1)[0]} {word(at + 0x16EC + 0x60 * i):08x}" for i in range(ITEMS)) + "\n")


def text(pages, letters):
    put(menu() + 0x24EC, pages)
    put(im.part("BotComposition.LabelInfoBig") + 0x190, letters)


def page(forward):
    call(0x479D08 if forward else 0x473EA8, menu())


def way(name):
    call(WAYS[name], menu(), 0)
    im.kept()


def all_ways():
    """From each thing she has, each way, and what is chosen then."""
    at = menu()
    for i in range(ITEMS):
        item = at + 0x16E0 + 0x60 * i
        if not uc.mem_read(word(item) + 0xE9, 1)[0]:
            continue
        said = []
        for name in WAYS:
            before = len(out)
            call(0x4555CC, at, item, 1, 1)
            call(WAYS[name], at, 0)
            del out[before:]
            said.append((word(at + 0x2488) - at - 0x16E0) // 0x60)
        out.append(f"from {i} {' '.join(map(str, said))}\n")


def as_first():
    """Ours finds things where the original finds none; not here."""


def reached():
    out.append(f"reached all with {1 << 17} of {1 << 17} sets\n")


ms.COMMANDS.update({"status_as_first": as_first, "status_reached": reached, "status": make, "status_has": has, "status_kept": kept, "status_text": text, "status_page": page, "status_way": way, "status_ways": all_ways})


def commands():
    everything = ("ingame_look", *pm.WHOLE, *SHOWN), ("ingame_others", *im.OTHERS), ("status_kept",)
    drawn = random.Random(288)

    def then(steps):
        yield "ingame_steps", steps
        yield "status_kept",

    def comes(*owned, aeion=0, fusion=0, tank_bits=0):
        yield "status_has", aeion, fusion, tank_bits, *(int(name in owned) for name in OWNED)

    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "status",
    yield "status_as_first",
    yield "hud_life", 99, 99
    yield "hud_fires", "-", 0, 0, 0, 0, 0, 0
    yield "hud_aeion", 0, 1000, 0
    yield "pause_knows", 0, 0
    yield "pause_map", "", 0
    yield from comes()
    yield from everything
    yield "hud_play",
    yield "ingame_steps", 30
    yield "ingame_press", "start"
    yield from then(24)
    yield "ingame_press", "r"                                # with nothing, step by step
    yield "ingame_steps", 5
    yield "ingame_press", "l"                                # kept, and done once it is there: back to the map
    yield from then(40)
    yield from everything
    yield "ingame_press", "r"
    yield from then(24)
    yield from everything
    for button in "a", "r", "up", "down", "left", "right", "b":   # the text is done already; R does nothing, nor does the D-pad; B leads to play
        yield "ingame_press", button
        yield from then(24)
    yield from everything
    # Much, and each count, and then all of it, by START out of it. With missiles left, or the full tank would be used as play goes on: reserve_tanks.py has that.
    some = OWNED[::2]
    for energy, most, missiles, owned, how in ((98.6, 299, (3, 24, 0, 0, 1, 2), some, {"aeion": 1, "tank_bits": 0b000111}), (1099, 1099, (5, 250, 9, 30, 0, 0), OWNED, {"aeion": 1, "tank_bits": 0b111101}),
                                               (0.4, 99, (0, 0, 0, 1, 2, 3), OWNED[9:10], {"fusion": 1}), (50, 99, (1, 2, 0, 0, 0, 0), (OWNED[9],), {"tank_bits": 0b101010})):
        yield "hud_life", energy, most
        yield "hud_fires", "-", *missiles
        yield "hud_aeion", 712.5, 1200.4, 0
        yield from comes(*owned, **how)
        yield "ingame_press", "start"
        yield "ingame_steps", 30
        yield "ingame_press", "r"
        yield from then(24)
        yield from everything
        for name in "right", "down", "left", "down", "right", "up", "up":
            yield "status_way", name
            yield from then(3)
        yield from then(12)
        yield "ingame_press", "start"
        yield from then(24)
    # The text: typed, whole by A, on by A, and its pages both ways.
    yield "ingame_press", "start"
    yield "ingame_steps", 30
    yield "ingame_press", "r"
    yield "ingame_steps", 16
    for pages, letters in (3, 40), (1, 25), (2, 7):
        yield "status_way", "right"
        yield "status_text", pages, letters
        yield from then(4)
        yield "ingame_press", "a"
        yield from then(5)
        yield "ingame_press", "a"
        yield "status_text", pages, letters
        yield from then(3)
        for forward in (1, 1, 1, 0, 0, 0, 1):
            yield "status_page", forward
            yield "status_text", pages, letters
            yield from then(2)
        yield from then(45)
    yield "status_way", "left"
    yield "status_text", 2, 40
    yield from then(4)
    yield "ingame_press", "l"                                # in the midst of a text, whose sound ends
    yield from then(24)
    # What was kept as either page came (0x471904), by the numbers of the menu's inputs: here the four ways choose among the things.
    yield from comes(*OWNED)
    for state in 9, 8:
        for number in 1, 2, 3, 9, 10, 17, 18, 19, 20, 26, 27:
            yield "ingame_go", 7, 0, 1, 0
            yield "ingame_steps", 2
            yield "ingame_go", state, 1, 1, 0
            yield "ingame_steps", 2
            yield "ingame_keeps", 17 if state == 9 else 20
            yield "ingame_steps", 3
            yield "ingame_keeps", number
            yield from then(4)
    # Where the ways lead, for all, none, each two of a kind of set.
    for owned in ((), OWNED, *(tuple(drawn.sample(OWNED, drawn.randrange(1, len(OWNED)))) for _ in range(250))):
        yield from comes(*owned)
        yield "ingame_go", 9, 1, 1, 0
        yield "status_ways",
        yield "ingame_go", 7, 0, 1, 0
    yield "status_reached",                                  # ours alone: with every set each thing can be reached


if __name__ == "__main__":
    ms.compare(commands(), True)
