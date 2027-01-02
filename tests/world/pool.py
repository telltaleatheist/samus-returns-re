#!/usr/bin/env python3
"""The part of a pool of acid, ours (src/game/world/hazardous_pool.h) against the original's (0x3A6B98, vtable 0x6D7108): its settings and where the pool stands are drawn, it is told what is kept of the game (0x3A6C40, 0x3A7A74, 0x3A6F54), turned on and off
(0x3A79AC, 0x3A79EC, 0x3A7A94, 0x1732E0, by the entity's own 0x1B9B64), drained and filled (0x3A7340, 0x3A72A4) and stepped (0x3A755C). Compared after each: which scripts are called with what, all that the part keeps, where the pool is, whether its model is there, and what the
blackboard has, which is the original's own (0x114D0C, 0x1C5428, 0x3A7078, 0x1A0A18).

Stood in for: the scripts (0x18406C), the checkpoint (0x1802E0), and the model's own part of being shown, on and put somewhere (0x17334C, 0x173314, 0x154F18, 0x1733B0). Not compared here, though ours has it: the map (0x16BF5C, 0x509054), what the lower screen's menu is told (0x480BD8, 0x478138). Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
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
from life import NAN, S0, bits, byte, guest, real, room, say, uc, word  # noqa: E402

POOL = b"LE_HazarousPool"
KEPT_AS = b"entity_LE_HazarousPool_enabled"
NAMES = {0x70839C: b"GAME", 0x708230: b"", 0x708170: b"DEFAULT", 0x707BFC: b"CurrentDNAMechID", 0x707C00: b"CurrentDNAMechScenario", 0x707C04: b"CurrentDNAMechMax", 0x708508: b"ID", 0x74B870: b"AfterDNAHazardousPoolDrained"}
BOARD = guest.GAME + 0x4A8
found = collections.Counter()

DRAINS = b"generic/drenaje_adn.wav"


def calls_script():
    name, kinds = guest.text_at(guest.arg(0)).decode(), guest.text_at(guest.arg(1)).decode()
    assert kinds == ("sb" if name == "Scenario.EnableHazarous" else "s")
    found[name] += 1
    return say(f"script {name} {guest.text_at(guest.arg(2)).decode()}" + (f" {guest.arg(3)}" if kinds == "sb" else ""), 1)


def keeps():
    assert [guest.arg(3), *guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)] == [1, 0, 1, 0, 1] and guest.text_at(word(guest.arg(2))) == b""
    found["checkpoint"] += 1
    if byte(BOARD + 0x7C):                               # ours is only seen by what it writes
        return 1
    return say(f"keeps {guest.text_at(word(guest.arg(1))).decode()}", 1)


def switches(offset, inside=0):
    def does():
        uc.mem_write(guest.arg(0) + offset - inside, bytes([guest.arg(1)]))
        return 0
    return does


for at in (0x1C5428,):                                   # the blackboard is the original's own here
    uc.hook_del(guest.HOOKS.pop(at))
for at, its in {0x18406C: calls_script, 0x1802E0: keeps, 0x17334C: switches(0xE0), 0x173314: switches(0xE1), 0x154F18: switches(0xE1, 0x10), 0x16BF5C: lambda: 0, 0x509054: lambda: 0, 0x478138: lambda: 0,
                0x1A4D30: lambda: 0, 0x1733B0: lambda: 0, 0x1A5654: lambda: 0, 0x20A154: lambda: 0}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()
panels_noted.listen()


def value_of(section, name):
    """What the original's board has there, with its letter."""
    key = room(4)
    guest.put(key, section)
    guest.call(0x1C5428, BOARD, key)
    its = uc.reg_read(guest.R[0])
    rows, count, data = word(its + 4), word(its + 8), word(its + 0x34 + 0x14)
    for i in range(count):
        hashed, offset, kind = guest.words(rows + 0xC * i, 3)
        if hashed == guest.hash_of(name):
            kind = chr(kind & 0xFF)
            return kind + (str(byte(data + offset)) if kind == "b" else str(word(data + offset)) if kind == "i" else f"'{guest.text_at(data + offset).decode()}'")
    return "-"


