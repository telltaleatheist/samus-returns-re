#!/usr/bin/env python3
"""Show which functions of the game are copies of the engine's list (src/game/base/list.h, docs/lists.md).

    MSR_CODE_BIN=path/to/code.bin python3 tools/list_copies.py          write docs/list-copies.tsv
    python3 tools/list_copies.py --function 0x15A8E4 [...]              only these, with why each other operation isn't it

Needs unicorn 2; takes a few minutes. Every function that uses an allocator the way a list does is run on made-up lists, and
what it does is held against the list's rules: Rules below, written apart from the template's code. What it does to an
element isn't known beforehand: whatever it does to the first, it must do to each, in order, one at a time. Functions that
call a copy already shown are tried next, until no more are found. A function counts only when every instruction ran, but for:
  - those after `cmp count, #0; bhs`, as no count is below 0: the growing half of resize(0);
  - the release of what a counted pointer held before, in a new element that the same code has just set to 0;
  - growing while a list is copied, which got its room beforehand. The table says how many these were.
"""
import argparse
import csv
import functools
import multiprocessing
import os
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from harness.original import TEXT, code_bin  # noqa: E402

TABLE, INVENTORY = ROOT / "docs/list-copies.tsv", ROOT / "docs/port-inventory.tsv"
OPERATIONS = ("reserve", "append", "access", "resize", "assign", "copy", "destroy")
SIZES = (4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 56, 64, 68, 72, 76, 80, 88, 96)   # tried for destroy, which asks for nothing
GAME_END, LARGEST = 0x6C4848, 700
DIVIDE, COPY_BYTES = 0x2FFD80, 0x2FF4D8
WORD = 0xFFFFFFFF

