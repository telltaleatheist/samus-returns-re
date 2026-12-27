#!/usr/bin/env python3
"""The controller ANIMATED, ours (src/game/camera/animated_camera.h) against the original's: a drawn file is read (0x551A44), given to it with drawn options
as a script gives them (0x2EA308, 0x185954), and it is stepped, eased in and out, looped, stopped (0x1344BC) and taken over by other controllers.
Everything that camera.py compares is compared, and what ANIMATED keeps of its own, and the scripts' functions it calls. With "real": every file of
the player's dump that moves a camera, each of its cameras played from its start to its end. Run by the test ledger, which sets MSR_PROGRAM.

ANIMATED has its own functions here, the others that are drawn those of the class that all share, as in camera.py. Written here in place of the original: finding
the file (0x1B17B8), giving a thing of the scene back (0x19B120) and calling a script (0x18406C). Left empty, so not compared: whom a file is played
around (camera_around.py), whom the camera follows, the player, and the sub-area, whose test is sub_area_parts."""
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.append(str(Path(__file__).resolve().parents[2] / "tools"))
import camera  # noqa: E402
from camera import OUT, SHARED_ONES, at, bits, byte, call, files, hexed, put, uc, word, zeros  # noqa: E402

WORDS = {0x708254: "Entity", 0x70882C: "ManuallyControlled", 0x708DD0: "StartCallback", 0x708244: "EndCallback", 0x708B5C: "RawChange", 0x7084EC: "HideGUI",
         0x70827C: "ExitInterpTime", 0x708280: "InitInterpCurve", 0x708284: "ExitInterpCurve", 0x708278: "ExitInterpStoringValues", 0x708684: "InvertSide",
         0x708618: "IniFrame", 0x708638: "InitInterpFactor", 0x708680: "InvertAng", 0x70863C: "InitInterpTime", 0x70820C: "Duration",
         0x708288: "ExitWantsToForceEntitiesInFOV", 0x708BAC: "ResetInterpOnPossess", 0x707E3C: "AnimPosOffsetX", 0x707E40: "AnimPosOffsetY",
         0x707E44: "AnimPosOffsetZ", 0x708D60: "SoundListener", 0x707E38: "AnimID", 0x708BA4: "ReplaceCurrentCameraAnimation",
         0x708F30: "UpdateGoalParamsOnExitInterpolation", 0x70880C: "LoopAnim", 0x707C98: "UseRelativeAnimTime", 0x708230: "-", 0x7049F8: "-"}
CURVES = ("Smooth", "Linear", "EaseInOutQuadratic", "EaseOutCubic", "EaseOutQuadratic", "EaseInQuadratic", "Other")
YES, HEADER = files.RETURN + 0x500, files.RETURN + 0x504
loaded, HOOKS = {}, {}


def load():
    return loaded.get(files.text_at(word(word(files.arg(1)))), 0)


def script():
    name = files.text_at(files.arg(0))
    OUT.append(" ".join(["call", name, *([files.text_at(files.arg(2))] if files.text_at(files.arg(1)) else [])]))
    return 1


for address, answer in {0x1B17B8: load, 0x19B120: lambda: 0, 0x18406C: script, YES: lambda: 1, HEADER: lambda: files.arg(0)}.items():
    files.CALLED[address] = answer
    HOOKS[address] = uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def fresh(_files):
    camera.fresh()
    for place, name in WORDS.items():
        files.name_of(name, place)
    put(0x76F240, zeros(0x1C8))    # the sub-areas, none of which is entered
    put(0x76F2D8, zeros(0x7C))     # the resources
    objects = zeros(0x40)          # what is made of loaded files, a table
    put(objects + 8, call(0x18F964))
    put(objects + 0x14, zeros(4), 1, 1)
    put(0x76F338, objects)
    loaded.clear()
    OUT.clear()


def make(name):
    camera.make(name)
    for stand in (0x318, 0x36C):   # which its constructor leaves as the memory was
        put(camera.controller("ANIMATED") + stand, 0, 0, 0, 0, 0, 0, bits(45.0), 0, 0)


def file(name, content):
    """A resource with what 0x54D9F8 makes of such a file, by the original's own functions."""
    content = bytes.fromhex(content)
    held, table, made, data = zeros(0x38), zeros(0x40), zeros(0xC), files.allocate(len(content))
    uc.mem_write(data, content)
    put(table + 8, YES, YES, HEADER)
    put(held, table)
    put(held + 0x30, made, 4)
    call(0x551AA0, made, data)
    call(0x551A44, made)
    loaded[name] = held


