#!/usr/bin/env python3
"""What an action sets off, ours (src/game/world/callbacks_component.h) against the original's (0x357854): the two kinds that play a sound, the five
that the model part takes (0x3A8B74), what the music is asked for and whether the level's and the surroundings' sounds are held (232, 233), by name which sound ends (55), the one that the entity itself goes by, the one that shakes the camera, the one that ends its file (151), the one that slows the game, that plays a camera's file (100, 117, 214) with what is done as it begins and is over, that ends a shake (167) and that turns the entity off (124), and which kinds go to the entity's AI, on an entity with a drawn model. Compared bit by bit after each: what the audio part is asked for, the next
random number, whether the entity goes and in how long, which script's function is called with what, the model as tests/world/model_component.py does, its materials' colors and those that change, which steps move on; and what an action's "Material Property Transition" does with them in its step (0x3A9DF8).

With "real": every different event and note of these kinds in the player's actor files, read by the original (0x18451C): the sounds without a model, the
others on the first model that their own file names. Run by the test ledger, which sets MSR_PROGRAM.

Written here in place of the original: the shaking itself (0x26EFC0), the slowing (0x26DB9C), a camera's file (0x2EA308, which tests/world/camera_around.py compares), the end of a shake (0x26F3C8), the wall that a Gamma finds (0x313124: drawn), the game's camera (0x1802CC) and the end of its file (0x1344BC, which tests/world/camera.py compares), what the audio part does with a sound (0x2D12FC) and with a stop (0x2D21E0), calling a script (0x18406C), the list of those to delete (0x18002C), and what model_component.py names."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

sys.path[:0] = [str(Path(__file__).resolve().parent)]
import model_component as models  # noqa: E402
from model_component import FOLDER, ONE, SHADERS, at, bits, byte, call, files, hexed, out, put, uc, word, zeros  # noqa: E402

CUTSCENES, PLAYER_OF, GAME = 0x76F320, 0x1A5654, 0x76F314
STEP = struct.unpack("<f", bytes.fromhex("8988083d"))[0]   # a 30th
SOUNDS, OF_MODEL, GOES, SCRIPT, TWO_FLAGS, PLAIN_SCRIPT, FADES, SEEN, SHOWN, MUSIC, HOLDS, ENDS, SHAKES, SLOWS, CAMERA_ENDS, FILES, SHAKES_NO_MORE, OFF = (0, 45), (77, 78, 162, 163, 224), 60, 234, 235, 79, (56, 57), (80, 81), 85, 232, 233, 55, 153, 229, 151, (100, 117, 214), 167, 124
MATERIALS = 0x14   # of a model's file
NAMES = 0x603B8C   # the initializer of the names that code compares with
TRUE = 0x75D8DC
FILE_KEY, CORNER_KEY = 0x707E34, 0x75D8F4
PRESETS = ["one", "two"]
SIZES = {"b": 1, "f": 4, "i": 4, "u": 4, "v": 12}


# --- the original's side -----------------------------------------------------------------------------------------------------

def text(place):
    return files.text_at(word(word(place)))


def played():
    sp = uc.reg_read(files.SP)
    numbers = " ".join(f"{uc.reg_read(files.arm.UC_ARM_REG_S0 + i):08x}" for i in range(6))
    joint, group, *flags = (word(sp + 4 * i) for i in range(6))
    if flags[3] != 1:
        raise SystemExit("the last flag isn't 1")
    out.append(f"plays {files.arg(2)} {text(files.arg(3))} {text(joint)} {text(group)} {numbers} {flags[0]} {flags[1]} {flags[2]}")
    put(files.arg(0), at["sound"] if at["plays"] else 0, 7 if at["plays"] else 0)
    return 0


def stopped():
    out.append(f"stops {word(files.arg(1) + 4)} {uc.reg_read(files.arm.UC_ARM_REG_S0):08x} {uc.reg_read(files.arm.UC_ARM_REG_S1):08x}")
    return 0


def ended():
    out.append(f"ends {text(files.arg(1))} {uc.reg_read(files.arm.UC_ARM_REG_S0):08x} {uc.reg_read(files.arm.UC_ARM_REG_S1):08x}")
    return 0


def goes():
    out.append("goes")
    return 0


def script():
    given, kinds = files.arg(2), files.text_at(files.arg(1))
    if kinds == "bb":
        out.append(f"call {files.text_at(files.arg(0))} {('no', 'yes')[given & 1]} {('no', 'yes')[files.arg(3) & 1]}")
        return 1
    is_flag = kinds == "b"
    value = ("no", "yes")[given & 1] if is_flag else bytes(uc.mem_read(given, 16)).split(b"\0")[0].decode() if given else ""   # it is on the stack
    out.append(f"call {files.text_at(files.arg(0))} " + (value if is_flag else f"[{value}]"))
    return 1


def single(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def raw(value):
    return struct.pack(">f", value).hex()


def told():
    """The first three numbers it is called with."""
    return [struct.unpack("<f", struct.pack("<I", uc.reg_read(files.arm.UC_ARM_REG_S0 + i)))[0] for i in range(3)]


def color():
    return " ".join(f"{word(files.arg(1) + 4 * i):08x}" for i in range(3))


def fades_out():
    """What it leaves of its seconds is its own (0x14369C, 0x15505C)."""
    seconds, alpha = told()[:2]
    if alpha != 0.25 or files.arg(0) != word(GAME) + 0x75C or files.arg(2) != 1:
        raise SystemExit("not as strong as always, not the first fade, or without holding the input")
    whole = single(seconds - STEP) if seconds >= STEP else seconds
    out.append(f"fades out in {raw(single(whole + STEP))} to {color()}")
    return 0


def fades_in():
    delay, seconds, alpha = map(raw, told())
    out.append(f"fades in after {delay} in {seconds} from {color()} {alpha}")
    return 0


def shakes():
    """Only a preset that is there does; which it is and which way it goes, ours says of its own."""
    if (name := text(files.arg(1))) in PRESETS:
        out.append(f"shakes {name} " + " ".join(f"{word(files.arg(2) + 4 * i):08x}" for i in range(3)))
    return 1


def slows():
    out.append(f"slows to {raw(told()[0])} in {raw(told()[1])} by '{files.text_at(word(files.arg(1))) if word(files.arg(1)) else ''}'")
    return 0


def camera_ends():
    if files.arg(0) != at["camera"]:
        raise SystemExit("another camera than the game's")
    out.append("ends the camera's file")
    return 0


for address, answer in {0x1802CC: lambda: at["camera"], 0x1344BC: camera_ends, 0x26DB9C: slows, 0x26EFC0: shakes, 0x14369C: fades_out, 0x15C8F8: fades_in, 0x2EDAD0: lambda: 0, 0x18406C: script, 0x18002C: goes, 0x2D12FC: played, 0x2D21E0: stopped, 0x20EEBC: ended, PLAYER_OF: lambda: 0}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def sounds(how):
    if "values" not in at:
        call(NAMES)
        files.name_of("true", TRUE)
        for place, name in models.CALLS.items():
            files.name_of(name, place)
        at.update(values=zeros(0x54), entries=zeros(0x200), event=zeros(0x10), sound=zeros(8), callbacks=zeros(0x30))
        call(0x1D13D4, at["values"] + 0x30)
        put(at["sound"], 1, 7)
        put(at["callbacks"] + 8, at["entity"])
        put(CUTSCENES, zeros(0xC48))
        at.update(music=zeros(0x4F0), mode=zeros(0x10), surroundings=zeros(0x1F8))
        put(at["mode"] + 8, 3)                             # play goes on
        put(at["music"] + 8, at["mode"])
        put(0x76F2C8, at["music"]), put(0x76F28C, at["surroundings"])
        at.update(parts=zeros(4), camera=zeros(0x180), her=zeros(0x1C8))
        put(at["her"] + 0x13C, at["her"])
        files.name_of("AnimationPath", FILE_KEY)
        files.name_of("AnimationPathCorner", CORNER_KEY)
    at["plays"] = how == "1"
    put(at["parts"], at["part"])
    put(at["entity"] + 0x44, at["parts"], 1)
    put(at["entity"] + 0x1AC, 0 if how == "none" else at["sound"])


def rows_of(data):
    where = 4
    for _ in range(*struct.unpack_from("<I", data)):
        name, kind = struct.unpack_from("<Ic", data, where)
        where += 5
        size = SIZES.get(kind.decode()) or data.index(b"\0", where) + 1 - where
        yield name, kind, data[where:where + size]
        where += size


def fill(values, entries, given):
    stream, data = values + 0x30, b""
    for i, (name, letter, value) in enumerate(rows_of(bytes.fromhex(given))):
        put(entries + 0xC * i, name, len(data), letter[0])
        data += value
        put(values, entries, i + 1)
    if not data:
        put(values, entries, 0)
    call(0x1D1240, stream, 0, 0)
    if data:
        buffer = zeros(len(data))
        uc.mem_write(buffer, data)
        call(0x1D1378, stream, buffer, len(data), 1)
        files.give_back(buffer)


def tagged(given=""):
    """Its action has "Material Property Transition" from now on, or no more."""
    at["tag"] = 0
    if given:
        at["tag"], entries = zeros(0x54), zeros(0x200)
        call(0x1D13D4, at["tag"] + 0x30)
        fill(at["tag"], entries, given)


def tag():
    return at.get("tag", 0) if text(files.arg(1)) == "Material Property Transition" else 0


def ai(what, *given):
    """For the next event. What a Gamma finds before it is given."""
    at["ai"], at["climb"] = zeros(0xE20), given
    put(at["ai"], table := zeros(0x10))
    put(table + 8, {"gamma": 0x120364, "diggernaut": 0x125A94}.get(what, 0x120370))   # its class
    if what == "diggernaut":
        put(at["ai"] + 0xB28, *given)
    put(at["entity"] + 0x16C, at["ai"] if what != "none" else 0)


def climbs():
    out.append("climbs " + " ".join(f"{word(files.arg(1) + 4 * i):08x}" for i in range(3)))
    put(files.arg(2), int(at["climb"][1], 16))
    return at["climb"][0]


def plays_file():
    if files.arg(0) != at["camera"] or files.arg(1) != at["values"]:
        raise SystemExit("another camera than the game's, or other options")
    out.append(f"opens rom:/{text(files.arg(3))}")          # as ours does at once, and there is none
    out.append(f"camera {text(files.arg(3))} around {'it' if files.arg(2) == at['entity'] else 'another'}")
    sp = uc.reg_read(files.SP)
    at["calls"] = [word(word(sp + 4 * i) + 4) for i in range(2)]
    return 0


def ends_shaking():
    if (name := text(files.arg(1))) in PRESETS:
        out.append(f"stops shaking {name}")
    return 0


def ignores():
    if files.arg(2):
        raise SystemExit("and she stops")
    out.append(f"ignores her buttons {files.arg(1)}")
    return 0


def turns():
    out.append("turned off" if files.arg(0) == at["entity"] and not files.arg(1) else "stays")
    return 0


def looks(y):
    put(at["entity"] + 0xA8, int(y, 16))


for address, answer in {0x313124: climbs, 0x2EA308: plays_file, 0x26F3C8: ends_shaking, 0x145164: ignores, 0x1B9B64: turns}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def happens(kind, given, left="bf800000"):
    fill(at["values"], at["entries"], given)
    uc.mem_write(at["event"] + 4, struct.pack("<h", kind))
    put(at["event"] + 8, at["values"])
    if kind == GOES:
        put(at["entity"] + 0xF4, int(left, 16))
    call(0x357854, at["callbacks"], at["event"], 0)
    put(at["entity"] + 0x16C, 0)
    for each in at.pop("calls", ()):                       # as the file begins and as it is over
        if each:
            files.CALLED[PLAYER_OF] = lambda: at["her"]
            call(each)
            files.CALLED[PLAYER_OF] = lambda: 0
        else:
            out.append("nothing then")
    if kind in (MUSIC, HOLDS):
        state = word(at["music"] + 0x49C)
        out.append(f"music {state} {word(at['music'] + 0x4A0) if state else 0:x} {byte(at['music'] + 0x44)} held {byte(at['surroundings'] + 0x1E5)} sounds {byte(at['surroundings'] + 0x1E6)}")
    if kind == GOES:
        out.append(f"in {word(at['entity'] + 0xF4):08x}")
    out.append(f"random {models.rand()}")
    if held := word(at["part"] + 0x30):
        out.append(f"can {byte(held + 0x10 + 0xCF)}")


def colors():
    if not (held := word(at["part"] + 0x30)):
        return
    item = word(held + 0xE8)
    model = word(item + 0x44)
    out.append(f"colors {hexed(model + 0x11C, 264)}")
    shown = "materials"
    for i in range(word(model + 0x20)):
        material = word(word(model + 0x34) + 4 * i)
        for which in range(3):
            place = word(material + 0x24 + 4 * which)
            own = place == word(material) + 0x58 + 0x10 * which
            shown += (" file" if own else f" {place - model - 0x11C}" if 0 <= place - model - 0x11C < 0x420 else " moved") + bytes(uc.mem_read(material + 0x3F, 12))[which::3].hex()
    out.append(shown)
    out.append(" ".join(["changes", *(hexed(word(item + 0x290 + 4 * i), 12) for i in range(word(item + 0x2B4)))]))
    moving = [word(word(model + 0x38) + 4 * i) for i in range(word(model + 0x24))]
    out.append(" ".join(["times", *(f"{word(each + 0xC):08x}" if each else "none" for each in moving)]))


def times(frame):
    """Its materials' animations are at that frame."""
    if held := word(at["part"] + 0x30):
        model = word(word(held + 0xE8) + 0x44)
        for i in range(word(model + 0x24)):
            if each := word(word(model + 0x38) + 4 * i):
                uc.mem_write(each + 0xC, struct.pack("<f", frame))


