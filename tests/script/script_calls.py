#!/usr/bin/env python3
"""The script host, ours (src/game/script) against the original's, on the same drawn commands.

The original sets up its own Lua, types, native functions and script list (0x0010C450) in Unicorn and loads and calls
scripts through them. Only what lies under it is replaced: the allocator, the locks, the reading of a file and where text
is printed. After each command everything it said is compared, in order, with the depth of Lua's stack and the loaded
scripts with their counts. Every script is made up here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
from zlib import crc32

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from harness.original import BSS, BSS_SIZE, DATA, FPSCR, MEMORY, MEMORY_SIZE, RETURN, STACK_TOP, Original  # noqa: E402

uc = Original().uc
from unicorn import UC_HOOK_CODE, UcError  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

R = [getattr(arm, f"UC_ARM_REG_R{i}") for i in range(4)]
S0, SP, LR, PC = arm.UC_ARM_REG_S0, arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR, arm.UC_ARM_REG_PC
ALLOCATOR, VTABLE, SCRATCH, HEAP = MEMORY, MEMORY + 0x100, MEMORY + 0x1000, MEMORY + 0x4000
TAKE, GIVE_BACK, SIZE_OF, GOES = RETURN + 0x100, RETURN + 0x104, RETURN + 0x108, RETURN + 0x10C
DROPS = 0x76F2AC
STATE, HOST, DELAYED, GAME, HUSKS, MENUS, SUB_AREAS = 0x706390, 0x76F280, 0x76F2B4, 0x76F314, 0x76F278, 0x76F32C, 0x76F240
GLOBALS = -10002
CLASS_REGISTRY = 0x76F230
# The static initializers that register the classes in use, base first: CTypedObject, those of the object the scripts get, the
# camera's presets.
CLASSES = (0x600C34, 0x5EE508, 0x6168D4, 0x668C3C, 0x5EE774, 0x61B33C, 0x646884, 0x64CE60, 0x63E44C, 0x65C090)
CREATE = {"CTargetDistanceCondition": 0x29176C, "CCameraFX_CrossShake": 0x37F428}
PATH, SAVED_BOARD, SECTIONS, PRESETS = 0x32C, 0x5A8, 0x728, 0x1344   # in the game object
BOARDS = {"profile": 0x428, "now": 0x4A8, "checkpoint": 0x528, "saved": SAVED_BOARD, "volatile": 0x6A8}
TOP, SYMBOLS, SHEETS, ITEMS, SHAPES = 0x1C, 0x190, 0x1A8, 0x1D4, 0x200                # in the menus' manager
SHEET_NAMES = {0x708630: b"InitFromSpriteSheetItemFrame0", 0x708F24: b"UOffset", 0x708F6C: b"VOffset", 0x707E0C: b"AngleOffset",
               0x708F40: b"UScale", 0x708F7C: b"VScale", 0x708F34: b"UPixelOffset", 0x708F74: b"VPixelOffset",
               0x708F38: b"UPixelScale", 0x708F78: b"VPixelScale", 0x708E84: b"TextureWidth", 0x708E80: b"TextureHeight",
               0x708C58: b"ScaleX", 0x708C5C: b"ScaleY"}

out, cartridge, blocks, objects = [], {}, {}, {}
reading = ["", 0, False]
top = HEAP


def word(at):
    return struct.unpack("<I", uc.mem_read(at, 4))[0]


def signed(value):
    return value - ((value & 0x80000000) << 1)


def put(at, *words):
    uc.mem_write(at, struct.pack(f"<{len(words)}I", *(w & 0xFFFFFFFF for w in words)))


def bytes_at(at):
    text = b""
    while b"\0" not in text:
        text += bytes(uc.mem_read(at + len(text), 64))
    return text.split(b"\0")[0]


def text_at(at):
    return bytes_at(at).decode("latin-1") if at else ""


def arg(i):
    return uc.reg_read(R[i]) if i < 4 else word(uc.reg_read(SP) + 4 * (i - 4))


# --- what lies under the script host -----------------------------------------------------------------------------------------

def allocate(size):
    """Memory is never used twice within a run."""
    global top
    at, top = top, top + (size + 31 & ~15)
    if top > MEMORY + MEMORY_SIZE:
        raise SystemExit(f"the test's heap is full: {size} bytes more for 0x{uc.reg_read(LR):08X}")
    uc.mem_write(at, b"\xA5" * size)
    blocks[at] = size
    return at


def give_back(at):
    if at and blocks.pop(at, None) is None:
        raise SystemExit(f"the original frees 0x{at:08X}, which it doesn't hold")
    return 0


def open_file():
    """0x00191690: a buffer, a path (its device and its name) and a mode."""
    path = text_at(word(word(arg(1) + 4)))
    out.append(f"opens {path}\n")
    if path not in cartridge:
        return 0
    data = cartridge[path]
    at = allocate(len(data) + 1)
    uc.mem_write(at, data)
    put(arg(0) + 0x14, at, len(data))
    return 1


CALLED = {
    TAKE: lambda: allocate(arg(1)), GIVE_BACK: lambda: give_back(arg(1)), SIZE_OF: lambda: blocks[arg(1)],
    GOES: lambda: 0,
    0x18F964: lambda: ALLOCATOR, 0x19E928: lambda: allocate(arg(0)), 0x30490C: lambda: give_back(arg(0)),
    0x151004: lambda: ALLOCATOR, 0x13AE20: lambda: 0, 0x107CB0: lambda: 0,                 # its heaps; what to do at exit
    0x13C7BC: lambda: 1, 0x13C7A8: lambda: 1, 0x13C7D8: lambda: 1, 0x2FD658: lambda: 0,    # locks
    0x191690: open_file,
    0x12E6FC: lambda: out.append(text_at(arg(0))) or 0,                                    # print
    0x114258: lambda: out.append(f"load error: {text_at(arg(1))}\n") or 0,
}


def at_call(_uc, address, _size, _data):
    uc.reg_write(R[0], CALLED[address]())
    uc.reg_write(PC, uc.reg_read(LR))


for hooked in CALLED:
    uc.hook_add(UC_HOOK_CODE, at_call, begin=hooked, end=hooked)
# Where 0x001C3BAC and 0x0023F940 measure the text of an error.
for measures in (0x1C3BEC, 0x23F984):
    uc.hook_add(UC_HOOK_CODE, lambda *_: out.append(f"call error: {text_at(arg(0))}\n"), begin=measures, end=measures)


def call(function, *arguments, floats=()):
    stack = arguments[4:]
    sp = STACK_TOP - 64 - (4 * len(stack) + 7 & ~7)
    if stack:
        put(sp, *stack)
    for r, value in zip(R, arguments):
        uc.reg_write(r, value & 0xFFFFFFFF)
    for i, value in enumerate(floats):
        uc.reg_write(S0 + i, value)
    uc.reg_write(SP, sp)
    uc.reg_write(LR, RETURN)
    uc.reg_write(arm.UC_ARM_REG_FPSCR, FPSCR)
    try:
        uc.emu_start(function, RETURN, count=50_000_000)
    except UcError as error:
        raise SystemExit(f"the original stopped at 0x{uc.reg_read(PC):08X}: {error}") from None
    if uc.reg_read(PC) != RETURN:
        raise SystemExit(f"the original didn't return from 0x{function:08X}")
    return uc.reg_read(R[0])


def slot(thing, offset, *arguments):
    return call(word(word(thing) + offset), thing, *arguments)


def text_in(at, text):
    uc.mem_write(at, text + b"\0")
    return at


def string_of(text, at=SCRATCH + 0x60):
    """The game's own string of a text (0x001912A8)."""
    return call(0x1912A8, at, text_in(SCRATCH + 0x400, text.encode()))


def path_of(path):
    return string_of(path, SCRATCH + 0x20)


# --- TestRead: a native function that reads its arguments by the format "read" gave ---------------------------------------------

THUNK, PLACES, FORMAT, VALUES = 0x06000000, SCRATCH + 0x800, SCRATCH + 0x900, SCRATCH + 0x1000
PROPERTIES = SCRATCH + 0x2800
uc.mem_map(THUNK, 0x1000)
STREAM_VTABLE = word(0x1D1410)


def list_of_named(tag):
    """The members of the game's growing array, empty."""
    return (0, 0, 0, 10, 1 | tag << 8, ALLOCATOR)