def animate(name, *options, around=0):
    table = files.allocate(0x100)
    call(0x57CA80, table, 0x3D)
    for option in options:
        key, kind, value = option.split(":")
        files.name_of(key, files.SCRATCH + 0x740)
        if kind == "f":
            uc.reg_write(files.arm.UC_ARM_REG_S0, int(value, 16))
            call(0x1DCE6C, table, files.SCRATCH + 0x740)
        elif kind == "s":
            uc.mem_write(files.SCRATCH + 0x7C0, value.encode() + b"\0")
            call(0x1F7B8C, table, files.SCRATCH + 0x740, files.SCRATCH + 0x7C0)
        else:
            call({"b": 0x218A3C, "i": 0x6BCCCC}[kind], table, files.SCRATCH + 0x740, int(value))
    nothing = zeros(8)
    files.name_of(name, files.SCRATCH + 0x744)
    call(0x2EA308, at["part"], table, around, files.SCRATCH + 0x744, nothing, nothing)


def show():
    camera.show()
    if "part" not in at:
        return
    c = camera.controller("ANIMATED")
    has_exit, has_next, played = byte(c + 0x340), byte(c + 0x368), word(c + 0x158)
    OUT.append(f"file{hexed(c + 0x164, 2)}{hexed(c + 0x16C, 1)}{hexed(c + 0x17C, 1)} {word(c + 0x174)} {word(c + 0x178)} {byte(c + 0x2D8)}{hexed(c + 0x2DC, 2)}{hexed(c + 0x2E8, 3)}"
               f" {word(c + 0x314) & 0xFFFF}{hexed(c + 0x318, 9)} {has_exit}{hexed(c + 0x344, 9) if has_exit else ''} {has_next}{hexed(c + 0x36C, 9) if has_next else ''}"
               f" {byte(c + 0x3A1)}{byte(c + 0x3A2)}{byte(c + 0x3A3)}{hexed(played + 0x80, 1) if played else ' -'}")


def of_animated(offset, size=1):
    return lambda x: put(camera.controller("ANIMATED") + offset, int(x)) if size == 4 else uc.mem_write(camera.controller("ANIMATED") + offset, bytes([int(x)]))


def carrier(*numbers):
    put(word(word(at["part"] + 0x30) + 0xEC) + 0xC8, *(int(x, 16) for x in numbers))


files.COMMANDS.update({"fresh": fresh, "make": make, "cut": file, "animate": animate, "which": of_animated(0x2D4, 4), "stop": lambda: call(0x1344BC, at["part"]), "carrier": carrier})
files.show = show


# --- the draws ---------------------------------------------------------------------------------------------------------------

def a_file(rng, most=60, names=("Camera0", "Camera1")):
    data = bytearray(struct.pack("<4s2I", b"MCAN", 0x30001, 0))

    def add(form, *numbers):
        data.extend(struct.pack("<" + form, *numbers))
        return len(data) - struct.calcsize("<" + form)

    def curve(low, high, length):
        count = rng.choice((0, 1, 2, 2, 5, 9))
        frames = sorted(rng.uniform(0, length) for _ in range(count))
        keys = len(data)
        for frame in frames:
            add("4f", frame, rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(low, high))
        return add("4IfI", count, 0x10, 2, 0, rng.uniform(low, high), keys if count else 0)

    def some(low, high, length, chance=0.7):
        return curve(low, high, length) if rng.random() < chance else 0
    entries = []
    for i in range(rng.choice((1, 1, 2))):
        length = rng.uniform(5, most)
        moves = add("3I", *(some(-900, 900, length) for _ in range(3))) if rng.random() < 0.8 else 0
        turns = add("3I", *(some(-3, 3, length) for _ in range(3))) if rng.random() < 0.3 else 0
        groups = add("3I", moves, turns, 0) if moves else 0
        targets = add("3I", *(some(-900, 900, length) for _ in range(3))) if rng.random() < 0.8 else 0
        singles = [some(-1, 1, length, 0.5), some(0.1, 2, length, 0.5), *(some(1, 9, length, 0.2) for _ in range(3))]
        target = add("3f", *(rng.uniform(-900, 900) for _ in range(3)))
        name = len(data)
        data.extend(names[i].encode() + b"\0\0" + bytes(-(len(data) + len(names[i]) + 2) % 4))
        entries.append(add("2I10fI5f7I", name, 0, length, *(rng.uniform(-900, 900) for _ in range(3)), *(rng.uniform(-3, 3) for _ in range(3)), 1, 1, 1, target,
                           rng.uniform(-1, 1), rng.uniform(0.1, 2), 1.6, 1, 1000, groups, targets, *singles))
    following = 0
    for entry in reversed(entries):
        following = add("2I", entry, following)
    struct.pack_into("<I", data, 8, following)
    return bytes(data).hex()


