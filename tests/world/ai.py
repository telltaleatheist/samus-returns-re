#!/usr/bin/env python3
"""The AI part of a creature and its states, ours (src/game/world/ai_component.h, ai_states.h) against the original's: how it is made (0x25C504), started (0x2557C4 with
0x5BA960, 0x5C967C), told of its play (0x255B68), taken into use anew (0x256560), put away (0x256BD8) and turned off (0x255894), its step (0x25B630 with 0x259580,
0x2592F8, 0x255EFC), the states' (0x2CFC80 with 0x2CF7B0, and the five classes'), and three functions that scripts call (0x255A14, 0x2571C4, 0x259D98). What is around it,
its times and which state follows which are drawn. All that ours keeps is compared after each call, bit by bit, with the values that its behavior tree is to have.

Stood in for: the action's tags (0x1ED38C), the start of an action (0x1E1FF8), where it stands (0x1D9E7C), whether that is on the screen (0x1BE718), who plays (0x1A5654), the
time (0x2498D0 reads it), whether it is a boss (0x1EB828: no), the effect of one that is crazy (0x26A488,
0x2657FC), and the list of those that wait to attack (0x15D4F0, 0x15CF18, 0x180B24).
Not in it, as ours lacks them: its attacks (0x256930, 0x5BABF4 has none), a path, a navigation part, effects, a script part and a behavior tree, which the entity here doesn't
have; that scripts give it a vector (0x2571C4) or paths of the level (0x257A54, 0x256898); its look as a placeholder (0x553F20).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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

S0 = guest.arm.UC_ARM_REG_S0
STREAM, STREAM_SIZE = 0x14, 0x18              # in a stream: its bytes, and how many
SECTION_NUMBER = 0x718D20                     # where the original keeps the number of the section that the values are in
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
signed = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]                  # noqa: E731
said, found, now = [], collections.Counter(), {}


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def place():
    for i, value in enumerate(now["place"]):
        uc.reg_write(S0 + i, value)
    return 0


def plays():
    stack = word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    if uc.reg_read(S0) != bits(-1.0) or stack:
        raise SystemExit("an action is started in another way")
    said.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {signed_of(guest.arg(3))}")
    return 1


signed_of = lambda value: value - (value >> 31 << 32)                            # noqa: E731
for each in (0x1D1240, 0x1D1318, 0x1B3180, 0x1C5428):    # texts out of a stream, names that go, sections: the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x19E928: lambda: room(guest.arg(0)), 0x1BEDB4: lambda: room(guest.arg(0)), 0x30490C: lambda: 0,
                0x1ED38C: lambda: int(guest.said(guest.arg(1)).replace(" ", "_") in now["tags"]), 0x1E1FF8: plays, 0x1D9E7C: place,
                0x1BE718: lambda: int(not (now["model"] and now["out"]) and (bool(guest.arg(1)) or now["screen"])), 0x1A5654: lambda: now["player"],
                0x15D4F0: lambda: 0, 0x15CF18: lambda: 0, 0x180B24: lambda: 0, 0x181D80: lambda: guest.arg(0), 0x256930: lambda: 0, 0x26A488: lambda: 0, 0x2657FC: lambda: 0, 0x1EB828: lambda: 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)

NAMES = {0x708220: "Electrified", 0x70851C: "Ignore AI", 0x707FA4: "Can Blend to Relax", 0x707ECC: "bImpacted", 0x707EB4: "bDamaged", 0x707ED0: "bEntityImpacted",
         0x708508: "ID"}
FUNCTIONS = {"AddLandmark": 0x255A14, "AddBlackboardParam": 0x2571C4, "SetNavPathPolyGenerationType": 0x259D98}
CLASSES = {0x779C90: b"CAIInitialState", 0x79A700: b"CAIIdleState", 0x78D830: b"CAIBehaviorTreeState"}   # their records begin with their names
TIMES = (0x1A4, 0x1A8, 0x1AC, 0x1B4, 0x1B8, 0x1D4, 0x2C4, 0x2C8, 0x2CC, 0x2D0, 0x2D4, 0x8C4, 0x8CC, 0x220)
FLAGS = (0x48, 0x49, 0x8C0, 0x8C8, 0x21E)


class Original:
    def new(self, tree, sleeps):
        guest.begin()
        for each, text in NAMES.items():
            guest.new_name(each, text.encode())
        guest.new_name(word(0x25606C), b"Crazy")
        guest.new_name(0x7049F8, b"")
        for each, text in CLASSES.items():
            uc.mem_write(at := room(len(text) + 1), text)
            guest.put(each, at)
        for each in (0x2559F8, 0x2559FC, 0x25BA58):       # one object each, made when it is first asked for: nobody is in them
            guest.put(word(each), 0)
        guest.put(SECTION_NUMBER, guest.hash_of(b"Params"))
        now.update(tags=set(), place=(0, 0, 0), player=0, model=0, out=0, screen=0)
        self.settings, self.ai, self.entity, self.hers = room(0x1A8), room(0x924), room(0x1C8), room(0x1C8)
        guest.call(0x4385F4 if tree else 0x393670, self.settings)
        guest.put(self.settings, 0x6DF5B0 if tree else 0x6D5C08)
        uc.mem_write(self.settings + 0x69, bytes([sleeps]))
        guest.call(0x25C504, self.ai)
        guest.put(self.ai + 0x28, self.settings)
        guest.put(self.ai + 0x814, self.settings)
        guest.put(self.ai + 8, self.entity)
        guest.put(self.entity + 0x38, 1)
        self.life, self.her_life, self.animation, self.model, held = room(0xC0), room(0xC0), room(0x100), room(0x100), room(0x200)
        guest.put(self.entity + 0x12C, self.life)
        guest.put(self.hers + 0x12C, self.her_life)
        guest.put(self.entity + 0x16C, self.ai)
        guest.new_name(self.animation + 0x34, b"relax")
        guest.put(self.model + 0x30, held)
        self.held = held

    def machine(self):
        """The states in their order, and the machine that has them."""
        its, states = word(self.ai + 0x1BC), []
        at = word(its + 0x34) if its else 0
        while at:
            states.append(word(at + 0x14))
            at = word(at + 0x18)
        return its, states

    def do(self, what, *given):
        said.clear()
        if what == "new":
            self.new(*given)
        elif what == "there":
            on, enabled, waits, animated, now["model"], now["out"], now["screen"], life, hers, who, steps, *where = given[:14]
            now["place"], now["tags"] = where, set(given[14:]) if animated else set()
            now["player"] = (0, self.hers, self.entity)[who]
            uc.mem_write(self.entity + 0x1C4, bytes([on]))
            uc.mem_write(self.ai + 0x18, bytes([enabled]))
            uc.mem_write(self.entity + 0x120, bytes([waits]))
            uc.mem_write(self.life + 0x51, bytes([life]))
            uc.mem_write(self.her_life + 0x51, bytes([hers]))
            uc.mem_write(self.held + 0xEC, bytes([now["out"]]))
            guest.put(self.entity + 0x15C, self.animation if animated else 0)
            guest.put(self.entity + 0x160, self.model if now["model"] else 0)
            guest.put(self.entity + 0x1BC, steps)
        elif what == "poke":
            for at, value in zip(TIMES, given):
                guest.put(self.ai + at, value)
            for at, value in zip(FLAGS, given[len(TIMES):]):
                uc.mem_write(self.ai + at, bytes([value]))
        elif what == "link":
            _, states = self.machine()
            when, to = given
            if not word(states[to] + 4):
                guest.put(states[to] + 4, handle := room(12))
                guest.put(handle, 0, 1000, states[to])
            guest.put(states[1] + (0x2C, 0x30, 0x34, 0x38)[when], word(states[to] + 4))
        elif what in ("step", "electrify"):
            uc.reg_write(S0, given[0])
            guest.call(0x25B630 if what == "step" else 0x2592F8, self.ai)
        elif what == "calls":
            at = room(0x24)
            guest.call(0x1D13D4, at)
            uc.mem_write(filled := room(len(given[1])), given[1])
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, filled, len(given[1]), 1)
            guest.call(0x1D1240, at, 0, 0)
            guest.call(FUNCTIONS[given[0]], self.ai, at)
        else:
            guest.call({"start": 0x2557C4, "pre_begin_play": 0x255B68, "renew": 0x256560, "put_away": 0x256BD8, "turned_off": 0x255894}[what], self.ai)
        return said + list(self.state()) + sorted(self.kept())

    def state(self):
        a = self.ai
        x = lambda *all: " ".join(f"{word(a + at):x}" for at in all)          # noqa: E731
        b = lambda *all: " ".join(str(byte(a + at)) for at in all)            # noqa: E731
        yield " ".join(("part", b(0x2D, 0x2E, 0x38), x(0x30, 0x34), b(0x38), str(signed(a + 0x3C)), x(0x40, 0x44), b(0x48, 0x49), x(0x198), b(0x1A0), x(0x1A4),
                        x(0x1A8, 0x1AC, 0x1B0, 0x1B4, 0x1B8, 0x1D4, 0x220, 0x228, 0x22C, 0x230, 0x234, 0x2B8, 0x2BC, 0x2C4, 0x2C8, 0x2CC, 0x2D0, 0x2D4, 0x7F4, 0x7F8, 0x8C4, 0x8CC),
                        b(0x21C, 0x21D, 0x21E, 0x2C0, 0x7FC), str(signed(a + 0x810)), b(0x8C0, 0x8C1, 0x8C8), f"'{guest.said(a + 0x8B8)}'", str(signed(a + 0x8BC)), b(0x8D4),
                        str(byte(self.entity + 0x1C5)), str(word(self.entity + 0x38)), b(0x224)))
        for i in range(word(a + 0x56C)):
            yield f"landmark {guest.text_at(word(a + 0x570 + 0x28 * i)).decode()} {guest.text_at(word(a + 0x584 + 0x28 * i)).decode()}"
        its, states = self.machine()
        if not its:
            return
        of = lambda handle: guest.text_at(word(word(handle + 8) + 0x10)).decode() if handle and word(handle + 8) else "none"     # noqa: E731
        yield f"states {of(word(its + 0xC))} after {of(word(its + 0x10))}"
        for each in states:
            yield f"state {guest.text_at(word(each + 0x10)).decode()} {word(each + 8):x} next {of(word(each + 0x28))}"

    def kept(self):
        names = {guest.hash_of(text): text.decode() for text in guest.ids}
        sections, numbers, count = guest.words(self.ai + 0x23C, 3)
        for i in range(count):
            if word(numbers + 4 * i) != guest.hash_of(b"Params"):
                raise SystemExit("the values are in another section")
            its = word(sections + 4 * i)
            for at in guest.rows(its + 4, 12):
                its_hash, offset, kind = guest.words(at, 3)
                if names[its_hash] == "ID":        # the section's number itself
                    continue
                value, kind = word(its + 0x34 + STREAM) + offset, chr(kind & 0xFF)
                yield f"kept {names[its_hash]} {kind} " + {"b": lambda: str(byte(value)), "i": lambda: str(signed(value)), "f": lambda: f"{word(value):x}",
                                                          "s": lambda: guest.text_at(value).decode()}[kind]()


LEFT = tuple(map(bits, (0, 0, 0, 0.01, 1 / 60, 1 / 30, 1, 5, -1, -0.0, 1e-40)))
SINCE = tuple(map(bits, (-1, -1, 0, 0, -0.0, 0.5, 7, -1e-40, -0.01)))
DELTAS = tuple(map(bits, (1 / 60, 1 / 60, 1 / 30, 1 / 30, 1, 0)))
TAGS = ("Electrified", "Ignore_AI", "Can_Blend_to_Relax", "Crazy")


def requests(rng):
    a = rng.choice
    tree = a((0, 1))
    yield "new", tree, a((0, 1, 1))
    yield ("start",)
    if rng.random() < 0.8:
        yield ("renew",)
    yield ("pre_begin_play",)
    text = lambda *all: b"".join(each.encode() + b"\0" for each in all)         # noqa: E731
    landmarks = 0
    for _ in range(4):
        yield ("there", *(a((1, 1, 1, 1, 1, 0)) for _ in range(2)), a((0, 0, 0, 0, 1)), a((0, 1, 1, 1)), a((0, 1)), a((0, 1)), a((0, 1)), a((0, 1, 1, 1, 2)), a((0, 1, 1, 1, 2)), a((0, 1, 1, 1, 2)),
               a((0, 1, 2, 3)), *(bits(a((0, 1.5, -2000, 750.25))) for _ in range(3)), *(tag for tag in TAGS if rng.random() < 0.4))
        if rng.random() < 0.6:
            yield ("poke", *(a(LEFT if at in (0x1A4, 0x1D4, 0x2D4, 0x8C4, 0x220) else SINCE) for at in TIMES), *(a((0, 0, 1)) for _ in FLAGS))
        if rng.random() < 0.5:
            yield "link", a((0, 1, 2) if tree else (0, 1, 2, 3)), a((0, 0, 1))
        for _ in range(5):
            what = a(("step", "step", "step", "step", "electrify", "renew", "put_away", "turned_off", "start", "calls", "calls"))
            if what == "step":
                yield what, a(DELTAS)
            elif what == "electrify":
                yield what, a(LEFT)
            elif what == "calls":
                name = a(tuple(FUNCTIONS))
                if name == "AddLandmark":
                    if landmarks == 4:
                        continue
                    landmarks += 1
                    yield what, name, text(a(("LM_One", "LM_Two")), a(("a", "b")))
                elif name == "AddBlackboardParam":
                    its = a(("fCrazyTime", "iCount", "bYes", "sText", "xOther"))
                    value = {"b": bytes([a((0, 1))]), "s": text(a(("", "some", "other")))}.get(its[0], struct.pack("<I", a((*LEFT, bits(2.75), bits(-3.5), bits(1e12), 0x7FC00000))))
                    yield what, name, text(its) + value, its
                else:
                    yield what, name, bytes([a((0, 1))])
            else:
                yield (what,)


def main():
    rng = random.Random("ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        answer = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            answer.append(its.rstrip("\n"))
        return [each for each in answer if each[:4] != "kept"] + sorted(each for each in answer if each[:4] == "kept")

    theirs, count = Original(), 0
    for _ in range(1500):
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            for case, there in (("plays", wanted[0][:5] == "plays"), ("INITIAL after", any(each.startswith("states INITIAL after ") and "none" not in each for each in wanted)),
                                ("sleeps", line[0] == "step" and wanted[-1] and any(each[:4] == "part" and each.split()[-3] == "1" for each in wanted)),
                                *((f"kept {kind}", any(each[:4] == "kept" and each.split()[2] == kind for each in wanted)) for kind in "bifs")):
                found[case] += there
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("step", "electrify", "link", "turned_off", "plays", "INITIAL after", "sleeps", "kept b", "kept i", "kept f", "kept s"):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['step']} steps, {found['plays']} actions started")


if __name__ == "__main__":
    main()
