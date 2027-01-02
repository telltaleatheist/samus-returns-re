#!/usr/bin/env python3
"""The menus' manager and the scripts that make its widgets, ours against the original's: the start, widgets made, set, asked and
called by scripts, and then the whole tree of them.

    menu_scripts.py made-up    scripts made up here
    menu_scripts.py dump       the scripts of your own dump (MSR_DUMP): what the program starts with, and the main menu
    menu_scripts.py window     the window with a message that teaches the player something

The original runs in Unicorn with what script_calls.py sets up for it. Run by the test ledger (docs/testing.md)."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

from unicorn import arm_const as arm

import script_calls as sc
from script_calls import CALLED, SCRATCH, STATE, allocate, arg, call, out, put, signed, slot, string_of, text_at, text_in, uc, word

# To count instructions Unicorn stops at each of them, which takes the original three times as long. So it runs without: one that never returns
# ends at the ledger's limit. Then a hook is only heard once what Unicorn has made of the code before is dropped.
emu_start, hook_add = uc.emu_start, uc.hook_add


def hook_and_drop(*what, **how):
    hook = hook_add(*what, **how)
    uc.ctl_flush_tb()
    return hook


uc.emu_start, uc.hook_add = lambda begin, until, **_: emu_start(begin, until), hook_and_drop

# The dump's scripts need more than the test's memory has.
MORE = 0x1000000
uc.mem_map(sc.MEMORY + sc.MEMORY_SIZE, MORE)
sc.MEMORY_SIZE += MORE

ROOT = Path(__file__).resolve().parents[2]
MAIN_MENU = 0x623184
# The static initializers of the widgets' classes, base first: the common base, container, sprite, label, text. And of the menus' names.
WIDGETS, NAMES = (0x61755C, 0x65D270, 0x5EB1E0, 0x6A2E9C, 0x6A2888, MAIN_MENU), 0x603B8C
MENUS, TEXTS, DEVICES, QUEUE, CLOCK = 0x76F32C, 0x76F250, 0x76F300, 0x76F298, 0x76F368
GAME, HUSKS, CUTSCENES, SOUNDS = sc.GAME, sc.HUSKS, 0x76F320, 0x76F2C8
MODE = allocate(0x25C)
SIZES = [(400, 240), (320, 240), (400, 240), (400, 240), (320, 240)]   # of the scene's passes


def pass_size():
    width, height = SIZES[arg(3)]
    put(arg(1), width)
    put(arg(2), height)
    return 1


def names_font():
    texts = [text_at(word(arg(i))) for i in (1, 2, 3)]
    out.append(f"font {' '.join(texts)} {arg(4)} {arg(5) & 0xFF}\n")
    return 0


OUTSIDE = {**dict.fromkeys((0x175A28, 0x175B10, 0x150770, 0x15548C, 0x158FFC, 0x19B120), lambda: 0),   # layers and cameras
           0x122150: lambda: 0, 0x17AC0C: pass_size, 0x44C3A8: names_font, 0x44C79C: lambda: 0,
           # What the main menu and the entering of its mode call that isn't ported: docs/menus.md, "What the title still misses".
           **dict.fromkeys((0x4AC2A0, 0x19B240, 0x13CEE4, 0x39AEC4, 0x122E90, 0x51D388, 0x159934, 0x10D144, 0x11FB00, 0x11FCA4,
                            0x26E958, 0x26C724), lambda: 0),
           0x26FAA8: lambda: files_are_read(1) or 0}   # what it comes to without a file: docs/menus.md, "The three files' data"
for address, does in OUTSIDE.items():
    CALLED[address] = does
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def files_are_read(ready):
    uc.mem_write(MODE + 0x258, bytes([ready]))


def main_menu_at():
    return word(word(MODE + 0x5C) + 8)


# What the main menu's answers call that isn't ported, and what is told of what each is given: main_menu_input.cpp says the same.
def as_g(*registers):
    return " ".join(f"{struct.unpack('<f', struct.pack('<I', uc.reg_read(register)))[0]:g}" for register in registers)


def camera_told():
    file, at_end = text_at(word(word(arg(1)))), text_at(word(arg(3))) if word(arg(3)) else ""
    assert text_at(word(arg(2))) == "CameraINTRO" and as_g(arm.UC_ARM_REG_S0) == "0"
    return f"{file} {as_g(arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2)} {arg(4)} {arg(5)} {at_end}"


# What those calls would do to the music, the camera and the models: with what the original makes them, and ours says it would.
ENTITY, found = allocate(0x200), [""]
put(ENTITY + 0x15C, ENTITY)
PLAYING = allocate(8)   # what stands for a sound that plays on: the sound, and the number that who keeps it has too


def stops_sound():
    assert arg(1) == word(PLAYING)
    put(PLAYING, 0, 0)
    return ""


def sound_told(_):
    """Its file; and for one that plays over and over how loud it is, and that is given out as playing."""
    file = text_at(word(word(arg(3))))
    if not word(uc.reg_read(arm.UC_ARM_REG_SP)):
        return file
    put(PLAYING, 1, 7)
    put(arg(0), PLAYING, 7)
    return f"{file} {as_g(arm.UC_ARM_REG_S0)} over and over"


def finds_entity():
    found[0] = text_at(word(word(arg(1))))
    return ENTITY


NOTED = {0x4C1570: lambda: f"{arg(1)} {arg(2)} {arg(3)}", 0x4C5C04: camera_told, 0x1B5CB0: lambda: f"{text_at(word(arg(1)))} {arg(2)} {word(arg(3))} {as_g(arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1)}",
         0x1E1FF8: lambda: f"{found[0]} {text_at(word(word(arg(1))))}", 0x1B9B64: lambda: f"{found[0]} {arg(1)}",
         0x1B237C: stops_sound, 0x4D97A4: lambda: "", 0x1CFFCC: lambda: f"{arg(1)} {as_g(arm.UC_ARM_REG_S0)} {arg(2)}"}


def noted(address):
    def note():
        out.append(f"call {address:x} {NOTED[address]()}\n")
        return 0
    return note


for address, does in {0x1C5E0C: finds_entity, **{address: noted(address) for address in NOTED}}.items():
    CALLED[address] = does
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)

TOLD = {0x16C948: sound_told,
        0x1510D8: lambda menu: hushes_effects() or f"{arg(1)} {word(arg(2))}", 0x172CA4: lambda menu: f"{as_g(arm.UC_ARM_REG_S0)} {word(arg(1))}",
        **dict.fromkeys((0x4C20A0, 0x4C81B0, 0x4CC098,   # the help's text up and down, the text
                         0x4B2A9C, 0x4BF400), lambda menu: "")}   # of state 28


HUSHED = "the gallery"


def hushes_effects():
    """The gallery's images do that with 0x001CFFCC, as which it is told already."""
    return HUSHED if (arg(1), word(arg(2))) == (1, 1) else None


def told(address):
    def tell():
        said = TOLD[address](main_menu_at())
        if said != HUSHED:
            out.append(f"{'call' if address in (0x16C948, 0x172CA4) else 'not ported'} {address:x} {said}\n")
        return 0
    return tell


for address in TOLD:
    CALLED[address] = told(address)
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)

# A large button's record begins without its byte for the mark, which is then what the stack held: never 0 here, as for ours (docs/fixes.md).
uc.hook_add(sc.UC_HOOK_CODE, lambda *_: uc.mem_write(arg(0) + 0x68, b"\1"), begin=0x4C84B0, end=0x4C84B0)
# Nor does the menu's constructor set whether Play was pressed: 0 here, as for ours (docs/fixes.md).
uc.hook_add(sc.UC_HOOK_CODE, lambda *_: uc.mem_write(arg(0) + 0xF9C, b"\0"), begin=0x4E437C, end=0x4E437C)


TOUCH = allocate(0x20)


