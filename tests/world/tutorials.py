#!/usr/bin/env python3
"""The first level's tutorials, ours (src/game/world/tutorial_component.h) against the original's (0x3E48DC, 0x3CB624, 0x4318D0): the three in one level, each with its trigger or without. They are
made new (0x34E3D4, 0x3E4960, 0x3CB6A0, 0x431974), begin to play (0x34EB74, 0x431BA8), are gone into and out of (0x34EB4C, 0x34EA80, 0x3E4A38, 0x3E49A8, 0x3CB784, 0x3CB6E0, 0x431B7C, 0x431A8C), step
(0x3E49E0, 0x3CB708, 0x431AB4), hear of a block that breaks (0x19DE74, 0x5E3C64, 0x5E3C48, 0x5E3C74), are told what is kept of the game (0x34E4F0) and go (0x3E4A7C, 0x3CB7B0, 0x431BD8), while Samus
hangs or doesn't, aims or doesn't, and the blackboard is locked or isn't. Compared after each: which message is asked for, all that each keeps, who hears of blocks, what the blackboard has
(0x34E628), and which entities are to go.

Stood in for: the message itself (0x48C004, 0x496658), the action's tags (0x1ED38C), finding an entity (0x1C5E0C) and deleting it (0x1D71EC), the blackboard's section (0x1C5428), and the walls
around the blocks (0x1BBE5C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import NAN, bits, byte, guest, room, uc, word  # noqa: E402

KINDS = {"missile": (0x3E48DC, b"TG_Tutorial_Missile", b"entity_tutorial_missile_done"), "aiming": (0x3CB624, b"TG_Tutorial_Aiming", b"entity_tutorial_aiming_done"),
         "both": (0x4318D0, b"TG_Tutorial_Shoot", b"entity_tutorial_missile_aiming_done")}
TEXTS = {0x708E88: KINDS["missile"][1], 0x708E8C: KINDS["aiming"][1], 0x708E90: KINDS["both"][1], 0x70825C: KINDS["missile"][2], 0x708258: KINDS["aiming"][2], 0x708260: KINDS["both"][2],
         0x708494: b"Hang"}
UNASKED = 99
now, found = {}, collections.Counter()


def shows():
    assert guest.arg(0) == now["menu"]
    now["message"] = guest.arg(1)
    return 0


def drops():
    assert guest.arg(0) == now["menu"] and guest.arg(1) == 1
    now["message"] = 0
    return 0


def finds():
    assert word(guest.arg(2)) == now["flags"]
    return now["triggers"].get(guest.said(guest.arg(1)).encode(), 0)


for at, its in {0x48C004: shows, 0x496658: drops, 0x1C5E0C: finds, 0x1C5428: lambda: now["section"], 0x1BBE5C: lambda: 0, 0x20A154: lambda: 0}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, triggers):
        guest.begin()
        for at, text in (base.NAMES | TEXTS).items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        base.tags.clear()
        samus, self.aim, animation, input_part, handle, menu = room(0x1C8), room(0x260), room(0x40), room(0x34), room(0xC), room(0xC)
        guest.put(samus + 0x1A8, self.aim)
        guest.put(samus + 0x150, animation)
        guest.put(samus + 0x15C, input_part)
        guest.put(animation + 8, samus)
        guest.put(handle + 8, samus)
        guest.put(guest.GAME + 0xF0, handle)
        now.update(menu=room(8), flags=6, message=UNASKED, section=room(0x5C), triggers={each[1]: room(0x1C8) for i, each in enumerate(KINDS.values()) if triggers >> i & 1})
        guest.put(0x705100, now["flags"])
        guest.put(menu + 8, now["menu"])
        guest.put(guest.GAME + 0x17FC, menu)
        section = now["section"]
        for at, size in ((4, 0xC), (0x1C, 4)):
            guest.put(section + at, room(8 * size), 0, 8, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, section + 0x34)
        self.empty = bytes(uc.mem_read(section + 0x34, 0x24))
        self.parts, self.entities = {}, {}
        for kind, (create, _, _) in KINDS.items():
            guest.call(create)
            self.parts[kind], self.entities[kind] = uc.reg_read(guest.R[0]), room(0x1C8)
            guest.put(self.parts[kind] + 8, self.entities[kind])
            guest.put(self.parts[kind] + 0x28, room(0x40))
            guest.put(self.entities[kind] + 0x60, 1)

    def slot(self, kind, offset, *arguments):
        guest.call(word(word(self.parts[kind]) + offset), self.parts[kind], *arguments)

    def do(self, what, kind="", *given):
        now["message"] = UNASKED
        if what == "around":
            hangs, holds, angle, locked = given
            base.tags.clear()
            base.tags.update(["Hang"] * hangs)
            uc.mem_write(self.aim + 0x17C, bytes([holds]))
            guest.put(self.aim + 0x100, angle)
            uc.mem_write(guest.GAME + 0x4A8 + 0x7C, bytes([locked]))
        elif what == "kept":
            self.keep(given[0])
        elif what == "breaks":
            guest.call(0x19DE74, room(0x40))
        elif what == "step":
            base.real(given[0])
            self.slot(kind, 0x54)
        elif what == "goes":
            self.slot(kind, 4)
            del self.parts[kind]
        elif what != "nothing":
            self.slot(kind, {"renew": 0x34, "begin": 0x30, "in": 0x84, "out": 0x8C, "reset": 0x4C}[what], *([guest.GAME + 0x4A8] if what == "reset" else []))
        lines = [f"message {now['message']}"]
        listener = word(guest.GAME + 0x1464)
        for kind, part in self.parts.items():
            own = {"missile": lambda: f" {byte(part + 0x5C)}", "aiming": lambda: "", "both": lambda: f" {word(part + 0x70):x} {word(part + 0x74):x} '{guest.text_at(word(part + 0x5C)).decode()}'"}[kind]()
            lines.append(f"{kind} {byte(part + 0x48)} {word(part + 0x4C)} {word(part + 0x50)} hears {int(listener == part + 0x58)}{own} '{guest.said(part + 0x30)}' '{guest.text_at(word(part + 0x34)).decode()}'")
        assert listener == 0 or listener - 0x58 in self.parts.values()
        lines.append("kept " + " ".join(str(self.kept(each[2])) for each in KINDS.values()))
        lines.append("going " + " ".join(f"{byte(self.entities[kind] + 0x40)}{byte(now['triggers'][each[1]] + 0x40) if each[1] in now['triggers'] else '-'}" for kind, each in KINDS.items()))
        return lines

    def keep(self, values):
        """Two bits for each: whether it is there, and what it is."""
        rows = [(guest.hash_of(each[2]), values >> 2 * i + 1 & 1) for i, each in enumerate(KINDS.values()) if values >> 2 * i & 1]
        section = now["section"]
        uc.mem_write(section + 0x34, self.empty)
        guest.put(section + 8, len(rows))
        for i, (name, value) in enumerate(rows):
            uc.mem_write(byte_at := room(4), bytes([value]))
            guest.put(word(section + 4) + 0xC * i, name, word(section + 0x4C), ord("b"))
            guest.call(0x1D1240, section + 0x34, word(section + 0x4C), 0)
            guest.call(0x1D1378, section + 0x34, byte_at, 1, 1)

    def kept(self, name):
        section = now["section"]
        for at, count in [guest.words(section + 4, 2)]:
            for i in range(count):
                its, where, kind = guest.words(at + 0xC * i, 3)
                if its == guest.hash_of(name):
                    assert kind & 0xFF == ord("b")
                    guest.call(0x1D1240, section + 0x34, where, 0)
                    guest.call(0x1D1230, section + 0x34, value := room(4), 1)
                    return byte(value)
        return "-"


def requests(rng):
    a, left = rng.choice, list(KINDS)
    for kind in left:
        yield "renew", kind
    yield "kept", "", a((0, 0, 0, 0, rng.randrange(64)))
    for kind in left:
        yield "begin", kind
    seconds = (bits(1 / 30), bits(0.5), bits(2), bits(3), bits(5), NAN)
    kind = a(left)
    for _ in range(24):
        kind = a((kind, kind, a(left)))
        what = a(("in", "in", "out", "out", "step", "step", "step", "step", "step", "breaks", "around", "around", "around", "reset", "kept", "renew", "goes", "begin"))
        if what in ("kept", "renew", "goes", "begin", "reset") and rng.random() < 0.7:
            what = "step"
        if what == "around":
            yield what, "", a((0, 1, 1)), a((0, 1)), a((0, 0, 0x80000000, bits(0.5), bits(-1), NAN)), int(rng.random() < 0.1)
        elif what == "kept":
            yield what, "", rng.randrange(64)
        elif what == "breaks":
            yield what, ""
        elif what == "step":
            yield what, kind, a(seconds)
        elif what == "renew":
            yield what, kind
            yield "begin", kind
        elif what == "goes":
            yield what, kind
            left.remove(kind)
            if not left:
                return
            kind = a(left)
        else:
            yield what, kind


def main():
    rng = random.Random("tutorials")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, kind="-", *rest):
        print(what, kind or "-", *(f"{each:x}" for each in rest), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(1500):
        triggers = rng.choice((7, 7, 7, rng.randrange(8)))
        theirs, asked = Original(triggers), []
        wanted, got = theirs.do("nothing"), send("new", "-", triggers)
        for line in requests(rng):
            if wanted != got:
                break
            asked.append(line)
            before = wanted
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([wanted[0]])
            if before[-2] != wanted[-2] and line[0] == "out":
                found.update([f"{line[1]} is done"])
            if before[-1] != wanted[-1]:
                found.update([f"gone by {line[0]}"])
        if wanted != got:
            raise SystemExit(f"triggers {triggers}, request {count}: {asked}\n  original {wanted}\n  ours     {got}")
    for each in [f"message {i}" for i in range(5)] + ["missile is done", "aiming is done", "both is done", "gone by out", "gone by begin", "gone by reset"]:
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; " + ", ".join(f"{found[f'{kind} is done']} times {kind}" for kind in KINDS) + " is done")


if __name__ == "__main__":
    main()
