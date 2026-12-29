#!/usr/bin/env python3
"""The acid tsumuri, ours (src/game/world/continuous_drool.h, src/game/behavior/path_behaviors.h) against the original's: the part that leaves a trail for as long as the action says so (0x3D762C, with 0x3D6ED8 that
makes one, 0x3D7338 that has it go along and 0x2E0830 that makes its line longer; 0x3D6E2C as it goes in the store), and the two nodes that its tree alone has: whether its path goes on that far (0x291148 with 0x5A07C0), and
waiting until it went so far (0x28DC64, 0x28DA54, 0x28DAE8, 0x28DAE0, 0x28DBE4). Steps, places, angles, paths, and what the action says are drawn. Three trails can be made, then no more.

Stood in for: what `tsumuri_trail` names, the trail that is made (0x1C8540) and put somewhere (0x1D73E0), how its line begins (0x2E09AC), its effect (0x26A488, 0x1C5C40, 0x17FF4C, 0x5814E8's place in the table), what the action
says (0x5B33F8, 0x1D1240, 0x1D1230), and that the movement tells of its steps (0x2B90FC, 0x2BA5B8). It has no model here: that the effect is at its joint is seen in `acid_tsumuri_in_play`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsumuri_trail  # noqa: E402
from tsumuri_trail import S0, bits, byte, guest, now, out, room, uc, word  # noqa: E402

COLLISION, ACID_COLLISION, UNSEEN, TRAILS = 0x7942B8, 0x794344, guest.RETURN + 0xA40, 3
found = collections.Counter()


def makes():
    self = Original.now
    if guest.said(guest.arg(2)) != "drool":
        raise SystemExit("another thing is made")
    if len(self.trails) == TRAILS:
        return 0
    entity, line, effects, effect = room(0x1C8), room(0x114), room(0x100), room(0x20)
    guest.put(entity + 0x1A0, line)
    guest.put(entity + 0x194, effects)
    guest.put(effect, table := room(0x60))
    guest.put(table + 0x44, UNSEEN)
    guest.new_name(line + 0x10C, b"")
    now["is"][line] = (COLLISION, ACID_COLLISION)
    self.trails.append({"entity": entity, "line": line, "effects": effects, "effect": effect, "on": 0, "born": 1, "unseen": 1})
    return entity


def put_at():
    for offset, value in zip((0x70, 0x80, 0x90), guest.words(guest.arg(1), 3)):
        guest.put(guest.arg(0) + offset, value)
    return 0


def begins():
    line, name, kind = guest.arg(0), guest.said(guest.arg(1)), guest.said(guest.arg(2))
    layers = word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4)
    if (name, kind, layers) != ("electrify", "electrify", 0x100):
        raise SystemExit(f"the line begins otherwise: {name} {kind} {layers:x}")
    node = room(12)                                  # what is left of it but the collider: two corners, one speed
    guest.put(node, word(line + 0xE8))
    guest.put(line + 0x98, 1, node, node, 0x10, guest.ALLOCATOR, Original.now.held)
    guest.put(line + 0xB0, corners := room(12 * 64), 2, 64, 4, 0x0701, guest.ALLOCATOR)
    guest.put(corners, *[0] * 6)
    return 0


def of(key, at):
    return next(each for each in Original.now.trails if each[key] == at)


def effect():
    return of("effects", guest.arg(0))["effect"] if guest.said(guest.arg(1)) == "trail" else 0


def enables():
    of("effects", guest.arg(0))["on"] = guest.arg(2)
    if guest.arg(3):
        raise SystemExit("it begins from its start")
    return 0


def activates():
    its = of("effects", guest.arg(0))
    its["born"] = guest.arg(2)
    its["on"] |= guest.arg(2)
    return 0


def unseen():
    of("effect", guest.arg(0))["unseen"] = guest.arg(1)
    return 0


def tag():
    return now["tag"] if guest.said(guest.arg(1)) == "Tsumuri Activate Acid" else 0


def seeks():
    now["read"] = guest.arg(1)
    return 0


def reads():
    guest.put(guest.arg(1), now["read"])             # each value's place is the value
    return 4


for each, its in {0x1C8540: makes, 0x1D73E0: put_at, 0x2E09AC: begins, 0x26A488: effect, 0x1C5C40: enables, 0x17FF4C: activates, UNSEEN: unseen, 0x5B33F8: tag, 0x1D1240: seeks, 0x1D1230: reads,
                  0x2B90FC: lambda: 0, 0x2BA5B8: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(tsumuri_trail.Original):
    now = None

    def __init__(self):
        super().__init__()
        Original.now = self
        for at, text in {0x73F104: b"Tsumuri Activate Acid", 0x73F108: b"DissolveSpeed", 0x73F10C: b"WaitTime", 0x708218: b"electrify", 0x708C98: b"POLYCOLLECTION2D", 0x708230: b""}.items():
            guest.new_name(at, text)
        guest.put(0x76F260, room(0x10))              # the classes, which are asked for nothing here
        guest.put(self.entity + 0x15C, room(0x40))

    def drool_says(self):
        its = self.part
        handle = word(its + 0x3C)
        which = next((i for i, each in enumerate(self.trails) if handle and word(handle + 8) == each["entity"]), -1)
        out.append(f"drool {which} {byte(its + 0x58)} " + " ".join(f"{word(its + at):x}" for at in (0x40, 0x44, 0x48, 0x4C, 0x50, 0x54, 0x5C, 0x60, 0x64, 0x68, 0x6C)))
        for each in self.trails:
            entity, line, speeds = each["entity"], each["line"], []
            node = word(line + 0x9C)
            while node:
                speeds.append(word(node))
                node = word(node + 4)
            corners = [guest.words(word(line + 0xB0) + 12 * i, 2) for i in range(word(line + 0xB4))]
            out.append("trail " + " ".join(f"{word(entity + at):x}" for at in (0x70, 0x80, 0x90)) + f" lasts {word(line + 0xE4):x} {word(line + 0xE8):x} began " + " ".join(f"{word(line + at):x}" for at in (0xEC, 0xF0, 0xF4))
                       + " line" + "".join(f" {value:x}" for corner in corners for value in corner) + " speeds" + "".join(f" {value:x}" for value in speeds)
                       + f" '{guest.said(line + 0x10C)}' on {each['on']} {each['born']} {each['unseen']} sleeps {byte(entity + 0x1C5)}")

    def stand(self, place, angles=(0, 0, 0)):
        for offset, value in zip((0x70, 0x80, 0x90), place):
            guest.put(self.entity + offset, value)
        guest.put(self.entity + 0xA4, *angles)
        guest.put(self.entity + 0xBC, 3)

    def do(self, what, *given):
        if what == "path":
            tsumuri_trail.tsumuri.Original.do(self, what, *given)
        elif what == "new":
            self.trails, self.part, settings = [], room(0x70), room(0x3C)
            guest.call(0x3D7908, self.part)
            guest.put(self.part + 0x60, 0)
            guest.put(self.part + 0x68, 0)
            guest.put(self.part + 8, self.entity)
            guest.put(self.part + 0x30, settings)
            guest.new_name(settings + 0x30, b"trail")
            guest.new_name(settings + 0x34, b"drool")
            guest.put(settings + 0x38, given[0])
            self.drool_says()
        elif what == "drools":
            delta, how, speed, wait, *numbers = given
            self.stand(numbers[:3], numbers[3:])
            uc.mem_write(self.entity + 0x1C5, bytes([how >> 1 & 1]))
            entries = []
            for name, value, there, whole in ((0x73F108, speed, 4, 16), (0x73F10C, wait, 8, 32)):
                if how & there:
                    entries += [word(word(name) + 0x10), int(real(value)) if how & whole else value, ord("i") if how & whole else ord("f")]
            guest.put(tag_at := room(0x80), at := room(0x40), len(entries) // 3)
            guest.put(at, *entries) if entries else None
            now["tag"] = tag_at if how & 1 else 0
            handle = word(self.part + 0x3C)
            if how & 64 and handle:
                uc.mem_write(word(handle + 8) + 0x1C5, b"\1")
            uc.reg_write(S0, delta)
            guest.call(0x3D762C, self.part)
            self.drool_says()
        elif what == "away":
            guest.call(0x3D6E2C, self.part)
            self.drool_says()
        elif what == "space":
            how, now["onward"], needed, *at = given
            guest.put(self.entity + 0x16C, self.ai if how & 1 else 0)
            guest.put(self.entity + 0x148, self.moves if how & 2 else 0)
            guest.put(self.moves + 0x28, settings := room(0x100))
            uc.mem_write(settings + 0xDB, b"\1")
            guest.put(self.moves + 0x260, *at)
            guest.put((node := room(0x20)) + 0xC, self.entity)
            guest.put(node + 0x1C, needed)
            guest.call(0x291148, node)
            out.append(f"space {uc.reg_read(guest.R[0]) & 0xFF}")
        else:
            if what == "waits":
                self.node = room(0x48)
                guest.call(0x28DE40, self.node)
                guest.put(self.node + 0xC, self.entity)
                guest.put(self.node + 0x18, given[0])
                uc.mem_write(self.node + 0x34, bytes([given[1]]))
                self.stand(given[2:])
                guest.put(self.entity + 0x148, self.moves)
                guest.call(0x28DC64, self.node)
            elif what == "goes":
                self.stand(given)
                guest.call(0x28DA54, self.node)
                out.append(f"runs {uc.reg_read(guest.R[0])}")
            elif what == "hears":
                guest.call(0x28DAE8, self.node, given[0])
            elif what == "ends":
                guest.call(0x28DAE0, self.node)
                out.append(f"aborts {uc.reg_read(guest.R[0])}")
                guest.call(0x28DBE4, self.node)
            node = self.node
            out.append(f"left {word(node + 0x2C):x} first {byte(node + 0x35)} last " + " ".join(f"{word(node + at):x}" for at in (0x20, 0x24, 0x28)) + f" hears {int(word(node + 0x44) != 0)}")
        done = out[:]
        out.clear()
        return done


def real(value):
    return guest.struct.unpack("<f", guest.struct.pack("<I", value))[0]


def main():
    rng = random.Random("acid_tsumuri")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield "new", bits(a((-1.0, 0.5, 0.2, 0.0)))
        place, angles, how, speed, wait = [rng.uniform(-900, 900), rng.uniform(-900, 900), 0.0], [0.0, math.pi / 2, 0.0], 1 | 4 | 8, 200.0, 3.0
        for _ in range(35):
            place[0] += rng.uniform(-9, 9)
            place[1] += rng.uniform(-9, 9)
            if rng.random() < 0.3:
                angles[rng.randrange(3)] += a((0.0009, 0.0011, 0.3, -1.5))
            if rng.random() < 0.2:
                how, speed, wait = sum(bit for bit in (1, 1, 4, 8) if rng.random() < 0.95 or bit == 1) & 13 | 1, a((200.0, 100.0, 0.0)), a((3.0, 1.0, 0.0))
                how = (how if rng.random() < 0.8 else how & ~1) | sum(bit for bit in (16, 32) if rng.random() < 0.3)
            yield "drools", bits(a((1 / 30, 1 / 60, 0.1))), how | (2 if rng.random() < 0.1 else 0) | (64 if rng.random() < 0.1 else 0), bits(speed), bits(wait), *map(bits, place), *map(bits, angles)
            if rng.random() < 0.03:
                yield ("away",)
        for _ in range(4):
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((2, 3, 4, 5, 6))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            closed = len(points) > 2 and rng.random() < 0.15
            yield "path", int(closed), len(points), *(bits(each) for at in points for each in at), *(bits(math.dist(points[i], points[(i + 1) % len(points)])) for i in range(len(points) - (not closed)))
            for _ in range(8):
                (x, y), (to_x, to_y) = points[i := rng.randrange(len(points) - 1)], points[i + 1]
                share = a((0.0, 1.0, rng.random()))
                yield "space", 3 if rng.random() < 0.9 else a((0, 1, 2)), a((0, 1)), *map(bits, (a((400.0, 150.0, 60.0, 0.0, 30.0)), x + share * (to_x - x) + a((0, 0, 9)), y + share * (to_y - y) + a((0, 0, 9))))
        for _ in range(2):
            place = [rng.uniform(-900, 900), rng.uniform(-900, 900), 0.0]
            yield "waits", bits(a((400.0, 40.0, 0.0))), a((0, 0, 1)), *map(bits, place)
            for _ in range(8):
                place = [each + a((0.0, 3.0, -8.0, 30.0)) for each in place]
                yield "goes", *map(bits, place)
                if rng.random() < 0.1:
                    yield "hears", a((6, 1, 2))
            yield ("ends",)

    count = 0
    for _ in range(40):
        theirs = Original()
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each for each in wanted if each[:4] in ("spac", "runs")] + [" ".join(each.split()[:3]) for each in wanted if each[:5] == "drool"] + ["asleep" for each in wanted if each[-8:] == "sleeps 1"])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case, least in {"space 0": 200, "space 1": 200, "runs 2": 200, "runs 5": 100, "drool 0 1": 200, "drool 0 0": 50, "drool 2 1": 50, "drool 2 0": 50, "away": 10, "asleep": 10}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['drools']} steps of the trail, {found['space 1']} of {found['space']} times the path goes on that far, {found['goes']} steps of waiting")


if __name__ == "__main__":
    main()