def set_up():
    for start in (NAMES, *WIDGETS):
        call(start)
    put(sc.CLASS_REGISTRY, call(0x1A5820, allocate(0x58)))
    call(0x11E3E0, word(sc.CLASS_REGISTRY))
    put(MENUS, call(0x111784, allocate(0xEE8)))
    put(TEXTS, call(0x149334, allocate(0x1044)))
    pad = allocate(0x20)
    put(DEVICES, allocate(0x20))
    put(word(DEVICES), pad, 0, 0, TOUCH)
    put(TOUCH, 0x6E6B58, *[0] * 7)
    put(pad, 0, 0xFE, 1, 0, 2, 0)   # any pad, A and B
    put(CLOCK, allocate(0x40))
    put(QUEUE, allocate(0x2010))
    put(MODE, *[0] * (0x25C // 4))
    put(HUSKS, allocate(0x98C))
    uc.mem_write(word(HUSKS), bytes(0x98C))
    put(word(HUSKS), 2)
    for at in CUTSCENES, SOUNDS:
        put(at, allocate(0xC48))
        uc.mem_write(word(at), bytes(0xC48))
    put(0x7090A0, 0x3F800000, 0x3F800000)   # a scale of 1, which another file's initializer sets
    for text in 0x288, 0x29C, 0x2B0, 0x2C8, 0x2E0:   # of the scenario that is asked for
        string_of("", word(GAME) + text)
    call(0x1B2D94, word(GAME) + 0x2C4, text_in(SCRATCH, b""))
    for at, name in NAMES_OF_A_START.items():
        call(0x1B2D94, at, text_in(SCRATCH, name))
    uc.mem_map(PLAYER_OF_SOUNDS, 0x3000)
    call(0x114D0C, word(GAME) + 0x628)   # the fourth board
    put(0x76F340, PLAYER_OF_SOUNDS)   # the sound player, of which only what is set down as a game starts is touched
    call(0x101000 | 1, 1)   # srand, as the C library does at the start
    credits = allocate(0x16C)   # the one mode that is looked for
    string_of("CREDITS", credits + 4)
    string_of("MAINMENU", MODE + 4)
    for file in range(3):
        call(0x13389C, MODE + 0x60 + 0xA4 * file)
    first, last = allocate(8), allocate(8)
    put(first, credits, last)
    put(last, MODE, 0)
    put(word(GAME) + 0x26C, 2, first, last)
    sc.START = sc.keep()


def start():
    call(0x111428, word(MENUS))


def delete(path):
    root = word(word(MENUS) + 0x1C)
    call(0x18C774, word(MENUS), call(0x4F0458, root, string_of(path)))


def language(number):
    out.append(f"language {text_at(call(0x2F3EAC, number))}\n")


def name_of(widget):
    return text_at(word(word(widget + 0xD0))) if widget else "none"


def name_id(name):
    return call(0x1B2D94, allocate(4), text_in(SCRATCH, name.encode()))


def root():
    return word(word(MENUS) + 0x1C)


def sprite(name, picture):
    made = call(0x1AE520, word(MENUS), name_id(name), string_of(picture))
    out.append(f"sprite {name_of(made)}\n")
    if made:
        call(0x1B11F4, root(), made)


def container(name):
    made = call(0x6ACBD4, word(MENUS), name_id(name), 0)
    out.append(f"container {name_of(made)}\n")
    call(0x1B11F4, root(), made)


def find(name):
    found = call(0x4F1108, root(), name_id(name))
    of = [found if found and call(0x1EB828, found, kind) & 0xFF else 0 for kind in (0x79C40C, call(0x18E528), 0x79C498)]
    out.append(f"find {' '.join(map(name_of, of))}\n")


def main_menu(previous):
    call(0x2AE68C, MODE, string_of(previous))
    menu = word(word(MODE + 0x5C) + 8)
    out.append(f"main {signed(word(menu + 0x134))} {int(bool(word(word(MENUS) + 0x270)))}\n")


# What the main menu keeps for its steps, in the order of our class: words, then bytes. And the parts that the title changes.
STEP_WORDS = (0x134, 0x138, 0x13C, 0x140, 0x148, 0x14C, 0x150, 0xF50, 0xF54, *range(0xF5C, 0xF80, 4), *range(0xF84, 0xF94, 4), 0xFA0, 0xFA4, 0xFA8, 0xFBC,
              0xFC4, 0xFC8, 0x1310)
STEP_BYTES = (0x144, 0x145, 0x146, 0x155, 0x157, 0x158, 0x159, 0xF58, 0xF80, 0xF9C, 0xF9D, 0xFAC, 0xFAD, 0xFAE, 0xFB8, 0xFB9, 0xFBA, 0xFC0, 0xFC1, 0xFC2)
CHANGED_PARTS = (0x65C, 0x664, 0x894, 0x89C, 0x8A0, 0xD5C)


def enter_mode(previous, after_credits):
    """The mode MAINMENU is entered (0x002AF0B4), coming from the mode of that name."""
    game, husks = word(GAME), word(HUSKS)
    uc.mem_write(word(word(game + 0x270)) + 0xDD, bytes([after_credits]))
    for husk in range(2):
        uc.mem_write(husks + 4 + 0x40 * husk + 0x3C, b"\1")
    call(0x2AF0B4, MODE, string_of(previous, SCRATCH + 0x40))
    texts = [text_at(word(game + o)) for o in (0x288, 0x29C, 0x2B0)] + [text_at(word(word(game + 0x2C4)))] + [text_at(word(game + o)) for o in (0x2C8, 0x2E0)]
    flags = [uc.mem_read(game + o, 1)[0] for o in (0x284, 0x2DC, 0x2DD, 0x2DE, 0x2F4, 0x2F5)]
    out.append(f"request {flags} {texts}\n")
    out.append(f"fade {uc.mem_read(game + 0x761, 1)[0]}" + "".join(f" {word(game + 0x75C + o):08x}" for o in range(8, 0x24, 4)) + "\n")
    out.append(f"mode {' '.join(f'{word(MODE + o):x}' for o in (0x24C, 0x250, 0x254))} {uc.mem_read(MODE + 0x258, 1)[0]}"
               f" husks {[uc.mem_read(husks + 4 + 0x40 * i + 0x3C, 1)[0] for i in range(2)]}\n")


def leave_mode(following, after_credits):
    """The mode MAINMENU is left (0x002AF43C) for the mode of that name. What it unloads of the level (0x0010D144) isn't run."""
    game = word(GAME)
    uc.mem_write(word(word(game + 0x270)) + 0xDD, bytes([after_credits]))
    put(game + 0x310, 0)
    call(0x2AF43C, MODE, string_of(following, SCRATCH + 0x40))
    menu, stage = word(MODE + 0x5C), word(word(MENUS)) + 4 * 0x3C
    out.append(f"left {int(bool(menu and word(menu + 8)))} {word(game + 0x310)} {uc.mem_read(stage + 8, 1)[0]}\n")


def name_scene():
    """The last of the five stages is called "Scene" from here on: the mode puts one of that name on and off, and none of the five has it."""
    put(word(word(MENUS) + 4) + 4 * 4, word(name_id("Scene")))


PLAYER_OF_SOUNDS, NAMES_OF_A_START = 0x05000000, {0x70839C: b"GAME", 0x70513C: b"CreatedBuildVersionNumber", 0x708B14: b"profile0", 0x708B18: b"profile1", 0x708B1C: b"profile2"}
# The game object's boards that the start of a game empties and fills: the profile's, the game now, the checkpoint, the last save, and a fourth.
BEGUN_BOARDS = 0x428, 0x4A8, 0x528, 0x5A8, 0x628


def fill_boards_and_mode(which):
    """Something in each board, a time played, and the mode the game is in: none, the title or INGAME."""
    game = word(GAME)
    uc.mem_write(game + 0x4A8 + 0x7C, b"\0")   # not locked
    for i, board in enumerate(BEGUN_BOARDS):
        section, value = allocate(4), allocate(4)
        put(section, word(word(name_id("OLD")) + 0x10))
        put(value, i)
        call(0x1DB444, game + board, section, name_id("Left"), value)
    put(game + 0x3B0, 0x41400000)
    in_game = allocate(0x20)
    string_of("INGAME", in_game + 4)
    string_of("before", game + 0x414)
    string_of("", game + 0x2FC)
    put(game + 0x280, (0, MODE, in_game)[which])
    for asked in 0x2F8, 0x284:
        uc.mem_write(game + asked, b"\0")


def show_game():
    game = word(GAME)
    texts = [text_at(word(game + o)) for o in (0x288, 0x29C, 0x2B0)] + [text_at(word(word(game + 0x2C4)))] + [text_at(word(game + o)) for o in (0x2C8, 0x2E0)]
    flags = [uc.mem_read(game + o, 1)[0] for o in (0x284, 0x2DC, 0x2DD, 0x2DE, 0x2F4, 0x2F5)]
    out.append(f"mode {uc.mem_read(game + 0x2F8, 1)[0]} '{text_at(word(game + 0x2FC))}' request {flags} {texts}\n")
    out.append(f"profile {text_at(word(game + 0x414))} played {word(game + 0x3B0):08x}\n")
    show_boards(len(BEGUN_BOARDS))


def show_boards(count):
    for i, board in enumerate(BEGUN_BOARDS[:count]):
        for name in "OLD", "GAME", "SETTINGS":
            at = allocate(4)
            put(at, word(word(name_id(name)) + 0x10))
            if not call(0x143368, word(GAME) + board, at):
                continue
            section = call(0x1C5428, word(GAME) + board, at)
            entries = [struct.unpack("<IIB", uc.mem_read(word(section + 4) + 12 * n, 9)) for n in range(word(section + 8))]
            values = bytes(uc.mem_read(word(section + 0x48), word(section + 0x4C)))
            out.append(f"board {i} {name} {uc.mem_read(section + 0x58, 1)[0]}" + "".join(f" {id:08x}{chr(kind)}" for id, _, kind in entries) + f" {values.hex()}\n")


saves_profile = [False]


def writes_profile(*_):
    """The profile's file is to be written (0x0026C330 with 0). With 1 it is the end of a game, which is another test's."""
    if arg(1):
        return
    saves_profile[0] = True
    uc.reg_write(sc.R[0], word(GAME) + BEGUN_BOARDS[0])
    uc.reg_write(sc.PC, 0x1A4704)   # once it is written its board has no changes


uc.hook_add(sc.UC_HOOK_CODE, writes_profile, begin=0x26C330, end=0x26C330)
# The options of a file have the menu wait until it is (+0x155). Here it is at once, as in ours.
uc.hook_add(sc.UC_HOOK_CODE, lambda *_: uc.mem_write(main_menu_at() + 0x155, bytes(1)), begin=0x4AF344, end=0x4AF344)


def profile(number):
    """A file's profile is read, with nothing in it."""
    call(0x1433CC, word(GAME) + BEGUN_BOARDS[0])
    string_of(f"profile{number}", word(GAME) + 0x414)
    saves_profile[0] = False


def profile_shown():
    """What is in it now, and whether it was asked to be written since it was read or last shown."""
    out.append(f"written {int(saves_profile[0])}\n")
    saves_profile[0] = False
    show_boards(1)


def sheets(*prefixes):
    """Which of the gallery's sheets with each of these beginnings are there (0x0044A244)."""
    there = [f"{prefix}{i:03d}" for prefix in prefixes for i in range(40) if call(0x44A244, word(MENUS), string_of(f"gui/textures/{prefix}{i:03d}.bctex"))]
    out.append(" ".join(["sheets", *there]) + "\n")


def message(number, for_ways, gift):
    """The message in the middle: which one, whether it was asked for at the ways to play, and what the amiibo gave."""
    put(main_menu_at() + 0xFA0, number)
    uc.mem_write(main_menu_at() + 0xFAD, bytes([for_ways]))
    put(main_menu_at() + 0xFA8, gift)


def popped():
    """What the message in the middle shows and hides, and its button."""
    menu = main_menu_at()
    for o in 0x160, 0x2B0, 0x65C, 0x894, 0x898, 0x820, 0x824, 0x89C, 0xEA8, 0xEAC:
        show_part(word(word(menu + o) + 8))
    out.append(f"says {swapped(wide(word(word(menu + 0xEAC) + 8) + 0x108))}\n")
    out.append(f"button {word(menu + 0xEB0 + 0xC) & 0xFFFF:x} " + " ".join(f"{word(menu + 0xEB0 + 0x10 + 4 * i):08x}" for i in range(25)) + "\n")


def looked(number, flags, pictures):
    """Whether the amiibo's three parts of the gallery were seen, and which of the pictures at the credits' end, a bit each."""
    uc.mem_write(MODE + 0x60 + 0xA4 * number + 0x70, bytes(int(flag) for flag in flags))
    put(MODE + 0x60 + 0xA4 * number + 0xA0, pictures)


def last_pictures(*numbers):
    """Which of those each file's credits ended with; and nothing is asked of the credits."""
    put(MODE + 0x24C, *(number & 0xFFFFFFFF for number in numbers))
    credits = word(word(word(GAME) + 0x270))
    for o in 0xDD, 0xDE, 0xEE, 0xEF, 0xF8:
        uc.mem_write(credits + o, bytes(1))
    uc.mem_write(word(GAME) + 0x2F8, bytes(1))
    string_of("", word(GAME) + 0x2FC)


def to_credits():
    game = word(GAME)
    credits = word(word(game + 0x270))
    flags = " ".join(str(uc.mem_read(credits + o, 1)[0]) for o in (0xDD, 0xDE, 0xF8))
    out.append(f"mode {uc.mem_read(game + 0x2F8, 1)[0]} '{text_at(word(game + 0x2FC))}' credits {flags} {word(credits + 0xEC) >> 16:x}"
               f" last {' '.join(str(signed(word(MODE + o))) for o in (0x24C, 0x250, 0x254))}\n")


def played(number, tutorial):
    uc.mem_write(MODE + 0x60 + 0xA4 * number + 0x9E, bytes([tutorial]))


TANKS = [f"ITEM_RESERVE_TANK_{tank}_{what}" for tank in ("LIFE", "SPECIAL_ENERGY", "MISSILE") for what in ("ACTIVE", "FULL")]


def file_is_read(number, first_tank):
    """The game's boards as 0x0026C11C leaves them for a file with a game: all empty but the profile's and the last save. The reserve tanks from that one on are there.
    Then what 0x0026C11C has the end of the reading call (+0x3BC), from 0x00116CB0 at 0x004A9964: 0x0026FFB4, which makes the last save the game now."""
    game = word(GAME)

    def has(board, section, name, function, value):
        at, value_at = allocate(4), allocate(4)
        put(at, word(word(name_id(section)) + 0x10))
        put(value_at, value)
        call(function, game + board, at, name_id(name), value_at)
        uc.mem_write(call(0x1C5428, game + board, at) + 0x58, b"\0")   # not changed since
    for board in BEGUN_BOARDS:
        call(0x1433CC, game + board)
    string_of(f"profile{number}", game + 0x414)
    has(0x428, "GAME", "Won", 0x1DB444, 5)
    has(0x428, "SETTINGS", "Difficulty", 0x1DB444, 1)
    for tank in TANKS[first_tank:]:
        has(0x428, "SETTINGS", tank, 0x1DB19C, 1)
    has(0x5A8, "GAME", "Left", 0x1DB444, 7)
    request, packages = allocate(0x40), allocate(0x80)
    put(request + 0x24, 0)                                         # it went well
    put(request + 0x34, packages)
    put(packages + 0x68, 2)                                        # the settings and the save
    put(packages + 0x7C, 0)
    call(0x26FFB4, game, request)


def game_begins(number, difficulty, mode, over=0, first_tank=0):
    """State 34 is entered (0x004A94C0), for a file without a game that Play was pressed on, or for one that is started `over`."""
    menu, file = main_menu_at(), MODE + 0x60 + 0xA4 * number
    put(file + 0x7C, difficulty)
    uc.mem_write(file + 0x54, b"\0")
    put(word(menu + 0xFE4) + 0x158 * number + 0x154, file)
    put(menu + 0xF50, word(menu + 0xFE4) + 0x158 * number)
    uc.mem_write(menu + 0xF9C, bytes([not over]))
    fill_boards_and_mode(mode)
    if over:
        file_is_read(number, first_tank)
    call(0x4A94C0, menu)
    show_game()


def game_script(mode):
    fill_boards_and_mode(mode)
    sc.run("t.lua")
    show_game()


def root_on():
    call(0x1AF714, root(), 1)


def root_off():
    """Nothing is put into the scene from here on: neither side has textures. A widget's own values are as they would be."""
    call(0x1AF714, root(), 0)


def menu_steps(count, seconds, animates):
    """Steps of the main menu alone, not of its parts, each with all it keeps. animates: the models behind it are to move at once."""
    menu = word(word(MODE + 0x5C) + 8)
    for _ in range(count):
        if animates:
            put(menu + 0x1310, 0)
        call(word(word(menu) + 0x28), menu, floats=struct.unpack("<I", struct.pack("<f", seconds)))
        out.append(f"step {kept(menu)} '{text_at(word(word(menu + 0xFFC))) if animates else ''}'\n")


def kept(menu):
    def value(at):   # the two that are chosen by their number from 1, 0 for none
        first, size = {0xF50: (word(menu + 0xFE4), 0x158), 0xF64: (menu + 0x670, 0x6C)}.get(at, (0, 1))
        return (word(menu + at) - first) // size + 1 if first and word(menu + at) else word(menu + at)
    said = " ".join(f"{value(o):x}" for o in STEP_WORDS) + " " + "".join(str(uc.mem_read(menu + o, 1)[0]) for o in STEP_BYTES)
    for o in CHANGED_PARTS:
        part = word(word(menu + o) + 8)
        said += f" {word(part + 0x58):08x}/{word(part + 0x7C):08x}/{uc.mem_read(part + 0x84, 1)[0]}"
    return said


def look():
    out.append(f"menu {kept(main_menu_at())}\n")


def begin():
    call(0x4A92A0, main_menu_at())


def go(state, a145, at_once):
    call(0x4E40A0, main_menu_at(), state, a145, at_once)


ANSWERED = allocate(0x18)   # the event for each


def answer(function, state, changes, leaves, kept_input, big=-1, slot=-1, there=15, copied=0, m158=0, is_on=0, files=0, touched=-1):
    """The main menu answers a button or a touch by that function of its, or ends a change (0x4C8994), in a state it is put in: with the
    large button and the file that are chosen, the large buttons that are `there`, one bit each, the number of the file that is
    copied, whether the buttons to copy and to erase are on, the files that are there, one bit each, and the one touched."""
    menu = main_menu_at()
    put(menu + 0x138, state)
    uc.mem_write(menu + 0x144, bytes([changes]))
    uc.mem_write(menu + 0x146, bytes([leaves]))
    put(menu + 0x14C, 0, kept_input)
    uc.mem_write(menu + 0x154, bytes([copied]))
    uc.mem_write(menu + 0x158, bytes([m158]))
    put(menu + 0xF64, menu + 0x670 + 0x6C * big if big >= 0 else 0)
    put(menu + 0xF50, word(menu + 0xFE4) + 0x158 * slot if slot >= 0 else 0)
    for i in range(4):
        uc.mem_write(word(menu + 0x670 + 0x6C * i) + 0x84, bytes([there >> i & 1]))
    for o in 0x3EC, 0x484:
        uc.mem_write(menu + o + 0xC, bytes([is_on]))
    slots = word(menu + 0xFE4)
    for i in range(3):
        put(slots + 0x158 * i + 0x154, MODE + 0x60 + 0xA4 * i)
        uc.mem_write(MODE + 0x60 + 0xA4 * i + 0x54, bytes([files >> i & 1]))
    event = ANSWERED if touched < 0 else make_event(word(slots + 0x158 * touched + 4), 0)
    if touched < 0:
        put(event, 0, 0, 0, 0, 2, 0)
    call(function, menu, event)
    out.append(f"answered {uc.mem_read(event + 0xE, 1)[0]} {kept(menu)}\n")
    for o in 0x174, 0x20C, 0x3EC, 0x484:
        out.append(f"button {word(menu + o + 0xC) & 0xFFFF:x} " + " ".join(f"{word(menu + o + 0x10 + 4 * i):08x}" for i in range(25)) + "\n")


# Where the main menu keeps its parts, in the order of our class; its buttons, of which 0xD78 on are the gallery's and the message's.
PARTS = (*range(0x15C, 0x174, 4), 0x2A4, 0x2A8, 0x2AC, 0x2B0, 0x3E4, 0x3E8, *range(0x51C, 0x52C, 4), *range(0x65C, 0x670, 4), *range(0x820, 0x8B4, 4),
         *range(0x8B4, 0x968, 4), *range(0xD58, 0xD78, 4), 0xEA8, 0xEAC, 0xF48)
TITLE_STEPS = 20   # from the start until the title has come
BUTTONS, BIG_BUTTONS = (0x174, 0x20C, 0x2B4, 0x34C, 0x3EC, 0x484, 0x52C, 0x5C4, 0xD78, 0xE10, 0xEB0), range(0x670, 0x820, 0x6C)


def handlers(widget, menu):
    """A widget's handlers of each kind, the newest first: its kind, its phases, whether it has a condition, and what it calls."""
    text, kind_at = "", allocate(4)
    for kind in range(41):
        put(kind_at, kind)
        of_kind = call(0x1E3B1C, widget + 0x88, kind_at, 0)
        node = word(of_kind + 8) if of_kind else 0
        while node:
            handler, phases, condition = (word(word(node) + o) for o in (0, 4, 8))
            of_menu = word(handler) == 0x6E5518 and word(handler + 0xC) == menu
            text += f" {kind} {phases} {int(condition != 0)} {f'{word(handler + 4):x}' if of_menu else 'other'}"
            node = word(node + 4)
    return text


def number_of_file(slot_at):
    return (word(slot_at + 0x154) - MODE - 0x60) // 0xA4 + 1 if word(slot_at + 0x154) else 0


def record(number, flags, *numbers):
    """What one of the three files holds: its flags in the order of RECORD_FLAGS, five numbers as their bits, and the difficulty."""
    at = MODE + 0x60 + 0xA4 * number
    for o, flag in zip(RECORD_FLAGS, flags):
        uc.mem_write(at + o, bytes([int(flag)]))
    for o, value in zip((0x58, 0x5C, 0x60, 0x64, 0x98), numbers):
        put(at + o, int(value, 16))
    put(at + 0x7C, numbers[5])


# The file screen's own: the four lower buttons in use, and the parts that it moves or colors.
SCREEN_BUTTONS = 0x2B4, 0x34C, 0x3EC, 0x484
SCREEN_PARTS = 0x160, 0x2B0, 0x65C, 0x66C, 0xD5C, 0x16C, 0x170, 0x820, 0x824, 0x898


def screen(state, before, next_state, changes, leaves, a145, wait, change_seconds, chosen, seconds, flag, alpha, width, fading, on, pressed, left, target=None):
    """Has the main menu be on its way between states, or in one, with a file chosen, its lines as they last were, the others' share of
    their old look, and the lower buttons on their way for so long. The old colors of it all are made up. `target`: the file to copy onto."""
    menu, bits = main_menu_at(), lambda *numbers: struct.unpack(f"<{len(numbers)}I", struct.pack(f"<{len(numbers)}f", *numbers))
    put(menu + 0x138, state, before, next_state)
    uc.mem_write(menu + 0x144, bytes([changes, a145, leaves]))
    put(menu + 0x148, *bits(change_seconds), wait, 0)
    if target is not None:
        uc.mem_write(menu + 0x154, bytes([target]))
    slots = word(menu + 0xFE4)
    put(menu + 0xF50, slots + 0x158 * chosen if chosen >= 0 else 0, *bits(seconds))
    uc.mem_write(menu + 0xF58, bytes([flag]))
    put(menu + 0xF5C, *bits(alpha, width))
    for i in range(3):
        put(slots + 0x158 * i + 8, *bits(fading, *(0.0625 * (n + i) for n in range(16))))
    for i, o in enumerate(SCREEN_BUTTONS):
        uc.mem_write(menu + o + 0xC, bytes([on, pressed]))
        put(menu + o + 0x10, *bits(left, *(0.03125 * (n + i) for n in range(24))))


def plain(first=14, *but):
    """Every state from that one on, `but` those, is entered, stepped, changed and left as by the common functions, so that what comes before or after the file screen is that alone."""
    states = word(main_menu_at() + 0xFCC)
    for state in range(first, 50):
        if state not in but:
            put(states + 0x58 * state, 0x4AC264, 0, 0x4A8F64, 0, 0x4AD018, 0, 0x4C76E0, 0, 0x4C8990, 0)


def corners(width):
    """The upper screen's corners for a title that is so wide."""
    def answers(*_):
        uc.reg_write(arm.UC_ARM_REG_S0, struct.unpack("<I", struct.pack("<f", width))[0])
        uc.reg_write(sc.PC, uc.reg_read(sc.LR))
    hook = uc.hook_add(sc.UC_HOOK_CODE, answers, begin=0x5033BC, end=0x5033BC)
    call(0x4E1D30, main_menu_at(), word(word(main_menu_at() + 0x168) + 8))
    uc.hook_del(hook)


def lines(state, big, slot, around_big, with_icon, seconds, flag):
    """The two lines around a large button, or around a file that is given or chosen, in that state and so long before they are there."""
    menu, bits = main_menu_at(), lambda *numbers: struct.unpack(f"<{len(numbers)}I", struct.pack(f"<{len(numbers)}f", *numbers))
    put(menu + 0x138, state)
    put(menu + 0xF64, menu + 0x670 + 0x6C * big if big >= 0 else 0)
    put(menu + 0xF54, *bits(seconds))
    uc.mem_write(menu + 0xF58, bytes([flag]))
    call(0x4DA958, menu, around_big, with_icon, word(menu + 0xFE4) + 0x158 * slot if slot >= 0 else 0)


def show_part(part):
    look = struct.unpack("<15IB", uc.mem_read(part + 0x48, 0x3D))   # all at once: 450,000 times
    out.append(f"{name_of(part)} {look[15]} {look[0]} {look[1]} " + " ".join(f"{look[i]:08x}" for i in (2, 3, 5, 6, 10, 11, 12, 13)) + "\n")


def shown():
    """What the file screen moves and colors."""
    menu = main_menu_at()
    slots = word(menu + 0xFE4)

    for o in SCREEN_PARTS:
        show_part(word(word(menu + o) + 8))
    for at in SCREEN_BUTTONS:
        out.append(f"button {word(menu + at + 0xC) & 0xFFFF:x} " + " ".join(f"{x:08x}" for x in struct.unpack("<25I", uc.mem_read(menu + at + 0x10, 100))) + "\n")
        for i in range(3):
            if word(menu + at + 4 * i):
                show_part(word(menu + at + 4 * i))
    for at in range(slots, slots + 0x158 * 3, 0x158):
        out.append(f"slot {word(at + 8):08x} '{text_at(word(word(at + 4) + 0x140))}'\n")
        for part in (word(at), word(at + 4), *(word(word(at + o) + 8) for o in range(0xF8, 0x154, 4))):
            show_part(part)


def press(function):
    """A button or a touch, by that function of the menu's, with all as it is."""
    menu = main_menu_at()
    event = make_event(menu, 0)
    call(function, menu, event)
    out.append(f"answered {uc.mem_read(event + 0xE, 1)[0]} {kept(menu)}\n")


def gallery():
    """The gallery's part of both screens."""
    menu = main_menu_at()
    at = lambda o: word(word(menu + o) + 8)
    for o in 0x8CC, 0xD6C:
        tree(at(o))
    for o in 0x894, 0xD5C:
        show_part(at(o))
    for o in 0x2B4, 0xD78, 0xE10:
        out.append(f"button {word(menu + o + 0xC) & 0xFFFF:x} " + " ".join(f"{word(menu + o + 0x10 + 4 * i):08x}" for i in range(25)) + "\n")
    out.append("eyes " + " ".join(str(word(at(o) + 0x134)) for o in range(0x8B4, 0x8CC, 4)) + "\n")


STORY_PARTS = 0x160, 0x2B0, 0x65C, 0x894, 0x89C, 0x8A0, 0x8A4, 0x8A8, 0x8AC, 0x8B0, 0x8B4, 0x8B8, 0x8BC, 0x8CC, 0x8D8, 0xD5C


def letters(count):
    """The story's page has so many: the test's texts have no font, so they are laid out without any."""
    put(word(word(main_menu_at() + 0x8A8) + 8) + 0x190, count)


def story():
    """What the story's screen shows, with its page's letters and which eye sees each part of the picture."""
    menu = main_menu_at()
    at = lambda o: word(word(menu + o) + 8)
    for o in STORY_PARTS:
        show_part(at(o))
    out.append(f"letters {signed(word(at(0x8A8) + 0x194))} of {word(at(0x8A8) + 0x190)}, eyes " + " ".join(str(word(at(o) + 0x134)) for o in (0x8B4, 0x8B8, 0x8BC)) + "\n")


def to_big(state, chosen, number, at_once, accepted, down, seconds, flag, fading, there, marked):
    """Another large button is chosen, or accepted, in that state: its lines and colors so far on their way, the old colors made up,
    the buttons that are `there` and those that have their mark, one bit each."""
    menu, bits = main_menu_at(), lambda *numbers: struct.unpack(f"<{len(numbers)}I", struct.pack(f"<{len(numbers)}f", *numbers))
    put(menu + 0x138, state)
    for i in range(4):
        at = menu + 0x670 + 0x6C * i
        put(at + 0x14, *bits(fading, *(0.0625 * (n + i) for n in range(8))))
        for part, on in (word(at), there >> i & 1), (word(at + 4), marked >> i & 1):
            if part:
                uc.mem_write(part + 0x84, bytes([on]))
    put(menu + 0xF64, menu + 0x670 + 0x6C * chosen if chosen >= 0 else 0)
    put(menu + 0xF54, *bits(seconds))
    uc.mem_write(menu + 0xF58, bytes([flag]))
    call(0x4C41B8, menu, menu + 0x670 + 0x6C * number, at_once, accepted, down)


def step_big(seconds):
    for i in range(4):
        call(0x4D74F4, main_menu_at(), main_menu_at() + 0x670 + 0x6C * i, floats=struct.unpack("<I", struct.pack("<f", seconds)))


def big_shown():
    """What the screens with large buttons move and color."""
    menu = main_menu_at()
    for o in 0x668, 0x66C, 0x820, 0x824, 0x828, 0x82C, 0x87C, 0x888, 0x88C, 0x898:
        show_part(word(word(menu + o) + 8))
    for at in (menu + o for o in BIG_BUTTONS):
        out.append("big " + " ".join(f"{word(at + o):08x}" for o in range(0x14, 0x38, 4)) + f" '{text_at(word(word(at) + 0x140))}'\n")
        for i in range(3):
            if word(at + 4 * i):
                show_part(word(at + 4 * i))


RECORD_FLAGS = (0x54, 0x68, 0x6D, 0x6E, 0x6F, *range(0x73, 0x79))


SEEN_FLAGS = 0x69, 0x6A, 0x6B, 0x6C, 0x9C, 0x9D


def seen(number, flags, won, looked_at, told):
    """What one of the three files has won and looked at: its flags in the order of SEEN_FLAGS and the gallery's eleven images twice, a
    digit each; and whether the message about them was shown."""
    at = MODE + 0x60 + 0xA4 * number
    for o, flag in zip(SEEN_FLAGS, flags):
        uc.mem_write(at + o, bytes([int(flag)]))
    uc.mem_write(at + 0x80, bytes(int(x) for x in won + looked_at))
    uc.mem_write(main_menu_at() + 0x157, bytes([told]))


def reads_profile(*_):
    """The chosen file's profile (0x0026C11C) is there at once, as in ours: the change needn't wait for it."""
    uc.reg_write(sc.R[0], 0)
    uc.reg_write(sc.PC, uc.reg_read(sc.LR))


uc.hook_add(sc.UC_HOOK_CODE, reads_profile, begin=0x26C11C, end=0x26C11C)
uc.hook_add(sc.UC_HOOK_CODE, lambda *_: uc.mem_write(main_menu_at() + 0x155, b"\0"), begin=0x4CE6B4, end=0x4CE6B4)


def erases_file(*_):
    """A file is erased (0x0026D2C4) at once, as in ours: the mode is told of it (0x00133B64), and the change needn't wait."""
    name = uc.reg_read(sc.R[1])
    for register, value in zip(sc.R, (MODE, 0, name)):
        uc.reg_write(register, value)
    uc.reg_write(sc.PC, 0x133B64)


uc.hook_add(sc.UC_HOOK_CODE, erases_file, begin=0x26D2C4, end=0x26D2C4)


def copies_file(*_):
    """The same for a copy (0x0026BF10): the mode is told of it (0x002ADF10), by the files' own names, which the made-up ones don't have in their values."""
    menu = main_menu_at()
    names = [word(at) for at in (0x708B14, 0x708B18, 0x708B1C)]
    source, target = (word(menu + 0xF50) - word(menu + 0xFE4)) // 0x158, uc.mem_read(menu + 0x154, 1)[0]
    for register, value in zip(sc.R, (MODE, names[source], names[target])):
        uc.reg_write(register, value)
    uc.reg_write(sc.PC, 0x2ADF10)


uc.hook_add(sc.UC_HOOK_CODE, copies_file, begin=0x26BF10, end=0x26BF10)


def opened():
    """What the screen of a file with a game shows besides: its large button's data, the marks, the message, and what comes for the game."""
    menu = main_menu_at()
    out.append(f"opened {uc.mem_read(menu + 0x157, 1)[0]} {word(menu + 0xFA0)} " + "".join(str(uc.mem_read(menu + o + 0x68, 1)[0]) for o in BIG_BUTTONS) + "\n")
    for o in range(0x82C, 0x888, 4):
        part = word(word(menu + o) + 8)
        shows = f" '{text_at(word(part + 0x140))}'" if text_at(word(slot(part, 8))) == "CSprite" else f" {swapped(wide(part + 0x108))}"
        out.append(f"{uc.mem_read(part + 0x84, 1)[0]}{shows}\n")
    for o in 0x65C, 0x894, 0x89C, 0x8A0:
        show_part(word(word(menu + o) + 8))


def files():
    """What the three files' buttons show, their parts from +0xF8 on, and the flags and difficulty of their summaries."""
    slots = word(main_menu_at() + 0xFE4)
    for number in range(3):
        at, file = slots + 0x158 * number, MODE + 0x60 + 0xA4 * number
        around = word(word(word(at + 0xF8) + 8) + 0xC8)
        out.append(f"file {number_of_file(at)} {uc.mem_read(around + 0x84, 1)[0]} {' '.join(str(word(at + 0x94 + 4 * i)) for i in range(10))}"
                   + "".join(f" '{text_at(word(at + o))}'" for o in (0x80, 0xBC, 0xD0, 0xE4)) + " "
                   + "".join(str(uc.mem_read(file + o, 1)[0]) for o in RECORD_FLAGS[:5]) + f" {word(file + 0x7C)}\n")
        for o in range(0xF8, 0x154, 4):
            part = word(word(at + o) + 8)
            shows = f" '{text_at(word(part + 0x140))}'" if text_at(word(slot(part, 8))) == "CSprite" else f" {swapped(wide(part + 0x108))}"
            out.append(f"{uc.mem_read(part + 0x84, 1)[0]}{shows}\n")


def number(text, language):
    """A number as a language writes it: the texts' own function, on texts that only have a language."""
    texts, at = allocate(0x1044), string_of(text)
    put(texts + 0x1040, language)
    call(0x2F3BC4, texts, at)
    out.append(f"number {text_at(word(at))}\n")


def parts():
    menu = word(word(MODE + 0x5C) + 8)

    def words(at, count):
        return " ".join(f"{word(at + 4 * i):08x}" for i in range(count))

    def button(at, size, colors):
        return f"{' '.join(name_of(word(at + 4 * i)) for i in range(3))} {words(*size)}" + "".join(f" {words(word(at + o), 4)}" for o in colors)

    for o in PARTS:
        out.append(f"part {name_of(word(word(menu + o) + 8) if word(menu + o) else 0)}\n")
    for o in BUTTONS:
        at = menu + o
        out.append(f"button {word(at + 12) & 0xFFFF:x} {button(at, (at + 0x10, 25), range(0x74, 0x98, 4))}\n")
        shape = word(word(at) + 0xE4)   # its corners, each three numbers
        out.append(f"shape {words(word(shape), 3 * word(shape + 4)) if shape else 'none'}\n")
    for o in BIG_BUTTONS:
        at = menu + o
        out.append(f"big {uc.mem_read(at + 0x68, 1)[0]} {button(at, (at + 0xC, 11), range(0x38, 0x60, 4))} "
                   f"{text_at(word(word(at + 0x60)))} {text_at(word(word(at + 0x64)))}\n")
    for at in range(menu + 0x978, menu + 0xD58, 0xF8):
        for o in range(0x94, 0xF4, 4):
            out.append(f"part {name_of(word(word(at + o) + 8) if word(at + o) else 0)}\n")
        out.append(f"quarter {word(at + 0xF4):08x}\n")
    slots, slot_count = word(menu + 0xFE4), word(menu + 0xFE8)
    for at in range(slots, slots + 0x158 * slot_count, 0x158):
        out.append(f"slot {name_of(word(at))} {name_of(word(at + 4))} {words(at + 8, 17)}" + "".join(f" {words(word(at + o), 4)}" for o in range(0x4C, 0x78, 4))
                   + f" {text_at(word(word(at + 0x78)))} {text_at(word(word(at + 0x7C)))} {words(at + 0x94, 10)} {number_of_file(at)}"
                   + "".join(f" '{text_at(word(at + o))}'" for o in (0x80, 0xBC, 0xD0, 0xE4)) + "\n")
        for o in range(0xF8, 0x154, 4):
            out.append(f"part {name_of(word(word(at + o) + 8) if word(at + o) else 0)}\n")
    for at in range(menu + 0x1000, menu + 0x1300, 0x20):
        flags = uc.mem_read(at + 0x14, 0x1D - 0x14)
        out.append(f"message {flags[0]} {flags[1]} {word(at + 0x18)} {flags[8]} '{text_at(word(at))}'\n")
    states, count = word(menu + 0xFCC), word(menu + 0xFD0)
    for at in range(states, states + 0x58 * count, 0x58):   # each a member function: its address, and what is added to the menu
        out.append(f"state {' '.join(f'{word(at + o):x}' + '+' * word(at + o + 4) for o in range(0, 0x58, 8))}\n")
    touched = [word(menu + o) for o in (*BUTTONS, *BIG_BUTTONS)] + [word(at + 4) for at in range(slots, slots + 0x158 * slot_count, 0x158)] + \
              [word(word(menu + o) + 8) if word(menu + o) else 0 for o in (0x8A8, 0x3E8)]
    for widget in touched:
        out.append(f"handlers {name_of(widget)}{handlers(widget, menu) if widget else ''}\n")
    node, names = word(word(MENUS) + 0x230 + 8), []
    while node:
        names.append(name_of(word(node)))
        node = word(node + 4)
    out.append("".join(f" {name}" for name in ("focus list", *names))[1:] + "\n")


def quarter(number, state):
    call(0x4B2008, word(word(MODE + 0x5C) + 8) + 0x978 + 0xF8 * number, state)


def event(what, phase):
    """Tells the main menu that it was entered or left, on the event's way down (1) or at the menu (2)."""
    at = allocate(0x18)
    put(at, 0, int(what == "left"), 0, 0, phase, 0)
    call({"entered": 0x4E4194, "left": 0x4A947C}[what], word(word(MODE + 0x5C) + 8), at)


def add_traced(name, parent):
    traced.add(name)
    call(0x1B11F4, call(0x4F0458, root(), string_of(parent)), call(0x6ACBD4, word(MENUS), name_id(name), 0))


def focusable(path, number, x, y):
    """Lets a widget have the focus, with that focus number, and puts its middle there."""
    widget, at = find_path(path), allocate(8)
    put(at, *struct.unpack("<2I", struct.pack("<2f", x, y)))
    call(0x1AF928, widget, at, 1, 1)
    call(0x1AF9FC, widget, 1)
    call(0x4A6070, widget, number & 0xFFFFFFFF)


def touchable(path, x, y, size, dragged):
    """Puts a widget's corner there, on the lower screen, with that size both ways."""
    widget, at = find_path(path), allocate(16)
    put(at, *struct.unpack("<4I", struct.pack("<4f", x, y, size, size)))
    call(0x1AF928, widget, at, 0, 0)
    call(0x1AFBE4, widget, at + 8)
    call(0x4A609C, widget, 1)
    uc.mem_write(widget + 0xEA, bytes([dragged]))


def touch(x, y, down):
    """The touch screen from here on, in pixels."""
    uc.mem_write(TOUCH + 8, struct.pack("<2HB", x, y, down))


def focus(path, backwards):
    call(0x169A98, word(MENUS), 0 if path == "none" else find_path(path), backwards)


def directional(on):
    uc.mem_write(word(MENUS) + 0x278, bytes([on]))


def pad(total, seconds, *messages):
    """A step's input at that time of the game's clock: "input event value pad" each, and the touch screen's as touch() left it. Then what step() does with the sticks."""
    menus, bits = word(MENUS), lambda x: struct.unpack("<I", struct.pack("<f", x))[0]
    put(word(CLOCK) + 0x24, bits(total))
    put(menus + 0xE28, len(messages))
    for i, message in enumerate(messages):
        number, event, value, which = message.split()
        put(menus + 0x2E8 + 24 * i, int(number), 0, int(event), 0, bits(float(value)), int(which))
    put(menus + 0xE3C, 0, 0)
    put(menus + 0xE50, 0, 0)
    call(0x1381B0, menus, floats=(bits(seconds),))
    focused = word(menus + 0x270)
    out.append(f"focus {name_of(word(focused + 8) if focused else 0)} {word(menus + 0xE44):08X} {word(menus + 0xE58):08X} {word(menus + 0xE5C):08X}\n")
    held, flags = [word(at + 8) if at else 0 for at in (word(menus + 0x294), word(menus + 0x298))], uc.mem_read(menus, 0x2A0)
    out.append(f"touch {' '.join(map(name_of, held))} {flags[0x290]}{flags[0x29C]}{flags[0x27A]}"
               + "".join(f" {word(menus + o):08X}" for o in (0x27C, 0x280, 0x284, 0x288, 0x28C)) + "\n")
    put(menus + 0xE34, word(menus + 0xE3C), word(menus + 0xE40))
    put(menus + 0xE48, word(menus + 0xE50), word(menus + 0xE54))
    put(menus + 0xE28, 0)


def make_event(widget, kind):
    at, of_kind = allocate(0x18), allocate(4)
    put(of_kind, kind)
    call(0x18E2B8, at, widget, of_kind, 0)
    return at


def find_path(path):
    return call(0x4F0458, root(), string_of(path))


def answers(*does):
    """What widgets do with the next events: "widget phase what other", done once, when that widget gets an event in that phase. It stops
    the event, has the other widget deleted, or sends the other one the event `kGoRight`."""
    acts.clear()
    for one in does:
        name, phase, what, *other = one.split()
        widget = find_path(other[0]) if other else 0
        acts[name, int(phase)] = what, make_event(widget, 6) if what == "send" else widget


def send(path, kind, *does):
    answers(*does)
    call(0x18C52C, word(MENUS), make_event(find_path(path), kind))


acts, traced = {}, set()


def values_of(event):
    """The values that come with an event, as its bytes at +0x08 hold them: entries of an id, a place and a kind, and a stream."""
    values, text = word(event + 8), ""
    for i in range(word(values + 4) if values else 0):
        at = word(values) + 12 * i
        number, kind = word(word(values + 0x30 + 0x14) + word(at + 4)), chr(uc.mem_read(at + 8, 1)[0])
        text += f" {word(at):08X} {kind} {f'{number:08X}' if kind == 'f' else number & 1 if kind == 'b' else signed(number)}"
    return text


def at_dispatch(_uc, _address, *_):
    """A widget gets an event: noted for the traced ones."""
    name, kind, phase = name_of(arg(0)), uc.mem_read(arg(1) + 4, 1)[0], word(arg(1) + 0x10)
    if name not in traced or uc.mem_read(arg(1) + 0xE, 1)[0]:
        return
    out.append(f"event {name} {kind} {phase}{values_of(arg(1))}\n")
    what, other = acts.pop((name, phase), (None, 0))
    if what == "stop":
        uc.mem_write(arg(1) + 0xE, b"\1")
    elif what:
        uc.reg_write(sc.R[0], word(MENUS))
        uc.reg_write(sc.R[1], other)
        uc.reg_write(sc.PC, 0x18C774 if what == "delete" else 0x18C52C)


uc.hook_add(sc.UC_HOOK_CODE, at_dispatch, begin=0x4A84C8, end=0x4A84C8)


def at_set_up(*_):
    global content
    if uc.reg_read(sc.LR) == 0x2AEC40:
        entries, count, data = word(arg(2)), word(arg(2) + 4), word(arg(2) + 0x44)
        values = []
        for i in range(count):
            hashed, place, kind = word(entries + 12 * i), word(entries + 12 * i + 4), chr(uc.mem_read(entries + 12 * i + 8, 1)[0])
            held = uc.mem_read(data + place, 1)[0] if kind == "b" else word(data + place)
            values.append(f"{hashed:x} {kind} {held:x}")
        content = [text_at(word(word(arg(1)))), " ".join(values)]


uc.hook_add(sc.UC_HOOK_CODE, at_set_up, begin=0x18CE4C, end=0x18CE4C)


def wide(at):
    return bytes(uc.mem_read(word(at + 4), 2 * word(at + 8))).hex() if word(at + 8) else ""


def swapped(text):
    """Two bytes to a character, the higher one first."""
    return "".join(text[i + 2:i + 4] + text[i:i + 2] for i in range(0, len(text), 4))


def tree(at=None, depth=0):
    at = at or word(word(MENUS) + 0x1C)
    name, kind = text_at(word(word(at + 0xD0))), text_at(word(slot(at, 8)))
    look = struct.unpack("<15I", uc.mem_read(at + 0x48, 0x3C))
    b = uc.mem_read(at, 0x1A0)
    said = f"{' ' * depth}{name} {kind} {look[0]} {look[1]}" + "".join(f" {x:08x}" for x in look[2:14])
    said += f" {signed(look[14])} {b[0x84]}{b[0x85]}{b[0x86]} {signed(word(at + 0xD4))} {signed(word(at + 0xD8))} {signed(word(at + 0xDC))}"
    said += f" {b[0xE9]}{b[0xEA]}{b[0xED]}{b[0xEF]} {word(at + 0xB8)}"
    if kind == "CSprite":
        said += f" '{text_at(word(at + 0x104))}' '{text_at(word(at + 0x140))}'"
        said += "".join(f" {word(at + o):08x}" for o in (0x118, 0x11C, 0x120, 0x124, 0x128, 0x130))
        said += f" {word(at + 0x12C)} " + "".join(str(b[o]) for o in range(0x15C, 0x162))
    elif kind == "CLabel":
        said += f" {swapped(wide(at + 0xF4))} {swapped(wide(at + 0x108))} '{text_at(word(at + 0x120))}' {b[0x180]}{b[0x198]}"
    elif kind == "CText":
        said += f" {swapped(wide(at + 0x128))} '{text_at(word(at + 0x108))}' {word(at + 0x120)}"
    out.append(said + "\n")
    if kind in ("CDisplayObjectContainer", "CLowerScreenMenu"):
        node = word(at + 0xF4 + 8)
        while node:
            tree(word(node), depth + 1)
            node = word(node + 4)


LAST_LINES = {}


def changes(name, shows):
    """What shows() says, but only the lines that aren't as the time before, each with its number. Nothing is lost by it, and what hardly changes takes a hundredth."""
    start = len(out)
    shows()
    lines = "".join(out[start:]).split("\n")[:-1]
    before = LAST_LINES.get(name, ())
    out[start:] = [f"{len(lines)} lines\n", *(f"{i}: {line}\n" for i, line in enumerate(lines) if i >= len(before) or line != before[i])]
    LAST_LINES[name] = lines


# The window with messages (docs/tutorials.md, "The window"), in the big menu of play. Only its part of the function that makes that menu is run: up to there each call is left out,
# and what is between them sets the registers. The word that the label is first given is left out too, as it is in ours.
PLAY_MENU_FROM, WINDOW_FROM, WINDOW_END, FIRST_WORD = 0x45648C, 0x458530, 0x459EA4, 0x459E3C
PLAY_MENU, NOTHING = (allocate(0x2700), allocate(0x4000)) if sys.argv[1:] == ["window"] else (0, 0)
WINDOW_PARTS = range(0x23C4, 0x23FC, 4)


def before_window(_uc, address, *_):
    """Leaves out a call: a branch that keeps the address after it, to a place in the code or in a register."""
    code = word(address)
    if code >> 24 == 0xEB or code & 0x0FFFFFF0 == 0x012FFF30:
        uc.reg_write(sc.R[0], NOTHING)
        uc.reg_write(sc.PC, address + 4)


def window(holder):
    uc.mem_write(PLAY_MENU, bytes(0x2700))
    uc.mem_write(NOTHING, bytes(0x4000))
    link = allocate(12)
    put(link, 0x6E6DC4, 1, find_path(holder))
    put(PLAY_MENU + 0x2260, link)
    uc.mem_map(0, 0x1000)                              # the widgets that weren't made
    hooks = [uc.hook_add(sc.UC_HOOK_CODE, does, begin=begin, end=end) for does, begin, end in (
        (before_window, PLAY_MENU_FROM, WINDOW_FROM - 4), (before_window, FIRST_WORD, FIRST_WORD),
        (lambda *_: uc.reg_write(sc.PC, sc.RETURN), WINDOW_END, WINDOW_END))]
    call(PLAY_MENU_FROM, PLAY_MENU)
    for hook in hooks:                                 # ingame_menu.py runs all of it
        uc.hook_del(hook)
    uc.mem_unmap(0, 0x1000)
    window_state()


def window_state():
    flags = uc.mem_read(PLAY_MENU + 0x2638, 3)
    out.append(f"window {flags[0]}{flags[1]}{flags[2]} {word(PLAY_MENU + 0x263C):08x} {word(PLAY_MENU + 0x2640)} {word(PLAY_MENU + 0x2644)}\n")
    for o in WINDOW_PARTS:
        show_part(word(word(PLAY_MENU + o) + 8))
    out.append(f"text {swapped(wide(word(word(PLAY_MENU + 0x23F8) + 8) + 0xF4))}\n")


def window_does(what, value):
    """One of its five functions. Neither side has fonts, so a text has no lines; scripts_in_play has the game's."""
    if what == "step":
        call(0x48EC50, PLAY_MENU, floats=(struct.unpack("<I", struct.pack("<f", value))[0],))
    else:
        call({"show": 0x48C004, "drop": 0x496658, "forget": 0x492430, "fit": 0x490B90}[what], PLAY_MENU, value)
    window_state()


COMMANDS = {"window": window, "window_does": window_does, "new": sc.new, "file": sc.file, "run": sc.run, "start": start, "delete": delete, "language": language, "tree": tree, "tree_changes": lambda: changes("tree_changes", tree), "sprite": sprite,
            "container": container, "find": find, "main": main_menu, "enter": enter_mode, "leave": leave_mode, "scene": name_scene, "game_begins": game_begins, "seen": seen, "opened": opened, "played": played, "looked": looked, "last_pictures": last_pictures, "press": press, "gallery": lambda: changes("gallery", gallery), "to_credits": to_credits, "to_message": message, "popped": popped, "profile": profile, "profile_shown": profile_shown, "sheets": sheets, "game_script": game_script, "root_off": root_off, "root_on": root_on, "look": look, "begin": begin, "go": go,
            "answer": answer, "ready": files_are_read, "record": record, "files": files, "screen": screen, "plain": plain, "letters": letters, "story": story, "to_big": to_big, "step_big": step_big, "big_shown": big_shown, "lines": lines, "corners": corners, "shown": shown, "number": number, "steps": menu_steps, "parts": parts, "quarter": quarter, "event": event, "traced": add_traced, "send": send,
            "focusable": focusable, "focus": focus, "directional": directional, "pad": pad, "answers": answers,
            "touchable": touchable, "touch": touch}

MANAGER = b"""
GUI.AddFont('small', 'a.bfont', 'x', 2, true) GUI.AddFont('odd', 'b.bfont', '', 3, false) GUI.AddFont('less', '', '', -1, false)
function GUIManager.main()
  root = GUI.GetDisplayObject('[Root]')
  print(type(root), root.ID, root == GUI.GetDisplayObject('[Root]'), Game.GetCurrentLanguage() == '')
end
"""
PRINTS = b"function show(...) local t = {...} for i = 1, select('#', ...) do local v = t[i] print(type(v) == 'userdata' and v.ID or type(v) == 'number' and string.format('%.9g', v) or v) end end "
SCRIPTS = (
    # Made on their own, in a container, in something that is none, under a name that is taken, of no class; with too much and too little.
    b"box = GUI.CreateDisplayObjectEx('Box', 'CDisplayObjectContainer', {X = 0.5, Y = 0.25, StageID = 'Up', Enabled = true, Depth = '0.05'}) show(box, root:AddChild(box))",
    b"one = GUI.CreateDisplayObject(box, 'One', 'CSprite', {SizeX = 0.5, SizeY = 0.25, SpriteSheetItem = 'face', ColorR = 0.5, Focusable = true, FocusIdx = 3})",
    b"text = GUI.CreateDisplayObject('Box', 'Text', 'CLabel', {Text = 'some #KEY text', Font = 'small', LeftX = '0.02', BottomY = '0.02', Outline = true})",
    b"line = GUI.CreateDisplayObject(box, 'Line', 'CText', {Text = 'a line', TextAlignment = 'Right', Visible = false})",
    b"show(GUI.CreateDisplayObject(one, 'Under', 'CSprite', {})) show(GUI.CreateDisplayObject(box, 'One', 'CLabel', {X = 1}))",
    b"print(GUI.CreateDisplayObject('Nobody', 'x', 'CSprite', {}), GUI.CreateDisplayObject(nil, 'x', 'CSprite', {}), select('#', GUI.CreateDisplayObject(box, 'x', 'CSprite', {}, 1)))",
    b"GUI.AddFont('few', 'c')", b"GUI.CreateDisplayObjectEx('x', 'CSprite')", b"GUI.CreateDisplayObject(box, 'x')", b"print(select('#', GUI.CreateDisplayObjectEx('x', 'CSprite', {}, 2)))",
    # Found by path.
    b"show(GUI.GetDisplayObject('Box.One'), GUI.GetDisplayObject('Box'), GUI.GetDisplayObject('')) print(GUI.GetDisplayObject('Box.Two'), GUI.GetDisplayObject('Root'), select('#', GUI.GetDisplayObject('a', 'b')))",
    # Set, by itself and by path; what isn't there, or no table.
    b"GUI.SetProperties(one, {X = 0.125, ScaleX = 2, Angle = 1.5, Autosize = false, BlendMode = 'Additive', FlipX = true}) GUI.SetHierarchyProperties('Box', {ColorA = 0.5, Y = 0.75})",
    b"GUI.SetProperties('Nobody', {X = 1}) GUI.SetProperties(one, {X = 9}, 1) GUI.SetProperties(3, {X = 9}) GUI.SetProperties(one, {Nothing = 1, X = 'x'})",
    b"GUI.SetProperties(one, 5)",
    b"GUI.SpriteSetUseColorModeDefault(one, false) GUI.SpriteSetFilterEnabled('Box.One', true) GUI.SpriteSetUseColorModeDefault(text, false) GUI.SpriteSetFilterEnabled('Nobody', true)",
    b"GUI.SpriteSetFilterEnabled(text)", b"GUI.SpriteSetFilterEnabled(one, false, 1)",
    b"GUI.SetLabelText(text, 'new \\200 #A#') GUI.SetLabelText('Box.Text', 'newer') GUI.SetLabelText(one, 'x') GUI.SetLabelText(one) GUI.SetLabelText(line, 'x') GUI.SetLabelText(text, 12)",
    b"GUI.SetLabelText(text)",
    # Set as fields: each kind of value, a name that isn't there, and what can't be one.
    b"one.X = 0.375 one.Enabled = true one.SpriteSheetItem = 'none' one.X = V3D(1, 2, 3) one.Nothing = 5 one[1] = 2 text.Text = 'by a field' one.FocusIdx = 4 one.Angle = '2'",
    b"one.X = one", b"one.X = nil", b"one.X = {}", b"one[true] = 1", b"__DisplayObjectType.__newindex(3, 'X', 1) __DisplayObjectType.__newindex(V3D(1, 2, 3), 'X', 1)",
    # Read: each kind of value, those worked out from the parents, and the paths. Not ScreenIdx (docs/fixes.md).
    b"show(one.ID, one.X, one.Enabled, one.StageID, one.Parent, one.Path, one.GlobalStageID, one.GlobalX, one.GlobalEnabled, one.InDisplayList, one.GlobalSizeX, box.Parent, root.Parent)",
    b"print(one.Nothing)", b"print(one[1])", b"print(one[true])", b"print(one.x)",
    # Called: found, not found, tables, nothing given back; wrong and too many arguments; a function kept, and used on another.
    b"show(box:FindChild('One'), root:FindDescendant('Box.Text'), box:GetNumChildren()) print(box:FindChild('Two'), select('#', box:FindChild('Two')), select('#', box:FindChild(1)))",
    b"local t = one:GetAABB() show(t.x0, t.y0, t.x1, t.y1) local n = 0 for _ in pairs(t) do n = n + 1 end print(n)",
    b"print(select('#', one:SetColor(1, 0.5, 0.25, 0.125)), select('#', one:SetColor(1, V3D(0.5, 0.75, 1)))) show(one.ColorR, one.ColorG)",
    b"print(select('#', one:SetEnabled(false, {}, nil)), one.Enabled, select('#', one:SetEnabled('x')), select('#', one:SetSortKeyOverride(-3, false)))",
    b"print(select('#', box:FindChild('One', 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)), select('#', box:FindChild('One', 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16)))",
    b"local f = box.FindChild show(f(root, 'Box')) print(pcall(f, 3)) print(pcall(f, V3D(1, 2, 3), 'x')) print(type(one.SetAutoRotateVelocity), box:AddChild(nil))",
    b"one:SetAutoRotateVelocity(-3) print(box:AddChild(one)) other = GUI.CreateDisplayObjectEx('Other', 'CSprite', {}) print(box:AddChild(other), other.Path)",
    # Whether two are the same.
    b"print(one == box:FindChild('One'), one == box, one ~= other, one == 3) print(getmetatable(one) == __DisplayObjectType, pcall(__DisplayObjectType.__eq, one, V3D(1, 2, 3)))",
    b"print(pcall(__DisplayObjectType.__index, V3D(1, 2, 3), 'X')) print(__DisplayObjectType.__index(3, 'X'))",
    # Screens.
    b"show(GUI.CreateCompInstanceEx('Top', 'Screen', {X = 0.5, StageID = 'LoadingDn'})) print(GUI.CreateCompInstanceEx('Top', 'Missing', {}), select('#', GUI.CreateCompInstanceEx('Top', 'Screen', {}, 1)))",
)
AFTER = (b"print(other == other) print(other == one)", b"other.X = 1", b"print(other.X, other.Nothing, GUI.SetProperties(other, {X = 1}), GUI.CreateDisplayObject(other, 'x', 'CSprite', {}))",
         b"local f = one.GetAABB print(select('#', f(other)), box:FindChild('Other'), box:AddChild(other))", b"one, other, box, text, line, root = nil collectgarbage()")


def made_up():
    yield ("new",)
    for number in (0, 5, 7, 8, 0x7FFFFFFF):
        yield "language", number
    yield "file", "gui/scripts/guimanager.lc", MANAGER
    yield "file", "gui/scripts/screen.lc", (b"function Screen.main() print('main') end function Screen.Create(name, given) local top = GUI.CreateDisplayObjectEx(name, "
                                            b"'CDisplayObjectContainer', given) GUI.CreateDisplayObject(top, 'In', 'CSprite', {}) root:AddChild(top) return top end")
    yield ("start",)
    yield "file", "t.lc", PRINTS + b"GUI.AddSpriteSheetItem('face', 'faces', {TextureWidth = 64, TextureHeight = 32, UPixelScale = 16, VPixelScale = 8})"
    yield "run", "t.lua"
    for text in SCRIPTS:
        yield "file", "t.lc", text
        yield "run", "t.lua"
        yield ("tree",)
    yield "delete", "Box.Other"
    for text in AFTER:
        yield "file", "t.lc", text
        yield "run", "t.lua"
        yield ("tree",)


    # By the game's own code.
    yield "sprite", "Made", "face"
    yield "sprite", "Unmade", "nobody"
    yield "container", "Holder"
    for name in ("Holder", "Nobody", "Made"):
        yield "find", name
    yield ("tree",)
    for name, parent in ("A", ""), ("B", "A"), ("C", "A.B"), ("D", ""), ("E", "D"):
        yield "traced", name, parent
    for command in (("A.B.C", 5), ("A", 5), ("A.B.C", 5, "A 1 stop"), ("A.B.C", 5, "C 2 stop"), ("A.B.C", 5, "B 4 stop"),
                    ("A.B.C", 5, "C 2 send D.E"), ("A.B.C", 5, "C 2 send A"),   # and up through the parents of the second one
                    ("A.B.C", 5, "C 2 send D.E", "E 2 stop"), ("A.B.C", 5, "A 1 delete A.B.C")):
        yield "send", *command
    yield "focusable", "A", 1, 0.25, 0.5
    yield "focusable", "D.E", 2, 0.75, 0.5
    for command in ("A", 0), ("D.E", 1), ("none", 0), ("A", 1):
        yield "focus", *command
    yield from pads()
    yield from touches()
    yield ("tree",)


def pads():
    """The pad: what each input sends, what is left out once a button was answered, when a stick repeats, and where the focus goes."""
    A, B, START, RIGHT, LEFT, UP, DOWN, X = 1, 2, 8, 0x10, 0x20, 0x40, 0x80, 0x400
    STICK_X, STICK_Y, SECOND_X, SECOND_Y, L3 = 1 << 22, 1 << 23, 1 << 24, 1 << 25, 1 << 13
    pressed, held, released = (lambda *inputs, event=event, value=1.0: [f"{i} {event} {value} 3" for i in inputs] for event in (1, 2, 3))
    stick = lambda x, y: [f"{STICK_X} 2 {x} 3", f"{STICK_Y} 2 {y} 3"]
    second = lambda x, y: [f"{SECOND_X} 2 {x} 3", f"{SECOND_Y} 2 {y} 3"]
    for name, parent, number, x, y in ("F", "", 0, 0.3, 0.9), ("G", "", -1, 0.25, 0.1), ("H", "D", 3, 0.5, 0.45):
        yield "traced", name, parent
        yield "focusable", f"{parent}.{name}".strip("."), number, x, y
    # Buttons, one at a time. The time moves on enough for each stick to count anew.
    now = 1.0
    for bit in range(32):
        yield "answers", *(("A 2 stop",) if bit in (4, 5, 6, 7) else ())   # so the focus stays
        yield "pad", now, 0.03125, *pressed(1 << bit)
    for messages in (pressed(A, B, START, X), pressed(START, B, A), pressed(B, A, X), pressed(X, START, A, 0x100, 1 << 20), released(A), released(B),
                     pressed(A) + released(A), pressed(START) + released(A), released(A) + pressed(B)):
        yield "answers",
        yield "pad", now, 0.03125, *messages
    # The focus: by its order, and by place, with a widget that way, with none, and with an answer.
    for by_place in (0, 1):
        yield "directional", by_place
        for at in "A", "D.E", "F", "D.H", "none":
            for direction in (RIGHT, LEFT, UP, DOWN):
                yield "focus", at, 0
                yield "pad", now, 0.03125, *pressed(direction)
            yield "focus", at, 0
            yield "pad", now, 0.03125, *pressed(RIGHT, DOWN)
        for answer in "A 2 stop", "A 1 stop":
            yield "focus", "A", 0
            yield "answers", answer
            yield "pad", now, 0.03125, *pressed(RIGHT, LEFT, UP)
    yield "focus", "A", 0
    yield "answers", "A 2 delete F"
    yield "pad", now, 0.03125, *pressed(DOWN)
    # The sticks: pushed too little, pushed, held up to 0.2 seconds and past it, pushed anew at once, and both axes.
    yield "directional", 1
    yield "focus", "A", 0
    for make, answer in (stick, "A 2 stop"), (stick, "A 4 stop"), (second, "A 2 stop"):
        now += 1.0
        for after, x, y in ((0, 0.25, 0), (0.0625, 0.5, 0.0), (0.25, 0.5, 0), (0.2656, 0.5, 0), (0.28, 0, 0), (0.29, -0.5, 0), (0.3, 0.14, 0), (0.31, 0, 0.5),
                            (0.32, 0, 0), (0.33, 0.6, -0.4), (0.34, 0.16, 0), (0.35, 0.5, 0), (0.36, 0.21, 0), (0.37, 0.5, 0), (0.38, 0.22, 0), (0.39, 0.5, 0)):
            yield "answers", answer
            yield "pad", now + after, 0.03125, *make(x, y)
        yield "pad", now + 2, 0.03125
    yield "answers", "A 2 stop"
    yield "pad", now + 3, 0.03125, *pressed(RIGHT), *stick(0, 1), *second(1, 0)   # a button that was answered keeps the first stick out
    # L3: held up to 0.4 seconds and past it, let go, and with the stick pushed.
    now += 4
    for step in range(15):
        yield "pad", now, 0.03125, *held(L3)
    yield "pad", now, 0.03125
    yield "pad", now, 0.3984375, *held(L3)
    yield "pad", now, 0.001, *held(L3)
    yield "pad", now, 0.001, *held(L3)
    for x in 0.74, 0.75, 0.76:
        yield "answers", "A 2 stop"
        yield "pad", now, 0.5, *held(L3), *stick(x, 0)
    # An answer that has the widget itself deleted: the rest of the step's input goes nowhere.
    yield "focus", "D.E", 0
    yield "answers", "E 2 delete D.E"
    yield "pad", now + 1, 0.03125, *pressed(X, 0x100), *second(1, 0)


def touches():
    """The touch screen: press, over, click, off and back, another widget, a jump, and dragging."""
    for name, parent, x, y, dragged in ("P", "", 0.125, 0.125, 0), ("Q", "", 0.625, 0.125, 0), ("Slide", "", 0.375, 0.625, 1), ("Knob", "Slide", 0.0625, 0.05, 1):
        path = f"{parent}.{name}".strip(".")
        yield "traced", name, parent
        yield "focusable", path, 9, x, y
        yield "touchable", path, x, y, 0.1 if parent else 0.25, dragged
    P, Q, NOTHING, SLIDE = (80, 60), (240, 60), (160, 30), (125, 155)

    def steps(*points, answer=(), seconds=0.03125, buttons=()):
        for at in points:
            yield "touch", *(at or (0, 0)), int(at is not None)
            yield "answers", *answer
            yield "pad", 50.0, seconds, *buttons

    A, B = ["1 1 1.0 3"], ["2 1 1.0 3"]
    yield from steps(P, P, (85, 65), None, None)                 # pressed, held and let go: a click
    yield from steps(P, NOTHING, P, None)                        # off it and back
    yield from steps(P, NOTHING, None)
    yield from steps(P, Q, Q, None)                              # onto another, which isn't touched
    yield from steps(NOTHING, P, Q, None)                        # begun on none
    yield from steps((1, 1), (319, 239), (318, 238), (2, 2), None)   # jumps
    yield from steps((50, 60), (209, 60), None, P, (240, 180), Q, None)   # just under half the stage and past it
    yield "focus", "P", 0
    for buttons in A, B, A + B:                                  # a click counts as A in that step
        yield from steps(P)
        yield from steps(None, buttons=buttons)
    yield from steps(P)
    yield from steps(None, answer=("P 2 delete Q",))
    # Dragged: from the step after the press, over other places, then let go. Knob has a parent with a place of its own.
    knob = (152, 174)
    corner = "Slide.Knob", 0.0625, 0.05, 0.1
    for start in SLIDE, knob:
        yield from steps(start, start, (start[0] + 10, start[1] + 5), (start[0] + 40, start[1] - 20), P, None, None)
    yield from steps(knob, knob)
    yield from steps((170, 185), answer=("Knob 2 stop",))
    yield "touchable", *corner, 0               # it can't be dragged any more
    yield from steps((170, 190), (170, 190), None)
    yield "touchable", *corner, 1
    yield from steps(knob, knob)
    yield from steps((175, 185), answer=("Knob 2 delete Slide.Knob",))   # gone while it is told of the drag
    yield from steps((180, 185), None)
    yield from steps(P, None)


def scripts_of_the_dump():
    """The menus begun anew, with the scripts of the dump."""
    sys.path.insert(0, str(ROOT / "tools"))
    import packs
    rom, wanted = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            data = rom.read(path)
            wanted.update({h: data[start:end] for h, start, end in packs.read_pack(data)})
    scripts = [("file", path, rom.read(path)) for path in rom.files if path.startswith("gui/scripts/") and path.endswith(".lc")]
    scripts += [("file", path, rom.read(path) if path in rom.files else wanted[packs.name_hash(path)])
                for path in ("system/scripts/utils.lc", "system/scripts/logiccallbacks.lc")]
    return ("new",), *scripts, ("start",)


def of_the_dump():
    begun = scripts_of_the_dump()
    yield from (*begun, ("tree",))
    yield "file", "t.lc", b"GUI.GetDisplayObject('[Root]'):AddChild(GUI.CreateCompInstanceEx('MainMenu', 'MainMenuComposition', {}))"
    yield "run", "t.lua"
    yield ("tree",)
    for button in 0x80, 0x40, 2, 1:
        yield "pad", 1.0, 0.03125, f"{button} 1 1.0 3"
    yield ("tree",)
    yield "delete", "MainMenu"
    for previous in "", "INGAME":   # the second menu in place of the first, whose widgets go
        yield "main", previous
        yield ("parts",)
        yield ("tree",)
        for what, phase in ("entered", 1), ("left", 1), ("left", 2), ("entered", 2):
            yield "event", what, phase
            yield ("tree",)
        for number, state in (0, 2), (0, 1), (1, 2), (2, 1), (2, 0):   # one is left in each state
            yield "quarter", number, state
        yield ("parts",)
        yield ("tree",)
    yield from (*begun, ("root_off",))   # with all of the test's heap
    # The mode as it is entered, and the menu's steps: 11, then 12, whose label pulses once in 47 steps. The menu's own step
    # doesn't go by the time it is given.
    for previous, after_credits, steps in ("", 0, 200), ("INGAME", 0, 80), ("CREDITS", 0, 5), ("CREDITS", 1, 5):
        yield "enter", previous, after_credits
        yield ("tree",)
        for count in (4, 1, 1, 14, steps - 20) if steps > 20 else (steps,):   # looked at whole as the state changes
            yield "steps", count, 0.0625, 0
            yield ("tree",)
    yield "steps", 12, 0.03125, 1
    yield from (*begun, ("root_off",), ("scene",), ("enter", "", 0))
    # Left: for the credits it stays, but if they are to make it anew; for a level it goes, and is made again on coming back.
    yield "leave", "CREDITS", 0
    yield "steps", 1, 0.0625, 0
    yield "leave", "CREDITS", 1
    yield ("tree",)
    yield "leave", "INGAME", 0                  # without a menu
    yield "enter", "INGAME", 0
    yield ("tree",)
    yield "leave", "INGAME", 0
    yield ("tree",)
    yield from (*begun, ("root_off",), ("enter", "", 0))   # and again with all of it
    yield from main_menu_answers()
    yield from title_presses()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_files()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_file_screen()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_new_file()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_game_file()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_new_game_questions()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_ways_to_play()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_file_options()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_gallery()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_images()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_erasing()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_copying()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from the_story()
    yield from (*begun, ("root_off",), ("enter", "", 0))
    yield from game_starts()


def the_window():
    yield ("new",)
    yield "file", "gui/scripts/guimanager.lc", MANAGER
    yield ("start",)
    # The three pictures, of made-up sizes: the frame shows which is which.
    yield "file", "t.lc", b" ".join(b"GUI.AddSpriteSheetItem('TutorialWindow%s', 'sheet', {TextureWidth = 64, TextureHeight = 32, UPixelScale = %d, VPixelScale = 8})" % each
                                    for each in ((b"Top", 16), (b"Mid", 24), (b"Bot", 32)))
    yield "run", "t.lua"
    yield "container", "Holder"
    yield "window", "Holder"
    yield ("tree",)
    for lines in 1, 2, 3, 4, 3, 2, 1, 4, 0, 5, 2, 0xFFFFFFFF:
        yield "window_does", "fit", lines
    # Each message in and out, then one after another, with one that waits and one that is taken away on its way.
    for message in range(8):
        yield "window_does", "show", message
        for what in *(["step"] * 8), "drop", *(["step"] * 8):
            yield "window_does", what, 1 if what == "drop" else 1 / 30
    yield ("tree",)
    rng = random.Random(198)
    for _ in range(3000):
        what = rng.choice(("step", "step", "step", "step", "show", "show", "drop", "drop", "fit", "forget" if rng.random() < 0.3 else "step"))
        value = {"step": rng.choice((1 / 30, 1 / 30, 0.0625, 0.2, 0.0, 0.5, 0.19999999, -0.01)), "show": rng.randrange(8), "drop": rng.randrange(2), "forget": rng.randrange(2),
                 "fit": rng.randrange(6)}[what]
        yield "window_does", what, value
    yield ("tree",)


def main_menu_answers():
    """Each of the main menu's answers, in states with and without what it is for, while the menu changes, and from what was kept."""
    ACCEPT, BACK, RIGHT_HELP, LEFT_HELP, LEFT, RIGHT, UP, DOWN = 0x4AC7A0, 0x4E4028, 0x4E42A8, 0x4E41D4, 0x4CBF08, 0x4D17EC, 0x4C7E40, 0x4CB684
    BIG, COPY, ERASE, TEXT_UP, TEXT_DOWN = (0x4CB2F4, 0x4CB39C, 0x4CB448, 0x4CB4F4), 0x4CB5A0, 0x4D1708, 0x4AF668, 0x4C1004
    END, TOUCHED_FILE, FILE_SCREEN, FILE_CHOSEN, HELP, COPY_TO = 0x4C8994, 0x4CBA04, 13, 18, 28, 37
    everything = (ACCEPT, BACK, RIGHT_HELP, LEFT_HELP, LEFT, RIGHT, UP, DOWN, *BIG, COPY, ERASE, TEXT_UP, TEXT_DOWN, 0x4C543C, 0x4C54B8, 0x4CBF0C, 0x4D17F0)
    for function in everything:
        for changes in (1, 1, 0), (1, 0, 0), (1, 0, 2):
            yield "answer", function, FILE_CHOSEN, *changes
        for state in 11, FILE_SCREEN, FILE_CHOSEN, HELP:
            yield "answer", function, state, 0, 0, 0, -1, 1
    for state in 12, 14:
        for function in ACCEPT, BACK:
            yield "answer", function, state, 0, 0, 0
    for function in LEFT, RIGHT:
        yield "answer", function, 30, 0, 0, 0, -1, -1, 15, 0, 1
    for function in UP, DOWN:
        for slot in range(3):
            yield "answer", function, FILE_SCREEN, 0, 0, 0, -1, slot
            for copied in range(3):
                yield "answer", function, COPY_TO, 0, 0, 0, -1, slot, 15, copied
        for big in range(4):
            for there in range(16):
                yield "answer", function, 23, 0, 0, 0, big, -1, there
        for state in range(50):
            if state != COPY_TO:
                yield "answer", function, state, 0, 0, 0, 1
    for number, function in enumerate(BIG):   # the one that is chosen, and another
        for big in number, (number + 1) % 4:
            yield "answer", function, FILE_CHOSEN, 0, 0, 0, big, 1
    for function in COPY, ERASE:
        yield "answer", function, FILE_CHOSEN, 0, 0, 0, -1, -1, 15, 0, 0, 1
    for kept_input in range(21):
        for state in (12, FILE_SCREEN, FILE_CHOSEN, HELP) if not 13 <= kept_input <= 15 else (FILE_SCREEN,):
            yield "answer", END, state, 1, 0, kept_input, 1, 1
        yield "answer", END, FILE_SCREEN, 1, 1, kept_input
    # A file is touched, or accepted: the chosen one and another, there and not, at once and from what was kept.
    for touched in range(3):
        for chosen in range(3):
            for files in 0, 7:
                yield "answer", TOUCHED_FILE, FILE_SCREEN, 0, 0, 0, -1, chosen, 15, 0, 0, 0, files, touched
                yield "answer", END, FILE_SCREEN, 1, 0, 13 + touched, -1, chosen, 15, 0, 0, 0, files
                for copied in range(3):
                    yield "answer", TOUCHED_FILE, COPY_TO, 0, 0, 0, -1, chosen, 15, copied, 0, 0, files, touched
        for changes in (1, 1, 0), (1, 0, 0), (1, 0, 2):
            yield "answer", TOUCHED_FILE, FILE_SCREEN, *changes, -1, 1, 15, 0, 0, 0, 0, touched
        yield "answer", TOUCHED_FILE, HELP, 0, 0, 0, -1, 1, 15, 0, 0, 0, 0, touched
        for files in 0, 7:
            yield "answer", ACCEPT, FILE_SCREEN, 0, 0, 0, -1, touched, 15, 0, 0, 0, files


def the_files():
    """On the way from the title to the files, their data goes to their buttons: none, then files of many kinds. And the message while
    they aren't read. No step enters state 13."""
    LEAVE = 8   # steps until the title is gone
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]

    def leave():
        yield ("begin",)
        yield "steps", TITLE_STEPS, 0.0625, 0
        yield "go", 13, 1, 0
        yield "steps", LEAVE, 0.0625, 0
        yield ("files",)

    for language in range(-1, 10):
        for text in "12.5%", "1,234.50%", "100%", ".,%5", "", "a.b 3 x%y,1":
            yield "number", text, language
    yield from leave()
    yield ("tree",)
    nothing, all_of_it = "0" * 11, "1" * 11
    # The flags; the energy, the most of it, the Metroids left, the seconds, the percent; the difficulty.
    kinds = [("1" + "0" * 10, 99, 99, 40, 0, 0, 0), (all_of_it, 1099, 1099, 0, 359999.9, 100, 2), ("10101010101", 350.6, 700, 39.9, 3661, 12.25, 1),
             ("11010101010", 100, 200, 12, 59.99, 99.95, 0), ("1" + "0" * 10, 99.5, 1000, 1, 360000, 99.96, 3), (nothing[1:] + "1", 5, 5, 5, 5, 5, 1),
             ("0" + "1" * 10, 299, 299, 1, 1, 1, 0), ("1" + "0" * 10, -150, -1, -3, -5, -2.5, -1), ("1" + "0" * 10, 1234, 5000, 1e10, 1e10, 250.5, 1),
             ("1" + "0" * 10, float("nan"), float("inf"), float("nan"), float("nan"), 0.05, 0), ("1" + "0" * 10, 0.4, 99.99, 0.9, 0.9, 0.15, 0),
             (all_of_it, 899.99, 900, 2, 86399, 33.35, 2)]
    for at in range(0, len(kinds), 3):
        for file, (flags, *numbers, difficulty) in enumerate(kinds[at:at + 3]):
            yield "record", file, flags, *bits(*numbers), difficulty
        yield from leave()
    yield ("tree",)
    yield "go", 12, 1, 1   # the second time they stay as they are
    yield "go", 13, 1, 0
    yield "record", 0, nothing, *bits(1, 1, 1, 1, 1), 0
    yield "steps", LEAVE, 0.0625, 0
    yield ("files",)
    yield ("begin",)       # and on the way back
    yield "go", 12, 0, 0
    yield "steps", 14, 0.0625, 0
    yield ("tree",)
    for waits, goes in (10, 85), (100, 6):   # the message stays three seconds, or as long as it takes; then the files are filled
        yield "ready", 0
        yield from leave()
        yield ("tree",)
        yield "steps", waits, 0.0625, 0
        yield "ready", 1
        yield "steps", goes, 0.0625, 0
        yield ("tree",)
        yield ("files",)


def the_file_screen():
    """The screen with the three files: from the title and back, then each way into it and out of it, and its step with every file
    chosen, at each part of the lines', the files' and the buttons' ways from one look to the next."""
    FILES, TITLE, STEP = 13, 12, 1 / 30
    yield ("plain",)
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "go", FILES, 1, 0
    for count in 11, 1, 1, 6, 1, 30:   # the title goes, the screen comes, and the chosen file's look comes and goes
        yield "steps", count, 0.0625, 0
        yield ("shown",)
    yield ("tree",)
    yield "go", TITLE, 0, 0
    for count in 4, 5, 1, 12:
        yield "steps", count, 0.0625, 0
        yield ("shown",)
    yield ("tree",)
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0

    def step(*how):
        yield "screen", *how
        yield "steps", 1, 0.0625, 0
        yield ("shown",)
    # Into it, from each state that it tells apart and from another, and out of it.
    for before in 12, 37, 22, 38, 14, 18, 20:
        for a145 in 0, 1:
            for chosen in (0, 2) if before != 20 else (-1, 1):
                yield from step(before, 11, FILES, 1, 1, a145, 1, 0.0, chosen, 0.25, 0, *at_rest)   # entered, and the change's first step
                for done in 0.125, 0.24:
                    yield from step(FILES, before, FILES, 1, 0, a145, 0, done, chosen, -0.3, 0, *at_rest)
                    yield from step(FILES, 12, before, 1, 1, a145, 0, done, chosen, -0.3, 0, *at_rest)
        yield ("tree",)
    for next_state in TITLE, 14:   # left at once: Samus's picture, and the places of the files
        yield "screen", FILES, 12, next_state, 0, 0, 0, 0, 0.0, 1, 0.0, 0, *at_rest
        yield "go", next_state, 0, 1
        yield ("shown",)
    for width in 0.0, 0.3, 0.3125, 0.4, 0.625, 0.63, 1.0, float("nan"):
        yield "corners", width
        yield ("shown",)
    for state in 13, 14, 18, 22, 23, 38, 40, 41, 42, 43, 44, 46, 48:   # around a large button
        for seconds, flag in (0.25, 0), (0.06, 0), (-0.2, 0), (0.1, 1):
            yield "lines", state, state % 4, -1, 1, 0, seconds, flag
            yield ("shown",)
    yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, 1, 0.0, 0, *at_rest
    for big, slot, around_big, with_icon in (-1, 0, 1, 1), (-1, 0, 0, 1), (2, 2, 0, 0), (1, 0, 1, 1), (-1, -1, 0, 0):
        for seconds in 0.06, -0.3:
            yield "lines", FILES, big, slot, around_big, with_icon, seconds, 0
            yield ("shown",)
    # Its step. The times are those after it.
    for chosen in -1, 0, 1, 2:
        for flag, after in ((0, (0.25, 0.126, 0.125, 0.06, 0.0, -0.1, -0.5, -0.6, -1.0, -1.3)), (1, (0.51, 0.5, 0.45, 0.4, 0.39, 0.1, 0.0, -0.2, -0.7))):
            for seconds in after:
                yield from step(FILES, 12, FILES, 0, 0, 0, 0, 0.0, chosen, seconds + STEP, flag, 0.75, 0.875, 0.5, 0, 0, -1.0)
    for flag in 0, 1:
        for fading in -1.0, 0.0, 0.1, 0.14, 1.0:
            yield from step(FILES, 12, FILES, 0, 0, 0, 0, 0.0, 1, 0.25, flag, 0.75, 0.875, fading, 0, 0, -1.0)
    for on in 0, 1:
        for pressed in 0, 1:
            for left in -1.0, 0.0, 0.02, 0.05, 0.12, 0.14, 0.17, 0.19, 0.25:
                yield from step(FILES, 12, FILES, 0, 0, 0, 0, 0.0, 0, 0.0, 0, *at_rest[:3], on, pressed, left)
    # Another file is chosen, or one accepted, at each part of the lines' way, while the others' looks still change and after.
    ACCEPT, UP, DOWN, TOUCHED_FILE = 0x4AC7A0, 0x4C7E40, 0x4CB684, 0x4CBA04
    for seconds in 0.25, 0.126, 0.125, 0.06, 0.0, -0.1, -0.5, -0.6, -1.0, -1.3, float("nan"):
        for fading in -1.0, 0.0, 0.5, float("nan"):
            for function, touched in (UP, -1), (DOWN, -1), (TOUCHED_FILE, 2), (ACCEPT, -1):
                yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, 1, seconds, 0, 0.75, 0.875, fading, 0, 0, -1.0
                yield "answer", function, FILES, 0, 0, 0, -1, 1, 15, 0, 0, 0, 0, touched
                yield ("shown",)
                yield "steps", 2, 0.0625, 0
                yield ("shown",)


def the_new_file():
    """The large buttons: another chosen, accepted or put there at once, and how each glows. And the screen for an empty file, from
    each of the three and back, and on to the story, which is entered."""
    FILES, NEW_FILE, STORY, ACCEPT, BACK, PLAY = 13, 14, 35, 0x4AC7A0, 0x4E4028, 0x4CB2F4
    yield "plain", 15, STORY
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "go", FILES, 1, 0
    yield "steps", 20, 0.0625, 0
    for file in range(3):
        for back in 1, 0:
            yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, file, -0.3, 0, 1.0, 1.05, 0, 0, 0, -1.0
            yield "answer", ACCEPT, FILES, 0, 0, 0, -1, file
            for count in 9, 1, 1, 3, 4, 3, 5, 1, 20:
                yield "steps", count, 0.0625, 0
                yield ("big_shown",)
                yield ("shown",)
            yield ("tree",)
            yield "answer", BACK if back else ACCEPT if file else PLAY, NEW_FILE, 0, 0, 0, 0, file
            for count in 3, 5, 5, 3, 1, 1, 10, 20:
                yield "steps", count, 0.0625, 0
                yield ("big_shown",)
                yield ("shown",)
                yield ("story",)
            yield ("tree",)
    yield "record", 1, "1" * 11, *["0"] * 5, 0   # a completed game is accepted
    yield "answer", ACCEPT, FILES, 0, 0, 0, -1, 1, 15, 0, 0, 0, 7
    for state in 14, 18, 22, 23, 38, 40, 41, 42, 43, 44, 46, 48:
        for seconds in 0.25, 0.06, -0.3:
            yield "to_big", state, 1, 2, 0, 0, 1, seconds, 0, 0.0, 15, 0
            yield ("look",)
            yield ("big_shown",)
    for seconds in 0.25, 0.126, 0.125, 0.06, 0.0, -0.1, -0.6, -1.3, float("nan"):
        for fading in 0.0, 0.5, float("nan"):
            for chosen, number, at_once, accepted, down in (0, 3, 0, 0, 0), (2, 2, 0, 1, 0), (-1, 1, 0, 0, 1), (1, 0, 1, 0, 0), (3, 3, 1, 1, 0):
                yield "to_big", 18, chosen, number, at_once, accepted, down, seconds, 0, fading, 13, 5
                yield ("look",)
                yield ("big_shown",)
    for accepted in 0, 1:
        yield "to_big", 23, 0, 0 if accepted else 1, 0, accepted, 0, 0.0, 0, 0.9, 15, 15
        for seconds in 0.02, 0.079, 0.001, 0.05, 0.049, 0.001, 0.05, 0.1, 0.2, 0.05, 0.1, 0.25, 0.3, 0.4, 0.5:
            yield "step_big", seconds
            yield ("look",)
            yield ("big_shown",)


def the_game_file():
    """The screen for a file with a game: from each of the three and back, the ways on from it, and from and to the later ones, with
    every kind of file."""
    FILES, GAME_FILE, GAME, ACCEPT, BACK = 13, 18, 34, 0x4AC7A0, 0x4E4028
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]
    nothing, all_of_it = "0" * 11, "4" * 11

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
    yield "plain", 14, 18
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "record", 0, "1" + "0" * 10, *bits(99, 99, 40, 60, 0), 0
    yield "record", 1, "1" * 11, *bits(1099, 1099, 0, 359999.9, 100), 2
    yield "record", 2, "10101010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
    yield "go", FILES, 1, 0
    yield "steps", 20, 0.0625, 0
    for file in range(3):
        for big in -1, 0, 1, 2:
            yield "seen", file, "000000", nothing, nothing, 0
            yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, file, -0.3, 0, 1.0, 1.05, 0, 0, 0, -1.0
            yield "answer", ACCEPT, FILES, 0, 0, 0, -1, file, 15, 0, 0, 0, 7
            for count in 9, 1, 1, 3, 4, 3, 5, 1, 20:
                yield "steps", count, 0.0625, 0
                yield from show()
            yield ("tree_changes",)
            yield "answer", BACK if big < 0 else ACCEPT, GAME_FILE, 0, 0, 0, max(big, 0), file, 7, 0, 0, 1, 7
            for count in 1, 2, 1, 1, 4, 5, 2, 1, 1, 10, 20:
                yield "steps", count, 0.0625, 0
                yield from show()
            yield ("tree_changes",)
    # Entered from each state that it tells apart and from another, with each kind of mark, and left again.
    kinds = [("000000", nothing, nothing, 0), ("111111", all_of_it, all_of_it, 0), ("000100", nothing, nothing, 0), ("110100", nothing, nothing, 0), ("111100", nothing, nothing, 1),
             ("110010", nothing, nothing, 0), ("111011", "00000000010", nothing, 0), ("111011", "00000000010", nothing, 1), ("111011", "0" * 10 + "4", nothing, 0),
             ("111011", "0" * 10 + "4", "0" * 10 + "4", 0), ("111011", all_of_it, "4" * 9 + "14", 0)]
    for i, kind in enumerate(kinds):
        for before in 13, 37, 23, 40, 41, 42, 22, 36, 39, 29:
            for file in range(3) if i < 2 else (1,):
                yield "seen", file, *kind
                yield "screen", before, 11, GAME_FILE, 1, 1, 0, 1, 0.0, file, 0.25, 0, *at_rest
                yield "steps", 1, 0.0625, 0
                yield from show()
        yield "seen", 1, *kind
        for big in 0, 1, 2:
            yield "answer", ACCEPT, GAME_FILE, 0, 0, 0, big, 1, 7, 0, 0, 1, 7
            yield from show()
    # The two changes, at each part of their way.
    for other in 13, 37, 22, 36, 39, 40, 41, 42, 23, 29, GAME:
        for a145 in 0, 1:
            for file in 0, 2:
                for done in 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.6, 0.7, 0.8, 0.93, float("nan"):
                    for leaves in 0, 1:
                        yield "screen", GAME_FILE, other if not leaves else FILES, other if leaves else GAME_FILE, 1, leaves, a145, 0, done, file, -0.3, 0, *at_rest
                        yield "steps", 1, 0.03125, 0
                        yield from show()
    for on in 0, 1:
        for left in -1.0, 0.02, 0.12, 0.25:
            yield "screen", GAME_FILE, FILES, GAME_FILE, 0, 0, 0, 0, 0.0, 1, 0.1, 0, 1.0, 1.05, 0.5, on, 0, left
            yield "steps", 2, 0.0625, 0
            yield from show()


