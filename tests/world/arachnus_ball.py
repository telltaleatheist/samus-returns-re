#!/usr/bin/env python3
"""Arachnus while he is rolled up, ours (src/game/world/arachnus_ball.h, src/game/behavior/arachnus_behaviors.h) against the original's: the settings of his ram (0x437F40), how a ram begins, meets a
wall, goes on or ends (0x3A33A8, 0x3A2760, 0x3A2A94, 0x3A2C84, with 0x3A2630 and 0x3A2C4C), his jump and his stomp (0x3B18A8, 0x3B0FD0, 0x3B116C, 0x5BEEF8, settings 0x437FCC, 0x43805C, 0x4324C0) with the waves that
they make (0x3B17A0, 0x3C3BC0, but not what a wave does, which `shock_wave` has), how he gets on his feet (0x3C2F44), what wakes him and what a hit does (0x3C3518,
0x3C36B8, 0x5C9400), what his actions set off (0x3C3348, 0x3C3410), what the fight's camera keeps in view (0x5C946C), whether Samus is in the arena (0x2E8DAC), how the ball turns as it rolls (0x38FDA4,
0x585B80) and how far his jumps take him (0x2990E4). Places, angles, actions and what stands around are drawn.

Stood in for: classes (0x1EB828), who the target is (0x19E80C), what plays, how it is started and how far it goes (0x5B3498, 0x1BECA4, 0x1E1FF8, 0x1BBCD4, 0x5B3938), the orders to the navigation
(0x1E2360), the shaking camera (0x257D00), the blackboard (0x1C5428 and its streams), how creatures are turned on, put and turned (0x1B9B64, 0x1D73E0, 0x1D7200), whether her shape touches his (0x1BD84C),
and what every boss and every creature does before (0x2E98E0, 0x2E941C, 0x258084, 0x2B7530, 0x282D34). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life  # noqa: E402
from life import S0, bits, byte, guest, out, room, uc, word  # noqa: E402

NAMES = {0x708354: b"FullBody", 0x708670: b"intro", 0x707FE8: b"check", 0x72250C: b"ARACHNUS_RAM_WALL_COLLISON", 0x722510: b"impacthard", 0x722514: b"LE_StatueArachnus", 0x721A34: b"NumRams",
         0x708980: b"NextAttack", 0x7226D4: b"C01_Ball_SKN", 0x7226D8: b"C01_Master_SKN", 0x7049F8: b"", 0x708300: b"floorshockwave"}
RAMS, PARAMS, AT = 0x1111, 0x2222, guest.RETURN + 0x940
QUARTER = math.pi / 2
ACTIONS = ("relax", "intro", "attackraminit", "attackramwall", "attackramwallback", "attackramloop", "mb2relax", "mb2turn", "mb2stunned", "mb2stunnedback", "jumpfront", "impacthard", "attackjumpfront", "attackstomp")
WHO = ("ball", "feet", "statue")
found, now = collections.Counter(), {}
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]                       # noqa: E731
floats = lambda *offsets: [uc.reg_read(S0 + i) for i in offsets]                            # noqa: E731
row = lambda values: " ".join(f"{value:x}" for value in values)                             # noqa: E731


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def say(line, answer=0):
    out.append(line)
    return answer


def play():
    who, name, flags = WHO[now["animations"].index(guest.arg(0))], guest.said(guest.arg(1)), guest.arg(2)
    if name not in ACTIONS or (name == now["plays"][who] and not flags & 2) or (now["busy"] and who == "ball" and not flags & 3):
        return 0
    now["plays"][who] = name
    return say(f"{who} plays '{name}' {uc.reg_read(S0):x} {flags}", 1)


def at_play():
    return guest.new_name(room(4), now["plays"][WHO[now["animations"].index(guest.arg(0))]].encode())


def find_action():
    name = guest.said(guest.arg(2))
    if name not in ACTIONS:
        return 0
    at = room(0x20)
    guest.put(at + 0x10, bits(1))
    now["actions"][at] = name
    return at


def motion():
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    if floats(0, 1) != [0, bits(1)] or guest.arg(2) or not guest.arg(3) or word(word(sp)) != 2:
        raise SystemExit("the original asks for another motion")
    x, y, z = now["moves"] if now["actions"][guest.arg(1)] in ("attackramwall", "jumpfront") else (0, 0, 0)
    guest.put(word(sp + 4), bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))
    return 0


def order():
    at, every = guest.arg(1), guest.arg(2)
    given = lambda has, first, count, seed: guest.words(at + first, count) if byte(at + has) else () if every else [bits(seed)] * count   # noqa: E731
    when = 2 if not byte(at + 0x24) and not every else 0 if not byte(at + 0x24) else 2 if word(at + 0x20) else 1
    if when == 2 and byte(at + 0x24):
        now["when"] = guest.words(at + 0x1C, 2)
    return say(f"order {word(at + 0x28)} look {row(given(0x10, 4, 3, 9))} how {row(given(0x18, 0x14, 1, 9))} place {row(given(0x38, 0x2C, 3, 7))} when {when}")


def section():
    now["section"] = word(guest.arg(1))
    guest.put(now["values"] + 4, now["entries"], 2)
    guest.put(now["values"] + 0x1C, 0x721A34, 1)             # the names that it has
    guest.put(now["entries"], guest.hash_of(b"NumRams"), 0, ord("i" if now["asked"] is not None else "n"), guest.hash_of(b"NextAttack"), 0, ord("s"))
    return now["values"]


def number():
    if guest.arg(2) == 4:
        guest.put(guest.arg(1), now["asked"] & 0xFFFFFFFF)
    return 4


def answers(address, *arguments):
    guest.call(address, *arguments)
    return uc.reg_read(guest.R[0])


def places(matrix):
    guest.put(guest.arg(2), *matrix)
    return 1


def box():
    guest.put(guest.arg(0), now["ends"][0], 0, 0, now["ends"][1], 0, 0)
    return guest.arg(0)


def wave():
    at = guest.arg(0)
    return say(f"wave '{guest.said(at + 0xD8)}' {word(at + 8):x} all {byte(at + 0x80)} side {word(at + 0x84)} at {row(guest.words(at + 0x8C, 3))} {byte(at + 0x98)} {row(guest.words(at + 0x9C, 5))} effect "
               f"'{guest.said(at + 0xB8)}' {row(guest.words(at + 0xEC, 4))} from {word(at + 0xD0)}")


STANDS = {0x36F4A0: wave, 0x5A9960: lambda: now["safe"], 0x1EB828: lambda: 1, 0x19E80C: lambda: now["target"], 0x5B3498: at_play, 0x1BECA4: lambda: int(guest.said(guest.arg(1)) in now["plays"]["ball"]), 0x1E1FF8: play, 0x1BBCD4: find_action,
          0x5B3938: motion, 0x1E2360: order, 0x257D00: lambda: say(f"shakes '{guest.said(guest.arg(1))}' {row(floats(0, 1, 2))}"), 0x1C5E0C: lambda: now["statue"], 0x1C5428: section, 0x1D1240: lambda: 0,
          0x1D1230: number, 0x1D1318: lambda: uc.mem_write(guest.arg(1), b"RAM\0") or 0, 0x1D1378: lambda: say(f"sets NumRams {word(guest.arg(1)):x} in {'RAM' if now['section'] == RAMS else '?'}"),
          0x1E4CD4: lambda: say(f"sets NextAttack {guest.text_at(guest.arg(1)).decode()} in {'Params' if now['section'] == PARAMS else '?'}"), 0x1E4C84: lambda: 0, 0x1D412C: lambda: 0,
          0x1B9B64: lambda: uc.mem_write(guest.arg(0) + 0x1C4, bytes([guest.arg(1)])) or 0,
          0x1D73E0: lambda: [guest.put(guest.arg(0) + 0x70 + 0x10 * i, value) for i, value in enumerate(guest.words(guest.arg(1), 3))] and 0,
          0x1D7200: lambda: guest.put(guest.arg(0) + 0xA4, *guest.words(guest.arg(1), 3)) or 0, 0x1D42CC: lambda: 0, 0x5A0A68: lambda: now["shape name"], 0x59DA4C: lambda: now["shape"], AT: box,
          0x5B4BCC: lambda: now["kind"], 0x5B4F3C: lambda: now["near"], 0x1BD84C: lambda: now["touches"], 0x2E98E0: lambda: 0, 0x2E941C: lambda: 0, 0x258084: lambda: 0, 0x2B7530: lambda: 0, 0x282D34: lambda: 0,
          0x19E630: lambda: places(now["master"]), 0x551C00: lambda: now["pose"]}


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for at, its in STANDS.items():
            stand_in(at, its)
        guest.put(0x721A30, RAMS)
        guest.put(0x718D20, PARAMS)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, scenario := room(0x54C))
        guest.put(scenario + 0x4D8, room(0x10))
        self.entity, self.other, self.her, self.statue = (room(0x1C8) for _ in range(4))
        self.ai, self.settings, self.attack, self.its, self.moves, self.chase = room(0xAEC), room(0x354), room(0x24), room(0x94), room(0x3F4), room(0x8C)
        self.jump, self.jump_so, self.stomp, self.stomp_so, self.part = room(0x24), room(0x90), room(0x14), room(0x84), room(0xD8)
        guest.put(self.jump, 0x6D7BA0, 0, self.entity, self.jump_so, self.jump_so)
        guest.put(self.jump_so + 0x84, guest.name(b"attackjumpfront"), 6)
        guest.put(self.stomp, 0x6D8F68, 0, self.entity, self.stomp_so, self.stomp_so)
        guest.put(self.stomp_so + 0x20, guest.name(b"attackstomp"))
        guest.put(self.stomp_so, 0x6DF500)
        guest.put(self.entity + 0x190, self.part)
        self.navigation, self.colliders, self.kind, self.touched = room(0x40), room(0x94), room(4), room(0x90)
        now.update(animations=[room(0x34) for _ in range(3)], values=room(0x5C), entries=room(0x20), kind=self.kind, near=room(0x90), pose=room(0x40), shape=room(0x90), actions={})
        guest.put(now["shape"], table := room(0x20))
        guest.put(table + 0x10, AT)
        guest.put(self.its + 0x20, *(guest.name(each) for each in (b"attackraminit",)))
        guest.put(self.its + 0x84, guest.name(b"attackramwall"), guest.name(b"attackramwallback"), bits(10000), 3)
        guest.put(self.settings + 0x344, *(guest.name(each) for each in (b"mb2relax", b"mb2turn", b"mb2stunned", b"mb2stunnedback")))
        guest.put(self.its, 0x6DE95C)
        guest.put(self.attack, 0x6D6C58, 0, self.entity, self.its, self.its)
        guest.put(self.ai, 0x6D8DA8, 0, self.entity)
        guest.put(self.ai + 0xA84, self.settings)
        for at, its in ((0x16C, self.ai), (0x19C, self.navigation), (0x148, self.moves), (0x1A0, self.colliders), (0x60, room(0x10))):
            guest.put(self.entity + at, its)
        self.handle = room(0xC)
        guest.put(self.handle + 4, 9, self.other)
        guest.put(self.moves, 0x6D587C, 0, self.entity)
        guest.put(self.entity + 0x15C, now["animations"][0])
        guest.put(now["animations"][0] + 0x30, room(4))
        guest.new_name(now["animations"][0] + 0x34, b"relax")
        guest.put(self.other + 0x15C, now["animations"][1])
        guest.put(self.statue + 0x15C, now["animations"][2])
        guest.put(self.chase + 0xC, self.entity)
        self.joint, self.parent, self.item = room(0x74), room(0x74), room(0x2C8)
        guest.put(self.joint, self.parent)
        object_, skeleton = room(0x53C), room(0x2C)
        guest.put(self.item + 0x44, object_)
        guest.put(object_ + 0x3C, skeleton)
        guest.put(skeleton + 0xC, lists := room(8), lists + 4, 1)
        guest.put(lists, self.joint, guest.hash_of(b"C01_Ball_SKN"))
        held = room(0x1B4)
        guest.put(held + 0xF0, self.item)
        self.model = room(0x40)
        guest.put(self.model + 0x30, held)

    def scene(self, plays, busy, x, y, z, angle, her, her_x, statue):
        now.update(plays={"ball": plays, "feet": "relax", "statue": "relax"}, busy=busy, target=self.her if her else 0, statue=self.statue if statue else 0, asked=None, when=None)
        for whom, there in ((self.entity, (x, y, z)), (self.her, (her_x, 0, 0)), (self.other, (0, 0, 0))):
            for i, value in enumerate(there):
                guest.put(whom + 0x70 + 0x10 * i, value)
            guest.put(whom + 0xA4, 0, angle if whom == self.entity else 0, 0)
            guest.put(whom + 0xBC, 1)
            uc.mem_write(whom + 0x1C4, bytes([whom == self.entity]))
        guest.put(self.entity + 0x160, 0)

    def around(self, has_other, shape, least, most, left, right, left_x, right_x):
        guest.put(self.ai + 0xAE4, self.handle if has_other else 0)
        guest.put(self.other + 0x15C, now["animations"][1] if has_other != 2 else 0)
        now["shape name"], now["ends"] = guest.new_name(room(4), b"within") if shape else 0x7049F8, (least, most)
        guest.put(self.ai + 0x92C, left_x)
        guest.put(self.ai + 0x93C, right_x)
        uc.mem_write(self.ai + 0x928, bytes([left]))
        uc.mem_write(self.ai + 0x938, bytes([right]))

    def creatures(self):
        for name, its in (("ball", self.entity), ("feet", self.other)):
            out.append(f"{name} {byte(its + 0x1C4)} at {row(word(its + 0x70 + 0x10 * i) for i in range(3))} turned {row(guest.words(its + 0xA4, 3))}")

    def do(self, what, *given):
        ai, attack, entity = self.ai, self.attack, self.entity
        shows = False
        if what == "moves":
            now["moves"] = given
        elif what == "settings":
            at = room(0x354)
            guest.put(0x77C4A0 + 8, 0x390094)
            for sets_up, its in ((0x437F40, at + 0x194), (0x437FCC, at + 0x228), (0x43805C, at + 0x2B8)):
                guest.new_name(its + 0x70, b"")
                guest.put(its + 0x24, guest.name(b""))
                guest.put(its + 0x18, 0, guest.ALLOCATOR, guest.name(b""), guest.name(b""))
                guest.put(its + 0x14, 4, 0, guest.ALLOCATOR)
                guest.call(sets_up, at)
                preset = word(word(its + 8))
                out.append(f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {word(its + 0x68):x} presets {word(its + 0xC)}")
                out.append(f"preset {row(guest.words(preset + 0x18, 10))} {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)}")
            its = answers(0x4324C0, 0)
            out.append(f"jump '{guest.said(its + 0x84)}' {word(its + 0x88)} {byte(its + 0x8C)} {byte(its + 0x8D)}")
        elif what == "scene":
            self.scene(ACTIONS[given[0]], *given[1:])
        elif what == "around":
            self.around(*given)
        elif what == "begins":
            guest.call(0x3A33A8, attack)
            shows = True
            out.append(f"rams {word(attack + 0x14)} goes back {row(guest.words(attack + 0x18, 3))}")
        elif what == "rams":
            guest.call(0x3A2630, attack, entity)
        elif what == "there":
            if now["when"]:
                guest.call(now["when"][1], now["when"][0], entity)
        elif what == "met":
            guest.put(attack + 0x18, given[0])
            before = word(entity + 0xA8)
            guest.call(0x3A2760, attack, entity)
            if word(entity + 0xA8) != before and not any(line.startswith("order") for line in out):   # to be turned is an order too, to look there (in 0x1D7200)
                out.append(f"order 1 look {bits(1 if real(word(entity + 0xA8)) > 0 else -1):x} 0 0 how {bits(9):x} place {row([bits(7)] * 3)} when 2")
            shows = True
        elif what == "over":
            uc.mem_write(ai + 0x974, bytes([given[0]]))
            guest.put(attack + 0x14, given[1])
            now["asked"] = given[2] or None
            guest.call(0x3A2A94, attack)
            shows = True
            out.append(f"rams {word(attack + 0x14)}")
        elif what == "takes off":
            guest.call(0x3B0FD0, self.jump)
            shows = True
        elif what == "comes down":
            inside, jumps, is_over, before, side, now["safe"], has_life, until, hurt, asked = given
            uc.mem_write(ai + 0x974, bytes([inside]))
            guest.put(self.jump + 0x14, jumps, is_over, before, side)
            guest.put(self.her + 0x12C, self.touched if has_life else 0)
            uc.mem_write(self.jump_so + 0x8C, bytes([until]))
            uc.mem_write(self.part + 0xD4, bytes([hurt]))
            now["asked"] = asked or None
            guest.call(0x3B116C, self.jump)
            shows = True
            out.append(f"jumps {word(self.jump + 0x14)} {byte(self.jump + 0x18)} {row(guest.words(self.jump + 0x1C, 2))}")
            guest.call(0x3B18A8, self.jump)
            out.append(f"begins {word(self.jump + 0x14)} {byte(self.jump + 0x18)} {row(guest.words(self.jump + 0x1C, 2))}")
        elif what == "stomp":
            now["plays"]["feet"] = ACTIONS[given[0]]
            guest.call(0x5BEEF8, self.stomp, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "waves":
            uc.mem_write(self.jump_so + 0x8D, bytes([1]))
            guest.call(0x3B17A0, self.jump)
            guest.call(0x3C3BC0, self.stomp)
        elif what == "ends":
            now["asked"] = given[0] or None
            guest.call(0x3A2C84, attack)
        elif what == "arena":
            out.append(f"in the arena {answers(0x2E8DAC, ai)}")
        elif what == "feet":
            guest.call(0x3C2F44, ai, guest.new_name(room(4), b"mb2stunned" if given[0] else b""))
            shows = True
        elif what == "event":
            guest.call(0x3C3348, ai, given[0], 0)
            shows = True
        elif what in ("hit", "ignores"):
            kind, awake, kinds, by, by_x, in_air, touched = given
            guest.new_name(self.kind, (b"", b"intro", b"Character")[kind])
            uc.mem_write(ai + 0xAE8, bytes([awake]))
            uc.mem_write(self.moves + 0x81, bytes([in_air]))
            hit = room(0x80)
            guest.put(self.her + 0x70, by_x)
            guest.put(hit + 8, self.her if by else 0)
            guest.put(hit + 0x20, self.touched if touched else 0)
            guest.put(hit + 0x64, kinds)
            if what == "hit":
                out.append(f"answer {answers(0x3C36B8, ai, hit)}")
                out.append(f"awake {byte(ai + 0xAE8)}")
                shows = True
            else:
                out.append(f"ignores {answers(0x5C9400, self.settings, entity, hit)}")
        elif what == "step":
            uc.mem_write(ai + 0xAE8, bytes([given[0]]))
            now["touches"] = int(abs(real(given[1])) < 110)
            uc.reg_write(S0, bits(1 / 30))
            guest.call(0x3C3518, ai)
            out.append(f"awake {byte(ai + 0xAE8)}")
        elif what == "box":
            guest.put(entity + 0xCC, *given[:3])
            guest.put(entity + 0xD8, given[3])
            guest.call(0x5C946C, self.settings, entity, at := room(0x18))
            out.append(f"box {row(guest.words(at, 6))}")
        elif what == "roll":
            looked, before, radius = given[:3]
            guest.put(self.moves + 0x3E4, *given[3:6], looked)
            guest.put(self.moves + 0x68, before)
            guest.put(entity + 0xC0, radius)
            guest.put(entity + 0x160, self.model)
            now["master"] = given[6:22]
            guest.put(self.item + 0x48, *given[22:38])
            guest.put(self.item + 0xA0, 4)                        # its matrix is known
            guest.put(self.parent + 0xC, *given[38:54])
            guest.call(0x38FDA4, self.moves)
            out.append(f"rolled {row(guest.words(self.moves + 0x3E4, 4))}")
            out.append(f"~{row(guest.words(now['pose'], 16))}")
        elif what == "chase":
            guest.put(self.chase + 0x5C, *(guest.name((b"", b"jumpfront", b"nothing")[each]) for each in given))
            guest.call(0x2990E4, self.chase)
            out.append(f"ways {row(guest.words(self.chase + 0x68, 9))}")
        if shows:
            self.creatures()
        done = out[:]
        out.clear()
        return done


def turned_and_put(rng, far):
    x, y, z = (rng.uniform(-3, 3) for _ in range(3))
    turn = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
    for (a, b), angle in zip(((1, 2), (0, 2), (0, 1)), (x, y, z)):
        for each in turn:
            each[a], each[b] = each[a] * math.cos(angle) - each[b] * math.sin(angle), each[a] * math.sin(angle) + each[b] * math.cos(angle)
    return [bits(value) for each in turn for value in (*each, rng.uniform(-far, far))] + [0, 0, 0, bits(1)]


def requests(rng):
    a = rng.choice
    yield ("settings",)
    for _ in range(1500):
        x = rng.uniform(-900, 900)
        her_x = x + rng.uniform(-900, 900) if rng.random() < 0.9 else x
        plays = a((5, 5, 5, 5, 0, 2, 3, 4, 1))
        yield ("scene", plays, int(plays != 0 and rng.random() < 0.1), bits(x), bits(rng.uniform(-900, 900)), bits(rng.uniform(-90, 90)), bits(rng.uniform(0.2, 3) * a((1, -1)) if rng.random() < 0.95 else 0), int(rng.random() < 0.95), bits(her_x),
               int(rng.random() < 0.9))
        near = a((100, 159, 160, 161, 800, -100, 0))
        ends = x - (near if rng.random() < 0.5 else 1500), x + (near if rng.random() < 0.5 else 1500)
        ends = sorted(round(each) for each in ends)
        landmarks = [bits(each + a((0, 0, -200, 200))) for each in (x - a((100, 159, 1500, 900)), x + a((100, 159, 1500, 900)))]
        yield ("around", a((1, 1, 1, 1, 1, 1, 0, 2)), int(rng.random() < 0.8), bits(ends[0]), bits(ends[1]), int(rng.random() < 0.6), int(rng.random() < 0.6), *landmarks)
        what = a(("takes off", "takes off", "comes down", "comes down", "comes down", "comes down", "stomp", "waves", "begins", "rams", "met", "met", "met", "met", "over", "over", "ends", "arena", "feet", "feet", "feet", "event", "hit", "hit", "hit", "ignores", "ignores", "step", "box", "roll", "roll", "chase"))
        if what in ("begins", "rams", "arena"):
            yield (what,)
            yield ("there",)
        elif what == "met":
            yield what, bits(a((0, 1, -1)) * rng.uniform(0, 600))
        elif what == "over":
            yield what, int(rng.random() < 0.9), a((1, 2, 2, 3, 5)), a((0, 0, 0, 2, 5, 0xFFFFFFFF))
            yield ("there",)
        elif what == "ends":
            yield what, a((0, 0xFFFFFFFF, 1, 2, 3))
        elif what == "comes down":
            sides = lambda: bits(a((0, 1, -1)))                                          # noqa: E731
            yield (what, int(rng.random() < 0.9), a((1, 2, 5, 6, 7)), int(rng.random() < 0.1), sides(), sides(), int(rng.random() < 0.1), int(rng.random() < 0.95), int(rng.random() < 0.3), int(rng.random() < 0.5),
                   a((0, 0, 1, 2, 0xFFFFFFFF)))
        elif what == "stomp":
            yield what, a((0, 13, 13, 7))
        elif what in ("takes off", "waves"):
            yield (what,)
        elif what == "feet":
            yield what, int(rng.random() < 0.3)
        elif what == "event":
            yield what, a((92, 193, 193, 91, 27))
        elif what in ("hit", "ignores"):
            yield what, a((0, 1, 2, 2, 2)), int(rng.random() < 0.4), a((1 << 4, 1 << 4, 1 << 4, 1, 1 << 24, 1 << 24 | 1 << 4, 1 << 6, 1 << 5)), int(rng.random() < 0.9), bits(her_x), int(rng.random() < 0.15), int(rng.random() < 0.9)
        elif what == "step":
            yield what, int(rng.random() < 0.3), bits(a((0, 50, 100, 109, 111, -109, -111, 300)))
        elif what == "box":
            yield what, *(bits(rng.uniform(0, 900)) for _ in range(3)), bits(rng.uniform(-300, 300))
        elif what == "roll":
            yield (what, bits(rng.uniform(-3, 3)), bits(x + a((0, 1, -1)) * rng.uniform(0, 60)), bits(rng.uniform(50, 200)), *(bits(rng.uniform(-3, 3)) for _ in range(3)), *turned_and_put(rng, 900),
                   *turned_and_put(rng, 900), *turned_and_put(rng, 90))
        elif what == "chase":
            yield what, *(rng.randrange(3) for _ in range(3))


def alike(theirs, ours):
    """All of it to the bit, but for the matrix of the ball's joint, for which ours goes the shorter way of another function. An order is seen when all is done."""
    theirs, ours = (sorted(each, key=lambda line: not line.startswith("order")) for each in (theirs, ours))
    if len(theirs) != len(ours):
        return False
    for a, b in zip(theirs, ours):
        if a[:1] == "~" == b[:1]:
            if any(abs(real(int(x, 16)) - real(int(y, 16))) > 0.002 for x, y in zip(a[1:].split(), b[1:].split(), strict=True)):
                return False
        elif a != b:
            return False
    return True


