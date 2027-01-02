#!/usr/bin/env python3
"""The map of the lower screen (src/game/minimap/), as ours has it and as the original does: its files (0x1AE714 with 0x1CD974 and 0x1CE270), its grid
(0x1CA41C), where Samus is on it and what she sees by that (0x506F30 with 0x1D8C18), and what is kept of it (0x18D56C, 0x18D72C).

Without an argument: made-up maps, and damaged files, which only ours is given. With "real": the maps of the player's dump. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools"), str(ROOT / "tests/world")]
import sub_areas as guest  # noqa: E402
from sub_areas import CALLED, R, allocate, arg, name, put, text_at, uc, word, words  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

NAMES = {0x708C04: "s000_surface", 0x708C08: "s010_area1", 0x708C0C: "s020_area2", 0x708C10: "s025_area2b", 0x708C14: "s028_area2c", 0x708C18: "s030_area3", 0x708C1C: "s033_area3b",
         0x708C20: "s036_area3c", 0x708C24: "s040_area4", 0x708C28: "s050_area5", 0x708C2C: "s060_area6", 0x708C30: "s065_area6b", 0x708C34: "s067_area6c", 0x708C38: "s070_area7",
         0x708C3C: "s090_area9", 0x708C40: "s100_area10", 0x707BF4: "husk", 0x707C18: "itemspherehspec", 0x707C24: "itemenabledheat", 0x707C48: "Metroid_A", 0x707CE8: "itemenabled",
         0x707FE4: "charge", 0x7081B8: "door", 0x708224: "elevator", 0x7086B4: "item_", 0x708774: "itemsphere", 0x708D0C: "Shield", 0x708E58: "systemmechdna", 0x708E6C: "teleporter",
         0x707BEC: "MarkersState", 0x707FBC: "CellsState", 0x708230: ""}
LEVELS = [NAMES[0x708C04 + 4 * i] for i in range(16)] + ["another"]
KINDS = ["elevator", "itemsphere", "itemspherehspec", "itemenabled", "itemenabledheat", "item_missile", "an item_", "teleporter", "Metroid_A", "Metroid_B", "systemmechdna", "husk", "elevator2", "",
         "door_left", "doorright", "chargedoorleft", "door_charge_right", "door", "opendoorf"]
ENTITIES, TEXTS, LOOKS = ("LE_Door", "LE_Shield_1", "", "x"), ("", "#A_NAME"), (0, 1, 7, 256)
NOWHERE = 0x80000001
found = collections.Counter()
files, opened, there = {}, [], {}
kept, writes = {}, []


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def real_of(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def single(value):
    return real_of(bits(value))


# The original's side.
def open_file():
    path = text_at(word(arg(1))).decode()
    opened.append(path)
    if path not in files:
        return 0
    at = allocate(len(files[path]))
    uc.mem_write(at, files[path])
    put(arg(0) + 0x14, at, len(files[path]))
    return 1


def read_file():
    file, to, count = arg(0), arg(1), arg(2)
    if file == guest.SECTION + 0x34:
        uc.mem_write(to, bytes(there["data"][there["seek"]:there["seek"] + count]))
        there["seek"] += count
        put(file + 0x14, there["seek"])
        return count
    seek = word(file + 0xC)
    uc.mem_write(to, bytes(uc.mem_read(word(file + 0x14) + seek, count)))
    put(file + 0xC, seek + count)
    return count


def seek_to():
    if arg(0) == guest.SECTION + 0x34:
        there["seek"] = arg(1) + (there["seek"] if arg(2) else 0)
    else:
        put(arg(0) + 0xC, arg(1))
    return 0


def write_bytes():
    size, at = words(arg(3), 2)
    what, value = guest.said(arg(2)), bytes(uc.mem_read(at, size))
    writes.append((word(arg(1)), what, value))
    if "rows" in there:
        there["rows"].setdefault(what, (len(there["data"]), "c"))      # over what was there, however long that was, and with the kind that it had
        begins = there["rows"][what][0]
        there["data"][begins:begins + 4 + size] = struct.pack("<I", size) + value
        show_section()
    return 0


def show_section():
    rows = there["rows"]
    for i, (what, (begins, kind)) in enumerate(rows.items()):
        put(there["table"] + 12 * i, guest.hash_of(what.encode()), begins, ord(kind))
    put(guest.SECTION + 4, there["table"], len(rows), len(rows))
    uc.mem_write(there["at"], bytes(there["data"]))
    put(guest.SECTION + 0x40, there["at"])


def read_back(what):
    begins, kind = there["rows"].get(what, (0, None))
    if kind != "c":
        return "none"
    return bytes(there["data"][begins + 4:begins + 4 + struct.unpack_from("<I", there["data"], begins)[0]]).hex()


def write_known():
    writes.append((word(arg(1)), guest.said(arg(2)), bytes(uc.mem_read(arg(3), 1))))
    return 0


STANDS = {0x190668: lambda: put(arg(0), arg(1)) or arg(0), 0x1B267C: lambda: put(arg(0), word(arg(1))) or arg(0), 0x191690: open_file, 0x1D1240: seek_to, 0x1D1230: read_file,
          0x19E928: lambda: allocate(arg(0)), 0x30490C: lambda: 0, 0x1BEDB4: lambda: allocate(arg(0)), 0x2FE4A0: lambda: 0, 0x1BF7F0: write_bytes,
          0x1A5654: lambda: there["player"], 0x1BB780: lambda: put(arg(0), word(arg(2))) or arg(0), 0x1A8F44: lambda: 0, 0x1EB828: lambda: there["ball"], 0x1802CC: lambda: 1,
          0x158D6C: lambda: there["camera"], 0x4E9B5C: lambda: 0, 0x1E2FD0: lambda: 0, 0x1F4978: lambda: 0, 0x1F5AEC: lambda: 0, 0x20FAA0: lambda: 0,
          **dict.fromkeys((0x1AF714, 0x1BD2D4, 0x1E4B7C, 0x1B2750, 0x18EFFC, 0x1AF928, 0x449CF8), lambda: 0),   # how it moves on the screen
          0x1EC200: lambda: there["elsewhere"], 0x1AF310: lambda: 0, 0x1DB19C: write_known}
for address, does in STANDS.items():
    if address not in CALLED:
        guest.HOOKS[address] = uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=address, end=address)
CALLED.update(STANDS)


def begin():
    guest.begin()
    for slot, text in NAMES.items():
        guest.new_name(slot, text.encode())


def string(at):
    return text_at(word(at)).decode()


def said(at):
    return guest.said(at)


class Map:
    """One of the original's maps, with an object of our own around it."""

    def __init__(self, data):
        self.data, self.object = data, allocate(540)
        uc.mem_write(self.object, bytes(540))
        put(self.object + 0x134, data)
        for at in (0x13C, 0x154, 0x16C, 0x184, 0x19C, 0x1B4):
            put(self.object + at, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1CA41C, self.object)
        self.levels = [said(data + 8 + 4 * i) for i in range(3)]
        self.columns, self.rows = words(data + 0x6C, 2)

    def dump(self):
        """As our program says it."""
        data, out = self.data, []
        out.append(" ".join(["map", said(data + 4), *(each or "-" for each in self.levels), *(f"{each:x}" for at, count in ((0x14, 14), (0x54, 8)) for each in words(data + at, count))]))
        for square in guest.rows(data + 0x74, 0x1C):
            signs = word(square + 0x14)
            out.append(" ".join(["square", *(f"{each:x}" for each in (*words(square, 4), *uc.mem_read(square + 0x18, 4)))]))
            for at in range(signs + 4, signs + 4 + 0x5C * word(signs), 0x5C) if signs else ():
                out.append(f"sign '{string(at + 4)}' '{string(at + 0x18)}' '{said(at + 0x44)}' {said(at + 0x3C)} " + " ".join(f"{each:x}" for each in (*words(at + 0x2C, 4), word(at + 0x40))))
        first = word(data + 0x74)
        out.append("grid " + " ".join(f"{(word(at) - first) // 0x1C if word(at) else -1}" for at in guest.rows(self.object + 0x13C, 8)))
        return out

    def states(self):
        return bytes(uc.mem_read(at + 4, 1)[0] for at in guest.rows(self.object + 0x13C, 8))

    def set_states(self, states):
        for at, state in zip(guest.rows(self.object + 0x13C, 8), states):
            uc.mem_write(at + 4, bytes([state]))


