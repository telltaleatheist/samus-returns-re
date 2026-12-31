#!/usr/bin/env python3
"""One of Area 10's Metroids, ours (src/game/world/larva_ai.h, ai_steering.h and src/game/behavior/larva_behaviors.h) against the original's: how it steers along a path (0x445EF8, 0x445BF4, 0x445438, 0x445F28,
0x444CDC, 0x444E2C, 0x4456B8, 0x5CDD30), the nodes of its tree (0x2868FC, 0x285B9C, 0x2855EC, 0x285FC8, 0x287278, 0x285124, 0x285A08, 0x284D30, 0x28547C, 0x2865D8, 0x296680, 0x297DE8, 0x291074), its AI's step (0x36A338), and what comes of a hit
(0x36A4BC, 0x36A60C, 0x5C53B8, 0x5C53C8, 0x5C5404, 0x3F36DC). Trees of these nodes are read from drawn files and run by the original's own code, as `ai` has it, with ways through drawn polygons. The rock and the
circles that it keeps off, orders, actions, places and times are drawn, and between two steps it goes about where its navigation wants it. What its parts and its nodes keep is compared after each call, bit by bit.

Stood in for: what `crawl` names; what its circle touches (0x1BD84C) and whether a line is free (0x20B438), for which ours is asked, so that both are told of the same; that its circle is found (0x19DEA4), which actions
play (0x19E888, 0x1BECA4), her joint (0x5BC420), its point's shape (0x25B574), the minimap, the blackboard's section, the radar (0x1AE614, 0x1ED424, 0x1A4D30) and the doors (0x3A4164: `boss_checkpoints` has them).
The number of the damage is asked of ours too (0x3D2264). How she goes about as the ball is drawn, and that it lets go or ends its flight (0x3431A4) is stood in for. What is kept of her while one holds her is drawn; the blackboard is locked, so she was never held before, and she has no part for her movement: `held_player` has what
comes of that (0x253C50, 0x1437CC, 0x59FF8C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crawl  # noqa: E402
from crawl import S0, ai, bits, byte, found, guest, nan, node, real, room, said, uc, word  # noqa: E402

f = lambda at, *all: [f"{word(at + each):x}" for each in all]                   # noqa: E731
CIRCLE, POLYGONS, TOUCHES, LARVA, LARVA_SETTINGS = 0x6E74E0, 0x6E7610, 0x6E7638, 0x787ED0, 0x787DDC
HURT = 0x2C0F40                               # a function of a life part; here in the place of the one that hurts her
WAY = 0x3C                                    # in the node that follows: its way


def follows(at, b, text):
    way = [f"{each:x}" for i in range(word(at + WAY + 0xC)) for each in guest.words(at + WAY + 0x18 + 0x18 * i, 2)]
    return [text(at + 0x1C), text(word(at + 0x103C)), *b(0x1070), text(word(at + 0x1074)), *b(0xF9C), *(f"{guest.words(at + 0xFB4, 1)[0] >> each & 0xFFFF:x}" for each in (0, 16)),
            *f(at, 0x18, 0x34, 0x38, 0xF8C, 0xF90, 0xF94, 0xF98, 0x1034, 0x1040, 0x1044, 0x1050, 0x1058, 0x106C, 0x1048, 0x104C, 0x1054, 0x1038, 0x105C, 0x1064, 0x1068), "way", *way]


KINDS = {
    "CFollowTargetAction": (0x6E1C74, 0x77D470, "CGotoAction", 0x285438, 0x286108, follows),
    "CCanMetroidAttackCondition": (0x6E3124, 0x77F654, "CBaseCondition", 0x296588, 0x2965EC, lambda at, b, text: [*f(at, 0x1C), text(word(at + 0x20))]),
    "CForceRelaxWhenTargetIsClose": (0x6E3398, 0x77E6C0, "CBaseAction", 0x297DA8, 0x297EE8, lambda *_: []),
    "CHasAttackOrderCondition": (0x6E2BF8, 0x77EE2C, "CBaseCondition", 0x291030, 0x291070, lambda *_: []),
}
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
ai.NAMES.update({0x707C44: "entity_", 0x707C30: "_discovered", 0x708BE8: "run", 0x708BF8: "runinit", 0x708230: "", 0x708BF4: "runend", 0x7087D8: "LIFE", 0x7085F0: "impact", 0x708348: "frozen", 0x7087D0: "leftpush", 0x708BE4: "rightpush", 0x708B78: "relax", 0x708164: "death", 0x7181AC: "Stunned", 0x733C38: "leftpushshort", 0x733C34: "rightpushshort", 0x707D38: "Absorb", 0x707D34: "absorb", 0x707D3C: "absorbwithoutbone", 0x708AAC: "PLAYER", 0x758AA0: "PlayerHasBeenAbsorbedPreviously", 0x758AA4: "larvapanic", 0x708DE4: "SteeringRepulsion", 0x70855C: "Ignore Follow Path"})
ours = None


def send(*line):
    print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
    answer = []
    while (its := ours.stdout.readline()) not in (".\n", ""):
        answer.append(its.rstrip("\n"))
    return answer


def touches():
    """The listener that it is told keeps ten of them."""
    listener = word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if word(listener) != TOUCHES or word(listener + 4):
        raise SystemExit("another listener is told")
    met = [[int(each, 16) for each in line.split()] for line in send("circle", guest.arg(1))]
    guest.put(listener + 4, len(met))
    for i, (which, edge, *contact, says) in enumerate(met):
        found["keeps off the rock" if which == 0 else "meets its own" if which == 2 else "keeps off another"] += 1
        found["with a normal"] += says >> 4 & 1
        guest.put(listener + 8 + 0x38 * i, ai.theirs.handles[which], edge)
        guest.put(listener + 0x10 + 0x38 * i, *contact[:3])
        guest.put(listener + 0x28 + 0x38 * i, *contact[3:])
        guest.put(listener + 0x38 + 0x38 * i, says)
    return int(bool(met))


def crosses():
    its = int(send("line", guest.arg(1), *guest.words(guest.arg(2), 4))[0])
    found["a wall is between" if its else "nothing is between"] += 1
    return its


def section_of_game(*_):
    if guest.arg(0) == guest.GAME + 0x4A8:
        uc.reg_write(guest.R[0], 0)
        uc.reg_write(guest.arm.UC_ARM_REG_PC, uc.reg_read(guest.arm.UC_ARM_REG_LR))


def c_text(at):
    return bytes(uc.mem_read(at, 64)).split(b"\0")[0].decode()


def damage():
    uc.reg_write(S0, int(send("damage", c_text(guest.arg(0)))[0], 16))
    return 0


def hurt():
    hit = guest.arg(1)
    if guest.arg(0) != ai.theirs.her_life:
        raise SystemExit("another one is hurt")
    said.append(" ".join(("hurt", *f(hit, 0x64, 4), f"'{guest.said(hit + 0x68)}'", str(byte(hit + 0xE)), "by", str(int(word(hit + 8) == ai.theirs.entity)), str(int(word(hit + 0x20) != 0)), "edge", *f(hit, 0x24), "at",
                          *f(hit, *range(0x28, 0x4C, 4)), *f(hit, 0x50))))
    return 0


plays = lambda: int("Plays_" + guest.said(guest.arg(1)) in ai.now["tags"])       # noqa: E731
BALL = room(0x500)
others = random.Random("how she goes about")


def lets_go():
    """The ball no longer flies or holds on."""
    found[f"takes hold of a ball, way {byte(BALL + 0x284)}"] += 1
    uc.mem_write(BALL + 0x284, b"\1")
    return 0


STANDS = {
    0x1BD84C: touches, 0x20B438: crosses, 0x19DEA4: lambda: ai.theirs.colliders[1] if guest.said(guest.arg(1)) == "SteeringRepulsion" else 0, 0x19E888: plays, 0x1BECA4: plays, 0x5BC420: lambda: int("Has_Joint" in ai.now["tags"]),
    0x25B574: lambda: int(word(ai.theirs.ai + 0x814) != 0 and ai.now["player"] != 0 and not ai.now["outside"]), 0x1AE614: lambda: 0, 0x1ED424: lambda: 0, 0x1A4D30: lambda: 0, 0x3A4164: lambda: 0, 0x3D2264: damage, 0x1E9878: lambda: word(guest.arg(0) + 0x12C), HURT: hurt,
    0x1EB828: lambda: int(guest.arg(0) == ai.theirs.movement or guest.arg(0) == ai.theirs.ai and guest.arg(1) == LARVA or guest.arg(0) == ai.theirs.life), 0x2C1148: lambda: 0, 0x3431A4: lets_go,
}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_add(guest.UC_HOOK_CODE, section_of_game, begin=0x1C5428, end=0x1C5428)


class Paths(dict):
    """The level's by their names, and that of the node, which has none."""
    def __missing__(self, at):
        if word(at - WAY) != KINDS["CFollowTargetAction"][0]:
            raise SystemExit(f"it follows an unknown path at {at:x}")
        return ""


