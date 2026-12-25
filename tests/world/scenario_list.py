#!/usr/bin/env python3
"""The scenario object (0x158614) and what a level's list (.bmsld, 0x157910) puts in it, ours (src/game/world/scenario.h) against the original's: the
points, paths, shapes and cameras; which actors, of which file, where they stand and which way they face, what each part is told and in which order;
which files the scenario keeps, and its groups. The actors that no sub-area has get a group of their own (0x15E808). Then some actors and some that aren't of the list are turned on, two groups too, and the scenario ends.

Without an argument: drawn lists of drawn actor files, and damaged ones, which only ours is given. With "real": every level's list in the player's
dump, with the actor files it names. The original's scenario is its own, with its lists and its walls. The parts are as in entities.py. Run by
the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_lists as lists  # noqa: E402
import entity_steps as steps  # noqa: E402
from entities import GAME, R, arm, byte, call, files, hexed, name_at, out, put, text_at, uc, word  # noqa: E402
from unicorn import UcError  # noqa: E402

LISTS = 19
LOOSE = "eg_SubArea__NO_SUBAREA_RUNTIME"
ACTORS, GROUPS = (b"door", b"door_1", b"x", b"y", b"z", b"nobody"), (b"one", b"two", b"three")     # few, so that names come twice
state = entities.state
for at, way in {0x1ACA48: "placed", 0x1ACA54: "turned"}.items():     # the model's part is told where it stands
    uc.hook_add(entities.UC_HOOK_CODE, entities.at_part(way, 0x160, arm.UC_ARM_REG_R6, R[1]), begin=at, end=at)


def text(at, letters):
    uc.mem_write(at, letters.encode() + b"\0")
    return at


def scenario():
    game, at = word(GAME), files.allocate(0x54C)
    call(0x158614, at, text(files.SCRATCH + 0x700, "level"), text(files.SCRATCH + 0x720, "scenario"))
    put(game + 0x318, at)
    call(0x125844, game + 0x34, 0, 4)              # the enemies' groups
    put(game + 0x7CC, files.ALLOCATOR, 0x13)       # the texts at +0x7BC, which ours leaves out
    steps.scene.update(at=at)


def without_end(function, *arguments):
    """As call(), for what takes more steps than that allows."""
    for register, value in zip(R, arguments):
        uc.reg_write(register, value)
    uc.reg_write(files.SP, files.STACK_TOP - 64)
    uc.reg_write(files.LR, files.RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, files.FPSCR)
    try:
        uc.emu_start(function, files.RETURN)
    except UcError as error:
        raise SystemExit(f"the original stopped at 0x{uc.reg_read(files.PC):08X}: {error}") from None


# A shape's vtable: its kind, and how many words it has after its place.
KINDS = {0x6E7530: (1, 4), 0x6E74E0: (2, 3), 0x6E74B8: (4, 4), 0x6E7508: (8, 4), 0x6E7610: (0x10, 0), 0x6E7558: (0x20, 0), 0x6E7490: (0x40, 10)}


def rows(at, size):
    return range(word(at), word(at) + size * word(at + 4), size)


def bits(*values):
    return "".join(f" {value:x}" for value in values)


def words(at, count):
    return [word(at + 4 * i) for i in range(count)]


def shape(at):
    kind, more = KINDS[word(at)]
    yield "shape" + bits(kind, *words(at + 4, 16 + more))
    if kind == 0x10:
        yield "polygons" + bits(*words(at + 0x5C, 4), byte(at + 0x6C), byte(at + 0x70), byte(at + 0x8C))
        for polygon in rows(at + 0x44, 0x30):
            yield "polygon" + bits(word(polygon + 0x18), byte(polygon + 0x1C), byte(polygon + 0x1D), *words(polygon + 0x20, 4),
                                   *(each for corner in rows(polygon, 0xC) for each in words(corner, 3)))
        yield "nodes" + bits(*(each for node in rows(at + 0x74, 0x14) for each in words(node, 5)))


def chain(at, link):
    """From the last that came to the first."""
    node = word(at)
    while node:
        yield node
        node = word(node + link)


def kept_by_name(at):
    """What the scenario keeps of the list besides the actors."""
    def said(text):
        return text_at(word(text)) or "-"
    for node in chain(at + 0xBC + 0x1C, 0x1C):
        out.append(f"point {said(node)}{hexed(word(node + 0x14) + 0x14, 6)}")
    for node in chain(at + 0x28 + 0x1C, 0x1C):
        out.append(f"path {said(node)}" + "".join(" |" + "".join(hexed(place + 4, 3) for place in rows(line + 4, 0x10)) for line in rows(word(node + 0x14) + 0x18, 0x38)))
    for node in chain(at + 0x2E8 + 0x28, 0xC):
        out.append(f"named {name_at(node)}")
        out.extend(shape(word(node + 4)))
    for node in chain(at + 0x90 + 0x1C, 0x1C):
        its = word(node + 0x14)
        out.append(f"camera {said(its + 8)} {said(its + 0x1C)} {byte(its + 0x30)}{hexed(its + 0x34, 10)}")


def read(data, *_):
    files.cartridge["rom:/list.bmsld"] = "whole", bytes.fromhex(data)
    at = steps.scene["at"]
    without_end(0x157910, at, text(files.SCRATCH + 0x700, "list.bmsld"))
    out[:] = [line for line in out if not line.startswith("opens ")]
    kept = [word(word(at + 0x52C) + 4 * i) for i in range(word(at + 0x530))]
    out.append("read 1")
    out.append(hexed(at + 0x318, 4) + "".join(f" {name_at(of + 0x38)}:{word(of + 0x50)}" for of in kept))
    for i in range(word(at + 0x518)):
        actor = word(word(word(at + 0x514) + 4 * i) + 8)
        lists.entities_made.append(actor)
        state["entity"] = actor
        entities.show()
        out.append(f"actor {byte(actor + 0xE9)} {byte(actor + 0xF8)} {byte(actor + 0x108)}")
    kept_by_name(at)
    for node in reversed(list(chain(at + 0x374 + 0x28, 0x20))):
        out.append(f"group {name_at(node)}" + "".join(f" {lists.index(word(word(handle) + 8))}" for handle in rows(node + 4, 4)))


def loose(*areas):
    """Those that no sub-area has. areas: each three groups that stand in for a setup's without a name, then the three of each setup; - for no name.
    The sub-areas themselves are laid out here, as 0x1465BC leaves them."""
    game, at, manager = word(GAME), steps.scene["at"], files.allocate(0x1C8)
    files.name_of(LOOSE, 0x705AA0)

    def named(at, name):
        files.name_of("" if name == "-" else name, at)
    states = files.allocate(0x2C * len(areas) + 4)
    put(manager + 0x140, states, len(areas))
    for i, area in enumerate(areas):
        own, *setups = (three.split(",") for three in area.split(";"))
        its, first = files.allocate(0x40), files.allocate(0x80 * len(setups) + 4)
        put(states + 0x2C * i, its)
        put(its + 4, first, len(setups))
        for offset, name in zip((0x1C, 0x30, 0x34), (*own, "-")):
            named(its + offset, name)
        for j, setup in enumerate(setups):
            for offset, name in zip((0x24, 0x1C, 0x20), setup):
                named(first + 0x80 * j + offset, name)
    put(game + 0x318, at)
    without_end(0x15E808, manager)
    show_groups(at)


def show_groups(at):
    # In order of name here: the original's are in a hash table.
    for node in sorted(chain(at + 0x374 + 0x28, 0x20), key=name_at):
        out.append(f"group {name_at(node)}" + "".join(f" {lists.index(word(word(handle) + 8))}" for handle in rows(node + 4, 4)))


def end():
    """What its destructor does for the entities (0x59E5BC), and a settling."""
    at = steps.scene.pop("at")
    call(0x158234, at)
    call(0x158518, at)
    put(word(GAME) + 0x318, 0)
    call(0x116338, word(GAME))
    lists.show()


def player(which, slot):
    """The first player of the game, or the second."""
    put(word(GAME) + int(slot, 16), steps.handle(lists.entities_made[int(which)]))


COMMANDS = steps.COMMANDS | {"scenario": scenario, "list": read, "loose": loose, "end": end, "first": player}


# --- drawn lists -----------------------------------------------------------------------------------------------------------------

class Draw(entities.Draw):
    def __init__(self, rng):
        super().__init__(rng)
        self.parts, self.now = {}, []

    def part(self, wanted=None):
        data = super().part(wanted)
        self.now.append(data.split(b"\0")[:2])
        return data

    def make(self, name):
        self.now = self.parts[name] = []
        return self.actor()

    def floats(self, count, most):
        return b"".join(struct.pack("<f", self.rng.choice((0.0, -0.0, self.rng.uniform(-most, most), self.rng.uniform(-most, most)))) for _ in range(count))

    def shape(self):
        kind, numbers = self.rng.choice((("SEGMENT2D", 4), ("CIRCLE", 4), ("AABOX2D", 5), ("CAPSULE2D", 5), ("OBOX2D", 6), ("COMPOUND2D", 3), ("POLYCOLLECTION2D", 3)))
        data = self.text() + kind.encode() + b"\0" + self.floats(numbers, 900)
        if kind == "COMPOUND2D":
            data += bytes(4)
        if kind == "POLYCOLLECTION2D":
            def polygon():
                corners = self.rng.choice((3, 4, 9))
                return struct.pack("<I", corners) + self.floats(1, 9) + self.number("b") + b"".join(self.floats(2, 900) + self.number("i") for _ in range(corners)) + self.floats(4, 900)
            data += self.counted(polygon) + self.floats(4, 900) + (b"\0" if self.rng.random() < 0.5 else b"\1" + self.counted(lambda: self.floats(4, 900) + self.number("i")))
        return data

    def told(self, name):
        """One thing that a part of that file is told."""
        rng, parts = self.rng, self.parts[name]
        part, component = rng.choice(parts) if parts else (b"NONE", b"CComponent")
        function, values = self.named_call(component.decode())
        if rng.random() < 0.05:
            part = rng.choice((b"", b"OTHER"))
        given = [struct.pack("<I", ord(letter)) + value for letter, value in values if letter in "bifs"]
        if rng.random() < 0.1:
            given.append(struct.pack("<I", ord(rng.choice("xvu\0"))))      # a letter that nothing is read for
        return part + b"\0" + function + struct.pack("<i", len(given)) + b"".join(given)

    def one(self, names):
        name, turns = self.rng.choice(names), self.rng.choice((90, 360, 4000))
        angles = struct.pack("<f", self.rng.choice((180.0, -180.0, 90.0, float("inf"), float("nan")))) + self.floats(2, turns) if self.rng.random() < 0.2 else self.floats(3, turns)
        return self.rng.choice(ACTORS[:-1]) + b"\0" + name.encode() + b"\0" + self.floats(3, 9000) + angles + self.counted(lambda: self.told(name), 4)

    def list(self, names):
        rng, shapes = self.rng, [self.counted(self.shape, 4) for _ in range(2)]
        return b"MSLD\1\0\x14\0" + self.floats(4, 9000) + self.counted(lambda: self.text() + self.floats(6, 400)) + self.counted(
            lambda: self.text() + self.counted(lambda: self.counted(lambda: self.floats(3, 900)))) + b"".join(shapes) + self.counted(
            lambda: self.text() + self.floats(7, 90) + self.number("b") + self.floats(3, 90) + self.text()) + b"".join(
            self.counted(lambda: self.one(names), rng.choice((0, 1, 3))) for _ in range(LISTS)) + self.counted(
            lambda: rng.choice(GROUPS) + b"\0" + self.counted(lambda: rng.choice(ACTORS) + b"\0", 9), 6)


given = {}      # by the first actor file of a batch, which list goes with it


def drawn(rng):
    draw = Draw(rng)
    for run in range(12):
        things = [(f"thing{run}_{i}", draw.make(f"thing{run}_{i}")) for i in range(6)]
        given[things[0][0]] = draw.list([name for name, _ in things])
        yield things


def of_the_dump():
    import packs
    rom, by_path, levels = packs.RomFs(os.environ["MSR_DUMP"]), {}, []
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for path_hash, start, end in packs.read_pack(pack):
                if pack[start:start + 4] == b"MSAD":
                    by_path.setdefault(path_hash, pack[start:end])
                elif pack[start:start + 4] == b"MSLD" and pack[start:end] not in levels:     # two levels have the same, an empty one
                    levels.append(pack[start:end])
    for data in levels:
        words = sorted({word.decode() for word in data.split(b"\0") if word.isalnum() or b"_" in word and word.isascii()})
        paths = {name: packs.name_hash(entities.actors.path_of(folder, name)) for name in words for folder in reversed(entities.actors.FOLDERS)
                 if packs.name_hash(entities.actors.path_of(folder, name)) in by_path}      # the first folder that has it
        given[next(iter(paths), "")] = data
        yield [(name, by_path[at]) for name, at in paths.items()]


def requests(rng, things):
    yield ("fresh",)
    yield ("scenario",)
    names = [name for name, _ in things]
    yield "list", given[names[0] if names else ""].hex(), *names
    groups = [line.split(" ")[1] for line in out if line.startswith("group ")]
    actors = [str(i) for i in range(len(lists.entities_made))]
    for share in (0.9, 0.3) if len(actors) < 300 else (0.7,):
        some = lambda: rng.choice(["-", "-", "nobody", *groups] if rng.random() < share else ["-", "nobody"])  # noqa: E731
        yield "loose", *(";".join([f"{some()},{some()}", *(f"{some()},{some()},{some()}" for _ in range(rng.randrange(3)))]) for _ in range(rng.randrange(1, 4)))
    loose_ones = sum(line.count(" ") - 1 for line in out if line.startswith(f"group {LOOSE}"))
    for which in rng.sample(actors, min(len(actors), 5)):
        yield "act", "scenario_add", which, "0"
    for i, (name, _) in enumerate(things[:4]):     # not of the list; one is a player
        yield "new", name, "2", f"stranger{i}"
        yield "act", "scenario_add", str(len(actors) + i), "0"
        if i in (1, 2):
            yield "first", str(len(actors) + i), ("0xf0", "0xf4")[i - 1]
    if rng.random() < 0.5 and len(things) > 4:
        yield "act", "delete_later", str(len(actors)), "0"
    # Of more than 256 that are in it, the scenario's list has no room for the rest, and the original goes on with those after they were freed.
    for name in [LOOSE] * (loose_ones < 200) + groups[:2]:
        yield "turn_group", name, "1"
    yield ("end",)


def damaged(rng, data):
    """Cut off, or with a number that isn't true."""
    if rng.random() < 0.5:
        return data[:rng.randrange(len(data) - 4)]
    data = bytearray(data)
    for _ in range(rng.randrange(1, 4)):
        struct.pack_into("<I", data, rng.randrange(8, len(data) - 4), rng.choice((0xFFFFFFFF, 0x7FFFFFFF, len(data), rng.getrandbits(32))))
    return bytes(data)


def main():
    real, rng = sys.argv[1:] == ["real"], random.Random("scenario list")
    ours, read, asked = entities.compare(rng, of_the_dump() if real else drawn(rng), requests, COMMANDS, steps.ready)
    actors = sum(line.startswith("actor ") for line in ours)
    print(f"{sum(line.startswith('read ') for line in ours)} lists with {actors} actors made as the original makes them, lines compared: {entities.kinds_of(ours)}", end="")
    if not real:
        spoiled = [damaged(rng, data).hex() for data in given.values() for _ in range(25)]
        names = [line.split(" ")[1] for line in read]
        said, _ = entities.run_ours([*read, "classes", entities.factors(), "fresh", "scenario", " ".join(["list", next(iter(given.values())).hex(), *names]),
                                     *(f"damaged {data}" for data in spoiled)])
        refused = said.count("damaged 0")
        if not len(spoiled) // 2 < refused < len(spoiled):
            raise SystemExit(f"\n{refused} of {len(spoiled)} damaged lists refused")
        print(f"; {refused} of {len(spoiled)} damaged lists refused", end="")
    print()


if __name__ == "__main__":
    main()