def read_maps(group):
    opened.clear()
    group_name, reader = allocate(0x14), allocate(0x18)
    its = f"gui/minimaps/{group}.bmsmd".encode()
    path = allocate(len(its) + 1)
    uc.mem_write(path, its + b"\0")
    put(group_name, path, len(its), 0, 0, 0)
    put(reader, 0, 0, 0, 0, guest.ALLOCATOR, 0)
    guest.call(0x1AE714, reader, group_name)
    maps, group_at = [], word(reader + 8)
    while group_at:
        at = word(word(group_at) + 0x1C) if word(word(group_at) + 0x18) else 0
        while at:
            maps.append(Map(word(at)))
            at = word(at + 4)
        group_at = word(group_at + 4)
    return maps, list(opened)


# Our side.
class Ours:
    def __init__(self):
        self.program = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding="latin-1")

    def say(self, *line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=self.program.stdin, flush=True)

    def send(self, *line):
        self.say(*line)
        out = []
        while (its := self.program.stdout.readline()) != ".\n":
            if not its:
                raise SystemExit(f"ours came to an end at {str(line)[:300]}, after {out[-5:]}")
            out.append(its.rstrip("\n"))
        return out

    def read_maps(self, group):
        return self.ask("read", group)

    def ask(self, *line):
        """What it says to that, while it is given the files that it opens."""
        self.say(*line)
        asked, out = [], []
        while (its := self.program.stdout.readline()) != ".\n":
            if not its:
                raise SystemExit(f"ours came to an end at {line}, while it read {asked}")
            if its.startswith("open "):
                asked.append(its[5:-1])
                self.say(files[asked[-1]].hex() or "-" if asked[-1] in files else "none")
            else:
                out.append(its.rstrip("\n"))
        return out, asked


