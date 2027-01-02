#!/usr/bin/env python3
"""The buttons at the side of the lower screen for what Samus's gun fires, ours against the original's: which there are, their pictures, which is lit, how they flash and come and go
(0x48AE28, 0x475A00, 0x49C12C), as the HUD hears of another gun (0x4F888C), of the Beam Burst (0x4F9A28) and of an item (0x4FA29C), and as a script asks (0x4F6EE4). The menu is made by its script from your own dump
(MSR_DUMP), and steps in its state 2. She has drawn guns of drawn kinds, or the ball plays, with Power Bombs or without, and the Beam Burst on or off.

Stood in for: the player and the guns, of which only the values that are asked are there, and what hud.py stands in for."""
import random

import hud
import ingame_menu as im
import menu_scripts as ms
from ingame_menu import look, menu
from menu_scripts import allocate, call, out, put, uc, word

for address in (0x48AE28, 0x49C12C, 0x475A00, 0x2A9274):
    del hud.STANDS[address]

BEAMS, SECONDS = ("PowerBeam", "IceBeam", "GrappleBeam"), ("Missile", "SuperMissile", "Third")
SAMUS, PARTS, HOLDS_PART, GUN_PART = allocate(0x200), allocate(4), allocate(0x2C), allocate(0x180)
MOVES, NAMED = {"samus": allocate(0x10), "ball": allocate(0x10)}, allocate(0xC)
GROUPS, SECOND_LIST = allocate(3 * 0x18), allocate(12)
HEARD = [f"ITEM_WEAPON_{name}" for name in ("WAVE_BEAM", "SPAZER_BEAM", "PLASMA_BEAM", "ICE_BEAM", "GRAPPLE_BEAM", "SUPER_MISSILE_MAX")]   # items that the buttons are looked at for
GUNS = {name: (allocate(0x1600), allocate(4)) for name in BEAMS + SECONDS}
BURST = allocate(0x60)                               # the ability, of which its state is asked
hud.STANDS[0x271014] = lambda: BURST
HANDLES = {}


def handle(to):
    if to not in HANDLES:
        HANDLES[to] = allocate(0xC)
        put(HANDLES[to], 0, 1, to)
    return HANDLES[to]


def make():
    uc.mem_write(hud.PLAYER, bytes(0x1C8))         # nobody plays while the menu is made
    hud.make()
    put(MOVES["samus"], 0x6CDC74)
    put(MOVES["ball"], 0x6D2208)
    put(GUN_PART, 0x6CCC8C)
    put(SAMUS + 0x44, PARTS, 1)
    put(PARTS, GUN_PART)
    put(GUN_PART + 0x28, NAMED)
    put(NAMED + 8, word(ms.name_id("GUN")))
    for name, (gun, first) in GUNS.items():
        put(gun + 4, 0)                             # nothing has hold of it yet
        put(gun + 0xC, hud.PLAYER, word(ms.name_id(name)), word(ms.name_id("ITEM_OF_" + name)))
        put(first, gun)
    for i, name in enumerate(BEAMS):
        put(GROUPS + i * 0x18, GUNS[name][1])
    put(word(ms.GAME) + 0xF0, handle(SAMUS), handle(SAMUS))


def guns(plays, readied, beams, seconds, first, second, bombs, bursts):
    """`beams` and `seconds`: 1 for one that she has, 0 for one that she hasn't."""
    put(hud.PLAYER + 0x148, MOVES[plays])
    put(BURST + 0x3C, 6 if bursts else 4)
    for i, name in enumerate(SECONDS):
        put(SECOND_LIST + i * 4, GUNS[name][0])
    for names, has in (BEAMS, beams), (SECONDS, seconds):
        for name, there in zip(names, has):
            hud.amounts["ITEM_OF_" + name] = int(there)
    hud.amounts["ITEM_WEAPON_POWER_BOMB_MAX"] = bombs
    put(GUN_PART + 0x6C, GROUPS, len(beams))
    put(GUN_PART + 0x84, SECOND_LIST, len(seconds))
    put(GUN_PART + 0x9C, GUNS[BEAMS[first]][0], GUNS[SECONDS[second]][0])
    uc.mem_write(GUN_PART + 0xA4, bytes([not readied]))


def hears(of_burst):
    call(0x4F9A28 if of_burst else 0x4F888C, hud.hud())


SIDE = "SideComposition."
SHOWN = (SIDE + "SamusWeapons", SIDE + "MorphWeapons", *(f"{SIDE}{'Morph' if i == 3 else 'Samus'}Weapons.Weapon{i}{part}" for i in (1, 2, 3, 4) for part in ("Base", "Icon")))