def no_properties():
    """An empty table of properties: two arrays and a stream."""
    put(PROPERTIES, *list_of_named(6), *list_of_named(6), STREAM_VTABLE, ALLOCATOR, 4, 0, 0x16, 0, 0, 0, 0)


def fresh_places():
    """Something to read into for each letter, set as our side's variables are."""
    at, places = VALUES, []
    for letter in reading[0]:
        if letter in "|_?":
            continue
        if letter == "t":
            no_properties()
            places.append(PROPERTIES)
            at += 0x100
            continue
        uc.mem_write(at, bytes(0x100))
        if letter in "SBFI":
            put(at, 0, 0, 0, 0, ALLOCATOR, 6)
        places.append(at)
        at += 0x100
    put(PLACES, *places, 0)
    return places


def before_reading(*_):
    fresh_places()
    text_in(FORMAT, reading[0].encode())
    uc.reg_write(R[1], reading[1])
    uc.reg_write(R[2], int(reading[2]))
    uc.reg_write(R[3], FORMAT)


def after_reading(*_):
    said, at = [f"read {arg(0)}"], VALUES
    for letter in reading[0]:
        if letter in "|_?":
            continue
        if letter == "f":
            said.append(f"f{word(at):08x}")
        elif letter == "d":
            said.append(f"d{word(at + 4):08x}{word(at):08x}")
        elif letter == "i":
            said.append(f"i{signed(word(at))}")
        elif letter == "b":
            said.append(f"b{word(at) & 0xFF}")
        elif letter == "s":
            said.append("s" + (text_at(word(at)) if word(at) else "(none)"))
        elif letter == "v":
            said.append(f"v{word(at):08x},{word(at + 4):08x},{word(at + 8):08x}")
        elif letter == "o":
            said.append(f"o{int(word(at) != 0)}")
        elif letter == "t":
            for i in range(word(PROPERTIES + 4)):
                name, where, kind = struct.unpack("<IIB", uc.mem_read(word(PROPERTIES) + 12 * i, 9))
                held = word(PROPERTIES + 0x44) + where
                said.append(f"{name:08x}=" + {"f": lambda: f"f{word(held):08x}", "i": lambda: f"i{signed(word(held))}", "b": lambda: f"b{uc.mem_read(held, 1)[0]}",
                                              "s": lambda: "s" + text_at(held)}[chr(kind)]())
        else:
            one, size = word(at + 8), 0x14 if letter == "S" else 4
            while one:
                value = word(one)
                said.append(letter + {"S": lambda: text_at(value), "B": lambda: str(value & 0xFF), "F": lambda: f"{value:08x}",
                                      "I": lambda: str(signed(value))}[letter]())
                one = word(one + size)
        at += 0x100
    out.append(" ".join(said) + "\n")


# push {r4, lr}; sub sp, #8; ldr r12, =PLACES; str r12, [sp]; ldr r12, =0x002253A4; blx r12; mov r0, #0; add sp, #8; pop {r4, pc}
put(THUNK, 0xE92D4010, 0xE24DD008, 0xE59FC018, 0xE58DC000, 0xE59FC014, 0xE12FFF3C, 0xE3A00000, 0xE28DD008, 0xE8BD8010, 0,
    PLACES, 0x2253A4)
uc.hook_add(UC_HOOK_CODE, before_reading, begin=THUNK + 0x10, end=THUNK + 0x10)
uc.hook_add(UC_HOOK_CODE, after_reading, begin=THUNK + 0x18, end=THUNK + 0x18)


# --- the commands, on the original's side ------------------------------------------------------------------------------------

def set_up():
    """What the game does before its first script, kept to start every run from."""
    put(ALLOCATOR, VTABLE)
    put(VTABLE + 0x20, TAKE, GIVE_BACK, SIZE_OF)
    put(0x704A38, ALLOCATOR)
    for start in (0x6A3988, 0x5ECD24, *CLASSES):
        call(start)
    put(CLASS_REGISTRY, call(0x1A5820, allocate(0x58)))
    call(0x11E3E0, word(CLASS_REGISTRY))   # which builds their tables
    call(0x637DF4)   # makes the names of a husk's three texts
    call(0x1B2D94, 0x708508, text_in(SCRATCH, b"ID"))   # the name of a section's id
    call(0x1B2D94, 0x708230, text_in(SCRATCH, b""))   # the empty name
    call(0x306158 | 1, 0x1F, text_in(SCRATCH, b"C"))   # setlocale, for the C library's tables
    call(0x10C450)
    no_properties()
    put(DELAYED, call(0x1378FC, allocate(0x4C)))
    game = allocate(0x18C8)   # the game object, of which only slow motion's and the presets' members are used
    uc.mem_write(game, bytes(0x18C8))
    for name in (PATH, 0x384, 0x398):
        string_of("", game + name)
    for board in BOARDS.values():
        call(0x114D0C, game + board)
    for board, name in ("saved", "game"), ("profile", "pkprfl"):   # the file without packages, and the ending of all
        string_of(name, game + BOARDS[board] + 0x54)
        string_of(".bmssv", game + BOARDS[board] + 0x68)
    put(0x759804, 0xFFFFFFFF)   # the id of a section in a file that has none
    put(game + SECTIONS, 0, 0, 0, 0, 10, 6, ALLOCATOR)
    put(game + PRESETS + 4, ALLOCATOR, 0, 0, allocate(4 * 7), 7, 7)   # an empty map of 7 lists
    uc.mem_write(word(game + PRESETS + 0x10), bytes(4 * 7))
    put(GAME, game)
    for at, name in SHEET_NAMES.items():
        call(0x1B2D94, at, text_in(SCRATCH, name))
    put(DROPS, allocate(0x3318))   # the places of the drops, of which only the three numbers on what pulls them are used
    menus = allocate(0xE98)   # the menus' manager, of which only the sheets, the symbols and one stage are used
    put(menus + TOP, menus + 0x20)   # a root whose slot +0x3C does nothing
    put(menus + 0x20, menus + 0x24)
    put(menus + 0x24 + 0x3C, GOES)
    put(menus + SYMBOLS, *list_of_named(6))
    stage, names = allocate(0x3C), allocate(4)
    call(0x1B2D94, names, text_in(SCRATCH, b"here"))
    put(stage + 4, 3)
    uc.mem_write(stage + 0x20, struct.pack("<3f", 0.0025, 0, 0.004))
    put(menus, stage, names, 1)
    uc.mem_write(menus + 0xE90, struct.pack("<2f", 1, 1.5))
    for table in (SHEETS, ITEMS):
        put(menus + table, 0, allocate(4 * 11), 0, 11, 10, 1, ALLOCATOR, 0, 0, 0, 0)
    put(menus + SHAPES, 0, ALLOCATOR, 0, 0, allocate(4 * 10), 10, 10, 10, 1, ALLOCATOR, 0, 0)
    put(MENUS, menus)
    state = word(STATE)
    call(0x12E3C8, state, THUNK, 0)
    call(0x14234C, state, GLOBALS, text_in(SCRATCH, b"TestRead"))


def keep():
    return top, dict(blocks), bytes(uc.mem_read(DATA, BSS + BSS_SIZE - DATA)), bytes(uc.mem_read(MEMORY, top - MEMORY))


def new():
    global top
    top, data, memory = START[0], START[2], START[3]
    blocks.clear()
    blocks.update(START[1])
    uc.mem_write(DATA, data)
    uc.mem_write(MEMORY, memory)
    cartridge.clear()
    objects.clear()


def file(path, data):
    cartridge[path] = data


def read(form, skipped, more):
    reading[:] = form, skipped, more


def load(path, name, main):
    at = string_of(name)
    out.append(f"load {call(0x134F7C, word(HOST), path_of(path), at, 0, int(main))}\n")


def loadfile(path, main):
    out.append(f"load {call(0x336078, word(HOST), path_of(path), 0, int(main))}\n")


def run(path):
    at = string_of("")
    out.append(f"ran {call(0x12DF30, path_of(path), at, 0, 1)}\n")


def unload(name):
    call(0x14AD28, word(HOST), string_of(name))


def unloadall():
    call(0x120608, word(HOST))