OF_AI = [kind for kind in range(0xF9) if word(0x357878 + 4 * kind) == 0x357DA8]   # by the table of the kinds


def of_ai(*kinds):
    out.append(" ".join(["the AI hears of", *(str(kind) for kind in kinds if int(kind) in OF_AI)]))


ONLY = ("sounds", "happens", "colors", "times", "preset", "tagged", "ai", "looks")   # after these the model isn't looked at


def shows(what):
    def one(*arguments):
        what(*arguments)
        at["quiet"] = True
    return one


def show():
    if not at.pop("quiet", False):
        models.show()


files.COMMANDS.update({name: shows(what) for name, what in (("sounds", sounds), ("happens", happens), ("colors", colors), ("times", times), ("preset", PRESETS.append), ("of_ai", of_ai), ("tagged", tagged), ("ai", ai), ("looks", looks))})
files.CALLED[0x5B33F8] = tag
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x5B33F8, end=0x5B33F8)
files.show = show


# --- drawn events -------------------------------------------------------------------------------------------------------------------

def values(rows):
    data = struct.pack("<I", len(rows))
    for name, kind, value in rows:
        data += struct.pack("<Ic", zlib.crc32(name.encode()) ^ 0xFFFFFFFF, kind.encode())
        data += value.encode() + b"\0" if kind == "s" else struct.pack("<?" if kind == "b" else "<" + kind, value)
    return data.hex()


