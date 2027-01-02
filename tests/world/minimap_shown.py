#!/usr/bin/env python3
"""Which map the lower screen shows (src/game/minimap/minimap.cpp), ours against the original's: a group of levels is read and its maps are made (0x150980 with 0x16B604 and 0x18EDC8), another of its maps
is shown, or the same again, one is put away (0x18F2D4, 0x150F94), all are kept and taken back as at a checkpoint (0x18F934, 0x5106AC), and the map of a level is found (0x506DA0). After each:
which one is shown and for which of its levels, whether it is locked, goes along with a wave, flashes or has a mark, and of every map the squares' states, the pins and what the board has of it.

Made-up groups. Stood in for: all that is drawn, and what flashes as a map is shown (minimap_signs.py has that). Each condition has to go both ways. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import random
import struct
import sys

import minimap as base
import minimap_signs as signs
from branches import Branches
from minimap import allocate, arg, files, found, guest, name, put, said, same, string, there, uc, word, words
from minimap_signs import section_of, streams
from unicorn import UC_HOOK_CODE

FUNCTIONS = {0x150980: 0x150F84, 0x16B604: 0x16B754, 0x18EDC8: 0x18EFF4, 0x18F2D4: 0x18F3E4, 0x150F94: 0x150FB8, 0x506DA0: 0x506E08, 0x18F934: 0x18F964, 0x5106AC: 0x5106DC}
NEVER = {(0x1509A8, 0x1509B0): "a text is never null", (0x150A50, 0x150A58): "the game has a level", (0x150AA0, 0x150B04): "the four lights are what is drawn", 0x150B20: "a shown one is a map",
         (0x150B58, 0x150BA8): "the four lights", 0x150C4C: "a map has its data", 0x150CB4: "the board makes the section that it is asked for", 0x150CC0: "no section waits to be read", 0x150D1C: "a section has its own name's row",
         0x150D50: "that row is always a yes or no", (0x150DA0, 0x150DB0): "the same row", (0x150DC8, 0x150DD0): "how long a row is, which the board knows", 0x150E34: "the section isn't bound to another",
         (0x150EA8, 0x150EB0): "her mark is there", (0x150F48, 0x150F5C): "what scripts hear, left out", 0x16B61C: "what is drawn of the group before", (0x16B650, 0x16B65C): "the group's file was read", 0x16B6B8: "it was put away above",
         0x16B6C8: "the same", 0x16B6F4: "there is memory", 0x18EDDC: "the group's file was read", (0x18EE28, 0x18EE54): "there is memory for a map", (0x18EE80, 0x18EEC0): "how a widget is made", (0x18EF10, 0x18EF18): "the table of maps is there",
         0x18EF54: "there is memory", 0x18EF70: "a level has a name", (0x18F2FC, 0x18F304): "what the map lies in", 0x18F31C: "what is shown is one of the maps"}
GROUPS = {"one_made": base.LEVELS[::2], "two_made": base.LEVELS[1::2]}      # no level is in two
asked = []


def board_write():
    """0x1BF7F0: bytes of a size into a section, which 0x18D72C reads through the section's own stream."""
    size, at = words(arg(3), 2)
    keep_bytes(section_of(word(arg(1))), said(arg(2)), bytes(uc.mem_read(at, size)))
    return 0


def keep_bytes(its, what, value):
    key = guest.hash_of(what.encode())
    data = struct.pack("<I", len(value)) + value
    for at in guest.rows(its.at + 4, 12):
        if word(at) == key:
            put(at + 4, len(its.data))
            uc.mem_write(at + 8, b"c")
            break
    else:
        its.set(what, "b", 0)
        last = word(its.at + 4) + 12 * (word(its.at + 8) - 1)
        put(last + 4, len(its.data))
        uc.mem_write(last + 8, b"c")
    its.data += data
    put(its.at + 0x4C, len(its.data))


