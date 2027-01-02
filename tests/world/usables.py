#!/usr/bin/env python3
"""The part of a thing that the player uses, ours (src/game/world/usable_component.h) against the original's (0x2FB60C, vtable 0x6CFC44): its settings are drawn, it is given its states (0x2F941C) and
is found, prepared, used, asked, left and stopped (0x2FB17C, 0x2F95F4, 0x2FB350, 0x2F9BF0, 0x2F9F7C, 0x2F9F94, 0x2FAA6C, 0x2FB0EC, 0x2FAF00, 0x2FAFB0, 0x2FB560), turned on and off (0x2FB090), told what
is kept of the game (0x2FAB98), made anew (0x2F9E20) and stepped (0x2FB07C, 0x6A65F8, 0x6A6504, 0x6A676C, with the states' own functions), while the player is there or not, can do some of the actions,
and actions play or are over, or take hold of it (0x2F9FDC, 0x2BDBEC). The same for the one of Samus's ship (0x3AFEF4, vtable 0x6D7940), which fills up her life, items and reserve tanks (0x5AC738, 0x2F9B90, 0x2FAD44, 0x2F99FC),
for the two places that fill up only her ammunition or only her energy (0x3A22EC and 0x3A7B3C, vtables 0x6D6AE4 and 0x6D71A0; 0x5AC5A8, 0x5AC6C8, and their effects by 0x3A2434 and 0x3A7C84), and for a save station's (0x405400, vtable 0x6DC910), with two effects of its own (0x1C5C40, 0x1F1F4C, 0x1E0858) and the sign in the map's legend (0x1E472C), and for an elevator's (0x3C7320, vtable 0x6D9420; 0x3C7364, 0x3C73D8, 0x3C7434, 0x3C75E8, 0x3C7678, 0x3C7790, 0x5BF5BC, 0x5BF5EC), and for a Teleport Station's (0x3FAFD8, vtable 0x6DBCF0, with the stations that are kept, its two materials' colors and the ride's text; 0x3FAEF4, 0x3FB040, 0x3FACBC, 0x3FB478, 0x3FB8F0, 0x3FB97C, 0x3FB110, 0x3FB714), while the music is there or not as Samus comes into a level. Compared after each: which actions are started for whom, which scripts are called, what each function answers, all that the part keeps, where the player is and what is kept.

Stood in for: what the player has of life and items (0x145114's last call, 0x1C895C, 0x1A9FE0), filling her Aeion (0x3BC410; special_energy compares that), the ship's music, that the game is saved (0x26F074; of a station's under which names), after which the ship's
original's use is ended by the test as ours does by itself, the player's input (0x145164), the actions (0x1E1FF8, 0x203F64, 0x19E888), scripts (0x20F0F0, 0x18406C), the smart object it belongs to, and the
blackboard's section (0x1C5428). What is heard is compared as both ask for it (sounds_noted.py). That the gun's charge ends (0x2A7CE4), the camera's file stops (0x1344BC), what the lower screen is told (0x480BD8, 0x470424, 0x49ADC8, and of Reserve Tanks 0x49C9F8, 0x49BAF4, 0x49D358), and an elevator's music and map (0x172CA4, 0x365CF4, 0x508660, 0x50885C, 0x270EA8) isn't compared here, though ours has it. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import panels_noted  # noqa: E402
import sounds_noted  # noqa: E402
from life import NAN, S0, bits, byte, guest, room, say, uc, word  # noqa: E402
from unicorn import UcError  # noqa: E402

MUSIC = "streams/music/matad_jintojo_32728k.wav"
NAMES = {0x708748: b"ITEM_RESERVE_TANK_LIFE_ACTIVE", 0x70874C: b"ITEM_RESERVE_TANK_LIFE_FULL", 0x708750: b"ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE",
         0x708754: b"ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL", 0x708758: b"ITEM_RESERVE_TANK_MISSILE_ACTIVE", 0x70875C: b"ITEM_RESERVE_TANK_MISSILE_FULL", 0x70839C: b"GAME",
         0x708720: b"ITEM_WEAPON_MISSILE_MAX", 0x70871C: b"ITEM_WEAPON_MISSILE_CURRENT", 0x708738: b"ITEM_WEAPON_SUPER_MISSILE_MAX", 0x708734: b"ITEM_WEAPON_SUPER_MISSILE_CURRENT",
         0x70872C: b"ITEM_WEAPON_POWER_BOMB_MAX", 0x708728: b"ITEM_WEAPON_POWER_BOMB_CURRENT", 0x708D8C: b"SPECIALENERGY", 0x7082E0: b"GUN",
         0x708D48: b"SMARTOBJECT", 0x708F3C: b"USABLE", 0x708F48: b"useend", 0x708414: b"Grabber Track", 0x708230: b"", 0x7514D4: b"props/teleporter/teleporter_on.wav", 0x7508C8: b"props/ammorecharge/ammo_recharge.wav", 0x7512F8: b"props/savestation/savestation_recharge.wav", 0x751100: b"props/savestation/savestation_loop.wav", 0x751300: b"props/savestation/savestation_loop.wav", 0x750CCC: b"props/energyrecharge/energy_recharge.wav", 0x707CD4: b"Legend", 0x707CBC: b"savestation", 0x707CC4: b"ammorecharge", 0x707CC0: b"energyrecharge",
         0x707C80: b"useelevatorenddown", 0x707C84: b"useelevatorendup", 0x707C88: b"initopenelevator", 0x7049F8: b"None", 0x708E68: b"teleport_locations", 0x708E74: b"TeleportToDestination", 0x708930: b"MP_FlowAdditiveAlphaClipMtl00_00", 0x7514E8: b"MP_FXMeshMtl00_00"}
KINDS = {"usable": (0x2FB60C, 0x210), "ship": (0x3AFEF4, 0x220), "station": (0x405400, 0x220), "ammo": (0x3A22EC, 0x220), "life": (0x3A7B3C, 0x220), "elevator": (0x3C7320, 0x220), "teleporter": (0x3FAFD8, 0x220)}
STATION, STATIONS = "LE_Teleporter_00_01", ("LE_Teleporter_00_01", "LE_Teleporter_01_01", "LE_Teleporter_02_02")
MATERIALS = {NAMES[0x708930].decode(): "flow", NAMES[0x7514E8].decode(): "glow"}
DESTINATION = 0x792CE8
SIGNS = {"station": b"savestation", "ammo": b"ammorecharge", "life": b"energyrecharge"}
PLACES = ("ammo", "life")
EFFECTS_OF = dict.fromkeys(PLACES, ("eyeglowl", "eyeglowr", "recharge"))
ITEMS = [NAMES[at].decode() for at in (0x708720, 0x70871C, 0x708738, 0x708734, 0x70872C, 0x708728)]
TANKS = [NAMES[at].decode() for at in range(0x708748, 0x708760, 4)]
SET_LIFE = guest.RETURN + 0x950
TEXTS, ACTIONS = (0x30, 0x44, 0x58), tuple(range(0x6C, 0x98, 4))
KNOWN = ("", "a", "b", "c", "d", "e", "leftuseinit", "rightuseinit", "waiting", "useend", "relax", "useelevatorendup", "useelevatorenddown", "initopenelevator")
FOUND = guest.RETURN + 0x940
SWITCHED, RESTARTED = guest.RETURN + 0x960, guest.RETURN + 0x970
EFFECTS = ("x", "e")
CALLS = {"accepted": 0xDC, "declined": 0xE0, "refused": 0xE4, "told": 0xE8, "find": 0x94, "may": 0x8C, "can": 0x90}
now, found = {}, collections.Counter()


def who():
    return {now["animation"]: "player", now["its_animation"]: "thing"}[guest.arg(0)]


def starts():
    assert uc.reg_read(S0) == 0xBF800000 and word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) == 0 and guest.arg(3) == 0
    return say(f"play {who()} '{guest.said(guest.arg(1))}' {guest.arg(2)}", now["may"])


def can_do():
    """The original's caller looks through what that action calls."""
    name = guest.said(guest.arg(1))
    if name in now["can"] and guest.arg(2):
        guest.put(guest.arg(2), now["actions"][name in now["takes_hold"]])
    return int(name in now["can"])


