#!/usr/bin/env python3
"""A level's sub-areas (.bmssa), as ours reads and starts them (src/game/world/sub_areas.h) and as the original does (0x1A71A8, 0x1465BC with
0x15F054, 0x146058), and which one a camera's shape belongs to (0x14648C). What the manager holds afterwards is written out and compared.

Without an argument: made-up files, with made-up music, and damaged ones, which only ours is given. With "real": every such file of the player's
dump, once, with the level's music as the original's 0x164B60 reads it. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools")]
from harness.original import FPSCR, MEMORY, RETURN, STACK_TOP, Original  # noqa: E402

uc = Original().uc
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
ALLOCATOR, VTABLE, MANAGER, GAME, SCENARIO, SURROUNDINGS, MUSIC, ARGUMENTS, SECTION, FILE, NAMES, HEAP = (
    MEMORY + at for at in (0, 0x100, 0x200, 0x400, 0x2000, 0x2100, 0x2400, 0x2500, 0x2600, 0x3000, 0x80000, 0x140000))
TAKE, GIVE_BACK = RETURN + 0x100, RETURN + 0x104
NAME = 0x18           # a name: its text at +0, its length at +4, its hash at +0x10, its uses at +0x14
SECTION_ID = 0x1234
ids, texts = {}, {}   # each text's name, and back
top, size, seek, kept, used = HEAP, 0, 0, [], []


def arg(i):
    return uc.reg_read(R[i])


def put(at, *words):
    uc.mem_write(at, struct.pack(f"<{len(words)}I", *words))


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def word(at):
    return words(at, 1)[0]


def text_at(at):
    text = b""
    while at and b"\0" not in text:
        text += uc.mem_read(at + len(text), 32)
    return text.split(b"\0")[0]


def allocate(count):
    global top
    at, top = top, top + (count + 15 & ~15)
    uc.mem_write(at, b"\xA5" * count)
    return at


def hash_of(text):
    return zlib.crc32(text) ^ 0xFFFFFFFF


def name(text):
    if text not in ids:
        ids[text] = NAMES + NAME * len(ids)
        texts[ids[text]] = text
        at = allocate(len(text) + 1)
        uc.mem_write(at, text + b"\0")
        put(ids[text], at, len(text), 0, 0, hash_of(text), 1)
    return ids[text]


def new_name(at, text):
    put(at, name(text))
    return at


def name_text(at, text):
    """A String of that text."""
    its = allocate(len(text) + 1)
    uc.mem_write(its, text + b"\0")
    put(at, its, len(text), 0, 0, hash_of(text))


def name_of_string():
    text, length, _, _, its_hash = words(arg(1), 5)
    if text and length and (length != len(text_at(text)) or its_hash != hash_of(text_at(text))):
        raise SystemExit("a string of the original has another length or hash than its text")
    return new_name(arg(0), text_at(text))


def seek_to():
    global seek
    if arg(0) == SECTION + 0x34:
        seek = arg(1)
        return 0
    put(arg(0) + 0xC, arg(1))   # a file, from its start
    return 0


CALLED = {TAKE: lambda: allocate(arg(1)), GIVE_BACK: lambda: 0, 0x18F964: lambda: ALLOCATOR,
          0x1B2D94: lambda: new_name(arg(0), text_at(arg(1))), 0x1B2EBC: name_of_string, 0x1D0DD4: lambda: put(arg(0), word(arg(1))) or arg(0),
          0x1B2FE0: lambda: new_name(arg(0), b""), 0x1B3180: lambda: arg(0), 0x190668: lambda: arg(0), 0x1906A8: lambda: arg(0),
          0x191690: lambda: put(arg(0) + 0x14, FILE, size) or 1,                # opens the file
          0x1619AC: lambda: 0,                                                  # drops what the last level had
          0x1ED424: lambda: SECTION_ID, 0x1C5428: lambda: SECTION, 0x1D1240: seek_to,
          0x1D1318: lambda: uc.mem_write(arg(1), kept[seek] + b"\0") or 0,
          0x179BBC: lambda: used.append("camera " + said(arg(1))) or 0, 0x1D2248: lambda: used.append("settled") or 0}


def at_call(_uc, address, _size, _data):
    uc.reg_write(R[0], CALLED[address]())
    uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))


HOOKS = {hooked: uc.hook_add(UC_HOOK_CODE, at_call, begin=hooked, end=hooked) for hooked in CALLED}


def call(address, *arguments):
    for register, value in zip(R, arguments):
        uc.reg_write(register, value)
    uc.reg_write(arm.UC_ARM_REG_SP, STACK_TOP - 64)
    uc.reg_write(arm.UC_ARM_REG_LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    uc.emu_start(address, RETURN, count=200_000_000)
    if uc.reg_read(arm.UC_ARM_REG_PC) != RETURN:
        raise SystemExit(f"the original's {address:#x} didn't come to an end")


def begin():
    global top
    top = HEAP
    ids.clear(), texts.clear(), used.clear()
    put(ALLOCATOR, VTABLE)
    put(VTABLE + 0x20, TAKE, GIVE_BACK)
    put(0x7049EC, name(b"") - 4)
    for at, text in ((0x708168, b"Default"), (0x70816C, b"default"), (0x705A94, b"bg_SubArea_"), (0x705A9C, b"eg_SubArea_"), (0x705AA4, b"sg_SubArea_")):
        new_name(at, text)
    put(0x76F314, GAME)
    put(0x76F28C, SURROUNDINGS)
    put(SURROUNDINGS, MUSIC)
    put(GAME + 0x318, SCENARIO)
    put(GAME + 0x32C, 0)
    put(0x76FF28, 1, 0)         # a mask that is made once
    uc.mem_write(MUSIC, bytes(0x48))
    for at in (0, 0x18, 0x30):
        put(MUSIC + at, 0, 0, 0, 10, 0x0F01, ALLOCATOR)


def load(data):
    global size
    size = len(data)
    uc.mem_write(FILE, data)


def said(at):
    return texts[word(at)].decode("latin-1")


def rows(at, stride):
    first, count = words(at, 2)
    return range(first, first + stride * count, stride)


def music_there():
    """The names in the original's music, as our program is sent them."""
    out = [struct.pack("<I", word(MUSIC + 0x34))]
    for kind in rows(MUSIC + 0x30, 0x1C):
        out += [texts[word(kind)] + b"\0", struct.pack("<I", word(kind + 8))]
        for setup in rows(kind + 4, 0x1C):
            out += [texts[word(setup)] + b"\0", struct.pack("<I", word(setup + 8))]
            out += [texts[word(area)] + b"\0" for area in rows(setup + 4, 0x40)]
    return b"".join(out)


