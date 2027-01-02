#!/usr/bin/env python3
"""The HUD in play, ours against the original's: the pause menu made by its script from your own dump (MSR_DUMP), its state 2 (0x49E70C, 0x49E3F4, 0x44CC48, 0x472264) coming, going and
making way for a cutscene, and Samus's energy, step by step: what the HUD hears (0x4F88BC, 0x4FA29C) and what scripts call (0x4F6EE4), how it counts to a new amount, its flare, its
tanks and the two alarms (0x4F9994, 0x44F788, 0x478D54, 0x47F864, 0x49CE54, 0x16A0A8). The same of the missiles, super missiles and power bombs, by what she has and which of them she is about to
fire (0x4FC894, 0x4F9A64, 0x478E98, 0x47FBC4, 0x47A188). The bar of her Aeion (0x4FB15C, 0x49E2A4, 0x470CF8, 0x46D95C, 0x47A6C0), how an ability's icon goes red as it does nothing (0x4FA808, 0x4F9744), that she has enough DNA for a seal, and when Samus may go on after that (0x49B5D4, 0x480128), and how it goes and comes back as she gets the Scan Pulse (0x4984B4, 0x498810, 0x49883C, 0x4988DC, 0x48ACC0). What the HUD does about steady harm (0x4FC7AC, 0x4FC67C, 0x6A96B0, 0x6A97A4, 0x4F8740, 0x4F8680), with the two
values set by hand; it fails if anything of what runs here sets them.

Stood in for: the player, of whom only the life part, the amounts (0x1C895C) and the name of the gun in use (0x2A9274) are asked, her part for Aeion, and all of the state that ours leaves out. The rest is as in ingame_menu.py. Run by the test ledger (docs/testing.md)."""
import random
import struct

import ingame_menu as im
import menu_scripts as ms
from ingame_menu import look, menu
from menu_scripts import CUTSCENES, GAME, allocate, arg, call, out, put, sc, text_at, uc, word
from unicorn import UC_HOOK_MEM_WRITE

PLAYER, LIFE, HAS, GUN, AEION, TAKES, PARTS, NAMED, HUM = allocate(0x1C8), allocate(0xC0), allocate(0x10), allocate(0x10), allocate(0x3C), allocate(0x244), allocate(4), allocate(0xC), allocate(0x440)
scene = {"cutscene": 0, "gun": 0, "aeion": 0, "husk": 0, "goes to": 0, "knows": 0, "flashes": 0, "checkpoint": ""}
amounts = {}
TOTAL = "ITEM_METROID_TOTAL_COUNT"
KINDS = "MISSILE", "SUPER_MISSILE", "POWER_BOMB"
sounds = {}


def hud():
    return word(word(menu() + 0x15C) + 8)


def plays():
    """One that plays on: a thing with the number that who keeps it has too."""
    file, volume = text_at(word(word(arg(3)))), ms.as_g(ms.arm.UC_ARM_REG_S0)
    at = sounds.setdefault(file, allocate(8))
    put(at, at, 7)
    put(arg(0), at, 7)
    at_pitch = f" at {ms.as_g(ms.arm.UC_ARM_REG_S1)}" if "energytuto" in file else ""
    out.append(f"call 16c948 {file} {volume} over and over{at_pitch}\n")
    return 0


