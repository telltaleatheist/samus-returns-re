#!/usr/bin/env python3
"""Two pages of the pause menu, ours against the original's: the map of the world, state 10 (0x46DFAC, 0x455834, 0x4711A8, 0x48BD08), and the legend, state 18 (0x451428, 0x44F9FC, 0x4540F8, 0x47BDB0,
0x49CF8C), with the menu made by its script from your own dump (MSR_DUMP). Which area is chosen first, where each way leads from each area with many sets of areas that she knows (0x484FD8, 0x488A10,
0x4796E4, 0x48436C), what is said of it, whose map is shown afterwards and that it is hers again in play; which signs the legend has and what it says of them, and how it is scrolled.

Stood in for, beside what pause_menu.py does: what shows a map (0x150980), of which its name is taken, and where it lies then. Run by the test ledger (docs/testing.md)."""
import random
import struct
import zlib

import ingame_menu as im
import menu_scripts as ms
import pause_menu as pm
import status_page as sp
from ingame_menu import menu
from menu_scripts import allocate, arg, call, name_id, out, put, sc, text_at, uc, word

LEVELS = {"s000_surface": "s000_surface", "s010_area1": "s010_area1", "s020_area2": "s020_area2|s025_area2b|s028_area2c", "s030_area3": "s030_area3|s033_area3b|s036_area3c",
          "s040_area4": "s040_area4|s050_area5", "s060_area6": "s060_area6|s065_area6b|s067_area6c", "s070_area7": "s070_area7", "s090_area9": "s090_area9", "s100_area10": "s100_area10"}
AREAS = list(LEVELS)
SURFACE = "s110_surfaceb"
im.ROWS = (*im.ROWS, *(0x12F0 + 0x60 * i for i in range(9)))
MAP, LIST = "MidComposition.WorldMapComposition", "MidComposition.ListComposition"
SHOWN = (MAP, *(f"{MAP}.{name}" for name in (*AREAS, *(f"{area}_elevator" for area in AREAS), "ElevatorFX", "SamusWorldMap")), "BotComposition.LabelTuto")
ROWS = [f"{LIST}.ListItem{part}{i}" for i in range(31) for part in ("Base", "Label", "Icon")]
LINES = f"{LIST}.ListBoundaryTop", f"{LIST}.ListBoundaryBot"
OF_LINES = 0x707A60, 0x707A20, 0x707A28, 0x707A30, 0x707A38, 0x707A40, 0x707A48, 0x707A50, 0x707A58
known, held = set(), [0]
maps = {}
KEPT, LEVEL_MAP, PAD = allocate(0x10), allocate(0x240), allocate(0x240)


def reads_board():
    name = text_at(word(word(arg(2))))
    if not name.endswith("_discovered"):
        return sp.reads_board()
    area = name.removesuffix("_discovered")
    if word(arg(1)) != zlib.crc32(LEVELS.get(area, "s000_surface").encode()) ^ 0xFFFFFFFF:
        raise SystemExit(f"{name} is looked for elsewhere")
    uc.mem_write(arg(3), bytes([area in known]))
    return 1


def shows_map():
    put(LEVEL_MAP + 0x1D8, maps[text_at(word(arg(2)))])
    return 0


stack, hooked = [], set()


def back(*_):
    if stack and stack[-1][0] == uc.reg_read(sc.PC):
        put(menu() + 0x550, stack.pop()[1])


def enters(*_):
    """The function sees the maps made here in the place of the menu's own, which it moves and draws at other times."""
    at = uc.reg_read(sc.LR)
    if at not in hooked:
        hooked.add(at)
        uc.hook_add(sc.UC_HOOK_CODE, back, begin=at, end=at)
    its = pm.others[0] if uc.reg_read(sc.PC) == 0x485FD0 else word(menu() + 0x550)     # pause_menu.py was there before
    stack.append((at, its))
    put(menu() + 0x550, KEPT)


def her_map(_uc, at, _size, _data):
    if at == 0x49FB08:
        stack.append((0, word(menu() + 0x550)))
        put(menu() + 0x550, KEPT)
    else:
        put(menu() + 0x550, stack.pop()[1])


