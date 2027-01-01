#!/usr/bin/env python3
"""The window that says something or asks, in the menu of play, ours against the original's: its 18 widgets as the menu makes them (0x45648C) from your own dump (MSR_DUMP), and how it is laid
out around a text of any size (0x48D844). How a script opens it (0x2290DC, 0x454150), how it comes, stays and goes (0x48A604, 0x492BC8, 0x48EE24), what A and B do before, during and after that
(0x479B70, 0x44F824), and that the answer's function is called, which here asks the next question. The same window for a new tank, a new ability and those
that bring their own texts (0x23DF28, 0x240798, 0x240690, 0x236C40, 0x495264, 0x49A388, 0x487470; an item that is taken, 0x3AC664, sounds once its page has closed, 0x46FEAC): its flash, when its button comes (0x4887A8), and the three texts in a row. When play counts the time that was played (0x2513FC): not while the window is there, nor in a cutscene that can be skipped or whose main actor is in an action that repeats (0x59C40C, 0x59CCC8). The end of the mode's step is left out by a pause.

Stood in for as in hud.py, but for the window's own step; and the panels' lock, the pieces of music, and Aeion and the change of the room's setup with the Scan Pulse, of which what is asked for is compared. An ability leads to the page for what is new,
whose coming closes the window (0x49E3F4); B leads out of it. The page and what comes with it (0x49C84C) are compared in new_item_pages.py. No side has fonts, so a text has no size here. Run by the test ledger (docs/testing.md)."""
import random
import struct

import hud
import ingame_menu as im
import menu_scripts as ms
import status_page as sp
from hud import bits
from ingame_menu import look, menu
from menu_scripts import CUTSCENES, GAME, allocate, arg, call, out, put, sc, text_at, uc, word

BOX = "USSEF.USMComposition"
PARTS = hud.COUNTS + "DNAFlare", "USSEF", BOX, *(f"{BOX}.USM{part}" for part in ("TL", "TR", "BL", "BR", "T", "B", "L", "R", "M", "ABase", "AIconA", "AIconB", "BBase", "BIconA", "BIconB", "LH", "LM"))
SIZE = allocate(8)


def shown():
    look(*PARTS)
    at = menu()
    on = "".join(str(uc.mem_read(at + o, 1)[0]) for o in (0x25D4, 0x25DC, 0x25E4))
    out.append(f"kind {im.signed(word(at + 0x25D8))} {word(at + 0x25E8)} {word(at + 0x262C):08x} {uc.mem_read(word(GAME) + 0x1840, 1)[0]} '{asked_for['checkpoint']}' '{asked_for['setup']}'\n")
    out.append(f"message {on} {word(at + 0x25E0):08x} {word(at + 0x25EC) & 0x101:x} {word(at + 0x14C)} {uc.mem_read(word(0x76F32C) + 0xEE0, 1)[0]} "
               f"'{text_at(word(at + 0x2604))}' '{text_at(word(at + 0x2618))}'\n")
    out.append(hud.lock_of(at))
    for button in at + 0x2294, at + 0x232C:
        out.append(f"button {word(button + 0xC) & 0xFFFF:x} {word(button + 0x10):08x}\n")


def lay_out(wide, high):
    uc.mem_write(SIZE, struct.pack("<2f", wide, high))
    call(0x48D844, menu(), SIZE)
    shown()


def steps(count):
    for _ in range(count):
        before = len(out)
        call(0x49DFDC, menu(), floats=(bits(0.0625),))
        out[before:] = sorted(out[before:], key=lambda line: line.startswith("mode "))   # ours tells the mode asked for after the step
        shown()


over_and_over = hud.plays


def plays():
    """The two sounds of the answers are played once."""
    if text_at(word(word(arg(3)))) in ("gui/hud_energytuto.wav", "gui/hud_typingtext.wav", "actors/samus/lifealarm_000.wav", "actors/samus/lifealarm_01.wav"):
        return over_and_over()
    volume = f" {ms.as_g(ms.arm.UC_ARM_REG_S0)}" if text_at(word(word(arg(3)))) == "gui/hud_nodna.wav" else ""
    out.append(f"call 16c948 {ms.sound_told(None)}{volume}\n")
    return 0


