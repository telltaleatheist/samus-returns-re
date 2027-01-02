#!/usr/bin/env python3
"""How bosses begin, die and are put away, ours against the original's. Alpha: the floors of its group and its color (0x30D5C0), what ends with it (0x30A658), the layers of its arena (0x30B874). Zeta: its
chances and its arena (0x2FFAF8), its death (0x2FF000), what it plays in anger (0x5ACAA4), what it is on (0x2B29D4). Ridley: his colors (0x347F54), his room, his colliders and the Baby's size (0x34A990), and
what becomes of the Baby as he is put away (0x348348) or dies (0x34A0B0). A Gamma's front as it moves (0x2BD584). The Queen's place and what is inside her (0x31E2A8). A larva's doors and points (0x369368, 0x369620).
src/game/world/alpha_ai.cpp, alpha_layers.cpp, zeta_ai.cpp, zeta_movement.cpp, ridley_ai.cpp, gamma_movement.cpp, queen_ai.cpp, larva_ai.cpp; docs/alpha.md, zeta.md, ridley.md, gamma.md, queen.md.

Stood in for: what every boss does before (0x2E98F8, 0x2E7B58, 0x2E9274, 0x2E6F04) and every enemy's step (0x32BC60), an entity, a shape, a collider or a part by its name (0x1C5E0C, 0x59DA4C, 0x19DEA4, 0x1E9878),
the point that made one (0x2C1148), materials and colors (0x19E400, 0x5E0E30, 0x5E0D98), effects (0x26A488, 0x267330), actions (0x1E1FF8), the mover (0x5432A8), a Zeta's surface (0x5A8AFC) and its attacks' numbers
(0x2FCF5C), how much Ridley shows of what he lost (0x349DE4), the size of a model (0x57D368), and how an actor is made (0x1C8540) and turned off (0x1B9B64).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from arachnus import S0, bits, byte, guest, out, real, room, row, say, stand_in, uc, word  # noqa: E402
import sounds_noted  # noqa: E402
from branches import Branches  # noqa: E402

LENGTHS = {0x30A658: 196, 0x30D5C0: 448, 0x30B874: 312, 0x2FF000: 68, 0x2FFAF8: 368, 0x5ACAA4: 64, 0x2B29D4: 80, 0x347F54: 100, 0x348348: 268, 0x34A0B0: 172, 0x34A990: 488, 0x2BD584: 1448, 0x31E2A8: 460,
           0x369368: 280, 0x369620: 300}
NAMES = {0x70892C: "MP_TransCubeMtl00_00", 0x743F08: "initfireburst", 0x743F5C: "angrywall", 0x707E14: "angry", 0x73DE38: "MP_CharacterMtl00_01", 0x73DE3C: "MP_CharacterMtl00_03", 0x73DE30: "Baby Hatchling",
         0x707EA0: "BABYHATCHLINGCREATION", 0x73DDF0: "Character", 0x73DDF4: "Character_Flying", 0x739E60: "queeninside", 0x72CA80: "CharacterFront002", 0x72CA84: "CharacterFront001", 0x708D7C: "SPAWNPOINT",
         0x743F64: "fGroundToCeilProb", 0x743F68: "fCeilToGroundProb", 0x743F6C: "fFloorWallCeilProb", 0x743F70: "fCeilWallCeilProb"}
CHANCES = ("fGroundToCeilProb", "fCeilToGroundProb", "fFloorWallCeilProb", "fCeilWallCeilProb")
FLOORS, TURNS = 0x76F238, guest.RETURN + 0x9A0
LEVEL, SOUND, HANDLE, KNOWN, ROOM = ("it is in a level", "a sound that is none", "a handle's count, and that it is made when there is none", "the Baby's angles and size are known: object_place works them out",
                                     "a list's room, which it has by then")
NEVER = {**dict.fromkeys((0x30A698, 0x30A69C, 0x30A6A0, 0x30A6C4, 0x30A6CC), SOUND), 0x30A6F8: "the menus of play are there", 0x30D5E4: "the searcher is there", 0x30D5F8: "the same",
         0x30D618: "a boss has a life", 0x30D6AC: "the table is there", 0x30D6B8: "the same", (0x30D6CC, 0x30D6E0): "what was found is there", 0x30D6F4: "the same", 0x30B890: LEVEL, 0x30B894: LEVEL, 0x30B8A0: LEVEL,
         (0x30B90C, 0x30B954): ROOM, (0x30B97C, 0x30B99C): ROOM, 0x2FFBB4: LEVEL, 0x2FFBB8: LEVEL, 0x2FFBC0: LEVEL, 0x5ACAC4: "a Zeta's movement is one", 0x348398: "a model is held", 0x3483B0: KNOWN,
         0x3483B8: KNOWN, 0x34A11C: "the Baby is there as long as its handle", 0x34A120: "the same", 0x34A9C8: "an area is one shape", 0x34A9D8: "the same", 0x34AAB4: KNOWN, 0x34AAF0: KNOWN, 0x34AAF8: KNOWN,
         0x2BD6EC: "its angles are known", 0x2BD9AC: "the same", (0x2BD840, 0x2BD858): "it moves in no other spaces", (0x2BDB04, 0x2BDB1C): "the same", 0x31E310: "the name has a text",
         0x31E328: "the list of actors is there", 0x31E33C: "the same", 0x31E388: HANDLE, (0x31E3A4, 0x31E3F0): HANDLE, 0x31E40C: "she begins once", 0x31E414: HANDLE, 0x31E42C: "she begins once", 0x31E43C: HANDLE,
         (0x3693F0, 0x36940C): "a list's end", 0x369424: "the same", 0x369460: ROOM, 0x36969C: "a part of that name is one", (0x3696B8, 0x3696D4): "a list's end", 0x3696EC: "the same", 0x369728: ROOM}
state = {}


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def color(at, name, which):
    wanted = 2 if name == "MP_TransCubeMtl00_00" else 0
    if which != wanted:
        raise SystemExit("another color is asked for")
    guest.put(at, *state["colors"][name])
    return 1


def finds_material():
    state["material"] = guest.said(guest.arg(1))
    guest.put(guest.arg(2), 5)
    return 1


def keeps_color():
    if guest.arg(1) != 5:
        raise SystemExit("the color of another material is asked for")
    return color(guest.arg(3), state["material"], guest.arg(2))


def boxed():
    guest.put(guest.arg(0), *state["box"])
    return guest.arg(0)


def chance():
    state["chances"][guest.said(guest.arg(2))] = word(guest.arg(3))
    return 0


def moves():
    options, motion, moved = (guest.arg(i) for i in (1, 2, 3))
    which = int(word(options + 0x28) == state["fronts"][1])
    if guest.arg(0) != state["mover"] or word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) != state["move"] or guest.words(options + 0x10, 2) != state["told"] or any(guest.words(options + 0x18, 2)):
        raise SystemExit("it moves with something else")
    half = lambda at: struct.unpack("<H", uc.mem_read(options + at, 2))[0]           # noqa: E731
    say(f"front {which} moves {word(options):x} {byte(options + 4)} {byte(options + 5)} {word(options + 8):x} {word(options + 0xC):x} {word(options + 0x2C):x} {byte(options + 0x38)} "
        f"{half(0x3A):x} {half(0x3C):x} {half(0x3E):x} down {row(guest.words(options + 0x40, 3))} for {row(guest.words(motion, 23))}")
    guest.put(moved, *state["moved"][which])
    return 0


def made():
    if byte(guest.arg(3)) != 0x6E or guest.said(guest.arg(2)) != "queeninside":
        raise SystemExit("what is inside her is made otherwise")
    return state["inside"] if state["there"] else 0


def found():
    return state["entities"].get(guest.said(guest.arg(1)), 0)


def finds_bounds():
    guest.put(guest.arg(0) + 0x78, *(state["box"][i] for i in (0, 1, 3, 4)))
    return 0


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        uc.emu_start(0x62B420, 0x62B4A4)             # a Zeta's numbers, as the program makes them when it starts
        guest.put(0x708230, word(0x7049EC) + 4)      # the name of no group
        guest.put(0x7859A4, 0, bits(-1), 0)          # the way down, as 0x6187F4 makes it
        uc.mem_write(0x706AF0, b"\x6e")
        guest.put(0x76F260, room(0x70))
        self.entity, self.ai, self.life, self.point, self.group, self.model, self.baby, self.baby_model, self.held, self.moves, self.samus, self.creation, self.colliders = (
            room(each) for each in (0x1C8, 0x1800, 0x90, 0x90, 0x40, 0x40, 0x1C8, 0x40, 0x100, 0x420, 0x1C8, 0x40, 0x40))
        self.mesh, self.search, self.level, self.shape, self.area, self.collider, self.updater, self.babys_mind, self.babys_actions, self.fx = (
            room(each) for each in (0x120, 0x1304, 0x100, 0x60, 0x20, 0x90, 0x10, 0x30, 0x40, 0x10))
        guest.put(self.ai + 8, self.entity)
        guest.put(self.moves + 8, self.entity)
        guest.put(self.ai, table := room(0x200))
        guest.put(table + 0x12C, 0x257B94)
        guest.put(self.moves, table := room(0x140))
        guest.put(table + 0x100, TURNS)
        guest.put(self.shape, table := room(0x20))
        guest.put(table + 8, guest.RETURN + 0x9B0)
        guest.put(table + 0x10, guest.RETURN + 0x9C0)
        guest.put(self.model + 0x30, self.held)
        guest.put(self.held + 0xF0, room(0x50))
        guest.put(self.area + 8, 1, lists := room(4))
        guest.put(lists, self.collider)
        guest.new_name(self.group + 0x3C, b"the group")
        guest.put(self.entity + 0x60, self.level)
        self.samus_handle, self.usual, self.flying, self.fronts = room(4), room(4), room(4), (room(4), room(4))
        self.handle(self.samus_handle, self.samus)
        for at, its in {
            0x2E98F8: lambda: 0, 0x2E7B58: lambda: 0, 0x2E9274: lambda: 0, 0x2E6F04: lambda: 0, 0x32BC60: lambda: 0, 0x1C5E0C: found, 0x19E400: finds_material, 0x5E0E30: keeps_color,
            0x5E0D98: lambda: color(guest.arg(3), guest.said(guest.arg(1)), guest.arg(2)), 0x59DA4C: lambda: self.shape if guest.said(guest.arg(1)) == state["shape"] else 0,
            0x19DEA4: lambda: state["colliders"].get(guest.said(guest.arg(1)), 0), 0x1E9878: lambda: state["parts"].get((guest.arg(0), guest.said(guest.arg(1))), 0) if guest.arg(0) else 0,
            0x2C1148: self.comes_from, 0x26A488: lambda: guest.arg(0) and state["effects"].get(guest.said(guest.arg(1)), 0), 0x267330: self.let_go, 0x1E1FF8: self.plays, 0x5432A8: moves,
            0x5A8AFC: lambda: state["surface"], 0x2FCF5C: self.attacks, 0x349DE4: lambda: state.update(shows=guest.arg(1)) or 0, 0x57D368: lambda: state.update(scale=guest.words(guest.arg(1), 3)) or 0,
            0x1C8540: made, 0x1B9B64: lambda: state.update(on=guest.arg(1) & 1) or 0, 0x1BF92C: chance, 0x1A4D30: lambda: 1, 0x492430: lambda: state.update(message=0) or 0,
            0x3AADE8: lambda: state.update(hangs=0) or 0, 0x17F5A0: lambda: state.update(goes_on=guest.arg(1) & 1) or 0, 0x1ECE90: finds_bounds, TURNS: lambda: state.update(moves_with=guest.arg(1)) or 0,
            guest.RETURN + 0x9B0: lambda: state["kind"], guest.RETURN + 0x9C0: boxed, 0x1EB828: lambda: int(bool(guest.arg(0)) and guest.arg(0) in state["right"]),
            **{at: lambda: 0 for at in (0x11EFFC, 0x1381A4, 0x1378F0, 0x120474, 0x188A38)}}.items():
            stand_in(at, its)
        sounds_noted.listen()

    def handle(self, at, thing):
        guest.put(at, its := room(0xC))
        guest.put(its, 0, 1000, thing)

    def comes_from(self):
        if state["from"]:
            self.handle(self.life + 0x30, self.point)
        return 0

    def let_go(self):
        if guest.arg(2) or guest.arg(3) != 1 or guest.arg(0) != self.fx:
            raise SystemExit("the effect ends otherwise")
        state["effects"] = {name: its for name, its in state["effects"].items() if its != guest.arg(1)}
        return 0

    def plays(self):
        if uc.reg_read(S0) != bits(-1) or guest.arg(3) or word(uc.reg_read(guest.arm.UC_ARM_REG_SP)):
            raise SystemExit("the Baby's action begins otherwise")
        return say(f"plays '{guest.said(guest.arg(1))}' {guest.arg(2):x}", 1)

    def attacks(self):
        if guest.arg(1) != 0x78D434 + 0x14 or guest.arg(2):
            raise SystemExit("the numbers of other attacks are written")
        return 0

    def place(self, at, place=(0, 0, 0), angles=(0, 0, 0), scale=None):
        guest.put(at, *(bits(float(i == j)) if j < 3 else place[i] for i in range(3) for j in range(4)))
        guest.put(at + 0x40, *angles)
        guest.put(at + 0x4C, *(scale or (bits(1),) * 3))
        guest.put(at + 0x58, 7)

    def born(self, how, at_once):
        state["from"] = how
        guest.put(self.life + 0x30, 0)
        guest.put(self.point + 0x38, 0)
        if how and at_once:
            self.handle(self.life + 0x30, self.point)
        if how == 2:
            self.handle(self.point + 0x38, self.group)
        guest.put(self.entity + 0x12C, self.life)

    def do(self, what, *given):
        entity, ai = self.entity, self.ai
        for at in (0x12C, 0x158, 0x15C, 0x160, 0x194, 0x1A0):
            guest.put(entity + at, 0)
            guest.put(self.baby + at, 0)
        state.update(entities={}, colors={}, parts={}, effects={}, right=(), colliders={}, shape="")
        if what == "alpha":
            uses, mesh, born, has_model, *mix = given
            self.born(born, state.setdefault("calls", 0) % 2)
            state["calls"] += 1
            state["colors"] = {"MP_TransCubeMtl00_00": mix}
            guest.put(FLOORS, self.search)
            guest.put(self.search, self.mesh if mesh else 0)
            groups = [b"another"] + [b"the group"] * (mesh == 2)
            guest.put(self.mesh + 0xFC, table := room(4), 1, 1)
            for name in reversed(groups):            # all in one place of the table, one after the other
                guest.put(node := room(0x28), 0)
                guest.new_name(node, name)
                guest.put(node + 0x24, word(table))
                guest.put(table, node)
            uc.mem_write(ai + 0xD28, bytes([uses]))
            guest.put(ai + 0xD1C, 1)
            guest.put(ai + 0xD34, *(bits(9),) * 4)
            guest.put(entity + 0x160, self.model)
            guest.put(self.model + 0x30, self.held if has_model else 0)
            guest.call(0x30D5C0, ai)
            floors = word(ai + 0xD1C)
            out.append(f"floors '{'before' if floors == 1 else guest.said(floors - 4) if floors else '-'}'")
            out.append("own " + row(guest.words(ai + 0xD34, 4)))
        elif what == "quiet":
            heard, kind = given
            guest.put(ai + 0x114C, 0, 0)
            if heard:
                guest.put(its := room(8), *((1, 77) if heard == 1 else (0, 0)))
                guest.put(ai + 0x114C, its, 77)
            guest.put(ai + 0xCD0, settings := room(0x1C4))
            guest.put(settings + 0x1C0, kind)
            state["message"] = 1
            guest.call(0x30A658, ai)
            out.append(f"heard {int(heard == 1 and bool(word(ai + 0x114C)))} message {state['message']}")
        elif what == "layers":
            kind, count, _, *each = given
            state.update(shape="there", kind=0x10 if kind else 8)
            guest.put(self.shape + 0x44, polygons := room(16), count)
            guest.put(ai + 0xD48, 0, 0, 0)
            for layer, name in zip(each[::2], each[1::2]):
                guest.put(text := room(16), 0)
                uc.mem_write(text, name.encode() + b"\0")
                guest.call(0x30B874, ai, layer, text)
                out.append(" ".join(["layers", *(str(0 if not its else 1 if its == polygons else 2) for its in guest.words(ai + 0xD4C, word(ai + 0xD48)))]))
        elif what == "bursts":
            has, there = given
            state["effects"] = {name: 0x100 + i for i, name in enumerate(("initfireburst", "other")) if has >> i & 1}
            guest.put(entity + 0x194, self.fx if there else 0)
            guest.call(0x2FF000, ai)
            out.append(" ".join(["keeps", *state["effects"]]))
        elif what == "zeta":
            stands_in, named, there, *box = given
            state.update(shape="there" if there else "elsewhere", box=box, chances=dict.fromkeys(CHANCES, bits(9)))
            uc.mem_write(ai + 0x2D, bytes([stands_in]))
            guest.put(ai + 0x1C0, 0)
            if named:
                guest.new_name(ai + 0xAF0, b"there")
            else:
                guest.put(ai + 0xAF0, word(0x7049EC) + 4)
            guest.put(ai + 0xAE0, *(bits(9),) * 4)
            guest.put(ai + 0xAD4, bits(9))
            guest.call(0x2FFAF8, ai)
            out.append(f"arena {row(guest.words(ai + 0xAE0, 4))} since {word(ai + 0xAD4):x} chances {row(state['chances'].values())}")
        elif what == "angry":
            guest.put(entity + 0x158, self.moves)
            guest.put(self.moves + 0x3F4, given[0])
            state["right"] = (self.moves,)
            guest.call(0x5ACAA4, ai)
            out.append(f"angry '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "surface":
            now, before, off, goes, delta = given[0], given[1], given[2], given[3], given[4]
            state["surface"] = goes
            guest.put(self.moves + 0x3F0, before, now, off)
            uc.reg_write(S0, delta)
            guest.call(0x2B29D4, self.moves)
            out.append(f"surface {word(self.moves + 0x3F4)} before {word(self.moves + 0x3F0)} off {word(self.moves + 0x3F8):x}")
        elif what == "unhurt":
            has_model, *mix = given
            state["colors"] = {"MP_CharacterMtl00_01": mix[:4], "MP_CharacterMtl00_03": mix[4:]}
            guest.put(entity + 0x160, self.model if has_model else 0)
            guest.put(self.model + 0x30, self.held if has_model != 2 else 0)
            guest.put(ai + 0xAE4, *(bits(9),) * 16)
            guest.call(0x347F54, ai)
            out.extend(f"{name} {row(guest.words(ai + at, 4))}" for name, at in (("first", 0xAE4), ("second", 0xB04)))
        elif what in ("drops", "ridley"):
            there, has_model, *rest = given
            scale, kept, rest = rest[:3], rest[3:6], rest[6:]
            state.update(entities={"Baby Hatchling": self.baby} if there else {}, scale=(bits(7),) * 3)
            self.place(self.baby + 0x64, angles=(0, bits(0.5), 0), scale=scale)
            guest.put(self.baby + 0x160, self.baby_model if has_model else 0)
            guest.put(self.baby_model + 0x30, self.held)
            guest.put(ai + 0xAD4, *kept)
            if what == "drops":
                state["hangs"], actions = rest
                guest.put(self.baby + 0x15C, self.babys_actions if actions else 0)
                guest.new_name(self.babys_actions + 0x34, b"relax")
                guest.call(0x348348, ai)
                if there and has_model:
                    out.append(f"hangs {state['hangs']}")
            else:
                born, area, old, colliders, moving, *box = rest
                self.born(born, state.setdefault("calls", 0) % 2)
                state["calls"] += 1
                guest.put(self.point + 0x78, self.area if area else 0)
                state.update(box=box, colliders={name: at for i, (name, at) in enumerate((("Character", self.usual), ("Character_Flying", self.flying))) if colliders >> i & 1}, moves_with=0)
                guest.put(self.collider + 0x78, *map(bits, (1, 2, 3, 4)))
                uc.mem_write(self.collider + 0x8E, bytes([old]))
                guest.put(entity + 0x1A0, self.colliders if colliders < 4 else 0)
                guest.put(entity + 0x158, self.moves if moving else 0)
                guest.put(ai + 0xA88, 0, 0, *(bits(9),) * 4)
                guest.call(0x34A990, ai)
                usual, flying = guest.words(ai + 0xA88, 2)
                out.append(f"colliders {int(usual == self.usual)} {int(flying == self.flying)} moves with {int(state['moves_with'] == self.flying)}")
                out.append("room " + row(guest.words(ai + 0xA90, 4)))
            out.append(f"kept {row(guest.words(ai + 0xAD4, 3))} is {row(guest.words(self.baby + 0x64 + 0x4C, 3))} shown {row(state['scale'])}")
        elif what == "rests":
            player, has, mind, baby = given
            guest.put(guest.GAME + 0xF0, word(self.samus_handle) if player else 0)
            state.update(parts={(self.samus, "BABYHATCHLINGCREATION"): self.creation} if has else {}, goes_on=1, shows=0)
            state["right"] = [self.creation] * (has == 1) + [self.babys_mind] * (mind == 1)
            guest.put(self.creation + 0x30, 0)
            if baby:
                self.handle(self.creation + 0x30, self.baby)
            guest.put(self.baby + 0x16C, self.babys_mind if mind else 0)
            guest.call(0x34A0B0, ai)
            out.append(f"shows {state['shows']} goes on {state['goes_on']}")
            guest.put(guest.GAME + 0xF0, 0)
        elif what == "front":
            has, last, stops, delta, *numbers = given
            threes = [numbers[i:i + 3] for i in range(0, len(numbers), 3)]
            place, angles, carried, more, speed, added = threes[:6]
            moving = self.moves
            guest.put(entity + 0x1A0, self.colliders if has < 4 else 0)
            guest.put(moving + 0x400, settings := room(0x108), 0x1234, 0x5678)
            uc.mem_write(settings + 0xE4, bytes([last]))
            uc.mem_write(moving + 0x1C4, struct.pack("<H", stops))
            for at, its in ((0x128, speed), (0x134, more), (0x150, added)):
                guest.put(moving + at, *its)
            frame, going = room(0x114), room(0x78C)
            self.place(frame + 4, place, angles)
            guest.put(frame, delta)
            self.place(frame + 0xB8, place, angles)
            a_second = f32(1 / real(delta))          # the caller's: 0x002B8148
            guest.put(going + 0xC, *(bits(f32(real(each) * a_second)) for each in carried))
            state.update(fronts=self.fronts, mover=moving + 0x1B8, move=going, told=(0x1234, 0x5678), moved=[sum(threes[6 + 3 * i:9 + 3 * i], []) for i in range(2)],
                         colliders={name: at for i, (name, at) in enumerate(zip(("CharacterFront002", "CharacterFront001"), self.fronts)) if has >> i & 1})
            uc.reg_write(S0, delta)
            guest.call(0x2BD584, moving, frame, going)
            out.append(f"goes to {row(word(frame + at) for at in (0xC4, 0xD4, 0xE4))} {row(guest.words(moving + 0x128, 3))} {row(guest.words(moving + 0x150, 3))}")
        elif what == "queen":
            there, *place = given
            state.update(there=there, inside=room(0x1C8), on=1)
            self.handle(state["inside"] + 0x124, state["inside"])
            self.place(entity + 0x64, place)
            uc.mem_write(guest.GAME + 0x1594, b"\0")
            uc.mem_write(ai + 0x16D4, b"\0")
            guest.put(ai + 0x177C, 0)
            guest.call(0x31E2A8, ai)
            handle = word(ai + 0x177C)
            out.append(f"locked {byte(guest.GAME + 0x1594)} has {byte(ai + 0x16D4)} {row(guest.words(ai + 0x16C8, 3))} inside {int(bool(handle) and word(handle + 8) == state['inside'])}" + f" on {state['on']}" * there)
        elif what == "lists":
            points, _, *names = given
            their = {f"door{i}": room(0x1C8) for i in range(3)} | {"plain": room(0x1C8)}
            things = {name: room(4) for name in their}
            state.update(entities=their, right=[its for name, its in things.items() if name != "plain"], parts={(at, "SPAWNPOINT"): things[name] for name, at in their.items() if name != "plain"})
            for name, at in their.items():
                guest.put(at + 0x12C, things[name])
            at = ai + (0x8E8 if points else 0x8DC)
            guest.put(at, 0)
            named = {its: name for name, its in things.items()}
            for name in names:
                guest.put(text := room(16), 0)
                uc.mem_write(text, name.encode() + b"\0")
                guest.call(0x369620 if points else 0x369368, ai, text)
                out.append(" ".join(["has", *(named[its] for its in guest.words(at + 4, word(at)))]))
        done = out + [each for line in sounds_noted.said() for each in line.split("\n")]
        out.clear()
        return done


def main():
    rng = random.Random("bosses_begin")
    a = rng.choice
    often = lambda chance: int(rng.random() < chance)                      # noqa: E731
    far = lambda: bits(rng.uniform(-3000, 3000))                           # noqa: E731
    some = lambda: bits(rng.uniform(-3, 3))                                # noqa: E731
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    many = lambda of, count: [of() for _ in range(count)]                  # noqa: E731
    mixes = lambda count: [bits(rng.randrange(256) / 255) for _ in range(4 * count)]   # noqa: E731

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for now in range(1, 4):
            yield "angry", now
        for _ in range(300):
            yield "alpha", often(0.85), a((0, 1, 2, 2, 2)), a((0, 1, 2, 2, 2)), often(0.8), *mixes(1)
            yield "quiet", a((0, 1, 1, 2)), a((0, 1, 1, 2, 3))
            count = rng.randrange(1, 6)
            yield "layers", often(0.8), a((0, 1, 1, 1, 1, 2)), count, *(each for _ in range(count) for each in (rng.randrange(2), a(("there", "there", "there", "nowhere"))))
            yield "bursts", rng.randrange(4), often(0.9)
            yield "zeta", often(0.2), often(0.8), often(0.8), *many(far, 6)
            yield "angry", a((1, 2, 2, 3))
            yield "surface", rng.randrange(4), rng.randrange(4), a((bits(0.0), some(), bits(math.nan))), rng.randrange(1, 4), a((bits(1 / 30), bits(rng.uniform(0, 0.1))))
            yield "unhurt", often(0.8), *mixes(2)
            yield "drops", often(0.85), often(0.85), *many(some, 6), often(0.7), often(0.8)
            yield "rests", often(0.85), a((0, 1, 1, 1, 1, 2)), a((0, 1, 1, 1, 2)), often(0.85)
            yield "queen", often(0.8), *many(far, 3)
            count = rng.randrange(1, 9)
            yield "lists", often(0.5), count, *(a(("door0", "door1", "door2", "door0", "door1", "door2", "plain", "nobody")) for _ in range(count))
        for _ in range(600):
            yield ("ridley", often(0.85), often(0.85), *many(some, 6), a((0, 1, 2, 2)), often(0.85), often(0.5), a((3, 3, 3, 2, 1, 0, 4)), often(0.8), *many(far, 6))
            yield ("front", a((3, 3, 3, 3, 2, 1, 0, 4)), often(0.5), rng.randrange(1, 0x8000), a((bits(1 / 30), bits(rng.uniform(0.001, 0.1)))), *many(far, 3), *many(some, 6), *many(far, 9), *many(far, 18))

    ways = Branches(uc, *((at, at + length) for at, length in LENGTHS.items()))
    count, theirs = 0, Original()
    for line in requests():
        wanted, got = theirs.do(*line), send(*line)
        count += 1
        if wanted != got:
            raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    conditions = ways.check(10, NEVER)
    print(f"{count} requests alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
