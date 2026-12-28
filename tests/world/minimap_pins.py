#!/usr/bin/env python3
"""The player's pins on the map (src/game/minimap/), as ours has them and as the original does: where one may lie (in 0x489134), what is at a square (0x4E665C,
0x4E6750), how one is put there (0x4EDE94) and taken away (0x4E5BA0), all of them at once (0x4E5DA0), how many are free (0x4E6794), and each one's color, size and
place (0x18D000), on made-up maps. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import contextlib
import random

import minimap as base
import minimap_drawing as drawing
import minimap_signs as signs
from minimap import allocate, arg, guest, put, uc, word, words
from unicorn import UC_HOOK_CODE

arm = guest.arm
KINDS = (0x81, 0x82, 0x84, 0x88, 0x90)
found, now = collections.Counter(), {}


def made():
    """0x1B152C: a picture, which is on no sheet."""
    now["part"] = allocate(0x164)
    uc.mem_write(now["part"], bytes(0x164))
    put(now["part"], now["calls"]), uc.mem_write(now["part"] + 0xEF, b"\1")
    return now["part"]


def sized():
    now["size"] = words(arg(1), 2)
    return 0


def pictured():
    now["picture"] = guest.text_at(word(arg(1))).decode()
    return 0


STANDS = {0x18E528: lambda: 1, 0x19E928: lambda: 1, 0x1B152C: made, 0x1AFBE4: sized, 0x1E46BC: pictured, 0x1B2D94: lambda: arg(0), 0x1CA2E8: drawing.color_picture, 0x1AF928: drawing.place_picture,
          **dict.fromkeys((0x1035B8, 0x1B3180, 0x18CE4C, 0x1C9F88, 0x1AF714, 0x1AF868, 0x1AF8C8, 0x1AF9FC, 0x1B11F4, 0x1A4D30, 0x19E958, 0x1AFAA4, 0x4F1108, 0x18C774, 0x1AFD04, 0x18E1D0), lambda: 0)}


@contextlib.contextmanager
def stand_ins():
    """Only while pins are looked at: the maps are read with the original's own."""
    kept = {each: guest.CALLED[each] for each in STANDS if each in guest.CALLED}
    guest.CALLED.update(STANDS)
    added = [uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=each, end=each) for each in STANDS if each not in guest.HOOKS]
    yield
    for each in added:
        uc.hook_del(each)
    for each in STANDS:
        del guest.CALLED[each]
    guest.CALLED.update(kept)


def read_colors():
    """The five colors, as the original's own start sets them, in the middle of a long function."""
    signs.begin()
    uc.reg_write(arm.UC_ARM_REG_SP, guest.STACK_TOP - 0x400)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, guest.FPSCR)
    uc.emu_start(0x5F4704, 0x5F5C74, count=1_000_000)
    if uc.reg_read(arm.UC_ARM_REG_PC) != 0x5F5C74:
        raise SystemExit("the original's colors weren't set")
    now["colors"] = words(0x794C14, 20)


def may_lie(object_, column, row):
    """The part of 0x489134 that says so, for the square under the pin that is moved."""
    menu, holder, view = allocate(0x600), allocate(12), allocate(0x200)
    uc.mem_write(menu, bytes(0x600))
    put(menu + 0x550, holder), put(holder, 0, 1, view), put(view + 0x1D8, object_)
    for register, value in ((guest.R[1], column), (arm.UC_ARM_REG_R4, menu), (arm.UC_ARM_REG_R6, 0), (arm.UC_ARM_REG_R7, column), (arm.UC_ARM_REG_R8, row), (arm.UC_ARM_REG_SP, guest.STACK_TOP - 0x400)):
        uc.reg_write(register, value & 0xFFFFFFFF)
    ends = []

    def end(_uc, at, _size, _data):
        ends.append(at), uc.emu_stop()
    hooks = [uc.hook_add(UC_HOOK_CODE, end, begin=at, end=at) for at in (0x4892F4, 0x48939C, 0x4893E8)]
    uc.emu_start(0x489280, guest.RETURN, count=10_000)
    for each in hooks:
        uc.hook_del(each)
    return int(ends[0] == 0x48939C)


def pins_of(its):
    return bytes(uc.mem_read(its.object + 0x1CC, 30)).hex()


