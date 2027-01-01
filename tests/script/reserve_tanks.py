#!/usr/bin/env python3
"""Samus's Reserve Tanks in the HUD, ours against the original's: the pause menu made by its script from your own dump (MSR_DUMP), a tank that is filled (0x49C9F8, 0x49BAF4, 0x49D358) and
one that is used (0x49CE14, 0x18C994, 0x49D540, 0x49DF94), how they flash (0x498900), and step by step how what it is for fills up while the game waits (0x498F50, 0x49ADC8). With it what play
does with a full tank as it begins or goes on (0x48A420, 0x48EB2C, 0x1E2FEC), what START and the lock of the panels do meanwhile (0x488C34, 0x47BD2C, 0x46FEAC, 0x472264), whether a tank helps
(0x5AC394) and how much is in it (0x5B2F44, 0x5BD170).

Stood in for, beside what status_page.py does: the blackboard with the six keys of the tanks (0x5AC3FC, 0x1BB840), which it asks and writes, her inventory (0x1A9FE0), and that her Aeion is set
(0x168724). Run by the test ledger (docs/testing.md)."""
import random

import hud
import ingame_menu as im
import menu_scripts as ms
import status_page as sp
from ingame_menu import menu
from menu_scripts import GAME, arg, call, out, put, sc, text_at, uc, word

STATUS = hud.STATUS
SHOWN = (*hud.SHOWN[:19], hud.BAR, *(f"{hud.BAR}.SEB_{strip}_Middle" for strip in ("Current", "Previous")), *(f"{STATUS}ReserveTank{kind}" for kind in "ESM"),
         *(f"{STATUS}FlareReserveTank{kind}" for kind in "EAM"), "TopScreenFade", *(f"{sp.DATA}.ReserveTank{kind}" for kind in "ESM"))
TANKS = 0x160, 0x170, 0x184                      # of the game's object
FILLED, USED = (0x49C9F8, 0x49BAF4, 0x49D358), (0x49CE14, 0x18C994, 0x49D540)
heard, items = {}, {}


def tank_at(at):
    return TANKS.index(at - word(GAME))


def is_on():
    which, key = tank_at(arg(0)), (arg(1) - arg(0) - 8) // 4
    return sp.tanks.get(sp.TANKS[2 * which + key], 0)


def reads():
    """0x1E2FEC(menu, 1, 0), which is a jump at the end of both that write."""
    for i in range(3):
        there = sp.tanks.get(sp.TANKS[2 * i], 0)
        uc.mem_write(menu() + 0x296C + 0xC * i, bytes([there, there and sp.tanks.get(sp.TANKS[2 * i + 1], 0)]))


def empties():
    sp.tanks[sp.TANKS[2 * tank_at(arg(0)) + 1]] = 0
    reads()
    return 0


def takes_item():
    """An item is told by the hash of its name."""
    if arg(1) not in items:
        raise SystemExit("the original sets another item than was thought")
    hud.amounts[items[arg(1)]] = number(ms.arm.UC_ARM_REG_S0)
    return 0


def number(register):
    return hud.struct.unpack("<f", hud.struct.pack("<I", uc.reg_read(register)))[0]


def takes_aeion():
    hud.put(hud.AEION + 0x34, uc.reg_read(ms.arm.UC_ARM_REG_S0))
    return 0


def plays():
    file, volume, pitch, fade = text_at(word(word(arg(3)))), *(ms.as_g(getattr(ms.arm, f"UC_ARM_REG_S{i}")) for i in range(3))
    if "hud_tank" not in file:
        return hud.plays() if word(uc.reg_read(ms.arm.UC_ARM_REG_SP)) else im.sound()
    if "empty" in file:
        out.append(f"call 16c948 {file}\n")
        return 0
    at = heard.setdefault(file, ms.allocate(8))
    goes_on = word(menu() + (0x254C if "life" in file else 0x2554)) == at   # of a filling that a cutscene ended: the original forgets that sound and begins another, ours goes on with it
    put(at, at, 7)
    put(arg(0), at, 7)
    out.append(f"call 19bc68 {pitch}\n" if goes_on else f"call 16c948 {file} {volume} over and over at {pitch}\n")
    if fade != "0.2":
        raise SystemExit(f"the original's {file} comes within {fade} seconds")
    return 0