def sound(rng, kind):
    """The first five are always said: without them the original takes what its stack holds. So is the sound of kind 0: it reads through null."""
    pitch = rng.choice((1.0, 0.8, rng.uniform(0, 2)))
    rows = [("Pitch", "f", pitch), ("Volume", "f", rng.random()), ("Radius Min Attenuation", "f", rng.uniform(0, 900)), ("Radius Max Attenuation", "i", rng.randrange(9000)),
            ("Stop On Change Anim", "b", rng.random() < 0.5)]
    maybe = [("PitchMax", "f", rng.choice((pitch, pitch, pitch + 0.4, pitch - 0.1, float("nan")))), ("Sound ID", "s", rng.choice(("one.wav", "one.wav", "one.wav", "[empty]", "x", ""))),
             ("Fade In Time", "f", rng.random()), ("Fade Out Time", "f", rng.random()), ("Stop In Time", "f", rng.choice((-1.0, 0.0, 0.5))), ("Stop On Entity Dead", "b", rng.random() < 0.5),
             ("Type", "s", rng.choice("CCP")), ("Node", "s", "joint0"), ("Sound Group Id", "s", rng.choice(("SFX", ""))), ("Sound Type", "i", rng.randrange(5)), ("Managed", "b", rng.random() < 0.5)]
    others = [(f"Alternative Sound ID {i}", "s", rng.choice((f"other{i}.wav", f"other{i}.wav", "[empty]", "y", ""))) for i in range(1, 8)]
    return rows + [row for row in maybe if rng.random() < 0.8 or (row[0] == "Sound ID" and kind == 0)] + (rng.sample(others, rng.randrange(8)) if kind == 0 else [])