def kept_bytes(its, what):
    for at in guest.rows(its.at + 4, 12):
        if word(at) == guest.hash_of(what.encode()) and uc.mem_read(at + 8, 1) == b"c":
            size, = struct.unpack_from("<I", its.data, word(at + 4))
            return bytes(its.data[word(at + 4) + 4:word(at + 4) + 4 + size]).hex()
    return "none"


def seek():
    its = streams.get(arg(0))
    if not its:
        return base.seek_to()
    its.seek = arg(1) + (its.seek if arg(2) else 0)
    at = allocate(len(its.data) + 4)
    uc.mem_write(at, bytes(its.data))
    put(its.at + 0x40, at, 0, its.seek)
    return 1


def read():
    its = streams.get(arg(0))
    got = signs.read()
    if its:
        its.seek += got
        put(its.at + 0x48, its.seek)
    return got


def new_widget():
    uc.mem_write(arg(0), bytes(0x21C))
    uc.mem_write(arg(0) + 0xEC, b"\1")
    return arg(0)


def told(what):
    def does():
        asked.append((what, arg(1)))
        return 0
    return does


def reader():
    put(arg(0), 0, 0, 0, 0, guest.ALLOCATOR, 0)
    return arg(0)


STANDS = {0x1BF7F0: board_write, 0x1D1240: seek, 0x1D1230: read, 0x16B4C0: new_widget, 0x18CB3C: reader, 0x1CBC3C: lambda: uc.reg_read(guest.R[0]), 0x19E928: lambda: 0 if there.get("no memory") else allocate(arg(0)),
          0x16B914: told("seal"), 0x16BD84: told("husk"), 0x16C32C: told("mark"), 0x1A4D30: lambda: there["menus"], 0x1BB780: lambda: put(arg(0), word(arg(2))) or arg(0), 0x1EC200: lambda: there["map"],
          **dict.fromkeys((0x1337E8, 0x18E534, 0x18DE44, 0x16A35C, 0x16BF5C, 0x16A954, 0x16A454, 0x16A700, 0x16B774, 0x169FC0, 0x18406C, 0x1AFD04, 0x18C774, 0x18CAB8, 0x18CB78, 0x30490C, 0x1AF110, 0x18E1D0, 0x1CA2E8,
                           0x1AE6E8, 0x1E3788, 0x1AF714, 0x1AF8C8, 0x1AFBE4, 0x1AF928, 0x19E0E4, 0x1C9F88, 0x18CE4C, 0x1BD2D4, 0x1AFABC), lambda: 0)}
for address, does in STANDS.items():
    if address not in guest.HOOKS:
        guest.HOOKS[address] = uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=address, end=address)
guest.CALLED.update(STANDS)
ways = Branches(uc, *FUNCTIONS.items())