def make():
    pm.make()
    sp.stand_in()
    for at, name in {0x707CD4: "Legend", 0x707CD8: "???", **dict(zip(OF_LINES, (f"#GUI_AREA_{name}" for name in pm.AREAS.values())))}.items():
        put(at, word(name_id(name)))
    call(0x128A94, PAD)
    put(word(ms.DEVICES), PAD)
    sc.CALLED[0x1EDC10] = reads_board
    sc.CALLED[0x5CCF9C] = lambda: int(bool(held[0] & arg(2)))
    for address, does in {0x150980: shows_map, **dict.fromkeys((0x508450, 0x16B774, 0x492E30), lambda: 0)}.items():
        sc.CALLED[address] = does
        uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)
    for address in 0x46DFAC, 0x455834, 0x49E4D0, 0x4506E0, 0x489F44, 0x485FD0, 0x46DB44:
        uc.hook_add(sc.UC_HOOK_CODE, enters, begin=address, end=address)
    for address in 0x49FB08, 0x49FB40:
        uc.hook_add(sc.UC_HOOK_CODE, her_map, begin=address, end=address)


def knows(shown, *names):
    """Each area has a map, with as many marks as its place in the row, and some of it was found. That of `shown` is there; "": none."""
    known.clear()
    known.update(names)
    put(KEPT + 8, LEVEL_MAP)
    before = 0
    for i, area in enumerate(AREAS):
        if area not in maps:
            node, scenario, file = allocate(0xC), allocate(0x240), allocate(0xA4)
            put(file + 8, word(name_id(area)), word(name_id("none")), word(name_id("none")))
            put(scenario + 0x134, file)
            uc.mem_write(scenario + 0x1E0, bytes(0x80 * (j < i) for j in range(10)))
            put(node + 4, scenario, before)
            maps[area] = scenario
            before = node
            put(LEVEL_MAP + 0x1D4, node)
            at, value = allocate(4), allocate(4)
            put(at, word(word(name_id("GAME")) + 0x10))
            put(value, i + 3)
            call(0x1DB444, word(ms.GAME) + 0x4A8, at, name_id(area + "_PROGRESS"), value)
    put(LEVEL_MAP + 0x1D8, maps[shown] if shown else 0)


def whose():
    at = word(LEVEL_MAP + 0x1D8)
    out.append(f"map {next((area for area, its in maps.items() if its == at), '-')}\n")


def area(at_once, number):
    """Has it chosen, as at the page's start or by a button."""
    put(menu() + 0x2424, menu() + 0x12F0 + 0x60 * number)
    call(0x44EA68, menu(), menu() + 0x12F0 + 0x60 * number, at_once)