def make_music(kinds):
    def listed(at, stride, items, fill):
        first = allocate(stride * len(items) + 4)
        put(at, first, len(items), len(items), 10, 0x0F01, ALLOCATOR)
        for i, item in enumerate(items):
            fill(first + stride * i, item)

    def with_list(stride, fill):
        return lambda at, item: (new_name(at, item[0]), listed(at + 4, stride, item[1], fill))

    listed(MUSIC + 0x30, 0x1C, kinds, with_list(0x1C, with_list(0x40, new_name)))


def original(data, scenario, keep):
    """keep: gives the text that the blackboard has for a sub-area by its name, or None."""
    put(ARGUMENTS, 0, name(scenario))   # the level's text, and the scenario's name
    put(SCENARIO + 0xC, name(scenario))
    uc.mem_write(MANAGER, b"\xA5" * 0x1C8)
    call(0x1A71A8, MANAGER)
    load(data)
    call(0x1465BC, MANAGER, ARGUMENTS, ARGUMENTS + 4)
    lines, board = [], []
    for area in rows(MANAGER + 0x158, 0x40):
        lines.append("area " + "|".join(said(area + at) for at in (0, 0x1C, 0x20, 0x24, 0x28, 0x30, 0x38, 0x3C)))
        if (text := keep(texts[word(area)])) is not None:
            board.append((word(area + 0x3C), text))
        for setup in rows(area + 4, 0x80):
            lines.append("setup " + "|".join(said(setup + at) for at in (0, 4, 8, *range(0x10, 0x34, 4))) + f"|{uc.mem_read(setup + 0x7C, 1)[0]}")
            lines += ["names" + "".join("|" + said(each) for each in rows(setup + at, 4)) for at in (0x34, 0x4C, 0x64)]
        if any(word(area + at) != name(b"") or word(setup + 0xC) != name(b"") for at in (0x2C, 0x34)):
            raise SystemExit("a name that ours leaves out is set")
    lines += [f"state {said(word(state))}|{said(state + 4)}" for state in rows(MANAGER + 0x140, 0x2C)]
    kept[:] = [text for _, text in board]
    table = allocate(12 * len(board) + 4)
    for i, (key, _) in enumerate(board):
        put(table + 12 * i, word(key + 0x10), i, ord("s"))
    put(SECTION + 4, table, len(board))
    call(0x146058, MANAGER, 0)
    lines += [f"started {said(word(state))}|{said(state + 4)}" for state in rows(MANAGER + 0x140, 0x2C)] + used
    for text in sorted({texts[word(each)] for area in rows(MANAGER + 0x158, 0x40) for setup in rows(area + 4, 0x80) for each in rows(setup + 0x4C, 4)} | {b"no such shape"}):
        call(0x14648C, MANAGER, new_name(ARGUMENTS + 8, text))
        its = uc.reg_read(R[0])
        lines.append(f"where {text.decode('latin-1')} is: {(its - word(MANAGER + 0x140)) // 0x2C if its else 'nowhere'}")
    return "".join(line + "\n" for line in lines), b"".join(texts[key] + b"\0" + text + b"\0" for key, text in board)


