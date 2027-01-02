#!/usr/bin/env python3
"""Whom a blow of Samus's melee strikes and what comes of it, ours (src/game/world/ability_component.h, ai_component.h) against the original's (0x304934 with 0x309498, 0x302DFC with 0x3041C8,
what the creature's AI says of it, 0x5C4EB0, 0x5C4E50, 0x5BAA44, 0x2584D4, and what becomes of the creature: 0x301E04, 0x25BC64, 0x5A0584, 0x19E79C, 0x255ACC, 0x255E28, 0x345CA0, 0x3455F4, 0x258418); and
whether a blow keeps a hit off her and strikes back (0x3099DC with 0x5AD58C and 0x5A0A20, 0x308D14). And whom it strikes that touches its collider while the armor is hit (0x3090D8); what touches
(0x5B4C1C) is stood in for, `shapes_and_bodies` has it. Half of the blows are electric, as with the Lightning Armor on: what that reaches alone (0x3096A0), what
is seen (0x301920, 0x3044EC, 0x30504C), and whom it strikes then (0x37A398: that it is asked for, `lightning_armor` has what it does). A swarm is struck where its group is, and told (its controller's vtable +0x88, which `swarm_controller` has). Drawn touches of up to four that she may have struck already: creatures and things, dead, over or under her, ahead or behind, flying or
not, on walls or not, with and without an AI, with drawn actions. After each blow what was asked for, whom she has struck, when she may strike again, and how each creature is turned and
pushed are compared.

Stood in for: what her collider touches (0x1BD84C) and that it is found (0x19DEA4), the action's tags (0x1ED38C, 0x5B33F8, 0x5B34D0), the start of an action (0x1E1FF8) and whether there is one
(0x203F64), what a class is (0x1EB828), the hit on a thing (its life part's vtable +0x8C), the gun's charge (0x2ABAB4: that it is asked for), and of a creature's
movement that it turns to her and how it stands (its vtable +0x124, +0x128, which `ground_steps` has). A frozen one loses all its life by the blow. That a creature that isn't frozen takes a hit (its AI's vtable +0xE8), and the scripts that sound (0x20F0F0), are compared as they are asked for. Her cannon is where nothing is, as she has no model. Left out: a boss that holds against it (0x5ACD34), swarms, what the lock does with the camera (0x2A1370, of which whom it is told is kept).
Whether a blow counters an attack (0x5ACD34) is always no here: `countered` has it.
The effect of a blow (0x1A058C) is compared as it is asked for, without what the creature's action adds to its angle (0x353E4C, which `actions` has) or a joint of its model.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

SP, COLLIDING, THING = guest.arm.UC_ARM_REG_SP, 0x790778, 0x790ED0
HIT, ANSWERS, NOTHING_DONE, TURNS, STANDS_SO, STRUCK, SWARM_STRUCK = (guest.RETURN + at for at in (0x910, 0x920, 0x930, 0x940, 0x950, 0x960, 0x970))
PICTURES, LEADS, SWARM_BODY = 0x78DB6C, 0x78E144, 0x78DAE0   # classes of a swarm's parts
GROUPS = ((0, 0, 0), (60, -80, 0), (-90, 10, 5))      # of each swarm, from where it is
ARMOR, BODIES = 0x7944F0, 0x7944F4                    # what they are, as numbers that nothing else has
NAMES = {0x70858C: b"Ignore Melee Hit", 0x708354: b"FullBody", 0x707E60: b"Attack Fail Action", 0x707CE4: b"CONTROLLER", 0x70E1DC: b"Melee Success Action", 0x70E1E0: b"Action", 0x70E1E4: b"Maintain Frame", 0x70889C: b"Melee Damage",
         0x707FF4: b"CheckCollider", 0x708894: b"Melee", 0x70821C: b"ElectricMelee", 0x707EC8: b"BILLBOARD", 0x707DA8: b"Allow Crazy", 0x708304: b"Flying", 0x708494: b"Hang", 0x7088A0: b"meleefail",
         0x7088AC: b"meleehangfail", 0x708548: b"Ignore Crazy", 0x7080D8: b"crazyinit", 0x7080D0: b"crazy", 0x70859C: b"Ignore Push", 0x7080D4: b"Crazy", 0x7080DC: b"crazypush", 0x708B3C: b"push",
         0x75CA4C: b"short", 0x708BB4: b"right", 0x7087C4: b"left", 0x7049F8: b"", 0x707E58: b"Attack", 0x707F98: b"Cant Be Blocked With Melee", 0x707F18: b"Body", 0x70824C: b"EnergyShield",
         0x70E194: b"system/fx/generic/energyblock.bcptl", 0x70E198: b"system/fx/generic/block.bcptl", 0x70815C: b"DC_Shot", 0x70E1E8: b"system/fx/hits/melee.bcptl",
         0x70E1EC: b"system/fx/generic/energyblock.bcptl", 0x70E1F0: b"system/fx/hits/meleesuc.bcptl", 0x70E1F4: b"system/fx/generic/energyblocksuc.bcptl"}
HERS = ("Hang", "Allow Crazy", "Melee Damage", "Melee")
THEIRS = ("Ignore Melee Hit", "Allow Crazy", "Flying", "Ignore Crazy", "Ignore Push", "Crazy", "Attack", "Cant Be Blocked With Melee", "Attack Fail Action")
ACTIONS = ("leftcrazyinit", "rightcrazyinit", "crazyinit", "crazy", "leftcrazypush", "rightcrazypush", "crazypush", "leftpushshort", "rightpushshort", "pushshort", "leftpush", "rightpush", "push")
SAYS, IN_AIR, HAS_BACK, LOCKS, NO_SAMUS, HAS_ACTION, KEEPS, GUN, NO_AIM, LOCKED, ELECTRIC, HAS_ARMOR, ARMOR_ON, ARMOR_WAS_ON = (1 << i for i in range(14))
AI, ALIVE_AI, IS_THING, DEAD, OPEN, NO_MOVEMENT, NO_LIFE, HANGING, NO_BODY, MARKED, CALLED_BODY, NO_ACTIONS, UNBLOCKED, FLAG, FROZEN, OPEN_TO_ELECTRIC, SWARM = (1 << i for i in range(17))
ENEMY, MODEL, WALLS = (1 << i + len(ACTIONS) for i in range(3))
WAYS = ((1.0, (40, 25, 0)), (0.4, (-15, -60, 5)), (0.0, (0, 0, 0)), (3.0, (0, 0, 0)))   # how long the actions made up here are, and where they carry their creature
found, now = collections.Counter(), {}


def tag_of(tree, tag):
    which = now["trees"].index(tree)
    names, its = (HERS, now["hers"]) if which == 0 else (THEIRS, now["theirs"][which - 1][1])
    return tag in names and its >> names.index(tag) & 1


def starts():
    assert uc.reg_read(base.S0) == bits(-1) and not word(uc.reg_read(SP))
    which = now["animations"].index(guest.arg(0))
    return base.say(f"plays {which} '{guest.said(guest.arg(1))}' {guest.arg(2):x} {guest.arg(3)}", there_is(which, guest.said(guest.arg(1))))


def there_is(which, name):
    if which == 0:
        return int(name != "winsback" or bool(now["scene"] & HAS_BACK))
    return now["theirs"][which - 1][6] >> ACTIONS.index(name) & 1


def action_of():
    """What the creature plays."""
    assert guest.said(guest.arg(1)) == "FullBody"
    return now["ways"][now["theirs"][now["animations"].index(guest.arg(0)) - 1][-1] >> 3]


def way():
    parts, matrix = guest.words(uc.reg_read(SP), 2)
    seconds, far = WAYS[now["ways"].index(guest.arg(1))]
    assert guest.arg(2) == guest.arg(3) == 1 and not uc.reg_read(base.S0) and uc.reg_read(base.S0 + 1) == bits(seconds) and word(parts) in (2, 4)
    guest.put(matrix, *(bits(row == column) if column < 3 else bits(far[row]) if word(parts) == 2 else 0 for row in range(3) for column in range(4)))
    return matrix


def effect():
    return base.say(f"effect '{guest.said(guest.arg(1))}' " + " ".join(f"{uc.reg_read(base.S0 + i):x}" for i in range(10)))


def its_collider():
    if guest.arg(0) not in now["bodies"]:
        return now[guest.said(guest.arg(1))]
    which = now["bodies"].index(guest.arg(0))
    return now["colliders"][which] if now["theirs"][which][0] & CALLED_BODY and guest.said(guest.arg(1)) == "Body" else 0


def marked():
    assert guest.arg(1) == 0x100
    which = now["bodies"].index(guest.arg(0))
    return now["colliders"][which] if now["theirs"][which][0] & MARKED else 0


def stands_so():
    for i, each in enumerate((0.25, -0.5, 0.75)):
        uc.reg_write(base.S0 + i, bits(each))
    return 0


def touches_hers():                                  # of one, for 0x3096A0
    which, listener = now["bodies"].index(guest.arg(0)), word(uc.reg_read(SP))
    assert guest.arg(1) == 0x1080
    if not now["theirs"][which][0] & MARKED:
        return 0
    guest.put(listener + 4, now["links"][which], *AT_THE_MIDDLE)
    assert not word(uc.reg_read(SP) + 4)             # the flags
    return 1


def part_of():
    which = now["whose"].index(guest.arg(0)) if guest.arg(0) in now["whose"] else None
    if which is None or not now["theirs"][which][0] & SWARM:
        return 0
    return {b"BILLBOARD": now["pictures"], b"CONTROLLER": now["leaders"]}.get(guest.said(guest.arg(1)).encode(), [0] * 4)[which]


def swarm_struck():
    which, touch, electric = now["leaders"].index(guest.arg(0)), guest.arg(3), word(uc.reg_read(SP))
    return base.say(f"swarm {which} {int(guest.arg(1) == now['entity'])} {int(guest.arg(2) == now['blow'])} {now['colliders'].index(word(word(touch) + 8))} {' '.join(f'{each:x}' for each in guest.words(touch + 4, 12))} {electric & 0xFF}")


def script():
    says = f" {guest.arg(3)}" if guest.text_at(guest.arg(1)) == b"OnMeleeAttackBlocked" else ""
    return base.say(f"script {guest.text_at(guest.arg(1)).decode()}{says}")


def answers():
    """What an enemy says to being struck. It is told of the hit when she strikes back at one."""
    base.say(f"asks {'for the hit' if guest.arg(3) and guest.arg(3) == now['hit'] else guest.arg(3)}")
    return now["answers"][guest.arg(0)]


def struck():
    assert guest.arg(0) == now["armor"]
    now["shocked"] = guest.arg(1)
    return 0


def touched():
    listener = word(uc.reg_read(SP))
    guest.put(listener + 4, len(now["touches"]))
    for i, (which, *rest) in enumerate(now["touches"]):
        guest.put(listener + 8 + 0x38 * i, now["links"][which], *rest)
    return int(len(now["touches"]) > 0)


def hit():
    at = guest.arg(1)
    w = lambda *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
    ours = now["theirs"][now["lives"].index(guest.arg(0))]
    found["hits on frozen ones" if ours[0] & FROZEN else "hits on things"] += 1
    return base.say(f"hit {now['lives'].index(guest.arg(0))} {w(4)} {int(word(at + 8) == now['entity'])} {[*now['colliders'], 0].index(word(at + 0x20))} {w(*range(0x24, 0x54, 4))} {int(word(at + 0x54) == now['blow'])} {w(0x64)}", 1)


STANDS = {each: lambda: 0 for each in (0x5ACD34, 0x20EE90, 0x19DFBC, 0x1BD000, NOTHING_DONE)} | {
    0x5ACD34: lambda: found.update(["one whose attack isn't countered"]) or 0, 0x1ED38C: lambda: int(bool(tag_of(guest.arg(0), guest.said(guest.arg(1))))), 0x5B33F8: lambda: now["says"], 0x5B34D0: lambda: uc.mem_write(guest.arg(3), b"\1") or 1,
    0x1E1FF8: starts, 0x1D83EC: action_of, 0x5B3938: way, 0x203F64: lambda: there_is(now["animations"].index(guest.arg(0)), guest.said(guest.arg(1))),
    0x1EB828: lambda: int((guest.arg(0), guest.arg(1)) in now["kinds"]), 0x19DEA4: its_collider, 0x5B51F8: marked, 0x1BD84C: touched, 0x2ABAB4: lambda: now.update(charged=True) or 1,
    0x353E4C: lambda: guest.put(guest.arg(0), *[0] * 24) or 0, 0x1A058C: effect,
    TURNS: lambda: base.say(f"turns {now['movements'].index(guest.arg(0))}"), STANDS_SO: stands_so,
    0x2A1370: lambda: now.update(locks_on=guest.arg(1)) or guest.put(guest.arg(0) + 0x254, handle(guest.arg(1))) or 0,
    0x20F0F0: script, 0x1C84BC: lambda: now["armor"] if now["scene"] & HAS_ARMOR else 0, 0x1211A0: lambda: ARMOR, 0x1A9700: lambda: BODIES, 0x5B4C1C: touches_hers, 0x37A398: struck,
    0x1E9878: part_of, SWARM_STRUCK: swarm_struck,
    STRUCK: lambda: base.say(f"struck by her {now['minds'].index(guest.arg(0))} {int(guest.arg(1) == now['entity'])}"), HIT: hit, ANSWERS: answers}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
base.player = 0


def handle(thing):
    at = room(12)
    guest.put(at, 0, 100, thing)
    return at


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        self.entity, self.part, self.hers, self.gun, self.settings, self.says = (room(size) for size in (0x1C8, 0xD4, 0x200, 0x178, 0x40, 0x60))
        guest.call(0x309C48, self.part)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x8C, 1)
        guest.put(self.part + 0xD0, self.settings)
        guest.put(self.hers + 8, self.entity)
        guest.put(self.entity + 0x148, self.hers)
        guest.put(self.entity + 0x60, level := room(0x4E0))
        guest.put(level + 0x4D8, room(0x10))
        melee, electric = room(0xA0), room(0xA0)
        guest.put(0x76F218, room(4))
        guest.put(0x799E18, *[bits(1)] * 3)
        now.update(animations=[], movements=[], entity=self.entity, trees=[room(4)], bodies=[], colliders=[], links=[], lives=[], minds=[], whose=[], pictures=[], leaders=[], kinds=set(), answers={}, armor=room(0x208), Melee=melee, ElectricMelee=electric)
        now["kinds"].add((now["armor"], ARMOR))
        guest.put(self.entity + 0x15C, at := room(0x34))
        guest.put(at + 0x30, now["trees"][0])
        now["animations"].append(at)
        guest.put(self.entity + 0x160, room(0x2E4))
        guest.put(self.entity + 0x11C, bits(0.75))
        guest.put(self.entity + 0x1A0, room(0x94))
        guest.put(self.part + 0xAC, 0)
        now["ways"] = [room(0x20) for _ in WAYS]
        for at, (seconds, _) in zip(now["ways"], WAYS):
            guest.put(at + 0x10, bits(seconds))
        self.theirs = []
        for _ in range(4):
            who, body, collider, life, ai, own, moves, animation, tree = (room(size) for size in (0x1C8, 0x94, 0x90, 0xC8, 0x900, 0x120, 0x400, 0x34, 4))
            guest.put(body + 8, who)
            guest.put(collider + 8, body)
            guest.put(animation + 0x30, tree)
            guest.put(who + 0x15C, animation)
            guest.put(moves + 8, who)
            guest.put(ai, table := room(0x200))
            guest.put(table + 0xA8, 0x5A0A20)
            guest.put(moves + 0x28, room(0x38))
            guest.put(table + 0xE0, 0x255ACC, 0x255E28, STRUCK, 0x2584D4)
            guest.put(table + 0xFC, NOTHING_DONE)
            guest.put(ai + 8, who)
            guest.put(moves, table := room(0x160))
            guest.put(table + 0x124, TURNS, STANDS_SO)
            guest.put(ai + 0x28, own)
            guest.put(ai + 0x814, own)
            guest.put(own, room(0x60))
            guest.put(life, table := room(0x100))
            guest.put(table + 0x8C, HIT)
            now["kinds"] |= {(body, COLLIDING), (body, BODIES)}
            pictures, leader, groups = room(0xB0), room(0x70), room(3 * 0x84)
            guest.put(pictures + 0x30, at := room(0x40), 0, groups)
            guest.put(at + 0x30, len(GROUPS))
            for i, place in enumerate(GROUPS):
                guest.put(groups + 0x84 * i + 4, who)
                guest.put(groups + 0x84 * i + 0x1C, *map(bits, place))
            guest.put(leader, table := room(0x100))
            guest.put(table + 0x88, SWARM_STRUCK)
            now["kinds"] |= {(pictures, PICTURES), (leader, LEADS)}
            for key, its in (("whose", who), ("pictures", pictures), ("leaders", leader), ("trees", tree), ("animations", animation), ("movements", moves), ("bodies", body), ("colliders", collider), ("links", handle(collider)), ("lives", life), ("minds", ai)):
                now[key].append(its)
            guest.put(collider + 4, now["links"][-1])
            self.theirs.append((who, life, ai, own, moves))
            guest.put(who + 0x160, 0)
            guest.put(who + 0x11C, bits(0.5))
            self.models = [*getattr(self, "models", []), room(0x2E4)]

    def put(self, entity, x, y, z, angle, lean=0):
        for at, value in ((0x70, x), (0x80, y), (0x90, z)):
            guest.put(entity + at, value)
        guest.put(entity + 0xA4, 0, angle, lean, bits(1), bits(1), bits(1), 3)
        uc.mem_write(entity + 0x108, b"\0")

    def blow(self, by, whatever, scene, hers, x, y, z, angle, floor, wide, high, *rest):
        part, entity = self.part, self.entity
        now.update(charged=False, locks_on=0, shocked=0, blow=now["ElectricMelee" if scene & ELECTRIC else "Melee"], scene=scene, hers=hers, theirs=[tuple(rest[12 * i:12 * i + 12]) for i in range(4)])
        out.clear()
        self.put(entity, x, y, z, angle)
        guest.put(entity + 0x150, 0 if scene & NO_SAMUS else self.hers)
        uc.mem_write(self.hers + 0x81, bytes([bool(scene & IN_AIR)]))
        uc.mem_write(self.settings + 0x30, bytes([bool(scene & LOCKS)]))
        guest.put(entity + 0x1A4, self.gun)
        guest.put(self.gun + 0xB0, 1 if scene & GUN else 2)
        guest.put(entity + 0x1A8, 0 if scene & NO_AIM else (aim := room(0x260)))
        if not scene & NO_AIM and scene & LOCKED:
            guest.put(aim + 0x254, handle(room(0x1C8)))
        guest.put(word(entity + 0x160) + 0x38, floor)
        guest.put(now["Melee"] + 0x78, 0, 0, wide, high)
        guest.put(now["ElectricMelee"] + 0x78, 0, 0, high, bits(150))
        guest.put(part + 0x8C, 2 if scene & ELECTRIC else 1)
        guest.put(now["armor"] + 0x10, was := room(12))
        guest.put(was + 8, 6 if scene & ARMOR_ON else 4)
        guest.put(now["armor"] + 0x3C, 7 if scene & ARMOR_WAS_ON else 6 if scene & ARMOR_ON else 4)
        now["says"] = 0
        if scene & SAYS:
            names = [("Action", b"s", b"wins\0")] * bool(scene & HAS_ACTION) + [("Maintain Frame", b"b", b"\1")] * bool(scene & KEEPS)
            rows, data = room(0x30), b""
            for i, (name, kind, value) in enumerate(names):
                guest.put(rows + 12 * i, guest.hash_of(name.encode()), len(data), kind[0])
                data += value
            guest.put(at := self.says, rows, len(names))
            uc.mem_write(at + 0x30, bytes(uc.mem_read(base.Original.stream(None, data), 0x24)))
            now["says"] = at
        for (who, life, ai, own, moves), model, (is_, _tags, answer, *place, how, its_floor, since, lean, group, ahead) in zip(self.theirs, self.models, now["theirs"]):
            self.put(who, *place, 0, lean)
            guest.put(who + 0x158, moves if how & ENEMY and not is_ & NO_MOVEMENT else 0)
            guest.put(who + 0x160, model if how & MODEL else 0)
            guest.put(model + 0x38, its_floor)
            (now["kinds"].add if how & ENEMY else now["kinds"].discard)((moves, 0x799CD4))
            which = self.theirs.index((who, life, ai, own, moves))
            (now["kinds"].add if is_ & SWARM else now["kinds"].discard)((now["bodies"][which], SWARM_BODY))
            guest.put(now["colliders"][which] + 0x24, group)
            uc.mem_write(own + 0x99, bytes([2 if how & WALLS else 0]))
            guest.put(ai + 0x2C4, bits(-1), since)
            guest.put(moves + 0x128, bits(7), bits(8), bits(9))
            guest.put(moves + 0x15C, *[0] * 3, *[bits(1)] * 3, 0)
            guest.put(who + 0x12C, 0 if is_ & NO_LIFE else life)
            guest.put(who + 0x15C, 0 if is_ & NO_ACTIONS else now["animations"][1 + self.theirs.index((who, life, ai, own, moves))])
            guest.put(who + 0x1A0, 0 if is_ & NO_BODY else now["bodies"][self.theirs.index((who, life, ai, own, moves))])
            guest.put(word(ai) + 0xA8, NOTHING_DONE if is_ & UNBLOCKED else 0x5A0A20)
            guest.put(word(moves + 0x28) + 0x30, bits(0.1 if is_ & FLAG else 1))
            guest.put(who + 0x16C, ai if is_ & AI else 0)
            guest.put(who + 0x1B4, ice := room(0xA0))
            uc.mem_write(ice + 0x44, bytes([5 if is_ & FROZEN else 0]))
            guest.put(life + 0x38, bits(37.5))
            guest.put(own + 0xC0, 3)
            guest.put(who + 0x148, 0 if is_ & NO_MOVEMENT else moves)
            uc.mem_write(life + 0x51, bytes([2 if is_ & DEAD else 1]))
            guest.put(life + 0xB4, 0x800 if is_ & OPEN else 0x80000000 if is_ & OPEN_TO_ELECTRIC else 0x7FF)
            uc.mem_write(moves + 0x3DC, b"\0")
            (now["kinds"].add if is_ & IS_THING else now["kinds"].discard)((life, THING))
            guest.put(ai + 0x2CC, bits(-1))
            uc.mem_write(own + 0xAD, bytes([ahead >> 2 & 1]))
            uc.mem_write(own + 0x114, bytes([ahead & 1, ahead >> 1 & 1]))
            guest.put(word(own) + 0x3C, (0x5C4EB0, 0x5C4E50, 0x5BAA44)[answer - 0x100] if answer >= 0x100 else ANSWERS)
            now["answers"][own] = answer & 0xFF
        touches = rest[48:]
        now["touches"] = [touches[i:i + 14] for i in range(1, len(touches), 14)]
        guest.put(part + 0x90, bits(5))
        now["hit"] = 0
        if by == STRIKES:
            guest.call(0x304934, part)
        elif by == TOUCHED:
            now["hit"] = room(0x80)
            guest.call(0x3090D8, part, self.theirs[whatever][0], now["hit"])
            out.append(f"strikes {uc.reg_read(guest.R[0])}")
        else:                                    # a hit as `touches` has the first, by that one or nobody
            now["hit"] = at = room(0x80)
            guest.put(at, 0, 0, 0 if by == NOBODY else self.theirs[by][0], whatever << 8)
            guest.put(at + 0x24, *now["touches"][0][1:13])
            keeps = guest.call(0x3099DC, part, at) or uc.reg_read(guest.R[0])
            out.append(f"keeps {keeps}")
            if keeps:
                assert keeps == 4
                guest.call(0x308D14, part, at)
        if now["charged"]:                       # ours tells it once a blow
            out.append("a full charge")
        if now["locks_on"]:                      # the last one
            out.append(f"locks on {[each[0] for each in self.theirs].index(now['locks_on'])}")
        out.append(f"the armor {[each[0] for each in self.theirs].index(now['shocked']) if now['shocked'] else '-'}")
        struck = [[each[0] for each in self.theirs].index(who) for who in guest.words(part + 0xB0, word(part + 0xAC))]
        out.append(f"struck {' '.join(map(str, struck))} at {word(part + 0x90):x} blocked {' '.join(str(int(word(ai + 0x2CC) == 0)) for _, _, ai, _, _ in self.theirs)}")
        for i, (who, _, ai, _, moves) in enumerate(self.theirs):
            out.append(f"{i}: " + " ".join(f"{each:x}" for each in (*guest.words(ai + 0x2C4, 2), *guest.words(who + 0xA4, 3), byte(who + 0x108), *guest.words(moves + 0x128, 3), *guest.words(moves + 0x15C, 7), byte(moves + 0x3DC))))
        done = out[:]
        out.clear()
        return done


NOBODY, STRIKES, TOUCHED = 4, 5, 6
AT_THE_MIDDLE = (0xFFFFFFFF, 0, 0, 0, 1 << 31, bits(-1), 0, 0, bits(1), 0, 0, 0x78, 0)   # what ours finds of two round shapes with one middle, as all have here
NAN, SIDE = 0x7FC00000, 0x3FC90FDB


def a_blow(rng):                                 # blocked without a movement of hers, or electric without an armor, the original reads through null
    a = rng.choice
    some = lambda count, chance: sum(1 << i for i in range(count) if rng.random() < chance)   # noqa: E731
    line = [some(8, 0.5) | a((0, ELECTRIC | HAS_ARMOR)) | a((HAS_ARMOR, 0)) | a((ARMOR_ON, ARMOR_ON, 0)) | a((0, ARMOR_WAS_ON)) | NO_AIM * (rng.random() < 0.1) | LOCKED * (rng.random() < 0.2) | HAS_BACK * a((1, 1, 0)) | a((SAYS, SAYS, 0)) | a((HAS_ACTION, HAS_ACTION, 0)), some(2, 0.3) | 4 * a((1, 1, 0)) | 8 * a((1, 0)), bits(100), bits(50), bits(0), a((SIDE, SIDE | 1 << 31, bits(0.01), 0)), bits(a((0, 85, -20))), bits(a((200, 200, 0, 90))), bits(a((200, 120, 0)))]
    for _ in range(4):
        turn, far = rng.uniform(-math.pi, math.pi) if rng.random() < 0.7 else a((-0.5, 0.5, math.pi - 0.5)) + rng.uniform(-0.03, 0.03), rng.uniform(1, 150)
        place = [bits(100 + far * math.cos(turn)), bits(50 + far * math.sin(turn)), bits(a((0, 0, 5)))]
        if rng.random() < 0.1:
            place = a(([bits(100), bits(50), 0], [NAN, bits(50), 0], [bits(100), NAN, 0], [bits(100), bits(90), 0]))
        how = some(len(ACTIONS), a((0.2, 0.5))) | a((0, ENEMY, ENEMY)) | a((0, MODEL, MODEL)) | a((0, 0, WALLS))
        its = a((AI, AI, IS_THING, IS_THING | OPEN, IS_THING | OPEN_TO_ELECTRIC, 0)) | a((0,) * 6 + (DEAD,)) | a((0, 0, NO_MOVEMENT)) | a((0,) * 6 + (NO_LIFE,)) | a((MARKED, MARKED | CALLED_BODY, CALLED_BODY, 0)) | a((0, 0, 0, NO_ACTIONS)) | a((0, 0, 0, 0, UNBLOCKED)) | a((0, FLAG)) | a((0, 0, 0, 0, 0, FROZEN))
        if rng.random() < 0.1:
            its = its & ~(AI | IS_THING | NO_BODY) | SWARM
        says = a((0x100, 0x100, 0x101, 0x102, 0, 1, 2, 2, 2, 3, 4, 4))
        line += [its, some(6, 0.2) | a((0, 0, 4)) | 64 * a((1, 1, 1, 0)) | 128 * a((0, 0, 0, 1)), 2 if says == 4 and line[0] & NO_SAMUS else says, *place, how, bits(a((0, 40, 65, 130))), a(tuple(map(bits, (-1, -1, 0, 1, 2.2, 2.19, 5))) + (NAN,)), bits(a((0, 1.5, -2, 0.3))), rng.randrange(len(GROUPS)), a((0, 0, 0, 1, 2, 3)) | a((0, 4, 4)) | rng.randrange(len(WAYS)) << 3]
    touches = [[rng.randrange(4), a((0, 3, 0xFFFFFFFF)), *(bits(rng.uniform(-9, 9)) for _ in range(10)), rng.randrange(16), 1] for _ in range(a((1, 2, 3, 5, 8, 0)))]
    by, whatever = (a((0, 1, 2, 3, 0, 1, 2, 3, NOBODY)), int(rng.random() < 0.1)) if touches and rng.random() < 0.5 else (STRIKES, 0)
    if rng.random() < 0.2:
        by, whatever = TOUCHED, rng.randrange(4)
    return [by, whatever, *line, len(touches), *(each for touch in touches for each in touch)]


def main():
    rng, attacks = random.Random("blows"), random.Random("who attacks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    for turn in range(17000):
        theirs = Original()
        send("new")
        for _ in range(2):                       # the second one doesn't strike whom the first did
            line = a_blow(rng)
            for i in range(4):
                line[12 + 12 * i] |= 256 * (attacks.random() < 0.06)
            wanted, got = theirs.blow(*line), send("blow", *line)
            found["blows"] += 1
            for each in wanted:
                found[("plays 0 " if each[6] == "0" else "plays its ") + each.split(" ")[2] if each.startswith("plays") else each.split(" ")[0]] += 1
            for each in wanted:
                if each.startswith("effect"):
                    found[each.split("'")[1].rsplit("/")[-1]] += 1
                found["electric hits"] += each.startswith("hit") and each.endswith("80000800")
                found["thrown away by her"] += each.startswith("struck by her")
                found["the armor strikes"] += each.startswith("the armor") and each[-1] != "-"
                found["brought to her height"] += each[1:2] == ":" and each.split()[11] != "0" and each.split()[13] == "3f800000"
                found["pushed by an electric one"] += each[1:2] == ":" and each[-1] == "1"
            found["struck someone"] += not wanted[-5].startswith("struck  at")
            found["blocked by one"] += "1" in wanted[-5].split("blocked")[1]
            found["to strike again at once"] += " at ff7fffff " in wanted[-5]
            found["strikes back"] += wanted[0] == "keeps 4" and len(wanted) > 6
            found["strikes one that touches"] += "strikes 1" in wanted
            found["kept off"] += wanted[0] == "keeps 4"
            found["not kept off"] += wanted[0] == "keeps 0"
            if wanted != got:
                raise SystemExit(f"turn {turn}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("one whose attack isn't countered", "plays 0 'wins'", "plays 0 'winsback'", "plays 0 'meleefail'", "plays 0 'meleehangfail'", "a", *(f"plays its '{each}'" for each in ACTIONS), "hits on things", "hits on frozen ones", "struck someone", "blocked by one", "to strike again at once", "strikes back", "kept off", "not kept off", "strikes one that touches", "electric hits", "thrown away by her", "the armor strikes", "swarm", "brought to her height", "pushed by an electric one", *(f"{each}.bcptl" for each in ("melee", "meleesuc", "energyblock", "energyblocksuc", "block"))):
        if found[each] < 30:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


if __name__ == "__main__":
    main()