asked_for = {"checkpoint": "", "setup": ""}


def fades_sound():
    uc.mem_write(arg(0) + 0x1840, bytes([arg(1)]))
    return 0


def keeps():
    asked_for["checkpoint"] = text_at(word(arg(1)))
    sp = uc.reg_read(ms.arm.UC_ARM_REG_SP)
    if text_at(word(arg(2))) or (arg(3), *(word(sp + 4 * i) for i in range(4))) != (1, 0, 1, 0, 1):
        raise SystemExit("the original keeps a checkpoint in another way than ours")
    return 1


def changes_setup():
    area, setup = (text_at(word(word(arg(i)))) for i in (1, 2))
    asked_for["setup"] = f"{area} {setup} {arg(3)} {word(uc.reg_read(ms.arm.UC_ARM_REG_SP))}"
    return 0


def make():
    hud.STANDS.update({0x270AB0: fades_sound, 0x1802E0: keeps, 0x2DF470: changes_setup})
    hud.STANDS.update(dict.fromkeys((0x49C84C, 0x1E7F4C, 0x57ADB4, 0x15454C, 0x4984F8), lambda: 0))
    del hud.STANDS[0x48A604]
    hud.STANDS[0x16C948] = plays
    hud.make()
    sp.stand_in()
    hud.aeion(0, 1000, 0)                                # only here, as filling it up is stood in for: the page reads it, and ours can do without
    sc.CALLED[0x1B237C] = hud.stops                      # of what plays() here gives out


MODE, TAKE, CLOCK, MAIN, WHO, ACTION = allocate(0x70), allocate(0x110), allocate(0x20), allocate(0x38), allocate(0x1C8), allocate(8)
for address in 0x1802CC, 0x5E1160, 0x19B2E4, 0x3E0F28:       # the free camera, the mode's sounds, the calls that were put off
    sc.CALLED[address] = lambda: 0
    uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=address, end=address)


sc.CALLED[0x1D83EC] = lambda: ACTION                         # what the main actor does
uc.hook_add(sc.UC_HOOK_CODE, sc.at_call, begin=0x1D83EC, end=0x1D83EC)


def counts(microseconds, plays_a_cutscene, may_be_skipped=1, at_its_end=0, played=12.0):
    """One step of INGAME, paused, over so much time. The main actor's action goes round at its end (1), stays (2) or is followed by another."""
    uc.mem_write(MODE, bytes(0x70))
    put(MODE, 0x6CBD88)
    put(MODE + 0x60, word(im.INGAME + 0x60))
    uc.mem_write(MODE + 0x1D, b"\1")
    uc.mem_write(TAKE + 0xF4, bytes([plays_a_cutscene]))
    hud.scene["cutscene"] = may_be_skipped                   # what 0x59C40C says
    put(TAKE + 0x100, MAIN)
    put(MAIN, WHO)
    put(WHO + 0x15C, WHO)
    uc.mem_write(ACTION + 4, bytes([at_its_end]))
    put(word(CUTSCENES), TAKE, 0)
    put(CLOCK + 0x18, microseconds, 0)
    put(0x76F368, CLOCK)
    put(word(GAME) + 0x3B0, bits(played))
    call(0x2513FC, MODE, floats=(bits(0.0625),))
    hud.scene["cutscene"] = plays_a_cutscene
    out.append(f"played {word(word(GAME) + 0x3B0):08x}\n")


def item_tells(text, then):
    """As an item that is taken does (0x3AC664), which has a sound once its page has closed (+0x2630)."""
    call(0x49A388, menu(), sc.string_of(text), call(0x1912A8, sc.SCRATCH + 0xC0, sc.text_in(sc.SCRATCH + 0x500, then.encode())), 1, 0, 0, 0, 0, 0)


ms.COMMANDS.update({"message_item": item_tells, "message_new": lambda name: put(menu() + 0x2460, word(ms.name_id(name))), "message_counts": counts, "message_hud": make, "message": shown, "message_fit": lay_out, "message_steps": steps,
                    "hud_play": lambda: (call(0x470424, menu()), None)[1]})