def the_new_game_questions():
    """A new game over a file: its message and its two questions, from and to each state that they tell apart, and every way on and back."""
    GAME_FILE, WARNING, QUESTION, SURE, WAYS_TO_PLAY, STORY = 18, 39, 40, 41, 42, 35
    ACCEPT, BACK, UP, DOWN, YES, NO = 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, 0x4CB2F4, 0x4CB39C
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("look",)
    yield "plain", 14, WARNING, QUESTION, SURE
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    for completed in 0, 1:
        yield "record", completed, "1" + str(completed) + "0" * 9, *["0"] * 5, 2
    yield "go", GAME_FILE, 1, 1
    for state, others in (WARNING, (GAME_FILE, QUESTION)), (QUESTION, (WARNING, GAME_FILE, SURE, WAYS_TO_PLAY)), (SURE, (QUESTION, GAME_FILE, WAYS_TO_PLAY, STORY)):
        for other in others:
            for a145 in 0, 1:
                yield "screen", other, 11, state, 1, 1, a145, 1, 0.0, 0, 0.25, 0, *at_rest   # entered, and the change's first step
                yield "steps", 1, 0.0625, 0
                yield from show()
                yield ("tree_changes",)
                for done in 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.6, 0.7, 0.8, 0.93, 0.97, float("nan"):
                    for leaves in 0, 1:
                        yield "screen", state, 11 if leaves else other, other if leaves else state, 1, leaves, a145, 0, done, 1, -0.3, 0, *at_rest
                        yield "steps", 1, 0.03125, 0
                        yield from show()
        yield "screen", state, others[0], state, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest[:3], 1, 0, 0.12
        yield "steps", 2, 0.0625, 0
        yield from show()
        yield "screen", state, others[0], GAME_FILE, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest   # left at once
        yield "go", GAME_FILE, 0, 1
        yield from show()
        yield ("tree_changes",)
        for before in others:
            for file in 0, 1:
                for function in ACCEPT, BACK, UP, DOWN, YES, NO:
                    for big in 0, 1:
                        yield "screen", state, before, state, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest
                        yield "answer", function, state, 0, 0, 0, big, file, 3, 0, 0, 0, 7
                        yield from show()
                        yield ("files",)
    # All of it as it is played.
    yield "screen", GAME_FILE, 13, GAME_FILE, 0, 0, 0, 0, 0.0, 0, 0.1, 0, *at_rest
    yield "go", WARNING, 1, 0
    for state, function in (WARNING, ACCEPT), (QUESTION, YES), (SURE, YES):
        for count in 1, 4, 5, 5, 10:
            yield "steps", count, 0.0625, 0
            yield from show()
        yield ("tree_changes",)
        yield "answer", function, state, 0, 0, 0, 0, 0, 3, 0, 0, 0, 1
    for count in 1, 4, 5, 5, 10:
        yield "steps", count, 0.0625, 0
        yield from show()
    yield ("tree_changes",)