def of_model(rng, kind, parts, materials):
    if kind in (77, 78):
        return [("Node", "s", rng.choice((*parts, "none")))] if rng.random() < 0.95 else []
    if kind == SCRIPT:
        return [("LUA Function", "s", rng.choice(("Told.One", "Told.Two"))), ("Param1", "s", rng.choice(("LE_One", "true", "untrue", "True", "tru", "", "false")))]
    if kind == TWO_FLAGS:
        return [("LUA Function", "s", rng.choice(("Told.One", "Told.Two"))), *((each, "s", rng.choice(("true", "true", "untrue", "True", "tru", "", "false"))) for each in ("Param1", "Param2") if rng.random() < 0.9)]
    if kind == PLAIN_SCRIPT:
        return [("LUA Function", "s", rng.choice(("Told.One", "Told.Two")))]
    if kind in FADES:
        return [("Time", "f", rng.choice((0.0, 0.01, 0.3, 1.5))), *((each, "f", rng.choice((0.0, 1.0, rng.random()))) for each in "RGB")]
    if kind in SEEN:   # a name asks the cutscene that plays, and there is none here
        return [("Actor Name Like", "s", rng.choice(("", "", "samus"))) for _ in range(rng.randrange(2))] + [("Reset Material Animation", "b", rng.random() < 0.7) for _ in range(rng.randrange(2))]
    if kind == MUSIC:   # the state is always said: without it the original takes what its stack holds
        return [("State", "i", rng.randrange(-1, 3))] + [("LockState", "b", rng.random() < 0.5) for _ in range(rng.randrange(2))]
    if kind == ENDS:
        return [("Sound ID", "s", rng.choice(("one.wav", "two.wav", "")))] + [(each, "f", rng.choice((-1.0, 0.0, 0.3))) for each in rng.sample(("Fade Out Time", "Stop In Time"), rng.randrange(3))]
    if kind == HOLDS:
        return [(each, "b", rng.random() < 0.5) for each in rng.sample(("Environment", "Sound", "Music"), rng.randrange(4))]
    if kind == SHAKES:
        ways = [(each, "f", rng.choice((0.0, 1.0, -0.2, rng.uniform(-2, 2)))) for each in rng.sample(("DirX", "DirY", "DirZ"), rng.choice((3, 3, 3, rng.randrange(4))))]
        return ways + [("Preset", "s", rng.choice((*PRESETS, *PRESETS, "neither", ""))) for _ in range(rng.random() < 0.9)]
    if kind == SLOWS:   # its two numbers are always said: without them the original takes what its stack holds
        return [("Slomo", "f", rng.choice((0.1, 0.5, 1.0))), ("Time", "f", rng.choice((0.0, 0.2, 1.5)))] + [("Function", "s", rng.choice(("diss", "")))] * rng.randrange(2)
    if kind in (CAMERA_ENDS, OFF):
        return []
    if kind in FILES:
        return [("AnimationPath", "s", "one.bccam"), ("AnimationPathCorner", "s", "corner.bccam")][:rng.choice((1, 2, 2))]
    if kind == SHAKES_NO_MORE:
        return [("Preset", "s", rng.choice((*PRESETS, *PRESETS, "neither", ""))) for _ in range(rng.random() < 0.9)]
    if kind == SHOWN:
        return [("Visible", "b", rng.random() < 0.5)]
    if kind == 224:
        return [("Enabled", "b", rng.random() < 0.5)] if rng.random() < 0.8 else []
    rows = [(f"Color{each}", "f", rng.choice((0.0, 1.0, 1.7, -0.5, rng.random()))) for each in "RGBA"] + [("MaterialName", "s", rng.choice((*materials, *materials, "none")))]
    if rng.random() < 0.9:
        rows.append(("PropertyName", "i", rng.randrange(3 if kind == 163 or rng.random() < 0.9 else 5)))
    return rows + ([("Time", "f", rng.choice((0.0, 0.03, 0.1, 0.5, -1.0)))] if kind == 163 else [])


