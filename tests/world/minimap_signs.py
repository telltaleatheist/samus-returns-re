#!/usr/bin/env python3
"""The signs on the map of the lower screen (src/game/minimap/minimap_signs.cpp), as ours keeps them and as the original does: which picture each begins with (0x1CBC24), what it
shows as a map is shown (0x16A954), and what becomes of it (0x1F5AEC, 0x1CCF2C, 0x204B2C, and all that they call), with what is written into the board: the legend and the hidden ways.
Then what doors, covers, items, blocks and seals tell the map (0x32C99C, 0x3C6E08, 0x413FD4, 0x1ABD74, 0x180FCC, 0x47813C), and what scripts do (0x243714, 0x24490C, 0x244F38, 0x2451AC,
0x245704, 0x245680, 0x240F60, 0x5CB974). The original's board is there in full; its pictures are stand-ins that only know what they show.

Without an argument: made-up maps. With "real": the maps of the player's dump. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import sys

import minimap as base
from minimap import NOWHERE, Ours, allocate, arg, bits, found, guest, name, put, real_of, said, same, string, text_at, uc, word, words
from unicorn import UC_HOOK_CODE, UC_PROT_READ

arm = guest.arm
base.KINDS = ["elevator", "elevator", "itemsphere", "itemsphere", "itemspherehspec", "itemenabled", "itemenabledheat", "itemenabledpoison", "item_missiletank", "item_energytank", "teleporter", "Metroid_A",
              "systemmechdna", "husk", "savestation", "energyrecharge", "spenergycloud", "doorpowerleft", "doorpowerright", "doorpowerleft", "doorpowerright", "doorclosedleft", "doorclosedright",
              "doormissileleft", "doorsupermissileright", "doorpowerbombleft", "doorwaveright", "doorspazerleft", "doorplasmaright", "doorchargeleft", "doorchargeright", "doorqueenleft", ""]
base.ENTITIES = ("LE_DoorShield_1", "LE_DoorShield_2", "Door_A_left", "Door_A_right", "SG_Alpha_001", "SG_Beta_002", "LE_Item_1", "LE_Item_2", "elev_up", "elev_down", "LE_Seal", "nothing")
base.TEXTS = ("", "", "Broken", "Passed", "ITEM_SPACE_JUMP", "ITEM_SPRING_BALL", "ITEM_FAKE_POWER_BOMB", "ITEM_WEAPON_POWER_BOMB_MAX", "ITEM_OTHER")
base.LOOKS = (0, 1, 1, 2, 4, 4, 8, 8, 3, 6, 12)
NAMES = {0x708704: "ITEM_SPRING_BALL", 0x70798C: "ITEM_FAKE_POWER_BOMB", 0x7088F4: "missile", 0x707CE0: "item", 0x708228: "elevatorfull", 0x707C58: "elevatorfulllength", 0x7087C4: "left",
         0x708018: "closed", 0x707F1C: "bomb", 0x708F90: "wave", 0x708D84: "spazer", 0x708A98: "plasma", 0x707CDC: "powerup", 0x708BB4: "right", 0x707C1C: "itemenabledpoison",
         0x708AE4: "power", 0x708B40: "queen", 0x708E68: "teleport_locations", 0x708E70: "teleporteroff", 0x7086EC: "ITEM_SPACE_JUMP", 0x707C60: "ChaseFinished",
         0x707990: "ManicMinerBotStealOrbPlayed", 0x70872C: "ITEM_WEAPON_POWER_BOMB_MAX", 0x707C5C: "BattleFinished", 0x7079A0: "springballiconX", 0x7079A4: "springballiconY",
         0x7079C4: "AeionAdquired", 0x707C10: "spenergycloud", 0x707CEC: "itemdisabled", 0x7079C0: "_unveiled", 0x70839C: "GAME", 0x707BFC: "CurrentDNAMechID",
         0x707C00: "CurrentDNAMechScenario", 0x707C04: "CurrentDNAMechMax", 0x708E5C: "systemmechdnaoff", 0x707C40: "Arena_", 0x707C2C: "_AllDead", 0x707C4C: "Metroid_B", 0x707C44: "entity_",
         0x707C34: "_enabled", 0x707C30: "_discovered", 0x7081C4: "doorpowerright", 0x7081C0: "doorpowerleft", 0x707CC8: "doorclosedright", 0x707CCC: "doorclosedleft",
         0x707CC0: "energyrecharge", 0x707CC4: "ammorecharge", 0x707CBC: "savestation", 0x707C7C: "spenergybestowalstatue", 0x707C28: "itemdisabledheat", 0x707C20: "itemdisabledpoison",
         0x707CD4: "Legend", 0x708F3C: "USABLE", 0x707A00: "AMIIBO_MENU_UNLOCKED", 0x707C38: "_PROGRESS", 0x7083A0: "GAME_PROGRESS"}
WAYS = 0x7C4278                       # the 16 pictures of a square's ways
sections, streams, there = {}, {}, base.there
there.update(amounts={}, inputs=(0, 0), section="")


# The board: sections as the original has them, and what is in them in bytes of our own.
class Section:
    def __init__(self):
        self.at, self.data, self.seek = allocate(0x60), bytearray(), 0
        uc.mem_write(self.at, bytes(0x60))
        for at in (4, 0x1C):
            put(self.at + at, allocate(12 * 16), 0, 16, 10, 0x0F01, guest.ALLOCATOR)
        streams[self.at + 0x34] = self
        self.set("ID", "u", 0)           # each has its own name's hash, and it counts as one of them

    def set(self, what, kind, value):
        put(self.at + 0x4C, len(self.data))
        table, count, there_is_room_for = words(self.at + 4, 3)
        if count == there_is_room_for:
            larger = allocate(24 * count)
            uc.mem_write(larger, bytes(uc.mem_read(table, 12 * count)))
            table = larger
            put(self.at + 4, table, count, 2 * count)
        put(table + 12 * count, name(what.encode()) and guest.hash_of(what.encode()), len(self.data), ord(kind))
        put(self.at + 8, count + 1)
        self.data += {"b": lambda: bytes([value]), "u": lambda: struct.pack("<I", value), "i": lambda: struct.pack("<i", value), "s": lambda: value.encode() + b"\0"}[kind]()
        put(self.at + 0x4C, len(self.data))

    def dump(self):
        out = []
        for at in guest.rows(self.at + 4, 12):
            key, place, kind = *words(at, 2), chr(uc.mem_read(at + 8, 1)[0])
            if kind == "u":
                continue
            value = {"b": lambda: int(self.data[place] != 0), "i": lambda: struct.unpack_from("<i", self.data, place)[0], "s": lambda: self.data[place:self.data.index(0, place)].decode()}[kind]()
            out.append(f"{key:08x} {kind} {value}")
        return sorted(out)


def section_of(key):
    if key not in sections:
        sections[key] = Section()
    return sections[key]


def seek():
    its = streams.get(arg(0))
    if not its:
        return base.seek_to()
    its.seek = arg(1)
    return 1


def read():
    its = streams.get(arg(0))
    if not its:
        return base.read_file()
    uc.mem_write(arg(1), bytes(its.data[its.seek:its.seek + arg(2)]))
    return arg(2)


def write():
    its = streams[arg(0)]
    count = arg(2) * arg(3)
    its.data[its.seek:its.seek + count] = uc.mem_read(arg(1), count)
    its.seek += count
    put(its.at + 0x4C, len(its.data))
    return count


def read_text():
    its = streams[arg(0)]
    value = bytes(its.data[its.seek:its.data.index(0, its.seek) + 1])
    uc.mem_write(arg(1), value)
    return len(value)


def set_text():
    """0x6A5358, for a text that isn't there."""
    its = section_of(word(arg(1)))
    if not any(word(at) == word(word(arg(2)) + 0x10) for at in guest.rows(its.at + 4, 12)):
        its.set(said(arg(2)), "s", text_at(word(word(arg(3)))).decode())
    return 0