class Original(crawl.Original):
    def new(self, *given):
        after_her = word(guest.GAME + 0x148)
        super().new(*given)
        guest.put(guest.GAME + 0x148, after_her)
        self.paths = {0: "none"}
        ai.now["outside"] = 0
        uc.mem_write(self.settings + 0x99, b"\1")
        guest.put(self.ai + 0x8D8, self.settings)
        guest.put(self.life + 0x30, handle := room(12))
        guest.put(handle, 0, 1000, room(0x80))
        guest.put(self.entity + 0x1B4, frozen := room(0x100))
        self.frozen, self.kind = frozen, room(0x100)
        guest.put(self.entity + 0x5C, self.kind)
        guest.put(self.entity + 0x11C, bits(1.0))
        guest.put(self.hers + 0x160, self.model)
        self.its_life = self.life = room(0x100)
        guest.put(self.life + 8, self.entity)
        guest.put(self.life + 0x30, handle)
        guest.put(self.entity + 0x12C, self.life)
        guest.put(self.her_life, table := room(0x100))
        guest.put(table + 0x8C, HURT)
        self.keep_held(0, 0, 0, bits(-1.0), 0)
        guest.put(0x787DFC + 0x38, *map(bits, (3, 0.3, 1.7, 5)))
        guest.put(0x76F2C4, 0)                    # what does the tests, made once: its memory was taken back
        self.part, self.colliders, self.handles = room(0x60), [], []
        guest.put(self.entity + 0x1A0, self.part)
        for i in range(5):
            self.colliders.append(its := room(0x90))
            self.handles.append(handle := room(12))
            guest.put(handle, 0, 1000, its)
            for at in (its + 0x34, shape := room(0x90)):
                for row in range(4):
                    guest.put(at + (4 if at == shape else 0) + 0x14 * row, bits(1.0))
            guest.put(shape, CIRCLE if i else POLYGONS)
            guest.put(its + 0x74, shape)
            guest.put(its + 8, self.part if i in (1, 2) else 0)

    def keep_held(self, who, free, panics, since, drained):
        guest.put(guest.GAME + 0x130, (0, self.entity, self.hers)[who], free)
        uc.mem_write(guest.GAME + 0x138, bytes([panics]))
        guest.put(guest.GAME + 0x140, since)
        uc.mem_write(guest.GAME + 0x144, bytes([drained]))

    def put_circle(self, which, x, y):
        guest.put(self.colliders[which] + 0x40, x)
        guest.put(self.colliders[which] + 0x50, y)

    def do(self, what, *given):
        if what == "there":
            self.paths = Paths(self.paths)
        if what not in ("cave", "ball", "larva", "held", "repels", "met", "step"):
            return super().do(what, *given)
        said.clear()
        if what == "cave":
            count, rest = given[0], given[1 + 2 * given[0]:]
            guest.put(corners := room(12 * count), *(each for i in range(count) for each in (*given[1 + 2 * i:3 + 2 * i], 0)))
            guest.put(polygon := room(0x30), corners, count, count)
            uc.mem_write(polygon + 0x1C, b"\1\1")
            guest.put(word(self.colliders[0] + 0x74) + 0x44, polygon, 1, 1)
            for i in range(4):
                x, y, radius = rest[3 * i:3 * i + 3]
                self.put_circle(1 + i, x, y)
                guest.put(word(self.colliders[1 + i] + 0x74) + 0x4C, radius)
        elif what == "held":
            *kept, time, bombed = given
            self.keep_held(*kept)
            guest.put(guest.GAME + 0x148, 0)
            guest.put(guest.GAME + 0x1860, time)
            uc.mem_write(self.life + 0xF4, bytes([bombed]))
        elif what == "ball":                                         # how she goes about as the ball; 0: she isn't
            guest.put(self.hers + 0x154, BALL if given[0] else 0)
            uc.mem_write(BALL + 0x284, bytes(given))
        elif what == "larva":
            ice, factor, layers, ai.now["outside"], count = given
            uc.mem_write(self.frozen + 0x44, bytes([ice]))
            guest.put(self.kind + 0xE8, factor)
            uc.mem_write(self.movement + 0x1C6, struct.pack("<H", layers))
            guest.put(guest.GAME + 0x148, count)
            self.put_circle(1, word(self.entity + 0x70), word(self.entity + 0x80))
        elif what == "repels":
            every, name, has_path, typed, kind, *its = given
            guest.call(0x4460F0, order := room(0xE0))
            guest.put(order + 0x2C, self.by_name[name] if has_path else 0, has_path, kind, typed)
            for at in (0x14, 0x3C, 0x4C, 0x88, 0x90, 0x95, 0x97, 0x99, 0x9C, 0xA4, 0xA9, 0xAC, 0xB0, 0xB5, 0xB7, 0xBC, 0xC4, 0xC9):
                is_there, value, *its = its
                size = 2 if at == 0xAC else 1 if at in (0x95, 0x97, 0x99, 0xA9, 0xB5, 0xB7, 0xC9) else 4
                uc.mem_write(order + at, value.to_bytes(4, "little")[:size] + bytes([is_there]))
            guest.call(0x1E2360, self.navigation, order, every)
        elif what == "met":
            kinds, damage, since, shut = given
            guest.put(hit := room(0x80), 0, damage)
            guest.put(hit + 0x64, kinds)
            guest.put(self.ai + 0x2C8, since)
            uc.mem_write(self.ai + 0x8F9, bytes([shut]))
            answers = []
            for at, *asked in ((0x5C53B8, self.settings, self.entity, hit), (0x5C5404, self.settings, self.entity, hit), (0x5C53C8, self.settings, self.entity), (0x3F36DC, self.its_life, 0, kinds, 0)):
                guest.call(at, *asked)
                answers.append(uc.reg_read(guest.R[0]))
            said.append("ignores {} asks {} struck {} passes {}".format(*answers))
            guest.call(0x36A4BC, self.ai, hit)
            said.append(f"answers {uc.reg_read(guest.R[0])} {word(hit + 4):x}")
        else:
            uc.reg_write(S0, given[0])
            guest.call(0x36A338, self.ai)
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())

    def goes(self):
        lines = list(super().goes())
        mode = word(self.navigation + 0x60)
        if mode and word(mode + 8) == 4:
            back = []
            for below in (-0.9, 0.0, 0.3, 1.0):
                uc.reg_write(S0, bits(below))
                guest.call(0x444CDC, mode)
                back.append(str(uc.reg_read(guest.R[0]) & 0xFF))
            found["turns back"] += back[2] == "1"
            lines[-1] += " " + " ".join(("steers", *f(mode, 0x1170, 0x1174, 0x1178, 0x117C), "back", *back))
        yield from lines
        a = self.ai
        yield f"ball {byte(BALL + 0x284) if word(self.hers + 0x154) else 0}"
        yield " ".join(("larva", *(str(byte(a + at)) for at in (0x8F9, 0x8FA, 0x8FB)), str(ai.signed(guest.GAME + 0x148)), "drifts", *f(self.entity, 0x11C), "moves", *f(self.movement, 0x90, 0x9C)))
        who, free = guest.words(guest.GAME + 0x130, 2)
        yield f"held {0 if not who else 1 if who == self.entity else 2} {free:x} {byte(guest.GAME + 0x138)} {word(guest.GAME + 0x140):x} {byte(guest.GAME + 0x144)}"


