#!/usr/bin/env python3
"""The pause menu's page of her Aeion abilities, state 8, and both pages as they come for what is new, states 11 and 12, ours against the original's: the menu made by its script from your own
dump (MSR_DUMP), each page coming and going, with abilities had and not had, where the stick leads, the text that has to be read to its end before B does anything, and which one is chosen.

Stood in for as in status_page.py, and the item itself (0x3AD060), which nobody has picked up here. Run by the test ledger (docs/testing.md)."""
import ingame_menu as im
import menu_scripts as ms
import pause_menu as pm
import status_page as sp
from ingame_menu import menu
from menu_scripts import call, name_id, out, put, sc, uc, word

ABILITIES = "SCANNING_PULSE", "ENERGY_SHIELD", "ENERGY_WAVE", "PHASE_DISPLACEMENT"
CORE = "MidComposition.AbilitiesCore"
SHOWN = (CORE, *(f"{CORE}.{name}{part}" for name in ("ScanningPulse", "EnergyShield", "EnergyWave", "PhaseDisplacement") for part in ("Base", "Icon")),
         *(f"TopComposition.{name}" for name in ("OrnamentLeft", "LabelTitleAlt", *(f"ButtonSelectMapRight{part}" for part in ("Base", "IconA", "IconB")))))


def make():
    sp.make()
    for address in 0x3AD060, 0x4966CC, 0x18406C:             # the item, the map's marks, the script's function at a page's end
        sc.CALLED[address] = lambda: 0
        uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def has(*amounts):
    for name, amount in zip(ABILITIES, amounts):
        sp.hud.amounts[f"ITEM_SPECIAL_ENERGY_{name}"] = amount


def is_new(name, ability):
    put(menu() + 0x2460, word(name_id(name)))
    call(0x49AE04 if ability else 0x47BC98, menu())


def kept():
    at = menu()
    last = word(at + 0x248C) - at - 0x116C
    out.append(f"abilities {word(at + 0x754) & 0xFFFF:x} {word(at + 0x758):08x}" + "".join(f" {uc.mem_read(word(at + 0x116C + 0x60 * i) + 0xE9, 1)[0]} {word(at + 0x1178 + 0x60 * i):08x}" for i in range(4))
               + f" {last // 0x60 if 0 <= last < 0x180 else -1}\n")


ms.COMMANDS.update({"page": make, "page_has": has, "page_new": is_new, "page_kept": kept})


def commands():
    everything = ("ingame_look", *pm.WHOLE, *sp.SHOWN, *SHOWN), ("ingame_others", *im.OTHERS), ("status_kept",), ("page_kept",)

    def then(steps):
        yield "ingame_steps", steps
        yield "status_kept",
        yield "page_kept",

    def owned(*names):
        yield "status_has", 1, 0, 0, *(int(name in names) for name in sp.OWNED)

    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "page",
    yield "status_as_first",
    yield "hud_life", 98.4, 199
    yield "hud_fires", "-", 5, 24, 0, 0, 0, 0
    yield "hud_aeion", 500, 1000, 0
    yield "pause_knows", 1, 0
    yield "pause_map", "", 0
    yield from owned()
    yield "page_has", 1, 0, 0, 0
    yield from everything
    yield "hud_play",
    yield "ingame_steps", 30
    # State 8, with each set of abilities that begins with the first.
    for which in range(8):
        yield "page_has", 1, which & 1, which >> 1 & 1, which >> 2
        yield "ingame_press", "start"
        yield "ingame_steps", 30
        yield "ingame_press", "l"
        for _ in range(3 if which else 24):
            yield from then(1)
        yield "status_way", "down"                           # kept while it comes
        yield from then(24)
        yield from everything
        for name in "left", "left", "up", "right", "down", "up":
            yield "status_way", name
            yield from then(3)
        yield from then(12)
        yield "status_text", 2, 30
        for button in "left", "right", "up", "down", "l", "a", "a", "a":
            yield "ingame_press", button
            yield from then(2)
        yield "ingame_press", "r"                            # to the map, and back to the same ability
        yield from then(24)
        yield from everything
        yield "ingame_press", "l"
        yield from then(24)
        yield from everything
        yield "ingame_press", ("b", "start")[which & 1]
        yield from then(24)
        yield from everything
    # The new ability, and the new thing: chosen, with the text to be read before B does anything.
    news = [(f"ITEM_SPECIAL_ENERGY_{name}", 1) for name in ABILITIES] + [(name, 0) for name in sp.OWNED]
    for i, (name, ability) in enumerate(news):
        if ability:
            yield "page_has", *(int(k <= i) for k in range(4))
        else:
            yield from owned(*sp.OWNED[:i - 3])
        yield "page_new", name, ability
        yield "ingame_steps", 5
        yield from then(6)
        yield "status_text", 1 + i % 3, 20
        yield from everything
        for button in "b", "start", "l", "r", "left", "up", "a", "b":
            yield "ingame_press", button
            yield from then(2)
        for name in "right", "down":                         # nothing else can be chosen
            yield "status_way", name
        for _ in range(i % 3):
            yield "status_page", 1
            yield "status_text", 1 + i % 3, 20
            yield "ingame_press", "b"
            yield from then(3)
            yield "ingame_press", "a"
        yield from then(24)
        yield from everything
        yield "ingame_press", "b"
        yield from then(24)
        yield from everything
        if i % 5 == 0:                                       # the opened menu has forgotten it
            yield "ingame_press", "start"
            yield "ingame_steps", 30
            yield "ingame_press", "lr"[i // 5 % 2]
            yield from then(24)
            yield from everything
            yield "ingame_press", "b"
            yield from then(24)


if __name__ == "__main__":
    ms.compare(commands(), True)