def louder():
    out.append(f"call 19bb6c {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
    return 0


def pitched():
    out.append(f"call 19bc68 {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
    return 0


def fades():
    """And is gone, which the original leaves to the sounds."""
    put(menu() + 0x2544, 0, 0)
    out.append(f"call 1e490c {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
    return 0


def stops():
    put(arg(1), 0, 0)
    out.append("call 1b237c \n")
    return 0


def amount():
    uc.reg_write(ms.arm.UC_ARM_REG_S0, bits(amounts.get(text_at(word(word(arg(1)))), 0)))
    return 0


def whole_amount():
    return int(amounts.setdefault(text_at(word(word(arg(1)))), 0.0) + 0.5)


def takes():
    """A whole number of an item, told by its hash: only the total of the Metroids is."""
    if arg(1) != scene["total"]:
        raise SystemExit("the original sets another item than was thought")
    amounts[TOTAL] = float(arg(2))
    return 0


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def goes_to_husk():
    if text_at(word(arg(1))) != "Husk_1":
        raise SystemExit("the original has the map go to another husk")
    scene["goes to"] = 1
    return 0


def flashes(what):
    def does():
        if arg(1):
            raise SystemExit("the original's flash begins without its sound")
        scene["flashes"] = int(what == "husk")         # the seal's doesn't begin in ours, which looks at how much DNA she has
        if what == "husk":
            out.append("call 16c948 gui/hud_eggfound.wav\n")
        return 0
    return does


def was_shown():
    scene["husk"] = 0
    return 0


def keeps():
    sp = uc.reg_read(ms.arm.UC_ARM_REG_SP)
    if text_at(word(arg(2))) or (arg(3), *(word(sp + 4 * i) for i in range(4))) != (1, 0, 1, 0, 1):
        raise SystemExit("the original keeps a checkpoint in another way than ours")
    scene["checkpoint"] = text_at(word(arg(1)))
    return 1


def knows():
    if text_at(word(arg(2))) != "husk" or arg(3) != 1 or word(uc.reg_read(ms.arm.UC_ARM_REG_SP)):
        raise SystemExit("the original's legend gets another sign than was thought")
    scene["knows"] = 1
    return 0


LEFT_OUT = (0x48A420, 0x48EB2C, 0x1E2FEC, 0x48AE28, 0x49C12C, 0x51002C, 0x510704, 0x48A604, 0x475A00, 0x498900,
            0x1F4978, 0x449CF8, 0x5089BC, 0x4F8930, 0x4FA808)
STANDS = {**dict.fromkeys(LEFT_OUT, lambda: 0), 0x16C948: plays, 0x19BB6C: louder, 0x19BC68: pitched, 0x1E490C: fades, 0x1B237C: stops, 0x1A5654: lambda: PLAYER if word(PLAYER + 0x130) else 0,
          0x144C58: lambda: scene["aeion"], 0x1C895C: amount, 0x2A9274: lambda: scene["gun"], 0x13FA98: lambda: scene["cutscene"], 0x59C40C: lambda: scene["cutscene"],
          0x186F58: whole_amount, 0x1A9FBC: takes, 0x51019C: goes_to_husk, 0x16B914: flashes("seal"), 0x16BD84: flashes("husk"), 0x335D70: was_shown, 0x1802E0: keeps, 0x1E472C: knows}


hooks = {}


def stand_in():
    for address, does in STANDS.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            hooks[address] = uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def make():
    if 0x4FC894 in im.OWN:
        uc.hook_del(im.OWN.pop(0x4FC894))
        stand_in()
    im.make()
    stand_in()
    take = allocate(0x110)
    uc.mem_write(take, bytes(0x110))
    put(word(CUTSCENES), take)
    put(TAKES, 0x6D8D20)                            # her part for the DNA, the only one in the player's list
    put(TAKES + 0x28, NAMED)
    put(NAMED + 8, word(ms.name_id("ADNSCANNERUSER")))
    put(PARTS, TAKES)
    put(PLAYER + 0x44, PARTS, 1)
    put(TAKES + 0x240, 0)
    call(0x4F6DEC, hud(), menu())
    call(0x4F952C, hud())                           # of the HUD's start, which is stood in for
    for value in hud() + 0x1EC, hud() + 0x1F4:
        uc.hook_add(UC_HOOK_MEM_WRITE, set_by_the_game, begin=value, end=value + 3 if value == hud() + 0x1EC else value)


def set_by_the_game(*of_it):
    raise SystemExit(f"the original sets a value of the HUD that was thought to be set by nothing, at 0x{uc.reg_read(sc.PC):08X}")


def life(energy, most, there=1):
    put(PLAYER + 0x130, LIFE if there else 0)
    put(PLAYER + 0x148, hud())                      # her movement, which is asked for its class only
    uc.mem_write(LIFE + 0x34, struct.pack("<2f", most, energy))


def fires(gun, *of_each):
    """Which gun is in use, and of each kind how many she has and can have. Without a gun: she has no gun part, and with "-" the parts for both are there but neither is in use."""
    scene["gun"] = ms.name_id(gun)
    put(PLAYER + 0x18C, HAS)
    put(PLAYER + 0x1A4, GUN if gun else 0)
    for kind, has, most in zip(KINDS, of_each[::2], of_each[1::2]):
        amounts[f"ITEM_WEAPON_{kind}_CURRENT"], amounts[f"ITEM_WEAPON_{kind}_MAX"] = has, most


def aeion(amount, most, cost, there=1, alpha=0.0):
    scene["aeion"] = AEION if there else 0
    uc.mem_write(AEION + 0x30, struct.pack("<2f", most, amount))
    put(0x77B1B8 + 0x38, bits(cost))
    put(menu() + 0x2564, bits(alpha))                # by what of the abilities isn't ported


def enough():
    """She has enough DNA for the seal, and her part waits."""
    scene["flashes"] = 0
    put(TAKES + 0x240, 0)
    call(0x49B5D4, menu(), 0)


def husk():
    """The seal has lit the husk of the next Metroid."""
    scene["husk"], scene["flashes"] = 1, 0
    named = allocate(20)
    text = allocate(8)
    uc.mem_write(text, b"Husk_1\0")
    put(named, text, 6, 0, 0, word(word(ms.name_id("Husk_1")) + 0x10))
    call(0x499B74, menu(), named)


def metroids(total=None, defeated=None):
    scene["total"] = word(word(ms.name_id(TOTAL)) + 0x10)
    if total is not None:
        amounts[TOTAL], amounts["ITEM_METROID_COUNT"] = float(total), float(defeated)
        call(0x169FC0, menu())
    out.append(f"metroids {bits(amounts[TOTAL]):08x} {word(menu() + 0x3A4):08x}\n")
    look(COUNTS + "MetroidCounter")


def pauses(*which):
    uc.mem_write(word(0x76F32C) + 0xEE0, bytes(which))


def lock_of(at):
    return "lock " + "".join(str(uc.mem_read(at + o, 1)[0]) for o in range(0x24C2, 0x24C7)) + f" {uc.mem_read(at + 0x24D8, 1)[0]}" + "".join(f" {word(at + o):08x}" for o in range(0x24C8, 0x24D8, 4)) + "\n"


def locks(*lit):
    """With nothing: unlocks. With one: as she may use her abilities again (0x306410)."""
    if len(lit) == 4:
        call(0x480BD8, menu(), *lit)
    elif not lit:
        call(0x47BD2C, menu(), 0)
    elif not uc.mem_read(menu() + 0x24D8, 1)[0]:
        call(0x47BD24, menu())
    out.append(lock_of(menu()))


def hears(item):
    if item == "aeion":
        return void(call(0x4FB15C, hud()))
    if item == "second gun":
        return void(call(0x4F9A54, hud()))
    if not item:
        return void(call(0x4F88BC, hud()))
    at = allocate(4)
    put(at, word(word(ms.name_id(item)) + 0x10))
    call(0x4FA29C, hud(), at)


def void(_):
    return None


def cutscene(plays_now):
    scene["cutscene"] = plays_now


COUNTS = "LowerComposition.LowerInfoComposition."
STATUS = "UpperComposition.StatusComposition."
BAR = STATUS + "SpecialEnergyBarComponents"
SHOWN = ("UpperComposition", "LowerComposition", "SideComposition", "BackgroundLogo", STATUS + "EnergyCounter", STATUS + "EnergyFlare",
         *(STATUS + part for part in ("SGC_Missile", "MissilesFlare", "SGI_Missile", "MissilesSelection", "SGC_SuperMissile", "SuperMissilesFlare", "SGI_SuperMissile", "SuperMissilesSelection",
                                      "SGC_PowerBomb", "PowerBombsFlare", "SGI_PowerBomb", "PowerBombsSelection")),
         STATUS + "FlareSE", BAR, "UpperComposition.SpecialAbilitiesIconsComposition", *(f"{BAR}.SEB_{strip}_{part}" for strip in ("Current", "Previous", "SPH") for part in ("Left", "Middle", "Right")),
         *(f"{BAR}.{part}" for part in ("SEB_Max_Middle", "LineBarsLow_02", "LineBarsLow_03")),
         *(f"{STATUS}EnergyTanksContainerComposition.Tank{i}" for i in range(1, 11)),
         *(COUNTS + part for part in ("DNACounter", "DNAFlare", "DNAMechIcon", "DNAMechCounter", "MechFlare", "MetroidCounter", "MetroidRadar", "MetroidRadarColor", "MetroidRadarWhite", "MetroidFlare")))


def number(at):
    phase = word(at + 0xC)
    out.append(f"number {phase}" + "".join(f" {word(at + o):08x}" for o in range(0x10, 0x24, 4)) + f" {uc.mem_read(at + 0x24, 1)[0] if phase else 0}\n")


def seen():
    at = menu()
    out.append("hud " + " ".join(str(word(at + o)) for o in (0x134, 0x13C)) + f" {word(at + 0x140) & 0xFFFFFF} {uc.mem_read(at + 0x24C1, 1)[0]} {word(hud() + 0x1F0):08x} {uc.mem_read(hud() + 0x1E8, 1)[0]}\n")
    for its in 0x164, 0x18C, 0x1B4, 0x1DC, 0x204, 0x33C, 0x364:
        number(at + its)
    out.append("aeion" + "".join(f" {word(at + o):08x}" for o in (0x255C, 0x2560, 0x2564)) + "\n")
    out.append(f"enough {word(at + 0x24DC)} {word(at + 0x24E0):08x} {word(TAKES + 0x240):08x} {scene['husk']} {scene['goes to']}{scene['knows']} {scene['flashes']} '{scene['checkpoint']}'\n")
    out.append(lock_of(at))
    look(*SHOWN)


def harm(least=None, low=None):
    """The HUD's own step, after the two values are set by hand."""
    at = hud()
    if least is not None:
        put(at + 0x1EC, bits(float(least)))
        uc.mem_write(at + 0x1F4, bytes([low]))
    if 0x4FC7AC in im.OWN:
        uc.hook_del(im.OWN.pop(0x4FC7AC))
    uc.mem_write(menu() + 0x151, b"\1")              # the pause menu isn't open
    call(0x4FC7AC, at, floats=(bits(0.0625),))
    say_harm(at)
    fade = call(0x4A8944, im.part(STATUS + "UpperScreenHighlight"))
    call(word(word(fade) + 0xC), fade, floats=(bits(0.0625),))
    look(STATUS + "UpperScreenHighlight")


def say_harm(at):
    now = word(at + 0x1B4)
    out.append(f"harm {word(now + 8) if now else 4} {word(at + 0x1E0)} {uc.mem_read(at + 0x1E4, 1)[0]} {uc.mem_read(at + 0x1F5, 1)[0]} {word(at + 0x1F8):08x} {word(at + 0x1FC):08x}\n")


def hit(without_reaction, count):
    """A hit takes energy from her (0x4F7808), and so many eighths of a second after it. What shakes is told, as in taken()."""
    at, parts = hud(), [STATUS + name for name in ("EnergyCounter", "EnergyTanksContainerComposition", "UpperScreenHighlight")]

    named = {im.part(name): name for name in parts}

    def shakes():
        out.append(f"{named[arg(0)]} shakes by {text_at(word(arg(1)))} {ms.as_g(ms.arm.UC_ARM_REG_S0)} for {ms.as_g(ms.arm.UC_ARM_REG_S1)}\n")
        return 0
    sc.CALLED[0x4A82B0] = shakes
    hook = uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=0x4A82B0, end=0x4A82B0)
    told = allocate(4)
    uc.mem_write(told, bytes([without_reaction]))
    if call(0x4F7808, at, told) != 1:
        raise SystemExit("the original's HUD wouldn't hear of the next hit")
    uc.hook_del(hook)
    say_harm(at)
    look(*parts)
    for _ in range(count):
        for name in parts:
            fade = call(0x4A8944, im.part(name))
            call(word(word(fade) + 0xC), fade, floats=(bits(0.125),))
        look(*parts)


def heard():
    """A sound that plays once: how loud and high, how it begins, for which group and limit."""
    sp = uc.reg_read(ms.arm.UC_ARM_REG_SP)
    out.append(f"heard {text_at(word(word(arg(3))))}" + "".join(f" {uc.reg_read(ms.arm.UC_ARM_REG_S0 + i):08x}" for i in range(3)) + f" {arg(2)} {text_at(word(word(word(sp + 4))))} {word(sp)}\n")
    put(arg(0), 0, 0)
    return 0


def refuses(name, too_little, cannot_stop, taken):
    """An ability does nothing (0x4F9744), and the half second after it."""
    at = hud()
    kept, sc.CALLED[0x16C948] = sc.CALLED[0x16C948], heard
    if 0x4FA808 in hooks:                            # which finds the icons
        uc.hook_del(hooks.pop(0x4FA808))
        call(0x4FA808, at)
    uc.mem_write(at + 0x390, bytes([taken]))
    named = allocate(4)
    put(named, word(ms.name_id(name)))
    call(0x4F9744, at, named, too_little, cannot_stop)
    icon = f"UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector.{name}.Icon"
    for _ in range(4):
        look(icon)
        fade = call(0x4A8944, im.part(icon))
        call(word(word(fade) + 0xC), fade, floats=(bits(0.1875),))
    look(icon)
    sc.CALLED[0x16C948] = kept


def hums():
    """The button that ends all her abilities is held, as far as its hum goes."""
    put(HUM, HUM, 7)
    put(hud() + 0x388, HUM, 7)
    out.append("call 16c948 generic/cancelpowers_hum.wav 0.5 over and over\n")


def cancels(seconds, owned):
    """The button is held for so long, with so many abilities of the four: the red cross that grows to end them all (0x4F7CE0)."""
    begun = []

    def begins():
        put(arg(0), HUM, 7)
        sp = uc.reg_read(ms.arm.UC_ARM_REG_SP)
        if (arg(2), word(sp), text_at(word(word(word(sp + 4)))), uc.reg_read(ms.arm.UC_ARM_REG_S0 + 1), uc.reg_read(ms.arm.UC_ARM_REG_S0 + 2)) != (4, 1, "DEFAULT", bits(1), 0):
            raise SystemExit("the original's hum is another kind of sound than ours")
        begun.append(f"call 16c948 {text_at(word(word(arg(3))))} {ms.as_g(ms.arm.UC_ARM_REG_S0)} over and over\n")
        out.extend(begun)
        return 0

    def swells():                                    # as it begins too, where it changes nothing
        return 0 if begun else louder()

    def ends():
        put(hud() + 0x388, 0, 0)
        out.append(f"call 1e490c {ms.as_g(ms.arm.UC_ARM_REG_S0)}\n")
        return 0
    put(HUM, HUM, 7)
    put(HUM + 0x10, HUM + 0x100, 4)                     # her part: the abilities that she could have, and for how long the button is down
    put(HUM + 0x60, bits(seconds))
    put(0x77A678 + 0x50, bits(0.3), bits(1.3))
    for i in range(4):
        put(HUM + 0x100 + 4 * i, HUM + 0x200 + 0x80 * i)
        put(HUM + 0x200 + 0x80 * i + 0x3C, 4 if i < owned else 1)
    at = hud()
    if 0x4FA808 in hooks:                            # which finds the signs
        uc.hook_del(hooks.pop(0x4FA808))
        call(0x4FA808, at)
    does = {0x270C60: lambda: HUM - 0x20, 0x16C948: begins, 0x19BB6C: swells, 0x1E490C: ends, 0x59774C: lambda: 0, 0x4FA3D0: lambda: 0}   # the last: the signs, which follow
    kept = {each: sc.CALLED.get(each) for each in does}
    new = [uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=each, end=each) for each in does if each not in sc.CALLED]
    sc.CALLED.update(does)
    call(0x4F7CE0, at, floats=(0,))
    for each in new:
        uc.hook_del(each)
    for each, was in kept.items():
        sc.CALLED.pop(each) if was is None else sc.CALLED.update({each: was})
    look(*(f"UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector.Cancel{each}" for each in ("TL", "TR", "BL", "BR")))


ABILITIES = ("ScanningPulse", "EnergyShield", "EnergyWave", "PhaseDisplacement")


def blinks(seconds, *states):
    """The signs of her abilities in those states (0x4F8930), with so many seconds left for which a blow has taken them from her; the first is chosen."""
    part, its = HUM - 0x20, HUM + 0x200
    put(part + 0x30, HUM + 0x100, 4), put(part + 0x48, its), put(part + 0x9C, bits(seconds))
    for i, name in enumerate(ABILITIES):
        at = its + 0x80 * i
        put(HUM + 0x100 + 4 * i, at), put(at + 0x3C, states[i]), put(at + 0x50, 0), put(at + 0x5C, 0)
        put(at + 0x48, at + 0x70), put(at + 0x70, word(ms.name_id(name)))
    at = hud()
    if 0x4FA808 in hooks:                            # which finds the signs
        uc.hook_del(hooks.pop(0x4FA808))
        call(0x4FA808, at)
    kept = sc.CALLED.pop(0x4F8930)
    uc.hook_del(hooks.pop(0x4F8930))
    does = {0x270C60: lambda: part, 0x5E33DC: lambda: int(word(arg(0) + 0x3C) in (5, 6))}
    new = [uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=each, end=each) for each in does]
    sc.CALLED.update(does)
    call(0x4F8930, at, 0)
    for each in new:
        uc.hook_del(each)
    for each in does:
        del sc.CALLED[each]
    sc.CALLED[0x4F8930] = kept
    hooks[0x4F8930] = uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=0x4F8930, end=0x4F8930)
    look(*(f"UpperComposition.SpecialAbilitiesIconsComposition.AbilitiesSelector.{name}.{each}" for name in ABILITIES for each in ("Frame", "Icon", "FX_Static", "FX_Dynamic")))