def plays():
    assert guest.arg(2) in (0, 1)
    if not guest.arg(2):                               # at its end or not
        return int(guest.said(guest.arg(1)) in now["whole"])
    return int(guest.said(guest.arg(1)) in now["plays"][{now["tree"]: 0, now["its_tree"]: 1}[guest.arg(0)]])


def calls_script():
    assert guest.arg(0) == now["script"]
    name = guest.text_at(guest.arg(1)).decode()
    second = " " + guest.text_at(word(uc.reg_read(guest.arm.UC_ARM_REG_SP))).decode() if name == "OnLevelChangeUse" else ""
    return say(f"script {name} {guest.text_at(guest.arg(3)).decode()}{second}", 1)


def calls_any_script():
    name = guest.text_at(guest.arg(0)).decode()
    return say(f"script {name}" if name.startswith(("gui", "CurrentScenario")) else f"script {name} {guest.text_at(guest.arg(2)).decode()}", 1)


def section():
    return {guest.hash_of(b"GAME"): now["tanks"], guest.hash_of(b"Legend"): now["legend"], guest.hash_of(b"teleport_locations"): now["stations"]}.get(word(guest.arg(1)), now["section"])


def mixes():
    """A material's color at once, which ends a change of it."""
    name = MATERIALS[guest.said(guest.arg(1))]
    assert guest.arg(0) == now["drawn"] and guest.arg(2) == 0
    now["mix"][name] = guest.words(guest.arg(3), 4)
    now["changes"].pop(name, None)
    found[f"{name} at once"] += 1
    return 1


def mix_of():
    assert guest.arg(0) == now["drawn"] and guest.arg(2) == 0
    guest.put(guest.arg(3), *now["mix"][MATERIALS[guest.said(guest.arg(1))]])
    return 1


def mix_changes():
    name = MATERIALS[guest.said(guest.arg(1))]
    assert guest.arg(0) == now["drawn"] and guest.arg(2) == 0
    now["changes"][name] = guest.words(guest.arg(3), 4), uc.reg_read(S0)
    found[f"{name} changes"] += 1
    return 1


