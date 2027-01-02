#!/usr/bin/env python3
"""What Samus does as a Metroid dies and its DNA comes to her, ours (src/game/world/dna_taking.h) against the original's: the machine of her seven states as it is made (0x3C279C, 0x3BFCF0) and begun again (0x3BFC8C),
how one gives way to the next (0x6A7A44), her step (0x3C2634) and what each does as it begins, goes on and ends: nothing (0x3BE9D4, 0x3BE1FC), the creature dies (0x3C1614, and by a call from outside 0x3C1884), its DNA is there (0x3BEF04, 0x3C1934), she holds
out her hand (0x3C0294, 0x3BEC18, 0x3BFE60), takes it in (0x3BFCCC, 0x3BF278, 0x3BF134), sees the first seal (0x3C0FE4, 0x3C08BC, 0x3C0794) and has enough (0x3C03F0, 0x3C0014); when the camera and the music go back
(0x3BED90), whether she has enough for a seal (0x5BE2D0), what an action tells her part (0x3C046C), that the DNA came (0x3C124C) and that the HUD lets her go (0x3C2004).
Requests come in the order of play and out of it, with her numbers at times NaN or the very ones that a compare turns at. After each all that her part keeps and all that it changed are compared, and each
instruction of these functions with a condition has to go either way often enough (branches.py).

Stood in for: where both are put for the death (0x3BE2E0, 0x3C05C0: `death_scene` has them), the camera's controllers (0x18267C, 0x1C6B84, 0x2B3178, 0x2B348C: `dna` has the last two), the DNA's flight (0x38CB80, 0x38C820: `dna` too),
her input, actions, items and effects, the scripts, the blackboard, the game being kept (0x1802E0), the music (0x57A988), the map and the menu. That the map flashes the seal's square (0x16B900), that the radar hears of the death
(0x4A3878) and that the menu counts the Metroids (0x169FC0) and the seal's DNA (0x478138) is asked for by ours too, but not seen here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import panels_noted  # noqa: E402
from branches import Branches  # noqa: E402
from unicorn import UcError as guest_error  # noqa: E402
from life import S0, bits, byte, guest, room, uc, word  # noqa: E402

CODE = {0x3C2634: 100, 0x6A7A44: 244, 0x3BE9D4: 516, 0x3BE1FC: 228, 0x3C1614: 624, 0x3C1884: 160, 0x3BEF04: 560, 0x3C1934: 168, 0x3C0294: 348, 0x3BEC18: 376, 0x3BFE60: 428, 0x3BFCCC: 36, 0x3BF278: 1668, 0x3BF134: 324, 0x3BED90: 372,
        0x3C0FE4: 616, 0x3C08BC: 1832, 0x3C0794: 296, 0x3C03F0: 120, 0x3C0014: 300, 0x3C046C: 336, 0x5BE2D0: 604, 0x3BFC8C: 64, 0x3C124C: 40, 0x2DF08C: 124, 0x1A6D74: 268}
NAMES = {0x70F174: "collision_camera_004", 0x70F178: "recievedna", 0x70F17C: "dnadata_catch", 0x70F180: "dna_absorb", 0x70F184: "relaxanalogwidedna", 0x70F188: "relaxanalogwidednapull", 0x70F18C: "relaxshot", 0x70F190: "leak",
         0x70F194: "recievednalastinitleft", 0x70F198: "recievednalastinitright", 0x70F19C: "recievednalastendleft", 0x70F1A0: "recievednalastendright", 0x70F1A4: "LE_ChozoUnlockAreaDNA", 0x707BFC: "CurrentDNAMechID",
         0x707C00: "CurrentDNAMechScenario", 0x707C04: "CurrentDNAMechMax", 0x70839C: "GAME", 0x70817C: "DEFEATED_ENEMIES", 0x708D7C: "SPAWNPOINT", 0x708F3C: "USABLE", 0x708E5C: "systemmechdnaoff", 0x707D74: "ADN",
         0x707D80: "AfterADNScan", 0x708354: "FullBody", 0x7086B8: "ITEM_ADN", 0x7086BC: "ITEM_METROID_COUNT", 0x708C04: "s000_surface", 0x708230: "", 0x768660: ""}
LEVELS, SEALS = ("s000_surface", "s010_area1"), ("LE_ChozoUnlockAreaDNA", "LE_Other")
TUNABLES, FADES = 0x77B58C, 0x76F320
METHODS = guest.RETURN + 0x800
HAS = ("animation", "life", "input", "items", "movement", "effects", "ai", "its life", "flight", "script", "leaks", "particles", "follows", "camera", "map", "film", "usable", "seal", "start", "handles")
now, out, found, board, effects = {}, [], collections.Counter(), {}, {}
f32 = lambda value: base.struct.unpack("<f", base.struct.pack("<f", value))[0]   # noqa: E731
s = lambda i: uc.reg_read(S0 + i)                                                # noqa: E731
sp = lambda i: word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)                # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def real(value):
    uc.reg_write(S0, value)
    return 0


def part():
    name = guest.said(guest.arg(1))
    return {("SPAWNPOINT", now["point"]): now["its point"], ("USABLE", now["seal"]): now["usable"] if now["has"]["usable"] else 0, ("ADN", now["dna"]): now["flight"] if now["has"]["flight"] else 0}.get((name, guest.arg(0)), 0)


def finds():
    name = guest.said(guest.arg(1))
    return now["point"] if name == "a point" else now["seal"] if name == SEALS[0] and now["has"]["seal"] else now["start"] if name == "ST_a_group_Checkpoint" and now["has"]["start"] else 0


def effect():                                          # one of hers, by its name
    return effects.get(guest.said(guest.arg(1))) if guest.arg(0) == now["effects"] else None


def finds_effect():
    if guest.arg(0) == now["dna effects"]:
        return now["leak"] if guest.said(guest.arg(1)) == "leak" and now["has"]["particles"] else 0
    its = effect()
    return its["at"] if its else 0


def leak_ends():
    if (guest.arg(0), guest.arg(1)) != (now["leak"], 0):
        raise SystemExit("something else is turned off")
    now["leaks"] = 0
    return 0


def enables():
    if its := effect():
        its["on"] = guest.arg(2)
    return 0


def activates():
    if its := effect():
        found["lights up" if guest.arg(2) else "goes out"] += 1
        its["on"], its["emits"] = its["on"] or guest.arg(2), guest.arg(2) if now["has"]["particles"] else 0
        if guest.arg(3):
            raise SystemExit("one that goes on to its end")
    return 0


def of_effect(what, value):
    def one():
        next(each for each in effects.values() if each["at"] == guest.arg(0))[what] = value()
        return 0
    return one


def emits():
    next(each for each in effects.values() if each["at"] + 0x14 == guest.arg(0))["emits"] = guest.arg(1)
    return 0


def dissolves():
    if s(0) != bits(f32(0.1)):
        raise SystemExit("the DNA goes in another time")
    return 0


def ignores():
    if guest.arg(2):
        say("stops 0")
    now["ignores"] = (guest.arg(1), 0)
    return 0


def ignores_for():
    if guest.arg(1):
        say("stops 0")
    now["ignores"] = (now["ignores"][0], s(0))
    return 0


def is_at():
    if guest.arg(1):
        raise SystemExit("what comes on the way is told")
    now["at"] = s(0)
    return 0


def plays():
    now["at"] = 0
    return say(f"plays {guest.said(guest.arg(1))} {s(0):x} {guest.arg(2):x}", 1)


def text_of(at):
    return guest.text_at(word(at)).decode()


def reads(kind):
    def read():
        value = board.get((word(guest.arg(1)), guest.said(guest.arg(2))))
        if value is None:
            return 0
        if kind is str:
            guest.name_text(guest.arg(3), value.encode())
        else:
            guest.put(guest.arg(3), value & 0xFFFFFFFF)
        return 1
    return read


def writes(kind):
    def write():
        board[word(guest.arg(1)), guest.said(guest.arg(2))] = text_of(guest.arg(3)) if kind is str else word(guest.arg(3))
        return 0
    return write


def keeps():
    if (guest.arg(3), *(sp(i) for i in range(4))) != (1, 0, 1, 0, 1):
        raise SystemExit("the game is kept in another way")
    now["kept"] = text_of(guest.arg(1)), text_of(guest.arg(2))
    found["kept at the group's place" if now["kept"][1] else "kept at the nearest"] += 1
    return 1


def script():
    name = guest.text_at(guest.arg(0)).decode()
    given = f" {doubled():x}" if name.endswith("OnFadeOutStart") else f" {guest.arg(2)}" if name.endswith("DefaultCamera") else ""
    return say(f"script {name}{given}")


def doubled():                                         # a number that goes by the whole registers
    return bits(base.struct.unpack("<d", base.struct.pack("<2I", guest.arg(2), guest.arg(3)))[0])


def own():
    if not guest.arg(0):
        return 0
    if guest.arg(0) != now["script"]:
        raise SystemExit("another's script")
    return say(f"script Dna.{guest.text_at(guest.arg(1)).decode()}")


def asks_for_music():
    if guest.arg(2):
        raise SystemExit("music is asked for always")
    if not byte(now["music"] + 0x44):
        now["asked"] = guest.arg(1), s(1)
    return 0


def turns_all():
    bits_of, on = word(guest.arg(1)), guest.arg(2)
    at, forced = guest.arg(0), guest.arg(3)
    parts = bits_of & (0xFF if forced else ~word(at + 0x24)) & 0xFF
    guest.put(at + 0x28, word(at + 0x28) | parts if on else word(at + 0x28) & ~parts)
    return 0


def moves_her():
    now["moved"] = 1
    return 0


def goes():
    now["flies"] = "11"
    return 0


def finds_way():
    now["flies"] = now["flies"][0] + "1"
    return 0


def takes_items():
    now["items"][guest.said(guest.arg(1))] = f32(now["items"][guest.said(guest.arg(1))] + guest.arg(2))
    return 0


def becomes():
    now["becomes"] = f"becomes 1 {guest.arg(1)} {guest.arg(2)} {guest.arg(3)} '{guest.said(sp(0))}' {sp(1)}"
    return 0


def shows(what, value):
    def show():
        now[what] = value()
        return 0
    return show


def knows():
    if (texts_of(guest.arg(2)), guest.arg(3), sp(0), sp(1)) != ("systemmechdnaoff", 1, 0, 0):
        raise SystemExit("the map's legend is told something else")
    now["knows"] = 2
    return 0


def texts_of(at):
    return guest.texts.get(at, b"").decode()


def says_enough():
    panels_noted.now.update(locked=1, lit=(0, 0, 0, 1))
    now["enough step"] = 4
    found["the seal is told"] += 1
    return 0


STANDS = {0x1EB828: lambda: int(guest.arg(0) != now["other"]), 0x1D0E40: lambda: guest.put(guest.arg(2), now["given"]) or 0, 0x1E9878: part, 0x1C5E0C: finds, 0x1802CC: lambda: now["camera"] if now["has"]["camera"] else 0, 0x18267C: lambda: now["follows"] if now["has"]["follows"] else 0,
          0x1826E8: lambda: now["first"], 0x1C6B84: lambda: say("the camera begins") if now["has"]["follows"] else 0, 0x2B3178: shows("dna followed", lambda: int(guest.arg(1) == now["dna"])), 0x2B348C: shows("goes back", lambda: 1),
          0x3BE2E0: lambda: 0, 0x3C05C0: moves_her, 0x2C1C7C: shows("told", lambda: 1), 0x4A3878: lambda: 0, 0x38CB80: goes, 0x38C820: finds_way, 0x26A488: finds_effect, 0x1C5C40: enables, 0x17FF4C: activates,
          0x581C04: emits, 0x1B7394: lambda: 0, 0x266F50: dissolves, 0x1B6054: leak_ends, 0x145164: ignores, 0x133BD8: ignores_for, 0x1E1FF8: plays, 0x1E1F48: shows("held", lambda: guest.arg(1)),
          0x351C10: is_at, 0x1D83EC: lambda: now["action"], 0x5B353C: lambda: real(bits(now["seconds"])), 0x1C895C: lambda: real(bits(now["items"][guest.said(guest.arg(1))])), 0x368BFC: takes_items,
          0x169FC0: lambda: 0, 0x1A4D30: lambda: now["menu"], 0x1E2FD0: lambda: now["menu"], 0x49B5D4: says_enough, 0x1A5654: lambda: now["her"], 0x1A52D8: becomes, 0x1D71EC: shows("going", lambda: 1),
          0x20F0F0: own, 0x18406C: script, 0x1E1E04: lambda: say(f"script {guest.text_at(guest.arg(1)).decode()}"), 0x194DDC: lambda: 0, 0x1D13D4: lambda: 0, 0x57A988: asks_for_music, 0x1802E0: keeps,
          0x1C5670: reads(str), 0x1BF74C: reads(int), 0x1A0A18: writes(str), 0x1DB444: writes(int), 0x18260C: turns_all, 0x1AE614: lambda: now["map"] if now["has"]["map"] else 0,
          0x51053C: shows("map goes", lambda: f"1 {s(0):x}"), 0x510704: shows("map goes", lambda: f"0 {s(0):x}"), 0x1E472C: knows, 0x478138: lambda: 0,
          0x18C940: shows("heard", lambda: True), 0x16B900: lambda: 0, 0x153AA4: lambda: 0, 0x1557FC: lambda: 0}


def virtual(number, does):
    at = METHODS + 4 * number
    STANDS[at] = does
    return at


AIMS = virtual(0, lambda: say(f"the camera aims {s(0):x} {guest.arg(1)}"))
CLASS = virtual(1, lambda: 0x77B3F0)
GROUND = virtual(2, lambda: say("the ground changed"))
SCENE = virtual(3, of_effect("scene", lambda: guest.arg(1)))
SPEED = virtual(4, of_effect("speed", lambda: s(0)))
GOES = virtual(6, lambda: 0)
FINDS = virtual(5, lambda: uc.mem_write(guest.arg(0) + 0xC4, b"\1") or say("the seal is found"))
panels_noted.listen()
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


def nobody_dies(*_):                                   # what isn't there, or isn't an entity: the original reads through null from here on
    if not guest.arg(1):
        found["nobody dies"] += 1
        uc.reg_write(guest.arm.UC_ARM_REG_PC, uc.reg_read(guest.arm.UC_ARM_REG_LR))


uc.hook_add(guest.UC_HOOK_CODE, nobody_dies, begin=0x3C1614, end=0x3C1614)


def table(size, **at):
    its = room(size)
    for where, what in at.items():
        guest.put(its + int(where[1:], 16), what)
    return its


def handle(to):
    its = room(12)
    guest.put(its, 0x6E6DEC, 1000, to)
    return its


class Original:
    def new(self, has):
        guest.begin(), board.clear(), effects.clear(), now.clear()
        panels_noted.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        guest.new_name(0x7049F8, b"")
        guest.put(0x7049F8, word(0x7049EC) + 4)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        guest.put(0x76FF20, 1, 0xFF, 1, 0)
        guest.put(0x76FF68, 1, 0xF, 1, 0, 1, 0)
        guest.put(FADES, room(0xC48))
        guest.put(0x76F2C8, music := room(0x3D0))
        guest.put(0x76F240, areas := room(0x1C8))
        for name in ("her", "creature", "dna", "seal", "start", "point", "group"):
            now[name] = at = room(0x1D0)
            guest.put(at + 0xE0, word(0x7049EC) + 4)
            guest.put(at + 0xB0, *map(bits, (1, 1, 1)), 3)
            guest.put(at + 0x124, handle(at) if has["handles"] else 0)
        now.update(has=has, other=room(0x40), music=music, camera=room(0x200), menu=room(0x2700), script=room(0x80), flight=room(0x24C), map=room(0x100), action=room(0xF8), effects=room(0x108), **{"dna effects": room(0x108)}, leak=room(0x200), items=collections.defaultdict(float),
                   ignores=(0, 0), going=0, seconds=0.0, first=0)
        now["its table"] = table(0xC, _8=GOES)
        h, its = now["her"], now["creature"]
        uc.mem_write(h + 0x1C4, b"\1")
        ways = {"animation": (h, 0x15C, 0x140), "life": (h, 0x12C, 0xC0), "input": (h, 0x13C, 0xC40), "items": (h, 0x18C, 0x60), "movement": (h, 0x14C, 0xBE4), "effects": (h, 0x194, 0), "ai": (its, 0x16C, 0x818), "its life": (its, 0x12C, 0xC0),
                "script": (now["dna"], 0x140, 0)}
        for name, (of, way, size) in ways.items():
            at = now[name] if not size else room(size)
            now["part " + name] = at
            guest.put(of + way, at if has[name] else 0)
        now["amounts"] = now["items"]
        guest.put(now["part movement"], table(0x110, _104=GROUND))
        guest.put(now["part ai"] + 0x814, settings := room(0x170))
        now["ai settings"] = settings
        now["its point"] = its_point = room(0xA0)
        now["point group"] = handle(now["group"])
        guest.put(now["group"] + 0x3C, guest.name(b"SG_a_group"))
        now["usable"] = usable = room(0x270)
        guest.put(usable, table(0x100, _94=FINDS))
        now["follows"] = follows = room(0x180)
        guest.put(follows, table(0x60, _8=CLASS, _20=AIMS))
        now["filmed"], now["film"] = filmed, film = room(0x3A8), room(0x100)
        if has["film"]:
            guest.put(filmed + 0x158, film)
        for name in ("dnadata_catch", "dna_absorb"):
            effects[name] = {"on": 0, "emits": 0, "scene": 1, "speed": bits(-1), "at": room(0x200)}
            guest.put(effects[name]["at"], table(0x60, _4C=SCENE, _50=SPEED), 0, (6 if has["particles"] else 0) << 24)
        guest.put(guest.GAME + 0x35C + 0x400, rectangle := room(0x118))
        now["rectangle"] = rectangle
        guest.put(rectangle + 0xE8, room(0x84))
        guest.put(now["leak"] + 8, 6 << 24)
        guest.put(now["dna"] + 0x194, now["dna effects"] if has["leaks"] else 0)
        states = room(0x2C)
        guest.put(states, its_room := room(0x40))
        guest.put(its_room, guest.name(b"collision_camera_004"))
        guest.put(areas + 0x140, states, 1)
        now["room"] = states
        self.at = at = room(0x244)
        guest.call(0x3C279C, at)
        guest.put(at + 8, h)
        guest.put(at + 0x28, room(0x40))
        uc.mem_write(at + 0x18, b"\1")
        guest.put(at + 0x210, 0, 0, 0)
        guest.put(at + 0x184, 0, 0, 0, 0)
        guest.call(0x3BFCF0, at)

    def level(self, name):
        its = word(guest.GAME + 0x318)
        guest.put(its + 0xC, guest.name(name.encode()))

    def board(self, seal, level, wants, used, has):
        board[GAME_SECTION(), "CurrentDNAMechID"], board[GAME_SECTION(), "CurrentDNAMechScenario"], board[GAME_SECTION(), "CurrentDNAMechMax"] = seal, level, wants
        for (of, which), count in zip([(level, seal) for level in LEVELS for seal in SEALS], used):
            board[guest.hash_of(of.encode()), f"entity_{which}_usedDNA"] = count
        now["items"]["ITEM_ADN"] = f32(has)

    def poke(self, numbers, flags, step):
        for where, value in zip((0x178, 0x180, 0x190, 0x198, 0x214, 0x218, 0x23C, 0x240), numbers):
            guest.put(self.at + where, bits(value))
        for where, value in zip((0x17C, 0x194, 0x19C, 0x19D, 0x21C, 0x238), flags):
            uc.mem_write(self.at + where, bytes([value]))
        guest.put(self.at + 0x210, step)

    def around(self, tunables, places, angles, drift, ground, kept, film, plays, seconds, first, tells, dead, made_by, group, stays, waits, fading, was_found):
        for where, value in zip((0x54, 0x74, 0x78), tunables):
            guest.put(TUNABLES + where, bits(value))
        for name, place in zip(("her", "creature", "dna"), places):
            for i in range(3):
                guest.put(now[name] + 0x70 + 16 * i, bits(place[i]))
        guest.put(now["her"] + 0xA4, *map(bits, angles), 0)
        guest.put(now["her"] + 0xBC, 3)                # its matrix is to be made of these
        guest.put(now["her"] + 0x11C, bits(drift))
        uc.mem_write(now["part movement"] + 0x1B0, bytes([ground]))
        uc.mem_write(now["music"] + 0x44, bytes([kept]))
        guest.put(now["film"] + 0x80, bits(film))
        now["seconds"] = f32(seconds)
        guest.put(now["action"] + 0x10, bits(seconds))
        now["first"] = now["filmed"] if first else 0
        uc.mem_write(now["part ai"] + 0x224, bytes([tells]))
        guest.put(now["ai settings"] + 0x94, guest.name(dead.encode()))
        guest.put(now["creature"] + 0xE0, guest.name(b"a point") if made_by else word(0x7049EC) + 4)
        guest.put(now["its point"] + 0x38, now["point group"] if group else 0)
        uc.mem_write(self.at + 0x1D9, bytes([stays]))
        uc.mem_write(guest.GAME + 0x75C + 5, bytes([waits]))
        uc.mem_write(now["rectangle"] + 0xE4, bytes([fading]))
        uc.mem_write(now["usable"] + 0xC4, bytes([was_found]))

    def there(self, where, name, there):
        guest.put(self.at + where, handle(now[name] if there == 1 else 0) if there else 0)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.at) + offset), self.at, *arguments)

    def do(self, what, *given):
        at = self.at
        now.update({"flies": "00", "told": 0, "going": 0, "over": 0, "goes back": 0, "dna followed": 0, "map goes": "0 0", "knows": 0, "kept": ("none", "none"), "becomes": None, "asked": (0, 0), "moved": 0, "heard": False, "enough step": 0, "leaks": 1, "held": 0, "at": 0})
        out.clear()
        uc.mem_write(now["follows"] + 0x15C, b"\0")
        guest.put(now["rectangle"] + 0xF0, 0)
        if what == "level":
            self.level(*given)
        elif what == "board":
            self.board(*given)
        elif what == "poke":
            self.poke(*given)
        elif what == "around":
            self.around(*given)
        elif what == "creature":
            self.there(0x1C8, "creature", *given)
        elif what == "dna":
            self.there(0x1CC, "dna", *given)
        elif what == "dies":
            if given[0] == 0:
                guest.call(0x3C1614, at, now["creature"])
            else:                                      # what a call gives: her, another thing, one that is gone, and two kinds of nothing. Its handle is used by others too, or not
                its = handle((now["creature"], now["other"], 0)[given[0] - 1]) if given[0] < 4 else 0
                if its:
                    guest.put(its, now["its table"], given[1])
                now["given"] = room(4) if given[0] < 5 else 0
                if given[0] < 5:
                    guest.put(now["given"], its)
                guest.call(0x3C1884, at, room(0x34))
        elif what == "comes":
            guest.call(0x3BEF04, at, now["dna"])
        elif what == "came":
            guest.call(0x3C124C, at)
        elif what == "renew":
            guest.call(0x3BFC8C, at)
        elif what == "happened":
            guest.call(0x3C046C, at, *given)
        elif what == "let_go":
            guest.call(0x3C2004, at)
        elif what == "enough":
            guest.call(0x5BE2D0, at, given[0] & 0xFFFFFFFF)
            out.append(f"enough {uc.reg_read(guest.R[0])}")
        elif what == "step":
            real(bits(given[0]))
            guest.call(0x3C2634, at)
        elif what == "off":
            uc.mem_write(now["her"] + 0x1C4, bytes([1 - given[0]]))
        return self.said()

    def said(self):
        at = self.at
        w, b = (lambda where: word(at + where)), (lambda where: byte(at + where))
        has = lambda where: int(w(where) != 0 and word(w(where) + 8) != 0)                        # noqa: E731
        state = word(w(0x38) + 8) if w(0x38) else 8
        lines = [*out, f"state {state} {w(0x64)} {b(0x68)} at " + " ".join(f"{w(where):x}" for where in (0x178, 0x180, 0x190, 0x198, 0x23C, 0x240)) + " " + "".join(str(b(where)) for where in (0x17C, 0x194, 0x19C, 0x19D, 0x238))
                 + f" has {has(0x1C8)}{has(0x1CC)} '{guest.said(at + 0x1D0)}'", f"seal {w(0x210)} {w(0x214):x} {w(0x218):x} {b(0x21C)}"]
        life = now["part life"]
        lines.append(f"her {byte(life + 0x48)}{byte(life + 0x50)} ground {byte(now['part movement'] + 0x1B0)} ignores {now['ignores'][0]} {now['ignores'][1]:x}")
        if now["becomes"]:
            lines.append(now["becomes"])
        lines += [panels_noted.said(), f"menu {byte(now['menu'] + 0x2568)} {now['enough step']}", f"music {now['asked'][0]} {now['asked'][1]:x} {byte(now['music'] + 0x44)}"]
        lines += [f"held {now['held']} at {now['at']:x}", f"camera {byte(now['follows'] + 0x15C)}{now['goes back']}{now['dna followed']}", f"dna {now['flies']} going {now['going']} told {now['told']} moved {now['moved']} leaks {now['leaks']}"]
        lines += [f"effect {each['on']} {each['emits']} {each['scene']} {each['speed']:x}" for each in effects.values()]
        fade = guest.GAME + 0x75C
        lines.append(f"room {word(now['room'] + 0x28):x} {word(now['room'] + 0x24):x} map {now['map goes']}")
        lines.append(f"fade {byte(fade + 5)} {word(fade + 0x1C):x} {word(fade + 0x18):x} {word(fade + 0x14):x} {word(now['rectangle'] + 0xF0):x}")
        g = lambda name, without: board.get((GAME_SECTION(), name), without)                      # noqa: E731
        lines.append(f"board '{g('CurrentDNAMechID', '')}' '{g('CurrentDNAMechScenario', '')}' {g('CurrentDNAMechMax', 0)} {board.get((guest.hash_of(b'DEFEATED_ENEMIES'), 'ALPHA'), 0)} has {bits(now['items']['ITEM_ADN']):x} "
                     f"{int(now['items']['ITEM_METROID_COUNT'])} kept '{now['kept'][0]}' '{now['kept'][1]}' {now['knows']}")
        if now["heard"]:
            lines.append("the find is heard")
        found[f"state {state}"] += 1
        return lines


GAME_SECTION = lambda: guest.hash_of(b"GAME")                                    # noqa: E731


def hexed(value):
    return f"{bits(value):x}" if isinstance(value, float) else value or "-" if isinstance(value, str) else f"{value & 0xFFFFFFFF:x}"


def flat(given):
    return [each for one in given for each in (flat(one) if isinstance(one, (tuple, list)) else [one])]


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    rng, more = random.Random(526), random.Random(529)
    original, ways, requests = Original(), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0
    last = []

    def ask(what, *given):
        nonlocal requests
        requests += 1
        line = " ".join([what, *map(hexed, flat(given))])
        last.append(line)
        print(line, file=ours.stdin, flush=True)
        try:
            wanted = original.do(what, *given)
        except guest_error as error:
            raise SystemExit(f"the original ends at {uc.reg_read(guest.arm.UC_ARM_REG_PC):#x} from {uc.reg_read(guest.arm.UC_ARM_REG_LR):#x}: {error}, after " + "\n  ".join(last[-12:]))
        got = []
        while (said := ours.stdout.readline()) != ".\n":
            if not said:
                raise SystemExit("ours ends after " + "\n  ".join(last[-12:]))
            got.append(said.rstrip("\n"))
        if wanted != got:
            different = [(w, g) for w, g in zip(wanted + ["-"] * len(got), got + ["-"] * len(wanted)) if w != g][:8]
            raise SystemExit(f"request {requests} differs, the original's first:\n" + "\n".join(f"  {w}\n  {g}" for w, g in different) + "\nafter " + "\n  ".join(last[-12:]))

    def number(*edges):
        edge = rng.choice(edges)
        return f32(rng.choice((edge, edge, edge + 0.001, edge - 0.001, rng.uniform(0, 3), rng.uniform(0, 3), 0.0, -1.0, math.nan)))

    def around(**fixed):
        place = lambda: [rng.choice((0.0, f32(rng.uniform(-900, 900)))) for _ in range(3)]        # noqa: E731
        near = place()
        given = dict(tunables=(rng.choice((0.0, 0.5, 0.25, 1.0, -1.0)), rng.choice((0.25, 0.5, f32(1 / 30), 0.02)), rng.choice((0.5, 0.1))), places=(near, [f32(each + rng.choice((0, 0, 40, -300))) for each in near], place()),
                     angles=(rng.choice((0.0, 0.25)), rng.choice((1.5, -1.5, 0.0, math.nan))), drift=rng.choice((1.0, 0.5, f32(0.1))), ground=rng.randrange(2), kept=int(rng.random() < 0.3),
                     film=rng.choice((3.0, 1.0)), plays=rng.choice(("-", "other")), seconds=rng.choice((1.0, 0.5, 0.0, math.nan)), first=int(rng.random() < 0.8), tells=rng.randrange(2), dead=rng.choice(("ALPHA", "ALPHA", "")),
                     made_by=int(rng.random() < 0.8), group=int(rng.random() < 0.8), stays=rng.randrange(2), waits=int(rng.random() < 0.3), fading=int(rng.random() < 0.3), was_found=rng.randrange(2))
        if state() == 4 and math.isnan(given["angles"][1]):   # of an angle that is none the original never ends making a matrix (0x1C9688)
            given["angles"] = 0.25, 1.5
        ask("around", *(given | fixed).values())

    def poke():
        ask("poke", [number(0.7, 1.6, 1.4, 1.1, 0.6), number(1.0), rng.choice((-1.0, number(0.0))), f32(rng.choice((0, 100, 9000, 90000, 1e9, math.nan))), number(2.0, 0.5, 0.35), number(2.0, 1.0), number(0.0, DELTAS[0]), number(0.0, DELTAS[0])],
            [rng.randrange(2) for _ in range(6)], rng.choice((0, 1, 1, 2, 3)))

    def sees_seal(knows):                                 # from the first DNA of the first level on
        seal = lambda way, *edges, film=3.0: ask("poke", [0.0, -1.0, -1.0, 0.0, number(*edges), film, 0.0, 0.0], [rng.randrange(2), 1, 1, rng.randrange(2), rng.randrange(2), 1], way)   # noqa: E731
        ask("level", LEVELS[0])
        if knows:
            ask("board", rng.choice((*SEALS, "", "")), LEVELS[0], 1, [rng.choice((0, 0, 1)), 0, 0, 0], 0.0)
        ask("came"), step(), step()
        ask("poke", [1.39, -1.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0.0], [0, 1, 1, rng.randrange(2), 0, 0], 0)
        for _ in range(4):
            step()
        for way, edges in ((0, (0.5, 0.35)), (1, (2.0,)), (1, (2.0, 2.5)), (2, (0.0,))):
            if state() == 6:
                seal(way, *edges, film=rng.choice((3.0, 1.0, 2.5)))
                around()
                step(), step()

    def state():
        return word(word(original.at + 0x38) + 8) if word(original.at + 0x38) else 8

    def may_step():                                    # the DNA has to be there as she begins to take it in and as it is counted (0x3BF36C, 0x3BF564)
        at = original.at
        return state() != 5 or byte(at + 0x194) and (byte(at + 0x238) or word(at + 0x178) < bits(1.0)) or word(at + 0x1CC) and word(word(at + 0x1CC) + 8)

    def step():
        delta = rng.choice(DELTAS) if rng.random() < 0.98 else rng.choice((math.nan, 0.0, 1.0))
        if not may_step() or state() == 5 and not delta < 0.4:
            ask("dna", 1)
        ask("step", delta)

    def known():
        need = rng.choice((1, 3, 8))
        ask("board", rng.choice((*SEALS, SEALS[0], "")), rng.choice(LEVELS), need, [rng.choice((0, 0, 1, need - 1)) for _ in range(4)], rng.choice((1.0, 0.0, 1.0, 2.0, float(need), 7.5)))

    for _ in range(ROUNDS):
        last.clear()
        has = {name: int(rng.random() < (0.7 if name in ("input", "start") else 0.9)) for name in HAS}
        has.update(items=1, movement=1, follows=1, film=1)   # the original goes through null without them (0x5BE45C, 0x3C0680, 0x3BEEB4, 0x3C09F4)
        original.new(has)
        ask("new", sum(has[name] << i for i, name in enumerate(HAS)))
        ask("level", rng.choice(LEVELS))
        knows = rng.random() < 0.7
        if knows:                                      # else nothing is known of a seal
            known()
        around()
        for _ in range(3):
            if rng.random() < 0.35:
                sees_seal(knows)
            for what in rng.choice((("dies", "comes", "gone", "came"), ("dies", "dies", "comes", "gone", "came"), ("comes", "came"), ("dies", "came", "gone", "comes"), ("poke", "came"))):
                if what == "gone":
                    ask("creature", rng.choice((0, 2)))
                    if rng.random() < 0.2:
                        ask("dna", rng.choice((0, 2)))
                elif what == "poke":
                    poke()
                else:
                    if what == "came" and rng.random() < 0.5:
                        around(stays=0)
                    if what != "dies" or has["ai"]:    # without that the original reads through null (0x3C1820)
                        if what == "dies" and more.random() < 0.3:
                            ask(what, more.randrange(2, 6), more.randrange(2))
                        ask(what, *((more.randrange(2), more.randrange(2)) if what == "dies" else ()))
                    around()
                for _ in range(rng.randrange(1, 14)):
                    if (so := rng.random()) < 0.15:
                        poke()
                    elif so < 0.2 and knows:
                        known()
                    elif so < 0.25:
                        ask("happened", rng.choice((43, 138, 138, 44)))
                    elif so < 0.3:
                        ask("enough", rng.choice((0, 1, -1)))
                    elif so < 0.33:
                        ask("let_go")
                    elif so < 0.34:
                        ask("off", rng.randrange(2))
                    elif so < 0.35:
                        ask("renew")
                    elif so < 0.45:
                        around()
                    elif so < 0.47:
                        ask("level", rng.choice(LEVELS))
                    step()
    ours.stdin.close()
    print(dict(sorted(found.items())))
    print(f"{requests} requests, {ways.check(LEAST, NEVER)} conditions either way")


DELTAS = 1 / 30, 1 / 30, 1 / 60, 0.1, 0.35
ROUNDS, LEAST = 1000, 20
NEVER = {at: why for why, those in {
    "a flag of the machine (+0x69) that nothing found sets": (
        0x3BF114, 0x3BF118, 0x3BF11C, 0x3BF6F0, 0x3BF6F4, 0x3BF6F8, 0x3BF884, 0x3BF888, 0x3BF88C, 0x3BF8A4, 0x3BF8A8, 0x3BF8AC, 0x3BFCB8, 0x3BFCBC, 0x3BFCC0, 0x3C0114, 0x3C0118, 0x3C011C, 0x3C0968, 0x3C096C,
        0x3C0970, 0x3C1264, 0x3C1268, 0x3C126C, 0x3C1800, 0x3C1804, 0x3C1808, 0x3C19B8, 0x3C19BC, 0x3C19C0, 0x3C2674, 0x3C2680),
    "always there in the game and of this class; without most of them the original goes through null": (
        0x3BEA60, 0x3BEACC, 0x3BEAE8, 0x3BEC54, 0x3BEE88, 0x3BEEAC, 0x3BF030, 0x3BF054, 0x3BF0D4, 0x3BF0E4, 0x3BF2CC, 0x3BF2D0, 0x3BF3C8, 0x3BF528, 0x3BF63C, 0x3BFEB4, 0x3BFEB8, 0x3BFEFC, 0x3C0384, 0x3C0424,
        0x3C0444, 0x3C09EC, 0x3C0B94, 0x3C0B98, 0x3C0C04, 0x3C0C08, 0x3C0D98, 0x3C1750, 0x3C1770, 0x3C17A4, 0x3C17A8, 0x3C17AC, 0x3C1838, 0x3C2650, 0x3C2654, 0x3C2658),
    "how handles to entities are counted, and that one which is there points somewhere": (
        0x3BE22C, 0x3BEA04, 0x3BEA38, 0x3BEF38, 0x3BEF54, 0x3BEF5C, 0x3BEF74, 0x3BEF84, 0x3BEFAC, 0x3BEFD4, 0x3BF064, 0x3BF068, 0x3BF0F0, 0x3BF378, 0x3BF37C, 0x3BF3F0, 0x3BF574, 0x3BF578, 0x3C03A0, 0x3C1648,
        0x3C1664, 0x3C166C, 0x3C1684, 0x3C1694, 0x3C16BC, 0x3C16E4, 0x3C1814),
    "made before this, once, or the music, which is always there": (
        0x3BEDDC, 0x3BEE0C, 0x3BEE24, 0x3BEE3C, 0x3C07B8, 0x3C07CC, 0x3C07E8, 0x3C1080, 0x3C1094, 0x3C10B4, 0x3C116C),
    "her states are 1 to 7, and each has its row": (
        0x3BEDEC, 0x3BEDF0, 0x3BF158, 0x3BF15C, 0x3BF16C, 0x3BF184, 0x3BF188, 0x3BF198, 0x3BF19C, 0x6A7A54, 0x6A7A5C, 0x6A7A88, 0x6A7AA4, 0x6A7B28),
    "she has these effects, and the groups here have a _ in their names": (
        0x3BEB84, 0x3BF424, 0x3BF764, 0x3C02CC, 0x3C0EAC),
    "one area alone is there, turned on and held as the seal's is, and no other is being entered": (
        0x1A6DAC, 0x1A6DC0, 0x1A6DC4, 0x1A6DCC, 0x1A6DD0, 0x1A6DD4, 0x1A6DE0, 0x1A6DF8, 0x1A6E2C, 0x1A6E38, 0x1A6E44, 0x2DF0C0, 0x2DF0D4, 0x2DF0D8, 0x2DF0E4),
}.items() for at in those}
if __name__ == "__main__":
    main()
