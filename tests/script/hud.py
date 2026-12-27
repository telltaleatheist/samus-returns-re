#!/usr/bin/env python3
"""The HUD in play, ours against the original's: the pause menu made by its script from your own dump (MSR_DUMP), its state 2 (0x49E70C, 0x49E3F4, 0x44CC48, 0x472264) coming, going and
making way for a cutscene, and Samus's energy, step by step: what the HUD hears (0x4F88BC, 0x4FA29C) and what scripts call (0x4F6EE4), how it counts to a new amount, its flare, its
tanks and the two alarms (0x4F9994, 0x44F788, 0x478D54, 0x47F864, 0x49CE54, 0x16A0A8).

Stood in for: the player, of whom only the life part is asked, and all of the state that ours leaves out. The rest is as in ingame_menu.py. Run by the test ledger (docs/testing.md)."""
import random
import struct

import ingame_menu as im
import menu_scripts as ms
from ingame_menu import look, menu
from menu_scripts import CUTSCENES, GAME, allocate, arg, call, out, put, sc, text_at, uc, word

PLAYER, LIFE = allocate(0x1C8), allocate(0xC0)
scene = {"cutscene": 0}
sounds = {}


def hud():
    return word(word(menu() + 0x15C) + 8)


def plays():
    """One that plays on: a thing with the number that who keeps it has too."""
    file, volume = text_at(word(word(arg(3)))), ms.as_g(ms.arm.UC_ARM_REG_S0)
    at = sounds.setdefault(file, allocate(8))
    put(at, at, 7)
    put(arg(0), at, 7)
    out.append(f"not ported 16c948 {file} {volume} over and over\n")
    return 0


