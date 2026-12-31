#!/usr/bin/env python3
"""The end of the credits, ours (src/game/engine/credits_ending.cpp) against the original's: a script asks for them with a picture, a time and a mode (0x234A08), the picture is chosen by both and kept for the gallery, or one is
known already (0x263218, 0x5A4018, 0x262C88), and its steps are played (0x25EA80, 0x260AC4, 0x261B14), with the names gone through or passed over with START (0x25E790), to the button that ends it and the way out (0x26392C).
After each step what the mode keeps of it, the three lines, who is in it, what he plays and since when, the parts of the model, the camera's file with what it is played with, the music and the fades are compared.

As in credits_scenes.py, whose stand-ins these are, and besides: the actions have made-up lengths, their time goes on by each step of whom they move, the camera's own step says only that it came, and which file films it is kept
with its options. The lengths are none that a number of the steps makes, as ours goes on there
and the original not (docs/fixes.md); credits_in_play has such a one. The model that is chosen isn't compared, as nobody has one here: credits_in_play has it, and this test that the original asks for the one of the same table. Run by the test ledger (docs/testing.md)."""
import random
import struct

import credits_names as names
from credits_names import bits, byte, words_at
import credits_scenes as scenes
from credits_scenes import entities, id_at, lengths, zeros
import menu_scripts as ms
from menu_scripts import GAME, arg, call, out, put, sc, text_at, uc, word
from unicorn import arm_const as arm

BOARD = 0x428
OPTIONS = {0x70882C: "ManuallyControlled", 0x70827C: "ExitInterpTime", 0x70863C: "InitInterpTime", 0x708288: "ExitWantsToForceEntitiesInFOV", 0x708B5C: "RawChange", 0x707E38: "AnimID", 0x707E34: "AnimationPath",
           0x70820C: "Duration", 0x708278: "ExitInterpStoringValues", 0x708618: "IniFrame", 0x70880C: "LoopAnim", 0x708BA4: "ReplaceCurrentCameraAnimation", 0x708BAC: "ResetInterpOnPossess"}
OTHERS = {0x708CF4: "SETTINGS", 0x708354: "FullBody", 0x707E2C: "ANIMATED"}
MODELS = {0: "Gravity", 1: "Gravity", 2: "Zero", 3: "Justin", 4: "Justin", 5: "JustinBailey", 6: "Fusion", 7: "Fusion", 8: "Fusion"}   # by the picture's number, as in tests/world/credits_in_play_probe.cpp
REWARDS = [f"reward{mode}{which}{part}" for mode in ("normal", "hard", "fusion") for which in ("01", "02", "03") for part in ("init", "loop")]
ACTIONS = ["creditsruninit", "creditsrun", "creditsrunend", "rest", "go", *REWARDS]
CAMERA_STEPS, PRESSED = scenes.OVER + 0x24, scenes.OVER + 0x28
filmed, pressed, action_at = [], [False], {}


def camera_steps():
    out.append(f"camera steps {uc.reg_read(arm.UC_ARM_REG_S0):08x}\n")
    return 0


def is_pressed():
    """Any button of any pad."""
    if (arg(2), arg(3), word(uc.reg_read(arm.UC_ARM_REG_SP))) != (0xFFFFFFFF, 0, 0xFD):
        raise SystemExit("the original asks for another button")
    return int(pressed[0])


def action_in():
    its = entities[arg(0)]
    if id_at(arg(1)) != "FullBody" or not its["action"]:
        return 0
    if its["action"] not in action_at:
        action_at[its["action"]] = at = zeros(0x100)
        put(at + 0x20, word(name_at[its["action"]]))
    at = action_at[its["action"]]
    put(at + 0x10, bits(lengths[its["action"]]))
    return at


def seconds_in():
    uc.reg_write(arm.UC_ARM_REG_S0, bits(entities[arg(0)]["time"]))
    return 0