class Original:
    def __init__(self, on, model, x, y, *numbers):
        guest.begin()
        panels_noted.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, room(0x400))
        guest.call(0x114D0C, BOARD)
        guest.put(0x76F340, room(0x3000))
        for mask in (0x75DC84, 0x74D914, 0x75760C):       # what a new matrix makes of a place's angles and scale: unknown
            guest.put(mask, 3)
        self.map = room(0x400)
        guest.call(0x3A6B98, 0)
        self.part, self.entity, self.updater, self.held = uc.reg_read(guest.R[0]), room(0x1C8), room(0x80), room(0x1C0)
        guest.put(self.part + 8, self.entity)
        guest.new_name(self.entity + 0x3C, POOL)
        guest.put(self.entity + 0x44, listed := room(4), 1)
        guest.put(listed, self.part)
        guest.put(self.entity + 0x60, self.entity)
        guest.put(self.updater + 0x30, self.held)
        guest.put(self.entity + 0x160, self.updater)
        uc.mem_write(self.held + 0xE0, bytes([on, on]))
        guest.put(self.entity + 0x70, x)
        guest.put(self.entity + 0x80, y)
        uc.mem_write(self.entity + 0x1C4, bytes([on]))
        guest.put(self.part + 0x30, *numbers)
        guest.put(self.part + 0x44, held := room(32), len(DRAINS), 0, 0, guest.hash_of(DRAINS))
        uc.mem_write(held, DRAINS)
        self.slot(0x2C)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)

    def do(self, what, *given):
        if what == "begin" or what == "reset":
            if given[0] < 2:
                key = room(4)
                guest.put(key, guest.SECTION_ID)
                uc.mem_write(value := room(4), bytes([given[0]]))
                guest.call(0x1DB19C, BOARD, key, guest.new_name(room(4), KEPT_AS), value)
            self.slot(0x30) if what == "begin" else self.slot(0x4C, BOARD)
        elif what == "step":
            real(given[0])
            self.slot(0x54)
        elif what == "drain":
            guest.call(0x3A7340, self.part, self.map)
        elif what == "fill":
            guest.call(0x3A72A4, self.part)
        elif what == "activate":
            stream = base.Original.stream(None, bytes([given[0]]) if given[0] < 2 else b"")
            guest.call(0x3A79AC, self.part, stream)
        elif what == "enabled":
            uc.mem_write(self.part + 0x18, bytes([given[0]]))
        elif what == "locked":
            uc.mem_write(BOARD + 0x7C, bytes([given[0]]))
        elif what == "seal":
            for name, text in ((b"CurrentDNAMechID", b"LE_Seal"), (b"CurrentDNAMechScenario", b"s000")):
                key = room(4)
                guest.put(key, guest.hash_of(b"GAME"))
                at = room(16)
                uc.mem_write(at, text)
                holder = room(4)
                guest.put(holder, at)
                guest.call(0x1A0A18, BOARD, key, guest.new_name(room(4), name), holder)
        p = self.part
        words = " ".join(f"{word(p + at):x}" for at in (0x30, 0x34, 0x38, 0x3C, 0x40, 0x70, 0x80, 0x84, 0x88))
        flags = " ".join(str(byte(p + at)) for at in (0x6C, 0x6D, 0x6E, 0x78))
        e = self.entity
        base.out.append(f"part {words} {flags} '{guest.said(p + 0x74)}' at {word(e + 0x70):x} {word(e + 0x80):x} {word(e + 0x90):x} on {byte(e + 0x1C4)} model {byte(self.held + 0xE0)} {byte(self.held + 0xE1)}")
        game = guest.hash_of(b"GAME")
        base.out.append(f"kept {value_of(guest.SECTION_ID, KEPT_AS)} {value_of(game, b'CurrentDNAMechID')} {value_of(game, b'CurrentDNAMechScenario')} {value_of(game, b'CurrentDNAMechMax')}")
        done = base.out + sounds_noted.said() + [panels_noted.said()]
        base.out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield "seal",
    yield a((("begin", 2), ("begin", 2), ("begin", 1), ("begin", 1), ("begin", 0)))
    for _ in range(rng.randrange(6, 40)):
        what = a(("step",) * 12 + ("drain", "drain", "fill", "activate", "reset") + ("enabled", "locked") * (rng.random() < 0.3))
        if what == "step":
            yield what, a((bits(1 / 30), bits(1 / 30), bits(1 / 60), bits(0.25), bits(1), 0, NAN if rng.random() < 0.02 else bits(0.5)))
        elif what in ("activate", "reset"):
            yield what, rng.randrange(3)
        elif what in ("enabled", "locked"):
            yield what, rng.randrange(2)
        else:
            yield (what,)


def main():
    rng = random.Random("pool")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(400):
        a = rng.choice
        first = (rng.random() < 0.8, 1, bits(rng.uniform(-9000, 9000)), bits(rng.uniform(-9000, 9000)), a((0, 0, bits(3))), bits(a((200, 200, 20, 5))), bits(a((10, 10, 37.5, 0))), bits(a((10, 10, 100, 0.3))), bits(a((4, 4, 1, 0.1, 0))))
        theirs = Original(*(int(each) for each in first))
        history = [("new", *first)]
        send("new", *(int(each) for each in first))
        for line in requests(rng):
            history.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            if wanted != got:
                raise SystemExit(f"request {count}, {line}, after {history[-8:]}\n  original {wanted}\n  ours     {got}")
    for each, least in {"checkpoint": 40, "CurrentScenario.OnHazarousPoolDrain": 40, "Scenario.EnableHazarous": 400, "fill": 100}.items():
        if found[each] < least:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['checkpoint']} pools drained, {found['fill']} times filled")


if __name__ == "__main__":
    main()