def a_call(name, *values):
    words, letters, at = [], "", SCRATCH + 0x2000
    for letter, value in values:
        letters += letter if letter != "n" else "s"
        if letter == "f":
            words += [0] * (len(words) % 2)
            words += struct.unpack("<II", struct.pack("<d", struct.unpack("<f", struct.pack("<I", value))[0]))
        elif letter in "sv":
            uc.mem_write(at, value.encode() + b"\0" if letter == "s" else struct.pack("<3I", *value))
            words.append(at)
            at += 0x100
        elif letter == "t":
            words.append(PROPERTIES)
        else:
            words.append(0 if letter == "n" else int(value))
    form = text_in(SCRATCH + 0x700, letters.encode())
    out.append(f"call {call(0x18406C, text_in(SCRATCH + 0x500, name.encode()), form, *words)}\n")


def answer(name):
    state = word(STATE)
    if not call(0x1DE238, state, text_in(SCRATCH + 0x500, name.encode())):
        out.append("no function\n")
        return
    put(SCRATCH + 0x80, 0, 0)
    worked = call(0x1C3BAC, state, 0, SCRATCH + 0x600, 0x100, SCRATCH + 0x80, SCRATCH + 0x84)
    out.append(f"answer {worked} {uc.mem_read(SCRATCH + 0x84, 1)[0]} {signed(word(SCRATCH + 0x80))}\n")


def update(delta, gui):
    call(0x3E0F28, word(DELAYED), int(gui), floats=(delta,))


def clear():
    call(0x14E320, word(DELAYED))


def slowend():
    """Slow motion ends."""
    call(0x143A60, word(GAME))


def an_object(name, kind):
    objects[name] = call(CREATE[kind], 6)
    call(0x20D9EC, word(STATE), objects[name])
    call(0x14234C, word(STATE), GLOBALS, text_in(SCRATCH, name.encode()))


def a_widget(name, of):
    """An object once more, as the menus' type."""
    call(0x22EA44, word(STATE), objects[of])
    call(0x14234C, word(STATE), GLOBALS, text_in(SCRATCH, name.encode()))


def compose(name, composition, given):
    link = SCRATCH + 0xA0
    call(0x44A7FC, link, 0, string_of(name, SCRATCH + 0xC0), string_of(composition, SCRATCH + 0xE0), PROPERTIES if given else 0)
    made = word(link) and word(word(link) + 8)
    out.append(f"composed {next((n for n, at in objects.items() if at == made), 'none')}\n")


def fields_of(thing):
    """Every field in the order of its class's table: the letter of its type and what it holds."""
    table, said = word(slot(thing, 8) + 0x10), ""
    for i in range(word(table + 8)):
        kind, letter = uc.mem_read(word(table) + 0x24 * i, 1)[0], chr(uc.mem_read(word(table) + 0x24 * i + 0xC, 1)[0])
        at = thing + word(word(table) + 0x24 * i + 8)
        said += " " + letter + {"f": lambda: f"{word(at):08x}", "i": lambda: str(signed(word(at))), "b": lambda: str(uc.mem_read(at, 1)[0]),
                                "s": lambda: text_at(word(word(at)) if kind == 5 else word(at))}[letter]()
    return said


def presets():
    """The camera's presets, the first one added first."""
    one = word(word(GAME) + PRESETS + 0x2C)
    while one:
        thing = word(one + 4)
        out.append(f"preset {text_at(word(slot(thing, 8)))}{fields_of(thing)}\n")
        one = word(one + 8)


def kept():
    """What scripts gave the game to keep: the path, the scenarios' sections, the husks and how the camera goes."""
    game = word(GAME)
    out.append(f"path {text_at(word(game + PATH))}\n")
    for i in range(word(game + SECTIONS + 8)):
        section, scenario = (text_at(word(word(word(game + SECTIONS + 4 * which) + 4 * i))) for which in (0, 1))
        out.append(f"section {scenario} {section}\n")
    husks = word(HUSKS)
    for at in range(husks + 4, husks + 4 + 0x40 * word(husks), 0x40) if husks else ():
        out.append(f"husk {text_at(word(at))} {text_at(word(at + 0x14))} {text_at(word(at + 0x28))} {uc.mem_read(at + 0x3C, 1)[0]}\n")
    if not (areas := word(SUB_AREAS)):
        out.append("camera 0 \n")
    else:
        out.append(f"camera {uc.mem_read(areas + 0x1BC, 1)[0]} {text_at(word(word(areas + 0x1C0)))}\n")
        for at in range(word(areas + 0x1A4), word(areas + 0x1A4) + 0x10 * word(areas + 0x1A8), 0x10):
            out.append(f"change {text_at(word(word(at)))} {text_at(word(word(at + 4)))} {word(at + 8):08x} {word(at + 12):08x}\n")


def packages():
    """The package that each section of the last save goes to, by making them, and how many are named for it."""
    for name in PACKED:
        section = call(0x1C5428, word(GAME) + SAVED_BOARD, text_id(name))
        package = word(section)
        out.append(f"package of {name}: {text_at(word(word(package + 4))) + f' {word(package + 0x14)}' if package else 'none'}\n")


def board(which, *names):
    """Those of the sections that are there: whether each changed, and the ids and kinds of its values."""
    for name in names:
        if not call(0x143368, word(GAME) + BOARDS[which], text_id(name)):
            continue
        section = call(0x1C5428, word(GAME) + BOARDS[which], text_id(name))
        entries = [struct.unpack("<IIB", uc.mem_read(word(section + 4) + 12 * i, 9)) for i in range(word(section + 8))]
        out.append(f"section {name} {uc.mem_read(section + 0x58, 1)[0]}" + "".join(f" {id:08x}{chr(kind)}" for id, _, kind in entries) + "\n")


def nodes(table):
    """The names and values of a table by text, the first one added first."""
    one = word(table + 0x20)
    while one:
        yield text_at(word(one)), word(one + 0x14)
        one = word(one + 0x18)


def sheets():
    """The menus' sheets with their items, and the items by name. An item can point to a sheet that was freed."""
    there = [sheet for _, sheet in nodes(word(MENUS) + SHEETS)]
    for name, sheet in nodes(word(MENUS) + SHEETS):
        out.append(f"sheet {name} {word(sheet + 0x14)} {word(sheet + 0x18)}\n")
        for name, item in nodes(sheet + 0x1C):
            frames = "".join(f" {word(word(item + 0x14) + 4 * i):08x}" for i in range(5 * word(item + 0x18)))
            on = word(item + 0x2C)
            out.append(f"item {name} on {text_at(word(on)) if on in there else 'a gone one'}{frames}\n")
    out.append("items " + " ".join(name for name, _ in nodes(word(MENUS) + ITEMS)) + "\n")


def shapes():
    """The shapes by name, the first one made first, with their boxes and points."""
    one = word(word(MENUS) + SHAPES + 0x2C)
    while one:
        shape = word(one + 4)
        numbers = [word(shape + 0x20 + 4 * i) for i in range(4)] + [word(word(shape) + 4 * i) for i in range(3 * word(shape + 4))]
        found = call(0x44BB80, word(MENUS), word(word(one) + 0x10))
        out.append(f"shape {text_at(word(word(one)))} {uc.mem_read(shape + 0x1C, 1)[0]} {int(found == shape)}" + "".join(f" {n:08x}" for n in numbers) + "\n")
        one = word(one + 8)


def symbols():
    """The tables of symbols: each one's name, its first character and how many."""
    table = word(MENUS) + SYMBOLS
    for i in range(word(table + 4)):
        one = word(word(table) + 4 * i)
        first, count = struct.unpack("<2H", uc.mem_read(one + 0x3C, 4)) if one else (0, 0)
        out.append(f"symbols {i} {text_at(word(one))} {first} {count}\n" if one else f"symbols {i} none\n")


def text_id(name):
    """The hash of a text (0x001D0248), in memory, as 0x001C5428 takes it."""
    put(SCRATCH + 0x90, call(0x1D0248, text_in(SCRATCH + 0x400, name.encode()), len(name), -1))
    return SCRATCH + 0x90


def destroy(name):
    slot(objects.pop(name), 4)


def show():
    state, scripts, one = call(0x17E468, word(STATE)), "", word(word(HOST) + 0x2C)
    while one:
        scripts += f" {text_at(word(one))}:{word(word(one + 0x14) + 0x14)}"
        one = word(one + 0x18)
    out.append(f"stack {state}{scripts}\n")


COMMANDS = {"new": new, "file": file, "read": read, "load": load, "loadfile": loadfile, "run": run, "unload": unload,
            "unloadall": unloadall, "call": a_call, "answer": answer, "update": update, "clear": clear, "slowend": slowend, "presets": presets, "kept": kept, "packages": packages, "board": board, "sheets": sheets, "shapes": shapes, "symbols": symbols, "object": an_object,
            "widget": a_widget, "compose": compose,
            "destroy": destroy}