def colors_of_action(rng, materials):
    """Up to three materials, as the files of the last Metroids say it, now and then with something left out."""
    rows = [(each, "f", rng.choice((0.0, 0.1, 0.5, 1.0))) for each in ("In", "Out") if rng.random() < 0.9]
    for i in rng.sample((1, 2, 3), rng.randrange(1, 4)):
        rows += [(f"Name{i}", "s", rng.choice((*materials, "none", "")))] if rng.random() < 0.9 else []
        rows += [(f"{each}{i}", "f", rng.choice((0.0, 1.0, 1.7, -0.5, rng.random()))) for each in ("ColorR", "ColorG", "ColorB", "Alpha") if rng.random() < 0.9]
    return rows


def begin(model):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for each in [ONE, models.TWO, FOLDER + "one.bcskla", *map(path, SHADERS), *SHADERS]:
        yield "name", each
    yield "file", "rom", ONE, "whole", model.hex()
    yield ("boot",)
    yield "part", "0,0,0", "0,0,0"


def named(rng, data):
    """The model's materials with names of ours, sometimes one for two."""
    data, names = bytearray(data), []
    entry = struct.unpack_from("<I", data, MATERIALS)[0]
    while entry:
        one, entry = struct.unpack_from("<2I", data, entry)
        names.append(rng.choice(names) if names and rng.random() < 0.2 else f"material{len(names)}")
        struct.pack_into("<I", data, one, len(data))
        data += names[-1].encode() + bytes(4 - len(names[-1]) % 4)
    return bytes(data), names