def films():
    """What the camera makes of the options (0x2EA308)."""
    if arg(0) != scenes.eye["part"] or arg(2) or words_at(word(uc.reg_read(arm.UC_ARM_REG_SP)), 2) != "00000000 00000000":
        raise SystemExit("the original films around someone")
    first, count, data = word(arg(1)), word(arg(1) + 4), word(arg(1) + 0x30 + 0x14)
    says = {}
    for i in range(count):
        name, at, kind = word(first + 12 * i), data + word(first + 12 * i + 4), chr(byte(first + 12 * i + 8))
        says[hashes[name]] = {"b": lambda: byte(at), "f": lambda: word(at), "i": lambda: ms.signed(word(at)), "s": lambda: text_at(at)}[kind]()
    file = id_at(arg(3))
    if set(says) != set(OPTIONS.values()) or says["AnimationPath"] != file or not file.endswith(f"/{says['AnimID']}.bccam") or says["IniFrame"] or not says["ReplaceCurrentCameraAnimation"] or says["ExitWantsToForceEntitiesInFOV"]:
        raise SystemExit(f"the original films otherwise: {says}")
    filmed[:] = [f"filmed {file} " + "".join(str(says[name]) for name in ("ManuallyControlled", "RawChange", "ExitInterpStoringValues", "LoopAnim", "ResetInterpOnPossess"))
                 + "".join(f" {says[name]:08x}" for name in ("ExitInterpTime", "InitInterpTime", "Duration")) + "\n"]
    return 0


def chooses_model():
    number = struct.unpack("<h", uc.mem_read(names.mode + 0xEE, 2))[0]
    wanted = MODELS[number] if number >= 0 else None
    if wanted and text_at(word(arg(1))) != wanted:
        raise SystemExit(f"the original shows {text_at(word(arg(1)))} in picture {number}")
    return 0