def on_our_line(command):
    """The command as our side reads it: parts separated by tabs, texts that may hold anything in hex."""
    what, *parts = command
    if what == "file":
        parts = [parts[0], parts[1].hex()]
    elif what == "call":
        def value(letter, v):
            if letter == "s":
                return "s" + v.encode().hex()
            return letter + ("" if letter in "nt" else f"{v:08x}" if letter == "f" else "".join(f"{x:08x}" for x in v)
                             if letter == "v" else str(int(v)))
        parts = [parts[0], *(value(*v) for v in parts[1:])]
    elif what == "update":
        parts = [f"{parts[0]:08x}", parts[1]]
    return "\t".join([what, *(str(int(p)) if isinstance(p, bool) else str(p) for p in parts)])


# --- what is drawn ------------------------------------------------------------------------------------------------------------

def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


NUMBERS = ["0", "-0", "1", "-1", "2", "0.5", "-2.5", "3.7", "1e10", "-1e10", "1e-3", "1e38", "1/0", "-1/0", "0/0", "255", "1e-40", "0.0005", "-(0/0)", "math.sqrt(-1)", "math.fmod(1, 0)"]
TEXTS = ["''", "'x'", "'Hello'", "'12'", "'0x10'", "'1.5'", "'a b'"]
INDICES = ["0", "1", "2", "3", "-1", "1.5", "true", "'x'", "'y'", "'z'", "'w'", "'xy'"]
SCRIPTS = ["Alpha", "Beta", "Gamma"]
PACKED = ["PLAYER", "GAME", "x", "12", "", "Nobody"]   # sections, some of which scripts put in a package
# Not main by "call": our side can't tell its failure from that of a script's main, which the original keeps to itself.
FUNCTIONS = ["main", "Echo", "Count", "Nothing", "Fail", "Text", "Big", "Missing", "notone", "Later", "Yes", "Deep"]
FIELDS = ["bNegate", "eReturnStatusSuccess", "fDistance", "sDistance", "vOffset", "eCompareOperator", "eMode", "eAxis",
          "m_fDistance", "fMissing", "x", "", "iWhole", "Distance"]
SHAKES = ["CCameraFX_CrossShake", "CCameraFX_MotionShake", "CCameraFX_RandShake", "CCameraFX_RotationShake"]
# fIterations is an integer by its type and a float by its name.
SHAKE_FIELDS = ["fTime", "fDistance", "fIterations", "iIterations", "fTwist", "fAmplitude", "sFunction", "bCentered", "sID", "m_fTime", "x"]


def a_number(rng):
    return rng.choice(NUMBERS)


def a_vector(rng):
    made = f"V3D({', '.join(a_number(rng) for _ in range(rng.choice((3, 3, 3, 2, 0))))})"
    kind = rng.randrange(20)
    if kind == 0:
        return f"({made} {rng.choice('+-*/')} {a_vector(rng)})"
    return f"(-{made})" if kind == 1 else f"{made}:norm()" if kind == 2 else made


def a_table(rng):
    kind = rng.randrange(4)
    if kind == 0:
        return "{" + ", ".join(a_number(rng) for _ in range(rng.randrange(5))) + "}"
    if kind == 1:
        return "{" + ", ".join(rng.choice((a_number(rng), rng.choice(TEXTS), "true", "false", "{}")) for _ in range(rng.randrange(5))) + "}"
    return "{" + ", ".join(f"{k} = {rng.choice((a_number(rng), a_number(rng), a_number(rng), rng.choice(TEXTS), 'true', 'false', '{}', 'print'))}"
                           for k in rng.sample(("fSpeed", "iCount", "bOn", "sName", "x"), rng.randrange(5))) + "}"


def a_value(rng):
    return rng.choice((a_number, a_number, a_number, lambda r: r.choice(TEXTS), lambda r: r.choice(TEXTS), a_vector, a_table,
                       lambda r: r.choice(("true", "false", "nil", "print", "obj", "obj", "other", "Game"))))(rng)


def a_fitting_value(rng, letter):
    if rng.random() < 0.07:
        return a_value(rng)
    return {"f": a_number, "d": a_number, "i": a_number, "b": lambda r: r.choice(("true", "false")),
            "s": lambda r: r.choice((*TEXTS, "12")), "v": a_vector, "o": lambda r: r.choice(("obj", "other", "nil")),
            "t": a_table, "_": a_value}.get(letter, a_table)(rng)


def a_module(rng, name):
    """A script of the kind the game's are: it fills its own global table."""
    main = rng.choice((
        "print('main')", "print('main', select('#', ...))", "error('main fails')", "local x = nil + 1", "return 1, 2, 3",
        f"Game.ImportLibrary('dir/{rng.choice(SCRIPTS)}.lua'{rng.choice(('', ', false', ', true'))})",
        f"Game.ImportLibraryWithName('dir/{rng.choice(SCRIPTS)}.lua', '{rng.choice(SCRIPTS)}')",
        f"Game.ReleaseLibrary('{rng.choice(SCRIPTS)}')", "Game.DoFile('dir/part.lua')", f"Game.AddSF(0.1, '{name}.Later', '')"))
    text = f"""
function {name}.main(...) {main} end
function {name}.Echo(...)
  local n = select('#', ...)
  for i = 1, n do
    local v = select(i, ...)
    print(i, type(v) == 'userdata' and v.x and string.format('%g %g %g', v.x, v.y, v.z) or
          type(v) == 'table' and (tostring(v.fSpeed) .. tostring(v.iCount) .. tostring(v.bOn) .. tostring(v.sName)) or v)
  end
  return n
end
function {name}.Count() {name}.n = ({name}.n or 0) + 1.75 return {name}.n end
function {name}.Nothing() end
function {name}.Fail(...) error(rng_text .. select('#', ...)) end
function {name}.Text() return '17.9' end
function {name}.Yes() return true end
function {name}.Big() return {a_number(rng)} end
function {name}.Later(...) print('{name} later') {name}.Echo(...) if {name}.again then {name}.again = nil Game.AddSF(0, '{name}.Later', 's', 'again') end end
function {name}.Deep() local function f() return f() + 1 end return f() end
{name}.notone = 4
""".replace("rng_text", repr(rng.choice(("fails", "x" * 300, "")))).replace(f"\nfunction {name}.main", "\n" + rng.choice(
        ("", "", "", "local early = 1\n", f"function {name}.x() end\n")) + f"function {name}.main", 1)
    spoil = rng.random()
    if spoil < 0.04:
        text += "this is no Lua"
    elif spoil < 0.08:
        text += "error('the chunk fails')"
    elif spoil < 0.1:
        text += "error()"
    elif spoil < 0.14:
        text += "do return 5, 6 end"
    elif spoil < 0.2:
        text = text.replace(f"function {name}.main", f"function {name}.other")
    elif spoil < 0.22:
        text += f"{name}.main = 3"
    return text