def asks():
    found["asks"] += 1
    now["saved"] += " asks"
    return 0


def set_item():
    found["item"] += 1
    now["items"][next(each for each in ITEMS if guest.hash_of(each.encode()) == guest.arg(1))] = uc.reg_read(S0)
    return 0


def ignores():
    uc.mem_write(guest.arg(0) + 0xC33, bytes([guest.arg(1)]))
    found[f"ignores {guest.arg(1)}"] += 1
    return 0


def saves():
    found["saves"] += 1
    now["saved"] = f" saves {guest.text_at(word(guest.arg(1))).decode()} {guest.text_at(word(guest.arg(2))).decode()}"
    return 0


def keeps():
    assert [guest.arg(3), *guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)] == [1, 0, 1, 0, 1]
    found["keeps"] += 1
    now["saved"] = f" keeps {guest.text_at(word(guest.arg(1))).decode()} {guest.text_at(word(guest.arg(2))).decode()}"
    return 0


def music_is_there():
    assert guest.text_at(guest.arg(1)).decode() == MUSIC and not guest.arg(2)
    found["waits for the music"] += now["music"]
    return now["music"]


def own_music():
    now["music"] = 0
    return 0


def switches():
    at, on = guest.arg(0), guest.arg(1)
    if byte(at + 0xE5) != on:
        say(f"effect {now['effects'][at]} {on}")
        uc.mem_write(at + 0xE5, bytes([on]))
    return 0


def shows_filled(tank):                                # in the HUD, a Reserve Tank
    if now["full"] >> 2 * tank & 3 != 3:               # or it was shown as full already
        now["filled"] |= 1 << tank
        now["full"] |= 3 << 2 * tank
        found["a Reserve Tank filled"] += 1
    return 0


def begins_to_fill():                                  # the HUD, if one was used just then: it leaves the upper panel lit alone. Ours has one used before each request to a station
    panels_noted.now.update(locked=1, lit=(1, 0, 0, 0))
    found["the HUD fills her at once"] += 1
    return 0


def fills():
    found["Aeion filled"] += word(guest.arg(0) + 0x34) != word(guest.arg(0) + 0x30)
    guest.put(guest.arg(0) + 0x34, word(guest.arg(0) + 0x30))
    return 0


def part_of():
    return {"SMARTOBJECT": now["smart"], "GUN": now["gun"], "SPECIALENERGY": now["energy"]}.get(guest.said(guest.arg(1)), 0)


for at, its in {0x586048: mixes, 0x5E0D98: mix_of, 0x586214: mix_changes, 0x499C24: asks, 0x270C3C: lambda: 0, 0x1E1FF8: starts, 0x203F64: can_do, 0x19E888: plays, 0x20F0F0: calls_script,
                0x18406C: calls_any_script, 0x1C895C: lambda: base.real(now["items"].get(guest.said(guest.arg(1)), 0)), 0x1A9FE0: set_item,
                SET_LIFE: lambda: say(f"life {uc.reg_read(S0):x} {guest.arg(1)}"), 0x145164: ignores, 0x1B21C0: music_is_there, 0x365CF4: own_music, 0x49ADC8: begins_to_fill, 0x1AE614: lambda: 0, 0x18F964: lambda: guest.ALLOCATOR, SWITCHED: switches, 0x1B6054: switches, RESTARTED: lambda: say(f"effect {now['effects'][guest.arg(0)]} begins again"), 0x581568: lambda: say(f"effect {now['effects'][guest.arg(0) - 0x14]} begins again"), 0x26F074: saves, 0x1802E0: keeps, 0x3A03CC: lambda: now["there"] and say("script All"), 0x172CA4: lambda: 0, 0x508660: lambda: 0, 0x50885C: lambda: 0, 0x270EA8: lambda: 0, 0x1A4D30: lambda: now["screen"],
                0x49C9F8: lambda: shows_filled(0), 0x49BAF4: lambda: shows_filled(1), 0x49D358: lambda: shows_filled(2), 0x3BC410: fills, 0x2A7CE4: lambda: 0,
                0x1802CC: lambda: now["camera"], 0x1344BC: lambda: 0, 0x1C5428: section, 0x1A5654: lambda: now["there"],
                0x1E9878: part_of, 0x1EB828: lambda: 1, FOUND: lambda: say("the thing is told")}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()
panels_noted.listen()


def string(at, text):
    kept = room(len(text) + 1)
    uc.mem_write(kept, text.encode() + b"\0")
    guest.put(at, kept if text else 0, len(text), 0, 0, guest.hash_of(text.encode()))


def one_matrix(at):
    for i in range(4):
        guest.put(at + 0x14 * i, 0x3F800000)


