#!/usr/bin/env python3
"""The life part, ours (src/game/world/life_component.h, item_life.h) against the original's, of a character (0x3B6ABC) and of a thing (0x3351C4): how life is set, taken
and given (0x2C1E80, 0x2C0FBC, 0x2C1EE0, 0x2C0EE4, 0x2C0F78, 0x2C1028, 0x2C1348), its end and what brings it back (0x2C2084, 0x2C0FE4, 0x2C1CA0, 0x2C1E6C), its step
(0x2C1D88, 0x3B6A58), what files, scripts and actions ask of it (0x2C2388, 0x2C2114, 0x2C17F8, the four functions of 0x2C1418), and a hit on a thing (0x334FFC, 0x5C3B68).
Each request comes to a part whose fields were drawn, among them the borders that the code compares with. After it all that the part keeps is compared.

Stood in for: the action's tags (0x1ED38C), the inventory's amounts, who plays (0x1A5654), the colliders going in and out (0x35ECA0, 0x35EF70), where it was made
(0x2C1148) and the calls that every part has (0x249A14). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

NAMES = {0x70885C: b"MaxLife", 0x708698: b"IsDead", 0x70810C: b"CurrentLife", 0x708110: b"CurrentLifePct", 0x708CA8: b"SetDamageFXOffset", 0x708CAC: b"SetDefaultImpactNode",
         0x70862C: b"InitFromInventory", 0x7086D4: b"ITEM_MAX_LIFE", 0x7086C4: b"ITEM_CURRENT_LIFE", 0x708550: b"Ignore Damage", 0x708554: b"Ignore Death",
         0x7087A4: b"Launch Dead Animation", 0x708C88: b"Set Player As Instigator", 0x7081F8: b"DROP"}
FUNCTIONS = {"SetOnDamageCallback": 0x2C194C, "SetInvulnerableWithReaction": 0x2C1C44, "SetInvulnerable": 0x2C110C, "SetInvulnerableFor": 0x2C17BC, "AddDamageSource": 0x3349CC}
WEAPONS = ("POWER_BEAM", "MISSILE", "SCREW_ATTACK", "ELECTRIC_MELEE", "PLASMA_BEAM", "ALL", "NOTHING", "POWER_BEAM|BOMB")
KINDS = (0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x400, 0x2000, 0x4000, 0x8000, 0x1000000)
ASKED = guest.RETURN + 0x900
S0 = guest.arm.UC_ARM_REG_S0
out, amounts, tags, found = [], {}, set(), collections.Counter()
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]   # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                 # noqa: E731


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def real(value):
    uc.reg_write(S0, value)
    return value


def say(line, answer=0):
    out.append(line)
    return answer


def deleted():
    uc.mem_write(guest.arg(0) + 0x40, b"\1")
    return 0


for each in (0x1D1240, 0x1D1318, 0x1B3180):             # texts out of a stream, and names that go: here the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1BEDB4: lambda: guest.allocate(guest.arg(0)), 0x30490C: lambda: 0,
                0x1ED38C: lambda: int(guest.said(guest.arg(1)) in tags), 0x368CD8: lambda: int(guest.said(guest.arg(1)) in amounts),
                0x1C895C: lambda: real(amounts.get(guest.said(guest.arg(1)), 0)), 0x1A5654: lambda: player, 0x2C1148: lambda: 0,
                0x35ECA0: lambda: say("into the space"), 0x35EF70: lambda: say("out of the space"), 0x249A14: lambda: 2, 0x1E9878: lambda: 0, 0x1D71EC: deleted,
                ASKED: lambda: say(f"asked {word(guest.arg(1) + 4):x}", guest.arg(0))}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def hears(address, what):
    uc.hook_add(guest.UC_HOOK_CODE, lambda *_: out.append(what()), begin=address, end=address)


def died():
    hit = guest.arg(2)
    return f"died {guest.arg(1)} {int(word(hit + 8) == player)} {byte(hit + 0x1C)}"


hears(0x2C1CA0, died)
hears(0x2C1E6C, lambda: f"alive {guest.arg(1)}")
hears(0x2C0F74, lambda: f"lost all of {uc.reg_read(S0):x} {word(guest.arg(1) + 4):x}")


class Original:
    def __init__(self, kind):
        global player
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        self.kind, self.entity, self.colliders, self.items = kind, room(0x1C8), room(0x94), room(0x64)
        player = room(0x1C8)
        size, constructor, table = (0xC8, 0x3351C4, 0x6D1F14) if kind == "item" else (0xC0, 0x3B6ABC, 0x6D80C0)
        self.part, own, self.settings = room(size), room(0x100), room(0x60)
        guest.call(constructor, self.part)
        uc.mem_write(own, bytes(uc.mem_read(table, 0xB8)))
        if kind != "item":
            guest.put(own + 0x8C, 0)
        guest.put(self.part, own)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        if kind == "item":
            guest.put(self.part + 0xC0, self.settings)
        uc.mem_write(self.entity + 0x1C4, b"\1")
        self.texts = bytes(uc.mem_read(self.part + 0x5C, 0x28))

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def stream(self, data):
        at = room(0x24)
        guest.call(0x1D13D4, at)
        if data:
            uc.mem_write(filled := room(len(data)), data)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, filled, len(data), 1)
        return at

    def do(self, what, *given):
        part, answers = self.part, None
        if what == "poke":
            uc.mem_write(part + 0x5C, self.texts)
            for offset, value in zip((0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50, 0x51, 0x54, 0x58, 0x84, 0x94, 0xB0), given):
                uc.mem_write(part + offset, bytes([value]) if offset in (0x40, 0x48, 0x50, 0x51, 0x84, 0xB0) else struct.pack("<I", value))
        elif what == "around":
            which, most, life = given
            tags.clear(), amounts.clear()
            tags.update(text for bit, text in ((1, "Ignore Damage"), (2, "Ignore Death")) if which & bit)
            amounts.update({name: value for bit, name, value in ((16, "ITEM_MAX_LIFE", most), (32, "ITEM_CURRENT_LIFE", life)) if which & bit})
            guest.put(self.entity + 0x1A0, self.colliders if which & 4 else 0)
            guest.put(self.entity + 0x18C, self.items if which & 8 else 0)
            animation = room(0x34)
            guest.put(self.entity + 0x15C, animation)
        elif what in ("life", "most", "step"):
            real(given[0])
            self.slot({"life": 0x80, "most": 0x84, "step": 0x54}[what], *([1] if what == "life" else []))
        elif what in ("gain_part", "lose", "lose_part"):
            real(given[0])
            guest.call({"gain_part": 0x2C0EE4, "lose": 0x2C0F78, "lose_part": 0x2C1028}[what], part)
            answers = uc.reg_read(guest.R[0])
        elif what == "die":
            self.slot(0x88, given[0] & 1, given[0] >> 1 & 1)
        elif what == "lose_to":
            hit = room(0x80)
            guest.put(hit + 4, given[0])
            answers = self.slot(0x94, hit)
        elif what in ("renew", "level"):
            self.slot({"renew": 0x34, "level": 0x50}[what])
        elif what == "params":
            guest.put(self.entity + 0x16C, ai := room(0x820) if given[1] else 0)
            if ai:
                guest.put(ai + 0x814, room(4) if given[1] > 1 else 0)
            self.slot(0x20, self.stream(struct.pack("<I", given[0])))
            guest.put(self.entity + 0x16C, 0)
        elif what == "lets":
            answers = self.slot(0x90, 0, given[0], 0)
        elif what == "event":
            kind, *said = given
            values, rows, data = room(0x54), room(0x18), b""
            for name, value in zip((b"Launch Dead Animation", b"Set Player As Instigator"), said):
                if value != 2:
                    guest.put(rows + 0xC * len(data), guest.hash_of(name), len(data), ord("b"))
                    data += bytes([value])
            guest.put(values, rows, len(data))
            uc.mem_write(values + 0x30, bytes(uc.mem_read(self.stream(data), 0x24)))
            self.slot(0x74, kind, values)
        elif what == "call":
            name, from_file, data = given
            call = room(0x34)
            guest.new_name(call + 4, name.encode())
            uc.mem_write(call + 8, bytes(uc.mem_read(self.stream(data), 0x24)))
            uc.mem_write(call + 0x30, bytes([from_file]))
            if not from_file:
                guest.call(0x1D1240, call + 8, 0, 0)
            answers = self.slot(0x6C, call)
            size = word(call + 8 + 0x18)
            out.append(f"answers {answers} {bytes(uc.mem_read(word(call + 8 + 0x14), size)).hex() if size else ''}")
            answers = None
        elif what == "function":
            stream = self.stream(given[2])
            guest.call(0x1D1240, stream, 0, 0)                      # as who calls a function by its name does
            guest.call(FUNCTIONS[given[0]], part, stream)
        elif what == "factors":
            guest.put(self.settings + 0x30, *given)
        elif what == "item_hit":
            how, open_to, kinds, damage = given
            entity, hit = self.entity, room(0x80)
            uc.mem_write(entity + 0x40, bytes([how & 1]))
            uc.mem_write(entity + 0x1C4, bytes([how >> 1 & 1]))
            uc.mem_write(part + 0x18, bytes([how >> 2 & 1]))
            uc.mem_write(entity + 0x120, bytes([how >> 3 & 1]))
            guest.put(part + 0xB4, open_to, how >> 5 & 1, ASKED if how & 16 else 0)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x64, kinds)
            answers = self.slot(0x8C, hit)
            out.append(f"answers {answers} {word(hit + 4):x} {byte(entity + 0x40)}")
            answers = None
        if answers is not None:
            out.append(f"answers {answers}")
        w, text = lambda offset: f"{word(part + offset):x}", lambda offset: guest.text_at(word(part + offset)).decode()   # noqa: E731
        out.append(f"part {w(0x34)} {w(0x38)} {w(0x3C)} {byte(part + 0x40)} {w(0x44)} {byte(part + 0x48)} {w(0x4C)} {byte(part + 0x50)} {byte(part + 0x51)} {w(0x54)} {w(0x58)} "
                   f"'{text(0x5C)}' '{text(0x70)}' {w(0x88)} {w(0x8C)} {w(0x90)} {w(0x94)} {byte(part + 0xB0)}")
        if self.kind == "item":
            out.append(f"open to {w(0xB4)}")
        done = out[:]
        out.clear()
        return done


NAN, LEAST = 0x7FC00000, 0x34000000
LIVES = tuple(map(bits, (0, 1, 30, 99, 99, 100, 0.5, -1))) + (0x80000000, LEAST, LEAST - 1, 1, NAN)
TIMES = tuple(map(bits, (0, 0, 0, 1 / 60, 0.5, 1 / 30, -1))) + (NAN,)


def requests(rng, item):
    a = rng.choice
    yield "poke", a(LIVES), a(LIVES), a(TIMES), a((0, 0, 1)), a(TIMES), a((0, 0, 0, 1)), a(TIMES), a((0, 1)), a((0, 1, 1, 1, 2, 2)), a(TIMES), a(TIMES), a((0, 1)), a(TIMES), a((0, 1))
    yield "around", rng.randrange(64) & a((60, 61, 62, 63)), a(LIVES), a(LIVES)
    if item:
        yield "factors", *(bits(a((1, 1, 0, 2, 0.3, rng.random()))) for _ in range(12))
        for _ in range(3):
            how = a((6, 6, 22, 54, 54, 54, rng.randrange(64)))
            yield "item_hit", how, a((0xFFFFFFFF, 1, 4, 0x8C, 0)), sum({a(KINDS) for _ in range(a((1, 1, 2, 4)))}), a(LIVES)
        yield "function", "AddDamageSource", 1, a(WEAPONS).encode() + b"\0"
    for _ in range(4):
        what = a(("life", "most", "die", "lose_to", "lose_to", "lose_to", "step", "step", "gain_part", "lose", "lose_part", "renew", "level", "params", "lets", "event", "call", "call", "function"))
        if what in ("life", "most", "lose_to", "lose"):
            yield what, a(LIVES)
        elif what == "params":
            yield what, a(LIVES), rng.randrange(3)
        elif what in ("gain_part", "lose_part"):
            yield what, a((bits(0.25), bits(0.1), bits(1), bits(-1), 0, NAN))
        elif what == "step":
            yield what, a((bits(1 / 60), bits(1 / 30), bits(0.5)))
        elif what == "die":
            yield what, rng.randrange(4)
        elif what == "lets":
            yield what, a(KINDS)
        elif what == "event":
            yield what, a((35, 35, 35, 36)), rng.randrange(3), rng.randrange(3)
        elif what == "call":
            name, data = a((("MaxLife", b""), ("IsDead", b""), ("CurrentLife", b""), ("CurrentLifePct", b""), ("CurrentLifePct", b""), ("SetDamageFXOffset", struct.pack("<3f", 1, -2, 3.5)),
                            ("SetDamageFXOffset", b""), ("SetDefaultImpactNode", b"DC_Head\0"), ("InitFromInventory", b""), ("InitFromInventory", b""), ("NoSuch", b"")))
            yield what, name, a((0, 0, 1)) if name[0] not in "S" else a((0, 1, 1)), data
        elif what == "function":
            name = a(tuple(FUNCTIONS)[:4])
            yield what, name, 1, b"OnHurt\0" if name[3] == "O" else struct.pack("<f", 0.75) if name[-1] == "r" else bytes([a((0, 1))])
        else:
            yield (what,)


def main():
    rng = random.Random("life")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for kind in ("character", "item"):
        theirs = Original(kind)
        said = [theirs.do("nothing"), send("new", kind)]
        if said[0] != said[1]:
            raise SystemExit(f"a new {kind}\n  original {said[0]}\n  ours     {said[1]}")
        top = guest.top
        for _ in range(1500):
            guest.top = top
            for line in requests(rng, kind == "item"):
                wanted, got = theirs.do(*line), send(*line)
                count += 1
                found.update([(kind, line[0])] + [each.split(" ")[0] for each in wanted if each[:4] != "part"])
                if wanted != got:
                    raise SystemExit(f"{kind}, request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("died", "alive", "lost", "asked", "into", "out"):
        if found[each] < 40:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['died']} deaths, {found['alive']} times alive again")


if __name__ == "__main__":
    main()