def a_statement(rng):
    """(the format TestRead is to use or None, a piece of a script)"""
    kind = rng.randrange(100)
    show_v = "print(string.format('%.9g %.9g %.9g', v.x, v.y, v.z))"
    if kind < 34:
        form = "".join(rng.choice("fdibsvvottSBFI_ffiisb") for _ in range(rng.randrange(5)))
        if rng.random() < 0.4:
            at = rng.randrange(len(form) + 1)
            form = form[:at] + "|" + form[at:]
        if form.count("t") > 1:
            form = form.replace("t", "s", 1)
        if rng.random() < 0.02:
            form += "?"
        skipped = rng.choice((0, 0, 0, 1, 2))
        values = [a_value(rng) for _ in range(skipped)] + [a_fitting_value(rng, c) for c in form if c not in "|?"]
        if rng.random() < 0.15 and values:
            values.pop()
        if rng.random() < 0.1:
            values.append(a_value(rng))
        return (form, skipped, rng.random() < 0.2), f"TestRead({', '.join(values)})"
    if kind < 52:
        a, b, n = a_vector(rng), a_vector(rng), a_number(rng)
        # past 17 digits the PC's printf goes on where the original writes zeros (docs/lua.md)
        small = f"V3D({', '.join(a_number(rng) for _ in range(3))})".replace("1e38", "1e10")
        return None, rng.choice((
            f"local v = {a} + {b} {show_v}", f"local v = {a} - {b} {show_v}", f"local v = {a} * {b} {show_v}",
            f"local v = {a} / {b} {show_v}", f"local v = {a} * {n} {show_v}", f"local v = {a} / {n} {show_v}",
            f"local v = {n} * {a} {show_v}", f"local v = -{a} {show_v}", f"print({a} == {b}, {a} == {a})",
            f"local w = {a} print(w == w + V3D({n}, 0, 0.0005))", f"print({small})", f"print(tostring({small}))",
            f"print({a}:dot({b}), {a}:mod(), {a}:modSqr())", f"local v = {a}:cross({b}) {show_v}",
            f"local v = {a}:norm() {show_v}", f"local v = {a} v[{rng.choice(INDICES)}] = {a_value(rng)} {show_v}",
            f"local v = {a} print(v[{rng.choice(INDICES)}])", f"print({a} + {n})",
            f"local v = V3D({a_value(rng)}, {a_value(rng)}) {show_v}", f"print({a}.nothing)", f"print(#({a}))"))
    if kind < 55 and rng.random() < 0.5:
        fields = ", ".join(f"{f} = {rng.choice((*TEXTS, a_number(rng), 'true'))}" for f in rng.sample(("sMap", "sSG", "sHusk", "sOther"), rng.randrange(5)))
        return None, rng.choice((
            f"print(Game.AddHusk({{{fields}}}))", f"print(Game.AddHusk({{{fields}}}))", f"Game.AddHusk({a_value(rng)})", "Game.AddHusk({}, 1)",
            f"print(Game.SetDefaultPath({rng.choice(TEXTS)}))", f"Game.SetDefaultPath({a_value(rng)})", "Game.SetDefaultPath('a', 'b')",
            f"print(Game.SetScenarioBlackboardSectionID({rng.choice(TEXTS)}, {rng.choice(TEXTS)}))",
            f"Game.SetScenarioBlackboardSectionID({a_value(rng)}, {a_value(rng)})", "Game.SetScenarioBlackboardSectionID('a', 'b', 'c')"))
    if kind < 56 and rng.random() < 0.4:
        there = lambda: rng.choice(("'one'", "'two'", "''"))  # noqa: E731
        return None, rng.choice((
            f"print(Game.SetCollisionCameraLocked({there()}, {rng.choice(('true', 'true', 'false'))}))", f"Game.SetCollisionCameraLocked({there()}, {a_value(rng)})",
            *[f"print(Game.SetCollisionCameraTransitionOverride({there()}, {there()}, {a_number(rng)}, {a_number(rng)}))"] * 2,
            f"Game.SetCollisionCameraTransitionOverride({there()}, {a_value(rng)}, 1, 2)", "Game.SetCollisionCameraTransitionOverride('one', 'two', 1)"))
    if kind < 56 and rng.random() < 0.5:   # only texts and numbers in the list: the original measures anything else at null (docs/fixes.md)
        sections = ", ".join(rng.choice(("'PLAYER'", "'GAME'", "'x'", "'12'", "12", "''")) for _ in range(rng.randrange(4)))
        return None, rng.choice((
            *[f"print(Blackboard.AddPackage('{rng.choice(('common', 'maps', ''))}', {{{sections}}}))"] * 3,
            f"Blackboard.AddPackage({a_value(rng)}, {{{sections}}})", "Blackboard.AddPackage('odd', 'x')", "Blackboard.AddPackage('odd', {'x'}, 1)",
            f"print(Blackboard.SetDefaultPackage('{rng.choice(('common', 'maps', 'other', ''))}'))", f"Blackboard.SetDefaultPackage({a_value(rng)})"))
    if kind < 57:
        fields = ", ".join(f"{f} = {rng.choice((a_number(rng), a_number(rng), rng.choice(TEXTS), 'true', 'false'))}"
                           for f in rng.sample(SHAKE_FIELDS, rng.randrange(8)))
        # Another ported class would send the original through null: FIX (A) in docs/fixes.md.
        made = rng.choice((*SHAKES, *SHAKES, "CCameraFX", "CCameraFX_Shake", "ccamerafx", "Nobody", ""))
        return None, rng.choice((
            *[f"print(Game.AddCameraFXPreset('{rng.choice(('Near', 'Far', 'Hit', ''))}', '{made}', {{{fields}}}))"] * 4,
            f"Game.AddCameraFXPreset('Odd', '{made}', {a_value(rng)})", "Game.AddCameraFXPreset('Few', 'CCameraFX_RandShake')",
            f"Game.AddCameraFXPreset({a_value(rng)}, 'CCameraFX_RandShake', {{}}, 1)",
            f"shake.{rng.choice(SHAKE_FIELDS)} = {a_value(rng)}", f"shake.fIterations = {a_number(rng)}", f"shake.fDistance = {a_number(rng)}",
            "print(shake.fTime, shake.fDistance, shake.fIterations, shake.sID, shake.iIterations)"))
    if kind < 72:
        field = rng.choice(FIELDS)
        return None, rng.choice((
            f"obj.{field or 'x'} = {a_value(rng)}", f"other['{field}'] = {a_value(rng)}",
            f"obj['{field}'] = {a_number(rng)}", f"obj.vOffset = {a_vector(rng)}", f"obj.fDistance = {a_number(rng)}",
            "obj.eMode = 'LEFT'", "obj.eCompareOperator = '>'", "obj.bNegate = true",
            f"local v = obj['{field}'] print(type(v) == 'userdata' and v.x or v)",
            f"local v = other['{field}'] print(type(v) == 'userdata' and v.z or v)",
            "for _, n in ipairs({'bNegate', 'eMode', 'fDistance', 'eCompareOperator', 'sDistance'}) do print(n, obj[n]) end",
            "print(obj == obj, obj == other)", "print(obj == 3)", "local o = obj obj = nil collectgarbage() obj = o",
            "other = nil collectgarbage()", "print(type(obj.PrintTypeLists))",
            f"print(obj:PrintTypeLists({', '.join(a_value(rng) for _ in range(rng.randrange(3)))}))"))
    if kind < 90:
        add, name = rng.choice(("AddSF", "AddSF", "AddPSF", "AddGUISF")), rng.choice(SCRIPTS)
        called = rng.choice((f"'{name}.Later'", f"'{name}.Echo'", f"'{name}.Fail'", "'Nobody.home'", "'nodot'",
                             "function(...) print('closure', ...) end", "function(...) error('closure fails') end",
                             "nil", "{}", "12", f"function() Game.DelSF('{name}.Later') end",
                             f"function() print(Game.AddSF({a_number(rng)}, '{name}.Later', '')) end"))
        form = "".join(rng.choice("bfis") for _ in range(rng.randrange(4)))
        delay = rng.choice(("0", "0.05", "0.1", "0.2", "1", "-1", "0/0", "1/0", "'0.1'", a_value(rng)))
        values = [a_fitting_value(rng, c) for c in form]
        if rng.random() < 0.3:
            called = rng.choice((called, f"'{name}.Later'", f"'{name}.Echo'"))
            if rng.random() < 0.2:
                return None, f"print(Game.CallbackOnEndSlomo({called}{rng.choice(('', '', ', 1'))}))"
            values = [repr("y" * rng.choice((254, 255))) if c == "s" and rng.random() < 0.1 else v for c, v in zip(form, values)]
            return None, f"print(Game.CallbackOnEndSlomoWithParams({', '.join([called, repr(form) if rng.random() < 0.95 else 'nil', *values])}))"
        return None, f"print(Game.{add}({', '.join([delay, called, repr(form) if rng.random() < 0.95 else 'nil', *values])}))"
    return None, rng.choice((
        f"Game.DelSF('{rng.choice(SCRIPTS)}.Later')", f"Game.DelSF('{rng.choice(SCRIPTS)}.Echo')", "Game.DelSF('__[ANONYMOUS CLOSURE]__')",
        f"Game.DelSFByID({rng.randrange(-1, 6)})", "Game.DelSFByID(nil)", "print(Game.ReloadLuaScripts())", "Game.ReleaseAllLUALibraries()",
        "Game.LogWarn(1, 'x')", "Game.Log(1, 'x', 3)", "Game.LogWarn('x')", "print(Game.IsDebug(), Game.IsInFINAL())",
        "Game.LogLUALibraries()", f"Game.ReleaseLibrary('{rng.choice(SCRIPTS)}')", f"{rng.choice(SCRIPTS)}.again = true",
        "Game.ImportLibrary('nodot')", "Game.ImportLibrary('a.b/c')", "print(type(Game.AddEntity), type(GUI.AddDisplayObject), type(Blackboard.GetProp))",
        "print(#'x', type(__TypedObjectType), type(__DisplayObjectType))"))