class Original:
    def __init__(self, kind, settings):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        panels_noted.begin()
        now["filled"] = now["full"] = 0
        create, size = KINDS[kind]
        self.part, self.thing, self.player, its = room(size), room(0x1C8), room(0x1C8), room(0xD0)
        self.kind = kind
        guest.call(create, self.part)
        if kind != "usable":                           # it makes itself, and leaves some fields as it finds them
            self.part = uc.reg_read(guest.R[0])
            for at, count in ((0xA4, 0x10), (0xBC, 8), *([(0x205, 1)] if kind == "ship" else [])):
                uc.mem_write(self.part + at, bytes(count))
        guest.put(0x76F340, room(0x2000))              # what an elevator does with the music
        guest.put(0x76F2C8, room(0x500))
        guest.put(guest.GAME + 0x318, scenario := room(0x10))
        guest.new_name(scenario + 0xC, b"s000")
        self.movement, self.aim, self.aims, self.animation, gun, smart, own = room(0xA0), room(0x40), room(0xC), room(0x140), room(8), room(8), room(0x100)
        now.update(animation=self.animation, tree=room(0x150), its_animation=room(0x140), its_tree=room(0x150), script=room(8), smart=smart, camera=room(8), section=room(0x5C), can=set(), plays=(set(), set()), whole=set(), may=1,
                   there=0, tanks=room(0x5C), screen=room(0x3000), energy=room(0x40), gun=0, items={}, legend=room(0x5C), stations=room(0x5C), drawn=room(8), mix={each: [bits(0.25), bits(0.5), bits(0.75), bits(0.5)] for each in ("flow", "glow")}, changes={}, music=0, saved="", effects={}, takes_hold=set())
        now["actions"] = [room(0x40), room(0x40)]        # one that calls other things, and one that says that she takes hold
        for each, says in zip(now["actions"], ((b"a", b"b"), (b"a", b"Grabber Track"))):
            guest.put(each + 0x2C, calls := room(0x40), 2)
            for i, text in enumerate(says):
                guest.new_name(calls + 0x20 * i, text)
        self.holds = room(0xFC)
        guest.call(0x2C0A18, self.holds)
        guest.put(now["energy"] + 0x30, bits(-1), bits(-1))
        self.life, self.input, table = room(0x40), room(0xC40), room(0xA0)
        guest.put(table + 0x80, SET_LIFE)
        guest.put(self.life, table)
        guest.put(self.player + 0x18C, room(8))
        guest.put(self.player + 0x12C, self.life)
        guest.new_name(self.player + 0x3C, b"Samus")
        for at, tank in ((0x160, 0), (0x170, 2), (0x184, 4)):
            for i in (0, 1):
                guest.new_name(guest.GAME + at + 8 + 4 * i, TANKS[tank + i].encode())
        for entity, animation, tree in ((self.player, self.animation, now["tree"]), (self.thing, now["its_animation"], now["its_tree"])):
            guest.put(entity + 0x15C, animation)
            guest.put(animation + 8, entity)
            guest.put(animation + 0x30, tree)
            guest.new_name(animation + 0x34, b"relax")
            for each in (entity + 0x64, animation + 0x48):
                one_matrix(each)
                guest.put(each + 0x58, 7)
        guest.put(self.player + 0x148, self.movement)
        guest.put(self.movement + 8, self.player)
        guest.put(self.player + 0x1A4, gun)
        guest.put(own + 0xAC, FOUND)
        guest.put(smart, own)
        self.its, self.handle, self.players = its, room(0xC), room(0xC)
        guest.put(self.handle, 0x6E6DEC, 100, self.thing)
        guest.put(self.players, 0x6E6DEC, 100, self.player)
        guest.put(self.player + 0x124, self.players)
        guest.put(self.aim + 0x38, self.aims)
        name, texts, actions, seconds = settings
        guest.new_name(self.thing + 0x3C, name.encode())
        for at, text in zip((*TEXTS, 0xA0, 0xB4) if kind == "ship" else TEXTS, texts):
            string(its + at, text)
        if kind == "station":
            guest.new_name(its + 0xA0, texts[3].encode())
        effects = EFFECTS_OF.get(kind, EFFECTS)
        self.effects, kept, names, table = room(0x108), room(36), room(12), room(0x90)
        guest.put(table + 0x20, SWITCHED)
        guest.put(table + 0x84, RESTARTED)
        guest.put(self.effects + 8, self.thing)
        guest.put(self.effects + 0x3C, kept, names, len(effects))
        for i, name_of in enumerate(effects):
            guest.put(kept + 12 * i, one := room(0x118))
            guest.put(one, table)
            guest.new_name(names + 4 * i, name_of.encode())
            now["effects"][one] = name_of
            if kind in PLACES:                         # as its class's defaults are, which registrations compares
                guest.new_name(self.part + 0x204 + 4 * i, name_of.encode())
        self.kept_effects = kept
        guest.put(self.thing + 0x194, self.effects)
        self.shown(1, 1)
        for at, action in zip((*ACTIONS, 0xA0, 0xA4, 0xA8, 0xAC), actions):
            guest.new_name(its + at, action.encode())
        guest.put(its + 0x9C, seconds)
        self.slot(0x14, its, 0)
        guest.put(self.part + 8, self.thing)
        for section in (now["section"], now["tanks"], now["legend"], now["stations"]):
            for at, size in ((4, 0xC), (0x1C, 4)):
                guest.put(section + at, room(8 * size), 0, 8, 10, 0x0F01, guest.ALLOCATOR)
            guest.call(0x1D13D4, section + 0x34)
        if kind == "teleporter":
            string(DESTINATION, "")
            for register, value in ((guest.arm.UC_ARM_REG_S16, 0), (guest.arm.UC_ARM_REG_S17, bits(1)), (guest.arm.UC_ARM_REG_SP, guest.STACK_TOP - 64)):
                uc.reg_write(register, value)
            uc.emu_start(0x676304, 0x676370)           # its three colors, which the game sets as it starts
            guest.put(self.thing + 0x160, updater := room(0x40))
            guest.put(updater + 0x30, model := room(0x100))
            guest.put(model + 0xF0, now["drawn"])
            self.keep_stations(())

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def shown(self, is_enabled, on):
        uc.mem_write(self.effects + 0x18, bytes([is_enabled]))
        uc.mem_write(self.thing + 0x1C4, bytes([on]))

    def around(self, there, script, belongs, may, can, plays, its_plays, free, angle, look, turn, x, z, whole):
        now.update(there=self.player if there & 1 else 0, may=may, can={each for i, each in enumerate(KNOWN) if can >> i & 1},
                   whole={each for i, each in enumerate(KNOWN) if whole >> i & 1}, plays=tuple({each for i, each in enumerate(KNOWN) if bits_ >> i & 1} for bits_ in (plays, its_plays)))
        guest.put(guest.GAME + 0xF0, self.players if there & 2 else 0)
        guest.put(self.thing + 0x140, now["script"] if script else 0)
        guest.put(self.part + 0xB4, self.handle if belongs else 0)
        guest.put(self.player + 0x1A8, self.aim if free else 0)
        guest.put(self.aims + 8, free)
        guest.put(self.player + 0xA8, angle)
        guest.put(self.movement + 0x48, look, 0, 0)
        guest.put(self.animation + 0x48, turn)
        guest.put(self.thing + 0x70, x)
        guest.put(self.thing + 0x80, bits(7))
        guest.put(self.thing + 0x90, z)

    def do(self, what, *given):
        base.out.clear()
        answers = None
        if what == "around":
            self.around(*given)
        elif what == "goods":
            life, most, tanks, items, speed, input_, deaf, gun = given[:8]
            guest.put(self.life + 0x34, most, life)
            self.keep_tanks(tanks)
            now["full"] = tanks
            now["items"] = dict(zip(ITEMS, given[8:] if items else (0,) * 6))
            guest.put(self.movement + 0x90, speed)
            guest.put(self.player + 0x13C, self.input if input_ else 0)
            uc.mem_write(self.input + 0xC33, bytes([deaf]))
            now["gun"] = now["energy"] if gun else 0
            guest.put(now["energy"] + 0x30, bits(1000), given[14])
        elif what == "holds":
            is_there, which, state, asked = given
            guest.put(self.player + 0x184, self.holds if is_there else 0)
            now["takes_hold"] = {each for i, each in enumerate(KNOWN) if which >> i & 1}
            uc.mem_write(self.holds + 0x48, bytes([state]))
            guest.put(self.holds + 0x4C, self.handle if asked else 0)
            guest.put(self.handle + 4, 100)
        elif what == "rides":
            self.slot(0xD4)
        elif what == "shows":
            self.slot(0xD0)
        elif what == "saved":
            uc.mem_write(self.part + (0x206 if self.kind == "ship" else 0x20C), b"\1")
        elif what == "music":
            now["music"] = given[0]
        elif what == "effects":
            self.shown(*given)
        elif what == "begin":
            self.slot(0x2C)
        elif what == "renew":
            self.slot(0x34)
        elif what == "reset":
            self.keep(given[0])
            if self.kind == "teleporter":
                self.keep_stations(given[1:])
            self.slot(0x4C, guest.GAME + 0x4A8)
        elif what == "step":
            base.real(given[0])
            self.slot(0x54)
        elif what == "prepare":
            guest.put(self.player + 0x70, given[0])
            guest.put(self.player + 0x80, bits(3))
            guest.put(self.player + 0x90, given[1])
            self.slot(0x80, self.player)
        elif what == "use":
            answers = self.slot(0x84, self.player if given[0] else 0)
        elif what == "leave":
            string(text := room(0x14), given[1])
            answers = self.slot(0x88, self.player if given[0] else 0, text)
        elif what == "chosen":
            guest.call(0x1D13D4, stream := room(0x24))
            for text in given:
                uc.mem_write(value := room(len(text) + 1), text.encode() + b"\0")
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, stream, value, len(text) + 1, 1)
            guest.call(0x1D1240, stream, 0, 0)
            guest.call(0x3FB110, self.part, stream)
        elif what == "not chosen":
            guest.call(0x3FB270, self.part, 0)
        elif what == "switch on":
            guest.call(0x3FAC94, self.part, 0)
        elif what == "activate":
            stream = room(0x24)
            guest.call(0x1D13D4, stream)
            if given[0] < 2:
                uc.mem_write(value := room(4), bytes([given[0]]))
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, stream, value, 1, 1)
            guest.call(0x2FB090, self.part, stream)
        elif what in CALLS:
            answers = self.slot(CALLS[what])
            if self.kind == "ship" and what == "accepted":
                self.slot(0xF8, 0)
        lines = list(base.out)
        if what in ("use", "leave", "may", "can"):
            lines.append(f"answer {answers}")
        lines.extend(sounds_noted.said())
        lines += [panels_noted.said(), f"filled {now['filled']}"]
        now["filled"] = 0
        part = self.part
        lines.append(f"state {word(word(part + 0xD0) + 8) if word(part + 0xD0) else 8} moves {byte(part + 0x9C)} {word(part + 0xA0):x} {word(part + 0xA4):x} " + " ".join(f"{word(part + at):x}" for at in (0xA8, 0xAC, 0xB0))
                     + f" player {int(word(part + 0xB8) != 0)} timed {byte(part + 0xBC)} {word(part + 0xC0):x} found {byte(part + 0xC4)} active {byte(part + 0xC5)}" + self.more())
        lines.append("at " + " ".join(f"{word(self.player + at):x}" for at in (0x70, 0x80, 0x90)) + f" kept {self.kept()}")
        assert word(part + 0xFC) == 8
        holds = self.holds
        asked = word(holds + 0x4C) and word(word(holds + 0x4C) + 8)
        lines.append(f"holds {byte(holds + 0x48)} {int(asked == self.thing)} {byte(holds + 0x50)} '{guest.said(holds + 0x58)}' '{guest.said(holds + 0x5C)}' {word(holds + 0x60):x} " + " ".join(str(byte(holds + 0x64 + i)) for i in range(5)))
        found["takes hold"] += byte(holds + 0x48) == 1 and what != "holds"
        return lines

    def more(self):
        if self.kind == "station":
            saves, now["saved"] = now["saved"], ""
            return (f" saved {byte(self.part + 0x20C)} {word(self.part + 0x210):x} music {now['music']} sign {self.kept('legend', b'savestation', 'i', 4)} effects "
                    + " ".join(f"{byte(word(self.kept_effects + 12 * i) + 0xE5)} {byte(self.kept_effects + 12 * i + 4)}" for i in range(len(EFFECTS))) + saves)
        if self.kind == "usable":
            return ""
        if self.kind == "teleporter":
            saves, now["saved"] = now["saved"], ""
            colors = " ".join(f"{name} " + " ".join(f"{each:x}" for each in now["mix"][name])
                              + (" to " + " ".join(f"{each:x}" for each in now["changes"][name][0]) + f" in {now['changes'][name][1]:x}" if name in now["changes"] else "") for name in ("flow", "glow"))
            return f" another {byte(self.part + 0x204)} {word(self.part + 0x208):x} {word(self.part + 0x20C):x} {colors} stations{self.kept_stations()}" + saves
        if self.kind == "elevator":
            saves, now["saved"] = now["saved"], ""
            return f" deaf {byte(self.input + 0xC33)}" + saves
        goods = f" deaf {byte(self.input + 0xC33)} tanks {self.kept_tanks()} items " + " ".join(f"{now['items'].get(each, 0):x}" for each in ITEMS) + f" Aeion {word(now['energy'] + 0x34):x}"
        if self.kind in PLACES:
            ones = [word(self.kept_effects + 12 * i) for i in range(3)]
            return f" sign {self.kept('legend', SIGNS[self.kind], 'i', 4)} effects " + " ".join(f"{byte(one + 0xE5)} {byte(one + 0x112)}" for one in ones) + goods
        return f" asked {byte(self.part + 0x204)} waits {byte(self.part + 0x205)} saved {byte(self.part + 0x206)} {word(self.part + 0x208):x}" + goods

    def keep_tanks(self, value):
        section = now["tanks"]
        guest.put(section + 8, 0)
        guest.call(0x1D13D4, section + 0x34)
        for i, tank in enumerate(TANKS):
            uc.mem_write(at := room(4), bytes([value >> i & 1]))
            guest.put(word(section + 4) + 12 * i, guest.hash_of(tank.encode()), word(section + 0x4C), ord("b"))
            guest.put(section + 8, i + 1)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, section + 0x34, at, 1, 1)

    def kept_tanks(self):
        at, count = guest.words(now["tanks"] + 4, 2)
        value = 0
        for i in range(count):
            assert word(at + 12 * i) == guest.hash_of(TANKS[i].encode())
            guest.call(0x1D1240, now["tanks"] + 0x34, word(at + 12 * i + 4), 0)
            guest.call(0x1D1230, now["tanks"] + 0x34, it := room(4), 1)
            value |= byte(it) << i
        return value

    def keep_stations(self, texts):
        """The section's own id, then a text for each, or a yes for "yes"."""
        section = now["stations"]
        guest.put(section + 8, 0)
        guest.call(0x1D13D4, section + 0x34)
        its_id = room(4)
        guest.put(its_id, guest.hash_of(b"ID"))
        guest.call(0x6BC7DC, section + 4, its_id, 1)
        for name, text in zip(STATIONS, texts):
            guest.put(its_id, guest.hash_of(name.encode()))
            if text == "yes":
                guest.call(0x6BC7DC, section + 4, its_id, 1)
            elif text != "-":
                uc.mem_write(at := room(len(text) + 1), text.encode() + b"\0")
                guest.call(0x57C8E8, section + 4, its_id, at)

    def kept_stations(self):
        at, count = guest.words(now["stations"] + 4, 2)
        said = ""
        for i in range(1, count):
            name = next(each for each in STATIONS if guest.hash_of(each.encode()) == word(at + 12 * i))
            guest.call(0x1D1240, now["stations"] + 0x34, word(at + 12 * i + 4), 0)
            guest.call(0x1D1318, now["stations"] + 0x34, text := room(0x108))
            said += f" {name}=" + (guest.text_at(text).decode() if word(at + 12 * i + 8) & 0xFF == ord("s") else "yes")
        return said

    def keep(self, value):
        section = now["section"]
        guest.put(section + 8, 0)
        guest.call(0x1D13D4, section + 0x34)
        if value < 2:
            uc.mem_write(at := room(4), bytes([value]))
            guest.put(word(section + 4), guest.hash_of(b""), word(section + 0x4C), ord("b"))
            guest.put(section + 8, 1)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, section + 0x34, at, 1, 1)

    def kept(self, section="section", name=b"", kind="b", size=1):
        at, count = guest.words(now[section] + 4, 2)
        if not count:
            return "-"
        assert count == 1 and word(at) == guest.hash_of(name) and word(at + 8) & 0xFF == ord(kind)
        guest.call(0x1D1240, now[section] + 0x34, word(at + 4), 0)
        guest.call(0x1D1230, now[section] + 0x34, value := room(4), size)
        return word(value)