def compare(rng, ours, its, number):
    a, there = rng.choice, its.object
    states = bytes(a((0, 1, 2, 3, *range(4, 12))) for _ in its.states())
    its.set_states(states)
    count = a((0, 0, 3, 9, 10))
    pins = [(rng.randrange(its.columns), rng.randrange(max(its.rows, 1)), a(KINDS)) if i < count else (0, 0, 0) for i in range(10)]
    rng.shuffle(pins)
    uc.mem_write(there + 0x1CC, bytes(each[k] for k in range(3) for each in pins)), uc.mem_write(there + 0x139, b"\0")
    container = allocate(0x200)
    uc.mem_write(container, bytes(0x200)), put(container, now["calls"]), put(there + 0x1F0, container)
    same = base.same
    same("the pins", [pins_of(its) + " 0"], ours.send("pins", number, states.hex(), pins_of(its)))
    for _ in range(40):
        placed = [each for each in zip(uc.mem_read(there + 0x1CC, 10), uc.mem_read(there + 0x1D6, 10), uc.mem_read(there + 0x1E0, 10)) if each[2]]
        column, row = a(placed)[:2] if placed and rng.random() < 0.4 else (rng.randrange(-1, its.columns + 1), rng.randrange(-1, its.rows + 1))
        what = a(("at", "at", "at", "add", "add", "remove", "remove", "all" if rng.random() < 0.2 else "at"))
        if what == "at":
            kind = guest.call(0x4E665C, there, column, row) or uc.reg_read(guest.R[0])
            has = guest.call(0x4E6750, there, column, row) or uc.reg_read(guest.R[0])
            free = guest.call(0x4E6794, there) or uc.reg_read(guest.R[0])
            can = may_lie(there, column, row) if 0 <= column and 0 <= row else 0
            found["a square for a pin"] += can
            found["none for it"] += not can
            found["there is one"] += bool(kind)
            found["the free ones' square"] += bool(has and not kind)
            same(f"the pin at {column}, {row} of {its.levels}", [f"{kind:x} {has:x} {can} {free}"], ours.send("pin", "at", column & 0xFFFFFFFF, row & 0xFFFFFFFF))
            continue
        line, column, row = "", max(column, 0), max(row, 0)
        if what == "add":
            kind = a(KINDS)
            put(guest.STACK_TOP - 64, 1)
            drawing.seen["places"], now["part"] = {}, None
            guest.call(0x4EDE94, there, column, row, kind)
            if part := now["part"]:
                if now["picture"] != "Marker_A":
                    raise SystemExit(f"the original's pin shows {now['picture']}")
                line = "".join(f" {each:x}" for each in (*words(part + 0x70, 4), *now["size"], *drawing.seen["places"][part]))
                found[f"a pin {kind:x}"] += 1
            else:
                found["none was free"] += 1
            asked = ("add", column, row, kind)
        elif what == "remove":
            guest.call(0x4E5BA0, there, column, row)
            asked = ("remove", column, row)
        else:
            guest.call(0x4E5DA0, there)
            asked = ("all",)
        found[what] += 1
        same(f"{asked} on {its.levels}", [f"{pins_of(its)} {uc.mem_read(there + 0x139, 1)[0]:x}{line}"], ours.send("pin", *asked))
        uc.mem_write(there + 0x139, b"\0")


def main():
    rng = random.Random("pins")
    ours = base.Ours()
    signs.there["elsewhere"] = signs.there["map"] = guest.MEMORY + 0xF00000
    read_colors()
    for i in range(40):
        base.made_group(rng, f"c{i}_made")
        signs.begin()
        now["calls"] = allocate(0x200)
        put(now["calls"], *(0x18E528,) * 0x80)
        put(0x794C14, *now["colors"])
        guest.new_name(0x707BE8, b"Marker_A")
        put(signs.there["map"] + 0x17C, *drawing.SQUARE)
        maps, _ = base.read_maps(f"c{i}_made")
        ours.read_maps(f"c{i}_made")
        for number, each in enumerate(maps):
            if each.columns > 0 and each.rows > 0:
                with stand_ins():
                    compare(rng, ours, each, number)
    for case in ("a square for a pin", "none for it", "there is one", "the free ones' square", "none was free", "add", "remove", "all", *(f"a pin {kind:x}" for kind in KINDS)):
        if found[case] < 5:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