# The pictures.
LIGHT_FROM_SIGN = 0x756254
pictures = {}


def picture(text):
    if text not in pictures:
        pictures[text] = at = allocate(0x40)
        put(at, *words(name(text.encode()), 5))
    return pictures[text]


def new_picture():
    at = arg(0)
    uc.mem_write(at, bytes(0x164))
    put(at, there["class"])
    put(at + 0x70, *(bits(1.0),) * 4)
    uc.mem_write(at + 0xEF, b"\1")
    return at


def set_picture():
    its, which = arg(0), arg(1)
    if WAYS <= which < WAYS + 16 * 0x14:
        put(its + 0x140, (which - WAYS) // 0x14)
    else:
        put(its + 0x154, picture(text_at(word(which)).decode()))
    return 0


def color_picture():
    uc.mem_write(arg(0) + 0x70, bytes(uc.mem_read(arg(1), 16)))
    return 0


def show_picture():
    uc.mem_write(arg(0) + 0x84, bytes([arg(1) & 1]))
    return 0


def amount():
    uc.reg_write(arm.UC_ARM_REG_S0, there["amounts"].get(said(arg(1)), 0))
    return there["amounts"].get(said(arg(1)), 0)


def level_section():
    return guest.hash_of(there["section"].encode())


def arguments():
    put(arg(2), there["inputs"][0] & 0xFFFFFFFF), put(arg(3), there["inputs"][1] & 0xFFFFFFFF)
    return 1


def place_light():
    put(arg(0) + 0x48, *words(arg(1), 2))
    return 0


def place_of_light():
    for i, value in enumerate(words(arg(0), 2)):
        uc.reg_write(arm.UC_ARM_REG_S0 + i, value)
    return 0


STANDS = {0x1AF928: place_light, 0x1BD2D4: place_of_light, 0x1C5428: lambda: section_of(word(arg(1))).at, 0x1D1240: seek, 0x1D1230: read, 0x1D1378: write, 0x1D1318: read_text, 0x6A5358: set_text, 0x1E46BC: set_picture, 0x1AF714: show_picture, 0x1CA2E8: color_picture,
          0x1B152C: new_picture, 0x1C895C: amount, 0x1EC200: lambda: there["map"], 0x1ED424: level_section, 0x18E528: lambda: 1, 0x1C9F5C: lambda: 0, 0x2251B8: arguments,
          0x1D0248: lambda: guest.hash_of(text_at(arg(0))), 0x57CA80: lambda: 0, 0x194DDC: lambda: 0,
          0x1BB780: lambda: put(arg(0), name({b"s110_surfaceb": b"s000_surface"}.get(guest.texts[word(arg(2))], guest.texts[word(arg(2))]))) or arg(0), 0x1EB828: lambda: 1,
          **dict.fromkeys((0x18CE4C, 0x1C9F88, 0x1AF868, 0x1AF8C8, 0x1AFBE4, 0x1B11F4, 0x19B120, 0x1E3734, 0x1AF310, 0x20FAA0, 0x1E3788, 0x1AFE10,   # how it is drawn
                           0x1E1FF8, 0x19E888, 0x593378, 0x5933E0, 0x3C68CC, 0x3AB28C, 0x1D6480, 0x1B9B64, 0x1BCE0C, 0x4743A4, 0x471798, 0x1FE6B8, 0x1941AC, 0x1B6BA8, 0x19B1B4), lambda: 0),
          0x19E928: lambda: arg(0) != 240 and take_memory(arg(0))}                 # not what the pictures lie on
for native in (0x1F5AEC, 0x1DB19C, 0x20FA84):        # the original's own here
    if native in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(native))
        del guest.CALLED[native]
