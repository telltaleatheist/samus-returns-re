#!/usr/bin/env python3
"""What a Gamma Metroid keeps of itself and decides by it, ours (src/game/world/gamma_ai.h) against the original's: whether it sees Samus, and over which floors both are (0x311B98); when it wants to land
(0x311AC4), to take off (0x313794) and, frozen, to flee or to thaw (0x3135B0); how its core is kept covered, and that it dodges for it (0x312470); the end of its ice (0x30FCD0), a hit that hurt it: ice,
what it took while frozen, and that it staggers (0x314004 with 0x3107FC, 0x2E97EC); the count of its attacks (0x30FC30), its movement in another state (0x3130E8), that it is let go of (0x315800), whether it may
take another path (0x5ADA48), that it is as new (0x311614), that it begins to play (0x314EC8) and that it dies (0x3138FC).
Before each call every field of its own gets a value, at times NaN or the very one that a compare turns at, and after it every one is compared, with the calls in their order and how many random numbers are left. Each
instruction of these functions with a condition has to go either way often enough (branches.py).

Stood in for: as in `gamma_ai`, and whether it sees her (vtable +0x11C), whether its path turns back (0x5C4574: by the length of a path that is straight up to there, so that the distance asked for has to be right to the bit),
its effects (0x1C5C40, 0x17FF4C, 0x26A488, 0x1B7394), its model's colors and parts (0x5860A4, 0x5E0E30, 0x5E0D98, 0x586048, 0x553F20), its script (0x20F0F0), the pieces of ice (0x26D768), that an attack begins (0x325124), who is told of an action's end
(0x353148, 0x3519B4), what all creatures' movements do for another state (0x6A9920), and what every boss does as it is renewed (0x390808), begins to play (0x2E98F8) and dies (0x2E9274).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_ai  # noqa: E402
from gamma_ai import BOSS, GAMMA, MOVES, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

GROUP, S0 = 0x79A818, attack_choice.S0
ICE, CORE, CHARGE = ("iceparticles", "icemodelcomplete", "icemodel"), "coreprotected", "chargelightning"
EFFECTS = ("lightningcore", "outcorelightning", *ICE, CORE, CHARGE)
MATERIALS, PARTS = ("MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01", "MP_TransCubeMtl00_00"), ("C01_ClosedHead_Ch", "C01_Electricity_Ch")
NAMES = {0x72C6C4: "Stagger", 0x707FA0: "Can Be Staggered", 0x708DC4: "stagger", 0x72C6BC: "airdodge", 0x72C684: CORE, 0x72C6E4: CHARGE, 0x72C6E0: ICE[0], 0x72C6D8: ICE[1], 0x72C6DC: ICE[2], 0x72C64C + 0xCC: EFFECTS[0], 0x72C64C + 0xD0: EFFECTS[1],
         0x72C6A8: MATERIALS[0], 0x72C6AC: MATERIALS[1], 0x70892C: MATERIALS[2], 0x72C668: PARTS[0], 0x72C6A4: PARTS[1], 0x708D70: "SPAWNGROUP"}
FLOATS = (0x34, 0x1A8, 0xA58, 0xA70, 0xA74, 0xCC8, 0xCD0, 0xCF4, 0xCF8, 0xCFC, 0xD00, 0xD04, 0xD10, 0xD18, 0xD1C, 0xD24, 0xD28, 0xD2C, 0xD88, 0xD90, 0xD94, 0xD98, 0xD9C, 0xDEC, 0xDF0, 0xDF4, 0xDF8, 0xE0C, 0xE10, 0xE14, 0xE2C)
BYTES = (0xCCC, 0xCD4, 0xCEC, 0xCED, 0xCEE, 0xCEF, 0xCF0, 0xCF1, 0xD14, 0xD15, 0xD20, 0xD7C, 0xD7D, 0xD84, 0xD8C)
WHOLE = (0x810, 0xD08, 0xD0C, 0xD30, 0xDA4, 0xDA8)
SETTINGS = (*range(0x1CC, 0x1F0, 4), 0x204, 0x20C, 0x278, 0x2E0, 0x2E4, 0x2EC, 0x2F0, 0x30C, 0x310, 0x184)
HAS = ("animation", "effects", "model", "movement", "life", "dead", "navigation", "follows", "flies", "staggers", "may_stagger", "starts", "floors", "target", "her_movement", "her_in_air", "sees", "in_air", "plays_stagger", "arena", "kept", "valve",
       "covers", "sounds", "script", "colliders", "group")
ATTACKS = {"none": 0, "landing": 0x10F0, "takeoff": 0x110C, "other": 0xE30}
CODE = {"sight": (0x311B98, 432), "flight": (0x3135B0, 484), "landing": (0x311AC4, 212), "takeoff": (0x313794, 360), "covers": (0x312470, 696), "thaws": (0x30FCD0, 572), "hurt": (0x314004, 420), "ended": (0x30FC30, 148), "changed": (0x3130E8, 60),
        "let_go": (0x315800, 156), "path": (0x5ADA48, 28), "renew": (0x311614, 736), "begins": (0x314EC8, 1488), "dies": (0x3138FC, 408)}
HANDLES = "handles: whether there is one, and whether it was the last to hold it"
NEVER = {**dict.fromkeys((0x3125D4, 0x312688), "that effect is of particles"), **dict.fromkeys((0x30FDEC, 0x30FDF0, 0x313A10, 0x313A14), "the list of its two lightnings is never empty"), 0x31582C: "asked a second time whether it is frozen",
         **dict.fromkeys((0x311738, 0x311748, 0x311764, 0x311790, (0x31183C, 0x311854), (0x314F0C, 0x315038), (0x3151AC, 0x3151BC), (0x3151C4, 0x3151D0)), HANDLES), (0x311870, 0x311874): "a shape that is made once",
         (0x315048, 0x315178): "the floors of its group, which ours looks up as it needs them (0x311B98)", 0x315190: "there is a level", (0x3151D8, 0x3151F8): "a group always has its part", (0x315210, 0x315218): "the same", 0x31524C: "a text is never null",
         (0x315324, 0x31532C): "it has the part for its model"}
f32 = lambda value: real(bits(value))                                            # noqa: E731


def turns_back():
    far, length = real(uc.reg_read(S0)), f32(math.sqrt(f32(now["length"] * now["length"])))
    if guest.arg(0) != now["mode"] or any(guest.arg(i) for i in (1, 2, 3)):
        raise SystemExit("another path is asked about")
    return int(not far < length)


def effect(does):
    def do():
        its = now["effects"].get(guest.said(guest.arg(1)) if does != "ends" else next((name for name, at in Original.at.items() if at + 0x14 == guest.arg(0)), None))
        if its is None:
            return 0
        if does == "ends":
            its[2] = int(its[0])
            return 0
        if does == "find":
            return Original.at[guest.said(guest.arg(1))]
        on, last = guest.arg(2), guest.arg(3)
        if (does == "enable" or on) and its[0] != on:
            its[0], its[2] = on, 0
        if does == "activate":
            its[1] = on
            if last and its[0]:
                its[2] = 1
        return 0
    return do


def mix(takes, by_number):
    def do():
        name = MATERIALS[2] if by_number else guest.said(guest.arg(1))
        if by_number and (guest.arg(1), guest.arg(2)) != (7, 2) or not by_number and guest.arg(2):
            raise SystemExit("another material's color")
        if takes:
            now["mix"][name] = guest.words(guest.arg(3), 4)
        else:
            guest.put(guest.arg(3), *now["mix"][name])
        return 1
    return do


def number():
    guest.put(guest.arg(2), 7 if guest.said(guest.arg(1)) == MATERIALS[2] else 99)
    return 1


def pieces():
    least, most = (guest.words(at, 3) for at in guest.words(uc.reg_read(attack_choice.attack.SP), 2))
    out.append(f"pieces {guest.said(guest.arg(2))} {guest.arg(3)} " + " ".join(f"{each:x}" for each in (*least, *most)))
    return 0


def changes_state():
    its = word(guest.arg(0) + 8)
    guest.put(its + 8, word(guest.arg(0) + 0x34))
    return 1


def begins():
    its, flags, name = guest.arg(1), guest.arg(2), guest.said(guest.arg(3))
    out.append(f"begins {next(each for each, at in ATTACKS.items() if at and Original.now.gamma + at == its)} {uc.reg_read(S0):x} {flags} '{name}' {word(uc.reg_read(attack_choice.attack.SP))}")
    return 0


def text_made():                                       # "Arena_%s_..."
    uc.mem_write(guest.arg(0), guest.text_at(guest.arg(1)).replace(b"%s", guest.text_at(guest.arg(2))) + b"\0")
    return 0


def section():
    return guest.SECTION if now["has"]["kept"] else 0


SEES = 0x7400
STANDS = {0x5C4574: turns_back, 0x1C5C40: effect("enable"), 0x17FF4C: effect("activate"), 0x26A488: effect("find"), 0x1B7394: effect("ends"), 0x5860A4: mix(True, True), 0x5E0E30: mix(False, True), 0x5E0D98: mix(False, False),
          0x586048: mix(True, False), 0x19E400: number, 0x553F20: lambda: now["parts_shown"].update({guest.said(guest.arg(1)): guest.arg(2)}) or 0, 0x26D768: pieces, 0x6A9920: changes_state, 0x325124: begins,
          0x20F0F0: lambda: now["calls"].append(guest.text_at(guest.arg(1)).decode()) or 1, 0x353148: lambda: out.append("is told no more") or 0, 0x3519B4: lambda: out.append("is told") or 0, 0x1035B8: text_made, 0x1C5428: section,
          0x390808: lambda: 0, 0x2E98F8: lambda: 0, 0x2E9274: lambda: 0, 0x3A412C: lambda: 0, 0x2C1148: lambda: 0, 0x5B33F8: lambda: 0, SEES: lambda: now["has"]["sees"], 0x19E888: lambda: int(guest.said(guest.arg(1)) == "stagger" and now["has"]["plays_stagger"])}
for each in (0x311B98, 0x1D1240):                      # the original's own here
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(gamma_ai.Original):
    at, now = {}, None

    def __init__(self):
        super().__init__()
        Original.now = self
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        guest.put(0x72C650, 2)
        guest.put(0x785848, *map(bits, (0.4, 0.6, 1, 0.05)))      # as the game's start makes it (0x62EF2C)
        guest.put(self.settings + 0x1C4, bits(20))
        a, entity = self.gamma, self.entity
        guest.put(word(a) + 0x11C, SEES)
        guest.put(own := room(0x140), *guest.words(word(self.its_moves), 0x50))
        guest.put(own + 0x88, leaves := 0x7404)
        guest.CALLED[leaves] = lambda: out.append("leaves the ground") or 0
        if leaves not in guest.HOOKS:
            guest.HOOKS[leaves] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=leaves, end=leaves)
        guest.put(self.its_moves, own)
        guest.put(self.its_moves + 0x144, room(0x100))
        guest.put(self.its_moves + 0x228, state := room(0xC))
        self.state = state
        guest.put(a + 0x1BC, room(0x20))
        guest.put(a + 0xCD8, 7)
        guest.put(0x76F328, room(0x40))
        guest.put(0x76F238, room(0x40))
        self.navigation, self.mode, self.held, self.fx, self.script, self.part_of_attack, self.attack_settings = room(0x80), room(0x100), room(0x100), room(0x40), room(0x40), room(0x40), room(0x90)
        guest.put(self.held + 0xF0, room(0x50))
        guest.put(self.its_model + 0x30, self.held)
        guest.put(self.its_life + 0x30, point_handle := room(12))
        guest.put(point_handle + 8, point := room(0x9C))
        guest.put(point + 0x38, group_handle := room(12))
        self.point, self.group_handle = point, group_handle
        guest.put(group_handle + 8, group := room(0x1C8))
        self.group = room(0x1D8)
        now["parts"] = {(group, "SPAWNGROUP"): self.group}
        now["is"] = {a: (BOSS, GAMMA), self.its_moves: (MOVES,), self.group: (GROUP,)}
        now["mode"] = self.mode
        Original.at = {each: room(0x20) for each in EFFECTS}
        for each in Original.at.values():
            guest.put(each + 8, 6 << 24)             # of particles
        self.handle = room(12)
        guest.put(self.handle, 0, 1 << 20, entity)
        uc.mem_write(guest.SECTION, bytes(0x60))
        for its_list in (4, 0x1C):
            guest.put(guest.SECTION + its_list + 0xC, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, guest.SECTION + 0x34)
        self.keep(1)

    def keep(self, value):
        now["has"] = {"kept": 1}
        guest.put(flag := room(4), value)
        guest.put(section := room(4), guest.SECTION_ID)
        guest.call(0x1DB19C, guest.GAME + 0x4A8, section, guest.new_name(room(4), b"Arena_Cave_IgnoreTargetLife"), flag)

    def do(self, what, fields, settings, has, world, *given):
        a, its, entity, moves = self.gamma, self.settings, self.entity, self.its_moves
        whole = has
        has = now["has"] = {name: whole >> i & 1 for i, name in enumerate(HAS)}
        on, state, x, y, her_x, her_y, delta, motion, at, length, turned, *drawn = world
        for offset, value in zip((*FLOATS, *WHOLE), (*fields[:len(FLOATS)], *fields[len(FLOATS) + len(BYTES):])):
            guest.put(a + offset, value)
        for offset, value in zip(BYTES, fields[len(FLOATS):]):
            uc.mem_write(a + offset, bytes([value]))
        for offset, value in zip(SETTINGS, settings):
            guest.put(its + offset, value)
        for offset in (0x18C, 0x190):
            guest.new_name(its + offset, b"cry" if has["sounds"] else b"")
        for whom, where in ((entity, (x, y)), (self.target, (her_x, her_y))):
            for offset, value in zip((0x70, 0x80, 0x90), (*where, 0)):
                guest.put(whom + offset, value)
        for offset, value in ((0xA4, 0), (0xA8, turned), (0xAC, 0), (0xBC, 3)):
            guest.put(entity + offset, value)
        uc.mem_write(entity + 0x108, b"\0")
        for offset, thing in ((0x12C, self.its_life if has["life"] else 0), (0x148, moves if has["movement"] else 0), (0x158, moves if has["movement"] else 0), (0x15C, self.animations[0] if has["animation"] else 0), (0x160, self.its_model),
                              (0x19C, self.navigation if has["navigation"] else 0), (0x194, self.fx if has["effects"] else 0), (0x140, self.script if has["script"] else 0), (0x190, self.part_of_attack), (0x1A0, self.colliders if has["colliders"] else 0)):
            guest.put(entity + offset, thing)
        guest.put(self.its_model + 0x30, self.held if has["model"] else 0)
        uc.mem_write(self.its_life + 0x51, bytes([2 if has["dead"] else 0]))
        guest.put(self.target + 0x148, self.her_moves if has["her_movement"] else 0)
        uc.mem_write(self.her_moves + 0x81, bytes([has["her_in_air"]]))
        uc.mem_write(moves + 0x81, bytes([has["in_air"]]))
        uc.mem_write(moves + 0x258, bytes(2))
        guest.put(moves + 0x128, 0, 0, 0)
        guest.put(word(moves + 0x144) + 0x30, motion)
        guest.put(self.state + 8, state)
        guest.put(self.navigation + 0x60, self.mode if has["follows"] != 2 else 0)
        guest.put(self.mode + 8, 2 if has["follows"] else 1)
        guest.put(self.mode + 0x64, at)
        guest.put(a + 0xD34, self.handle if has["valve"] else 0)
        guest.put(a + 0xD38, has["valve"], *[self.handle] * has["valve"])
        guest.put(a + 0xDAC, 0)
        guest.put(self.point + 0x38, self.group_handle if has["group"] else 0)
        guest.put(a + 0xE20, 0, 0, 0)
        guest.put(a + 0xCDC, *[bits(0.5)] * 4)
        now["tags"][0].clear()
        now["tags"][0].update(tag for name, tag in (("flies", "Flying"), ("staggers", "Stagger"), ("may_stagger", "Can Be Staggered")) if has[name])
        now.update(target=self.target if has["target"] else 0, starts=has["starts"], random=list(drawn), length=real(length), calls=[], effects={each: [on >> i & 1, 1, 0] for i, each in enumerate(EFFECTS) if each != CORE or has["covers"]},
                   mix={each: tuple(bits(0.1 * i + 0.2) for i in range(4)) for each in MATERIALS}, parts_shown={each: 1 for each in PARTS}, tweak=0)
        guest.put(a + 0xDA0, 0)
        uc.reg_write(S0, delta)
        code = CODE[what][0]
        if what == "sight":
            if has["floors"]:
                guest.put(table := room(8), rows := room(0x1C * (len(given) // 4) + 4), len(given) // 4)
                for i in range(len(given) // 4):
                    guest.put(rows + 0x1C * i, *given[4 * i:4 * i + 4])
                guest.put(a + 0xDA0, table)
            guest.call(code, a)
        elif what == "thaws":
            guest.call(code, a, given[0])
        elif what == "hurt":
            kinds, damage, part = given
            guest.new_name(self.row + 4, b"core" if part == 1 else b"back")
            guest.put(self.row + 0x18, self.body)
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.body if part else 0)
            guest.put(hit + 0x64, kinds)
            guest.call(code, a, hit)
            out.append(f"turned {word(entity + 0xA8):x}")
        elif what == "ended":
            which, flying = given
            at = ATTACKS[which] + a if which != "none" else 0
            for offset in list(ATTACKS.values())[1:]:
                guest.put(a + offset + 0xC, self.attack_settings if flying < 3 else 0)
            uc.mem_write(self.attack_settings + 0x28, bytes([flying % 3]))
            guest.call(code, a, at)
        elif what == "dies":
            says, toward_x, toward_y = given
            hit = room(0x80)
            guest.put(hit + 0x34, toward_x, toward_y)
            guest.put(hit + 0x50, says)
            guest.call(code, a, hit)
        else:
            if what == "begins":
                guest.new_name(self.group + 0xC8, b"Cave" if has["arena"] else b"")
            guest.call(code, a)
            if what == "path":
                out.append(f"may {uc.reg_read(guest.R[0])}")
            elif what in ("renew", "begins"):
                out.append(f"valves {word(a + 0xD38)} {int(word(a + 0xD34) != 0)} own color " + " ".join(f"{each:x}" for each in guest.words(a + 0xCDC, 4)))
        out.append("floats " + " ".join(f"{word(a + each):x}" for each in FLOATS))
        out.append("flags " + " ".join(str(byte(a + each)) for each in BYTES) + " " + " ".join(f"{word(a + each):x}" for each in WHOLE))
        out.append(f"moves {word(self.state + 8)} {byte(moves + 0x81)} " + " ".join(f"{each:x}" for each in guest.words(moves + 0x128, 3)) + f" left {len(now['random'])}")
        out.append("effects " + " ".join("-" if each not in now["effects"] else "{}{}{}".format(*now["effects"][each]) for each in EFFECTS))
        out.append("mix " + " ".join(f"{each:x}" for name in MATERIALS for each in now["mix"][name]) + " parts " + " ".join(str(now["parts_shown"][each]) for each in PARTS) + " calls " + " ".join(now["calls"]))
        done = out[:]
        out.clear()
        return done


def request(rng, what):
    a, u = rng.choice, rng.uniform
    odd = lambda value: float("nan") if rng.random() < 0.03 else value                 # noqa: E731
    delta = a((1 / 60, 1 / 30, 1 / 60, 0))
    some = lambda: odd(a((0, 0, -1, -0.0, delta, f32(delta), u(0, 0.05), u(0, 20), 2, 2.0000002, 1.9999999)))  # noqa: E731
    fields = {**{each: some() for each in FLOATS}, **{each: a((0, 1)) for each in BYTES}, **{each: a((0, 0, 1, 3)) for each in WHOLE}}
    fields[0xCF1], fields[0xD30] = a((0, 0, 1, 2)), rng.randrange(8)
    settings = {each: odd(u(0, 9)) for each in SETTINGS}
    for first in range(0x1CC, 0x1EC, 8):
        settings[first], settings[first + 4] = sorted((u(0, 9), u(0, 9)))
    has = {each: a((0, 1, 1, 1)) for each in HAS}
    has.update(dead=a((0, 0, 0, 1)), flies=a((0, 1)), staggers=a((0, 0, 1)), her_in_air=a((0, 0, 1)), in_air=a((0, 1)), plays_stagger=a((0, 0, 1)), sees=a((0, 1)), valve=a((0, 1)))
    x, y = u(-500, 500), u(-500, 500)
    her_x, her_y = a((x, x + 500, x - 500, x + 499.9, u(-900, 900))), a((y, u(-500, 500)))
    state, motion, at, length, turned = a((1, 2, 3)), u(0, 3), a((0, 0, 0, -1, -0x7FFFFFFF)), u(0, 90), a((0, 1.5707964, -1.5707964, 0.3))
    given = ()
    if what in ("thaws", "dies", "renew", "hurt"):                      # which the original does without looking whether it is there
        has["effects"] = 1
    if what == "sight":
        has["life"] = has["group"] = 1
        floors = []
        for _ in range(a((0, 1, 2, 3))):
            left, high = a((x, her_x, u(-900, 500))), a((y, her_y, u(-900, 300), u(-900, 300), u(-900, 300)))
            floors += (odd(left), odd(high), odd(a((left + u(0, 900), x, her_x))), high)
        given = tuple(bits(each) for each in floors)
    elif what in ("landing", "takeoff"):
        for each in (0xCED, 0xCEE) + ((0xCF1,) if rng.random() < 0.7 else ()):
            fields[each] = a((0, 0, 0, 1)) if each != 0xCF1 else 0
    elif what == "flight":
        for each in (0xCEC, 0xCEF):
            fields[each] = a((0, 0, 0, 0, 1))
        settings[0x1EC] = odd(a((50, fields[0xD10])))
        for each in (0x34, 0xD2C, 0xD28):
            fields[each] = odd(a((0, 2, 2.0000002, 3, 3)))
        fields[0xCCC] = a((0, 1, 1, 1))
        fields[0xCD0] = odd(a((0, -1, 0.3)))
        settings[0x20C] = a((0, 0.5, 0.5, 1))
    elif what == "covers":
        has.update({each: int(rng.random() < 0.93) for each in ("movement", "effects", "life", "navigation", "follows", "covers", "animation")}, dead=int(rng.random() < 0.1))
        if has["navigation"] and has["follows"]:
            has["movement"] = 1
        fields[0xD88] = odd(a((0, 0, delta, -1, u(0, 2), settings[0x2E4])))
        x = 0
        fast = f32(f32(f32(motion) * f32(settings[0x2EC])) * f32(settings[0x2F0]))
        length = a((fast, fast * 1.0000002, fast * 0.9999998, fast * 2, fast * 0.5)) if fast == fast else 1
    elif what == "hurt":
        fields[0xCCC] = a((0, 0, 1))
        fields[0xA74] = a((0, -1, 1))
        fields[0xE10] = odd(a((-1, 0, settings[0x310], u(0, 9), u(0, 20))))
        damage = odd(a((u(1, 9), 5)))
        if rng.random() < 0.7:
            fields[0xE0C] = a((0, 4, u(0, 9)))
            settings[0x30C] = odd(a((f32(f32(fields[0xE0C]) + f32(damage)), u(0, 12))))
        has.update(flies=a((0, 0, 1)), staggers=a((0, 0, 0, 1)))
        given = a((2, 0x402, 0x402, 0x402, 0x400, 4, 8, 0x1000402)), bits(damage), a((0, 1, 1, 1, 2))
    elif what == "ended":
        given = a(("none", "landing", "takeoff", "other", "other", "other", "other")), a((0, 0, 1, 2, 2, 2, 3))
    elif what == "path":
        fields[0xD94] = odd(a((fields[0xD90], 1)))
    elif what == "let_go":
        fields[0xCD0] = odd(a((0, -1, 0.3)))
    elif what == "thaws":
        given = a((0, 1)),
        fields[0xD88] = odd(a((0, settings[0x2E0], u(0, 9))))
    elif what == "begins":
        has["life"] = a((0, 1, 1, 1))
    elif what == "dies":
        says = a((0, 0x20, 0x28, 0x18))
        has["target"] = 1 if not says & 0x20 else has["target"]
        given = says, bits(odd(u(-1, 1))), bits(odd(a((0, u(-1, 1)))))
        settings[0x278] = u(0, 900)
    there = [each if what in ("dies", "covers") else odd(each) for each in (x, y, her_x, her_y)]           # in "dies" the original makes a depth of none out of that, and in "covers" the path of ours starts there
    numbers = [bits(fields[each]) for each in FLOATS] + [fields[each] for each in (*BYTES, *WHOLE)]
    world = (rng.randrange(128), state, *map(bits, there), bits(delta), bits(motion), at & 0xFFFFFFFF, bits(length), bits(turned), rng.randrange(1 << 31), rng.randrange(1 << 31), 0)
    if what == "covers":
        world = world[:2] + (0,) + world[3:]
    return what, numbers, [bits(settings[each]) for each in SETTINGS], sum(has[name] << i for i, name in enumerate(HAS)), world, *given


def flat(line):
    return [each for some in line for each in (some if isinstance(some, (tuple, list)) else (some,))]


def named(line, wanted, got):
    """What differs, by the offset."""
    for theirs, ours in zip(wanted, got):
        if theirs != ours:
            heads = {"floats": FLOATS, "flags": (*BYTES, *WHOLE)}.get(theirs.split()[0], range(99))
            yield ", ".join(f"{head:#x}: {one} ours {two}" for head, one, two in zip(heads, theirs.split()[1:], ours.split()[1:]) if one != two) or f"{theirs} ours {ours}"
    if len(wanted) != len(got):
        yield f"{wanted[:-5]} ours {got[:-5]}"


def main():
    rng = random.Random("gamma_state")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ways = Branches(uc, *((first, first + size) for first, size in CODE.values()))
    count = 0
    for _ in range(60):
        theirs = Original()
        for _ in range(25):
            for what in CODE:
                for _ in range({"changed": 1, "path": 1, "renew": 1, "sight": 5, "covers": 8, "hurt": 8, "flight": 5, "takeoff": 5}.get(what, 2)):
                    line = request(rng, what)
                    print(*(each if isinstance(each, str) else f"{each:x}" for each in flat(line)), file=ours.stdin, flush=True)
                    got = []
                    while (its := ours.stdout.readline()) not in (".\n", ""):
                        got.append(its.rstrip("\n"))
                    wanted = theirs.do(*line)
                    count += 1
                    if wanted != got:
                        has = [name for i, name in enumerate(HAS) if line[3] >> i & 1]
                        raise SystemExit(f"request {count}, {what} {line[5:]} {has} {line[4]}\n  " + "\n  ".join(named(line, wanted, got)) + f"\n  before: " + " ".join(f"{at:x}={value:x}" for at, value in zip((*FLOATS, *BYTES, *WHOLE), line[1])))
    conditions = ways.check(20, NEVER)
    print(f"{count} calls alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