# What the made-up memory holds. Each word of an element points to an object of its own, whose first word leads to a vtable.
RETURN, ALLOCATE, FREE, SLOTS = 0x10000, 0x11000, 0x11100, 0x12000
LIST, OTHER, VALUE, VTABLE, ALLOCATOR = 0x08001000, 0x08002000, 0x08003000, 0x08005000, 0x08004000
MINE, THEIRS = 0x08010000, 0x08020000
OBJECTS, OBJECT, WORDS = 0x09000004, 0x104, 0x400    # words: of each of the three places elements stand
NEW, NEW_SIZE = 0x0A000000, 0x40000
STACK, STACK_SIZE = 0x0B000000, 0x20000
TAG = 0x5B
FIRST_WORD = {"mine": 0, "theirs": WORDS, "value": 2 * WORDS}
ELEMENTS = {name: b"".join(struct.pack("<I", OBJECTS + (first + i) * OBJECT) for i in range(WORDS)) for name, first in FIRST_WORD.items()}
SHAPES = [(count, room) for room in (8, 5, 2, 1, 0) for count in sorted({0, room // 2, max(room - 1, 0), room}, reverse=True)]


class No(Exception):
    """Why a function isn't what it was tried as."""


class Rules:
    """What an operation does to a list: `work`, in order, is the blocks asked for and freed, and what is done to which
    element: (what, from, to), an element being (block, index)."""

    def __init__(self, count, room, step, grows, size):
        self.count, self.room, self.step, self.grows, self.size = count, room, step, grows, size
        self.block, self.asked, self.work = "mine" if room else None, 0, []

    def reserve(self, room):
        if self.room >= room:
            return
        new = f"new {self.asked}"
        self.asked += 1
        self.work.append(("allocate", new, room * self.size))
        self.work += [("move", (self.block, i), (new, i)) for i in range(self.count)]
        self._free()
        self.block, self.room = new, room

    def _free(self):
        if self.block:
            self.work.append(("free", (self.block, 0)))

    def resize(self, count):
        self.reserve(count)
        self.work += [("make", None, (self.block, i)) for i in range(self.count, count)]
        self.work += [("destroy", (self.block, i), None) for i in range(count, self.count)]
        self.count = count

    def room_for(self, index):
        return self.room if self.room > index or not self.step else (index // self.step + 1) * self.step & WORD

    def access(self, index):
        if self.grows and index >= self.count:
            self.reserve(self.room_for(index))
            self.resize(index + 1 & WORD)

    def append(self, value):
        self.reserve(self.room_for(self.count))
        self.work.append(("copy", value, (self.block, self.count)))
        self.count += 1

    def destroy(self):
        if self.block:
            self.resize(0)
            self._free()
            self.room = 0

    def take(self, count):
        self.reserve(count)
        for i in range(count):
            self.append(("theirs", i))


class Machine:
    """Runs a function and keeps what it does outside its stack."""

    def __init__(self):
        import unicorn
        from unicorn import arm_const as arm
        self.arm, self.stopped, uc = arm, unicorn.UcError, unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        self.uc, self.code = uc, code_bin.bytes()
        self.registers = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(13)] + [arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR, arm.UC_ARM_REG_PC]
        for at, size in ((TEXT, 0x700000), (RETURN, 0x4000), (0x08000000, 0x40000), (OBJECTS & ~0xFFF, 0x400000), (NEW, 0x400000), (STACK, STACK_SIZE)):
            uc.mem_map(at, size)
        uc.mem_write(RETURN, struct.pack("<I", 0xE12FFF1E) * 0x1000)      # bx lr, wherever a call leads
        uc.mem_protect(TEXT, 0x5C4000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        uc.mem_protect(RETURN, 0x4000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        uc.mem_write(TEXT, self.code)
        uc.reg_write(arm.UC_ARM_REG_C1_C0_2, 0xF << 20)
        uc.reg_write(arm.UC_ARM_REG_FPEXC, 0x40000000)
        uc.hook_add(unicorn.UC_HOOK_CODE, self._step)
        uc.hook_add(unicorn.UC_HOOK_MEM_WRITE, self._write)
        self.data = bytes(uc.mem_read(0x6C4000, 0x13C000))

    def word(self, at):
        return struct.unpack_from("<I", self.code, at - TEXT)[0]

    def begin(self, function, size, shown):
        self.function, self.end, self.shown = function, function + size, [s for s in shown if s[0] != function]
        self.ran, self.compared, self.calls = set(), {}, set()

    def place(self, address):
        for name, at, size in self.blocks:
            if at <= address <= at + size:
                return name, address - at
        if OBJECTS <= address < OBJECTS + 3 * WORDS * OBJECT:
            return ("object", *divmod(address - OBJECTS, OBJECT))
        return "number", address

    def run(self, arguments, count, room, step, grows, other=None, held=VTABLE):
        """held: every word of the objects but the first."""
        uc, arm = self.uc, self.arm
        uc.mem_write(0x6C4000, self.data)              # what isn't a copy may have written anywhere before
        words = struct.Struct("<64I")
        uc.mem_write(VTABLE, words.pack(*(SLOTS + 4 * i for i in range(64))))
        uc.mem_write(ALLOCATOR, struct.pack("<I", ALLOCATOR + 0x100))
        uc.mem_write(ALLOCATOR + 0x100, words.pack(*({8: ALLOCATE, 9: FREE}.get(i, SLOTS + 0x800) for i in range(64))))
        uc.mem_write(OBJECTS, (struct.pack("<I", VTABLE) + struct.pack("<I", held) * (OBJECT // 4 - 1)) * (3 * WORDS))
        fields = struct.Struct("<IIIIBBHI")
        uc.mem_write(LIST, fields.pack(MINE if room else 0, count, room, step, grows, TAG, 0, ALLOCATOR))
        if other:
            uc.mem_write(OTHER, fields.pack(THEIRS if other[1] else 0, *other, TAG, 0, ALLOCATOR))
        for at, name in ((MINE, "mine"), (THEIRS, "theirs"), (VALUE, "value")):
            uc.mem_write(at, ELEMENTS[name])
        self.blocks = [("list", LIST, 24), ("other", OTHER, 24), *((name, at, 4 * WORDS) for at, name in ((VALUE, "value"), (MINE, "mine"), (THEIRS, "theirs")))]
        self.events, self.trouble, self.asked = [], None, 0
        for register, value in zip(self.registers, arguments):
            uc.reg_write(register, value & WORD)
        uc.reg_write(arm.UC_ARM_REG_SP, STACK + STACK_SIZE // 2)
        uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
        try:
            uc.emu_start(self.function, RETURN, count=20000)
        except self.stopped as why:
            raise No(f"stops: {why}") from None
        if self.trouble or uc.reg_read(arm.UC_ARM_REG_PC) != RETURN:
            raise No(self.trouble or "doesn't return")
        return self.events, fields.unpack(uc.mem_read(LIST, 24)), uc.reg_read(self.registers[0])

    def _step(self, uc, at, _size, _data):
        if self.function <= at < self.end:
            self.ran.add(at)
            word = self.word(at)
            if word & 0x0FF00FF0 == 0x01500000:        # cmp with a register, and with a number: both sides of each
                self.compared.setdefault(at, set()).add((uc.reg_read(self.registers[word >> 16 & 15]), uc.reg_read(self.registers[word & 15])))
            elif word & 0x0FF00F00 == 0x03500000:
                self.compared.setdefault(at, set()).add((uc.reg_read(self.registers[word >> 16 & 15]), word & 0xFF))
            return
        if at == RETURN or any(a <= at < b for a, b in self.shown):
            return
        r = [uc.reg_read(register) for register in self.registers[:4]]
        if at == DIVIDE and r[1]:
            uc.reg_write(self.registers[0], r[0] // r[1])
            uc.reg_write(self.registers[1], r[0] % r[1])
        elif at == COPY_BYTES and r[2] <= 4 * WORDS:
            self.events.append(("copies bytes", self.place(r[0]), self.place(r[1]), r[2]))
            uc.mem_write(r[0], bytes(uc.mem_read(r[1], r[2])))
        elif at == ALLOCATE and r[0] == ALLOCATOR and r[2:] == [4, TAG] and r[1] <= NEW_SIZE:
            block = NEW + self.asked * NEW_SIZE
            self.blocks.append((f"new {self.asked}", block, r[1]))
            self.events.append(("allocate", f"new {self.asked}", r[1]))
            self.asked += 1
            uc.mem_write(block, b"\xA5" * r[1])
            uc.reg_write(self.registers[0], block)
        elif at == FREE:
            self.events.append(("free", self.place(r[1])))
        elif at in (DIVIDE, COPY_BYTES, ALLOCATE):
            self.trouble = f"calls 0x{at:X} with {r}"
            uc.emu_stop()
            return
        else:                                          # an element's own function, taken to give back what it was given
            self.events.append(("calls", at, self.place(r[0]), self.place(r[1])))
            self.calls.add("virtual" if at == VTABLE or SLOTS <= at < SLOTS + 0x1000 else f"{at:08X}")
        uc.reg_write(self.arm.UC_ARM_REG_PC, uc.reg_read(self.arm.UC_ARM_REG_LR) & ~1)

    def _write(self, _uc, _access, at, size, value, _data):
        if not STACK <= at < STACK + STACK_SIZE:
            value &= (1 << 8 * size) - 1
            self.events.append(("writes", self.place(at), size, value))

    def not_run(self):
        """What never ran and isn't known never to."""
        literals = set()
        for at in self.ran:
            word = self.word(at)
            if word & 0x0F7F0000 == 0x051F0000:        # ldr from beside the code, and vldr
                literals.add(at + 8 + (word & 0xFFF) * (1 if word & 0x800000 else -1))
            elif word & 0x0F3F0E00 == 0x0D1F0A00:
                literals.add(at + 8 + 4 * (word & 0xFF) * (1 if word & 0x800000 else -1))
        never = set()
        for at, sides in self.compared.items():
            for branch in range(at + 4, at + 24, 4):
                word = self.word(branch)
                skipped = range(branch + 4, branch + 8 + 4 * (((word & 0xFFFFFF) ^ 0x800000) - 0x800000), 4)
                if word >> 24 == 0x2A and {b for _, b in sides} == {0}:          # bhs
                    never.update(skipped)
                elif word >> 24 == 0x0A and branch == at + 4 and sides == {(0, 0)} and self._releases(at, skipped):   # beq
                    never.update(skipped)
        endless = {0xE320F000, 0xEAFFFFFD}             # nop; b to it: an append that can't grow
        return [at for at in range(self.function, self.end, 4) if at not in self.ran | literals | never and self.word(at) not in endless]

    def _releases(self, at, skipped):
        """ldr r0, [handle]; cmp r0, #0; beq; then: one off the count at +4, and at 0 the object's function at vtable +8."""
        shape = [(0x0FF0_0FFF, 0x0590_0004), (0x0FF0_0FFF, 0x0250_0001), (0x0FF0_0FFF, 0x0580_0004), (0xFF00_0000, 0x1A00_0000),
                 (0x0FF0_0FFF, 0x0590_0000), (0x0FF0_0FFF, 0x0590_0008), (0x0FFF_FFF0, 0x012F_FF30)]
        return self.word(at - 4) & 0x0FF00FFF == 0x05900000 and len(skipped) == len(shape) and all(self.word(p) & mask == value for p, (mask, value) in zip(skipped, shape))


def beside(place, source, target, size):
    """A place said as one in the element at hand, or None."""
    for name, element in (("source", source), ("target", target)):
        if element and place[0] == element[0] and 0 <= place[1] - element[1] * size < size:
            return name, place[1] - element[1] * size
    if source and place[0] == "object" and source[0] in FIRST_WORD:
        word = place[1] - FIRST_WORD[source[0]] - source[1] * size // 4
        if 0 <= word < size // 4:
            return "its object", word, place[2]
    return None


def said(event, source, target, size, machine):
    """What an event does to the element at hand, so that it reads the same for every element; None when it isn't its."""
    where = beside(event[2 if event[0] == "calls" else 1], source, target, size)
    if where is None:
        return None
    if event[0] == "writes":
        bytes_, value = event[2:]
        if source and where[0] == "target" and source[0] in ELEMENTS:
            at = source[1] * size + where[1]
            if int.from_bytes(ELEMENTS[source[0]][at:at + bytes_], "little") == value:
                return "writes", where, bytes_, "the same"
        return "writes", where, bytes_, beside(machine.place(value), source, target, size) or value
    if event[0] == "copies bytes":
        return "copies bytes", where, beside(event[2], source, target, size) or event[2], event[3]
    second = beside(event[3], source, target, size)    # whatever a register was left with, unless it is what to copy
    return "calls", event[1], where, second if second and second[0] == "source" and where[0] == "target" else None


def check(events, rules, ways, machine):
    """Holds what happened against the rules. ways: what is done to an element, {move, make, ...: events}, filled at the first."""
    events = [e for e in events if not (e[0] == "writes" and e[1][0] in ("list", "other"))]
    at = 0
    for what, *rest in rules.work:
        if what in ("allocate", "free"):
            if at == len(events) or events[at] != (what, *rest):
                raise No(f"{what} {rest} was due, not {events[at] if at < len(events) else 'the end'}")
            at += 1
            continue
        done, way = [], ways.get(what)
        while at < len(events) and events[at][0] in ("writes", "copies bytes", "calls") and (way is None or len(done) < len(way)):
            one = said(events[at], *rest, rules.size, machine)
            if one is None:
                break
            done.append(one)
            at += 1
        if ways.setdefault(what, done) != done:
            raise No(f"to {what} isn't the same for every element: {way} and {done}")
    if at != len(events):
        raise No(f"does more: {events[at]}")


def asked(operation, count, room):
    others = ((0, 0, 4, 1), (5, 6, 0, 0), (2, 2, 4, 1))
    return {"reserve": (0, count, room, room + 1, room + 5), "resize": (0, count, room, room + 1, room + 5, max(count - 2, 0)), "append": (None,),
            "access": (0, count, room, room + 3, max(count - 1, 0), WORD), "destroy": (None,), "assign": others, "copy": others}[operation]


def element_size(machine, operation):
    """What one element takes, by what is asked for seven."""
    argument, step, other = {"append": (VALUE, 7, None), "access": (3, 7, None), "assign": (OTHER, 4, (7, 7, 4, 1)), "copy": (OTHER, 4, (7, 7, 4, 1))}.get(operation, (7, 4, None))
    events, *_ = machine.run((LIST, argument), 0, 0, step, 1, other)
    blocks = [e[2] for e in events if e[0] == "allocate"]
    if len(blocks) != 1 or blocks[0] % 7 or not 0 < blocks[0] // 7 <= 0x100:
        raise No(f"asks for {blocks} bytes for 7 elements")
    return blocks[0] // 7


def attempt(machine, operation, size):
    """The size of the elements and how many instructions can't run, when the function is that operation."""
    size = size or element_size(machine, operation)
    machine.ran, machine.compared = set(), {}
    for held in (VTABLE, 1, 0):                        # a count that is high, or about to be 0, in what an element points to
        ways = {}
        for count, room in SHAPES:
            for step in (0, 1, 4):
                for grows in (0, 1):
                    for argument in asked(operation, count, room):
                        rules, other, answer = Rules(count, room, step, grows, size), None, None
                        given = argument
                        if operation == "append":
                            if rules.room_for(count) <= count:
                                continue               # the endless loop
                            rules.append(("value", 0))
                            given = VALUE
                        elif operation == "access":
                            if argument >= room and not grows:
                                continue
                            rules.access(argument)
                            answer = (rules.block, argument)
                        elif operation in ("assign", "copy"):
                            other, given, answer = argument, OTHER, "the list"
                            if operation == "copy":
                                rules = Rules(0, 0, *argument[2:], size)
                            rules.resize(0)
                            rules.take(argument[0])
                        elif operation == "destroy":
                            rules.destroy()
                            answer = "the list"
                        else:
                            getattr(rules, operation)(argument)
                        events, fields, returned = machine.run((LIST, given or 0), count, room, step, grows, other, held)
                        check(events, rules, ways, machine)
                        blocks = {name: at for name, at, _ in machine.blocks} | {None: 0}
                        wanted = (blocks[rules.block], rules.count, rules.room, rules.step, rules.grows, TAG, 0, ALLOCATOR)
                        if fields != wanted:
                            raise No(f"leaves the list {fields}, not {wanted}")
                        if answer and returned != (LIST if answer == "the list" else blocks[answer[0]] + answer[1] * size & WORD):
                            raise No("returns something else")
    rest = machine.not_run()
    if rest and operation not in ("assign", "copy"):
        raise No(f"never ran: {' '.join(f'{at:08X}' for at in rest)}")
    return size, len(rest)


@functools.cache
def the_machine():
    return Machine()


def show(function, sizes, shown, inner):
    """(function, (operation, element size, functions its elements call, instructions that didn't run) or None, why not each)"""
    machine, why = the_machine(), []
    for operation in OPERATIONS:
        for size in (sorted(inner) or SIZES) if operation == "destroy" else [None]:
            machine.begin(function, sizes[function], shown)
            try:
                size, rest = attempt(machine, operation, size)
            except No as reason:
                why.append(f"{operation}{f' of {size} bytes' if size else ''}: {reason}")
                continue
            return function, (operation, size, sorted(machine.calls), rest), why
    return function, None, why


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--function", nargs="+", type=lambda x: int(x, 16))
    only = parser.parse_args().function
    with open(INVENTORY, newline="") as file:
        sizes = {int(row["address"], 16): int(row["size"]) for row in csv.DictReader(file, delimiter="\t")}
    sizes = {at: size for at, size in sizes.items() if at < GAME_END and 24 <= size <= LARGEST}
    code, calls = code_bin.bytes(), {}
    todo = set()
    for at, size in sizes.items():
        words = struct.unpack_from(f"<{size // 4}I", code, at - TEXT)
        calls[at] = {at + 4 * i + 8 + 4 * (((w & 0xFFFFFF) ^ 0x800000) - 0x800000) for i, w in enumerate(words) if w & 0x0E000000 == 0x0A000000}
        loads = {w & 0xFFF for w in words if w & 0x0FF00000 == 0x05900000}
        if 0x14 in loads and loads & {0x20, 0x24}:     # the allocator, and its functions that allocate and free
            todo.add(at)
    shown = {}
    with multiprocessing.get_context("spawn").Pool(min(4, os.cpu_count() or 1)) as pool:
        while todo:
            ranges = [(at, at + sizes[at]) for at in shown]
            tries = [pool.apply_async(show, (at, sizes, ranges, {shown[t][1] for t in calls[at] if t in shown})) for at in sorted(todo)]
            found = {}
            for function, copy, why in (t.get() for t in tries):
                if copy:
                    found[function] = copy
                if only and function in only:
                    print(f"{function:08X}: {copy or 'not shown'}", *why, sep="\n    ")
            shown |= found
            todo = {at for at in sizes if at not in shown and calls[at] & found.keys()}
    if only:
        return
    with open(TABLE, "w", newline="") as file:
        out = csv.writer(file, delimiter="\t", lineterminator="\n")
        out.writerow(["address", "operation", "element_size", "element_calls", "cannot_run"])
        for at, (operation, size, called, rest) in sorted(shown.items()):
            out.writerow([f"{at:08X}", operation, size, " ".join(called), rest or ""])
    print(f"{len(shown)} copies, {sum(sizes[at] for at in shown):,} bytes")


if __name__ == "__main__":
    main()
