#!/usr/bin/env python3
"""The Metroid finder (src/game/minimap/minimap_signs.cpp), as ours has it and as the original does: which Metroid it takes from where she stands, and what it writes into the board (0x4E7034),
when its mark is shown (0x16C32C) and where (0x18DF6C), how it flashes (0x18F6FC), and that it goes as that Metroid is beaten or flees (0x1F58B0, 0x204CD4).

Without an argument: made-up maps. With "real": the maps of the player's dump. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import sys

import minimap as base
import minimap_drawing as drawing
import minimap_signs as signs
from minimap import NOWHERE, Ours, allocate, arg, bits, found, guest, put, real_of, said, same, single, uc, word, words
from unicorn import UC_HOOK_CODE

base.KINDS = ["Metroid_A"] * 6 + ["husk", "savestation", "item_missiletank"]
base.ENTITIES = ("SG_Alpha_001", "SG_Alpha_002", "SG_Alpha_003", "SG_Gamma_001", "SG_Gamma_002", "SG_Omega_001", "SG_Omega_002", "SG_Queen", "SG_Larva_001", "SG_Larva_002", "SG_Zeta_A_001", "SG")
base.LEVELS = ["s070_area7", "s100_area10", *[each for each in base.LEVELS if each not in ("s070_area7", "s100_area10")][:5]]   # six of them are drawn for a group of maps
NAMES = {0x707BB4: "CurrentMetroidID", 0x707BB0: "CurrentMetroidScenario", 0x756250: "QueenDiscovered", 0x75624C: "OmegaDiscovered", 0x707998: "SG_Omega_001", 0x70799C: "SG_Queen",
         0x708C38: "s070_area7", 0x708C40: "s100_area10", 0x707C48: "Metroid_A"}
SECTIONS = ("GAME", "Legend", "s070_area7", "s100_area10")
as_it_is = signs.Section.set


def with_room(its, what, kind, value):
    """A text has room for 256 bytes, so another may take its place."""
    as_it_is(its, what, kind, value)
    if kind == "s":
        its.data += bytes(0x100 - len(value) - 1)
        put(its.at + 0x4C, len(its.data))


def write_bytes(with_zeros=False):
    """0x1E4CD4 and 0x1E4C84, into a section."""
    its, count = signs.streams[arg(0)], arg(2)
    its.data[its.seek:its.seek + count] = bytes(count) if with_zeros else uc.mem_read(arg(1), count)
    its.seek += count
    put(its.at + 0x4C, len(its.data))
    return count


signs.Section.set = with_room
STANDS = {0x1E4CD4: write_bytes, 0x1E4C84: lambda: write_bytes(True)}
for address in STANDS:
    if address not in guest.HOOKS:
        guest.HOOKS[address] = uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=address, end=address)
guest.CALLED.update(STANDS)


class WithoutLights(Ours):
    """The lights over abilities are minimap_signs.py's: here the signs are where they really are, and two in one place can't be told apart."""

    def send(self, *what):
        return [each for each in super().send(*what) if not each.startswith("lights")]


class Finder(signs.Signs):
    def dump(self):
        self.lights = []
        return [each for each in super().dump() if not each.startswith("lights")]

    def candidates(self):
        a = self.rng.choice
        for square in self.squares:
            for sign in self.signs[square]:
                entity, level = guest.text_at(word(sign + 4)).decode(), said(sign + 0x3C)
                arena = f"Arena_{'_'.join(entity.split('_')[1:-1]) or entity.split('_')[-1]}"
                if self.rng.random() < 0.6:
                    yield level, arena + "_SG", "s", a((entity, entity, "SG_Alpha_001", "SG_Alpha_002", ""))
                yield level, arena + "_AllDead", "b", a((0, 0, 1))
                yield level, f"entity_{entity}_enabled", "b", a((0, 1, 1))
        for level in self.names:
            yield level, "OmegaDiscovered", "b", a((0, 1))
            yield level, "QueenDiscovered", "b", a((0, 1))
        yield "Legend", "Metroid_A", "i", a((0, 1, 2))
        if self.rng.random() < 0.3:
            yield "GAME", "CurrentMetroidID", "s", a((self.a_metroid(), self.a_metroid(), ""))
            yield "GAME", "CurrentMetroidScenario", "s", said(self.map.data + 4) if self.metroids() and self.rng.random() < 0.6 else "elsewhere"

    def metroids(self):
        """Of the squares that are in the grid, which one that is there twice isn't."""
        there = {word(cell) for cell in self.cells}
        return [base.string(sign + 4) for square, its in self.signs.items() if square in there for sign in its if word(sign + 0x40) & 0x100]

    def a_metroid(self):
        return self.rng.choice(self.metroids() or ["nothing"])

    def on_the_map(self):
        """Her mark, what flashes about the Metroid and its picture."""
        self.mark, self.flash, self.picture = (allocate(0x164) for _ in range(3))
        for at, offset in ((self.mark, 0x280), (self.flash, 0x218), (self.picture, 0x2A0)):
            uc.mem_write(at, bytes(0x164))
            holder = allocate(12)
            put(holder, 0, 1, at), put(self.object + offset, holder)
        put(self.flash + 0x5C, bits(0.125), 0x3E2AAA7E, bits(1.0), bits(1.0))
        put(self.object + 0x21C, bits(-1.0)), put(self.object + 0x1D8, self.map.object)
        uc.mem_write(self.object + 0x228, b"\0")
        holder = allocate(12)
        put(holder, 0, 1, self.object), put(self.map.object + 0x218, holder)
        drawing.seen["shown"] = {}

    def looks(self):
        """As our program says it."""
        flashes = word(self.object + 0x21C)
        line = [f"{flashes:x}", str(uc.mem_read(self.object + 0x228, 1)[0])]
        shown = drawing.seen["shown"]
        if any(shown.get(at, False) != (real_of(flashes) >= 0) for at in (self.flash, self.picture)):
            raise SystemExit(f"shown: {shown}, and it flashes: {real_of(flashes)}")
        if real_of(flashes) >= 0:
            across, down = (single(real_of(word(self.flash + 0x5C + i)) * real_of(word(self.flash + 0x64 + i))) for i in (0, 4))
            places = drawing.seen["places"]
            line += [f"{each:x}" for each in (*words(self.flash + 0x70, 4), bits(across), bits(down), *places[self.flash], *places[self.picture])]
        board = {name: signs.section_of(guest.hash_of(name.encode())) for name in ("GAME", "Legend")}
        for section, what, kind in (("GAME", "CurrentMetroidID", "s"), ("GAME", "CurrentMetroidScenario", "s"), ("Legend", "Metroid_A", "i")):
            begins = f"{guest.hash_of(what.encode()):08x} {kind} "
            line.append(next((each.removeprefix(begins) for each in board[section].dump() if each.startswith(begins)), "") or "-")
        return [" ".join(line)]

    def find(self):
        """From where she is."""
        rng = self.rng
        column, row = (rng.randrange(self.map.columns), rng.randrange(self.map.rows))
        put(self.object + 0x188, column, row)
        at = (single(real_of(drawing.SQUARE[0]) * column - real_of(drawing.SQUARE[0])), single(real_of(drawing.SQUARE[1]) * (self.map.rows - row - 1) - real_of(drawing.SQUARE[1])))
        drawing.seen["places"][self.mark] = tuple(bits(each) for each in at)
        before, out = self.kept(), allocate(4)
        put(out, 7)
        guest.call(0x4E7034, self.map.object, out)
        is_new, now = uc.mem_read(out, 1)[0], self.kept()
        if is_new == bool(before):
            raise SystemExit(f"new: {is_new}, and before it was {before}")
        found["one was marked already"] += bool(before)
        found["none is left"] += not now
        found["one is found"] += bool(now) and not before
        if now and not before:
            sign = next(sign for its in self.signs.values() for sign in its if base.string(sign + 4) == now)
            found[f"it is {'the first larva' if now == 'SG_Larva_001' and said(sign + 0x3C) == 's100_area10' else 'another'}"] += 1
            found["it is the Omega Metroid"] += now == "SG_Omega_001" and said(sign + 0x3C) == "s070_area7"
            found["it is the Queen"] += now == "SG_Queen" and said(sign + 0x3C) == "s100_area10"
            self.taken.add(now)
        same(f"the Metroid from {column}, {row} of {self.names}, after {before or 'none'}", self.looks(), self.ours.send("finder", "find", column, row))

    def kept(self):
        begins = f"{guest.hash_of(b'CurrentMetroidID'):08x} s "
        return next((each.removeprefix(begins) for each in signs.section_of(guest.hash_of(b"GAME")).dump() if each.startswith(begins)), "")

    def go(self):
        rng, self.taken = self.rng, set()
        drawing.seen.update(places={}, cells={})
        self.show()
        self.on_the_map()
        same(f"before, in {self.names}", self.looks(), self.ours.send("finder", "begin"))
        for _ in range(4):
            self.find()
            guest.call(0x16C32C, self.object)
            same("it is shown", self.looks(), self.ours.send("finder", "show"))
            found["it is on another map"] += bool(self.kept()) and real_of(word(self.object + 0x21C)) < 0
            for step in range(rng.randrange(5, 60)):
                self.step("the mark")
            found["it flashes"] += real_of(word(self.object + 0x21C)) >= 0
            for who in (self.a_metroid(), self.kept() or "nothing"):
                owner, group = allocate(12), allocate(0x200)
                put(group + 8, owner_of := allocate(0x40)), put(owner_of + 0x3C, guest.name(who.encode())), put(owner, 0)
                was = self.kept()
                put(guest.STACK_TOP - 64, 0)              # it isn't found as well
                guest.call(0x1F58B0, 0, group, guest.GAME + 0x4A8, self.object)
                found["it goes"] += bool(was) and not self.kept()
                same(f"{who} is gone, and {was} was marked", self.looks(), self.ours.send("finder", "gone", who))
                self.step("after that")
            for step in range(rng.randrange(0, 40)):
                self.step("the end")
            found["it has gone"] += not self.kept() and real_of(word(self.object + 0x21C)) < 0

    def step(self, what):
        delta = single(self.rng.choice((1 / 30, 1 / 30, 1 / 60, 0.2)))
        uc.reg_write(drawing.float_of(0), bits(delta))
        guest.call(0x18F6FC, self.object)
        same(f"{what} of {self.kept()}", self.looks(), self.ours.send("finder", "step", bits(delta)))