def the_ways_to_play():
    """A finished file's ways to play, what Hard and Fusion say of themselves, their questions, and the message in the middle: from and to each state that they
    tell apart, with every kind of file, and every way on and back."""
    MESSAGE, SURE, WAYS, HARD, HARD_SURE, FUSION, FUSION_SURE, STORY, GAME_FILE, OPTIONS, AMIIBO = 29, 41, 42, 43, 44, 45, 46, 35, 18, 23, 28
    ACCEPT, BACK, UP, DOWN, ROWS = 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, (0x4CB2F4, 0x4CB39C, 0x4CB448)
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]
    nothing = "0" * 11
    ways = 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.6, 0.7, 0.8, 0.93, 0.97, float("nan")

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
        yield ("look",)
    yield "plain", 14, MESSAGE, WAYS, HARD, HARD_SURE, FUSION, FUSION_SURE
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "record", 0, "1" + "0" * 10, *bits(99, 99, 40, 60, 0), 0
    yield "record", 1, "1" * 11, *bits(1099, 1099, 0, 359999.9, 100), 2
    yield "record", 2, "11101010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
    yield "go", 13, 1, 0
    yield "steps", 20, 0.0625, 0
    # The ways to play: nothing new, Hard is, Fusion can't be had, is new, and was seen.
    kinds = "010000", "000000", "001100", "000100", "011100", "010100"
    others = GAME_FILE, SURE, HARD, HARD_SURE, FUSION, FUSION_SURE, MESSAGE, AMIIBO
    for kind in kinds:
        for before in others:
            for file in range(3) if before in (GAME_FILE, MESSAGE) else (2,):
                yield "seen", file, kind, nothing, nothing, 0
                yield "profile", file
                yield "screen", before, 11, WAYS, 1, 1, 0, 1, 0.0, file, 0.25, 0, *at_rest
                yield "steps", 1, 0.0625, 0
                yield from show()
                yield ("profile_shown",)
                yield ("tree_changes",)
                yield ("parts",)
                yield "screen", WAYS, before, GAME_FILE, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest   # left at once
                yield "go", GAME_FILE, 0, 1
                yield from show()
                yield ("parts",)
    for other in others:
        for a145 in 0, 1:
            for done in ways:
                for leaves in 0, 1:
                    yield "screen", WAYS, 11 if leaves else other, other if leaves else WAYS, 1, leaves, a145, 0, done, 1, -0.3, 0, *at_rest
                    yield "steps", 1, 0.03125, 0
                    yield from show()
                    yield ("popped",)
    for unlocked in 0, 1:
        for tutorial in 0, 1:
            yield "seen", 1, "011" + str(unlocked) + "00", nothing, nothing, 0
            yield "played", 1, tutorial
            for function in ACCEPT, BACK, UP, DOWN, *ROWS:
                for big in 0, 1, 2, 3:
                    yield "to_message", 0, 0, 0
                    yield "screen", WAYS, GAME_FILE, WAYS, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest
                    yield "answer", function, WAYS, 0, 0, 0, big, 1, 7, 0, 0, 1, 7
                    yield from show()
    # What each of the two others says, and its question.
    for says, asks in (HARD, HARD_SURE), (FUSION, FUSION_SURE):
        for state, others in (says, (WAYS, asks)), (asks, (says, WAYS, STORY)):
            for other in others:
                for a145 in 0, 1:
                    yield "screen", other, 11, state, 1, 1, a145, 1, 0.0, 1, 0.25, 0, *at_rest
                    yield "steps", 1, 0.0625, 0
                    yield from show()
                    yield ("tree_changes",)
                    for done in ways:
                        for leaves in 0, 1:
                            yield "screen", state, 11 if leaves else other, other if leaves else state, 1, leaves, a145, 0, done, 1, -0.3, 0, *at_rest
                            yield "steps", 1, 0.03125, 0
                            yield from show()
            yield "screen", state, others[0], state, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest[:3], 1, 0, 0.12
            yield "steps", 2, 0.0625, 0
            yield from show()
            yield "go", GAME_FILE, 0, 1
            yield from show()
            for function in ACCEPT, BACK, UP, DOWN, *ROWS[:2]:
                for big in 0, 1:
                    yield "screen", state, others[0], state, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest
                    yield "answer", function, state, 0, 0, 0, big, 1, 3, 0, 0, 0, 7
                    yield from show()
                    yield ("files",)
    # The message in the middle, each of them.
    for number in range(24):
        for gift in range(4) if 15 <= number <= 18 else (0,):
            yield "to_message", number, 0, gift
            yield "screen", WAYS, 11, MESSAGE, 1, 1, 1, 1, 0.0, 1, 0.25, 0, *at_rest
            yield "steps", 1, 0.0625, 0
            yield ("popped",)
            yield ("look",)
        for a145 in 0, 1:
            for done in ways[:6] + ways[-1:]:
                for leaves in 0, 1:
                    yield "screen", MESSAGE, 11 if leaves else WAYS, OPTIONS if leaves else MESSAGE, 1, leaves, a145, 0, done, 1, -0.3, 0, *at_rest
                    yield "steps", 1, 0.03125, 0
                    yield ("popped",)
                    yield ("look",)
        for for_ways in 0, 1:
            for function in ACCEPT, BACK, UP:
                yield "to_message", number, for_ways, 0
                yield "screen", MESSAGE, WAYS, MESSAGE, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest
                yield "answer", function, MESSAGE, 0, 0, 0, 2, 1, 7, 0, 0, 0, 7
                yield ("popped",)
        yield "go", GAME_FILE, 0, 1
        yield ("popped",)
    # All of it as it is played, Hard and then Fusion, once from the message on.
    for unlocked, presses in (0, ((WAYS, 1), (HARD, 0), (HARD_SURE, 0))), (1, ((WAYS, 2), (FUSION, 0), (FUSION_SURE, 0))), (0, ((WAYS, 2), (MESSAGE, 2))):
        yield "seen", 1, "000" + str(unlocked) + "00", nothing, nothing, 0
        yield "profile", 1
        yield "screen", GAME_FILE, 13, GAME_FILE, 0, 0, 0, 0, 0.0, 1, 0.1, 0, *at_rest
        yield "go", WAYS, 1, 0
        for state, big in presses:
            for count in 1, 4, 5, 5, 10:
                yield "steps", count, 0.0625, 0
                yield from show()
                yield ("popped",)
            yield ("tree_changes",)
            yield "answer", ACCEPT, state, 0, 0, 0, big, 1, 3 if state in (HARD_SURE, FUSION_SURE) else 7, 0, 0, 0, 7
        for count in 1, 4, 5, 5, 10:
            yield "steps", count, 0.0625, 0
            yield from show()
        yield ("files",)
        yield ("tree_changes",)