def drawn(rng):
    model, parts = models.renamed(models.drawn_model(rng, SHADERS[:1], ["stone"], jointed=True), False)
    model, materials = named(rng, model)
    yield from begin(model)
    yield "of_ai", *OF_AI
    hears = rng.choice(("1", "0", "none"))
    yield "sounds", hears
    if rng.random() < 0.95:
        yield "ask", "LoadModel", 1, models.texts(ONE)
        yield "action", 0
        yield "step", 1 / 30                         # else the last run's step goes on, and a model in the memory of that run's thinks that it moved in it already
    else:
        materials = []
    for _ in range(30):
        if materials and rng.random() < 0.3:
            yield ("tagged", values(colors_of_action(rng, materials))) if rng.random() < 0.6 else ("tagged",)
            yield "step", 1 / 30
            yield ("colors",)
        if rng.random() < 0.1:
            hears = rng.choice(("1", "0", "none"))
            yield "sounds", hears
        if rng.random() < 0.1:
            yield "ask", "SetVisible", 1, rng.choice(("00", "01"))
        kind = rng.choice((0, 0, 45, 45, 77, 78, 162, 163, 163, 163, 224, SCRIPT, TWO_FLAGS, TWO_FLAGS, PLAIN_SCRIPT, *FADES, *SEEN, *SEEN, SHOWN, SHOWN, MUSIC, HOLDS, SHAKES, SHAKES, SLOWS, CAMERA_ENDS, *FILES, *FILES, SHAKES_NO_MORE, OFF, *([ENDS] if hears != "none" else []), rng.choice((-1, 26, 0xF9, 0x7FFF))))
        if rng.random() < 0.1:   # the time is always said: without it the original takes what its stack holds
            yield "happens", GOES, values([("Time To Delete", "f", rng.choice((0.0, -0.0, 0.0, 0.5, 2.0, -1.0, float("nan"))))]), rng.choice(("bf800000", "bf800000", "00000000", "3f000000", "7fc00000"))
        if kind in SEEN:
            yield "times", rng.randrange(1, 60)
        if kind in FILES:
            yield "looks", f"{bits(rng.choice((-1.5, -0.0, 0.0, 1.5)) if rng.random() < 0.9 else float('nan')):08x}"
            yield rng.choice((("ai", "gamma", rng.choice((6, 6, 6, 5, 0)), f"{bits(rng.choice((0, 199.99, 200, 350))):08x}"),) * 3 + (("ai", "diggernaut", rng.randrange(3)),) * 2 + (("ai", "other"), ("ai", "none")))
        yield "happens", kind, values(of_model(rng, kind, parts, materials) if kind in (*OF_MODEL, SCRIPT, TWO_FLAGS, PLAIN_SCRIPT, *FADES, *SEEN, SHOWN, MUSIC, HOLDS, ENDS, SHAKES, SLOWS, CAMERA_ENDS, *FILES, SHAKES_NO_MORE, OFF) else sound(rng, kind))
        yield ("colors",)
        if rng.random() < 0.1:
            yield ("away",)
            yield ("colors",)
        if rng.random() < 0.5:
            yield "scene", rng.choice((1 / 30, 1 / 30, 0.2, 0.0))
            yield ("colors",)