def some_tree(rng):
    a = rng.choice
    some = lambda *all: [each for each in all if rng.random() < 0.6]                # noqa: E731
    follow = node("CFollowTargetAction", some(("sBoneToAttach", a(("DC_Grab", ""))), ("fSpeedMultiplierWhenFollow", a((2.5, 1.0))), ("fAcelerationWhenFollow", a((4.5, 20.0))), ("fVerticalTargetOffset", a((0.0, 30.0))),
                                              ("fVerticalOffsetWhenNoBone", a((17.0, 500.0))), ("fTimeToImproveWhenInFrustum", a((0.2, 1.0))), ("fSpeedMultiplierWhenSucking", 250.0), ("bShouldStartWithoutPreparation", a((0, 1))),
                                              ("sShouldStartWithoutPreparation", a(("bYes", "bMissing"))), ("fTimeToChangePath", 3.0), ("sDamageID", a(("other", "fDamageMetroidDefault"))), ("fTimeToApplyDamage", 0.1), ("fTimeIgnoringBombs", 2.0)))
    attack = node("CCanMetroidAttackCondition", some(("bNegate", a((0, 0, 1))), ("fTimeInFrustum", a((0.4, 0.05))), ("sTimeInFrustum", a(("fLeft", "fNowhere")))))
    relax, has = node("CForceRelaxWhenTargetIsClose", []), node("CHasAttackOrderCondition", some(("bNegate", 1)))
    wait = node("CWaitAction", [("fTime", a((0.05, 0.5)))])
    its = a((lambda: follow, lambda: follow, lambda: node("CParallel", [], follow, wait), lambda: node("CSelector", [], node("CParallel", [], attack, follow), relax),
             lambda: node("CSequence", [], attack, node("CParallel", [], has, relax, wait)), lambda: node("CParallel", [], attack, relax, follow)))()
    return b"BTRE" + struct.pack("<II", 1, 2) + b"fLeft\0" + ai.in_file("f", 0.05) + b"bYes\0" + bytes([a((0, 1))]) + node("CRepeat", [("bWait", 1)], its)