def options(rng):
    def f(low, high):
        return f"f:{bits(rng.uniform(low, high)):08x}"
    every = {"ManuallyControlled": lambda: "b:1", "StartCallback": lambda: "s:Cut.Begins", "EndCallback": lambda: "s:Cut.Ends", "RawChange": lambda: rng.choice(("b:1", "b:0")),
             "HideGUI": lambda: "b:0", "ExitInterpTime": lambda: rng.choice((f(0, 1.5), f(0, 1.5), "i:1")), "InitInterpCurve": lambda: "s:" + rng.choice(CURVES),
             "ExitInterpCurve": lambda: "s:" + rng.choice(CURVES), "ExitInterpStoringValues": lambda: "b:1", "IniFrame": lambda: f"i:{rng.randrange(-9, 30)}",
             "InitInterpFactor": lambda: f(-1, 9), "InitInterpTime": lambda: rng.choice((f(0, 1), "f:bf800000", "i:0")), "Duration": lambda: f(0, 2),
             "ResetInterpOnPossess": lambda: "b:1", "AnimPosOffsetX": lambda: f(-90, 90), "AnimPosOffsetY": lambda: f(-90, 90), "AnimPosOffsetZ": lambda: f(-90, 90),
             "ReplaceCurrentCameraAnimation": lambda: rng.choice(("b:0", "b:1")), "UpdateGoalParamsOnExitInterpolation": lambda: "b:1", "LoopAnim": lambda: "b:1",
             "UseRelativeAnimTime": lambda: "b:1", "AnimID": lambda: "s:Camera1"}
    often = {"ExitInterpTime": 0.6, "InitInterpTime": 0.5, "RawChange": 0.5, "ExitInterpCurve": 0.5, "InitInterpCurve": 0.5, "ExitInterpStoringValues": 0.4}
    rare = {"ManuallyControlled": 0.04, "UseRelativeAnimTime": 0.04, "LoopAnim": 0.08}
    for key, draw in every.items():
        if rng.random() < often.get(key, rare.get(key, 0.2)):
            yield f"{key}:{draw()}"


def a_run(rng):
    def numbers(count, low, high):
        return [f"{bits(rng.uniform(low, high)):08x}" for _ in range(count)]
    yield "fresh", "files"
    yield "make", "MainCamera"
    for i in range(3):
        yield "cut", f"cut{i}", a_file(rng)
    few = ["PUREFOLLOW", *rng.sample([c for c in SHARED_ONES if c != "PUREFOLLOW"], 2)]
    for name in few:
        yield "want", name, *numbers(3, -900, 900), *numbers(3, -1, 1)
    if rng.random() < 0.8:
        yield "play", few[0], "1"
    draws = {
        "step": lambda: (rng.choice((f"{bits(1 / 30):08x}", f"{bits(1 / 60):08x}", *numbers(3, 0, 0.3), "00000000")),),
        "animate": lambda: (rng.choice(("cut0", "cut0", "cut1", "cut2", "gone", "-")), *options(rng)), "stop": tuple, "which": lambda: (rng.randrange(2),),
        "play": lambda: (rng.choice((*few, "ANIMATED")), rng.choice("01")), "want": lambda: (rng.choice(few), *numbers(3, -900, 900), *numbers(3, -1, 1)),
        "carrier": lambda: (*numbers(3, -90, 90), *numbers(3, -3, 3)), "allow": lambda: (rng.choice(few), rng.choice("011")), "first": tuple,
        "number": lambda: ("default_interp", *numbers(1, 0.5, 40)),
    }
    kinds = ["step"] * 26 + ["animate"] * 3 + ["play", "want", "want", "carrier", "allow", "first", "number", "which", "stop"]
    yield "animate", "cut0", *options(rng)
    for _ in range(70):
        kind = rng.choice(kinds)
        yield kind, *draws[kind]()
    yield ("drop",)


def real():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), set()
    for path in rom.files:
        data = rom.read(path)
        for content in ([data[start:end] for _, start, end in packs.read_pack(data)] if path.endswith(".pkg") else [data]):
            if content[:4] == b"MCAN" and content not in seen:
                seen.add(content)
                yield content


def lengths(content):
    entry, = struct.unpack_from("<I", content, 8)
    while entry:
        what, entry = struct.unpack_from("<2I", content, entry)
        yield struct.unpack_from("<f", content, what + 8)[0] / 30


if __name__ == "__main__":
    camera.entities.learn()
    camera.entities.real_ones.update(("CCameraComponent", "CScriptComponent"))
    camera.KEPT.add("ANIMATED")
    given = list(real()) if sys.argv[1:] == ["real"] else []
    TOGETHER = 12
    rest = iter([given[i:i + TOGETHER] for i in range(0, len(given), TOGETHER)])

    def whole(rng):
        yield "fresh", "files"
        yield "make", "MainCamera"
        for i, content in enumerate(next(rest)):
            yield "cut", f"cut{i}", content.hex()
            first = next(lengths(content))
            for which, _ in enumerate(lengths(content)):
                yield "animate", f"cut{i}", "RawChange:b:1"
                yield "which", which
                for _ in range(8):
                    yield "step", f"{bits(first / 7):08x}"
        yield ("drop",)
    files.main("camera_files", whole if given else a_run, -(-len(given) // TOGETHER) or 30, lambda command: [command])
