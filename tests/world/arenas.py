#!/usr/bin/env python3
"""The fights that go from cave to cave, ours (src/game/world/arenas.h) against the original's: which groups are noted and forgotten (0x2A3D44 with 0x2A4590, each once by 0x59DBEC, and 0x2A40C4), what the level begins with (0x15D704 with
0x180D8C), which cave is next (0x1A5AAC), what is turned on and off for it and kept (0x1C60E0 with 0x1E359C), the last death (0x2A417C), and what scripts ask for (0x2A4104, 0x2A412C with 0x2A426C, 0x2A4234). Arenas of one to
four groups, what the blackboard has of them, the first cave and the random numbers are drawn.

Stood in for: beginning and ending a group (0x1E2240, 0x1E2340, which `spawns` has: noted alone), turning a trigger and a point on and off (0x17F5A0, 0x1B9B64: noted), the entity of a name (0x1C5E0C), which of the blackboard's
sections is the level's (0x1ED424, 0x1C5428, 0x1C53C4), the maps (0x1F58B0, 0x1F4978; there is no other: +0x1D8 is 0).
Never asked, as the original goes past its list: another cave for an arena that has one group, or none, once that is chosen; a death without an arena.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import spawns  # noqa: E402
from spawns import byte, guest, handle_of, room, signed, uc, word  # noqa: E402

SEED, CHANCE = 0x101000, 0x7C4CD8 + 0x38
found = collections.Counter()


def by_name():
    its = guest.said(guest.arg(1))
    return next((each["trigger"] for each in now.groups if each["trigger"] and "TG" + each["name"][2:] == its), 0)


def set_flag(at):
    def done():
        uc.mem_write(guest.arg(0) + at, bytes([guest.arg(1)]))
        return 0
    return done


def text_made():                                       # "Arena_%s_SG"
    form, its = guest.text_at(guest.arg(1)), guest.text_at(guest.arg(2))
    uc.mem_write(guest.arg(0), form.replace(b"%s", its) + b"\0")
    return 0


def value_there():                                     # whether the section has one of that name
    wanted = word(word(guest.arg(2)) + 0x10)
    return int(any(word(at) == wanted for at in guest.rows(guest.SECTION + 4, 12)))


def mark_goes():                                       # the Metroid finder's, with the Metroid of this group
    if guest.said(word(guest.arg(1) + 8) + 0x3C) == now.marked:
        now.marked = ""
    return 0


for each in (0x2A417C,):
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1E2240: lambda: uc.mem_write(guest.arg(0) + 0x78, b"\1") or 0, 0x1E2340: lambda: uc.mem_write(guest.arg(0) + 0x78, b"\0") or 0, 0x17F5A0: set_flag(0x18), 0x1B9B64: set_flag(0x1C4),
                0x1C5E0C: by_name, 0x1035B8: text_made, 0x1C53C4: value_there, 0x1F58B0: mark_goes, 0x1F4978: lambda: 0, 0x1A4D30: lambda: 0, 0x1E2FD0: lambda: 0, 0x1AE614: lambda: now.map}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self, seed, chance):
        global now
        now = self
        guest.begin()
        spawns.handles.clear()
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        for at, text in ((0x708230, b""), (0x707C44, b"entity_"), (0x707C30, b"_discovered")):
            guest.new_name(at, text)
        uc.mem_write(its := room(6), b"Intro\0")
        guest.put(0x7C4DA0, its)
        uc.mem_write(guest.SECTION, bytes(0x60))
        for its_list in (4, 0x1C):
            guest.put(guest.SECTION + its_list + 0xC, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, guest.SECTION + 0x34)
        guest.put(CHANCE, chance)
        guest.call(SEED | 1, seed)
        self.groups, self.map, self.list, self.marked = [], room(0x200), guest.SCENARIO + 0x54, ""
        guest.put(guest.SCENARIO + 0x290, 0)
        guest.put(self.list, guest.SCENARIO, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)

    def group(self, name, arena, trigger, *points):
        entity, part = room(0x1C8), room(0x1D8)
        guest.new_name(entity + 0x3C, name.encode())
        guest.put(part + 8, entity)
        guest.new_name(part + 0xC8, arena.encode() if arena != "-" else b"")
        rows = []
        for each in points:
            its, of = room(0x1C8), room(0x9C)
            guest.new_name(its + 0x3C, each.encode())
            guest.put(of + 8, its)
            rows.append(of)
        guest.put(part + 0x30, at := room(4 * len(rows) + 4), len(rows))
        guest.put(at, *rows)
        its = 0
        if trigger:
            its, turns = room(0x1C8), room(0x1D0)
            guest.put(its + 0x144, turns)
        self.groups.append({"name": name, "part": part, "trigger": its})

    def do(self, what, *given):
        text = lambda each: guest.new_name(room(4), each.encode())                   # noqa: E731
        if what == "new":
            self.new(*given)
        elif what == "group":
            self.group(*given)
        elif what == "add":                          # as 0x3872A8 does
            row = room(8)
            guest.put(row, self.groups[given[0]]["part"], 0)
            guest.call(0x59DBEC, guest.SCENARIO, self.groups[given[0]]["part"])
            if uc.reg_read(guest.R[0]):
                guest.put(row + 4, word(guest.SCENARIO + 0x290))
                guest.put(guest.SCENARIO + 0x290, row)
                guest.call(0x2A3D44, self.list, self.groups[given[0]]["part"])
        elif what in ("remove", "dies"):
            guest.call({"remove": 0x2A40C4, "dies": 0x2A417C}[what], self.list, self.groups[given[0]]["part"])
        elif what == "mark":
            self.marked = given[0]
        elif what == "begin":
            guest.call(0x15D704, self.list)
        elif what == "default":
            guest.call(0x2A4104, self.list, text(given[0]), text(given[1]))
        elif what == "select":
            guest.call(0x2A412C, self.list, text(given[0]), text(given[1]))
        elif what == "another":
            guest.call(0x2A4234, self.list, text(given[0]))
        elif what == "flag":
            guest.put(flag := room(4), given[1])
            guest.put(section := room(4), guest.SECTION_ID)
            guest.call(0x1DB19C, guest.GAME + 0x4A8, section, text(given[0]), flag)
        elif what == "text":
            uc.mem_write(its := room(len(given[1]) + 1), given[1].encode() + b"\0")
            guest.call(0x1F7B8C, guest.SECTION + 4, text(given[0]), its)
        said = [f"marked {self.marked}"] if self.marked else []
        said += sorted(self.kept())
        for at in guest.rows(self.list + 4, 0x38):
            said.append(f"arena {guest.said(at)} first '{guest.said(at + 0x1C)}' now {self.named(word(at + 0x20))} over {byte(at + 0x24)} of" + "".join(" " + self.named(word(each)) for each in guest.rows(at + 4, 4)))
        for each in self.groups:
            points = guest.rows(each["part"] + 0x30, 4)
            said.append(f"group {each['name']} {byte(each['part'] + 0x78)} trigger {byte(word(each['trigger'] + 0x144) + 0x18) if each['trigger'] else '-'}" + "".join(f" {byte(word(word(p) + 8) + 0x1C4)}" for p in points))
        return said

    def named(self, handle):
        return guest.said(word(word(handle + 8) + 8) + 0x3C) if handle and word(handle + 8) else "-"

    def kept(self):
        names = {guest.hash_of(text): text.decode() for text in guest.ids}
        for at in guest.rows(guest.SECTION + 4, 12):
            its_hash, offset, kind = guest.words(at, 3)
            value = word(guest.SECTION + 0x34 + 0x14) + offset
            yield f"kept {names[its_hash]} {guest.text_at(value).decode() if kind & 0xFF == 0x73 else byte(value) if kind & 0xFF == 0x62 else signed(value)}"


def requests(rng):
    a = rng.choice
    yield "new", rng.randrange(1 << 31), struct.unpack("<I", struct.pack("<f", a((0, 0.3, 0.3, 1))))[0]
    arenas = {name: [f"SG_{name}_{letter}" for letter in "ABCD"[:rng.randrange(1, 5)]] for name in ("Cave", "Hall")[:a((1, 2))]}
    groups = [(name, arena) for arena, names in arenas.items() for name in names] + [("SG_alone", "-")]
    rng.shuffle(groups)
    for name, arena in groups:
        points = [f"SP_{name[3:]}", f"SP_Intro_{name[3:]}"][:a((1, 2, 2, 2))]
        rng.shuffle(points)
        yield "group", name, arena, a((0, 1, 1, 1)), *points
    chosen, there = set(), {}
    for i, (name, arena) in enumerate(groups):
        for _ in range(a((1, 1, 2))):
            yield "add", i
        there.setdefault(arena, []).append(name)
    for arena, names in arenas.items():
        if rng.random() < 0.5:
            yield "default", arena, a((*names, "SG_none"))
        if rng.random() < 0.5:
            yield "text", f"Arena_{arena}_SG", a((*names, "SG_none"))
        if rng.random() < 0.3:
            yield "text", f"Arena_{arena}_PREV_SG", a((*names, *names, "SG_none"))
        if rng.random() < 0.5:
            yield "flag", f"Arena_{arena}_UseIntro", a((0, 1))
        if rng.random() < 0.15:
            yield "flag", f"Arena_{arena}_AllDead", a((0, 1))
    for _ in range(12):
        what, arena = a(("begin", "another", "another", "another", "another", "select", "dies", "default", "flag", "remove")), a((*arenas, "None"))
        names = there.get(arena, [])
        yield "mark", a(groups)[0]
        if what == "begin":
            if any(len(there[each]) < 2 and each in chosen for each in arenas) or any(not there[each] for each in arenas):
                continue
            chosen.update(arenas)
            yield (what,)
        elif what == "another":
            if arena != "None" and (not names or len(names) < 2 and arena in chosen):
                continue
            chosen.add(arena)
            yield what, arena
        elif what in ("select", "default"):
            chosen |= {arena} if what == "select" else set()
            yield what, arena, a((*names, "SG_none"))
        elif what == "dies":
            yield what, rng.randrange(len(groups))
        elif what == "flag" and arena != "None":
            yield what, f"Arena_{arena}_{a(('UseIntro', 'UseIntro', 'AllDead'))}", a((0, 1))
        elif what == "remove" and rng.random() < 0.4:
            i = rng.randrange(len(groups))
            if groups[i][0] in there[groups[i][1]]:
                there[groups[i][1]].remove(groups[i][0])
                yield what, i


def main():
    rng = random.Random("arenas")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count, before = Original(), 0, []
    for _ in range(1500):
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0], wanted != before] += 1
            found["comes out"] += line[0] == "another" and any("UseIntro 1" in each for each in wanted)
            found["mark goes"] += line[0] != "new" and any("marked" in each for each in before) and not any("marked" in each for each in wanted)
            found["forgotten"] += any("_discovered 0" in each for each in wanted)
            before = wanted
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in (("begin", True), ("another", True), ("another", False), ("select", True), ("select", False), ("dies", True), ("default", True), ("remove", True), "comes out", "forgotten", "mark goes"):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['another', True]} times another cave")


if __name__ == "__main__":
    main()