def same(what, wanted, got):
    if wanted != got:
        differing = [f"  original {a}\n  ours     {b}" for a, b in zip(wanted, got) if a != b][:4]
        raise SystemExit("\n".join([f"{what}: {len(wanted)} and {len(got)}", *differing]))


# Made-up maps.
def text(its):
    return its.encode() + b"\0"


def made_level(rng, level, columns, rows):
    """Squares here and there, some twice as wide or high, and how many. The original has room for two signs in each, and loses those there were if there are more squares than the list says."""
    a, u = rng.choice, rng.uniform
    low = [single(u(-500, 500)), single(u(-500, 500))]
    size = [a((100.0, 64.5)), 80.0]
    squares, is_plain = [], rng.random() < 0.5
    for row in range(rows):
        for column in range(columns):
            if rng.random() < (0.05 if is_plain else 0.25):
                continue
            x, y = (low[0] + column * size[0], low[1] + row * size[1])
            wide, high = (1, 1) if is_plain else (a((1, 1, 1, 2)), a((1, 1, 1, 2)))
            if not is_plain and rng.random() < 0.3:
                x, y, wide, high = x - size[0], y - a((0, 1)) * size[1], wide + 1, high + 1
            walls = a((0, 1 << rng.randrange(8), 1 << rng.randrange(8) | 1 << rng.randrange(8))) if is_plain else a((0, 0, 0xF0, 0x0F, rng.randrange(256), 300))
            signs = []
            for _ in range(a((0, 0, 0, 1, 2))):
                signs.append(text(a(ENTITIES)) + text(a(TEXTS)) + text(a(KINDS)) + struct.pack("<ifff", rng.randrange(-3, 9), u(-900, 900), u(-900, 900), 0))
            squares.append(struct.pack("<iiffffiii", column, row, x, y, x + wide * size[0], y + high * size[1], walls, a(LOOKS), len(signs)) + b"".join(signs))
    if rng.random() < 0.3 and squares:
        squares.append(a(squares))      # the same place again
    rng.shuffle(squares)
    header = struct.pack("<ffiiffff", *size, columns, rows, *low, low[0] + columns * size[0], low[1] + rows * size[1])
    return b"MMSD\1\0\0\0" + text(level) + header + struct.pack("<i", len(squares)) + b"".join(squares), len(squares)