for address, does in STANDS.items():
    if address not in guest.HOOKS:
        guest.HOOKS[address] = uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=address, end=address)
guest.CALLED.update(STANDS)
uc.mem_map(0, 0x1000, UC_PROT_READ)                  # the original reads through null for a place outside the map, where ours finds nothing


def take_memory(count):
    if guest.top + count > there["elsewhere"]:
        raise SystemExit("no memory left for the original")
    return allocate(count)


def begin():
    base.begin()
    sections.clear(), streams.clear(), pictures.clear()
    for slot, text in NAMES.items():
        guest.new_name(slot, text.encode())
    there["class"] = allocate(0x40)
    put(there["class"], *(guest.GIVE_BACK,) * 16)


def is_whole(its):
    """The original adds signs to squares that these two maps have, and made-up ones don't."""
    return its.columns > 34 or said(its.data + 4) not in ("s020_area2|s025_area2b|s028_area2c", "s070_area7")


class Signs:
    """A map that is shown, by both."""

    def __init__(self, rng, ours, maps, number):
        self.rng, self.ours, self.map, self.number = rng, ours, maps[number], number
        self.squares = list(guest.rows(self.map.data + 0x74, 0x1C))
        self.signs = {at: self.signs_of(at) for at in self.squares}
        self.cells = list(guest.rows(self.map.object + 0x13C, 8))
        self.names = [each for each in (said(self.map.data + 8 + 4 * i) for i in range(3)) if each]
        # The original takes another cell for a square outside the grid, or makes the grid grow. No real map has one.
        self.lists_are_whole = all(column < self.map.columns and row < self.map.rows for column, row in (uc.mem_read(at + 0x19, 2) for at in self.squares))
        self.object, hud = allocate(704), allocate(0x600)
        uc.mem_write(self.object, bytes(704)), uc.mem_write(hud, bytes(0x600))
        there["map"] = self.object
        nodes = [allocate(12) for _ in maps]
        for i, each in enumerate(maps):
            put(nodes[i], 0, each.object, nodes[i + 1] if i + 1 < len(nodes) else 0)
        put(self.object + 0x1D4, nodes[0], self.map.object)
        holder, screen = allocate(12), allocate(12)
        put(holder, 0, 1, self.object), put(screen, 0, 1, hud)
        put(self.map.object + 0x218, holder), put(hud + 0x550, holder), put(guest.GAME + 0x17FC, screen)
        shown = allocate(0x164)
        uc.mem_write(shown, bytes(0x164))
        frame = allocate(12)
        put(frame, 0, 1, shown)
        put(hud + 0x338, frame), put(hud + 0x364, shown, shown, shown)
        self.hud, self.many_glow = hud, False
        self.lights = []
        for i in range(4):
            its, frame = allocate(0x164), allocate(12)
            uc.mem_write(its, bytes(0x164)), put(frame, 0, 1, its), put(self.object + 0x2A4 + 4 * i, frame)
            self.lights.append(its)
        put(LIGHT_FROM_SIGN, bits(0), bits(0))
        self.sections = sorted({*self.names, said(self.map.data + 4), "Legend", "GAME", "teleport_locations", "s000_surface", "s020_area2", "s028_area2c", "s050_area5", "s070_area7", "s010_area1", "s030_area3",
                                "s040_area4", "s060_area6", "s090_area9", "GAME_PROGRESS"})

    @staticmethod
    def signs_of(square):
        its = word(square + 0x14)
        return list(range(its + 4, its + 4 + 0x5C * word(its), 0x5C)) if its else []

    def dump(self):
        out = [f"states {self.map.states().hex()} poison {uc.mem_read(self.object + 0x2B4, 1)[0]} {uc.mem_read(self.object + 0x2B5, 1)[0]}"]
        for i, square in enumerate(self.squares):
            its = word(square + 0x10)
            line = [f"{i} ways {word(its + 0x140) if its else 0:x}"]
            for sign in self.signs[square]:
                shows, layer, drawn = said(sign + 0x48), struct.unpack("<i", uc.mem_read(sign + 0x54, 4))[0], word(sign + 0x58)
                now, shown, dim = "none", 0, 0
                if drawn:
                    now, shown, dim = string(word(drawn + 0x154)), uc.mem_read(drawn + 0x84, 1)[0], int(word(drawn + 0x70) != bits(1.0))
                    if dim and words(drawn + 0x70, 3) != (bits(0.5),) * 3:
                        raise SystemExit(f"another color: {[real_of(each) for each in words(drawn + 0x70, 4)]}")
                line.append(f"{shows or '-'} {word(sign + 0x40):x} {layer} {now or '-'} {shown} {dim}")
            out.append(" | ".join(line))
        out.append(self.say_lights())
        for each in self.sections:
            out += [f"{each} {line}" for line in section_of(guest.hash_of(each.encode())).dump()]
        return out

    # What is on the board beforehand.
    def say_lights(self):
        """Which signs have a light over them. Which four of more have is how it came about; that no real map has."""
        which = {words(sign + 0x4C, 2): (i, j) for i, square in enumerate(self.squares) for j, sign in enumerate(self.signs[square])}
        lit = sorted(which[words(its + 0x48, 2)] for its in self.lights if uc.mem_read(its + 0x84, 1)[0])
        self.many_glow |= len(lit) == 4
        found["lit"] += len(lit)
        return "lights many" if self.many_glow else "lights" + "".join(f" {i}.{j}" for i, j in lit)

    def candidates(self):
        a = self.rng.choice
        for square in self.squares:
            column, row = uc.mem_read(square + 0x19, 2)
            if (walls := uc.mem_read(square + 0x18, 1)[0]) >> 4 and self.rng.random() < 0.4:
                yield said(self.map.data + 4), f"secretX{column}Y{row}ID{walls:x}", "i", a((0, 1, 2, 4, 8, 9, 15))
            for sign in self.signs[square]:
                entity, kind, level, text = string(sign + 4), string(sign + 0x18), said(sign + 0x3C), said(sign + 0x44)
                yield level, f"entity_{entity}_enabled", "b", a((0, 1))
                yield level, f"{entity}_unveiled", "b", a((0, 1))
                yield level, f"entity_{entity}_discovered", "b", a((0, 1, 1))
                yield level, f"entity_{entity}_dead", "b", a((0, 1))
                yield level, f"entity_{entity[:-4 if entity[-2:-1] == 'f' else -5]}_dead", "b", a((0, 1))
                yield level, f"Arena_{'_'.join(entity.split('_')[1:-1]) or entity.split('_')[-1]}_AllDead", "b", a((0, 1))
                if text:
                    yield level, text, "b", a((0, 1))
                if kind == "teleporter" or self.rng.random() < 0.05:
                    yield "teleport_locations", entity, "s", level
                if kind == "itemsphere" and text == "ITEM_SPRING_BALL" and self.rng.random() < 0.5:
                    yield "s020_area2", "springballiconX", "i", column
                    yield "s020_area2", "springballiconY", "i", row
                if kind == "systemmechdna" and self.rng.random() < 0.5:
                    yield "GAME", "CurrentDNAMechID", "s", entity
                    yield "GAME", "CurrentDNAMechScenario", "s", a((level, level, "another"))
                for each in sorted({kind, kind.replace("left", "right")} - {""}):
                    yield "Legend", each, "i", a((-1, 0, 1, 1, 2))
        for level in ("s020_area2", "s070_area7"):
            yield level, "BattleFinished", "b", a((0, 1, 1))
        yield "s050_area5", "ChaseFinished", "b", a((0, 1))
        yield "s070_area7", "ManicMinerBotStealOrbPlayed", "b", a((0, 1))
        yield "s000_surface", "AeionAdquired", "b", a((0, 1))
        for each in ("itemenabled", "itemdisabled", "itemsphere", "doorpowerright", "doorclosedright", "teleporter", "teleporteroff", "Metroid_A", "Metroid_B", "systemmechdna", "systemmechdnaoff"):
            yield "Legend", each, "i", a((-1, 0, 1, 2))
        for level in ("s000_surface", "s010_area1", "s028_area2c", "s030_area3", "s040_area4", "s060_area6", "s070_area7", "s090_area9"):
            for each in ("", "_001", "_002"):
                yield level, f"entity_LE_HazarousPool{each}_enabled", "b", a((0, 1))

    def show(self):
        a = self.rng.choice
        sections.clear(), streams.clear()
        self.ours.send("sections", *self.sections)
        chance, had = a((0.15, 0.5, 0.8)), set()
        for section, what, kind, value in self.candidates():
            if section in self.sections and (section, what) not in had and self.rng.random() < chance:
                if kind != "s" and self.rng.random() < 0.02:
                    kind, value = ("i", 1) if kind == "b" else ("b", 1)
                section_of(guest.hash_of(section.encode())).set(what, kind, value)
                self.ours.send("set", section, what, kind, value)
                had.add((section, what))
        there["amounts"] = {item: bits(single) for item in sorted({said(sign + 0x44) for its in self.signs.values() for sign in its} - {""}) if (single := a((0, 0, 1, 1, 5, -1, 0.5)))}
        for item in sorted({said(sign + 0x44) for its in self.signs.values() for sign in its} - {""}):
            self.ours.send("has", item, there["amounts"].get(item, 0))
        level = self.rng.randrange(len(self.names))
        there["section"] = {"s110_surfaceb": "s000_surface"}.get(self.names[level], self.names[level])
        there["player"] = there["samus"] if self.rng.random() < 0.95 else 0
        put(guest.SCENARIO + 0xC, name(self.names[level].encode()))
        put(self.map.object + 0x20C, level), put(self.map.object + 0x214, 0)
        uc.mem_write(self.map.object + 0x1E0, bytes(10))
        states = [a((0, 1, 1, 2, 3, 3, a((4, 5, 8, 11)))) for _ in self.cells]
        self.map.set_states(states)
        last = (self.rng.randrange(self.map.columns), self.rng.randrange(self.map.rows)) if self.rng.random() < 0.95 else (NOWHERE, NOWHERE)
        put(self.object + 0x188, *last)
        for square in self.squares:
            put(square + 0x10, 0)
            for sign in self.signs[square]:
                put(sign + 0x58, 0)
        guest.call(0x16BF5C, self.object, 0, 0)
        guest.call(0x16A954, self.map.object)
        wanted = self.dump()
        same(f"the map of {self.names} is shown", wanted, self.ours.send("show", self.number, level, int(there["player"] != 0), bytes(states).hex(), *last))
        for line in wanted:
            for case in ("spenergycloud", "itemdisabledheat", "itemdisabledpoison", "itemenabledpoison", "itemenabledheat", "teleporteroff", "Metroid_B", "systemmechdnaoff", "doorpowerleft", "elevatorfull"):
                found[f"shows {case}"] += line.count(f" {case} 1")
            found["dim"] += line.count("elevatorfull 1 1")
            found["ways open"] += not line.startswith("states") and "ways 0" not in line and " ways " in line
        self.before = wanted

    def place(self):
        """In the level, in a square or near it."""
        square, level = self.rng.choice(self.squares), word(self.map.object + 0x20C)
        x0, y0, x1, y1 = (real_of(each) for each in words(square, 4))
        wide, high = (real_of(each) for each in words(self.map.data + 0x64, 2))
        shift = [real_of(each) for each in words(self.map.data + 0x14 + 8 * level, 2)]
        u = self.rng.uniform
        return [base.single(u(x0, x1) - shift[0] * wide), base.single(u(y0, y1) - shift[1] * high), 0.0]

    def cell_at(self, x, y):
        uc.reg_write(arm.UC_ARM_REG_S0, bits(x)), uc.reg_write(arm.UC_ARM_REG_S1, bits(y))
        guest.call(0x1CEE98, self.object, self.object, self.object)
        return uc.reg_read(guest.R[0])

    def act(self):
        """One thing that happens, by the original; what ours is told."""
        rng, a = self.rng, self.rng.choice
        board, its = guest.GAME + 0x4A8, self.map.object
        number = rng.randrange(len(self.cells))
        cell, said_first = self.cells[number], []
        signs = [sign for each in self.signs.values() for sign in each]
        entity = string(a(signs) + 4) if signs else "nothing"
        which = a(("update", "update", "items", "see", "see", "metroid", "poison", "know", "use", "doors", "cell", "door", "door", "cover", "cover", "spazer", "uncovered", "taken", "way", "way", "seal", "progress",
                   "243714", "24490C", "244F38", "2451AC", "245704", "245680"))
        if which in ("metroid", "seal") and not self.lists_are_whole:
            return None
        line = [which]
        x, y, z = self.place() if self.squares else (0.0, 0.0, 0.0)
        if rng.random() < 0.05:
            x += a((-5000, 5000))
        place = [bits(x), bits(y), bits(z)]
        if which in ("update", "items", "doors"):
            line.append(number)
            put(guest.STACK_TOP - 64, 1)
            guest.call(*{"update": (0x1F5AEC, its, cell, board), "items": (0x1CCF2C, its, cell, board), "doors": (0x51030C, self.object, board, cell, 1)}[which]) if word(cell) or which == "update" else None
        elif which == "see":
            seen = int(rng.random() < 0.9)
            line += [number, seen]
            put(guest.STACK_TOP - 64, its)
            guest.call(0x204B2C, cell, seen, 1, 1)
        elif which == "metroid":
            line.append(entity)
            guest.call(0x1F6750, its, name(entity.encode()))
        elif which == "poison":
            pool = a(("entity_LE_HazarousPool_enabled", "entity_LE_HazarousPool_001_enabled", "entity_LE_HazarousPool_002_enabled"))
            line.append(pool)
            slot = guest.new_name(allocate(4), pool.encode())
            guest.call(0x16BF5C, self.object, 1, slot)
        elif which in ("know", "use"):
            sign = a(("itemsphere", "doorpowerright", "husk", "teleporter"))
            line.append(sign)
            slot = name(sign.encode())
            if which == "know":
                known, seen, used = (rng.randrange(2) for _ in range(3))
                line += [known, seen, used]
                put(guest.STACK_TOP - 64, seen, used)
                guest.call(0x1E472C, self.object, board, slot, known)
            else:
                guest.call(0x508B60, self.object, board, slot)
        elif which == "cell":
            line += place
            at = self.cell_at(x, y)
            said_first.append(f"cell {self.cells.index(at) if at else -1}")
        elif which == "door":
            for_charge, stays_open = rng.randrange(2), rng.randrange(2)
            # Its middle is between two squares.
            line += [*place, for_charge, stays_open]
            door, owner, model = allocate(0x200), allocate(0x200), allocate(0x40)
            for at, size in ((door, 0x200), (owner, 0x200), (model, 0x40)):
                uc.mem_write(at, bytes(size))
            put(door + 8, owner), put(owner + 0x15C, model), put(owner + 0x60, guest.SCENARIO), put(door + 0x1A8, 2, 2)
            uc.mem_write(door + 0xD0, bytes([stays_open]))
            put(door + 0x198, *a(((0x400, 0x400), (0x400, 1), (1, 0x400))) if for_charge else (1, 2))
            guest.new_name(door + 0x1B0, b"a_door_open"), guest.new_name(door + 0x1B4, b"a_door_dead")
            put(door + 0x1B8, *place)
            guest.call(0x32C99C, door)
        elif which in ("cover", "spazer"):
            hit_at = base.single(x + a((0, rng.uniform(-90, 90))))
            line = ["cover", *place, bits(hit_at), int(which == "cover")]
            part, owner, life, hit = allocate(0x200), allocate(0x200), allocate(0x60), allocate(0x80)
            for at, size in ((part, 0x200), (owner, 0x200), (life, 0x60), (hit, 0x80)):
                uc.mem_write(at, bytes(size))
            put(part, there["true"]), put(part + 8, owner), uc.mem_write(part + 0x18, b"\1")
            uc.mem_write(owner + 0x1C4, b"\1"), put(owner + 0x12C, life), uc.mem_write(life + 0x51, b"\2")
            put(owner + 0x70, place[0]), put(owner + 0x80, place[1]), put(owner + 0x90, place[2]), put(owner + 0x160, life)
            put(hit + 0x28, bits(hit_at)), put(hit + 0x64, 0x20)
            guest.call(0x3C6E08 if which == "cover" else 0x413FD4, part, hit)
        elif which in ("uncovered", "taken"):
            place[1] = bits(y := base.single(y - 50))
            if not self.cell_at(x, base.single(y + 50)):
                return None
            if which == "uncovered":
                line += [*place, "LE_Item_7"]
                item, owner = allocate(0x40), allocate(0x200)
                uc.mem_write(owner, bytes(0x200))
                put(item + 8, owner), put(owner + 0x3C, name(b"LE_Item_7"))
                put(owner + 0x70, place[0]), put(owner + 0x80, place[1])
                guest.call(0x1ABD74, item)
            else:
                line = ["taken", *place]
                guest.call(0x1F5AEC, its, self.cell_at(x, base.single(y + 50)), board)
        elif which == "way":
            if not self.squares:
                return None
            square = a(self.squares)
            x0, y0, x1, y1 = (real_of(each) for each in words(square, 4))
            shift = [real_of(each) * size for each, size in zip(words(self.map.data + 0x14 + 8 * word(its + 0x20C), 2), (real_of(each) for each in words(self.map.data + 0x64, 2)))]
            at = [base.single(a((x0, x1, rng.uniform(x0, x1))) + a((0, 0, 3, -3)) - shift[0]), base.single(a((y0, y1, rng.uniform(y0, y1))) + a((0, 0, 3, -3)) - shift[1])]
            block = allocate(0x50)
            uc.mem_write(block, bytes(0x50))
            put(block + 0x2C, bits(base.single(at[0] - 50)), bits(base.single(at[1] - 50)))
            at = [base.single(real_of(word(block + 0x2C + 4 * i)) + 50) for i in range(2)]
            uc.mem_write(block + 0x39, b"\1")
            line += [bits(at[0]), bits(at[1]), 0]
            guest.call(0x180FCC, block, 1, 1, 1)
        elif which == "seal":
            guest.call(0x47813C, self.hud, 1)
        elif which == "progress":
            pair = allocate(8)
            guest.call(0x5CB974, pair, self.map.data, board)
            count, taken = words(pair, 2)
            said_first.append(f"progress {float(base.single(taken / count)) if count else -1.0:.9g}")
            found["some progress"] += taken > 0
        else:
            there["inputs"] = rng.randrange(-1, self.map.columns + 1), rng.randrange(-1, self.map.rows + 1)
            line += there["inputs"]
            guest.call(int(which, 16), 0)
        return line, said_first

    def go_on(self, times):
        for _ in range(times):
            did = self.act()
            if not did:
                continue
            line, first = did
            wanted = first + self.dump()
            same(f"on the map of {self.names}: {line}", wanted, self.ours.send("do", *line))
            now = wanted[len(first):]
            if now != self.before:
                found[line[0]] += 1
            self.before = now

    def show_all(self, maps):
        put(guest.GAME + 0x18, 0, 0, 0)              # no entities
        for each in maps:
            put(each.object + 0x1EC, int(each is self.map))
        guest.call(0x240F60, 0)
        same(f"all is shown of {self.names}", self.dump(), self.ours.send("do", "240F60", 0, 0))


