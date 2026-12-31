#!/usr/bin/env python3
"""The names of the credits, ours (src/game/engine/credits_mode.cpp) against the original's: the mode entered from play and from the main menu (0x263218, 0x263B24) with names made up here, step by step (0x262E98, 0x25E2E4,
0x2608C4, 0x25FD58, 0x262408, 0x262D5C) with START pressed at any moment (0x25E790), to the end (0x262B38, 0x25E624) and left (0x26392C); the three functions of scripts about them (0x234A08, 0x232A88, 0x228470); and those about
a finished game (0x22FFB8, 0x22D8E4, 0x24345C, 0x242F10, 0x229858, and 0x22ED88 without a menu).
After each step the widgets of the lines that are seen, of all forty at the end of a command, the cover, the lower screen's and what the mode keeps are compared, with what was asked of the music and the fades, and which mode and level.

The menus' manager, the labels with their layout, Lua and the game object are the original's own. Stood in for: the measures of the fonts, the scene's items, the drawing of a picture, the file with the names, the music, the
fades, the players' going, the small scenes (credits_scenes.py has them) and the picture of Samus (credits_ending.py). Run by the test ledger (docs/testing.md)."""
import random
import struct

import menu_scripts as ms
from menu_scripts import GAME, MENUS, TEXTS, allocate, arg, call, name_id, out, put, sc, string_of, text_at, uc, word
from unicorn import arm_const as arm

SETTINGS, FONT, NAMED = 0x79BB18, allocate(0x100), {name: allocate(0x40) for name in ("digital_hefty", "digital_big", "digital_medium")}
mode, names = 0, []


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def shown(*registers):
    return " ".join(f"{uc.reg_read(register):08x}" for register in registers)


def words_at(at, count):
    return " ".join(f"{each:08x}" for each in struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count)))


def byte(at):
    return uc.mem_read(at, 1)[0]


def wide_at(at):
    chars = b""
    while at and (one := bytes(uc.mem_read(at + len(chars), 2))) != b"\0\0":
        chars += one
    return chars.hex()


# --- what stands for the parts under it ---

def makes_line():
    item = allocate(0x600)
    uc.mem_write(item, bytes(0x600))
    put(item + 0xF0, item + 0x100)
    put(item + 0x144, item + 0x300)
    put(item + 0x170, 0x6E6D58)       # an empty string's class
    put(arg(1), item)
    return 0


def measures():
    put(arg(2), bits(float(3 + arg(1) % 9)))
    return 0


def reads_names():
    """0x1345DC, for the credits alone."""
    texts = word(TEXTS)
    if (arg(0), text_at(arg(1)), arg(2)) != (texts, "system/localization/mse_english.txt", 1):
        raise SystemExit("the original reads the names from elsewhere")
    uc.mem_write(texts + 0x40, bytes(0x1000))
    put(texts + 0x40, *names)
    return 0


def stops_music():
    if arg(0) != word(ms.SOUNDS) or uc.mem_read(arg(2), 1)[0] != 0xFF:
        raise SystemExit("the original stops other music than all")
    out.append(f"music stops {word(arg(1))} {shown(arm.UC_ARM_REG_S0)}\n")
    return 0


def plays_music():
    out.append(f"music {text_at(word(arg(1)))} {arg(2)} {word(arg(3))} {shown(arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1)}\n")
    return 0


def fades_out():
    out.append(f"fades out {shown(arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1)} {arg(0) - word(GAME):x} {words_at(arg(1), 3)} {arg(2)}\n")
    return 0


def fades_in():
    out.append(f"fades in {shown(arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2)} {arg(0) - word(GAME):x} {words_at(arg(1), 3)}\n")
    return 0


def presses_back():
    out.append("the menu's way back\n")
    return 0


NOTHING = (0x44C3A8, 0x13EFC8, 0x5916C8, 0x59172C, 0x19B240, 0x130668, 0x504FFC, 0x57ED20, 0x57ED8C, 0x556004, 0x5850E8, 0x57EDD4, 0x555E54, 0x449AD0, 0x5855F4,
           0x116338, 0x16D428, 0x2A7BF8)