def the_file_options():
    """A file's options and the way to the credits: from and to each state that they tell apart, with every kind of file, and every way on and back."""
    OPTIONS, CREDITS, GAME_FILE, CONTROLS, GALLERY, AMIIBO, MESSAGE = 23, 27, 18, 24, 26, 28, 29
    ACCEPT, BACK, UP, DOWN, ROWS = 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, (0x4CB2F4, 0x4CB39C, 0x4CB448, 0x4CB4F4)
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]
    nothing = "0" * 11
    ways = 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.48, 0.6, float("nan")

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
        yield ("popped",)
        yield ("look",)

    def file(completed, amiibo, credits_seen, amiibo_seen, gifts="000", gifts_seen="000", won=nothing, seen=nothing, pictures=0):
        """The third one is of that kind."""
        yield "record", 2, f"1{completed}{gifts}010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
        yield "seen", 2, f"{credits_seen}000{amiibo}{amiibo_seen}", won, seen, 0
        yield "looked", 2, gifts_seen, pictures
        yield "profile", 2
    yield "plain", 14, OPTIONS, CREDITS
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    for number in range(2):
        yield "record", number, "1" + "0" * 10, *bits(99, 99, 40, 60, 0), 0
    yield "go", 13, 1, 0
    yield "steps", 20, 0.0625, 0
    kinds = [(completed, amiibo, *seen) for completed in (0, 1) for amiibo in (0, 1) for seen in ((0, 0), (1, 1), (0, 1), (1, 0))]
    kinds += [(0, 0, 0, 0, gifts, gifts_seen) for gifts, gifts_seen in (("100", "000"), ("010", "000"), ("001", "000"), ("111", "111"), ("111", "101"), ("000", "111"))]
    kinds += [(1, 0, 1, 0, "000", "000", "0" * 3 + "2" + "0" * 7, "0" * 3 + "1" + "0" * 7), (1, 0, 1, 0, "000", "000", "4" * 11, "4" * 11)]
    others = GAME_FILE, CONTROLS, GALLERY, CREDITS, AMIIBO, MESSAGE
    for kind in kinds:
        yield from file(*kind)
        for before in others:
            for a145 in (0, 1) if before == MESSAGE else (0,):
                yield "screen", before, 11, OPTIONS, 1, 1, a145, 1, 0.0, 2, 0.25, 0, *at_rest
                yield "steps", 1, 0.0625, 0
                yield from show()
                yield ("profile_shown",)
                yield ("tree_changes",)
                yield ("parts",)
                yield "screen", OPTIONS, before, GAME_FILE, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *at_rest   # left at once
                yield "go", GAME_FILE, 0, 1
                yield from show()
                yield ("parts",)
    # Each change.
    for completed in 0, 1:
        yield from file(completed, 1, 1, 1)
        for other in others:
            for a145 in 0, 1:
                for done in ways:
                    for leaves in 0, 1:
                        yield "screen", OPTIONS, 11 if leaves else other, other if leaves else OPTIONS, 1, leaves, a145, 0, done, 2, -0.3, 0, *at_rest
                        yield "steps", 1, 0.03125, 0
                        yield from show()
    # Each button, with two to four of them there.
    for completed in 0, 1:
        for amiibo in 0, 1:
            for tutorial in 0, 1:
                yield from file(completed, amiibo, 1, 1)
                yield "played", 2, tutorial
                there = 3 | (completed + amiibo > 0) << 2 | (completed + amiibo > 1) << 3
                for function in ACCEPT, BACK, UP, DOWN, *ROWS:
                    for big in range(4):
                        yield "to_message", 0, 1, 0
                        yield "screen", OPTIONS, GAME_FILE, OPTIONS, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *at_rest
                        yield "answer", function, OPTIONS, 0, 0, 0, big, 2, there, 0, 0, 1, 7
                        yield from show()
    # On to the credits: which picture of Samus comes at their end, for each file.
    for number, last in (0, (-1, 5, 5)), (1, (7, 3, 7)), (2, (1, 1, 8)), (2, (0, 0, 9)):
        for completed in 0, 1:
            for pictures in 0, 1, 0b100, 0b101001000, 0b111111111, 0b1000001000:
                yield "record", number, f"1{completed}000010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
                yield "looked", number, "000", pictures
                yield ("last_pictures", *last)
                yield "screen", OPTIONS, GAME_FILE, OPTIONS, 0, 0, 0, 0, 0.0, number, 0.1, 0, *at_rest
                for _ in range(3):
                    yield "go", CREDITS, 1, 1
                    yield ("to_credits",)
                    yield "screen", OPTIONS, GAME_FILE, OPTIONS, 0, 0, 0, 0, 0.0, number, 0.1, 0, *at_rest
    # While they are there.
    for before in OPTIONS, GALLERY:
        yield "screen", before, 11, CREDITS, 1, 1, 1, 1, 0.0, 2, 0.25, 0, *at_rest
        yield "steps", 1, 0.0625, 0
        yield from show()
        yield ("tree_changes",)
        yield ("parts",)
    for a145 in 0, 1:
        for done in ways:
            for leaves in 0, 1:
                yield "screen", CREDITS, OPTIONS, OPTIONS if leaves else CREDITS, 1, leaves, a145, 0, done, 2, -0.3, 0, *at_rest
                yield "steps", 1, 0.03125, 0
                yield from show()
    for function in ACCEPT, BACK, UP, DOWN:
        yield "screen", CREDITS, OPTIONS, CREDITS, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *at_rest
        yield "answer", function, CREDITS, 0, 0, 0, 2, 2, 7, 0, 0, 1, 7
        yield from show()
    # All of it as it is played.
    for completed in 0, 1:
        yield from file(completed, 1, 0, 0, pictures=0b11)
        yield ("last_pictures", -1, -1, -1)
        yield "screen", GAME_FILE, 13, GAME_FILE, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *at_rest
        for state, a145 in (OPTIONS, 1), (CREDITS, 1), (OPTIONS, 0), (GAME_FILE, 0):
            yield "go", state, a145, 0
            for count in 1, 3, 5, 5, 10:
                yield "steps", count, 0.0625, 0
                yield from show()
                yield ("to_credits",)
            yield ("tree_changes",)
    yield "profile", 2   # what our side still writes is dropped, before the mode is entered anew and tells of it