def takes_text():
    """A line's text (0x5855F4), whose glyphs the label asks for."""
    put(arg(0) + 0x90, len(names.wide_at(arg(1))) // 4)
    return 0


names.stand_in({0x5855F4: takes_text, CAMERA_STEPS: camera_steps, PRESSED: is_pressed, 0x1D83EC: action_in, 0x1D8414: seconds_in, 0x2EA308: films, 0x402D68: chooses_model, 0x18267C: lambda: 0})
hashes, name_at = {}, {}


# --- the commands ---

def sets_up(numbers, hard, fusion, unlocked, locked, actions):
    between, fade, to_fade, wait, zero, helmet, press, played = map(float, numbers.split())
    put(names.SETTINGS + 0x48, bits(between), bits(fade))
    put(names.SETTINGS + 0x54, *map(bits, (to_fade, wait, zero, helmet, press)))
    game = word(GAME)
    put(game + 0x3B0, bits(played))
    uc.mem_write(word(ms.TEXTS) + 0x3D, b"\1")         # started, with no texts: a key comes out as itself
    uc.mem_write(game + 0x1859, bytes([fusion]))
    uc.mem_write(game + 0x185B, bytes([hard]))
    for at, name in {**OPTIONS, **OTHERS}.items():
        call(0x1B2D94, at, ms.text_in(sc.SCRATCH, name.encode()))
        hashes[word(word(at) + 0x10)] = name
    uc.mem_write(game + BOARD + 0x7C, b"\0")
    call(0x1433CC, game + BOARD)
    if unlocked >= 0:
        call(0x1DB444, game + BOARD, holds(hash_of("SETTINGS")), ms.name_id("SuitsUnlocked"), holds(unlocked))
        uc.mem_write(entry() + 8, b"u")
    uc.mem_write(game + BOARD + 0x7C, bytes([locked]))
    lengths.clear()
    given = actions.split()
    lengths.update({name: scenes.rounded(float(seconds)) for name, seconds in zip(given[::2], given[1::2])})
    name_at.update({name: ms.name_id(name) for name in lengths if name not in name_at})
    filmed.clear()
    put(scenes.eye["part"], zeros(0x80))
    put(word(scenes.eye["part"]) + 0x54, CAMERA_STEPS)
    put(word(word(word(ms.DEVICES))) + 0x1C, PRESSED)
    fades(0, 0, 0)


def fades(is_out, waits, runs):
    fade = word(GAME) + 0x75C
    if not rectangle:
        rectangle.append(zeros(0x118))
    put(fade, rectangle[0])
    uc.mem_write(fade + 5, bytes([waits]))
    uc.mem_write(fade + 0x24, bytes([is_out]))
    uc.mem_write(rectangle[0] + 0xE4, bytes([runs]))


rectangle = []


def looks():
    mode = names.mode
    there, kept = 0, 0
    if value := unlocked():
        there, kept = 1, value[0]
    step = byte(mode + 0x168)
    flags = "".join(str(byte(mode + o)) for o in range(0xE7, 0xEE))
    out.append(f"ending {flags[:5]} {flags[5:]} {byte(mode + 0xF8)}{byte(mode + 0xE5)}{byte(mode + 0x124)} {struct.unpack('<h', uc.mem_read(mode + 0xEE, 2))[0]} {words_at(mode + 0x30, 1)} {words_at(mode + 0x20, 1)}"
               + (f" {ms.signed(word(mode + 0x12C))} {words_at(mode + 0x130, 1)}" if step else "")
               + f" step {step} scene {ms.signed(word(mode + 0x114))} unlocked {there} {kept:x} cover {words_at(word(mode + 0x100) + 0x7C, 1) if word(mode + 0x134) else 'bf800000'}\n")
    for at in 0x134, 0x138, 0x13C:
        if line := word(mode + at):
            out.append(f"line {names.label(line)} {ms.signed(word(line + 0x190))} {ms.signed(word(line + 0x194))}\n")
    if step:
        out.append(f"alone {entities[word(mode + 0x128)]['name'] if word(mode + 0x128) else 'nobody'}\n")
    out.extend(filmed)


def hash_of(name):
    return word(word(ms.name_id(name)) + 0x10)


def holds(value):
    at = ms.allocate(4)
    put(at, value)
    return at


def entry():
    """Where the section has the value's name, or 0; without making either."""
    its = holds(hash_of("SETTINGS"))
    if not call(0x143368, word(GAME) + BOARD, its):
        return 0
    section = call(0x1C5428, word(GAME) + BOARD, its)
    return next((at for at in range(word(section + 4), word(section + 4) + 12 * word(section + 8), 12) if word(at) == hash_of("SuitsUnlocked")), 0)


def unlocked():
    at = entry()
    if not at:
        return None
    if byte(at + 8) != ord("u"):
        raise SystemExit("the original keeps the pictures otherwise")
    return [word(word(call(0x1C5428, word(GAME) + BOARD, holds(hash_of("SETTINGS"))) + 0x48) + word(at + 4))]


def enters(at_end, known):
    if known >= 0:
        uc.mem_write(names.mode + 0xEE, struct.pack("<H", known))
    uc.mem_write(names.mode + 0xDD, bytes([at_end]))
    call(0x263218, names.mode, ms.string_of("INGAME" if at_end else "MAINMENU"))
    looks()


def steps(count, seconds, x, press):
    mode = names.mode
    for i in range(count):
        pressed[0] = press and i == count - 1
        if byte(mode + 0xDD):
            scenes.steps(1, seconds, x, x)
        else:
            call(word(word(mode) + 8), mode, floats=(bits(seconds),))
            call(0x449BE8, word(ms.MENUS), 0)
        looks()
        for its in sorted(scenes.entities_there(), key=lambda each: each["name"]):
            if "rewards" in its["name"]:
                out.append(f"{its['name']} {its['seen']} {''.join(str(its['parts'][p]) for p in scenes.PARTS)}\n")
    pressed[0] = False


def starts():
    call(0x25E790, names.mode)
    looks()


def leaves():
    call(0x26392C, names.mode, ms.string_of("INGAME"))
    looks()


ms.COMMANDS.update({"ending_set_up": sets_up, "ending_fade": fades, "ending_enter": enters, "ending_step": steps, "ending_start": starts, "ending_leave": leaves})


def commands():
    rng = random.Random("ending")
    yield ("new",)
    yield "file", "gui/scripts/guimanager.lc", ms.MANAGER
    yield ("start",)
    yield "file", "t.lc", names.OF_THE_GAME
    yield "run", "t.lua"
    ZERO, HELMET = 14400.0, 21600.0
    for i in range(50):   # first each picture by its mode and its time, twice: after the names, and with these passed over
        drawn = i >= 18
        passed_over = i % 2 == 1
        with_end = [("x", (1, 0, 0))]
        lines = [("one", (0, 0, 0))] * 12 + with_end if passed_over else with_end
        yield "credits", "c10_samus", "s110_surfaceb", " ".join(str(round(rng.random(), 3)) for _ in range(9)), 0.1, 0, *(part for text, flags in lines for part in (text.encode("utf-16-le").hex(), "".join(map(str, flags))))
        yield "scene_set_up", rng.choice((0.0, 0.1)), rng.choice((0.0, 0.15)), 0.1
        time = rng.choice((0.0, 59.9, 3599.5, 7325.0, ZERO, ZERO + 0.01, HELMET, HELMET + 0.01, 35999.99, 360123.0, round(rng.uniform(0, 60000), 2)))
        hard, fusion = ((0, 0), (1, 0), (0, 1), (1, 1))[rng.choice((0, 0, 1, 1, 2, 2, 3))]
        if not drawn:
            hard, fusion = ((0, 0), (1, 0), (0, 1))[i % 9 // 3]
            time = ((HELMET + 0.01, 90000.0), (HELMET, ZERO + 0.01), (ZERO, 7325.0))[i % 3][i // 9]
        numbers = [rng.choice((0.0, 0.05, 0.1)), rng.choice((0.2, 0.4, 0.0)), rng.choice((0.0, 0.3)), rng.choice((0.0, 0.5)), ZERO, HELMET, rng.choice((0.0, 0.3)), time]
        yield ("ending_set_up", " ".join(map(str, numbers)), hard, fusion, rng.choice((-1, 0, 1, 0x1FF, 0x24)), int(i % 9 == 8),
               " ".join(f"{name} {rng.choice((0.11, 0.352, 0.807))}" for name in ACTIONS))
        for c in range(2):
            yield "scene_camera", f"cam{c}", scenes.a_file(rng)
        for number in range(3 if passed_over else rng.choice((1, 1, 2))):
            who = ", ".join(f"{{CharClass = '{name}', Path = 'actors/{name}.bmsad', Action = 'rest'}}" for name in rng.sample(("sone", "stwo", "mone"), 1 if number else 2))
            yield "scene_said", f"Game.AddCreditsDiorama('cam{number % 2}', 30, 20, {5 if passed_over else 0.1}, 'one', {who})".encode()
        known = rng.randrange(9) if drawn and i % 7 == 6 else -1
        asked = rng.choice(("true", "true", f"true, {rng.choice((-1, 100, 15000, 21600, 30000.5))}", f"true, {rng.choice((-1, 12345.6))}, '{rng.choice(('HARD', 'FUSION', 'NORMAL', ''))}'")) if i % 16 != 15 else "false"
        if not drawn:
            asked = "true"
        elif i % 8 in (3, 6):                        # as if in the other mode, by the script's word
            hard = fusion = 0
            asked = f"true, {rng.choice((ZERO, HELMET, 30000.5))}, '{'HARD' if i % 8 == 3 else 'FUSION'}'"
        yield "credits_script", 1, f"Game.ShowEndGameCredits({asked})".encode()
        at_end = int(not drawn or i % 13 != 12)
        yield "ending_enter", at_end, known
        if not at_end:
            yield "ending_step", 5, 0.0333333, 0, 1
            yield ("ending_leave",)
            continue
        stick = lambda: rng.choice((0, 0, 105))
        if passed_over:
            yield "ending_step", 32, 0.1, stick(), 0
            for _ in range(2):
                yield ("ending_start",)
            yield "ending_step", 2, 0.0333333, 0, 0
            for state in (0, 0, 1), (1, 0, 1), (1, 1, 0), (1, 0, 0):
                yield ("ending_fade", *state)
                yield "ending_step", 1, 0.0333333, 0, 0
            yield "ending_fade", 0, 0, 1
            yield "ending_step", 2, 0.0333333, 0, 0
            yield "ending_fade", 0, 0, 0
        else:
            yield "ending_step", 450, 0.01, stick(), 0    # the names go by, a pixel in each step
        for _ in range(rng.choice((9, 12, 4))):
            yield "ending_step", rng.choice((8, 15)), rng.choice((0.0333333, 0.0333333, 0.0166667, 0.1)), stick(), int(rng.random() < 0.3)
            if rng.random() < 0.3:
                yield ("ending_start",)
        yield "ending_fade", 1, 0, 0                 # if START passed over the names in between
        yield "ending_step", 70 if drawn else 110, 0.1, 0, 0
        yield "ending_step", 3, 0.0333333, 0, 1
        yield ("ending_leave",)


if __name__ == "__main__":
    ms.compare(commands(), False)