SHEET_SCRIPTS = (
    b"print(GUI.AddSpriteSheet('one', 512, 255.5)) GUI.AddSpriteSheet('one', 8, 8) GUI.AddSpriteSheet('', 4, 4) GUI.AddSpriteSheet('odd', -3.7, 1e10)",
    b"GUI.AddSpriteSheet('many', 1, 1, 1)",
    # In parts and in pixels, the later one of the two; a point where whole numbers are wanted, and none where a float is.
    b"GUI.AddSpriteSheetItem('parts', 'one', {UOffset = 0.25, VOffset = 0.5, UScale = 0.125, VScale = 1, AngleOffset = 1.5})",
    b"GUI.AddSpriteSheetItem('pixels', 'one', {UPixelOffset = 3, VPixelOffset = -7, UPixelScale = 100, VPixelScale = 33, UOffset = 0.25, AngleOffset = 2})",
    b"GUI.AddSpriteSheetItem('points', 'one', {UPixelOffset = 3.5, UScale = 'x', AngleOffset = 'y'}) GUI.AddSpriteSheetItem('none', 'one', {})",
    # A sheet made on the way, with a size and without; one named twice; the same name on two sheets; no names.
    b"GUI.AddSpriteSheetItem('made', 'two', {TextureWidth = 64, TextureHeight = 16, UPixelScale = 8, VPixelScale = 8}, 'more')",
    b"GUI.AddSpriteSheetItem('flat', 'three', {TextureWidth = 6.5, UPixelScale = 8, UPixelOffset = 0})",
    b"GUI.AddSpriteSheetItem('parts', 'one', {UOffset = 0.75}) GUI.AddSpriteSheetItem('parts', 'two', {UOffset = 0.75})",
    b"GUI.AddSpriteSheetItem('', 'two', {UOffset = 0.5})",
    # From another item, on no sheet of its own; from one that isn't there; with something changed.
    b"GUI.AddSpriteSheetItem('again', '', {InitFromSpriteSheetItemFrame0 = 'pixels'}) GUI.AddSpriteSheetItem('lost', '', {InitFromSpriteSheetItemFrame0 = 'nobody'})",
    b"GUI.AddSpriteSheetItem('wider', 'two', {InitFromSpriteSheetItemFrame0 = 'pixels', UPixelScale = 200})",
    # Further frames: past the end, then before it, which ends the list there; none.
    b"GUI.SetSpriteSheetItemFrameProperties('made', 3, {UOffset = 0.5}) GUI.SetSpriteSheetItemFrameProperties('none', 2, {UOffset = 0.5})",
    b"GUI.SetSpriteSheetItemFrameProperties('none', 1, {VPixelOffset = 51}) GUI.SetSpriteSheetItemFrameProperties('none', -1, {UOffset = 1})",
    b"GUI.SetSpriteSheetItemFrameProperties('nobody', 0, {}) GUI.SetSpriteSheetItemFrameProperties('flat', 0, {UOffset = 1}, 1)",
    # More than the table has places for, some in one place.
    b"for i = 1, 14 do GUI.AddSpriteSheetItem('item\\200' .. i, 'one', {UPixelOffset = i}) end",
    # Aliases: one made, changed, of itself, of nobody, with the name of an item on a sheet; then taken away, the first and the last too.
    b"GUI.SetSpriteSheetItemAlias('nick', 'pixels', true) GUI.SetSpriteSheetItemAlias('nack', 'made', false) GUI.SetSpriteSheetItemAlias('nick', 'made', true)",
    b"GUI.SetSpriteSheetItemAlias('gone', 'made', false) GUI.SetSpriteSheetItemAlias('gone', 'nobody', true) GUI.SetSpriteSheetItemAlias('nack', 'nack', true)",
    b"GUI.SetSpriteSheetItemAlias('points', 'made', false) GUI.SetSpriteSheetItemAlias('points', 'pixels', false)",
    b"GUI.DestroySpriteSheetItemAlias('again') GUI.DestroySpriteSheetItemAlias('lost', false) GUI.DestroySpriteSheetItemAlias('nobody') GUI.DestroySpriteSheetItemAlias('parts')",
    b"for i = 1, 14, 3 do GUI.SetSpriteSheetItemAlias('last' .. i, 'pixels', false) end for i = 1, 14, 6 do GUI.DestroySpriteSheetItemAlias('last' .. i) end",
    # A picture's size on a stage: from a sheet with a size and without; no such picture or stage; too few arguments and too many.
    b"for _, n in ipairs({'parts', 'made', 'none', 'nack', 'flat'}) do local p = GUI.GetSpriteSheetItemProps(n, 'here') print(n, p and p.ScaleX, p and p.ScaleY) end",
    b"print(select('#', GUI.GetSpriteSheetItemProps('nobody', 'here')), select('#', GUI.GetSpriteSheetItemProps('parts', 'there')))",
    b"print(GUI.GetSpriteSheetItemProps('parts'))",
    # Sheets taken away: one with a picture made from another sheet's, whose name stays; one that isn't there; the first, which
    # an alias points to; then a new one of that name.
    b"print(GUI.DestroySpriteSheet('two', false)) GUI.DestroySpriteSheet('nobody') GUI.DestroySpriteSheet('')",
    b"GUI.AddSpriteSheet('four', 32, 32) GUI.AddSpriteSheetItem('item\2003', 'four', {UOffset = 0.5}) GUI.DestroySpriteSheet('one')",
    b"GUI.DestroySpriteSheet('three', true, 1) GUI.AddSpriteSheet('two', 16, 16) GUI.AddSpriteSheetItem('made', 'two', {UOffset = 0.5})",
    b"print(GUI.AddSymbolTable(1, 'some')) GUI.AddSymbolTable(1, 'none') GUI.AddSymbolTable(3, 'some') GUI.AddSymbolGlyphTable(12, 'a', 'b', 'c')",
)


# What a script does with a blackboard that it knows as B; P says what a call gives back and how many.
BOARD_SCRIPTS = (
    # Each kind, a kind that is another, no kind, one too long; the first value of a section is its id, of a kind that no script sees.
    b"P(B.SetProp('S', 'f', 'f', 99.1)) B.SetProp('S', 'i', 'i', -3.7) B.SetProp('S', 'b', 'b', true) B.SetProp('S', 's', 's', 'text')",
    b"for _, n in ipairs({'f', 'i', 'b', 's', 'none', 'ID'}) do P(B.GetProp('S', n)) P(B.ExistsProp('S', n)) end",
    b"B.SetProp('S', 'f', 'i', 1) B.SetProp('S', 'i', 'f', 1) B.SetProp('S', 'b', 's', 'x') B.SetProp('S', 'ID', 'u', 1) B.SetProp('S', 'ID', 'i', 1)",
    b"B.SetProp('S', 'new', 'ff', 1) B.SetProp('S', 'new', '', 1) B.SetProp('S', 'new', 'x', 1) B.SetProp('S', 'new', 'n', 1)",
    b"for _, n in ipairs({'f', 'i', 'b', 's', 'new'}) do P(B.GetProp('S', n)) end",
    # Set again (up to 127 characters, past which the original overruns its stack: docs/fixes.md): numbers and texts for each other, a difference too small for a float, false.
    b"B.SetProp('S', 'f', 'f', '1.5') B.SetProp('S', 'i', 'i', '12') B.SetProp('S', 's', 's', 12) B.SetProp('S', 'b', 'b', false)",
    b"B.SetProp('S', 'small', 'f', 0) B.SetProp('S', 'small', 'f', 1e-7) P(B.GetProp('S', 'small')) B.SetProp('S', 'small', 'f', 2e-7)",
    b"for _, n in ipairs({'f', 'i', 'b', 's', 'small'}) do P(B.GetProp('S', n)) end",
    b"for _, n in ipairs({0, 1, 127}) do B.SetProp('S', 'long', 's', string.rep('y', n)) P(#B.GetProp('S', 'long')) end",
    # Arguments that are wrong: the section is there by then.
    b"B.SetProp('A', 'x', 'f', 'word')", b"B.SetProp('B', 'x', 'b')", b"B.SetProp('C', 'x', 'i', {})", b"B.SetProp('D', 'x', 's', true)",
    b"B.SetProp('E', 'x')", b"P(B.GetProp('E'))", b"P(B.GetProp('E', 'x', 1)) P(B.ExistsProp('E', 'x', 1)) P(B.ExistsProps('S', 1))",
    # Only two of the questions make the section.
    b"P(B.ExistsProps('F')) P(B.ExistsProps('S')) P(B.ExistsProp('G', 'x')) P(B.GetProp('H', 'x')) P(B.ExistsProps('G'))",
)
SECTIONS_ASKED = ("S", "A", "B", "C", "D", "E", "F", "G", "H")