def ways():
    """From each area that she knows, each way, and what is chosen then."""
    at = menu()
    for i in range(9):
        if AREAS[i] not in known:
            continue
        said = []
        for button in "up", "down", "left", "right":
            area(1, i)
            before = len(out)
            im.press(button)
            out[before:] = [line for line in out[before:] if line.startswith(("not ported", "call 16c948"))]
            said.append((word(at + 0x2488) - at - 0x12F0) // 0x60)
        out.append(f"from {i} {' '.join(map(str, said))}\n")


def legend(*kept):
    """What the board has of each sign: 0 nothing."""
    at, value = allocate(4), allocate(4)
    put(at, word(word(name_id("Legend")) + 0x10))
    for i, number in enumerate(kept):
        put(value, number & 0xFFFFFFFF)
        call(0x1DB444, word(ms.GAME) + 0x4A8, at, name_id(sign(i)), value)


def sign(i):
    return text_at(word(0x7957BC + 0x14 * i))


def pad(buttons, stick):
    held[0] = buttons
    put(PAD + 0xA8, buttons)
    uc.mem_write(PAD + 0xB6, stick.to_bytes(2, "little", signed=True))


def scrolls():
    out.append(f"list {word(menu() + 0x24BC):08x} {uc.mem_read(menu() + 0x2518, 1)[0]} {uc.mem_read(im.part(LIST) + 0xE9, 1)[0]}\n")


def glides(speed):
    """As after a finger has thrown it, which is faster than the stick makes it."""
    put(menu() + 0x24BC, struct.unpack("<I", struct.pack("<f", speed))[0])


def drawn():
    """What a look at the parts doesn't say."""
    for path in *ROWS, *LINES:
        if "Label" not in path:
            out.append(f"{word(im.part(path) + 0x12C)}")
    out.append("\n")


ms.COMMANDS.update({"world": make, "world_knows": knows, "world_map": whose, "world_ways": ways, "world_legend": legend, "world_pad": pad, "world_list": scrolls, "world_glides": glides, "world_drawn": drawn})


def commands():
    everything = ("ingame_look", *pm.WHOLE, *SHOWN), ("ingame_others", *im.OTHERS, LIST)
    rng = random.Random(270)

    def presses(*buttons, then=24):
        for button in buttons:
            yield "ingame_press", button
            yield "ingame_steps", then

    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "world",
    yield "hud_life", 99, 99
    yield "hud_fires", "-", 0, 0, 0, 0, 0, 0
    yield "hud_aeion", 0, 1000, 0
    yield "pause_knows", 1, 0
    yield "status_has", 0, 0, 0, *([1] * len(sp.OWNED))
    yield "world_knows", "", ""
    yield from everything
    yield "hud_play",
    yield "ingame_steps", 30
    # Where she is, what she knows, what is chosen: each area once. A shows its map, B the one that was there; the next page has the same; play has hers.
    for i, here in enumerate(AREAS):
        others = [each for each in AREAS if each != here and rng.random() < 0.6 + 0.1 * (i % 3)]
        yield "world_knows", here, here, *others, *([SURFACE] if i % 2 else [])
        yield "ingame_press", "start"
        yield "ingame_steps", 30
        yield from everything
        yield from presses("a")
        yield from everything
        for button in rng.choices(("up", "down", "left", "right"), k=6):
            yield from presses(button, then=rng.choice((1, 5, 22)))
        yield from everything
        yield from presses("a" if i % 3 != 1 else "b")
        yield "world_map",
        yield from everything
        if i % 2:
            yield from presses("a")                          # what was chosen is so at the start
            yield from presses("up", then=1)
            yield from presses("b")
            yield "world_map",
        yield from presses(*("rbl"[i % 3:] if i % 3 != 1 else "l"), then=30)
        yield "world_map",
        yield "ingame_rest",
        yield "ingame_steps", 40
        yield "hud_play",
        yield "ingame_steps", 40
    # All that the ways can lead to.
    for _ in range(60):
        here = rng.choice(AREAS)
        yield "world_knows", here, here, *rng.sample(AREAS, rng.randrange(9))
        yield "ingame_go", 7, 1, 1, 0
        yield "ingame_go", 10, 1, 1, 0
        yield "world_ways",
    # A button that is pressed as the page comes is done then.
    yield "world_knows", AREAS[3], *AREAS
    for button in "up", "down", "left", "right", "b", "a", "start":
        yield "ingame_go", 7, 0, 1, 0
        yield "ingame_go", 10, 1, 0, 1
        yield "ingame_steps", 12
        yield from presses(button, then=40)
        yield from everything
    # The legend.
    yield "ingame_go", 7, 0, 1, 0
    yield "ingame_look", *pm.WHOLE, LIST, *LINES, *ROWS
    yield "world_drawn",
    for count in 0, 1, 4, 5, 6, 12, 29, 31:
        yield "world_legend", *([0] * 31)
        kept = [0] * 31
        for i in rng.sample(range(31), count):
            kept[i] = rng.choice((1, 2, 2, -1))
        yield "world_legend", *kept
        yield "ingame_look", *pm.WHOLE, LIST
        yield "ingame_go", 18, 1, 0, 1
        yield "ingame_steps", 30
        yield "world_list",
        yield "ingame_look", *pm.WHOLE, LIST, *LINES, *ROWS
        yield "ingame_others", *im.OTHERS, MAP
        yield "ingame_look", LIST, "MidComposition", "CircleBackground", "TopComposition"
        for buttons, stick, count_of in (0x80, 0, 9), (0, 0, 20), (0x40, 0, 3), (0, 0, 3), (0, -156, 25), (0, 0, 30), (0, 60, 7), (0, 30, 4), (0, -100, 90), (0, 0, 4), (0, 156, 120), (0xC0, 0, 5):
            yield "world_pad", buttons, stick
            for _ in range(min(count_of, 12)):
                yield "ingame_steps", 1 + count_of // 12
                yield "world_list",
        yield "world_pad", 0, 0
        for speed in -0.25, 0.125, -0.0625, 0.25:
            yield "world_glides", speed
            for _ in range(9):
                yield "ingame_steps", 1
                yield "world_list",
        yield from presses("a", "up", "left", "start", then=2)   # nothing
        yield from presses("b")
        yield "ingame_look", *pm.WHOLE, LIST
        yield "ingame_steps", 1


if __name__ == "__main__":
    ms.compare(commands(), True)