GALLERY, IMAGES = 26, 30
AT_REST = 1.0, 1.05, 0.5, 0, 0, -1.0
BITS = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]


def file_with_images(gifts="000", gifts_seen="000", won="0" * 11, seen="0" * 11):
    """The third one has that for its gallery."""
    yield "record", 2, f"11{gifts}010101", *BITS(350.6, 700, 39.9, 3661, 12.25), 1
    yield "seen", 2, "100000", won, seen, 0
    yield "looked", 2, gifts_seen, 0
    yield "profile", 2


def the_gallery():
    """The gallery's own menu: with every set of what the amiibo open, from and to each state, and every way on and back."""
    OPTIONS, ACCEPT, BACK, UP, DOWN, ROWS = 23, 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, (0x4CB2F4, 0x4CB39C, 0x4CB448, 0x4CB4F4)

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
        yield ("look",)
    yield "plain", 14, GALLERY
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "go", 13, 1, 0
    yield "steps", 20, 0.0625, 0
    kinds = [(f"{set:03b}", seen) for set in range(8) for seen in ("000", "111", "010")]
    for number, (gifts, seen) in enumerate(kinds):
        for won, looked_at in ("0" * 11, "0" * 11), ("0" * 5 + "3" + "0" * 5, "0" * 5 + "2" + "0" * 5):
            yield from file_with_images(gifts, seen, won, looked_at)
            for before in (OPTIONS, *range(30, 34)) if number % 3 == 0 else (OPTIONS,):
                yield "screen", before, 11, GALLERY, 1, 1, 0, 1, 0.0, 2, 0.25, 0, *AT_REST
                yield "steps", 1, 0.0625, 0
                yield from show()
                yield ("tree_changes",)
                yield ("parts",)
                yield "screen", GALLERY, before, OPTIONS, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *AT_REST
                yield "go", OPTIONS, 0, 1
                yield from show()
                yield ("parts",)
    for other in OPTIONS, IMAGES:
        for a145 in 0, 1:
            for done in 0.0, 0.06, 0.2, 0.24, 0.3, float("nan"):
                for leaves in 0, 1:
                    yield "screen", GALLERY, 11 if leaves else other, other if leaves else GALLERY, 1, leaves, a145, 0, done, 2, -0.3, 0, *AT_REST
                    yield "steps", 1, 0.03125, 0
                    yield from show()
    for there in 1, 3, 9, 15:
        for function in ACCEPT, BACK, UP, DOWN, *ROWS:
            for big in range(4):
                yield "screen", GALLERY, OPTIONS, GALLERY, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *AT_REST
                yield "answer", function, GALLERY, 0, 0, 0, big, 2, there, 0, 0, 1, 7
                yield from show()