def an_order(rng, paths, every):
    a = rng.choice
    given = lambda *all: (int(rng.random() < (0.9 if every else 0.3)), a(all))       # noqa: E731
    r = lambda *all: given(*map(bits, all))                                         # noqa: E731
    path = a(paths)                                                                 # to and fro and round only on the long one: on one that stays near the original never ends
    kind = given(*((1, 2, 3) if path == paths[-1] else (1,))) if every else (0, 0)
    return ("repels", every, path, int(every and rng.random() < 0.97), *kind, *r(0, 0.5, 2.5, 6), *r(5, 20, 50), *r(0.5, 4.5, 60), *r(1, 3), *r(0.3, -0.5, 0.9), *given(0, 1), *given(0, 0, 1), *given(0, 1, 1),
            *r(0, 400, 40000), *r(0.5, 2), *given(0, 1, 1), *given(0x80, 0xA0, 0x09), *r(1, 30), *given(0, 1), *given(0, 1), *r(0.5, 3), *r(400, 40000), *given(0, 0, 0, 1))


def requests(rng):
    a, u = rng.choice, rng.uniform
    by_order = rng.random() < 0.4
    tree = b"BTRE" + struct.pack("<II", 1, 0) + node("CRepeat", [("bWait", 1)], node("CWaitAction", [("fTime", 100.0)])) if by_order else some_tree(rng)
    yield "new", 1, a((0, 1)), 1, 1, bits(a((60, 300))), tree
    yield from (("start",), ("pre_begin_play",), ("nav_begins",), ("came",))
    paths, sent = ("PATH_a", "PATH_b", "PATH_c"), []
    for each in paths:
        count, wide = a((2, 2, 2, 3, 4, 5)), a((100, 400))
        places = [(u(-wide, wide), u(-wide, wide)) for _ in range(count)]
        if each == paths[-1]:
            places[:2] = (-250, u(-200, 200)), (250, u(-200, 200))
        sent += (each, 1, count, *(bits(value) for x, y in places for value in (x, y, 0)))
    yield ("level", 1, rng.getrandbits(31), 1, len(paths), *sent)
    ways = ai.some_ways(rng)
    yield (*ways[:3], 1, *ways[4:])
    at, there = [u(-300, 300), u(-300, 300)], [u(-300, 300), u(-300, 300)]
    middle, corners = (u(-300, 300), u(-300, 300)), a((3, 4, 5))
    size = u(30, 150)
    rock = [bits(middle[i] + size * (math.sin, math.cos)[i](2 * math.pi * corner / corners)) for corner in range(corners) for i in (0, 1)]
    sizes = [u(20, 90) for _ in range(4)]
    yield ("cave", corners, *rock, *(bits(each) for i in range(4) for each in (u(-200, 200), u(-200, 200), sizes[i])))
    frozen, plays_now, first, time, near = 0, [], True, u(0, 50), rng.random() < 0.5
    for turn in range(26):
        if rng.random() < 0.15:
            there = [each + u(-200, 200) for each in there]
        if rng.random() < (0.3 if near else 0.04):
            there = [each + u(-20, 20) for each in at]
        if rng.random() < 0.3:
            plays_now = [each for each in ("runinit", "death", "impact", "frozen", "leftpush", "rightpush", "absorb", "absorbwithoutbone") if rng.random() < 0.15]
            frozen = a((0, 0, 0, 2, 3))
        tags = [*("Plays_" + each for each in plays_now), *(each for each, often in (("Has_Joint", 0.5), ("Stunned", 0.1), ("Absorb", 0.3), ("Ignore_AI", 0.05), ("Ignore_Follow_Path", 0.05)) if rng.random() < often)]
        yield ("there", 1, 1, 0, 1, a((0, 1)), 0, a((0, 1, 1)), 1 if first or rng.random() < 0.97 else 2, 1, int(first or rng.random() < 0.97), a((0, 1, 2, 9)), *map(bits, (*at, 0, *there, 0)), *tags)
        yield ("at", *map(bits, (*at, 0, a((math.pi / 2, -math.pi / 2)), a((0, 60)), 0, 0, 0)))
        yield "ball", others.choice((0, 1, 2, 3, 3))
        yield "larva", frozen, bits(a((0.5, -1.0))), a((0x09, 0x09, 0x20)), int(rng.random() < 0.05), a((0, 3))
        time += 1 / 30
        if first or rng.random() < 0.2:
            yield "held", a((0, 0, 1, 2)), bits(u(0, 2)), int(rng.random() < 0.1), bits(a((-1.0, time - 1, time - 1, time + 0.05))), a((0, 1)), bits(time), int(rng.random() < 0.3)
        if by_order and (turn == 1 or rng.random() < 0.2):
            yield an_order(rng, paths, int(turn == 1 or rng.random() < 0.5))
        yield "goes", bits(a((1 / 30, 1 / 30, 1 / 60, 0.0)))
        yield "step", bits(1 / 30)
        first = False
        if rng.random() < 0.3 and ai.now["player"]:                                  # without her the original reads through null
            yield "met", a((1, 2, 4, 8, 8, 0x10, 0x20, 0x40, 0x80, 0x8000, 0x8002, 0x800, 0xC, 0x84)), bits(a((10.0, 55.5))), bits(a((-1.0, 0.0, 2.1, 2.2, 7.0))), a((0, 1))
        its = [real(each) for each in guest.words(ai.theirs.navigation + 0x30, 2)]
        far = math.dist(its, at)
        if far < 1e6:
            by = min(1, a((3, 15, 40)) / far) if far else 0
            at = [at[i] + (its[i] - at[i]) * by + u(-1, 1) * a((0, 0, 3)) for i in (0, 1)]