def compare_group(rng, ours, group, rounds, times):
    begin()
    there["samus"], there["true"] = allocate(0x200), allocate(0x100)
    put(there["samus"] + 0x18C, there["samus"])
    put(there["true"], *(0x18E528,) * 64)                # what always says yes
    maps, _ = base.read_maps(group)
    ours.read_maps(group)
    for each in maps:
        if is_whole(each):
            put(each.object + 0xD0, word(each.data + 4))          # its name (0x18EDC8)
            guest.call(0x1CBC24, each.object, each.data)
            for i, sign in enumerate(sign for square in guest.rows(each.data + 0x74, 0x1C) for sign in Signs.signs_of(square)):
                put(sign + 0x4C, bits(float(i)), bits(0.0))      # a place of its own; minimap_drawing.py has the real ones
    for number, each in enumerate(maps):
        if is_whole(each):
            found["maps"] += 1
            for _ in range(rounds):
                signs = Signs(rng, ours, maps, number)
                signs.show()
                signs.go_on(times)
                signs.show_all(maps)


def main():
    rng = random.Random("signs")
    ours = Ours()
    there["elsewhere"] = there["map"] = guest.MEMORY + 0xF00000
    if sys.argv[1:] == ["real"]:
        import packs
        dump = packs.RomFs(os.environ["MSR_DUMP"])
        base.files.update({path: dump.read(path) for path in dump.files if path.startswith("gui/minimaps/")})
        compare_group(rng, ours, "c10_samus", 6, 40)
        if found["maps"] != 9:
            raise SystemExit(f"not all maps: {found}")
    else:
        for i in range(120):
            base.made_group(rng, f"c{i}_made")
            compare_group(rng, ours, f"c{i}_made", 2, 40)
    for case in ("lit", "shows itemdisabledpoison", "shows spenergycloud", "shows doorpowerleft", "dim", "door", "cover", "way", "uncovered", "some progress", "245680"):
        if found[case] < (2 if sys.argv[1:] else 15):
            raise SystemExit(f"hardly any case of {case}: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