def made_group(rng, group):
    """The files of a group of levels, with some that are missing."""
    a = rng.choice
    files.clear()
    levels = rng.sample(LEVELS, 6)
    data = b"MSMD\1\0\0\0" + struct.pack("<i", a((1, 1, 2)))
    for part in range(struct.unpack_from("<i", data, 8)[0]):
        mine = [levels.pop() for _ in range(a((1, 2, 3)))]
        maps = [mine] if rng.random() < 0.7 else [[each] for each in mine]
        data += text("a group") + struct.pack("<i", len(maps))
        for names in maps:
            columns, rows = a((1, 3, 9)), a((2, 6))
            shifts = [(a((0, 1, -1)), a((0, 2))) for _ in names[1:]]
            offsets = [single(a((0, 0, 1.5, -2))), single(a((0, 0, 3)))]
            made = [made_level(rng, names[0], columns, rows)] + [made_level(rng, each, a((1, 3)), a((1, 4))) for each in names[1:]]
            files.update({f"gui/minimaps/{group}/{each}.bmsmsd": its for each, (its, _) in zip(names, made)})
            data += text(names[0]) + struct.pack("<iiffiiiiiiii", 3, -4, *offsets, 5, 6, sum(count for _, count in made), 7, 8, columns - 1 + a((0, 0, 1)), rows - 1 + a((0, 0, 1)), len(names) - 1)
            for each, (column, row) in zip(names[1:], shifts):
                data += text(each) + struct.pack("<ffii", *(single(a((0, 2.5, -1, 6))) for _ in range(2)), max(column, 0), row)
    if rng.random() < 0.15:
        del files[a(sorted(files))]
        found["a file missing"] += 1
    files[f"gui/minimaps/{group}.bmsmd"] = data
    if rng.random() < 0.03:
        del files[f"gui/minimaps/{group}.bmsmd"]