class Original:
    def __init__(self):
        self.object = there["map"] = allocate(0x2C0)
        uc.mem_write(self.object, bytes(0x2C0))
        there["menus"] = allocate(0x600)
        uc.mem_write(there["menus"], bytes(0x600))
        put(self.object, there["class"])
        empty = allocate(8)
        put(empty, 0, 0)
        for at in (0x134, 0x148):
            put(self.object + at, empty, 0, 0, 0, word(0x6E67E0) and 0x6E67E0)
        put(self.object + 0x1A8, 0, guest.ALLOCATOR, 4, 0, allocate(4 * 7), 7, 7)
        uc.mem_write(word(self.object + 0x1B8), bytes(28))
        self.widgets = []
        for at in (0x1F0, 0x204, 0x218, 0x29C, 0x2A0, 0x27C):
            widget, holder = allocate(0x164), allocate(12)
            uc.mem_write(widget, bytes(0x164))
            put(holder, 0, 1, widget), put(self.object + at, holder)
            self.widgets.append((at, holder))
        put(self.object + 0x208, 0xBF800000), put(self.object + 0x21C, 0xBF800000)

    def maps(self):
        out, at = [], word(self.object + 0x1D4)
        while at:
            out.append(word(at + 4))
            at = word(at + 8)
        return out

    def do(self, what, *given):
        asked.clear()
        if what == "show":
            group, level, from_game = given
            text, its = allocate(len(group) + 1), allocate(0x14)
            uc.mem_write(text, group.encode() + b"\0")
            put(its, text, len(group), 0, 0, 0x6E67E0)
            put(guest.STACK_TOP - 64, int(group != ""))    # whether a level begins
            guest.call(0x150980, self.object, its, name(level.encode()), from_game)
        elif what in ("keep", "back"):
            guest.call({"keep": 0x18F934, "back": 0x5106AC}[what], self.object, guest.GAME + 0x4A8)
        elif what == "away":
            guest.call(0x150F94, self.object)

    def find(self, level):
        guest.call(0x506DA0, self.object, name(level.encode()))
        its = uc.reg_read(guest.R[0])
        return f"found {self.maps().index(its) if its else -1}"

    def dump(self):
        o, maps = self.object, self.maps()
        shown = word(o + 0x1D8)
        real = lambda at: f"{word(o + at):x}"     # noqa: E731
        byte = lambda at: uc.mem_read(o + at, 1)[0]     # noqa: E731
        out = [f"shown {maps.index(shown) if shown else -1} {word(shown + 0x20C) if shown else 0} {string(o + 0x134) or '-'} {byte(0x274)} {byte(0x2BC)} {byte(0x1F4)} {real(0x208)} {byte(0x214)} {real(0x21C)} {byte(0x228)}"]
        for its in maps:
            data = word(its + 0x134)
            board = section_of(word(word(data + 4) + 0x10))
            pins = bytes(uc.mem_read(its + 0x1CC, 30)).hex()
            states = bytes(uc.mem_read(at + 4, 1)[0] for at in guest.rows(its + 0x13C, 8)).hex()
            key = guest.hash_of((said(data + 8) + "_discovered").encode())
            known = [int(board.data[word(at + 4)] != 0) for at in guest.rows(board.at + 4, 12) if word(at) == key]
            out.append(f"map {said(data + 4)} {states or '-'} {pins} {uc.mem_read(its + 0x138, 1)[0]} {uc.mem_read(its + 0x139, 1)[0]} {kept_bytes(board, 'CellsState') or '-'} {kept_bytes(board, 'MarkersState')} {known[0] if known else '-'}")
        return out


def levels_of(maps):
    return [[each for each in (said(word(its + 0x134) + 8 + 4 * i) for i in range(3)) if each] for its in maps]