def dna_comes(on):
    """She takes DNA out of a Metroid, or has it."""
    uc.mem_write(menu() + 0x2568, bytes([on]))


def taken():
    """A blow takes her abilities (0x4F8900): what of the menu shakes, and how. The shaking itself (0x4A82B0) tests/menus/test_effects.py has."""
    def shakes():
        which = {word(word(menu() + at) + 8): name for at, name in ((0x260, "bar"), (0x264, "cross"))}[arg(0)]
        out.append(f"{which} shakes by {text_at(word(arg(1)))} {ms.as_g(ms.arm.UC_ARM_REG_S0)} for {ms.as_g(ms.arm.UC_ARM_REG_S1)}\n")
        return 0
    sc.CALLED[0x4A82B0] = shakes
    hook = uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=0x4A82B0, end=0x4A82B0)
    call(0x4F8900, hud())
    uc.hook_del(hook)
    out.append(f"taken {uc.mem_read(hud() + 0x390, 1)[0]}\n")


def steps(count):
    for _ in range(count):
        call(0x49DFDC, menu(), floats=struct.unpack("<I", struct.pack("<f", 0.0625)))
        seen()


ms.COMMANDS.update({"hud": make, "hud_life": life, "hud_hears": hears, "hud_fires": fires, "hud_aeion": aeion, "hud_enough": enough, "hud_husk": husk, "hud_pauses": pauses, "hud_harm": harm, "hud_hit": hit, "hud_blinks": blinks, "hud_refuses": refuses, "hud_cancels": cancels, "hud_hums": hums, "hud_dna_comes": dna_comes, "hud_taken": taken, "hud_seal": lambda: void(call(0x478138, menu(), 0)), "hud_metroids": metroids, "hud_cutscene": cutscene, "hud_steps": steps, "hud_lock": locks, "hud_play": lambda: void(call(0x470424, menu()))})


