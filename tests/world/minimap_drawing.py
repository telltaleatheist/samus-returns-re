#!/usr/bin/env python3
"""How the map of the lower screen looks (src/game/minimap/minimap_drawing.cpp), as ours works it out and as the original does: each square's color and which picture it is (0x1AF310 with
0x1AF148 and 0x1AEFE0), the color of the ways that a block hid, where the signs and those ways are (0x1CBC24, 0x16A954), and her own mark (0x511B24, 0x506F30).
Then how the map goes to a seal's square and back (0x51002C, 0x510704), or after the camera (0x51053C), and what flashes about the seal, and when (0x16B914, 0x18F484, 0x50FF88). The same for the husk that shines (0x51019C, 0x16BD84, 0x50FF9C), with its picture.

Without an argument: made-up maps. With "real": the maps of the player's dump. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import sys

import minimap as base
import minimap_signs as signs
from minimap import Ours, allocate, arg, bits, found, guest, put, real_of, said, same, single, uc, word, words
from unicorn import UC_HOOK_CODE

arm = guest.arm
WAYS_SIZE = "secret0000"
SQUARE = (0x3D000000, 0x3D2AA9F8)     # what 0x511D68 gives the map
sizes, seen, colors = {}, {}, {}


def float_of(at):
    return arm.UC_ARM_REG_S0 + at


def item():
    """0x1C9F5C: the picture of that name, here a number of ours."""
    text = guest.text_at(word(arg(1))).decode()
    seen["item"] = text
    return allocate(4) if text in sizes else 0


def size_of_item():
    """0x1CD850, in parts of the lower screen."""
    for i, value in enumerate(sizes[seen["item"]]):
        uc.reg_write(float_of(i), value)
    return 0


def color_cell():
    seen["cells"][arg(1), arg(2)] = [words(arg(3), 4), None]
    return 0


def picture_cell():
    seen["cells"][arg(1), arg(2)][1] = words(arg(3), 2)
    return 0


def color_picture():
    uc.mem_write(arg(0) + 0x70, bytes(uc.mem_read(arg(1), 16)))
    return 0


def place_picture():
    seen["places"][arg(0)] = words(arg(1), 2)
    return 0


def place_of_picture():
    """0x1BD2D4, of the part of a widget that says where it is."""
    for i, value in enumerate(seen["places"].get(arg(0) - 0x48, (0, 0))):
        uc.reg_write(float_of(i), value)
    return 0


def scale_picture():
    put(arg(0) + 0x64, *words(arg(1), 2))
    return 0


def shows_picture():
    seen.setdefault("shown", {})[arg(0)] = bool(arg(1) & 0xFF)
    return signs.show_picture()


def begin_sound():
    seen["sounds"] += 1
    return 0


NATIVE = (0x1AF310, 0x1FE6B8, 0x1E4B7C, 0x1B2750)
STANDS = {0x1C9F5C: item, 0x1CD850: size_of_item, 0x1CA1B8: color_cell, 0x1CA254: picture_cell, 0x1CA2E8: color_picture, 0x1AF928: place_picture, 0x1BD2D4: place_of_picture,
          0x1AFC74: scale_picture, 0x18C940: begin_sound, 0x1AF714: shows_picture,
          **dict.fromkeys((0x1E3734, 0x508C7C, 0x4A8408), lambda: 0)}
for address in NATIVE:
    uc.hook_del(guest.HOOKS.pop(address))
    del guest.CALLED[address]
for address in STANDS:
    if address not in guest.HOOKS:
        guest.HOOKS[address] = uc.hook_add(UC_HOOK_CODE, guest.at_call, begin=address, end=address)
guest.CALLED.update(STANDS)


def compare(rng, ours, maps, number):
    a, its = rng.choice, maps[number]
    squares = list(guest.rows(its.data + 0x74, 0x1C))
    cells = list(guest.rows(its.object + 0x13C, 8))
    cell_of = {word(at): at for at in cells if word(at)}
    if not signs.Signs(rng, ours, maps, number).lists_are_whole:
        return
    found["maps"] += 1
    the_map = signs.there["map"]
    put(the_map + 0x17C, *SQUARE)
    seen.update(cells={}, places={})
    for square in squares:
        put(square + 0x10, 0)
        for sign in signs.Signs.signs_of(square):
            put(sign + 0x58, 0)
    put(its.object + 0x1EC, 1)                           # its grid of squares, which only the stand-ins get to see
    guest.call(0x16A954, its.object)                     # makes the pictures, and puts them there
    seen["signs"] = dict(seen["places"])
    where = []
    for square in squares:
        line, ways = "square", word(square + 0x10)
        if ways:
            line += "".join(f" {each:x}" for each in seen["places"][ways])
            found["ways"] += 1
        for sign in signs.Signs.signs_of(square):
            its_place, name = words(sign + 0x4C, 2) if said(sign + 0x48) else (0, 0), said(sign + 0x48)
            line += " |" + "".join(f" {each:x}" for each in its_place)
            found[f"a sign {'elevator' if 'elevator' in name else 'door' if 'door' in name else 'of another kind'}"] += bool(name)
        where.append(line)
    for _ in range(6):
        states = bytes(a((0, 1, 2, 3, *range(4, 12))) for _ in cells)
        its.set_states(states)
        poison = [a((0, 1)), a((0, 1))]
        uc.mem_write(the_map + 0x2B4, bytes(poison))
        progress, steady = single(a((1.0, 1.0, 0.3, 0.0, rng.random(), rng.random()))), a((0, 1, 1))
        seen["cells"] = {}
        for square in cell_of:                           # the original leaves a color that is nearly right as it was
            if word(square + 0x10):
                put(word(square + 0x10) + 0x70, *(bits(-1.0),) * 4)
            for sign in signs.Signs.signs_of(square):
                if word(sign + 0x58):
                    put(word(sign + 0x58) + 0x70, *(bits(-1.0),) * 4)
        for cell in cells:
            uc.reg_write(float_of(0), bits(progress))
            guest.call(0x1AF310, cell, its.object, steady)
        wanted = []
        for i, cell in enumerate(cells):
            color, part = seen["cells"][i % its.columns, i // its.columns]
            line = "cell" + "".join(f" {each:x}" for each in (*color, *part))
            square = word(cell)
            if square and word(square + 0x10):
                line += " ways" + "".join(f" {each:x}" for each in words(word(square + 0x10) + 0x70, 4))
            for sign in signs.Signs.signs_of(square) if square else ():
                if picture := word(sign + 0x58):
                    line += f" {int(words(picture + 0x70, 4) == color)}"
                    found["a sign left as it was"] += line[-1] == "0"
            wanted.append(line)
        same(f"the look of {its.levels}, {progress} {steady}", wanted + where, ours.send("look", number, *poison, bits(progress), steady, states.hex()))
        for square in cell_of:
            looks = uc.mem_read(square + 0x1B, 1)[0]
            found["poisoned"] += not looks & 3 and bool(looks & 4 and poison[0] or looks & 8 and poison[1])
            found["hot"] += looks & 3 == 2
    compare_her(rng, ours, its, the_map)
    for _ in range(3):
        compare_seal(rng, ours, its, number, the_map)
        compare_seal(rng, ours, its, number, the_map, "husk")


def compare_her(rng, ours, its, the_map):
    """Her mark: its color as time goes, and its place, which is the one that the end of her way gives it."""
    mark, holder = allocate(0x164), allocate(12)
    uc.mem_write(mark, bytes(0x164))
    put(holder, 0, 1, mark), put(the_map + 0x280, holder), put(the_map + 0x298, 0), put(the_map + 0x1D8, its.object)
    uc.mem_write(the_map + 0x22A, b"\0\0")
    squares = list(guest.rows(its.data + 0x74, 0x1C))
    if not squares:
        return
    player = allocate(0x200)
    uc.mem_write(player, bytes(0x200))
    signs.there["player"], signs.there["ball"] = player, 1
    put(its.object + 0x20C, 0)
    put(guest.SCENARIO + 0xC, guest.name(its.levels[0].encode()))
    offset, size = [real_of(each) for each in words(its.data + 0x14, 2)], [real_of(each) for each in words(its.data + 0x64, 2)]
    time = 0.0
    for _ in range(8):
        x0, y0, x1, y1 = (real_of(each) for each in words(rng.choice(squares), 4))
        put(player + 0x70, bits((x0 + x1) / 2 - offset[0] * size[0])), put(player + 0x80, bits((y0 + y1) / 2 - offset[1] * size[1]))
        put(the_map + 0x184, 0), put(the_map + 0x188, base.NOWHERE, base.NOWHERE)
        delta = single(rng.choice((1 / 30, rng.random())))
        time = single(time + delta)
        seen["places"] = {}
        uc.reg_write(float_of(0), bits(delta))
        guest.call(0x511B24, the_map)
        if mark not in seen["places"]:
            continue
        found["her mark"] += 1
        column, row = words(the_map + 0x188, 2)
        wanted = [" ".join(f"{each:x}" for each in (*words(mark + 0x70, 4), *seen["places"][mark]))]
        same(f"her mark after {time} s", wanted, ours.send("mark", bits(time), column, row))


def compare_seal(rng, ours, its, number, the_map, kind="systemmechdna"):
    """The map goes to the square of a seal and back to her, while she goes on; and that seal flashes, if she has the DNA for it, until she uses it. Or a husk, until its Metroid is met."""
    is_husk = kind == "husk"
    a = rng.choice
    squares = list(guest.rows(its.data + 0x74, 0x1C))
    # A seal flashes by its square's first sign, and without a picture of that one the original reads through null.
    signs_there = [list(signs.Signs.signs_of(square)) for square in squares]
    seals = [sign for of_square in signs_there for sign in of_square if signs.string(sign + 0x18) == kind and (is_husk or word(sign + 0x58) and word(of_square[0] + 0x58))]
    if not seals:
        return
    sign = a(seals)
    seal = signs.string(sign + 4)
    # The map: her mark, what flashes, and where it lies.
    mark, flash, menu, picture = (allocate(0x164) for _ in range(4))
    for at, offset in ((mark, 0x280), (flash, 0x204), (menu, 0x27C), (picture, 0x29C)):
        uc.mem_write(at, bytes(0x164))
        holder = allocate(12)
        put(holder, 0, 1, at), put(the_map + offset, holder)
    put(flash + 0x5C, bits(0.125), 0x3E2AAA7E, bits(1.0), bits(1.0))         # as 0x45F6C4 sets it
    put(the_map + 0x208, bits(-1.0)), put(the_map + 0x284, 0, 0)
    uc.mem_write(the_map + 0x28C, b"\0"), uc.mem_write(the_map + 0x22A, b"\0\0"), uc.mem_write(the_map + 0x214, b"\0\0")
    put(the_map + 0x184, 0), put(the_map + 0x188, base.NOWHERE, base.NOWHERE), put(the_map + 0x278, 0)
    # What the board says of the seal, and what she has.
    signs.sections.clear(), signs.streams.clear()
    ours.send("sections", "GAME")
    level = said(sign + 0x3C)
    needs, used, has = rng.randrange(1, 6), rng.randrange(3), a((0, 1, 2, 3, 5))
    for section, what, kind, value in (("GAME", "CurrentDNAMechID", "s", seal), ("GAME", "CurrentDNAMechScenario", "s", a((level, level, level, level, "another"))), ("GAME", "CurrentDNAMechMax", "i", needs),
                                       (level, f"entity_{seal}_usedDNA", "i", used)):
        if rng.random() < 0.97:
            signs.section_of(guest.hash_of(section.encode())).set(what, kind, value)
            ours.send("set", section, what, kind, value)
    signs.there["amounts"] = {"ITEM_ADN": bits(float(has))}
    ours.send("has", "ITEM_ADN", bits(float(has)))
    in_use = int(rng.random() < 0.9)
    if is_husk:
        husks = allocate(0x98C)
        uc.mem_write(husks, bytes(0x98C))
        guest.name_text(husks + 4 + 0x28, seal.encode())
        put(husks + 0x984, husks + 4 if in_use else 0), put(0x76F278, husks)
        ours.send("husk", seal or "-", in_use)
    of_play = allocate(0x560)
    put(of_play + 0x550, holder := allocate(12)), put(holder, 0, 1, the_map)
    player = allocate(0x200)
    uc.mem_write(player, bytes(0x200))
    put(player + 0x18C, player)
    signs.there["player"], signs.there["ball"] = player, 1
    signs.there["camera"] = camera = allocate(12)
    put(its.object + 0x20C, 0)
    put(guest.SCENARIO + 0xC, guest.name(its.levels[0].encode()))
    offset, size = [real_of(each) for each in words(its.data + 0x14, 2)], [real_of(each) for each in words(its.data + 0x64, 2)]
    seen.update(places={**seen["signs"]}, sounds=0)
    ours.send("walk", number, 0, its.states().hex())

    def somewhere():
        x0, y0, x1, y1 = (real_of(each) for each in words(a(squares), 4))
        return bits((x0 + x1) / 2 - offset[0] * size[0]), bits((y0 + y1) / 2 - offset[1] * size[1]), 0
    begins, returns, by_camera = 2, a((20, 70)), rng.random() < 0.2
    ends, other = returns + rng.randrange(1, 60), returns + rng.randrange(1, 60)
    seen["shown"], begun = {}, False
    delta = single(a((1 / 30, 1 / 30, 1 / 60)))
    at = somewhere()
    for step in range(150):
        if rng.random() < 0.05:
            at = somewhere()
        moves = {begins: 4 if by_camera else 1, returns: 2, returns - 9: 3, ends: 7, other: 8}.get(step, 0)
        if not is_husk and moves in (7, 8):            # at `other` it is the end of the other kind, which leaves this one alone
            moves = 15 - moves
        if is_husk and moves in (1, 3):
            moves = {1: 5, 3: 6}[moves]
        put(player + 0x70, at[0]), put(player + 0x80, at[1])
        looks = somewhere() if moves == 4 or step < 2 else looks
        put(camera, *looks)
        uc.reg_write(float_of(0), bits(1.0))
        if moves == 3:
            guest.call(0x16B914, the_map, 0)
        elif moves == 6:
            guest.call(0x16BD84, the_map, 0)
        elif moves in (7, 8):
            guest.call(0x50FF9C if moves == 7 else 0x50FF88, the_map if moves == 7 else of_play, 0)
        elif moves:
            guest.call({1: 0x51002C, 2: 0x510704, 4: 0x51053C, 5: 0x51019C}[moves], the_map, guest.name(seal.encode()))
        uc.reg_write(float_of(0), bits(delta))
        guest.call(0x511B24, the_map)
        if mark not in seen["places"]:
            return
        elsewhere = uc.mem_read(the_map + 0x22A, 2)
        goes = any(elsewhere) and real_of(word(the_map + 0x284)) > 0
        flashes = real_of(word(the_map + 0x208)) >= 0
        wanted = [f"{word(the_map + 0x188):x}", f"{word(the_map + 0x18C):x}", *(str(each) for each in elsewhere), str(uc.mem_read(the_map + 0x28C, 1)[0] if any(elsewhere) else 0), str(seen["sounds"])]
        wanted += [f"{each:x}" for each in (*seen["places"][mark], *(words(the_map + 0x190, 2) if goes else ()))]
        if flashes:
            across, down = (single(real_of(word(flash + 0x5C + i)) * real_of(word(flash + 0x64 + i))) for i in (0, 4))
            wanted += [f"{each:x}" for each in (word(the_map + 0x208), *words(flash + 0x70, 4), bits(across), bits(down), *seen["places"][flash])]
            if is_husk:
                wanted += [f"{each:x}" for each in seen["places"][picture]]
        its_line = f"{guest.hash_of(b'systemmechdna'):08x} i "            # what the legend says of a seal
        wanted.append("legend " + next((each.removeprefix(its_line) for each in signs.section_of(guest.hash_of(b"Legend")).dump() if each.startswith(its_line)), "0"))
        if is_husk and seen["shown"].get(picture, 0) != flashes:
            raise SystemExit(f"the husk's picture is shown {seen['shown']}, and that flashes: {flashes}")
        found["a flash ends"] += begun and not flashes
        found["a husk's flash ends"] += is_husk and begun and not flashes
        begun = flashes
        same(f"step {step} on the way to {seal} of {its.levels}, {moves}", [" ".join(wanted)], ours.send("seal", moves, seal, *at, *looks, bits(delta), guest.hash_of(its.levels[0].encode())))
        found["it goes to a seal"] += goes and not by_camera
        found["it goes after the camera"] += goes and by_camera
        found["a husk flashes" if is_husk else "a seal flashes"] += flashes
        found["no flash"] += step == returns and not flashes


def compare_group(rng, ours, group, rounds):
    signs.begin()
    for at, values in colors.items():
        put(at, *values)
    guest.new_name(0x707D0C, WAYS_SIZE.encode()), guest.new_name(0x7086B8, b"ITEM_ADN")
    put(0x755E78, *SQUARE)
    signs.there["samus"], signs.there["true"] = allocate(0x200), allocate(0x100)
    put(signs.there["true"], *(0x18E528,) * 64)
    maps, _ = base.read_maps(group)
    ours.read_maps(group)
    names = {signs.string(sign + 0x18) for each in maps for square in guest.rows(each.data + 0x74, 0x1C) for sign in signs.Signs.signs_of(square)} - {""}
    names |= {kind.replace("left", "right") for kind in names} | {kind.replace("right", "left") for kind in names} | {"elevatorfull", "elevatorfulllength", WAYS_SIZE}
    sizes.clear()
    sizes.update({each: (bits(single(rng.randrange(1, 40) / 320)), bits(single(rng.randrange(1, 40) / 240))) for each in sorted(names) if each == WAYS_SIZE or rng.random() < 0.9})
    ours.send("sizes", *(part for each, size in sizes.items() for part in (each, *size)))
    signs.there["map"] = signs.there["elsewhere"]
    put(signs.there["map"] + 0x17C, *SQUARE)
    for each in maps:
        if signs.is_whole(each):
            put(each.object + 0xD0, word(each.data + 4))
            guest.call(0x1CBC24, each.object, each.data)
    for number, each in enumerate(maps):
        if signs.is_whole(each):
            for _ in range(rounds):
                compare(rng, ours, maps, number)


def read_colors():
    """Of the ways and of her mark, as the original's own start sets them. That sets names as well, so it goes before all else."""
    signs.begin()
    for initializer in (0x5FE600, 0x5ECD60):
        guest.call(initializer)
    guest.call(0x62829C)
    seen["from sign"] = words(signs.LIGHT_FROM_SIGN, 2)
    colors.update({at: words(at, count) for at, count in ((0x7C418C, 12), (0x797E70, 16), (0x797ED0, 8))})


def main():
    rng = random.Random("drawing")
    ours = Ours()
    signs.there["elsewhere"] = signs.there["map"] = guest.MEMORY + 0xF00000
    read_colors()
    same("where the light over an ability lies", [" ".join(f"{each:x}" for each in seen["from sign"])], ours.send("light_from_sign"))
    if sys.argv[1:] == ["real"]:
        import packs
        dump = packs.RomFs(os.environ["MSR_DUMP"])
        base.files.update({path: dump.read(path) for path in dump.files if path.startswith("gui/minimaps/")})
        compare_group(rng, ours, "c10_samus", 2)
        if found["maps"] != 18:
            raise SystemExit(f"not all maps: {found}")
    else:
        for i in range(60):
            base.made_group(rng, f"c{i}_made")
            compare_group(rng, ours, f"c{i}_made", 1)
    for case in ("ways", "a sign elevator", "a sign door", "a sign of another kind", "poisoned", "hot", "her mark", "it goes to a seal", "it goes after the camera", "a seal flashes", "no flash", "a husk flashes", "a flash ends", "a husk's flash ends"):
        if found[case] < 5:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