SECONDS = (bits(1 / 30), bits(1 / 30), bits(0.25), bits(0.5), bits(1), bits(3), bits(10), 0, NAN)


def settings(rng, kind):
    text = lambda: rng.choice(("", "", "x", "yes"))                                                         # noqa: E731
    actions = [rng.choice((each, each, *KNOWN[:6])) for each in ("leftuseinit", "rightuseinit", "a", "", "b", "c", "d", "", "e", "", "waiting")]
    if kind == "elevator":
        actions += [rng.choice(KNOWN[:6]) for _ in range(4)]
    return STATION if kind == "teleporter" else rng.choice(("LE_SaveStation_001", "a_b_c") if kind == "station" else ("LE_Elevator_down", "LE_Elevator_up", "_up_a") if kind == "elevator" else ("LE_SamusShip", "door")), [text() for _ in range(3)] + ([rng.choice(("", "x", "x", "e")), ""] if kind == "station" else [text(), text()]), actions, rng.choice((0, 0, bits(0.5), bits(2), bits(0.001), bits(0.0011), bits(-0.0005), bits(-1), NAN))


def an_around(rng, kind):
    a = rng.choice
    some = lambda: a((0, 0, 0, 0x7FF, rng.randrange(0x800)))                                                 # noqa: E731
    return ("around", a((3, 3, 3, 3, 1, 2, 0)), a((1, 1, 0)), a((1, 0)), a((1, 1, 1, 0)), a((0x7FF, 0x7FF, rng.randrange(0x800))), some(), some(), a((0, 0, 1, 2, 2)),
            a((bits(1.5), bits(-1.5), 0, 0x80000000, NAN)), a((bits(1), bits(-1), 0, NAN)), a((bits(1), bits(-1), bits(0.5))), a((bits(100), bits(-20.3))), a((0, bits(2.5))), a((0x7FF, 0, rng.randrange(0x800))) | (a((0, 0x800, 0x1000, 0x2000)) if kind == "elevator" else 0))