def made_up(rng):
    text = lambda: b"".join(bytes([rng.choice(b"abcXYZ_09")]) for _ in range(rng.choice((0, 0, 1, rng.randrange(1, 30))))) + b"\0"
    areas, setups = [b"area_%d" % i for i in range(5)] + [b"default"], [b"Default", b"AfterRidley", b"Hazard", b"default"]
    many = lambda: (count := rng.choice((0, 0, 1, 2, 12)), struct.pack("<I", count) + b"".join(text() for _ in range(count)))[1]
    listed = rng.sample(areas, rng.randrange(1, 6)) + [b"area_1"] * rng.randrange(2)
    data = [b"MSSA", rng.randbytes(4), struct.pack("<I", len(listed))]
    for area in listed:
        names = [b"Default"] * rng.choice((1, 1, 1, 2)) + rng.sample(setups[1:], rng.randrange(4))
        rng.shuffle(names)
        data += [area + b"\0", struct.pack("<I", len(names))]
        for each in names:
            data += [each + b"\0", *(text() for _ in range(5)), many(), many(), many(), text(), bytes([rng.randrange(2)])]
    some = lambda of: rng.sample(of, rng.randrange(len(of) + 1))
    music = [(kind, [(setup, some(areas)) for setup in some([*setups, b"MusicOnly", b"PostCredits"])]) for kind in some([b"default", b"night", b"Default"])]
    chosen = {area: rng.choice((None, b"Hazard", b"MusicOnly", b"nowhere", b"")) for area in areas}
    return b"".join(data), music, chosen.get


def of_the_dump():
    import packs
    rom = packs.RomFs(os.environ["MSR_DUMP"])
    for path in sorted(rom.files):
        if path.endswith("_discardables.pkg"):
            pack, scenario = rom.read(path), path.split("/")[-2]
            found = [pack[start:end] for _, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSSA"]
            if found:
                pack = rom.read(path.replace("_discardables", ""))
                music = [pack[start:end] for _, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSEM"]
                yield scenario.encode(), found[0], music[0] if music else None


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ask(scenario, data, music, board):
        parts = [scenario + b"\0", music, board, data]
        ours.stdin.write(b"".join(struct.pack("<I", len(part)) + part for part in parts))
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        return ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1")

    def compare(what, scenario, data, keep):
        music = music_there()
        wanted, board = original(data, scenario, keep)
        got = ask(scenario, data, music, board)
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted.split("\n"), got.split("\n")) if w != g), ("another length", ""))
            # What the player's files say is not printed.
            raise SystemExit(f"{what}: " + ("differs" if what.startswith("file") else f"\n  the original: {pair[0]:.300}\n  ours:         {pair[1]:.300}"))
        return wanted

    if sys.argv[1:] == ["real"]:
        count = {"area ": 0, "setup ": 0}
        files = added = 0
        for scenario, data, music in of_the_dump():
            begin()
            without = 0
            if music:
                call_music(music)
                kinds = words(MUSIC + 0x30, 2)
                put(MUSIC + 0x30, 0, 0)
                without = -original(data, scenario, lambda area: None)[0].count("setup ")
                put(MUSIC + 0x30, *kinds)
                used.clear()
            text = compare(f"file {files}", scenario, data, lambda area: None)
            files += 1
            added += text.count("setup ") + without if music else 0
            for what in count:
                count[what] += sum(line.startswith(what) for line in text.split("\n"))
        if not files:
            raise SystemExit("no such file in the dump")
        print(f"{files} files read as the original does: {count['area ']} sub-areas with {count['setup ']} setups, {added} of them only for the music")
        return
    rng = random.Random("sub_areas")
    for i in range(40):
        begin()
        data, music, keep = made_up(rng)
        make_music(music)
        compare(f"made-up file {i}", b"s0_Test", data, keep)
    whole = made_up(rng)[0]
    while not 400 < len(whole) < 2000:
        whole = made_up(rng)[0]
    # Ends too early, too many, a name with no end.
    huge = [whole[:8] + struct.pack("<I", count) + whole[12:] for count in (1000, 0x7FFFFFFF, 0xFFFFFFFF)]
    endless = whole[:8] + struct.pack("<I", 1) + b"a" * 0x100 + bytes(0x200)
    for data in [whole[:end] for end in (0, 4, 8, 11, *range(12, len(whole), 7), len(whole) - 1)] + huge + [endless]:
        if (answer := ask(b"s0_Test", data, bytes(4), b"")) != "damaged\n":
            raise SystemExit(f"a damaged file of {len(data)} bytes gives {answer:.300}")
    print("40 made-up files read and started as the original does, damaged ones refused")


def call_music(data):
    load(data)
    call(0x164B60, 0, 0, MUSIC)


if __name__ == "__main__":
    main()