def main():
    rng = random.Random("arachnus_ball")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each.replace(" ", "_") if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(4):
        theirs = Original()
        theirs.do("moves", *(int(each, 16) for each in send("new", *(bits(rng.uniform(-500, 500)) for _ in range(3)))[0].split()))
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(f"{line[0]}: {' '.join(each.split()[:3])}" for each in wanted)
            if line[0] == "met":
                found["turned back" if any("plays 'attackramwallback'" in each for each in wanted) else "turned" if any("plays 'attackramwall'" in each for each in wanted) else "nothing"] += 1
            if not alike(wanted, got):
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in ("turned back", "turned", "nothing", "over: ball plays 'attackraminit'", "over: feet plays 'mb2relax'", "over: feet plays 'mb2turn'", "feet: feet plays 'intro'", "feet: feet plays 'mb2stunned'",
                 "hit: feet plays 'mb2stunned'", "hit: feet plays 'mb2stunnedback'", "hit: ball plays 'intro'", "hit: answer 1", "hit: answer 7", "ignores: ignores 1", "ignores: ignores 0", "step: ball plays 'intro'",
                 "step: statue plays 'intro'", "event: statue plays 'impacthard'", "ends: sets NumRams ffffffff", "ends: sets NextAttack JUMP", "arena: in the arena", "takes off: ball plays 'attackjumpfront'",
                 "comes down: ball plays 'relax'", "comes down: sets NumRams 1", "comes down: feet plays 'mb2relax'", "stomp: action 'attackstomp'", "waves: wave 'floorshockwave' 42480000"):
        if found[case] < 8:
            raise SystemExit(f"hardly any case of {case}: {found[case]}\n{found}")
    print(f"{count} requests alike; at a wall he turned {found['turned']} times and {found['turned back']} times back")


if __name__ == "__main__":
    main()