def with_board(table, script):
    yield "file", "t.lc", b"local B = " + table + b" local function P(...) print(select('#', ...), ...) end " + script
    yield "run", "t.lua"


def board_commands(table, which):
    """One of the tables scripts know a blackboard by, and which of the game object's it is."""
    yield ("new",)
    for script in BOARD_SCRIPTS:
        yield from with_board(table, script)
        yield "board", which, *SECTIONS_ASKED
    if table != b"VolatileBlackboard":
        for script in (b"P(B.ResetWithExceptionList({'S', 'G', 'nobody'}))", b"B.ResetWithExceptionList({}, 1)", b"B.ResetWithExceptionList({'G', 'G'})"):
            yield from with_board(table, script)
            yield "board", which, *SECTIONS_ASKED
    yield from with_board(table, b"P(B.Reset())")
    yield "board", which, *SECTIONS_ASKED


def board_copies():
    """From the game now to the checkpoint and the last save, and sections taken out of each of the three."""
    shown = [("board", which, *SECTIONS_ASKED) for which in ("now", "checkpoint", "saved")]
    yield ("new",)
    yield from with_board(b"Blackboard", b"for _, s in ipairs({'S', 'A', 'B', 'C'}) do B.SetProp(s, s, 'i', 1) end P(B.CopyCurrentToCheckPointAndSaveData())")
    yield from shown
    for script in (b"P(B.DeleteSection('current', 'S')) B.DeleteSection('checkpoint', 'A') B.DeleteSection('savedata', 'B')",
                   b"B.DeleteSection('savedata', 'nobody') B.DeleteSection('current', 'C', 1)", b"B.CopyCurrentToCheckPointAndSaveData(1)"):
        yield from with_board(b"Blackboard", script)
        yield from shown


def hashed(name):
    return crc32(name.encode()) ^ 0xFFFFFFFF


def saved_file(*sections):
    """Each section with its id and one value that shows which file it is from."""
    named = [struct.pack("<IIcI", 2, hashed("ID"), b"u", hashed(name)) + struct.pack("<Ici", hashed(value), b"i", 5) for name, value in sections]
    return struct.pack("<I", len(named)) + b"".join(named)


def board_files():
    """A blackboard read from its files: with none there, its own, those of its packages, and only its own though it has packages. What was in it before is gone."""
    both = saved_file(("S", "whole"), ("A", "whole"))
    packages = b"Blackboard.AddPackage('Maps', {'S'}) Blackboard.AddPackage('common', {'A', 'B'}) "
    for table, which, own in (b"Blackboard", "saved", "game.bmssv"), (b"ProfileBlackboard", "profile", "pkprfl.bmssv"):
        for packed in (False, True) if which == "saved" else (False,):
            for there in ({}, {own: both}, {"maps.bmssv": saved_file(("S", "map"), ("C", "map"))}, {"common.bmssv": saved_file(("A", "common")), own: both},
                          {"maps.bmssv": saved_file(("S", "map")), "common.bmssv": saved_file(("A", "common"), ("S", "common")), own: both}, {own: saved_file()}):
                yield ("new",)
                yield "file", "t.lc", b"B = " + table + b" for _, s in ipairs({'S', 'D'}) do ProfileBlackboard.SetProp(s, s, 'i', 1) Blackboard.SetProp(s, s, 'i', 1) end"
                yield "run", "t.lua"
                yield from with_board(b"Blackboard", (packages if packed else b"") + b"B.CopyCurrentToCheckPointAndSaveData()")
                for path, data in there.items():
                    yield "file", path, data
                for script in b"local n = select('#', B.Load()) print(n)", b"print(B.Load() == B.Load, B.Load('x', 7))":
                    yield from with_board(table, script)
                    yield "board", which, *SECTIONS_ASKED


# The rules for blocks that weapons hit. Each is set before it is asked for: what they are at first is for the constructor of the blocks, which isn't there.
RULE_SCRIPTS = (
    b"for _, m in ipairs({'AnyWeapon', 'AnyWeaponButBeams', 'None', '', 'anyweapon', 7}) do print(Game.SetRevealTilesMode(m)) print(Game.GetRevealTilesMode()) end",
    b"Game.SetRevealTilesMode('AnyWeapon') Game.SetRevealTilesMode(true)", b"print(Game.GetRevealTilesMode()) Game.SetRevealTilesMode()", b"Game.SetRevealTilesMode('None', 1)",
    b"print(Game.GetRevealTilesMode(1))",
    b"for _, l in ipairs({true, false, true}) do print(Game.SetBreakableTileWeaponHitLocked(l)) print(Game.GetBreakableTileWeaponHitLocked()) end",
    b"Game.SetBreakableTileWeaponHitLocked(0)", b"print(Game.GetBreakableTileWeaponHitLocked()) Game.SetBreakableTileWeaponHitLocked()",
    b"print(Game.GetBreakableTileWeaponHitLocked(1))",
    # What pulls the drops. The same: each is set before it is asked for.
    b"for _, on in ipairs({true, false, true}) do print(Game.EnableDroppedItemsAttraction(on)) print(Game.IsDroppedItemsAttractionEnabled()) end",
    b"for _, n in ipairs({0, 7, 1200, 2.75, -3.5, 16777217}) do print(Game.SetDroppedItemAttractionRadius(n), Game.SetDroppedItemAttractionAcceleration(n + 1))"
    b" print(Game.GetDroppedItemAttractionRadius(), Game.GetDroppedItemAttractionAcceleration()) end",
    b"Game.SetDroppedItemAttractionRadius('5')", b"print(Game.GetDroppedItemAttractionRadius()) Game.SetDroppedItemAttractionAcceleration()",
    b"print(Game.GetDroppedItemAttractionAcceleration(1)) Game.EnableDroppedItemsAttraction(1)", b"print(Game.IsDroppedItemsAttractionEnabled(0))",
)


SHAPE_SCRIPTS = (
    # Whole numbers and others; two in one call, and the point 11 of the first with the name of the first of an eleventh.
    b"print(GUI.CreateShape({ID1 = 'box', X11 = 0, Y11 = 0, X12 = 1, Y12 = 0.25, X13 = 0.5, Y13 = -2, ID2 = 'line', X21 = 3, Y21 = 4, X22 = 5.5, Y22 = 6}))",
    b"local t = {ID1 = 'long'} for i = 1, 12 do t['X1' .. i] = i t['Y1' .. i] = -i end GUI.CreateShape(t)",
    # An X without its Y, no point, an ID that is a number, none, a point left out, a name again; a text for a number.
    b"GUI.CreateShape({ID1 = 'half', X11 = 1, Y11 = 1, X12 = 2}) GUI.CreateShape({ID1 = 'none', ID2 = 'after', X21 = 1, Y21 = 1}) GUI.CreateShape({ID1 = 7, X11 = 1, Y11 = 1})",
    b"GUI.CreateShape({ID2 = 'second', X21 = 1, Y21 = 1}) GUI.CreateShape({ID1 = 'gap', X11 = 1, Y11 = 1, X13 = 3, Y13 = 3}) GUI.CreateShape({ID1 = 'box', X11 = 9, Y11 = 9})",
    b"GUI.CreateShape({ID1 = 'first', X11 = 1, Y11 = 1, ID2 = 'bad', X21 = '1', Y21 = 1, ID3 = 'third', X31 = 1, Y31 = 1})",
)


