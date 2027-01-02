#!/usr/bin/env python3
"""The stronger drivel and its bombs of acid, ours (src/game/world/drivel_stronger.h) against the original's: the settings (0x4440A0 with 0x448D24, 0x443D78, 0x443D98), that its AI has the attack (0x3F2D40 with 0x420894),
whether it may begin (0x5C5E08 with 0x5C5F5C and 0x5C5E90, and 0x5E19D4, which `attack_choice` draws), its action (0x5CB040), its begin, steps and end (0x4207CC, 0x4206AC, 0x4203BC, 0x4203B0), the bomb that falls (0x420028),
how many there are and that a cloud is gone (0x5C2AA4, 0x3F2DA4, 0x3BCEE0), what its tree is told (0x3F2DBC), what a blow does to it (0x5CAD0C), whether it goes by its settings' speed (0x5C2AC0), and what a bomb does at a
wall, a block and someone (0x41F844, 0x41F85C, 0x41F6E0 with 0x41F468 and the end of 0x41F874). Places, paths, the ground, settings and what plays are drawn, NaN among the places.

Stood in for: what `drivel_bomb` names; which path its AI chooses (0x5A22F8, which `ai` has); the line down to the ground (0x20B438), which is worked out here, where ours asks its own space; the start of an action (0x1E1FF8) and
whether one goes on (0x19E888); random numbers (0x103580); the effect of a cloud (0x26A488, 0x1C5C40, 0x17FF4C), of which its place and how it is turned are compared, but not that it is on; what scripts hear (0x20F0F0); of a bomb
that bursts what it does to those near it and where that is seen, which `acid_bombs` has. Not in it: a bomb that falls the way that the joint points (0x19DFBC), as there is no model here.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import drivel_bomb  # noqa: E402
from drivel_bomb import NAN, PRESET, attack_choice, bits, byte, drop, guest, now, out, real, room, uc, word  # noqa: E402

AI, SETTINGS, ATTACK, ATTACK_SETTINGS, BOMB, BOMB_SETTINGS, CLOUD = 0x783B0C, 0x783A80, 0x7839F4, 0x783968, 0x793514, 0x793494, 0x78BAE4
BOMB_TABLE, HURT, SHOWN, PLACED, TURNED, UNSEEN = 0x6DDC4C, *(guest.RETURN + 0xB20 + 4 * i for i in range(5))
SP, S0 = attack_choice.attack.SP, attack_choice.S0
found = collections.Counter()
drivel_bomb.SPAT["name"] = "drivelstrongacidbomb"
cloud = {}
x = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)                                          # noqa: E731


def made():
    if guest.said(guest.arg(2)) != "drivelaciddrool":
        return drivel_bomb.made()
    if byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a cloud is made otherwise")
    entity = room(0x1C8)
    guest.put(entity + 0x194, room(0x10))
    cloud.update(entity=entity)
    return entity


def placed():
    if guest.arg(0) == cloud.get("entity"):
        cloud["at"] = guest.words(guest.arg(1), 3)
    else:
        drop["at"] = guest.words(guest.arg(1), 3)
    return 0


def starts():
    if uc.reg_read(S0) != bits(-1):
        raise SystemExit("an action is started with a speed of its own")
    out.append(f"plays '{guest.said(guest.arg(1))}' {guest.arg(2):x} {guest.arg(3)}")
    return 1


def goes_down():
    """The line from ahead of it straight down, to a ground that is level."""
    if guest.arg(1) & 0xFFFF != 9:
        raise SystemExit("the ground is looked for otherwise")
    at_x, at_y, to_x, to_y = (real(each) for each in guest.words(guest.arg(2), 4))
    if at_x != to_x:
        raise SystemExit("not straight down")
    kind, left, right, top = now["ground"]
    now["close"] = min(abs(at_x - left), abs(at_x - right), abs(at_y - top), abs(to_y - top)) < 0.01
    if not kind or not left < at_x < right or not to_y < top < at_y:
        return 0
    listener, stride = guest.arg(3), 0xC
    guest.put(handle := room(12), 0, 1000, collider := room(0x90))
    guest.put(collider + 0x74, shape := room(0x90))
    guest.put(shape, 0x6E7610 if kind == 1 else 0x6E74B8)
    guest.put(shape + 0x44, polygon := room(0x30), 1)
    corners = ((left, top - 50), (left, top), (right, top), (right, top - 50))
    guest.put(polygon, places := room(stride * 4), 4)
    for i, corner in enumerate(corners):
        guest.put(places + stride * i, *(bits(each) for each in corner), 1)
    guest.put(listener + 4, handle, 1, bits(at_x), bits(top), 0)
    return 1


def hears_script():
    out.append(f"hears {guest.text_at(guest.arg(1)).decode()}")
    return 0


def notes(what):
    def its():
        cloud[what] = guest.words(guest.arg(1), 3)
        return 0
    return its


for each, its in {0x1C8540: made, 0x1D73E0: placed, 0x5A22F8: lambda: now["path"], 0x1E1FF8: starts, 0x19E888: lambda: int(guest.said(guest.arg(1)) == now["goes_on"]), 0x20B438: goes_down, 0x103580: lambda: now["random"],
                  0x26A488: lambda: now["effect"], 0x1C5C40: lambda: 0, 0x17FF4C: lambda: 0, 0x20F0F0: hears_script, 0x32553C: lambda: 0, 0x3BCF58: lambda: 0, 0x2E3454: lambda: 0,
                  HURT: lambda: 1, SHOWN: lambda: 0, PLACED: notes("effect at"), TURNED: notes("turned"), UNSEEN: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in {**drivel_bomb.gullugg_dive.NAMES, 0x70815C: b"DC_Shot", 0x708F44: b"Use DC_Shot Orientation", 0x70891C: b"MOVEMENT", 0x726C8C: b"attackacidbombingflying", 0x727020: b"fTurnDistance"}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x1f")
        guest.put(0x752838, 0, bits(1))                     # upward, which is made as the game starts
        guest.put(0x76F260, room(0x70))
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x4440A0, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        guest.call(0x443D78, its)
        self.its_attack, self.bomb = its + 0x134, self.ai + 0x8E4
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        for register, value in ((guest.R[0], self.ai), (guest.R[1], 1), (guest.R[2], 0), (guest.R[3], word(self.ai))):
            uc.reg_write(register, value)
        uc.emu_start(0x3F2CE0, 0x3F2CEC)                    # its own two fields, as it is made
        self.made = guest.words(self.ai + 0x8DC, 1)[0], byte(self.ai + 0x8E0)
        guest.call(0x4208CC, self.bomb)
        guest.put(self.bomb + 8, self.entity)
        now["is"] = {self.its_attack: (ATTACK_SETTINGS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (0x7915EC,), self.her_moves: (attack_choice.SAMUS, 0x7915EC), its: (SETTINGS,)}
        now.update(path=0, goes_on="", random=0, effect=0, ground=(0, 0, 0, 0), close=False)
        guest.call(0x443D98, its)
        guest.call(0x3F2D40, self.ai, its, 0)
        # What a bomb is: its movement with a table of its own, in which what `acid_bombs` has is stood in for.
        self.flies, self.its_flight, self.its_entity, self.shooter = room(0x35C), room(0x7C), room(0x1C8), room(12)
        guest.put(table := room(0x180), *guest.words(BOMB_TABLE, 0x50))
        guest.put(table + 0xFC, HURT)
        guest.put(table + 0x124, SHOWN)
        guest.call(0x448B2C, 0)
        self.its_flight = uc.reg_read(guest.R[0])
        guest.put(self.flies, table, 0, self.its_entity)
        guest.put(self.flies + 0x28, self.its_flight)
        guest.call(0x41FF94, self.flies, self.its_flight, 0)
        guest.put(self.its_entity + 0x140, self.its_entity)
        guest.put(effect := room(4), effects := room(0x50))
        for offset, stub in ((8, PLACED), (0xC, TURNED), (0x44, UNSEEN)):
            guest.put(effects + offset, stub)
        now["effect"] = effect
        self.life, self.other = room(0xD0), room(0x1C8)
        guest.put(word(0x5A99A0), room(0xD00))              # nothing keeps all from being hurt
        guest.put(0x76F314, game := room(0x400))
        guest.put(game + 0x318, room(0x4E0))      # a level without shapes, so that nobody is near where one bursts

    def begun(self):
        its, ai, bomb = self.its_attack, self.ai, self.bomb
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + x(word(its + at) for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C)),
                "preset " + x(word(preset + at) for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == bomb)} {int(word(bomb + 0xC) == its)} {int(word(bomb + 0x2C) == its)} ai {byte(self.settings + 0x99)} {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)}",
                f"bomb {x(guest.words(its + 0x8C, 3))} '{guest.said(its + 0x98)}' {x(guest.words(its + 0x9C, 3))} '{guest.said(its + 0xA8)}' drools {x(guest.words(self.settings + 0x124, 3))}",
                f"flight '{guest.said(self.its_flight + 0x74)}' '{guest.said(self.its_flight + 0x78)}' {byte(self.its_flight + 0x30)} made with {self.made[0]} {self.made[1]}"]

    def state(self):
        bomb = self.bomb
        knows = byte(bomb + 0x24)
        out.append(f"attack {x(guest.words(bomb + 0x10, 2))} reach {x(guest.words(bomb + 0x18, 3))} {knows} {word(bomb + 0x28):x} drools {word(self.ai + 0x8DC):x} {byte(self.ai + 0x8E0)}")

    def meets(self, at, where):
        """A touch with what it says of itself, as the last argument of what is hit."""
        guest.put(touch := room(0x38), 0, 0xFFFFFFFF, *where[:3], 0, 0, 0, *where[3:6], 0, where[6])
        guest.put(guest.STACK_TOP - 64, touch)
        cloud.clear()

    def left(self):
        if cloud:
            maker = word(cloud["entity"] + 0xF0)
            out.append(f"cloud {x(cloud['at'])} its {int(maker == self.entity)} seen at {x(cloud['effect at'])} turned {x(cloud['turned'])}")
        else:
            out.append("no cloud")
        out.append(f"drools {word(self.ai + 0x8DC):x} {byte(self.ai + 0x8E0)}")

    def do(self, what, *given):
        ai, entity, moves, hers, bomb = self.ai, self.entity, self.moves, self.hers, self.bomb
        now["close"] = False
        if what == "around":
            how, frozen, struck, *numbers = given
            here, there, offset, joint_at, look = (numbers[i:i + 3] for i in range(0, 15, 3))
            now["tags"][0].clear()
            now["tags"][0].update(["Flying"] * (how & 1))
            now["target"], now["on_screen"], now["inside"] = hers, how >> 1 & 1, how >> 2 & 1
            now["joint"] = joint_at if how & 8 else ()
            now["goes_on"] = "attackacidbombingflying" if how & 64 else ""
            for offset_of, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x15C, self.animations[0]), (0x160, room(0x100)), (0x60, scene := room(0x4E0))):
                guest.put(entity + offset_of, thing)
            guest.put(scene + 0x4D8, room(4))
            guest.put(entity + 0x1B4, part := room(0x80))
            uc.mem_write(part + 0x44, bytes([frozen]))
            guest.put(self.settings + 0xC0, struck)
            its = self.its_attack
            guest.put(its + 0x88, *numbers[15:19])          # it flies first within so far, above for so long, from an edge, ahead
            guest.put(its + 0x9C, *offset)
            guest.put(moves + 0x48, *look)
            guest.put(ai + 0x7F4, bits(5))                  # it is on the screen for so long
            uc.mem_write(ai + 0x2E, bytes([how >> 4 & 1]))
            guest.put(ai + 0x2C8, bits(10 if how & 32 else 1))
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(1))
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
        elif what == "goes":                                # to there, and she there
            for whose, at in ((entity, given[:2]), (hers, given[2:4])):
                guest.put(whose + 0x70, at[0])
                guest.put(whose + 0x80, at[1])
            now["goes_on"] = "attackacidbombingflying" if given[4] else ""
        elif what == "path":
            now["path"] = 0
            if given[0]:
                now["path"] = path = room(0x30)
                guest.put(path, 0x6CBC00)
                guest.put(path + 0x18, first := room(0x3C), 1)
                guest.put(first, 0x6CD4C8, places := room(0x10 * given[0] + 4), given[0])
                uc.mem_write(first + 0x1C, b"\1")
                for i in range(given[0]):
                    guest.put(places + 0x10 * i, 0x6CDE9C, *given[1 + 2 * i:3 + 2 * i], 0)
        elif what == "ground":
            now["ground"] = (given[0], *(real(each) for each in given[1:]))
        elif what == "drools":                              # how many it has, may have and how far from one to the next
            guest.put(ai + 0x8DC, given[0])
            uc.mem_write(ai + 0x8E0, bytes([given[1]]))
            guest.put(self.settings + 0x124, *given[2:5])
        elif what == "may":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            guest.call(0x5C5E08, bomb, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x5CAD0C, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
            guest.call(0x5C2AC0, ai)
            out.append(f"goes {uc.reg_read(guest.R[0])}")
            guest.call(0x5CB040, self.its_attack, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "begins":
            now["random"] = given[0]
            guest.call(0x4207CC, bomb)
            self.state()
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x4206AC, bomb)
            self.state()
        elif what == "ends":
            guest.call(0x4203B0, bomb)
            self.state()
        elif what == "falls":
            now["random"] = given[0]
            drop.clear()
            guest.call(0x420028, bomb)
            out.clear()                                     # what `attack` says of a turn
            if drop:
                out.append(f"drop {x(drop['at'])} angles {x(drop['angles'])} way {x(guest.words(drop['moves'] + 0x30, 3))} its {int(drop['shooter'][0] == word(entity))} gone {drop['gone']}")
            else:
                out.append("nothing")
            self.state()
        elif what == "tree":
            guest.put(self.settings + 0x130, given[0])
            guest.call(0x3F2DBC, ai)
            guest.put(section := room(4), guest.hash_of(b"Params"))
            guest.call(0x1C5428, ai + 0x238, section)
            its = uc.reg_read(guest.R[0])
            names = [word(word(its + 4) + 12 * i) for i in range(word(its + 8))]
            i = names.index(guest.hash_of(b"fTurnDistance"))
            guest.call(0x1D1240, its + 0x34, word(word(its + 4) + 12 * i + 4), 0)
            guest.call(0x1D1230, its + 0x34, at := room(4), 4)
            out.append(f"tree {word(at):x}")
        elif what in ("wall", "block", "someone"):
            how, *where = given                             # someone, bits: who shot it, its target, has no life, can't be hurt; the shooter has no AI
            guest.put(self.shooter, 0, 1000, entity)
            guest.put(self.flies + 0x178, self.shooter)
            guest.put(entity + 0x16C, 0 if how & 16 else ai)
            whom = entity if how & 1 else hers if how & 2 else self.other
            uc.mem_write(self.life + 0x48, bytes([how >> 3 & 1]))
            guest.put(whom + 0x12C, 0 if how & 4 else self.life)
            self.meets(None, where)
            touch = word(guest.STACK_TOP - 64)
            if what == "wall":
                guest.call(0x41F844, self.flies, 0, 0, touch)
            elif what == "block":
                guest.call(0x41F85C, self.flies, 0, 0, 0)
            else:
                guest.call(0x41F6E0, self.flies, whom, 0, 0)
            ends = uc.reg_read(guest.R[0]) & 0xFF
            guest.put(whom + 0x12C, 0)
            guest.put(entity + 0x16C, ai)
            out.append(f"ends {ends}")
            self.left()
        elif what == "gone":                                # a cloud of this one, or of nobody
            guest.put(part := room(0x20C), 0, 0, its := room(0x1C8))
            guest.put(its + 0xF0, entity if given[0] else 0)
            now["is"][entity] = Any()
            guest.call(0x3BCEE0, part)
            del now["is"][entity]
            out.append(f"drools {word(ai + 0x8DC):x} {byte(ai + 0x8E0)}")
        done = out[:]
        out.clear()
        return done


class Any:
    def __contains__(self, _):
        return True


def main():
    rng = random.Random("drivel_stronger")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield "tree", bits(a((300, 300, 0, 120.5)))
        for _ in range(12):
            middle, high = (u(-3000, 3000), u(-500, 500)), u(-20, 20)
            half = a((900, 500, 200))
            path = [(middle[0] - half, middle[1]), *([(middle[0] + u(-half, half), middle[1] + high)] * a((0, 1))), (middle[0] + half, middle[1] + u(-20, 20))]
            if rng.random() < 0.5:
                path.reverse()
            yield "path", 0 if rng.random() < 0.05 else len(path), *(bits(each) for at in path for each in at)
            ahead, edge = a((68, 68, 0, 30)), a((65, 65, 120, 0))
            here = middle[0] + u(-half, half), middle[1]
            there = middle[0] + a((u(-half, half), u(-half, half), -half, half, u(-2000, 2000))), middle[1] + a((-300, -300, -300, u(-50, 50), 200))
            how = (rng.random() < 0.9) | 2 * (rng.random() < 0.9) | 4 * (rng.random() < 0.3) | 8 * (rng.random() < 0.8) | 16 * (rng.random() < 0.9) | 32 * (rng.random() < 0.9) | 64 * (rng.random() < 0.7)
            its = [bits(each) for each in (*here, 0, *there, 0, *(a((0, 0, u(-30, 30))) for _ in range(3)), here[0] + u(-40, 40), here[1] + u(-40, 40), a((0, 5)), *a(((1, 0, 0), (-1, 0, 0), (0.6, -0.8, 0))),
                                           a((0, 0, 300)), a((2, 2, 0.1)), edge, ahead)]
            if rng.random() < 0.06:
                its[a((0, 1, 3, 4))] = NAN
            whole = NAN not in its
            yield "around", how, a((0, 0, 0, 1, 2)), a((0, 1, 2)), *its
            yield "drools", a((0, 0, 1, 2, 4, 5)), rng.random() < 0.2, a((5, 5, 1, 2)), *(bits(each) for each in a(((250, 300), (250, 300), (0, 0), (400, 100))))
            yield "may", bits(a((200, 999, 1999, 2001)))
            if not whole:
                continue
            yield "begins", rng.randrange(1 << 31)
            for _ in range(rng.randrange(2, 14)):
                fly = here = here[0] + a((-25, 25, 25, 0, 120)), here[1] + a((0, 0, 3))
                there = there if rng.random() < 0.8 else (middle[0] + u(-1.3 * half, 1.3 * half), middle[1] + a((-300, -300, 60)))
                yield "goes", *(bits(each) for each in (*fly, *there)), rng.random() < 0.8
                ground = here[0] + a((u(-150, 150), u(-500, 500))), here[1] - a((300, 1000, 1790, 2000))
                yield "ground", a((0, 1, 1, 1, 1, 1, 2)), bits(ground[0]), bits(ground[0] + a((150, 400, 900))), bits(ground[1])
                yield "step", bits(a((1 / 30, 1 / 60, 0.2)))
                if rng.random() < 0.4:
                    yield "falls", rng.randrange(1 << 31)
                if rng.random() < 0.3:
                    turn = a(((0, 1), (0, 1), (0.6, 0.8), (-0.8, 0.6), (0.9, 0.3), (1, 0), (0, -1), (u(-1, 1), 0.5), (0.1, NAN)))
                    where = [bits(each) for each in (*here, a((0, -5)))] + [each if each == NAN else bits(each) for each in (*turn, 0)] + [a((0x18, 0x18, 0x18, 8))]
                    what = a(("wall", "wall", "block", "someone", "someone", "someone"))
                    yield what, a((0, 0, 0, 1, 2, 2, 2, 4, 6, 8, 10, 12) if what == "someone" else (0, 0, 0, 0, 0, 16)), *where
                if rng.random() < 0.3:
                    yield "gone", rng.random() < 0.9
                if rng.random() < 0.2:
                    yield "may", bits(200)
            if rng.random() < 0.5:
                yield ("ends",)

    count = near = 0
    for _ in range(80):
        theirs = Original()
        got, wanted = send("new"), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted = theirs.do(*line)
            if line[0] == "falls":                          # a wall in the middle of the way that the original asked for, or none
                asked = [real(each) for each in drop.get("asked", ())]
                line = (*line, now["inside"], *(bits((asked[i] + asked[i + 3]) / 2 if asked else 0) for i in (0, 1)))
            got = send(*line)
            count += 1
            if now["close"]:                                # a line right at the end of the ground
                near += 1
                break
            found.update([line[0], *(each if len(each) < 12 or each.startswith(("plays", "action", "hears", "no cloud")) else each.split()[0] for each in wanted)])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "struck 0", "struck 1", "struck 2", "goes 0", "goes 1", "nothing", "drop", "cloud", "no cloud", "ends 0", "ends 1", "hears OnFloorDestroy", "hears OnDestroy", "action 'attackacidbombing'",
                 "action 'attackacidbombingflying'", "plays 'relax' 2 0", "plays 'attackacidbombing' 0 0", "gone"):
        if found[case] < 30:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['may 1']} of {found['may']} times the attack may begin; in {found['step']} steps it lets go of her {found['plays ' + repr('relax') + ' 2 0']} times and swings "
          f"{found['plays ' + repr('attackacidbombing') + ' 0 0']} times; {found['drop']} bombs fall, and of {found['wall'] + found['block'] + found['someone']} that meet something {found['cloud']} leave a cloud; {near} times the ground ended too near")


if __name__ == "__main__":
    main()
