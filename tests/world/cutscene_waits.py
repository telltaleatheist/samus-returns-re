#!/usr/bin/env python3
"""What the cutscenes' manager does beside the scene, ours (src/game/world/cutscene.h) against the original's: as it is made (0x11F27C), a wait for the player's press begins (0x2ED5F0), is heard (the end of 0x2ECE90, with the queue's 0x122150 and
0x122208) and ends; who steps with the scene is put down (0x183958), taken away again (0x162928 with 0x183E80), let in (0x2ED2E8) and steps; and both end with it (0x2ED96C). Requests come in any order: entities that are
gone, put down twice, or put down and taken away in another's step, presses of other buttons, and a script that waits anew while it is called. After each all that the manager keeps of these is compared.

Stood in for: the scene itself (0x1BAB74: it goes on), the game's own settling (0x116338: here those that are to go are taken away and gone), an entity's step (0x19B850: noted), the scripts (0x18406C), and at the end the
player (0x1A5654: none), the takes that were kept (0x148F54), the voice (0x37F778) and the picture (0x1B972C, 0x19B330).
Never asked: an entity that takes itself away in its own step, after which the original goes on from a row that it has given back.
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
from branches import Branches  # noqa: E402
from sub_areas import uc, word  # noqa: E402

arm = guest.arm
CODE = {0x2ED5F0: 96, 0x2ED2E8: 592, 0x183E80: 240, 0x162928: 244, 0x183958: 912}
INSIDE = guest.RETURN + 0x600
ENTITIES, NO_TEXT = 6, (0, 0, 0, 0, 0xFFFFFFFF)
AGAIN = 0x20                                           # the action that the script "again" waits for, a jump
found = collections.Counter()
half = lambda at: struct.unpack("<H", uc.mem_read(at, 2))[0]                     # noqa: E731
now = None


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def string(text):
    its = room(0x14)
    if text:
        guest.name_text(its, text.encode())
    else:
        guest.put(its, *NO_TEXT)
    return its


def call_inside(function, *arguments):
    """A call of the original's from a stand-in: the registers are put back."""
    kept = {r: uc.reg_read(r) for r in (*(getattr(arm, f"UC_ARM_REG_R{i}") for i in range(13)), arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR, arm.UC_ARM_REG_CPSR)}
    for r, value in zip(guest.R, arguments):
        uc.reg_write(r, value)
    uc.reg_write(arm.UC_ARM_REG_SP, kept[arm.UC_ARM_REG_SP] - 0x200 & ~7)
    uc.reg_write(arm.UC_ARM_REG_LR, INSIDE)
    uc.emu_start(function, INSIDE, count=1_000_000)
    for r, value in kept.items():
        uc.reg_write(r, value)


def steps():
    its = now.entities.index(guest.arg(0))
    now.said.append(f"steps {its} {uc.reg_read(arm.UC_ARM_REG_S0):x}")
    if guest.arg(1) != 1:
        raise SystemExit("it steps in another way")
    if its in now.acts:
        what, other = now.acts[its]
        found[f"{what} in a step"] += 1
        call_inside(0x183958 if what == "adds" else 0x162928, now.manager, now.entities[other])
    return 0


def settles():
    for each in now.going:
        call_inside(0x162928, now.manager, now.entities[each])
        now.ends(each)
    now.going.clear()
    return 0


def script():
    name = guest.text_at(guest.arg(0)).decode()
    if name:
        now.said.append(f"script {name}")
    if name == "Scenario.again":
        call_inside(0x2ED5F0, now.manager, AGAIN, string("Scenario.one"))
    return 0