def the_images():
    """The images of the areas: each number of quarters won and seen, how they open, how an image becomes whole, how the tenth leads to the last
    one, and what is pressed at any time."""
    LEFT, RIGHT, BACK, ACCEPT, ARROW_LEFT, ARROW_RIGHT = 0x4CBF08, 0x4D17EC, 0x4E4028, 0x4AC7A0, 0x4CBF0C, 0x4D17F0

    def show():
        yield ("gallery",)
        yield ("look",)

    def run(count, each=1):
        for _ in range(0, count, each):
            yield "steps", each, 0.0625, 0
            yield from show()

    def enter(won, seen, count=9):
        yield from file_with_images("000", "000", won, seen)
        yield "screen", GALLERY, 11, GALLERY, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *AT_REST
        yield "go", IMAGES, 1, 0
        yield from run(count)

    def leave():
        """And back once more, as what was seen isn't new any more."""
        yield "press", BACK
        yield from run(20, 2)
        yield ("profile_shown",)
        yield ("tree_changes",)
        yield ("parts",)
        yield "go", GALLERY, 0, 1
    yield "plain", 14, GALLERY, IMAGES
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "go", 13, 1, 0
    yield "steps", 20, 0.0625, 0
    nothing, all_seen = "0" * 11, "4" * 11
    for won, seen in (nothing, nothing), ("31402" + "0" * 6, "31402" + "0" * 6), (all_seen, all_seen):   # nothing is new
        yield from enter(won, seen, 25)
        yield ("tree_changes",)
        yield ("parts",)
        for function in LEFT, RIGHT, RIGHT, ACCEPT, RIGHT, LEFT, *[RIGHT] * 11, LEFT, ARROW_LEFT, ARROW_RIGHT:   # past both ends
            yield "press", function
            yield from run(18)
        for wait in range(1, 14):                      # and again on the way, twice
            yield "press", LEFT
            yield from run(wait)
            yield "press", LEFT if wait % 3 else RIGHT
            yield "press", LEFT
            yield from run(25)
        for wait in range(1, 14, 2):
            yield "press", RIGHT if wait % 4 == 1 else LEFT
            yield from run(wait)
            yield "press", BACK
            yield from run(25)
            yield "go", GALLERY, 0, 1
            yield "go", IMAGES, 1, 1
            yield from run(10)
        yield from leave()
    for won, seen in ("1" + nothing[1:], nothing), ("0320" + nothing[4:], "0110" + nothing[4:]), ("00400" + nothing[5:], "00100" + nothing[5:]), ("4" + nothing[1:], nothing):
        yield from enter(won, seen)
        yield from run(75)
        for function in LEFT, RIGHT, BACK:             # while they open nothing is done
            yield "press", function
            yield from run(3)
        yield from run(200)
        yield ("profile_shown",)
        yield "press", RIGHT                           # to one that may have new quarters, too
        yield from run(9)
        yield "press", RIGHT
        yield from run(250, 2)
        yield from leave()
    # The tenth, whose completion leads to the last one; then there are eleven.
    yield from enter("4" * 10 + "0", "4" * 9 + "20")
    yield from run(300, 3)
    yield from leave()
    yield from enter(all_seen, "4" * 9 + "00")
    yield from run(360, 3)
    yield from run(700, 2)
    yield ("profile_shown",)
    yield ("tree_changes",)
    yield from enter(all_seen, all_seen, 20)
    yield from leave()