# Her way.
def compare_walk(rng, ours, maps, number, steps):
    """She goes about the map of that number, by both."""
    a, u = rng.choice, rng.uniform
    its = maps[number]
    map_object, squares, ends = allocate(704), list(guest.rows(its.data + 0x74, 0x1C)), words(its.data + 0x54, 6)
    level = rng.randrange(sum(bool(each) for each in its.levels))
    uc.mem_write(map_object, bytes(704))
    put(map_object + 0x188, NOWHERE, NOWHERE)
    put(map_object + 0x1D8, its.object)
    picture, menu, shown = allocate(12), allocate(12), allocate(0x140)
    put(picture + 8, shown), put(menu + 8, shown), put(shown + 0x134, 1)
    put(map_object + 0x27C, menu, picture)
    put(its.object + 0x20C, level)
    states = [a((0,) * a((4, 40)) + (1, 2, 3, 4, 5, 8, 11)) for _ in its.states()]
    its.set_states(states)
    uc.mem_write(its.object + 0x138, b"\0\0")
    ours.send("walk", number, level, bytes(states).hex())
    player, camera, elevator = allocate(0x150), allocate(12), allocate(0xA0)
    low_x, low_y, high_x, high_y, wide, high = (real_of(each) for each in ends)
    offset = [real_of(each) for each in words(its.data + 0x14 + 8 * level, 2)]
    if not squares:
        return

    def somewhere():
        square = a(squares)
        x0, y0, x1, y1 = (real_of(each) for each in words(square, 4))
        return [x0 + (x1 - x0) * a((0, 0.5, 1, rng.random())), y0 + (y1 - y0) * a((0, 0.5, 1, rng.random()))]
    at = somewhere()
    for _ in range(steps):
        way = rng.random()
        if way < 0.35:
            at = [at[0] + a((1, -1)) * wide, at[1] + a((1, -1)) * high]
        elif way < 0.7:
            at = [at[0] + a((0, 1, -1)) * wide * a((0.3, 1, 1)), at[1] + a((0, 1, -1)) * high * a((0.3, 1, 1))]
        elif way < 0.85:
            at = [at[0] + a((0, 0, 3, -3)) * wide * u(0.5, 1), at[1] + a((0, 0, 3, -3)) * high * u(0.5, 1)]
        else:
            at = somewhere()
        ball = rng.random() < 0.3
        hers = [single(at[0] - offset[0] * wide), single(at[1] - offset[1] * high + (0 if ball else 84.656)), single(u(-9, 9))]
        views = [[single(each + u(-400, 400)) for each in hers] for _ in range(2)]
        there["player"] = player if rng.random() > 0.02 else 0
        there["ball"], there["camera"] = int(ball), camera
        put(player + 0x70, bits(hers[0])), put(player + 0x80, bits(hers[1])), put(player + 0x90, bits(hers[2]))
        put(camera, *(bits(each) for each in views[0]))
        put(elevator + 0x70, bits(views[1][0])), put(elevator + 0x80, bits(views[1][1])), put(elevator + 0x90, bits(views[1][2]))
        jumps, locked, instead, asked = (int(rng.random() < chance) for chance in (0.05, 0.06, 0.06, 0.02))
        moves = a((0,) * 60 + (1, 2))
        if jumps:
            uc.mem_write(map_object + 0x229, b"\1")
        uc.mem_write(map_object + 0x274, bytes([locked]))
        put(map_object + 0x278, elevator if instead else 0)
        uc.mem_write(guest.GAME + 0x284, bytes([asked]))
        of_level = a((its.levels[level],) * 40 + ("", "elsewhere"))
        put(guest.SCENARIO + 0xC, name(of_level.encode()))
        seconds = single(a((1 / 30, 1 / 60)))
        uc.reg_write(guest.arm.UC_ARM_REG_S0, bits(0.1 if moves == 2 else 0.05))
        if moves:
            guest.call(0x51053C if moves == 1 else 0x510704, map_object)
        uc.reg_write(guest.arm.UC_ARM_REG_S0, bits(seconds))
        guest.call(0x506F30, map_object)
        last = word(map_object + 0x184)
        flags = [*uc.mem_read(map_object + 0x229, 2), uc.mem_read(map_object + 0x274, 1)[0], uc.mem_read(map_object + 0x28C, 1)[0], uc.mem_read(its.object + 0x138, 1)[0]]
        now = its.states()
        wanted = [" ".join([f"{(last - squares[0]) // 0x1C if last else -1}", *(f"{each:x}" for each in (*words(map_object + 0x188, 2), *flags, int(word(map_object + 0x278) != 0), word(map_object + 0x284))), now.hex()])]
        line = ["step", moves, int(there["player"] != 0), int(ball), *(bits(each) for each in (*hers, *views[0], *views[1])), jumps, locked, instead, asked, of_level or "-", bits(seconds)]
        same(f"a step on the map of {its.levels}, {line}", wanted, ours.send(*line))
        changed = sum(a != b for a, b in zip(states, now))
        found["a square seen"] += changed == 1
        found["several seen at once"] += changed > 1
        found["a corner"] += changed == 2 and way < 0.7
        found["the camera's place"] += uc.mem_read(map_object + 0x22A, 1)[0]
        states = list(now)