SCENES = dict.fromkeys((0x25F2E8, 0x260F18, 0x25FB4C, 0x25DDCC, 0x262964, 0x25EA80), lambda: 0)   # which credits_scenes.py and credits_ending.py have
STANDS = {**dict.fromkeys(NOTHING, lambda: 0), 0x449774: makes_line, 0x5E08B4: measures, 0x5E08AC: lambda: arg(1), 0x5E0358: lambda: 3 + arg(1) % 9, 0x5E0394: lambda: 11 + arg(1) % 3,
          0x44C79C: lambda: FONT, 0x449C40: lambda: NAMED[text_at(word(arg(1)))], 0x1345DC: reads_names, 0x172CA4: stops_music, 0x1B5CB0: plays_music, 0x14369C: fades_out,
          0x15C8F8: fades_in, 0x2ADEB4: presses_back}


def stand_in(stands):
    for address, does in stands.items():
        known = address in sc.CALLED
        sc.CALLED[address] = does
        if not known:
            uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


stand_in(STANDS)


# --- the commands ---

def makes(level, scenario, colors, seconds, french, *of_names):
    """The mode anew, with those names in the player's copy; the level and scenario before are set once it is entered."""
    global mode
    mode = word(word(word(GAME) + 0x270))
    uc.mem_write(mode, bytes(0x16C))
    call(0x115D14, mode)
    call(0x5FBF08)       # what the start of the game does for the credits' file: the shadow's place, the settings' class
    uc.mem_write(FONT + 0x68, struct.pack("<H", 13))
    for name, value in ("digital_hefty", 2), ("digital_big", 7), ("digital_medium", 1):
        uc.mem_write(NAMED[name], bytes(0x40))
        string_of("", NAMED[name] + 0x14)
        put(NAMED[name] + 0x28, value)
    before[:] = level, scenario
    names.clear()
    for text, flags in zip(of_names[::2], of_names[1::2]):
        line, chars = allocate(0x18), allocate(len(text) // 2 + 2)
        uc.mem_write(chars, bytes.fromhex(text) + b"\0\0")
        call(0x1522DC, line, chars)
        uc.mem_write(line + 0x14, bytes(int(c) for c in flags))
        names.append(line)
    put(SETTINGS + 0x70, *map(bits, map(float, colors.split())))
    put(SETTINGS + 0x38, bits(seconds))
    put(word(TEXTS) + 0x1040, 4 if french else 1)
    uc.mem_write(word(GAME) + 0x1340, b"\0")
    string_of("", word(GAME) + 0x2FC)


before = ["", ""]


def enters(at_end, skippable):
    uc.mem_write(mode + 0xDD, bytes([at_end, skippable]))
    uc.mem_write(mode + 0xF8, b"\0")
    uc.mem_write(mode + 0xEE, b"\0\0")               # which picture is known, so the time played isn't looked at
    call(0x263218, mode, string_of("INGAME" if at_end else "MAINMENU"))
    if at_end:
        for at, name in zip((0xF0, 0xF4), before):
            call(0x1D0DD4, mode + at, name_id(name))
    looks(True)


def leaves():
    call(0x26392C, mode, string_of("INGAME"))
    root = [ms.name_of(word(at)) for at in children()]
    out.append(f"left {sum(name.startswith('Header') or name in ('BACKGROUND', 'Background_Lower', 'Logo_Lower', 'PressStartToSkip') for name in root)}\n")


def children():
    at = word(ms.root() + 0x100)
    while at:
        yield at
        at = word(at + 4)


def widget(at):
    return f"{words_at(at + 0x48, 12)} {words_at(at + 0x70, 5)} {bytes(uc.mem_read(at + 0x84, 2)).hex()}"


def label(at):
    return f"{widget(at)} {word(at + 0xDC)} {word(at + 0x15C)} {byte(at + 0xED)} {byte(at + 0x198)} {text_at(word(at + 0x120))} {wide_at(word(at + 0xF8))}"


def looks(all_of_it):
    skip = word(mode + 0x164)
    skip = word(skip + 8) if skip else 0
    lines = []
    node = word(mode + 0x148)
    while node:
        lines.append(word(node))
        node = word(node + 4)
    last = word(mode + 0x15C)
    out.append(f"mode {words_at(mode + 0x20, 1)} {words_at(mode + 0x2C, 1)} {words_at(mode + 0xE0, 1)} {words_at(mode + 0x120, 1)} {ms.signed(word(mode + 0x114))} {word(mode + 0x158)} "
               f"{lines.index(last) if last else -1} " + "".join(str(byte(mode + o)) for o in (0x1A, 0x1C, 0xDC, 0xDD, 0xDE, 0xDF, 0xE5, 0x11C, 0x11D, 0x160, 0x161)) + "\n")
    out.append(f"cover {widget(word(mode + 0x100))}\n")
    for at in 0x104, 0x108:
        if word(mode + at):
            out.append(f"picture {widget(word(mode + at))} {word(word(mode + at) + 0x12C)}\n")
    if skip:
        out.append(f"skip {label(skip)}\n")
    for i, line in enumerate(lines):
        if all_of_it or byte(word(line) + 0x85):
            subtitle = byte(line + 0x15) if byte(line + 0x14) or wide_at(word(word(line) + 0xF8)) else 0     # left as it was before the line's first name
            out.append(f"{i} {byte(line + 0xC)}{byte(line + 0x14)}{subtitle} {words_at(line + 0x10, 1)} {label(word(line))} | {label(word(line + 4))}\n")
    game = word(GAME)
    asked = [text_at(word(game + o)) for o in (0x288, 0x29C, 0x2B0)] if byte(game + 0x284) else []
    if asked or byte(game + 0x2F8):
        out.append(f"asked {asked} {byte(game + 0x2DC)} '{text_at(word(game + 0x2FC))}'\n")
    uc.mem_write(game + 0x284, b"\0")
    uc.mem_write(game + 0x2F8, b"\0")


def steps(count, seconds, all_of_it=0):
    for i in range(count):
        call(word(word(mode) + 8), mode, floats=(bits(seconds),))
        call(0x449BE8, word(MENUS), 0)
        looks(all_of_it and i == count - 1)


def starts():
    call(0x25E790, mode)
    looks(False)


def stop_at(place):
    """No name of the game has one, but the original looks for it: the lowest line goes no higher than that."""
    if last := word(mode + 0x15C):
        put(last + 0x10, bits(place))


def covers():
    """As the scenes ask for it before the next: black comes over all, and the names wait for it."""
    uc.mem_write(mode + 0x11C, b"\1\0")
    put(mode + 0x120, 0)


def script(finished_before, text):
    uc.mem_write(word(GAME) + 0x1803, bytes([finished_before]))
    sc.file("s.lc", text)
    sc.run("s.lua")
    asked = word(GAME) + 0x2F8
    out.append(f"asks {byte(asked)} '{text_at(word(asked + 4))}' " + "".join(str(byte(mode + o)) for o in (0xDD, 0xDE, 0xF8)) + "\n")
    uc.mem_write(asked, b"\0")


def finished_said(name):
    """What the file's settings say; -1: nothing."""
    said, section = allocate(4), allocate(4)
    put(said, 2)
    put(section, word(word(name_id("SETTINGS")) + 0x10))
    call(0x1EDC10, word(GAME) + 0x428, section, name_id(name), said, 0)
    return -1 if byte(said) == 2 else byte(said)


def writes_file():
    if arg(0) != word(GAME) or word(arg(2)) or word(arg(2) + 4) or arg(3):
        raise SystemExit("the original writes the file in another way")
    written.append(arg(1))
    return 0


written = []


def finishes(text):
    """What scripts can say of a finished game; that the file is written is only told."""
    written.clear()
    sc.file("s.lc", text)
    sc.run("s.lua")
    asked = word(GAME) + 0x2F8
    out.append(f"asks {byte(asked)} '{text_at(word(asked + 4))}' {byte(word(GAME) + 0x1803)} {finished_said('GAME_COMPLETED')} {finished_said('CreditsNotSeenAfterUnlocked')} {written}\n")
    uc.mem_write(asked, b"\0")


def loading(on):
    uc.mem_write(word(GAME) + 0x1340, bytes([on]))


ms.COMMANDS.update({"credits": makes, "credits_enter": enters, "credits_leave": leaves, "credits_step": steps, "credits_start": starts, "credits_stop": stop_at, "credits_cover": covers, "credits_script": script, "credits_loading": loading, "credits_finish": finishes})

# What the game has by then: the pictures' names, and what the level says of the credits.
OF_THE_GAME = (b"for _, name in ipairs({'WhiteSquare', 'Background', 'Circle_Logo'}) do GUI.AddSpriteSheetItem(name, 'faces', {TextureWidth = 64, TextureHeight = 32, UPixelScale = 16, VPixelScale = 8}) end "
               b"CurrentScenario = {OnCreditsEnter = function() print('they begin') end, OnCreditsExit = function() print('they are left') end}")
LETTERS = "abcdefghij klmnopqrstuvwxyz ABCDEF.-éñ"
COMPANIES = "Nintendo and Mercury Steam Entertainment", "Nintendo et Mercury Steam Entertainment"


# The way out of the game, by scripts, for a file that was never finished, and then for one that was.
FINISHES = [b"print(Game.IsGameCompleted(), Game.GetGameCompletedOnRidleyDead())", b"Game.SetGameCompletedOnRidleyDead(Game.IsGameCompleted())", b"Game.SetGameCompletedOnRidleyDead(true) print(Game.GetGameCompletedOnRidleyDead())",
            b"Game.SetGameCompletedOnRidleyDead(false)", b"Game.SaveGameComplete()", b"print(Game.IsGameCompleted(), Game.GetGameCompletedOnRidleyDead())", b"Game.SetGameCompletedOnRidleyDead(Game.IsGameCompleted())",
            b"Game.GoToMainMenu()", b"Game.SaveGameComplete()", b"GUI.MainMenuGoToState(28) Game.SetGameCompletedOnRidleyDead(false)"]


def drawn_names(rng, count, with_end):
    for i in range(count):
        kind = rng.choice(("100", "010", "001", "000", "000", "000", "000"))[1:] if i < count - with_end else "end"
        text = "".join(rng.choice(LETTERS) for _ in range(rng.choice((1, 5, 12, 20, 40)))).strip() or "x"
        if kind != "end" and rng.random() < 0.12:
            text = rng.choice((*COMPANIES, "© 2017 somebody", f"by {COMPANIES[0]}."))
        title, subtitle = {"end": (0, 0), "00": (0, 0), "10": (1, 0), "01": (0, 1)}[kind]
        yield text, (int(kind == "end"), title, subtitle)


def commands():
    rng = random.Random("credits")
    yield ("new",)
    yield "file", "gui/scripts/guimanager.lc", ms.MANAGER
    yield ("start",)
    yield "file", "t.lc", OF_THE_GAME
    yield "run", "t.lua"
    for text in FINISHES:
        yield "credits_finish", text
    # Each a run of its own: how many names, how many of these after the end, at the game's end, can be skipped, and how it goes on.
    for i in range(26):
        count, with_end = rng.choice(((0, 0), (1, 1), (3, 1), (12, 2), (30, 1), (30, 1), (60, 3), (20, 0)) if i % 4 != 3 else ((1, 1), (3, 1))) if i else (60, 2)
        at_end, skippable = int(i % 4 != 3), int(rng.random() < 0.7)
        level = ("", "") if i % 5 == 4 else ("c10_samus", rng.choice(("s110_surfaceb", "")))
        colors = " ".join(str(round(rng.random(), 3)) for _ in range(9))
        yield "credits", *level, colors, rng.choice((0.0, 0.5, 2.5)), int(rng.random() < 0.4), *(part for text, flags in drawn_names(rng, count, with_end) for part in (text.encode("utf-16-le").hex(), "".join(map(str, flags))))
        yield "credits_script", int(skippable), rng.choice((b"Game.ShowEndGameCredits()", b"Game.ShowEndGameCredits(true)", b"Game.ShowEndGameCredits(false)", b"Game.ShowCredits()", b"print(Game.IsCreditsDisabled())"))
        yield "credits_enter", at_end, skippable
        if i % 6 == 1:
            yield "credits_loading", 1
            yield "credits_step", 2, 0.03125
            yield "credits_loading", 0
        if i % 8 == 3:
            yield ("credits_cover",)
        for _ in range(rng.choice((3, 6, 14)) if i and at_end else 14):
            yield "credits_step", rng.choice((1, 7, 40, 90)), rng.choice((0.0333333, 0.0333333, 0.0166667, 0.1, 0.0)), 1
            what = rng.random()
            if what < 0.45:
                yield ("credits_start",)
            if what < 0.2:
                yield "credits_step", rng.choice((1, 20)), 0.0333333
                yield ("credits_start",)
            if 0.45 < what < 0.55 and i % 2:
                yield "credits_stop", round(rng.uniform(0.2, 1.1), 3)
        if rng.random() < 0.7:
            yield "credits_step", 90, 0.0333333, 1
        yield ("credits_leave",)


if __name__ == "__main__":
    stand_in({**SCENES, 0x26C330: writes_file})
    ms.compare(commands(), False)
