#!/usr/bin/env python3
"""The small scenes behind the names of the credits, ours (src/game/engine/credits_scenes.cpp) against the original's: a script puts them up (0x231264, 0x25D63C) with cameras out of drawn files (0x5E0F4C, 0x5E0EC4), and the mode
makes their actors (0x25F2E8), shows one scene after the other (0x25FD58, 0x260F18, 0x25FB4C), turns the actors with the stick (0x25DDCC, 0x52264C) and is left (0x26392C). What a script has said is compared, and after each step
the clock of the scenes, the cover, where the camera stands and what it sees, how the actors are turned, and of each that is shown where it is, its cannon, its parts, its cannon's color and by how much it was moved on.

The game's mode, Lua, the camera's file and the camera are the original's own. Stood in for, besides what credits_names.py names: the resources, the actor files and the making of an actor, whose parts are made up here; an actor's
own step; the lights of the level, the model that is chosen and the action that is played, which credits_in_play has. Run by the test ledger (docs/testing.md)."""
from pathlib import Path
import random
import struct
import sys

import credits_names as names
from credits_names import bits, byte, words_at
import menu_scripts as ms
from menu_scripts import allocate, arg, call, name_id, out, put, sc, text_at, uc, word
from unicorn import arm_const as arm

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "world"))
from made_cameras import a_file  # noqa: E402

SCENE, DRAWER, RESOURCES, CLASSES, SETTINGS = 0x76F360, 0x76F348, 0x76F2D8, 0x76F260, names.SETTINGS
YES, HEADER, AXIS, ALLOWED, GOT, LOST, OVER, CLASS = (ms.sc.RETURN + 0x300 + 4 * i for i in range(8))
SAMUS_MODEL, MANY_MODELS, METROID_CAMERA = 0x7913CC, 0x791340, 0x7912B4
NODES = {0x707F68: "C01_Missile_Ch", 0x707F6C: "C01_MuzzleClosed_Ch", 0x707F70: "C01_MuzzleOpened_Ch", 0x707F74: "C01_SuperMissile_Ch"}
PARTS = ["C01_BodyHelmet_Ch", "C01_Head_Ch", *NODES.values(), "body", "tail"]
REWARDS = {"REWARDS_SAMUS": "samusrewards", "REWARDS_ZERO_SAMUS": "samuszerorewards"}   # the two of the last picture, by their entities
cameras, entities, read, stick, eye, lengths = {}, {}, [], [0, 0], {}, {}   # lengths: of the actions, in seconds


def zeros(size):
    at = allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def fraction(position):
    """Of the stick's way, past the game's dead zone."""
    value = struct.unpack("<f", struct.pack("<f", min(position / 105, 1.0)))[0]
    return bits(0.0 if abs(value) < 0.21 else value)


def makes_entity():
    name = text_at(word(arg(1)))
    name = REWARDS.get(name, name)
    if uc.mem_read(arg(3), 1)[0] != 0x14:
        raise SystemExit("the original makes the actors otherwise")
    at = zeros(0x1C8)
    call_matrix(at + 0x64)
    its = {"name": name, "at": at, "seen": None, "parts": {p: int(name != "samusrewards" or p not in PARTS[:2]) for p in PARTS}, "color": "3e800000 3e800000 3e800000 3e800000", "moved": [], "held": 0, "action": "", "time": 0.0}
    entities[at] = its
    if name[0] != "n":
        its["updater"] = part = zeros(0x320)
        put(at + 0x160, part)
        entities[part] = its
        if name[0] != "p":
            held, item, model = zeros(0x1B4), zeros(0x100), zeros(0x40)
            put(part + 0x30, held)
            put(held + 0xF0, item)
            put(item + 0x44, model)
            put(part + 8, zeros(0x1C8))
            put(word(part + 8) + 0x160, part)
            entities[held] = entities[held + 0x10] = entities[item] = entities[model] = its
    if name[-1] != "x":
        part = zeros(0x140)
        put(part, zeros(0x80))
        put(word(part) + 0x54, MOVES)
        put(at + 0x15C, part)
        entities[part] = its
    return at


def call_matrix(at):
    put(at, *(bits(1.0) if i % 5 == 0 else 0 for i in range(16)))