def the_erasing():
    """A file is erased: the question twice, from and to each state that it tells apart, and every way on and back."""
    FILES, GAME_FILE, ERASING = 13, 18, 22
    ACCEPT, BACK, UP, DOWN, YES, NO, ERASE = 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, 0x4CB2F4, 0x4CB39C, 0x4D1708
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
        yield ("look",)

    def fill():
        yield "record", 0, "1" + "0" * 10, *bits(99, 99, 40, 60, 0), 0
        yield "record", 1, "1" * 11, *bits(1099, 1099, 0, 359999.9, 100), 2
        yield "record", 2, "10101010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
    yield "plain", 14, GAME_FILE, ERASING
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield from fill()
    yield "go", FILES, 1, 0
    yield "steps", 20, 0.0625, 0
    for file in range(3):
        for other in GAME_FILE, ERASING, FILES:
            for a145 in 0, 1:
                yield "screen", other, 11, ERASING, 1, 1, a145, 1, 0.0, file, 0.25, 0, *at_rest   # entered, and the change's first step
                yield "steps", 1, 0.0625, 0
                yield from show()
                for done in 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.48, 0.6, float("nan"):
                    for leaves in 0, 1:
                        yield "screen", ERASING, 11 if leaves else other, other if leaves else ERASING, 1, leaves, a145, 0, done, file, -0.3, 0, *at_rest
                        yield "steps", 1, 0.03125, 0
                        yield from show()
            yield ("tree_changes",)
        for to in GAME_FILE, FILES:   # left at once
            yield "screen", ERASING, GAME_FILE, to, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest
            yield "go", to, 0, 1
            yield from show()
    for before in GAME_FILE, ERASING:
        for file in range(3):
            for function in BACK, UP, DOWN, NO, ACCEPT, YES:
                for big in 0, 1:
                    yield "screen", ERASING, before, ERASING, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest
                    yield "answer", function, ERASING, 0, 0, 0, big, file, 3, 0, 0, 0, 7
                    yield from show()
                    yield ("files",)
    # All of it as it is played, for each file.
    for file in range(3):
        yield ("begin",)
        yield "steps", TITLE_STEPS, 0.0625, 0
        yield from fill()
        yield "go", FILES, 1, 0
        yield "steps", 20, 0.0625, 0
        yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, file, -0.3, 0, *at_rest
        for state, function in (FILES, ACCEPT), (GAME_FILE, ERASE), (ERASING, YES), (ERASING, YES):
            yield "answer", function, state, 0, 0, 0, 0 if state == ERASING else -1, file, 3 if state == ERASING else 15, 0, 0, 0, 7
            for count in 1, 4, 5, 5, 1, 1, 10, 20:
                yield "steps", count, 0.0625, 0
                yield from show()
            yield ("files",)
            yield ("tree_changes",)


def the_copying():
    """A file is copied: the help, the choice of the file to copy onto and the question about the one there, from and to each state that they tell apart,
    and every way on and back."""
    FILES, GAME_FILE, HELP, TARGETS, OVERWRITE = 13, 18, 36, 37, 38
    ACCEPT, BACK, UP, DOWN, YES, NO, COPY = 0x4AC7A0, 0x4E4028, 0x4C7E40, 0x4CB684, 0x4CB2F4, 0x4CB39C, 0x4CB5A0
    at_rest = 1.0, 1.05, 0.5, 0, 0, -1.0
    bits = lambda *numbers: [f"{struct.unpack('<I', struct.pack('<f', x))[0]:x}" for x in numbers]
    pairs = [(file, target) for file in range(3) for target in range(3) if target != file]
    TIMES = 0.0, 0.06, 0.12, 0.2, 0.24, 0.3, 0.45, 0.48, 0.6, float("nan")   # all for one pair of files, and three for the rest

    def show():
        yield ("big_shown",)
        yield ("shown",)
        yield ("opened",)
        yield ("look",)

    def fill(*empty):
        yield "record", 0, "1" + "0" * 10, *bits(99, 99, 40, 60, 0), 0
        yield "record", 1, "1" * 11, *bits(1099, 1099, 0, 359999.9, 100), 2
        yield "record", 2, "10101010101", *bits(350.6, 700, 39.9, 3661, 12.25), 1
        for file in empty:
            yield "record", file, "0" * 11, *bits(0, 0, 0, 0, 0), 0

    def begin(*empty):
        yield ("begin",)
        yield "steps", TITLE_STEPS, 0.0625, 0
        yield from fill(*empty)
        yield "go", FILES, 1, 0
        yield "steps", 20, 0.0625, 0
    yield "plain", 14, GAME_FILE, HELP, TARGETS, OVERWRITE
    for state, others in (HELP, (GAME_FILE, TARGETS)), (TARGETS, (HELP, GAME_FILE, OVERWRITE, FILES)), (OVERWRITE, (TARGETS, OVERWRITE, FILES)):
        for file, target in pairs:
            yield from begin()   # one was copied
            for other in others:
                for a145 in (0, 1) if file == 0 and target == 1 else (0,):
                    yield "screen", other, 11, state, 1, 1, a145, 1, 0.0, file, 0.25, 0, *at_rest, target   # entered, and the change's first step
                    yield "steps", 1, 0.0625, 0
                    yield from show()
                    for done in TIMES if (file, target, a145) == (0, 1, 0) else (0.12, 0.3, 0.48):
                        for leaves in 0, 1:
                            yield "screen", state, 11 if leaves and other != state else other, other if leaves else state, 1, leaves, a145, 0, done, file, -0.3, 0, *at_rest, target
                            yield "steps", 1, 0.03125, 0
                            yield from show()
                if file == 0:
                    yield ("tree_changes",)
            for to in others:   # left at once
                yield "screen", state, 11, to, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest, target
                yield "go", to, 0, 1
                yield from show()
    for state, function in [(state, function) for state in (HELP, TARGETS, OVERWRITE) for function in (BACK, UP, DOWN, ACCEPT, NO, YES)]:
        for before in 11, OVERWRITE:
            for file, target in pairs:
                for big in (0, 1) if state == OVERWRITE else (0,):
                    for files in 7, 7 & ~(1 << target):
                        yield "screen", state, before, state, 0, 0, 0, 0, 0.0, file, 0.1, 0, *at_rest, target
                        yield "answer", function, state, 0, 0, 0, big if state == OVERWRITE else -1, file, 3, target, 0, 0, files
                        yield from show() if (file, target) in ((0, 1), (2, 0)) else [("opened",)]
    # All of it as it is played, onto each file, with a game in it and without.
    for file, target in pairs:
        for is_used in 0, 1:
            yield from begin(*([] if is_used else [target]))
            yield "screen", FILES, 12, FILES, 0, 0, 0, 0, 0.0, file, -0.3, 0, *at_rest
            for state, function in (FILES, ACCEPT), (GAME_FILE, COPY), (HELP, ACCEPT), (TARGETS, ACCEPT), *([(OVERWRITE, YES)] * 2 * is_used):
                yield "answer", function, state, 0, 0, 0, 0 if state == OVERWRITE else -1, file, 3 if state == OVERWRITE else 15, target, 0, 0, 7 if is_used else 7 & ~(1 << target)
                for count in 1, 4, 5, 5, 1, 1, 10, 20:
                    yield "steps", count, 0.0625, 0
                    if count == 20 or (file, target) == (0, 1):
                        yield from show()
                yield ("files",)
                if state != FILES and is_used:
                    yield ("tree_changes",)


def the_story():
    """The story's ten pages: each typed to its end or shown at once by A, at rest and gone on from; B; and the way from the last one
    to the game."""
    STORY, ACCEPT, BACK = 35, 0x4AC7A0, 0x4E4028
    press = lambda function: ("answer", function, STORY, 0, 0, 0)
    yield "plain", 14, STORY
    yield ("begin",)
    yield "steps", TITLE_STEPS, 0.0625, 0
    yield "go", STORY, 1, 1
    yield ("story",)
    for page in range(10):
        yield "steps", 2, 0.0625, 0   # the page is made
        yield "letters", 0 if page == 3 else 12 + page
        yield ("tree",) if page < 3 else ("story",)
        yield press(ACCEPT)           # does nothing yet
        for count in 1, 13, 1, 1, 4:
            yield "steps", count, 0.0625, 0
            yield ("story",)
        if page == 2:
            yield press(BACK)
        if page % 2:
            yield "steps", 25, 0.0625, 0
        else:
            yield press(ACCEPT)
        yield ("story",)
        yield "steps", 25, 0.0625, 0   # at rest: the sign comes and goes
        yield ("story",)
        yield press(ACCEPT)
        if page < 9:
            for count in 1, 13, 1, 1:
                yield "steps", count, 0.0625, 0
                yield ("story",)
    for _ in range(18):   # to the game, by the time that is given
        yield "steps", 1, 0.0625, 0
        yield ("story",)
    yield ("tree",)


GAME_SCRIPT = b"""
Init = {}
Init.InitDefaultSettings = function(...) print('settings', ...) ProfileBlackboard.SetProp('SETTINGS', 'Difficulty', 'i', 2) Blackboard.SetProp('OLD', 'Now', 'i', 1) end
Init.CreateAndInitNewGame = function(...) print('a new game', ...) Game.ResetTotalPlayTime() Game.LoadScenario('a level', 'a scenario', 'a place', 'someone', 1) end
"""


def game_starts():
    """The game is started for each file, with each difficulty, by two functions that are made up here; and what a script can ask of LoadScenario."""
    yield "file", "t.lc", GAME_SCRIPT
    yield "run", "t.lua"
    for number, difficulty, mode in (0, 0, 1), (1, 1, 1), (2, 2, 1), (0, 0, 0), (1, 0, 2):
        yield "game_begins", number, difficulty, mode
    for number, difficulty, mode, first_tank in (0, 0, 1, 0), (1, 1, 1, 3), (2, 2, 0, 6), (2, 0, 2, 1):
        yield "game_begins", number, difficulty, mode, 1, first_tank
    for mode in range(3):
        for given in b"'l', 's', 'p', 'who', 0", b"'', '', '', '', 258", b"'l', 's', 'p', 'who', 1, 2", b"'l', 's', 'p', 'who'", b"1, 2, 3, 4, 5", b"'l', 's', {}, 'who', 1":
            yield "file", "t.lc", b"print(pcall(Game.LoadScenario, " + given + b"))"
            yield "game_script", mode


def title_presses():
    """The title, from the pad on: a press while it comes, one at rest, the buttons it has nothing for, a touch, and the title left at once."""
    A, B, LEFT, RIGHT, UP, DOWN, R, L, START = (f"{1 << bit} 1 1.0 3" for bit in (0, 1, 5, 4, 6, 7, 8, 9, 3))

    def title(steps):
        yield ("begin",)
        yield "steps", steps, 0.0625, 0
        yield ("look",)
    now = 100.0
    for presses in ((B, A), (A, B), (DOWN, L)):   # the first of them is kept, and done once the title is there
        yield from title(10)
        for press in presses:
            yield "pad", now, 0.03125, press
            yield ("look",)
        for _ in range(TITLE_STEPS - 10):
            yield "steps", 1, 0.0625, 0
    for press in A, B, LEFT, RIGHT, UP, DOWN, L, R, START:
        yield from title(TITLE_STEPS)
        yield "pad", now, 0.03125, press
        yield ("look",)
    yield from title(TITLE_STEPS)
    yield ("root_on",)
    for x, y, down in (160, 120, 1), (160, 120, 0), (40, 220, 1), (40, 220, 0), (280, 220, 1), (280, 220, 0):
        yield "touch", x, y, down
        yield "pad", now, 0.03125
        yield ("look",)
    yield ("root_off",)
    yield from title(TITLE_STEPS)
    yield "go", 11, 0, 1
    yield ("look",)
    yield ("tree",)


MADE = {}   # what the original said and its memory after each start and each making of the main menu, by all that came since the menus were begun anew


def does(command, since):
    """The original does it. A start and the making of the main menu take seconds in Unicorn, so each way to one is gone once."""
    if command[0] not in ("start", "enter"):
        return COMMANDS[command[0]](*command[1:])
    way = tuple(since)
    if way not in MADE:
        COMMANDS[command[0]](*command[1:])
        MADE[way] = list(out), sc.keep()
        return None
    said, (sc.top, blocks, data, memory) = MADE[way]
    out.extend(said)
    sc.blocks.clear()
    sc.blocks.update(blocks)
    uc.mem_write(sc.DATA, data)
    uc.mem_write(sc.MEMORY, memory)
    return None


def compare(commands, of_the_dump):
    set_up()
    lines, theirs, since, commands = [], [], [], list(commands)
    for command in commands:
        out.clear()
        if command[0] == "new":
            since.clear()
        since.append(command)
        command = (*command, *(does(command, since) or ()))
        if command[0] != "file":
            out.append(f"stack {call(0x17E468, word(STATE))}\n")
        lines.append("\t".join(p.hex() if isinstance(p, bytes) else str(p) for p in command))
        theirs.append("".join(out).encode("latin-1"))
    if of_the_dump and any(b"error: " in said for said in theirs):
        raise SystemExit("a script of the dump stops with an error, in the original as well")
    done = subprocess.run([os.environ["MSR_PROGRAM"]], input=("\n".join(lines) + "\n").encode(), stdout=subprocess.PIPE)
    ours, at = done.stdout, 0
    for command, wanted in zip(commands, theirs):
        if ours[at:at + len(wanted)] != wanted:
            got, wanted = ours[at:at + len(wanted) + 300].split(b"\n"), wanted.split(b"\n")
            first = next(i for i in range(len(wanted)) if i >= len(got) or got[i] != wanted[i])
            raise SystemExit(f"{command}, line {first}:\n  the original: {wanted[first]}\n  ours:         {got[first] if first < len(got) else 'nothing'} "
                             f"(stopped with {done.returncode})")
        at += len(wanted)
    if done.returncode or at != len(ours):
        raise SystemExit(f"our program stopped with {done.returncode} and said {len(ours) - at} bytes more")
    widgets = theirs[-1].count(b"\n") - 1
    print(f"{len(commands)} commands answered as the original does, {widgets} widgets in the last tree")


if __name__ == "__main__":
    compare({"made-up": made_up, "dump": of_the_dump, "window": the_window}[sys.argv[1]](), sys.argv[1] == "dump")
