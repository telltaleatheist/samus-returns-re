#!/usr/bin/env python3
"""The pause menu's state of an elevator's ride, ours (src/game/menus/ingame_menu_ride.cpp) against the original's, with the menu that its script makes from your own dump (MSR_DUMP): the map of the
world as the menu makes it (0x45648C), which of its areas are known (0x14F5AC), the elevator that is chosen (0x47621C), and the state entered in each area (0x46A354), step by step (0x46F7CC),
left (0x453ED0) and changed to and from at any moment, going down and up (0x49AEBC). Compared after each step: all of the map's widgets and what the state shows around it.

Stood in for: what menu_scripts.py and ingame_menu.py name, what is kept of the areas (0x1EDC10; asked for by its section and its name), and the map of the level, which the original asks for the
area's name. Run by the test ledger (docs/testing.md)."""
import random
import zlib

import ingame_menu as im
import menu_scripts as ms
from ingame_menu import menu
from menu_scripts import allocate, arg, call, out, put, sc, string_of, text_at, uc, word

AREAS = {"s000_surface": "s000_surface", "s010_area1": "s010_area1", "s020_area2": "s020_area2|s025_area2b|s028_area2c", "s030_area3": "s030_area3|s033_area3b|s036_area3c",
         "s040_area4": "s040_area4|s050_area5", "s060_area6": "s060_area6|s065_area6b|s067_area6c", "s070_area7": "s070_area7", "s090_area9": "s090_area9", "s100_area10": "s100_area10"}
MAP = "MidComposition.WorldMapComposition"
ELEVATORS = [f"{name}_elevator" for name in AREAS]
SHOWN = ("CircleBackground", "TopComposition", "BotComposition", "MidComposition", MAP, im.INFO + ".LabelTitle", f"{im.INFO}.TopButtonlessLeftComposition", f"{im.INFO}.TopButtonlessRightComposition",
         "BotComposition.LabelInfoBig", *(f"{MAP}.{name}" for name in (*AREAS, *ELEVATORS, "ElevatorFX", "SamusWorldMap")))
RIDE, PLAY = 26, 1
known, kept_map = set(), []


def is_kept():
    section, name = word(arg(1)), text_at(word(word(arg(2))))
    of = {**{f"{each}_discovered": levels for each, levels in AREAS.items()}, "s110_surfaceb_discovered": "s000_surface"}[name]
    if section != zlib.crc32(of.encode()) ^ 0xFFFFFFFF:
        raise SystemExit(f"{name} is looked for elsewhere than in {of}")
    uc.mem_write(arg(3), bytes([name in known]))
    return 1


def knows(*names):
    if 0x1EDC10 not in sc.CALLED:
        sc.CALLED[0x1EDC10] = is_kept
        uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=0x1EDC10, end=0x1EDC10)
    known.clear()
    known.update(f"{name}_discovered" for name in names if name)
    call(0x14F5AC, menu())


def is_in(name):
    """Of the map of the level the original takes only the name of the area."""
    ref, of_level, first, second = (allocate(0x200) for _ in range(4))
    put(ref + 8, of_level)
    if not name:
        return put(menu() + 0x550, kept_map.pop())
    kept_map.append(word(menu() + 0x550))
    put(menu() + 0x550, ref)
    put(of_level + 0x1D8, first)
    put(first + 0x134, second)
    put(second + 8, string_of(name, allocate(0x14)))


def chooses(name, goes_down):
    call(0x47621C, menu(), string_of(name, allocate(0x14)), goes_down)


ms.COMMANDS.update({"ride_knows": knows, "ride_in": is_in, "ride_elevator": chooses})


def commands():
    rng = random.Random("rides")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "ingame",
    yield "ingame_look", *SHOWN
    for names in ((), ("s110_surfaceb",), *((name,) for name in AREAS), ("s110_surfaceb", *AREAS)):
        yield "ride_knows", *(names or ("",))
        yield "ingame_look", *SHOWN
    for i, name in enumerate(AREAS):
        yield "ride_knows", name, *rng.sample(list(AREAS), i)
        yield "ride_in", name if i != 4 else "somewhere"     # one that the map doesn't have
        yield "ride_elevator", ELEVATORS[rng.randrange(1, 9)], i % 2
        yield "ingame_look", *SHOWN
        yield "ingame_go", RIDE, int(i % 3 != 0), int(i == 5), 1
        yield "ride_steps", rng.choice((5, 60, 75))
        yield "ride_in", ""
        yield "ingame_go", PLAY, 1, int(i == 7), i % 2
        yield "ride_steps", 24


def steps(count):
    for _ in range(count):
        before = len(out)
        call(0x49DFDC, menu(), floats=(0x3D088889,))
        del out[before:]                                     # what it does beside is compared by the others
        at = menu()
        areas = [at + 0x12F0 + 0x60 * i for i in range(len(AREAS))]
        chosen, here = (areas.index(each) if (each := word(at + o)) in areas else -1 for o in (0x2488, 0x2424))
        out.append("ride " + " ".join(str(im.signed(word(at + o))) for o in (0x134, 0x138, 0x13C, 0x148)) + " " + "".join(str(uc.mem_read(at + o, 1)[0]) for o in (0x140, 0x141, 0x142, 0x150))
                   + f" {chosen} {here}" + "".join(f" {word(at + o):08x}" for o in (0x144, 0x23FC, 0x2498, 0x249C)) + "\n")
        im.look(*SHOWN)


ms.COMMANDS["ride_steps"] = steps

if __name__ == "__main__":
    ms.compare(commands(), True)