def seen():
    at = menu()
    chosen = word(at + 0x2488)
    out.append(f"weapons {(chosen - at - 0x3C0) // 0x60 if at + 0x3C0 <= chosen < at + 0x540 else -1} " + " ".join(str(b) for b in (*uc.mem_read(at + 0x2580, 2), *uc.mem_read(at + 0x258C, 2)))
               + "".join(f" {word(at + o):08x}" for o in (0x2584, 0x2588, 0x2590, 0x23FC)) + "\n")
    look(*SHOWN)


def steps(count):
    for _ in range(count):
        call(0x49DFDC, menu(), floats=(hud.bits(0.0625),))
        seen()


ms.COMMANDS.update({"hud": make, "weapon_guns": guns, "weapon_hears": hears, "weapon_look": seen, "weapon_steps": steps})


def commands():
    rng = random.Random("weapons")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "hud",
    yield "send", "IngameMenuRoot.IngameMenuComposition", 0
    yield "hud_life", 99, 99
    yield "weapon_guns", "samus", 0, "100", "1", 0, 0, 0, 0
    yield from hud.script(200, "GUI.ForceIdleCinematicControlledOn()")
    yield "weapon_steps", 24
    # She finds the Ice Beam, takes it, takes the main one again.
    yield "weapon_guns", "samus", 0, "110", "1", 0, 0, 0, 0
    yield "hud_hears", "ITEM_WEAPON_ICE_BEAM"
    yield "weapon_steps", 2
    for beam, count in (1, 3), (0, 14), (1, 34):
        yield "weapon_guns", "samus", 0, "110", "1", beam, 0, 0, 0
        yield "weapon_hears", 0
        yield "weapon_steps", count
    # Each item of itself: the buttons are as without the other beams until the HUD hears of it.
    # With missiles readied they show those, and as she lets go the gun is another, which is heard, too.
    for readied in 0, 1:
        for item in HEARD:
            for beams in "100", "111":
                yield "weapon_guns", "samus", readied, beams, "1", 0, 0, 0, 0
                yield ("weapon_hears", 0) if beams == "100" else ("hud_hears", item)
                yield "weapon_steps", 2
            if readied:
                yield "weapon_guns", "samus", 0, "111", "1", 0, 0, 0, 0
                yield "weapon_hears", 0
                yield "weapon_steps", 2
    # The ball, with a third gun, comes and goes; then missiles, with Power Bombs, which blink for the ball.
    for plays, readied, bombs in ("ball", 0, 0), ("ball", 0, 1), ("samus", 0, 1), ("samus", 1, 1), ("ball", 1, 1), ("samus", 1, 1), ("samus", 0, 1), ("samus", 1, 0), ("ball", 1, 0):
        yield "weapon_guns", plays, readied, "111", "10", 1, 0, bombs, 0
        yield "weapon_hears", 0
        yield "weapon_steps", 20 if plays == "ball" and readied and bombs else 9
    # The Beam Burst goes on, with the main beam and with the Grapple Beam, while missiles are readied, and off.
    for beam, readied, bursts, count in (0, 0, 1, 40), (2, 0, 1, 9), (0, 0, 1, 9), (0, 1, 1, 9), (0, 0, 1, 9), (0, 0, 0, 40), (2, 0, 0, 9), (2, 0, 1, 9), (2, 0, 0, 9):
        yield "weapon_guns", "samus", readied, "111", "10", beam, 0, 0, bursts
        yield "weapon_hears", 1
        yield "weapon_steps", count
    yield from hud.script(201, "hud:UpdateWeaponsSelector()")
    yield "weapon_look",
    for _ in range(120):
        seconds = "".join(rng.choice("0111") for _ in range(rng.choice((1, 2, 2, 3))))
        beams = "".join(rng.choice("011") for _ in range(3))
        yield ("weapon_guns", rng.choice(("samus", "samus", "ball")), rng.randrange(2), beams, seconds, rng.randrange(3), rng.randrange(len(seconds)), rng.randrange(2), rng.randrange(2))
        heard = rng.randrange(6)
        if heard < 3:
            yield "weapon_hears", rng.randrange(2)
        elif heard == 3:
            yield "hud_hears", rng.choice((*HEARD, "ITEM_NOTHING"))
        elif heard == 4:
            yield from hud.script(201, "hud:UpdateWeaponsSelector()")
        else:                                       # a cutscene while they come or go
            yield "hud_cutscene", 1
            yield "weapon_steps", rng.choice((3, 20))
            yield "hud_cutscene", 0
        yield "weapon_steps", rng.choice((1, 2, 4, 7, 12, 25))


if __name__ == "__main__":
    ms.compare(commands(), True)