for at, its in {0x19E928: lambda: room(guest.arg(0)), 0x30490C: lambda: 0, 0x1BAB74: lambda: 0, 0x19B850: steps, 0x116338: settles, 0x18406C: script, 0x1A5654: lambda: 0, 0x148F54: lambda: 0, 0x37F778: lambda: 0,
                0x1B972C: lambda: 0, 0x19B330: lambda: 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
guest.HOOKS[INSIDE] = None


class Original:
    def __init__(self, layout):
        self.layout = layout

    def new(self):
        guest.begin()
        self.said, self.going, self.acts = [], [], {}
        guest.put(0x7050E4, 1)
        self.manager, self.take, self.queue = room(0xC68), room(0x20C), room(0x2010)
        self.entities = [room(0x1D0) for _ in range(ENTITIES)]
        guest.put(self.queue + 0x10, guest.ALLOCATOR, 0x13)
        guest.call(0x11F27C, self.manager)
        guest.put(self.take + 0x190, *NO_TEXT)
        guest.put(0x76F298, self.queue)
        guest.put(0x76F290, self.queue)
        rows, layout = room(12 * len(self.layout)), room(0x20)
        for i, (action, inputs) in enumerate(self.layout):
            guest.put(rows + 12 * i + 4, action, inputs)
        guest.put(layout + 0x18, rows, len(self.layout))
        guest.put(guest.GAME + 0x120, layout)

    def ends(self, which):
        its = word(self.entities[which] + 0x124)
        if its:
            guest.put(its + 8, 0)
        self.entities[which] = room(0x1D0)

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new()
        self.said.clear()
        its = self.manager
        if what == "take":
            guest.put(its, self.take)
            uc.mem_write(self.take + 0xF4, bytes([given[0]]))
            guest.put(its + 4, *guest.words(string("another" if given[1] else ""), 5))
        elif what in ("adds", "removes"):
            guest.call(0x183958 if what == "adds" else 0x162928, its, self.entities[given[0]])
        elif what == "goes":
            self.going.append(given[0]) if given[0] not in self.going else None
        elif what == "ends":
            self.ends(given[0])
            self.going = [each for each in self.going if each != given[0]]
        elif what == "acts":
            self.acts[given[0]] = given[1:]
        elif what == "waits":
            guest.call(0x2ED5F0, its, given[0], string(given[1]))
        elif what == "presses":
            at = its + 0xC30
            guest.put(its + 0xF0 + 0x18 * word(at), given[1], 0, given[0], 0, 0, 0)
            guest.put(at, word(at) + 1)
        elif what == "play":
            uc.reg_write(arm.UC_ARM_REG_S0, given[0])
            guest.call(0x2ECE90, its)
        elif what == "finish":
            guest.call(0x2ED96C, its)
        waits = half(its + 0xB4)                       # before the first wait ours says nothing of what it would hear
        return [*self.said, "steps too" + self.listed(its + 0x38), "soon" + self.listed(its + 0x50), f"waits {waits:x} '{guest.text_at(word(its + 0xB8)).decode()}' for {word(its + 0xE4) if waits else 0:x} "
                f"heard {word(its + 0xC30)} deaf {word(its + 0xC34) if waits else 0} listens {self.count(self.queue + 8)} plays {int(word(its) != 0)}"]

    def rows(self, at):
        row = word(at)
        while row:
            yield row
            row = word(row + 4)

    def count(self, at):
        return sum(1 for _ in self.rows(at))

    def listed(self, at):
        objects = [word(word(row) + 8) for row in self.rows(at)]
        if len(objects) != word(at - 4):
            raise SystemExit("a list of the original has another number of rows than it says")
        return "".join(f" {self.entities.index(each) if each else '-'}" for each in objects)


SCRIPTS = "", "Scenario.one", "Scenario.two", "Scenario.again", "Scenario.again"


def requests(rng, layout):
    a = rng.choice
    yield ("new",)
    plays = False
    waits = 0
    for _ in range(rng.randrange(8, 40)):
        what = a(("take", "adds", "adds", "adds", "removes", "goes", "ends", "acts", "waits", "waits", "presses", "presses", "play", "play", "play", "play", "finish"))
        which = rng.randrange(ENTITIES)
        if what == "take":
            plays = True
            yield what, a((0, 1, 1)), rng.randrange(2)
        elif what == "acts":
            yield what, which, a(("adds", "removes")), (which + rng.randrange(1, ENTITIES)) % ENTITIES
        elif what == "waits":
            waits = a(layout)[0]
            yield what, a((waits, waits, waits, 8)), a(SCRIPTS)
        elif what == "presses":                         # heard only while it waits; the original's listener is given nothing else
            right = next((inputs for action, inputs in layout if action == waits), 0)
            for _ in range(rng.randrange(1, 4)):
                yield what, a((1, 1, 1, 2, 3)), a((right, right, a(layout)[1]))
        elif what in ("play", "finish"):
            if not plays:
                continue
            plays = what == "play"
            yield (what, a((0x3D088889, 0x3C888889, 0))) if plays else (what,)
        else:
            yield what, which


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each or "-" if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    layout = [tuple(int(each, 16) for each in row.split()) for row in send("layout")]
    rng, original, ways, count, last = random.Random("waits"), Original(layout), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0, []
    for _ in range(4000):
        for line in requests(rng, layout):
            last = [*last[-15:], line] if line[0] != "new" else []
            wanted, got = original.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            found["heard"] += line[0] == "play" and any(each.startswith("script") for each in wanted)
            found["heard twice"] += line[0] == "play" and sum(each.startswith("script") for each in wanted) > 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line} after {last}\n  original {wanted}\n  ours     {got}")
    print(dict(sorted(found.items())))
    for case in ("heard", "heard twice", "adds in a step", "removes in a step", "finish"):
        if found[case] < 50:
            raise SystemExit(f"hardly any case of {case}")
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


NEVER = {at: why for why, those in {
    "the queue is there, and so is room for a row or an entity's handle": (0x2ED618, 0x2ED62C, 0x2ED424, 0x2ED4A4, 0x183A58, 0x183AF8, 0x183B78, 0x183BA8, 0x183C48, 0x183CC8),
    "an entity is in one of the two lists at most, as 0x183958 takes it out of the one and asks the other": (0x2ED344, 0x2ED35C, 0x1839E8, 0x183A00),
    "who is let in got its handle as it was put down": (0x2ED368, (0x2ED384, 0x2ED3D4)),
    "a row that was found is in its list": (0x183ED8, 0x183F1C, 0x183F68, 0x162984, 0x1629C8, 0x162A14, 0x2ED4E4),
    "a row always has a handle, which the entity uses too": (
        0x2ED318, 0x2ED31C, 0x2ED33C, 0x2ED3F0, 0x2ED430, 0x2ED448, 0x2ED458, 0x2ED4B4, 0x2ED4F0, 0x2ED500, 0x183EA0, 0x183F28, 0x183F38, 0x162950, 0x1629D4, 0x1629E4, 0x183980, 0x1839E0, 0x183A74, 0x183A7C, 0x183A94,
        0x183AA4, 0x183AC4, 0x183B04, 0x183B1C, 0x183B2C, 0x183B88, 0x183BC4, 0x183BCC, 0x183BE4, 0x183BF4, 0x183C14, 0x183C54, 0x183C6C, 0x183C7C, 0x183CD8),
}.items() for at in those}

if __name__ == "__main__":
    main()