def the_first_run():
    """Calls each native function that only returns, or gives one answer: those natives_*.cpp says do."""
    yield ("new",)
    for file in sorted((ROOT / "src/game/script").glob("natives_*.cpp")):
        for table, body in re.findall(r"std::vector<Native> k(\w+)Natives = {(.*?)\n};", file.read_text(), re.S):
            table = {"Gui": "GUI"}.get(table, table)
            for name in re.findall(r'{"(\w+)", 0x\w+, (?:does_nothing|answers_no|answers_yes)}', body):
                if name == "PrintEntitiesToUpdateInCutscene":   # walks a list of the game's, which isn't there
                    continue
                yield "file", "t.lc", f"print('{name}', select('#', {table}.{name}()), {table}.{name}())".encode()
                yield "run", "t.lua"
    # Screens made by their scripts: with a widget, nothing, a number, an error, no Create, no script; then the widget is gone.
    yield "object", "other", "CTargetDistanceCondition"
    yield "widget", "Widget", "other"
    yield "read", "t", 0, False
    yield "file", "t.lc", b"TestRead({fX = 1.5, sText = 'x', bOn = true})"
    yield "run", "t.lua"
    for screen, body in {"Good": "print(select('#', ...), n, t and t.fX, t and t.sText, t and t.bOn) return Widget, 2", "None": "", "Number": "return 5",
                         "Stops": "error('no')"}.items():
        yield "file", f"gui/scripts/{screen.lower()}.lc", f"print('{screen}') function {screen}.main() print('main') end function {screen}.Create(...) local n, t = ... {body} end".encode()
    yield "file", "gui/scripts/empty.lc", b"print('Empty')"
    for screen in ("Good", "Good", "None", "Number", "Stops", "Empty", "Missing"):
        yield "compose", "Top", screen, screen != "None"
    yield "compose", "", "Good", False
    yield "destroy", "other"
    yield "compose", "Top", "Good", False
    yield "file", "t.lc", b"Widget = nil"
    yield "run", "t.lua"
    # The longest text that slow motion's end can take.
    yield "file", "t.lc", b"function Game.Show(text) print(#text) end Game.CallbackOnEndSlomoWithParams('Game.Show', 's', string.rep('y', 255))"
    yield "run", "t.lua"
    yield ("slowend",)
    # One scenario given two sections.
    yield "file", "t.lc", b"for _, s in ipairs({'a', 'b', 'a'}) do Game.SetScenarioBlackboardSectionID('x', s) end"
    yield "run", "t.lua"
    yield ("kept",)
    # The default package: one that is there, and one without a name.
    for given in (b"Blackboard.AddPackage('common', {'PLAYER'}) Blackboard.SetDefaultPackage('common')", b"Blackboard.SetDefaultPackage('')"):
        yield ("new",)
        yield "file", "t.lc", given
        yield "run", "t.lua"
        yield ("packages",)

    for table, which in (b"Blackboard", "now"), (b"ProfileBlackboard", "profile"), (b"VolatileBlackboard", "volatile"):
        yield from board_commands(table, which)
    yield from board_copies()
    yield from board_files()

    # The menus' sheets, and pictures on them.
    yield ("new",)
    yield "file", "gui/symbols/some.uct", struct.pack("<2H", 0x41, 0x5A) + bytes(range(52))
    for given in SHEET_SCRIPTS:
        yield "file", "t.lc", given
        yield "run", "t.lua"
    yield ("sheets",)
    for given in RULE_SCRIPTS + SHAPE_SCRIPTS:
        yield "file", "t.lc", given
        yield "run", "t.lua"
    yield "file", "gui/scripts/some.lc", b"GUI.CreateShape({ID1 = 'loaded', X11 = 1, Y11 = 2})"
    yield "file", "t.lc", b"print(GUI.LoadShapes('some')) GUI.LoadShapes('nobody') print(some)"
    yield "run", "t.lua"
    yield ("shapes",)
    yield ("symbols",)


def a_run(rng):
    """The commands of one run. A call's value "t" is the last table TestRead read."""
    yield ("new",)
    for name in SCRIPTS:
        if rng.random() < 0.93:
            yield "file", f"dir/{name.lower()}.lc", a_module(rng, name).encode()
    if rng.random() < 0.8:
        yield "file", "dir/part.lc", rng.choice((b"print('part')", b"return 7", b"oops", b"print(...)"))
    names = {"obj": "CTargetDistanceCondition", "other": "CTargetDistanceCondition", "shake": "CCameraFX_CrossShake"}
    for name, kind in names.items():
        yield "object", name, kind
    for name in SCRIPTS[:rng.randrange(4)]:
        yield "load", f"dir/{name}.lua", name, True
    for number in range(rng.randrange(10, 60)):
        what, name = rng.randrange(100), rng.choice(SCRIPTS)
        if what < 7:
            yield "load", f"dir/{name}{rng.choice(('.lua', '.lua', '.lua', '.lc', ''))}", rng.choice((name, name, name, "Alias")), rng.random() < 0.8
        elif what < 11:
            yield "loadfile", rng.choice((f"dir/{name}.lua", f"dir/{name}.lua", f"{name}.lua", "nodot", "dir/.lua", "a.b/c", "")), rng.random() < 0.8
        elif what < 16:
            yield "unload", rng.choice((name, name, "Alias", "Nobody"))
        elif what < 17:
            yield ("unloadall",)
        elif what < 27:
            values = []
            for _ in range(rng.choice((0, 1, 1, 2, 3, 4))):
                letter = rng.choice("fibsvntt")
                values.append((letter, {"f": lambda: bits(rng.choice((0.0, 1.5, -2.25, 1e10, float("inf"), 1e-40))),
                                        "i": lambda: rng.choice((0, 1, -1, 16777217, -2147483648, 2147483647)),
                                        "b": lambda: rng.random() < 0.5, "s": lambda: rng.choice(("", "text", "12")),
                                        "v": lambda: tuple(bits(rng.choice((0.0, 1.0, -3.5))) for _ in range(3)),
                                        "n": lambda: None, "t": lambda: None}[letter]()))
            yield "call", rng.choice((f"{name}.Echo", f"{name}.Echo", f"{name}.{rng.choice(FUNCTIONS[1:])}", "nodot", "Nobody.x", "Alpha.a.b")), *values
        elif what < 35:
            yield "answer", f"{name}.{rng.choice(FUNCTIONS)}"
        elif what < 50:
            yield "update", bits(rng.choice((1 / 30, 1 / 30, 0.1, 0.05, 1.0, 0.0, float("nan")))), rng.random() < 0.25
        elif what < 55:
            yield ("slowend",)
        elif what < 57:
            if rng.random() < 0.5:
                yield "file", "t.lc", f"Game.DelSF('{name}.Later') Game.DelSFByID({number // 8})".encode()
                yield "run", "t.lua"
            yield ("clear",)
        elif what < 58 and names:
            name = rng.choice(sorted(names))
            del names[name]
            yield "destroy", name
        else:
            form, statement = a_statement(rng)
            if form:
                yield "read", *form
            yield "file", f"t{number}.lc", statement.encode()
            yield "run", f"t{number}.lua"
    yield ("presets",)
    yield ("kept",)
    yield ("packages",)


def main():
    rng = random.Random("script_calls")
    runs, commands, theirs, lines, kinds = 150, [], [], [], {}
    for number in range(runs):
        for command in a_run(rng) if number else the_first_run():
            out.clear()
            COMMANDS[command[0]](*command[1:])
            if command[0] not in ("file", "read"):
                show()
                kinds[command[0]] = kinds.get(command[0], 0) + 1
            lines.append(on_our_line(command))
            commands.append((number, command))
            theirs.append("".join(out).encode("latin-1"))
    program = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours, at = program.stdout, 0
    for (number, command), wanted in zip(commands, theirs):
        got = ours[at:at + len(wanted)]
        if got != wanted:
            got = ours[at:at + len(wanted) + 200].split(b"\n")
            wanted = wanted.split(b"\n")
            first = next(i for i in range(len(wanted)) if i >= len(got) or got[i] != wanted[i])
            before = [c for n, c in commands[:commands.index((number, command))] if n == number][-1:]
            raise SystemExit(f"run {number}, {command}, after {before}, line {first}:\n  the original: {wanted[first]}\n"
                             f"  ours:         {got[first] if first < len(got) else 'nothing'} (stopped with {program.returncode})")
        at += len(wanted)
    if program.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {program.returncode} and said {len(ours) - at} bytes more")
    print(f"{runs} runs, {sum(kinds.values())} commands answered as the original does ({', '.join(f'{n} {k}' for k, n in sorted(kinds.items()))})")


set_up()
START = keep()
if __name__ == "__main__":
    main()