def fades():
    if arg(1) not in heard.values():
        return hud.fades()
    out.append(f"call 1e490c {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
    return 0


def fades_sound():
    uc.mem_write(arg(0) + 0x1840, bytes([arg(1)]))
    return 0


def make(*holds):
    """`holds`: how much energy, Aeion, missiles and Super Missiles there is in a tank."""
    for kind in hud.KINDS:
        name = f"ITEM_WEAPON_{kind}_CURRENT"
        items[word(word(ms.name_id(name)) + 0x10)] = name
    for at, table in zip(TANKS, (0x6D4E60, 0x6D289C, 0x6D84F0)):
        put(word(GAME) + at, table)
    put(0x799030 + 0x38, *map(hud.bits, holds))
    for address, does in {0x5AC3FC: is_on, 0x1BB840: empties, 0x1A9FE0: takes_item, 0x168724: takes_aeion, 0x16C948: plays, 0x1E490C: fades, 0x270AB0: fades_sound, 0x27109C: lambda: hud.HAS,
                          0x1B237C: hud.stops}.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


for address in 0x48A420, 0x48EB2C, 0x498900:
    del hud.STANDS[address]
hud.LEFT_OUT = ()
uc.hook_del(sp.HUDS)


def have(*bits):
    sp.tanks.update(zip(sp.TANKS, bits))


def filled(which):
    call(FILLED[which], menu())
    if sp.tanks.get(sp.TANKS[2 * which], 0):
        sp.tanks[sp.TANKS[2 * which + 1]] = 1
    reads()
    seen()


def used(which, missiles=0):
    call(USED[which], menu())
    if which == 2:
        call(0x49DF94, menu(), missiles)
    sp.tanks[sp.TANKS[2 * which + 1]] = 0
    reads()
    seen()


def begins():
    call(0x49ADC8, menu())
    seen()


def seen():
    at = menu()
    out.append(f"tanks {hud.word(at + 0x25B8) if hud.word(at + 0x25B8) != 0xFFFFFFFF else -1} {uc.mem_read(at + 0x25CC, 1)[0]} {uc.mem_read(at + 0x151, 1)[0]}"
               + f" {uc.mem_read(word(0x76F32C) + 0xEE1, 1)[0]} {uc.mem_read(word(GAME) + 0x1840, 1)[0]}" + "".join(f" {word(at + 0x25BC + 4 * i):08x}" for i in range(4)) + "\n")
    for i in range(3):
        its = at + 0x296C + 0xC * i
        out.append("tank " + "".join(str(b) for b in uc.mem_read(its, 3)) + f" {word(its + 4):08x} " + "".join(str(sp.tanks.get(name, 0)) for name in sp.TANKS[2 * i:2 * i + 2]) + "\n")
    out.append("has" + "".join(f" {hud.bits(hud.amounts.get(f'ITEM_WEAPON_{kind}_CURRENT', 0)):08x}" for kind in hud.KINDS[:2]) + f" {word(hud.AEION + 0x34):08x}\n")
    for its in 0x164, 0x18C, 0x1B4, 0x1DC:
        hud.number(at + its)
    out.append(hud.lock_of(at))


def steps(count):
    for _ in range(count):
        before = len(out)
        im.steps(1)
        for i in [i for i in range(before, len(out)) if out[i].startswith("mode")][-2::-1]:
            del out[i]                           # a kept START asks for another one at once, and only the last counts
        seen()


ms.COMMANDS.update({"tanks": make, "tanks_have": have, "tanks_filled": filled, "tanks_used": used, "tanks_begin": begins, "tanks_steps": steps})


def commands():
    rng = random.Random("tanks")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "status",
    yield "tanks", 99, 1000, 15, 5
    yield "send", "IngameMenuRoot.IngameMenuComposition", 0
    yield "hud_life", 40, 299
    yield "hud_fires", "Missile", 24, 30, 3, 10, 0, 0
    yield "hud_aeion", 600, 1000, 0
    yield "pause_knows", 1, 1
    yield "pause_map", "", 0
    for item in "", "second gun", "aeion":
        yield "hud_hears", item
    yield "ingame_look", *SHOWN
    yield "hud_play",
    yield "tanks_steps", 30                         # she has none: nothing is seen of them
    for which in range(3):                          # and neither is done anything about one
        yield "tanks_filled", which
        yield "tanks_used", which
    yield "tanks_steps", 4
    yield "hud_cutscene", 1
    yield "tanks_steps", 24
    yield "hud_cutscene", 0
    yield "tanks_have", 1, 0, 1, 1, 1, 0
    yield "tanks_steps", 26                         # they come with the HUD, one of them full
    for which in (0, 2, 1):                         # one that was full stays as it is
        yield "tanks_filled", which
        yield "tanks_steps", 9
    yield "tanks_steps", 90
    # Each one used, as a hit or a shot does it: what she has is told after it.
    def she(*of_it):
        energy, aeion, missiles, supers = of_it
        yield "hud_life", energy, 299
        yield "hud_fires", "Missile", missiles, 30, supers, 10, 0, 0
        yield "hud_aeion", aeion, 1000, 0

    now = [99, 600, 24, 3]
    yield from she(*now)
    yield "hud_hums",
    yield "tanks_used", 0
    yield "hud_hears", ""
    for count, button in (3, "start"), (30, "a"), (40, "start"), (260, None):   # START does nothing meanwhile
        yield "tanks_steps", count
        if button:
            yield "ingame_press", button
    now[1] = 1000
    yield from she(*now)
    yield "tanks_used", 1
    yield "hud_hears", "aeion"
    yield "tanks_steps", 260
    for missiles in 1, 0:
        now[2 + 1 - missiles] = 15 if missiles else 5
        yield "tanks_filled", 2
        yield "tanks_steps", 80
        yield from she(*now)
        yield "tanks_used", 2, missiles
        yield "hud_hears", "second gun"
        yield "tanks_steps", 260
    # All at once, at once as at a save station; the panels are locked by something else at first, unlocked meanwhile, and what fills her keeps its own.
    for which in range(3):
        yield "tanks_filled", which
    yield "tanks_begin",
    yield "tanks_steps", 5
    yield "hud_lock", 0, 0, 0, 0
    yield "tanks_steps", 5
    for which in range(3):
        yield "tanks_used", which, 1
    yield "tanks_steps", 12                         # it waits for the end of the lock
    yield "hud_lock",
    yield "tanks_begin",
    for count in 1, 20, 60, 30, 200:
        yield "tanks_steps", count
        yield "hud_lock",
    yield "tanks_steps", 120
    # START as play comes, with a tank that flashes and without.
    yield "ingame_press", "start"
    yield "tanks_steps", 30
    yield "ingame_press", "r"
    yield "tanks_steps", 30
    yield "tanks_filled", 0
    yield "ingame_press", "start"
    yield "tanks_steps", 14
    yield "ingame_press", "start"
    yield "tanks_steps", 100
    yield "ingame_press", "start"
    yield "tanks_steps", 30
    yield "ingame_press", "start"
    yield "tanks_steps", 12
    yield "ingame_press", "start"                   # it is kept,
    yield "tanks_steps", 3
    yield "tanks_filled", 1                         # and dropped as one begins to flash
    yield "tanks_steps", 100
    # A tank that is filled on a page with nothing left of what it is for: it is used as play goes on, and the game waits on until it is over.
    for i, (aeion, missiles, supers, most, supers_most, bits) in enumerate(((0, 5, 5, 30, 10, (1, 1, 1, 1, 1, 1)), (100, 0, 5, 30, 10, (1, 1, 1, 1, 1, 1)), (100, 0, 0, 9, 10, (0, 0, 0, 0, 1, 1)), (100, 4, 0, 9, 10, (0, 0, 0, 0, 1, 1)),
                                                                            (100, 4, 0, 9, 3, (0, 0, 1, 0, 1, 1)), (100, 4, 0, 9, 1, (0, 0, 1, 1, 1, 1)), (100, 4, 0, 9, 0, (1, 1, 1, 1, 1, 1)), (0, 0, 0, 24, 5, (1, 1, 1, 1, 1, 1)),
                                                                            (0, 0, 3, 24, 5, (0, 1, 0, 1, 0, 1)), (0, 0, 0, 24, 5, (1, 0, 1, 0, 1, 0)))):
        from_page = i != 1
        if from_page:
            yield "ingame_press", "start"
        else:
            yield "ingame_rest",
        yield "tanks_steps", 30
        yield "tanks_have", *bits
        yield "hud_life", 70, 299
        yield "hud_fires", "-", missiles, most, supers, supers_most, 0, 0
        yield "hud_aeion", aeion, 1000, 0
        for item in "", "second gun", "aeion":
            yield "hud_hears", item
        if from_page:
            yield "ingame_press", "start"
        else:
            yield "hud_play",
        yield "tanks_steps", 12
        yield "ingame_press", "start"
        yield "tanks_steps", 330
        yield "ingame_press", "start"               # which may open the menu
        yield "tanks_steps", 30
        yield "ingame_press", "b"
        yield "tanks_steps", 90
    # A cutscene comes as one fills her up, and play begins anew after it.
    yield "tanks_have", 1, 1, 1, 1, 1, 1
    for count in 0, 1, 10, 40, 100, 150, 200:
        yield "tanks_filled", 0
        yield "hud_life", 99, 299
        yield "tanks_used", 0
        yield "hud_hears", ""
        yield "tanks_steps", count
        yield "hud_cutscene", 1
        yield "tanks_steps", 24
        yield "hud_cutscene", 0
        yield "tanks_steps", 24
        yield "hud_life", 20, 299
        yield "hud_hears", ""
        yield "hud_lock",
        yield "hud_pauses", 0, 0
        yield "tanks_steps", 60
    for _ in range(40):                             # in any order
        yield "tanks_have", *(int(rng.randrange(4) > 0) for _ in range(6))
        most, supers = rng.choice((9, 30, 250)), rng.choice((0, 1, 5, 30))
        for _ in range(rng.randint(1, 3)):
            yield (rng.choice(("tanks_filled", "tanks_used")), rng.randrange(3))
        yield "hud_life", rng.choice((99, 20, 150, 299)), 299
        yield "hud_fires", "-", rng.randint(0, most), most, rng.randint(0, supers), supers, 0, 0
        yield "hud_aeion", rng.choice((0, 500, 1000)), 1000, 0
        for item in "", "second gun", "aeion":
            yield "hud_hears", item
        yield "tanks_steps", rng.choice((1, 20, 90, 300))
        if rng.random() < 0.4:
            yield "ingame_press", "start"
            yield "tanks_steps", rng.choice((5, 14, 30))


if __name__ == "__main__":
    ms.compare(commands(), True)