def uses_class():
    name, path = text_at(word(word(arg(1)))), text_at(word(arg(2)))
    read.append(f"{name} {path}")
    return 1


def shows():
    entities[arg(0)]["seen"] = arg(1)
    return 0


def shows_part():
    entities[arg(0)]["parts"].update({name: arg(2) for name in [text_at(word(word(arg(1))))] if name in PARTS})
    return 0


def colors():
    if id_at(arg(1)) != "MP_SamusMtl00_31" or arg(2):
        raise SystemExit("the original colors something else than the cannon")
    entities[arg(0)]["color"] = words_at(arg(3), 4)
    return 1


def shows_model(what, wanted):
    def does():
        if arg(1) != wanted:
            raise SystemExit("the original hides a model")
        entities[arg(0)]["held"] |= what
        return 0
    return does


def is_a():
    kinds = {"s": (SAMUS_MODEL, MANY_MODELS), "m": (MANY_MODELS,)}
    return int(arg(1) in kinds.get(entities[arg(0)]["name"][0], ()))


def moves_on():
    its, by = entities[arg(0)], uc.reg_read(arm.UC_ARM_REG_S0)
    its["moved"].append(f"{by:08x}")
    its["time"] = rounded(its["time"] + real(by))
    return 0


def rounded(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def real(word_of_it):
    return struct.unpack("<f", struct.pack("<I", word_of_it))[0]


def plays():
    """An action that its class has begins anew; it says so."""
    its, name = entities[arg(0)], id_at(arg(1))
    if name not in lengths or arg(3) or word(uc.reg_read(arm.UC_ARM_REG_SP)):
        return 0
    if arg(2) & 2 or its["action"] != name:
        seconds = real(uc.reg_read(arm.UC_ARM_REG_S0))
        out.append(f"plays {name} {bits(seconds if seconds >= 0 else 0.12):08x} {arg(2):x}\n")
        its["action"], its["time"] = name, 0.0
    return 1


def goes():
    entities[arg(1)]["name"] = ""
    return 0


def axis():
    which = {0x400000: 0, 0x800000: 1}[arg(2)]
    uc.reg_write(arm.UC_ARM_REG_S0, fraction(stick[which]))
    return 0


def controller(what):
    def does():
        out.append(f"camera {eye['names'][arg(0)]} {what}\n")
        return 0
    return does


MOVES = OVER + 0x20
names.stand_in({YES: lambda: 1, HEADER: lambda: arg(0), AXIS: axis, MOVES: moves_on, GOT: controller("gets it"), LOST: controller("loses it"), OVER: lambda: eye["over"][arg(0)], CLASS: lambda: word(arg(0) + 0x20),
                0x1B17B8: lambda: cameras.get(text_at(word(word(arg(1)))), 0), 0x19B1B4: lambda: 0, 0x19B120: lambda: 0, 0x164658: lambda: 0, 0x144CE8: lambda: 1, 0x1802CC: lambda: eye["part"],
                0x18451C: uses_class, 0x17F530: lambda: 0, 0x1A8290: makes_entity, 0x184500: lambda: 0, 0x1D6480: shows, 0x18002C: goes, 0x1EB828: is_a, 0x402D68: lambda: 0, 0x1B6664: shows_model(1, 0),
                0x17334C: shows_model(2, 1), 0x553F20: shows_part, 0x586048: colors, 0x1A9420: lambda: 1, 0x1E1FF8: plays, 0x19B850: moves_on, 0x1353E8: lambda: METROID_CAMERA})


# --- the commands ---

def sets_up(first, comes, goes_by, *controllers):
    """The settings, a camera and what moves it: each is one that follows Samus from room to room or another, and may be over."""
    read.clear()
    entities.clear()
    cameras.clear()
    put(SETTINGS + 0x38, bits(goes_by), bits(comes))
    put(SETTINGS + 0x6C, bits(first))
    for at, name in NODES.items():
        call(0x1B2D94, at, ms.text_in(sc.SCRATCH, name.encode()))
    call(0x1B2D94, 0x708958, ms.text_in(sc.SCRATCH, b"MP_SamusMtl00_31"))
    for at, name in {0x7088FC: b"Model", 0x707FE0: b"CharClass", 0x708A74: b"Path", 0x707D40: b"Action"}.items():
        call(0x1B2D94, at, ms.text_in(sc.SCRATCH, name))
    call(0x1DD400, 0x771C54, identity())
    scene, things = zeros(0x300), zeros(0x40)
    put(scene + 0x210, things)
    put(things + 4, sc.ALLOCATOR)
    put(things + 0x10, zeros(8), 1, 1)
    drawer = zeros(0xD000)
    put(drawer + 0x9008, bits(1.0))
    put(scene + 0x230, drawer)
    put(DRAWER, drawer)
    put(SCENE, scene)
    put(RESOURCES, zeros(0x7C))
    objects = zeros(0x40)   # what is made of loaded files, a table
    put(objects + 8, call(0x18F964))
    put(objects + 0x14, zeros(4), 1, 1)
    put(0x76F338, objects)
    put(CLASSES, zeros(0x70))
    pad = word(word(ms.DEVICES))
    put(pad, zeros(0x40))
    put(word(pad) + 0x24, AXIS)
    seen_by, part = zeros(0xF0), zeros(0xC90)
    call(0x154CDC, seen_by)
    put(word(seen_by + 0xEC) + 0x64, bits(5 / 3))
    if not word(word(seen_by + 0xEC) + 0x114):
        put(word(seen_by + 0xEC) + 0x114, zeros(0xA8))   # what the graphics chip is given of it
    put(part + 0x30, seen_by)
    eye.update(part=part, object=seen_by, names={}, over={})
    before = 0
    put(part + 0x4C, sc.ALLOCATOR)
    for i, kind in enumerate(controllers):
        at, node, table = zeros(0x40), zeros(8), zeros(0x40)
        put(at, table)
        put(table + 8, CLASS)
        put(table + 0x18, GOT, LOST)
        put(table + 0x2C, OVER)
        put(at + 0x20, METROID_CAMERA if kind & 1 else 0x79A088)
        eye["names"][at], eye["over"][at] = i, kind >> 1
        put(node, at)
        put(before + 4 if before else part + 0x44, node)
        put(part + 0x40, i + 1)
        put(part + 0x48, node)
        before = node


def identity():
    at = allocate(64)
    call_matrix(at)
    return at


def camera(name, content):
    content = bytes.fromhex(content)
    held, table, made, data = zeros(0x38), zeros(0x40), zeros(0xC), allocate(len(content))
    uc.mem_write(data, content)
    put(table + 8, YES, YES, HEADER)
    put(held, table)
    put(held + 0x30, made, 4)
    call(0x551AA0, made, data)
    call(0x551A44, made)
    cameras[name] = held


def id_at(at):
    return text_at(word(word(at)))


def said(text):
    """What a script puts up, and all that is kept of it so far."""
    sc.file("s.lc", text)
    sc.run("s.lua")
    first, count = word(names.mode + 0x38), word(names.mode + 0x3C)
    for i in range(count):
        at = first + i * 0x7C
        out.append(f"scene {words_at(at, 12)} {id_at(at + 0x48)} {words_at(at + 0x4C, 6)}\n")
        for k in range(word(at + 0x34)):
            actor = word(at + 0x30) + k * 0x34
            out.append("actor " + ",".join(id_at(actor + 4 * j) for j in range(5)) + f",{text_at(word(actor + 0x14))} {words_at(actor + 0x28, 3)}\n")


def steps(count, seconds, x, y):
    stick[:] = x, y
    mode = names.mode
    for _ in range(count):
        call(word(word(mode) + 8), mode, floats=(bits(seconds),))
        call(0x449BE8, word(ms.MENUS), 0)
        for each in sorted(read):
            out.append(f"reads {each}\n")
        read.clear()
        out.append(f"clock {ms.signed(word(mode + 0x114))} {words_at(mode + 0x34, 1)} {words_at(mode + 0x118, 1)} {words_at(mode + 0x120, 1)} {byte(mode + 0x11C)}{byte(mode + 0x11D)} {words_at(word(mode + 0x100) + 0x7C, 1)}\n")
        out.append(f"turned {words_at(mode + 0x50, 16)}\n")
        view = word(eye["object"] + 0xEC)
        out.append(f"eye {words_at(eye['object'] + 0x28, 1)} {words_at(eye['object'] + 0x38, 1)} {words_at(eye['object'] + 0x48, 1)} {words_at(view + 0x44, 25)} {words_at(word(DRAWER) + 0x9008, 1)}\n")
        for i in range(word(mode + 0xAC)):
            its = entities[word(word(mode + 0xA8) + 4 * i)]
            has_model = its["name"][0] in "sm"
            out.append(f"{its['name']} {its['seen']} {words_at(its['at'] + 0x64, 16)}" + (f" {its['held']} {''.join(str(its['parts'][p]) for p in PARTS)} {its['color']}" if has_model else "") + "\n")
        for its in sorted(entities_there(), key=lambda each: each["name"]):
            if its["moved"]:
                out.append(f"moved {its['name']} {' '.join(its['moved'])}\n")
                its["moved"].clear()


def entities_there():
    return [its for at, its in entities.items() if at == its["at"]]


def leaves():
    call(0x26392C, names.mode, ms.string_of("INGAME"))
    out.append(f"left {sum(bool(its['name']) for its in entities_there())} {word(names.mode + 0x3C)}\n")


ms.COMMANDS.update({"scene_set_up": sets_up, "scene_camera": camera, "scene_said": said, "scene_step": steps, "scene_leave": leaves})


def a_scene(rng, cast):
    def one():
        name = rng.choice(cast)
        its = [f"CharClass = '{name}'", f"Path = 'actors/{name}.bmsad'", f"Action = '{rng.choice(('rest', 'go'))}'"]
        if rng.random() < 0.5:
            its.append(f"Model = '{rng.choice(('Default', 'Varia'))}'")
        if rng.random() < 0.7:
            its.append(f"Weapon = '{rng.choice(('Beam', 'Missile', 'SuperMissile', 'Super', '', 'None'))}'")
        if rng.random() < 0.5:
            its.append(f"HideNodes = '{rng.choice(('body', 'body|tail', 'tail|gone', '|body', 'body|', '', 'tail||body'))}'")
        for part in "RGB":
            if rng.random() < 0.5:
                its.append(f"GunColor{part} = {rng.choice(('1', '0', '0.5', '0.0005', '1.7', '1.7', '-0.25', '0.001', round(rng.random(), 3)))}")
        rng.shuffle(its)
        return "{" + ", ".join(its) + "}"
    numbers = [rng.choice((round(rng.uniform(0, 60), 2), 30)) for _ in range(2)]
    return f"Game.AddCreditsDiorama({', '.join([repr(rng.choice(('cam0', 'cam1', 'cam2', 'gone'))), *map(str, numbers), str(rng.choice((0.1, 0.4, 1, 0))), repr(rng.choice(('one', 'two'))), *(one() for _ in range(rng.choice((0, 1, 2, 4))))])})"


def commands():
    rng = random.Random("scenes")
    yield ("new",)
    yield "file", "gui/scripts/guimanager.lc", ms.MANAGER
    yield ("start",)
    yield "file", "t.lc", names.OF_THE_GAME
    yield "run", "t.lua"
    for i in range(70):
        yield "credits", "c10_samus", "s110_surfaceb", " ".join(["1"] * 9), 0.5, 0
        yield "scene_set_up", rng.choice((0.0, 0.2)), rng.choice((0.0, 0.15, 0.3)), rng.choice((0.0, 0.15, 0.3)), *(rng.choice((0, 1, 2, 3)) for _ in range(rng.choice((0, 1, 2, 3))))
        for c in range(3):
            yield "scene_camera", f"cam{c}", a_file(rng)
        yield "credits_enter", 1, 0
        cast = rng.sample(("sone", "stwo", "sfour", "mone", "monex", "pone", "none", "sthreex"), rng.choice((1, 3, 5)))
        for _ in range(rng.choice((0, 1, 3, 5))):
            yield "scene_said", a_scene(rng, cast).encode()
        x, y = 0, 0
        for _ in range(14):
            if rng.random() < 0.5:
                x, y = (rng.choice((0, 105, -105, rng.randrange(-105, 106))) for _ in range(2))
            yield "scene_step", rng.choice((1, 4, 12)), rng.choice((0.0333333, 0.0333333, 0.0166667, 0.1, 0.0)), x, y
        yield ("scene_leave",)


if __name__ == "__main__":
    ms.compare(commands(), False)