def louder():
    out.append(f"call 19bb6c {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
    return 0


def stops():
    put(arg(1), 0, 0)
    out.append("call 1b237c \n")
    return 0


LEFT_OUT = (0x48A420, 0x48EB2C, 0x1E2FEC, 0x47813C, 0x48AE28, 0x49BB2C, 0x49C12C, 0x480128, 0x48A604, 0x47BB30, 0x48ACC0, 0x475A00, 0x498900, 0x470CF8, 0x47FBC4, 0x4787D8, 0x46D95C,
            0x47A188, 0x4743A4, 0x1F4978, 0x449CF8, 0x5089BC, 0x4F8930, 0x4F7B4C, 0x4F9A64, 0x4FC67C, 0x49E2A4, 0x480BD8)
STANDS = {**dict.fromkeys(LEFT_OUT, lambda: 0), 0x16C948: plays, 0x19BB6C: louder, 0x1B237C: stops, 0x1A5654: lambda: PLAYER if word(PLAYER + 0x130) else 0,
          0x144C58: lambda: 0, 0x13FA98: lambda: scene["cutscene"], 0x59C40C: lambda: scene["cutscene"]}


def stand_in():
    for address, does in STANDS.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def make():
    im.make()
    stand_in()
    take = allocate(0x110)
    uc.mem_write(take, bytes(0x110))
    put(word(CUTSCENES), take)
    call(0x4F6DEC, hud(), menu())


def life(energy, most, there=1):
    put(PLAYER + 0x130, LIFE if there else 0)
    put(PLAYER + 0x148, hud())                      # her movement, which is asked for its class only
    uc.mem_write(LIFE + 0x34, struct.pack("<2f", most, energy))


def hears(item):
    if not item:
        return void(call(0x4F88BC, hud()))
    at = allocate(4)
    put(at, word(word(ms.name_id(item)) + 0x10))
    call(0x4FA29C, hud(), at)


def void(_):
    return None


def cutscene(plays_now):
    scene["cutscene"] = plays_now


STATUS = "UpperComposition.StatusComposition."
SHOWN = ("UpperComposition", "LowerComposition", "SideComposition", "BackgroundLogo", STATUS + "EnergyCounter", STATUS + "EnergyFlare",
         *(f"{STATUS}EnergyTanksContainerComposition.Tank{i}" for i in range(1, 11)))


def number(at):
    phase = word(at + 0xC)
    out.append(f"number {phase}" + "".join(f" {word(at + o):08x}" for o in range(0x10, 0x24, 4)) + f" {uc.mem_read(at + 0x24, 1)[0] if phase else 0}\n")


def seen():
    at = menu()
    out.append("hud " + " ".join(str(word(at + o)) for o in (0x134, 0x13C)) + f" {word(at + 0x140) & 0xFFFFFF} {uc.mem_read(at + 0x24C1, 1)[0]} {word(hud() + 0x1F0):08x} {uc.mem_read(hud() + 0x1E8, 1)[0]}\n")
    number(at + 0x164)
    look(*SHOWN)


def steps(count):
    for _ in range(count):
        call(0x49DFDC, menu(), floats=struct.unpack("<I", struct.pack("<f", 0.0625)))
        seen()


ms.COMMANDS.update({"hud": make, "hud_life": life, "hud_hears": hears, "hud_cutscene": cutscene, "hud_steps": steps, "hud_play": lambda: call(0x470424, menu())})


def script(number, line):
    name = f"hud_{number}"
    yield "file", f"{name}.lc", f"local hud = GUI.GetDisplayObject('IngameMenuRoot.IngameMenuComposition')\nprint(pcall(function() {line} end))".encode()
    yield "run", f"{name}.lua"


def commands():
    rng = random.Random("hud")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "hud",
    yield "hud_life", 0, 0, 0                       # nobody plays yet
    yield "hud_hears", ""
    yield "hud_cutscene", 1
    yield "hud_steps", 2                            # state 1 waits for its end
    yield "hud_life", 99, 99
    yield "hud_hears", ""
    yield from script(100, "GUI.ForceIdleCinematicControlledOn()")
    yield "hud_steps", 1
    yield from script(101, "GUI.ForceIdleCinematicControlledOff()")
    yield "hud_cutscene", 0
    yield "hud_steps", 2                            # and stays, as nothing brings the HUD
    yield from script(102, "GUI.ForceIdleCinematicControlledOn()")
    yield "hud_steps", 24
    for i, name in enumerate(("Game.HUDIdleScreenGo", "Game.HUDIdleScreenLeave", "Game.HUDIdleScreenLeave", "GUI.ElevatorStartUseActionStep2InterArea", "GUI.ElevatorEndUseActionInnerArea",
                              "GUI.ForceIdleCinematicControlledOn", "GUI.ElevatorStartUseActionStep2InnerArea", "GUI.ElevatorEndUseActionInnerArea")):
        yield from script(103 + i, name + "()")
        yield "hud_steps", 20
    # A hit, another while it counts, one that is hard, none at all.
    for energy, count in (79, 3), (59.5, 6), (60.000003, 2), (24, 60), (23, 5), (49, 30), (1, 40), (99, 90):
        yield "hud_life", energy, 99
        yield "hud_hears", ""
        yield "hud_steps", count
    # By just as much as makes it faster, down and up.
    for energy, count in (24, 40), (174, 50), (99.5, 4), (24, 40), (173.5, 4):
        yield "hud_life", energy, 199
        yield "hud_hears", ""
        yield "hud_steps", count
    # Tanks: the most is told as an item, before the energy and without it.
    yield "hud_life", 99, 299
    yield "hud_hears", "ITEM_MAX_LIFE"
    yield "hud_steps", 3
    yield from script(0, "hud.UpdatePlayerMaxEnergy()")
    yield from script(1, "hud.UpdatePlayerEnergy(true)")
    yield "hud_steps", 2
    yield "hud_life", 299, 299
    yield "hud_hears", "ITEM_MAX_LIFE"
    yield "hud_hears", "ITEM_NOTHING"
    yield "hud_steps", 110
    # A cutscene comes and goes in the midst of a count, and she dies and lives again.
    yield "hud_life", 40, 1099
    yield "hud_hears", ""
    yield "hud_steps", 12
    yield "hud_cutscene", 1
    yield "hud_steps", 24
    yield "hud_cutscene", 0
    yield "hud_steps", 24
    yield "hud_life", 0, 1099
    yield "hud_hears", ""
    yield "hud_steps", 12
    yield "ingame_rest",
    yield "hud_steps", 22
    yield "hud_life", 1099, 1099
    yield from script(2, "hud.OnPlayerRevived()")
    yield "hud_play",
    yield "hud_play",
    yield "hud_steps", 40
    for i, line in enumerate(("hud.LockEnabled(false)", "hud.UnlockEnabled()", "hud.LockEnabled(true)", "hud.UpdatePlayerEnergy(false)", "hud.UpdatePlayerEnergy()", "hud.OnPlayerDead()", "hud.OnPlayerRevived(1)")):
        yield from script(3 + i, line)
        yield "hud_steps", 1
    for _ in range(60):
        most = rng.choice((99, 199, 299, 499, 1099))
        yield "hud_life", rng.choice((0, 1, 10.5, 24, 25, 49, 50, 99, 100, 150, most, most, rng.uniform(0, most))), most
        yield "hud_hears", rng.choice(("", "", "", "ITEM_MAX_LIFE"))
        yield "hud_steps", rng.choice((1, 2, 5, 9, 20, 45))


if __name__ == "__main__":
    ms.compare(commands(), True)
