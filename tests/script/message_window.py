#!/usr/bin/env python3
"""The window that says something or asks, in the menu of play, ours against the original's: its 18 widgets as the menu makes them (0x45648C) from your own dump (MSR_DUMP), and how it is laid
out around a text of any size (0x48D844). How a script opens it (0x2290DC, 0x454150), how it comes, stays and goes (0x48A604, 0x492BC8, 0x48EE24), what A and B do before, during and after that
(0x479B70, 0x44F824), and that the answer's function is called, which here asks the next question. When play counts the time that was played (0x2513FC): not while the window is there. The end of the mode's step is left out by a pause.

Stood in for as in hud.py, but for the window's own step. No side has fonts, so a text has no size here. Run by the test ledger (docs/testing.md)."""
import random
import struct

import hud
import ingame_menu as im
import menu_scripts as ms
from hud import bits
from ingame_menu import look, menu
from menu_scripts import CUTSCENES, GAME, allocate, arg, call, out, put, sc, text_at, uc, word

BOX = "USSEF.USMComposition"
PARTS = "USSEF", BOX, *(f"{BOX}.USM{part}" for part in ("TL", "TR", "BL", "BR", "T", "B", "L", "R", "M", "ABase", "AIconA", "AIconB", "BBase", "BIconA", "BIconB", "LH", "LM"))
SIZE = allocate(8)


def shown():
    look(*PARTS)
    at = menu()
    on = "".join(str(uc.mem_read(at + o, 1)[0]) for o in (0x25D4, 0x25DC, 0x25E4))
    out.append(f"message {on} {word(at + 0x25E0):08x} {word(at + 0x25EC) & 0x101:x} {word(at + 0x14C)} {uc.mem_read(word(0x76F32C) + 0xEE0, 1)[0]} "
               f"'{text_at(word(at + 0x2604))}' '{text_at(word(at + 0x2618))}'\n")
    for button in at + 0x2294, at + 0x232C:
        out.append(f"button {word(button + 0xC) & 0xFFFF:x} {word(button + 0x10):08x}\n")


def lay_out(wide, high):
    uc.mem_write(SIZE, struct.pack("<2f", wide, high))
    call(0x48D844, menu(), SIZE)
    shown()


def steps(count):
    for _ in range(count):
        call(0x49DFDC, menu(), floats=(bits(0.0625),))
        shown()


over_and_over = hud.plays


def plays():
    """The two sounds of the answers are played once."""
    if text_at(word(word(arg(3)))) not in ("gui/hud_ok.wav", "gui/hud_back.wav"):
        return over_and_over()
    out.append(f"not ported 16c948 {ms.sound_told(None)}\n")
    return 0


def make():
    del hud.STANDS[0x48A604]
    hud.STANDS[0x16C948] = plays
    hud.make()


MODE, TAKE, CLOCK = allocate(0x70), allocate(0x110), allocate(0x20)
for address in 0x1802CC, 0x5E1160, 0x19B2E4, 0x3E0F28:       # the free camera, the mode's sounds, the calls that were put off
    sc.CALLED[address] = lambda: 0
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


def counts(microseconds, plays_a_cutscene, played=12.0):
    """One step of INGAME, paused, over so much time."""
    uc.mem_write(MODE, bytes(0x70))
    put(MODE, 0x6CBD88)
    put(MODE + 0x60, word(im.INGAME + 0x60))
    uc.mem_write(MODE + 0x1D, b"\1")
    uc.mem_write(TAKE + 0xF4, bytes([plays_a_cutscene]))
    hud.scene["cutscene"] = plays_a_cutscene                 # what 0x59C40C says
    put(word(CUTSCENES), TAKE, 0)
    put(CLOCK + 0x18, microseconds, 0)
    put(0x76F368, CLOCK)
    put(word(GAME) + 0x3B0, bits(played))
    call(0x2513FC, MODE, floats=(bits(0.0625),))
    out.append(f"played {word(word(GAME) + 0x3B0):08x}\n")


ms.COMMANDS.update({"message_counts": counts, "message_hud": make, "message": shown, "message_fit": lay_out, "message_steps": steps})

ANSWERS = b"""Answers = {}                                         -- a function is found by a table's name and its own
function Answers.Yes() print('yes') end
function Answers.No(...) print('no', select('#', ...)) end
function Answers.Next() print('next'); GUI.LaunchMessage('Second', '', 'Answers.No') end"""


def commands():
    rng = random.Random("message")
    yield from ms.scripts_of_the_dump()
    yield "root_off",
    yield "message_hud",
    yield "message_counts", 20000, 0                         # at rest it doesn't
    yield "send", "IngameMenuRoot.IngameMenuComposition", 0
    yield "hud_life", 99, 99
    yield "hud_hears", ""
    yield "hud_play",
    yield "hud_steps", 24
    yield "message",
    for size in (0, 0), (0.2, 0.066666), (0.20000002, 0.06666601), (-1, -0.0), (0.7, 0.333333), (1, 1), (0.1975, 0.0625), (0.3, 0.05), (0.1, 0.2):
        yield "message_fit", *size
    for _ in range(400):
        yield "message_fit", rng.uniform(0.15, 0.8), rng.uniform(0.05, 0.5)
    yield "file", "answers.lc", ANSWERS
    yield "run", "answers.lua"
    for button in "ab":                                      # no window, nothing to answer
        yield "ingame_press", button
    number = 0
    for yes, no in ("Yes", "No"), ("", "No"), ("Yes", ""), ("", ""), ("Next", "No"), ("Missing", "Yes"), ("Next", "Next"):
        yes, no = (name and f"Answers.{name}" for name in (yes, no))
        for before, then in ("", "a"), ("", "b"), ("a", "b"), ("b", "a"), ("ba", ""):
            number += 1
            yield "file", f"asks_{number}.lc", f"GUI.LaunchMessage('Question {number}', '{yes}', '{no}')".encode()
            yield "run", f"asks_{number}.lua"
            yield "message",
            yield "message_counts", 33333, 0
            yield "message_steps", rng.randrange(1, 7)
            for button in before:                            # kept until it is there
                yield "ingame_press", button
            yield "message_steps", rng.randrange(6, 10)
            for button in then:
                yield "ingame_press", button
                yield "message_steps", rng.randrange(1, 9)
                yield "ingame_press", rng.choice("ab")       # as it goes, or in the next question
            yield "message_steps", 20
            yield "ingame_press", "b"
            yield "ingame_press", "a"
            yield "message_steps", 14
            for time, cutscene in (33333, 0), (999999, 0), (1000001, 0), (4000000, 0), (33333, 1):
                yield "message_counts", time, cutscene


if __name__ == "__main__":
    ms.compare(commands(), True)