def compare_group(rng, ours, group, rounds):
    signs.begin()
    for slot, text in NAMES.items():
        guest.new_name(slot, text.encode())
    for at, values in drawing.colors.items():
        put(at, *values)
    put(0x755E78, *drawing.SQUARE)
    signs.there["samus"], signs.there["true"] = allocate(0x200), allocate(0x100)
    put(signs.there["true"], *(0x18E528,) * 64)
    maps, _ = base.read_maps(group)
    ours.read_maps(group)
    signs.there["map"] = signs.there["elsewhere"]
    put(signs.there["map"] + 0x17C, *drawing.SQUARE)
    size = rng.choice((8, 10, 16)), rng.choice((8, 10, 12))
    ours.send("finder", "size", *size)
    drawing.sizes.clear()
    drawing.sizes["Metroid_A"] = tuple(bits(single(pixels * single(1 / of))) for pixels, of in zip(size, (320, 240)))
    for each in maps:
        if signs.is_whole(each):
            put(each.object + 0xD0, word(each.data + 4))
            guest.call(0x1CBC24, each.object, each.data)
    for number, each in enumerate(maps):
        if not signs.is_whole(each):
            continue
        for _ in range(rounds):
            its = Finder(rng, ours, maps, number)
            if its.lists_are_whole:
                put(its.object + 0x17C, *drawing.SQUARE)
                its.sections = sorted({*its.names, *SECTIONS})
                found["maps"] += 1
                its.go()


def main():
    rng = random.Random("finder")
    ours = WithoutLights()
    signs.there["elsewhere"] = signs.there["map"] = guest.MEMORY + 0xF00000
    drawing.read_colors()
    if sys.argv[1:] == ["real"]:
        import packs
        dump = packs.RomFs(os.environ["MSR_DUMP"])
        base.files.update({path: dump.read(path) for path in dump.files if path.startswith("gui/minimaps/")})
        for _ in range(3):
            compare_group(rng, ours, "c10_samus", 6)
    else:
        for i in range(400):
            base.made_group(rng, f"c{i}_made")
            compare_group(rng, ours, f"c{i}_made", 2)
    for case in ("one was marked already", "none is left", "one is found", "it is the first larva", "it is another", "it is on another map", "it flashes", "it goes", "it has gone"):
        if found[case] < (2 if sys.argv[1:] else 5):
            raise SystemExit(f"hardly any case of {case}: {found}")
    if not sys.argv[1:] and min(found["it is the Omega Metroid"], found["it is the Queen"]) < 5:
        raise SystemExit(f"hardly ever one that she has to meet first: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