ANSWERS = b"""Answers = {}                                         -- a function is found by a table's name and its own
function Answers.Yes() print('yes') end
function Answers.No(...) print('no', select('#', ...)) end
function Answers.Next() print('next'); GUI.LaunchMessage('Second', '', 'Answers.No') end"""


PAGES = b"""guicallbacks = {}
function guicallbacks.SetAudioForPickable() print('sound'); Game.SetMusicAndSoundsInMenu(true) end
function guicallbacks.GoToStateItemSpecialAbilities() print('page of abilities'); Game.GoToStateItemSpecialAbilities() end
function Answers.Page() print('page'); Game.GoToStateItemStatus() end"""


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
    # A seal wants DNA and she has none: the counter's light blinks until the window goes, whether it is answered at once or late.
    for waits in 1, 5, 9, 40, 90:
        number += 1
        yield "file", f"asks_{number}.lc", b"GUI.LaunchMessage('#GUI_USEDNA_CANNOTUSE', 'Answers.Yes', '')"
        yield "hud_hums",
        yield "run", f"asks_{number}.lua"
        yield "message",
        yield "message_steps", waits
        yield "ingame_press", "a"
        yield "message_steps", 24
    for yes, no in ("Yes", "No"), ("", "No"), ("Yes", ""), ("", ""), ("Next", "No"), ("Missing", "Yes"), ("Next", "Next"):
        yes, no = (name and f"Answers.{name}" for name in (yes, no))
        for before, then in ("", "a"), ("", "b"), ("a", "b"), ("b", "a"), ("ba", ""):
            number += 1
            if before:
                yield "hud_hums",                            # which each window stops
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
            for time, *cutscene in (33333, 0), (999999, 0), (1000001, 0), (4000000, 0), (33333, 1, 0, 0), (33333, 1, 0, 1), (4000000, 1, 0, 2), (33333, 1, 1, 2), (33333, 1):
                yield "message_counts", time, *cutscene
    yield "message_steps", 4                                 # a cutscene plays: the HUD goes, and the window with it
    yield "message_counts", 33333, 0
    yield "message_steps", 40
    yield "hud_play",
    yield "message_steps", 24
    yield "file", "guicallbacks.lc", PAGES
    yield "run", "guicallbacks.lua"
    news = [f"{how}('News {i}', '{then}')" for i, (how, then) in enumerate((how, then) for how in ("ItemAdquired", "PowerUpAdquired", "AbilityAdquired")
                                                                         for then in ("Answers.Yes", "Answers.Next", "Answers.Page"))]
    for asks in *news[:6], "Sequence(1)", "Sequence(4)", *news[6:], "Item", "PowerUpAdquired('News', 'Answers.Page')", "Item", "Sequence(4)":
        number += 1
        if "PowerUp" in asks or "Ability" in asks:           # which close by the page alone
            asks = asks.replace("Answers.Yes", "Answers.Page").replace("Answers.Next", "Answers.Page")
        yield "hud_hums",
        if asks == "Item":
            yield "message_item", "An item", "Answers.Page"
        else:
            yield "file", f"asks_{number}.lc", f"GUI.LaunchMessage{asks}".encode()
            yield "run", f"asks_{number}.lua"
        yield "message",
        yield "message_new", "ITEM_SPECIAL_ENERGY_SCANNING_PULSE" if "(4)" in asks else "ITEM_MORPH_BALL"
        for _ in range(3 if "(4)" in asks else 1):
            yield "message_steps", rng.randrange(1, 7)
            yield "ingame_press", rng.choice("ab")           # too early: kept until it is there, where nothing can be pressed yet
            yield "message_steps", rng.randrange(8, 80)
            yield "ingame_press", "a"
            yield "message_steps", 1
            yield "ingame_press", "b"
            yield "message_steps", 210
            yield "ingame_press", "a"
            yield "message_steps", 9
        yield "message_steps", 12
        yield "status_text", 1, 20                           # out of the page that an ability leads to, once its text is read
        yield "ingame_press", "a"
        yield "ingame_press", "b"
        yield "message_steps", 24


if __name__ == "__main__":
    ms.compare(commands(), True)