# --- the player's own ----------------------------------------------------------------------------------------------------------------

def real():
    """The sounds of all files, then the others by the model they are for. They are read by a process of its own: what the reader's test writes in
    place of the original, a model needs."""
    import packs
    read = subprocess.run([sys.executable, Path(__file__).with_name("action_events.py")], capture_output=True, text=True, check=True).stdout
    heard, leaves, by_model = {}, {}, {}
    for kind, given, model in map(str.split, read.splitlines()):
        if int(kind) in (*SOUNDS, ENDS):
            heard[int(kind), given] = None
        elif int(kind) in (GOES, SHAKES, SLOWS):
            leaves[int(kind), given] = None
        elif int(kind) in OF_MODEL and model != "-":
            by_model.setdefault(model, {})[int(kind), given] = None
    wanted = {zlib.crc32(model.encode()) ^ 0xFFFFFFFF: model for model in by_model}
    rom, found = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            found.update({wanted[key]: bytes(pack[start:end]) for key, start, end in packs.read_pack(pack) if key in wanted})
    heard = [*heard, *leaves]
    print(f"{len(heard) - len(leaves)} sounds, {sum(kind == GOES for kind, _ in leaves)} ways to go, {sum(kind == SHAKES for kind, _ in leaves)} shakes, {sum(kind == SLOWS for kind, _ in leaves)} times slower, {sum(map(len, by_model.values()))} others for {len(by_model)} models, {len(found)} of them there")
    return [(None, heard[i:i + 400]) for i in range(0, len(heard), 400)] + [(found[name], list(events)) for name, events in by_model.items() if name in found]


def own(rng, model, events):
    yield from begin(model or b"")
    yield "sounds", "1"
    if model:
        yield "ask", "LoadModel", 1, models.texts(ONE)
    for name in sorted({row[2][:-1].decode() for kind, given in events if kind == SHAKES for row in rows_of(bytes.fromhex(given)) if row[1] == b"s"} - {""}):
        yield "preset", name
    for kind, given in events:
        yield "happens", kind, given
        if model:
            yield ("colors",)
            yield "scene", rng.choice((1 / 30, 0.2))
            yield ("colors",)


if __name__ == "__main__":
    given = real() if sys.argv[1:] == ["real"] else None
    each = iter(given or [])
    files.main("callbacks", lambda rng: own(rng, *next(each)) if given else drawn(rng), len(given) if given else 60, lambda command: [command])