def compare_kept(rng, ours, its, number):
    """What of it goes into the board, and what comes of that."""
    a = rng.choice
    states, pins = bytes(rng.randrange(12) for _ in its.states()), bytes(rng.randrange(256) for _ in range(30))
    changed = [a((0, 1)), a((0, 1, 1))]
    its.set_states(states)
    uc.mem_write(its.object + 0x1CC, pins)
    uc.mem_write(its.object + 0x138, bytes(changed))
    writes.clear()
    guest.call(0x18D56C, its.object, guest.GAME + 0x4A8)
    section = guest.hash_of(said(its.data + 4).encode())
    if any(each != section for each, _, _ in writes):
        raise SystemExit("the original keeps it elsewhere")
    kept = {what: data.hex() for _, what, data in writes}
    wanted = [" ".join([kept.get("CellsState", "none"), kept.get("MarkersState", "none"), *(f"{each:x}" for each in uc.mem_read(its.object + 0x138, 2))])]
    same(f"what is kept of {its.levels}", wanted, ours.send("keep", number, states.hex(), pins.hex(), *changed))
    # Back again: as it was kept, of another size, of another kind, or not there at all.
    values, data = [], b""
    for what, usual in (("CellsState", len(states)), ("MarkersState", 30)):
        kind = a(("c", "c", "c", "c", "i", None))
        length = a((usual, usual, usual, usual - 1, usual + 1, 0))
        value = bytes(rng.randrange(4 if what == "CellsState" else 256) for _ in range(length))
        if kind == "c" and length == usual:
            found["taken back"] += 1
        values.append((what, kind, len(data), value))
        if kind:
            data += struct.pack("<I", length) + value if kind == "c" else struct.pack("<I", 7)
    uc.mem_write(guest.SECTION, bytes(0x60))
    there.update(data=bytearray(data), seek=0, rows={what: (begins, kind) for what, kind, begins, _ in values if kind}, table=allocate(48), at=allocate(len(data) + len(states) + 64))
    show_section()
    guest.call(0x18D72C, its.object, guest.GAME + 0x4A8)
    wanted = [" ".join([its.states().hex(), bytes(uc.mem_read(its.object + 0x1CC, 30)).hex(), read_back("CellsState"), read_back("MarkersState"), *(f"{each:x}" for each in uc.mem_read(its.object + 0x138, 2))])]
    line = ["back", number]
    for _, kind, _, value in values:
        line += [kind or "none", value.hex() or "-"]
    same(f"what is taken back of {its.levels}: {line}", wanted, ours.send(*line))
    del there["rows"]


def compare_seen_all(rng, ours, maps, number):
    its = maps[number]
    for scan in (0, 1):
        states = bytes(rng.randrange(4) for _ in its.states())
        its.set_states(states)
        uc.mem_write(its.object + 0x138, b"\0\0")
        put(its.object + 0x1EC, 1)
        guest.call(0x4E6DE4 if scan else 0x4E6494, its.object)
        same(f"all of {its.levels} seen, {scan}", [its.states().hex()], ours.send("all", number, scan, states.hex()))


def compare_group(rng, ours, group, steps):
    begin()
    maps, asked = read_maps(group)
    wanted = [line for each in maps for line in each.dump()]
    got, we_asked = ours.read_maps(group)
    same(f"the files that {group} asks for", asked, we_asked)
    same(f"the maps of {group}", wanted, got)
    found["maps"] += len(maps)
    for number, its in enumerate(maps):
        for level_count in its.levels:
            found["levels"] += bool(level_count)
        for _ in range(4):
            compare_walk(rng, ours, maps, number, steps)
        for _ in range(4):
            compare_kept(rng, ours, its, number)
        compare_seen_all(rng, ours, maps, number)


def main():
    rng = random.Random("minimap")
    ours = Ours()
    there["elsewhere"] = guest.MEMORY + 0xF00000   # a map that shows none
    if sys.argv[1:] == ["real"]:
        import packs
        dump = packs.RomFs(os.environ["MSR_DUMP"])
        files.update({path: dump.read(path) for path in dump.files if path.startswith("gui/minimaps/")})
        compare_group(rng, ours, "c10_samus", 160)
        if found["maps"] != 9 or found["levels"] != 16:
            raise SystemExit(f"not all maps: {found}")
    else:
        for i in range(300):
            made_group(rng, f"c{i}_made")
            compare_group(rng, ours, f"c{i}_made", 20)
        for _ in range(400):            # cut off or with a word of another value: only ours, which has to come through it
            made_group(rng, "damaged")
            path = rng.choice(sorted(files))
            data = bytearray(files[path])
            if rng.random() < 0.5:
                del data[rng.randrange(len(data)):]
            else:
                struct.pack_into("<I", data, rng.randrange(8, len(data) - 4), rng.choice((0xFFFFFFFF, 0x7FFFFFFF, 0x10000, 0)))
            files[path] = bytes(data)
            ours.read_maps("damaged")
    for case in ("a square seen", "several seen at once", "a corner", "the camera's place", "taken back"):
        if found[case] < 15:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