def main():
    global ours
    rng = random.Random("larvae")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(int(os.environ.get("TURNS", 600))):
        past = []
        for line in requests(rng):
            past.append(line)
            wanted = ai.theirs.do(*line)
            got = send(*line)
            got = [each for each in got if each[:4] != "kept"] + sorted(each for each in got if each[:4] == "kept")
            count += 1
            for each in wanted:
                words = each.split()
                if words[0] == "node" and words[2] in KINDS and line[0] == "step":
                    found[words[2]] += 1
                    if words[2] == "CFollowTargetAction":
                        state, *_, turns, _ = words[7], *each.split(" way")[0].split()
                        found["drains"] += state == "3"
                        found["circles"] += state == "4"
                        found["waits to turn"] += turns == "3f800000"
                    found["on its way"] += words[2] == "CFollowTargetAction" and words[-1] != "way"
                    found["around a corner"] += words[2] == "CFollowTargetAction" and len(each.split(" way ")[-1].split()) > 4
                elif words[0] in ("plays", "answers", "struck", "passes", "hurt", "held"):
                    found[" ".join(words[:2])] += 1
                elif words[0] == "goes" and " by 4 " in each:
                    found["steers"] += 1
                elif words[0] == "larva":
                    found["counted"] += words[2] == "1"
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-6:]}" + "".join(f"\n  original {one}\n  ours     {other}" for one, other in pairs[:5]))
    if min(found[f"takes hold of a ball, way {way}"] for way in (1, 2, 3)) < 5:
        raise SystemExit(f"hardly any ball is taken hold of: {found}")
    cases = ("steers", "turns back", "keeps off the rock", "keeps off another", "with a normal", "a wall is between", "nothing is between", "on its way", "around a corner", "counted", "plays run", "plays runinit", "plays relax", "plays leftpush",
             "plays leftpushshort", "plays rightpush", "plays rightpushshort", "plays runend", "plays absorb", "plays absorbwithoutbone", "plays impact", "hurt 4000000", "held 1", "held 2", "drains", "circles", "waits to turn", "answers 0", "answers 2", *KINDS)
    if min(found[each] for each in cases) < 20:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