def script(number, line):
    name = f"hud_{number}"
    yield "file", f"{name}.lc", f"local hud = GUI.GetDisplayObject('IngameMenuRoot.IngameMenuComposition')\nprint(pcall(function() {line} end))".encode()
    yield "run", f"{name}.lua"


def commands():
    rng = random.Random("hud")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "hud",
    yield "send", "IngameMenuRoot.IngameMenuComposition", 0   # as it does in play when the root is on: it is entered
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
    yield from script(0, "hud:UpdatePlayerMaxEnergy()")
    yield from script(1, "hud:UpdatePlayerEnergy(true)")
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
    yield from script(2, "hud:OnPlayerRevived()")
    yield "hud_play",
    yield "hud_play",
    yield "hud_steps", 40
    for i, line in enumerate(("hud:LockEnabled(false)", "hud:UnlockEnabled()", "hud:LockEnabled(true)", "hud:UpdatePlayerEnergy(false)", "hud:UpdatePlayerEnergy()", "hud:OnPlayerDead()", "hud:OnPlayerRevived(1)")):
        yield from script(3 + i, line)
        yield "hud_steps", 1
    # What is fired: none yet, then missiles, a shot, a drop, all kinds.
    for given in (("-", 0, 0, 0, 0, 0, 0), ("-", 24, 24, 0, 0, 0, 0), ("Missile", 24, 24, 0, 0, 0, 0), ("Missile", 23, 24, 0, 0, 0, 0), ("Missile", 22, 24, 0, 0, 0, 0), ("-", 24, 24, 0, 0, 0, 0), ("SuperMissile", 24, 27, 5, 10, 0, 0),
                  ("PowerBomb", 27, 27, 10, 10, 1, 5), ("PowerBomb", 27, 27, 10, 10, 0, 5), ("", 3, 27, 3, 10, 3, 5), ("Missile", 0, 200, 9.5, 10, 5, 5), ("Missile", 30, 200, 10, 10, 2.5, 5), ("Missile", 180, 200, 0, 10, 0, 5)):
        yield "hud_fires", *given
        yield "hud_hears", "second gun"
        yield "hud_steps", 14
    yield from script(20, "hud:UpdateSecondaryGunsInfo()")
    yield from script(21, "hud:UpdateSecondaryGunsInfo(1)")
    yield "hud_steps", 60
    # Aeion: none yet, all, some used up, a drop, more while it grows and as it is done, less while it grows, a container, nothing left.
    yield "hud_aeion", 500, 1000, 100, 0
    yield "hud_hears", "aeion"
    yield "hud_steps", 1
    for amount, most, count in ((1000, 1000, 40), (700, 1000, 6), (240, 1000, 40), (290, 1000, 12), (340, 1000, 3), (390, 1000, 30), (600, 1000, 6), (300, 1000, 4), (650, 1000, 20), (1000, 1000, 50), (980, 1000, 5), (1000, 1000, 9),
                                (500, 1000, 3), (1000, 1150, 60), (1150, 1150, 60), (0, 1150, 50), (0.5, 1150, 10), (3, 1150, 10), (2200, 2200, 90), (2200, 2200, 2), (0, 0, 30), (float("nan"), 1000, 6), (400, 1000, 30)):
        yield "hud_aeion", amount, most, 100, 1, 0.75
        yield "hud_hears", "aeion"
        yield "hud_steps", count
    yield "hud_aeion", 150, 1000, 250, 1
    yield from script(22, "hud:UpdatePlayerSpecialEnergy()")
    yield from script(23, "hud:UpdatePlayerSpecialEnergy(true)")
    for which in (1, 0), (0, 1), (0, 0):
        yield "hud_pauses", *which
        yield "hud_steps", 3
    yield "hud_cutscene", 1                         # as it grows
    yield "hud_aeion", 900, 1000, 100, 1
    yield "hud_hears", "aeion"
    yield "hud_steps", 24
    yield "hud_cutscene", 0
    yield "hud_steps", 24
    # The scene of the Scan Pulse: what she has is shown at once, the bar is gone and comes back; again before it is back, and as the HUD goes.
    for i, (amount, line, count) in enumerate(((300, "ScanningPulseTutorialSE_A", 3), (1000, "ScanningPulseTutorialSE_XY", 9), (1000, "ScanningPulseTutorialSE_A", 9), (400, "ScanningPulseTutorialSE_XY", 5),
                                               (900, "ScanningPulseTutorialSE_XY", 20), (500, "ScanningPulseTutorialSE_C", 12), (1000, "ScanningPulseTutorialSE_XY", 2))):
        yield "hud_aeion", amount, 1000, 100, 1
        if i != 1:
            yield "hud_hears", "aeion"
        yield from script(60 + i, f"Game.{line}()")
        yield "hud_steps", count
    yield from script(70, "Game.HUDIdleScreenGo()")
    yield "hud_steps", 24
    yield from script(71, "Game.HUDIdleScreenLeave()")
    yield "hud_steps", 40
    # Enough DNA: until its end, with a cutscene in between, and again before it is over.
    yield "hud_enough",
    yield "hud_steps", 45
    yield "hud_cutscene", 1
    yield "hud_steps", 24
    yield "hud_cutscene", 0
    yield "hud_steps", 100
    yield "hud_enough",
    yield "hud_steps", 60
    yield "hud_enough",
    yield "hud_steps", 120
    # The same for a husk; and one follows on the other before it is over, both ways.
    yield "hud_husk",
    yield "hud_steps", 125
    yield "hud_husk",
    yield "hud_steps", 60
    yield "hud_enough",
    yield "hud_steps", 125
    yield "hud_husk",
    yield "hud_steps", 125
    # The DNA she carries: none, some, more while it counts, less, by the item and by a script. A board that hasn't got it counts as none.
    for i, (dna, count) in enumerate(((None, 1), (1, 2), (3, 30), (2, 3), (39, 4), (39.5, 40), (0, 2), (40, 5), (10, 30), (10, 1))):
        if dna is not None:
            yield from script(200 + i, f"Blackboard.SetProp('PLAYER_INVENTORY', 'ITEM_ADN', 'f', {dna})")
        if i % 3 == 2:
            yield from script(220 + i, "hud:UpdateDNACounter()")
        else:
            yield "hud_hears", "ITEM_ADN"
        yield "hud_steps", count
    # The seal in use: the first time at once, then it counts; another one, a break, and one that is unknown to the board.
    for i, (seal, used, most, count) in enumerate((("", 0, 0, 1), ("LE_One", 0, 5, 2), ("LE_One", 1, 5, 3), ("LE_One", 2, 5, 25), ("LE_One", 1, 5, 2), ("LE_One", 5, 5, 40), ("LE_Two", 0, 12, 2), ("", 0, 12, 2), ("LE_Two", 9, 12, 4), ("LE_Two", 50, 60, 6),
                                                   ("LE_Two", 45, 60, 25), ("LE_Two", 45, 61, 1), ("LE_Three", None, 3, 3))):
        for j, line in enumerate((f"'GAME', 'CurrentDNAMechID', 's', '{seal}'", "'GAME', 'CurrentDNAMechScenario', 's', 's010_area1'", f"'GAME', 'CurrentDNAMechMax', 'i', {most}",
                                  *([f"'s010_area1', 'entity_{seal}_usedDNA', 'i', {used}"] if used is not None else []))):
            yield from script(300 + 10 * i + j, f"Blackboard.SetProp({line})")
        yield "hud_seal",
        yield "hud_steps", count
    yield "hud_play",                               # as play begins anew
    yield "hud_steps", 24
    # The Metroids left. A total that isn't there yet is 40, and a script makes it more.
    for total, defeated in (0, 0), (0, 3), (40, 12), (40, 40), (40, 41), (50, 7):
        yield "hud_metroids", total, defeated
    yield from script(500, "Game.IncrementMetroidTotalCount(10)")
    yield "hud_metroids",
    # The lock of the panels: each way out, both changed in the midst, by scripts, and as the HUD comes and goes. The alarm is silent meanwhile.
    yield "hud_life", 20, 99
    yield "hud_hears", ""
    yield "hud_steps", 40
    for lit in (0, 0, 0, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1), (1, 1, 0, 1):
        for count in 3, 10:
            yield "hud_lock", *lit
            yield "hud_steps", count
            yield "hud_lock",
            yield "hud_steps", count
    yield "hud_lock", 1, 0, 0, 1                    # from one to another
    yield "hud_steps", 10
    yield "hud_lock", 0, 1, 1, 0
    yield "hud_steps", 5
    yield "hud_life", 60, 99                        # what is shown changes under it, and the alarm with it
    yield "hud_hears", ""
    yield "hud_steps", 12
    yield "hud_life", 10, 99
    yield "hud_hears", ""
    yield "hud_steps", 30
    yield "hud_lock", 1                             # her abilities do
    yield "hud_steps", 10
    for i, line in enumerate(("Game.HUDAvailabilityGoOff(false, false, false, false)", "Game.HUDAvailabilityGoOn()", "Game.HUDAvailabilityGoOff(true, false, true, false)", "Game.HUDAvailabilityGoOn(false)",
                              "Game.SetIgnoreHUDAvailabilityActivationByAbilityComponent(true)", "Game.HUDAvailabilityGoOff(false, true, false, true)")):
        yield from script(600 + i, line)
        yield "hud_steps", 5
    yield "hud_lock", 1                             # her abilities don't, as a script said
    yield "hud_steps", 3
    yield from script(610, "Game.SetIgnoreHUDAvailabilityActivationByAbilityComponent(false)")
    yield "hud_lock", 1
    yield "hud_steps", 10
    for i, (line, count) in enumerate((("GUI.ElevatorStartUseActionStep1InnerArea()", 4), ("GUI.ElevatorStartUseActionStep2InnerArea()", 20), ("GUI.ElevatorEndUseActionInnerArea()", 24))):
        yield from script(620 + i, line)
        yield "hud_steps", count
    yield "hud_lock", 1
    yield "hud_steps", 10
    for lit, count in ((0, 0, 0, 0), 2), ((1, 0, 0, 1), 12):   # it goes and comes while it is locked, and is unlocked while it is away
        yield "hud_lock", *lit
        yield "hud_steps", count
        yield from script(630 + 4 * count, "Game.HUDIdleScreenGo()")
        yield "hud_steps", 20
        yield from script(631 + 4 * count, "Game.HUDIdleScreenLeave()")
        yield "hud_steps", 7
        yield "hud_lock",
        yield "hud_steps", 20
    yield "hud_lock", 0, 0, 0, 0
    yield "hud_cutscene", 1
    yield "hud_steps", 24
    yield "hud_cutscene", 0
    yield "hud_steps", 24
    yield "hud_lock",
    yield "hud_steps", 10
    # Steady harm, by the scripts and by the two values.
    for i, (line, *values) in enumerate((("",), ("hud:OnContinuousDamageStart()",), ("hud:OnContinuousDamageStart()",), ("hud:OnContinuousDamageEnd()",), ("", 2000, 1), ("", 2000, 1), ("hud:OnContinuousDamageStart()", 2000, 1),
                                         ("hud:ResetContinuousDamage()", 2000, 1), ("hud:StartImpactDamageAnimation(0.5)", 2000, 1), ("", 2000, 0), ("hud:OnContinuousDamageStart()", 2000, 0), ("hud:OnContinuousDamageEnd()", 2000, 0),
                                         ("", 2000, 1), ("", -1, 1), ("hud:StartImpactDamageAnimation()", -1, 0), ("hud:ResetContinuousDamage()", 2000, 0))):
        if line:
            yield from script(30 + i, line)
        yield "hud_harm", *values
    yield "hud_harm", -1, 0
    # Low energy, which nothing in the game sets: its light comes and goes, until she isn't low any more or has more than the least. At the edge of it, and with no number, it goes on.
    yield "hud_life", 64, 99
    for least, low, count in ((64, 1, 8), (63.9999, 1, 2), (64, 1, 1), (63.99999, 1, 3), (64, 0, 2), (65, 1, 2), ("nan", 1, 9), ("nan", 0, 2), ("inf", 1, 9), (-1, 1, 2)):
        for _ in range(count):
            yield "hud_harm", least, low
    yield "hud_harm", -1, 0
    # Hits: one that she reacts to and its whole time, one in the midst of another, a steady harm's every half second, and both kinds after each other.
    for without_reaction, count in (0, 6), (0, 2), (0, 5), (1, 3), (1, 4), (1, 5), (1, 1), (0, 1), (1, 2), (0, 0), (0, 6):
        yield "hud_hit", without_reaction, count
    yield "hud_harm", -1, 0
    # An ability does nothing: each of them, for each reason, and while a blow has taken them from her.
    for ability in "ScanningPulse", "EnergyShield", "EnergyWave", "PhaseDisplacement":
        for reason in (0, 0), (1, 0), (0, 1):
            for taken in 0, 1:
                yield "hud_refuses", ability, *reason, taken
    # The button that ends all abilities is held: along its whole time, around each edge between two pictures, and with too few abilities.
    for seconds in (0, 0.25, 0.3, 0.31, *(0.3 + k / 14 + by for k in range(1, 14) for by in (-1e-4, 1e-4)), 1.29, 1.3, 1.31, 0):
        yield "hud_cancels", seconds, 2
    for owned in 1, 2, 4, 0:
        yield "hud_cancels", 0.8, owned
    for states in (4, 5, 3, 1), (4, 4, 5, 2), (2, 2, 2, 2):        # as they are, and then taken from her, all through the time that it lasts
        yield "hud_blinks", -1, *states
        for i in range(13):
            yield "hud_blinks", 2.5 - 0.1875 * i, 2, 2, 2 if states[2] != 1 else 1, states[3]
    yield "hud_blinks", 0, 4, 4, 4, 4
    yield "hud_blinks", 1.1, 2, 1, 2, 2                            # one that she had is gone meanwhile, and then the other way round
    yield "hud_blinks", 0, 4, 1, 4, 4
    yield "hud_blinks", 1.1, 2, 2, 2, 2
    yield "hud_blinks", 0, 4, 4, 4, 4
    # She takes DNA, and has it: the light beside her count comes and goes, beginning at both ends of its way.
    for on, steps in (1, 6), (1, 7), (0, 3), (1, 25), (0, 30), (1, 2), (0, 9):
        yield "hud_dna_comes", on
        yield "hud_steps", steps
    # Such a blow: the cross shakes, and the bar while it still shows what she lost.
    for behind in False, True:
        yield "hud_aeion", 1000, 1000, 0, 1, 1
        yield "hud_hears", "aeion"
        yield "hud_steps", 40
        if behind:
            yield "hud_aeion", 300, 1000, 0, 1, 1
            yield "hud_hears", "aeion"
        yield ("hud_taken",)
    for _ in range(60):
        if rng.random() < 0.7:
            yield "hud_fires", rng.choice(("Missile", "SuperMissile", "PowerBomb", "-")), *(x for most in (rng.choice((0, 24, 99, 255)), rng.choice((0, 10, 30)), rng.choice((0, 5, 15))) for x in (rng.choice((0, most, rng.randint(0, most), rng.randint(0, most))), most))
            yield "hud_hears", "second gun"
        if rng.random() < 0.5:
            most = rng.choice((0, 1000, 1050, 1600, 2200))
            yield "hud_aeion", rng.choice((0, most, rng.randint(0, most), rng.uniform(0, most))), most, rng.choice((0, 50, 100, 300)), 1, rng.choice((0, 1))
            yield "hud_hears", "aeion"
        most = rng.choice((99, 199, 299, 499, 1099))
        yield "hud_life", rng.choice((0, 1, 10.5, 24, 25, 49, 50, 99, 100, 150, most, most, rng.uniform(0, most))), most
        yield "hud_hears", rng.choice(("", "", "", "ITEM_MAX_LIFE"))
        if rng.random() < 0.3:
            yield "hud_lock", *rng.choice(((), (1,), *(tuple(rng.randrange(2) for _ in range(4)) for _ in range(3))))
        yield "hud_steps", rng.choice((1, 2, 5, 9, 20, 45))


if __name__ == "__main__":
    ms.compare(commands(), True)