def a_hold(rng):
    a = rng.choice
    return "holds", a((1, 1, 1, 0)), a((0x7FF, rng.randrange(0x800), 0)), a((0, 0, 1)), a((0, 1, 1))


def goods(rng):
    a = rng.choice
    items = []
    for _ in range(3):
        most = a((0, bits(5), bits(24), bits(-1), bits(-1)))
        items += [most, a((most, most, most, most, most, 0, bits(3)))]
    return ("goods", *a((*((bits(99), bits(99)),) * 4, (bits(30), bits(99)), (0, bits(99)), (0, 0), (bits(100), bits(99)), (bits(-1), bits(-1)), (bits(2.5), NAN))), a((0, 63, 0x15, 0x3F, 1, 7, rng.randrange(64))), int(rng.random() < 0.9),
            a((0, 0, bits(0.005), bits(0.0051), bits(-0.0051), bits(-300), NAN)), a((1, 1, 1, 0)), a((0, 1)), a((0, 1)), *items, a((bits(1000),) * 6 + (bits(240), 0)))


def requests(rng, kind):
    a = rng.choice
    ship = kind == "ship"
    others = kind in ("ship", "station")
    place, elevator, teleporter = kind in PLACES, kind == "elevator", kind == "teleporter"
    yield an_around(rng, kind)
    if ship or place or elevator:
        yield goods(rng)
    if a((0, 1)):
        yield a_hold(rng)
    yield ("begin",)
    for _ in range(rng.randrange(12, 30)):
        what = a(("around", "around", "step", "step", "step", "step", "step", "step", "prepare", "use", "use", "leave", "accepted", "declined", "refused", "told", "find", "reset", "activate", "renew", "may", "can", "holds") + ("goods", "goods", "accepted", "refused") * ship + ("goods", "goods", "shows", "shows") * place + ("saved", "music") * others + ("effects", "saved", "saved") * (kind == "station") + ("goods", "rides", "leave", "leave", "accepted", "declined") * elevator + ("chosen", "chosen", "not chosen", "switch on", "switch on", "rides", "rides", "reset", "leave", "find", "find") * teleporter)
        if what == "around":
            yield an_around(rng, kind)
        elif what == "holds":
            yield a_hold(rng)
        elif what == "goods":
            yield goods(rng)
        elif what == "music":
            yield what, a((0, 1, 1))
        elif what == "effects":
            yield what, a((0, 1, 1, 1)), a((0, 1, 1, 1))
        elif what == "step":
            yield what, a(SECONDS)
        elif what == "prepare":
            yield what, a((bits(90), bits(-33.3))), a((0, bits(1.1)))
            for _ in range(rng.randrange(4)):
                yield "step", a(SECONDS)
        elif what == "use":
            yield what, int(rng.random() < 0.9)
        elif what == "leave":
            yield what, int(rng.random() < 0.9), a(("", "s020"))
            for _ in range(others * rng.randrange(4)):
                yield "step", a(SECONDS)
        elif what == "chosen":
            yield what, a(STATIONS), a(("s000", "s010"))
        elif what in ("reset", "activate"):
            yield what, a((0, 1, 2)), *([a(("s000", "s000", "-", "yes")), a(("s010", "s010", "-", "yes")), a(("s020", "-", "-"))] if teleporter and what == "reset" else [])
            if a((0, 1)):
                yield ("find",)
        else:
            yield (what,)