def round_of(rng, ours):
    a = rng.choice
    signs.begin()
    groups = {}
    for group, its in GROUPS.items():
        base.LEVELS = its
        base.made_group(rng, group)
        groups[group] = dict(files)
    files.clear()
    for its in groups.values():
        files.update(its)
    theirs = Original()
    has_pictures = rng.random() < 0.7             # without them nothing flashes
    if not has_pictures:
        for at in (0x204, 0x218, 0x29C, 0x2A0) if rng.random() < 0.5 else (0x29C, 0x2A0):
            holder = word(theirs.object + at)
            put(theirs.object + at, 0) if rng.random() < 0.5 else put(holder + 8, 0)
    ours.send("shown", "begin")
    for _ in range(12):
        maps = theirs.maps()
        levels = levels_of(maps)
        every = [each for its in levels for each in its]
        # What is so beforehand: squares seen and lit up, pins, a wave, what flashes, and what an older board has.
        for i, its in enumerate(maps):
            if rng.random() < 0.6:
                continue
            cells = list(guest.rows(its + 0x13C, 8))
            states = bytes(a((0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11)) for _ in cells)
            for at, state in zip(cells, states):
                uc.mem_write(at + 4, bytes([state]))
            pins = bytes(a((0, 1, 2, 0x81, 0x90)) for _ in range(30))
            changed = [int(rng.random() < 0.7) for _ in range(2)]
            uc.mem_write(its + 0x1CC, pins), uc.mem_write(its + 0x138, bytes(changed))
            ours.send("shown", "set", i, states.hex() or "-", pins.hex(), *changed)
        for i, its in enumerate(maps):
            if rng.random() < 0.3:
                data, count = word(its + 0x134), len(list(guest.rows(its + 0x13C, 8)))
                what, size = a((("CellsState", count), ("MarkersState", 30)))
                value = bytes(rng.randrange(4) for _ in range(size))
                keep_bytes(section_of(word(word(data + 4) + 0x10)), what, value)
                ours.send("shown", "board", i, what, value.hex() or "-")
                found["an older board"] += 1
            if rng.random() < 0.2:
                board, what = section_of(word(word(word(its + 0x134) + 4) + 0x10)), said(word(its + 0x134) + 8) + "_discovered"
                for at in guest.rows(board.at + 4, 12):
                    if word(at) == guest.hash_of(what.encode()):
                        board.data[word(at + 4)] = 0
                        ours.send("shown", "unknown", i)
        now = [int(rng.random() < chance) for chance in (0.5, 0.3, 0.5)] + [a((0xBF800000, 0x3E800000)), int(rng.random() < 0.5), a((0xBF800000, 0x3F000000)), int(rng.random() < 0.5)]
        if not word(theirs.object + 0x1D8) or not has_pictures:
            now[3:] = 0xBF800000, 0, 0xBF800000, 0
        for at, value in zip((0x274, 0x2BC, 0x1F4), now):
            uc.mem_write(theirs.object + at, bytes([value]))
        put(theirs.object + 0x208, now[3]), put(theirs.object + 0x21C, now[5])
        uc.mem_write(theirs.object + 0x214, bytes([now[4]])), uc.mem_write(theirs.object + 0x228, bytes([now[6]]))
        ours.send("shown", "now", *now)
        what = a(("show",) * 7 + ("away", "away", "keep", "back", "find"))
        given, sent = (), ()
        is_shown = word(theirs.object + 0x1D8)
        if what == "find":
            level = a(every + ["elsewhere"])
            same(f"find {level}", [theirs.find(level)], ours.send("shown", "find", level))
            found["find"] += 1
            continue
        if what == "show":
            new = a(tuple(GROUPS) + ("",) * (4 if maps else 0))
            group = string(theirs.object + 0x134)
            if new and new != group:
                listed = files[f"gui/minimaps/{new}.bmsmd"] if f"gui/minimaps/{new}.bmsmd" in files else b""
                level = a([each for each in GROUPS[new] if each.encode() + b"\0" in listed] or ["elsewhere"])
                found["another group"] += 1
                from_game = 0
            else:
                level, from_game = a(every or ["elsewhere"]), int(rng.random() < 0.5)
                found["the same group"] += 1
                if not is_shown and rng.random() < 0.2:
                    level = "elsewhere"            # with one shown the original goes on through null
            given = (new, level, from_game)
            if from_game:                          # the map by its first level, and which of them by where she is
                put(guest.SCENARIO + 0xC, name(level.encode()))
                mine = [its for its in levels if level in its]
                given = (new, mine[-1][0] if mine else level, 1)
                found["from the game"] += 1
            sent = (new or "-", level)
        was = theirs.dump()
        put(guest.GAME + 0x318, guest.SCENARIO)
        theirs.do(what, *given)
        mine = ours.ask("shown", what, *sent)[0]
        same(f"{what} {given} after {was[0]}", theirs.dump(), mine)
        found[what] += 1
        if what == "show" and word(theirs.object + 0x1D8) not in (0, is_shown):
            if [each[0] for each in asked] != ["seal", "husk", "mark"]:
                raise SystemExit(f"what flashes: {asked}")
            found["another map"] += 1


def main():
    rng = random.Random("which map is shown")          # one in which no two of the names made up have the same hash, which one of our own did
    ours = base.Ours()
    there["elsewhere"] = guest.MEMORY + 0xF00000
    for _ in range(int(sys.argv[1]) if sys.argv[1:] else 200):
        round_of(rng, ours)
    ways.check(10, NEVER)
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