def main(kind="usable", also=()):
    panels_noted.now["count"] = 0                        # ours begins anew
    rng = random.Random("usables " + kind)
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    panels_noted.now["plays"] = kind == "station"        # else nothing could begin to fill
    for _ in range(1500):
        drawn = settings(rng, kind)
        theirs, asked = Original(kind, drawn), []
        name, texts, actions, seconds = drawn
        wanted, got = theirs.do("nothing"), send("new", kind, name, *(f"'{each}" for each in (*texts, *actions)), seconds)
        for line in requests(rng, kind):
            if wanted != got:
                break
            if kind == "ship" and line[0] == "step" and wanted[-3].startswith("state 6") and "player 0" in wanted[-3]:
                continue                               # the original reads through null
            asked.append(line)
            before = wanted
            try:
                wanted = theirs.do(*line)
            except UcError:                      # it reads through null as it fills nobody up (0x2F9A1C, 0x2F9BA0), or as an elevator has no platform (0x3C73F4)
                pc = uc.reg_read(guest.arm.UC_ARM_REG_PC)
                if kind == "elevator" and not word(theirs.part + 0xB4) and 0x3C73D8 <= pc < 0x3C7430:
                    found["no platform"] += 1
                    break
                assert kind in PLACES and not word(theirs.part + 0xB8) and pc in (0x2F9A1C, 0x2F9BA0), hex(pc)
                found["nobody to fill up"] += 1
                break
            got = send(*line)
            count += 1
            state = wanted[-3].split()[1]
            if before[-3].split()[1] != state:
                found[f"state {state}"] += 1
            found.update(" ".join(each.split()[:1 if each.startswith("life") else 2]) for each in wanted[:-3])
        if wanted != got:
            raise SystemExit(f"{drawn}, request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in (*(f"state {i}" for i in range(1, 8)), "script ShowDialogCanNotUse", "script ShowDialogChoice", "script ShowDialogUseSuccess", "script Scenario.OnLevelChangeUse", "the thing", "play player",
                 "play thing", "answer 1", "answer 0", "takes hold", *also):
        if found[each] < 20 and each not in {"usable": ("script ShowDialogCanNotUse",), "ship": ("script Scenario.OnLevelChangeUse",), "station": ("script Scenario.OnLevelChangeUse", "script ShowDialogCanNotUse"), "ammo": (), "life": (), "elevator": ("script ShowDialogCanNotUse",), "teleporter": ("script ShowDialogUseSuccess",)}[kind]:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
    found.clear()
    main("ship", ("life", "item", "script guicallbacks.OnPlayerSecondaryGunsFire", "script OnLevelChangeUse", "script OnLevelChangeUseEnd", "ignores 1", "ignores 0", "saves", "waits for the music"))
    found.clear()
    main("station", ("script OnLevelChangeUse", "script OnLevelChangeUseEnd", "saves", "waits for the music", "effect x", "effect e"))
    found.clear()
    main("elevator", ("script CurrentScenario.PreLE_Elevator_up", "script All", "script guicallbacks.OnElevatorUseMessageDeclined", "ignores 1", "ignores 0", "keeps"))
    found.clear()
    main("teleporter", ("asks", "script TeleportToDestination", "keeps", "flow at once", "glow at once", "flow changes", "glow changes"))
    for its, also in (("ammo", ("item", "script guicallbacks.OnPlayerSecondaryGunsFire")), ("life", ("life",))):
        found.clear()
        main(its, (*also, "effect eyeglowl", "effect eyeglowr", "effect recharge"))
