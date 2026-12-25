#!/usr/bin/env python3
"""An entity's model part, ours (src/game/world/model_component.h) against the original's: it loads a drawn model, with and without a second file, is told
the calls that actor files have and those of its class, is put somewhere, turned, turned on and off, shaken and stepped, and the scene steps its model in
between. After each command its fields, the pass that the model is in, the thing in the pass, the model's joints and parts, the files opened and the
uses are compared bit by bit. With "real": some of the player's own models. Run by the test ledger, which sets MSR_PROGRAM.

Written here in place of the original: the passes' lists of what stands in them (0x175A7C, 0x173FF0, 0x1554D8), the time (0x19E1E8), the random numbers
(0x103580), and what is moved by name (0x1D58C0), which is nothing. The entity's animation part (+0x15C) has a tree of one node, for the
flags of its action (0x3532D8, 0x353C24). Left empty, so what the original does with it isn't seen here: its grab part (+0x184, 0x5A991C) and its
interpolation part (+0x168); its action, and its script; joints that scripts pull; and what hangs on the model (its +0xF8) or what that hangs on (+0xF4)."""
from pathlib import Path
import struct
import sys

sys.path[:0] = [str(Path(__file__).resolve().parents[1] / "graphics")]
import scene_models  # noqa: E402  its folder finds the others
from scene_models import SHADERS, allocate, animations, bits, byte, call, drawn_animation, drawn_model, files, hexed, joints_of, models, out, put, real, resource, uc, with_float, word  # noqa: E402

FOLDER, SECOND = "actors/one/models/", "actors/two/models/"
ONE, TWO, GONE = FOLDER + "one.bcmdl", FOLDER + "two.bcmdl", FOLDER + "gone.bcmdl"
FRAME, CLOCK, GAME, STEPS = 0x76F360, 0x76F368, 0x76F314, 0x7049FC
FUNCTIONS = {"SetMeshVisible": 0x3A82A4, "SetPosWorldOffset": 0x3A880C, "SetAngWorldOffset": 0x3A87A0, "LoadModelByFusion": 0x3A839C}
CALLS = {0x708CD8: "SetSceneIdx", 0x708CCC: "SetModelRootNodeName", 0x7087FC: "LoadModel", 0x708D2C: "ShowRandomNode", 0x708CFC: "SetVisible", 0x708CE4: "SetShadowsFlags",
         0x708CA4: "SetCullingSphere", 0x708CEC: "SetSynchronousUpdate", 0x708CD0: "SetParams", 0x708CD4: "SetScenarioParams", 0x708C84: "SetAABBTriggerScenarioParams",
         0x708AF0: "PreBeginPlay", 0x707EBC: "BeginPlay", 0x708CB0: "SetEnabled", 0x7081F0: "DrawDebug", 0x707FE0: "CharClass", 0x708CF8: "SetValue", 0x70813C: "DC_Floor"}
at = {}


class Random:
    """0x00103580, whose own test is random_00103580."""

    def __init__(self):
        seed, self.words, self.a, self.b = 1, [0] * 55, 31, 0
        for i in reversed(range(55)):
            self.words[i] = (seed >> 16) + seed & 0xFFFFFFFF
            seed = seed * 0x10DCD + 0x66D619E1 & 0xFFFFFFFF

    def __call__(self):
        total = self.words[self.b] = self.words[self.b] + self.words[self.a] & 0xFFFFFFFF
        self.a, self.b = (self.a + 1) % 55, (self.b + 1) % 55
        return total & 0x7FFFFFFF


rand = Random()


def five_seconds():
    uc.reg_write(files.R[1], 0)
    return 5_000_000


for address, answer in {0x103580: lambda: rand(), 0x19E1E8: five_seconds, 0x175A7C: lambda: files.arg(1) + 0x10, 0x1554D8: lambda: 0, 0x173FF0: lambda: 0}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def zeros(size):
    made = allocate(size)
    uc.mem_write(made, bytes(size))
    return made


def part(place_offset, angle_offset):
    scene_models.begin()
    frame, held, passes, game, entity, settings = (zeros(size) for size in (0x400, 0x80, 8, 0x1C00, 0x1C8, 0x48))
    allocator = call(0x18F964)
    put(held + 4, allocator)
    put(held + 0x10, zeros(4), 1, 1, 8)
    put(held + 0x24, allocator)
    put(held + 0x60, 8)
    put(held + 0x68, allocator)
    put(passes + 4, 5)
    put(frame + 0x210, held, passes)
    put(FRAME, frame)
    put(CLOCK, zeros(0x40))
    put(GAME, game)
    for place, name in CALLS.items():
        files.name_of(name, place)
    for i, offset in enumerate((*place_offset.split(","), *angle_offset.split(","))):
        put(settings + 0x30 + 4 * i, int(offset, 16))
    for i in (0, 5, 10, 15, 19, 20, 21):
        put(entity + 0x64 + 4 * i, bits(1.0))
    put(entity + 0xBC, 7)
    uc.mem_write(entity + 0x1C4, b"\1")
    at.clear()
    at.update(part=call(0x3ABB00, zeros(0x2E4)), entity=entity, held=held, game=game)
    put(at["part"] + 8, entity)
    put(at["part"] + 0x28, settings)
    put(entity + 0x160, at["part"])
    with_float(0.0, 0x3A8248, at["part"])


def told(name, is_set, data):
    given = zeros(0x34)
    files.name_of("MODELUPDATER", given)
    files.name_of(name, given + 4)
    call(0x1D13D4, given + 8)
    if data != "-":
        uc.mem_write(files.SCRATCH + 0x800, bytes.fromhex(data))
        call(0x1D1378, given + 8, files.SCRATCH + 0x800, len(data) // 2, 1)
        call(0x1D1240, given + 8, 0, 0)
    uc.mem_write(given + 0x30, bytes([is_set]))
    return given


def ask(name, is_set, data):
    given = told(name, is_set, data)
    if name in FUNCTIONS:
        call(FUNCTIONS[name], at["part"], given + 8)
    else:
        out.append(f"answer {call(0x3AB674, at['part'], given)}")


def vector(numbers):
    put(files.SCRATCH + 0x780, *(int(x, 16) for x in numbers))
    return files.SCRATCH + 0x780


def turn(on):
    uc.mem_write(at["entity"] + 0x1C4, bytes([on]))
    call(0x3AB620 if on else 0x3A81A0, at["part"])


def matrix(*numbers):
    put(at["entity"] + 0x64, *(int(x, 16) for x in numbers))
    put(at["entity"] + 0xBC, 4)


def action(flags):
    """The entity plays an action with these flags; below 0: none."""
    animation, tree, nodes, node, action = (zeros(size) for size in (0x140, 0x14C, 4, 0xA0, 0xF8))
    put(action + 0x1C, max(flags, 0))
    put(node + 0x84, action if flags >= 0 else 0)
    put(nodes, node)
    put(tree + 0xB4, nodes, 1, 1)
    put(animation + 0x30, tree)
    put(at["entity"] + 0x15C, animation)


def step(seconds):
    put(STEPS, word(STEPS) + 1)
    with_float(seconds, 0x3AAE4C, at["part"])


def scene(seconds):
    if held := word(at["part"] + 0x30):
        with_float(seconds, 0x57E3D8, held + 0x10)


def seen(on):
    if held := word(at["part"] + 0x30):
        call(0x57E228, held + 0x10, on)


def new(start=files.COMMANDS["new"]):
    at.clear()
    start()


def drop():
    call(0x3ABD2C, at.pop("part"))


def go():
    """Those that are to go at the next frame go now, as ours have: of the passes, then models and animations."""
    call(0x13D1D8, at["held"])
    call(0x153B98, word(scene_models.models.EVERY))


def show():
    if "held" not in at:
        return
    go()
    out.append(" ".join(["uses", *(scene_models.uses(name) for name in (ONE, TWO, FOLDER + "one.bcskla"))]))
    if "part" not in at:
        return
    p, e = at["part"], at["entity"]
    held = word(p + 0x30)
    out.append(f"part {word(p + 0x34):08x} {hexed(p + 0x38, 1)} {int(word(p + 0x3C) != 0)} {byte(p + 0x40)} {byte(p + 0x41)} {hexed(p + 0x44, 3)} {word(word(p + 0x50) + 0x10):08x} "
               f"{hexed(p + 0x54, 6)} {byte(p + 0x2E0)} hidden {byte(held + 0xEC) if held else 0} place {word(e + 0xBC)} {hexed(e + 0x64, 22)}")
    if not held:
        return
    t, item = held + 0x10, word(held + 0xE8)
    out.append(f"held {word(held + 4) >> 12 & 0xF} on {byte(t + 0xD1)} shown {byte(t + 0xD0)} {byte(item + 0x40)} moved {byte(t + 0xD2)} settled {byte(item + 0x2BD)} {byte(item + 0x2C2)} around {hexed(t + 0x74, 4)}"
               f" item {hexed(item + 0xC, 4)} {hexed(item + 0x48, 16)}")
    model = word(item + 0x44)
    ids, entry = [], word(model + 0xE8)
    while entry:
        ids.append(f"{word(word(word(entry + 4)) + 0x10):08x}:{byte(word(entry + 4) + 4)}")
        entry = word(entry + 8)
    out.append(" ".join(["parts", *ids]))
    skeleton = word(model + 0x3C)
    out.append(" ".join(["joints", *(hexed(word(skeleton + 4) + 0x74 * i + 0xC, 16) for i in range(word(skeleton)))]))


files.COMMANDS.update({
    "new": new, "part": part, "ask": ask, "turn": turn, "matrix": matrix, "step": step, "scene": scene, "seen": seen, "drop": drop,
    "put": lambda *to: call(0x1D73E0, at["entity"], vector(to), 0), "face": lambda *to: call(0x1D7200, at["entity"], vector(to)),
    "going": lambda is_going: put(at["entity"] + 0xE4, is_going), "fusion": lambda on: uc.mem_write(at["game"] + 0x1859, bytes([on])),
    "around": lambda on: uc.mem_write(at["part"] + 0x6C, bytes([on])), "group": lambda waits: uc.mem_write(at["entity"] + 0x120, bytes([waits])),
    "action": action, "cutscene": lambda on: uc.mem_write(word(scene_models.DRAWER) + 0xCEB0, bytes([on])),
    "shake": lambda seconds, most: (uc.reg_write(animations.arm.UC_ARM_REG_S1, bits(most)), with_float(seconds, 0x3A8388, at["part"]))})
files.show = show


def renamed(data, floor):
    """Its parts are called part1, part2 and so on, and the last joint is the floor's. Gives the names of the parts too."""
    data, names = bytearray(data), []

    def name(place, text):
        struct.pack_into("<I", data, place, len(data))
        data.extend(text.encode() + b"\0")
        data.extend(bytes(-len(data) % 4))

    def listed(at):
        entry = struct.unpack_from("<I", data, at)[0]
        while entry:
            one, entry = struct.unpack_from("<2I", data, entry)
            yield one
    for i, one in enumerate(list(listed(0x1C))):
        names.append(f"part{i + 1}")
        name(one, names[-1])
    skeleton = struct.unpack_from("<I", data, 0x24)[0]
    if floor and skeleton and (joints := list(listed(skeleton))):
        name(joints[-1] + 4, "DC_Floor")
    return bytes(data), names


def texts(*all_of):
    return b"".join(text.encode() + b"\0" for text in all_of).hex()


def floats(*numbers):
    return struct.pack(f"<{len(numbers)}f", *numbers).hex()


def words_of(*numbers):
    return tuple(f"{bits(x):08x}" for x in numbers)


def run_of(rng, one, two, animation, parts):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in [ONE, TWO, GONE, FOLDER + "one.bcskla", *map(path, SHADERS), *SHADERS]:
        yield "name", name
    for name, data in ((ONE, one), (TWO, two), (FOLDER + "one.bcskla", animation)):
        yield "file", "rom", name, "whole", data.hex()
    yield ("boot",)

    def three(most):
        return words_of(*(rng.choice((0.0, rng.uniform(-most, most))) for _ in range(3)))
    yield "part", ",".join(three(50)), ",".join(three(3))
    third = 1 / 30
    if rng.random() < 0.5:
        yield "matrix", *words_of(*(rng.uniform(-2, 2) for _ in range(16)))
    first = [("ask", "SetSceneIdx", 1, struct.pack("<i", rng.choice((-1, 0, 2, 5))).hex()), ("group", 1), ("turn", 0), ("ask", "SetVisible", 1, "00"), ("step", third)]
    yield from rng.sample(first, rng.randrange(3))
    yield "ask", "LoadModel", 1, texts(ONE, *([SECOND + "some.bcmdl"] if rng.random() < 0.5 else ()))
    every = [
        lambda: ("put", *three(4000)), lambda: ("put", *three(4000)), lambda: ("face", *three(7)), lambda: ("face", *three(7)),
        lambda: ("matrix", *words_of(*(rng.uniform(-2, 2) for _ in range(16)))),
        *[lambda: ("step", rng.choice((third, third, 0.0, 0.07)))] * 6, *[lambda: ("scene", rng.choice((third, 0.0)))] * 5,
        lambda: ("turn", rng.randrange(2)), lambda: ("turn", 1), lambda: ("seen", rng.randrange(2)), lambda: ("around", rng.randrange(2)), lambda: ("cutscene", rng.randrange(2)),
        *[lambda: ("action", rng.choice((-1, 0x20, 0xA0, 0x80, 0xFF5F, 0)))] * 2,
        *[lambda: ("shake", rng.choice((0.35, 0.05, 1.0)), rng.uniform(0, 30))] * 2,
        lambda: ("ask", "SetVisible", 1, rng.choice(("00", "01"))), lambda: ("ask", "SetShadowsFlags", 1, "0100"),
        lambda: ("ask", "SetCullingSphere", rng.choice((0, 1, 1, 1)), floats(rng.choice((-1.0, 0.0, 900.0, 0.5)), *(rng.uniform(-9, 9) for _ in range(3)))),
        lambda: ("ask", "SetSynchronousUpdate", rng.choice((0, 1, 1)), rng.choice(("00", "01", "01"))),
        lambda: ("ask", "SetModelRootNodeName", 1, texts("joint0")), lambda: ("ask", "SetScenarioParams", 1, rng.choice(("-", "05000000"))),
        *[lambda: ("ask", "SetMeshVisible", 1, texts(rng.choice((*parts, "none"))) + rng.choice(("00", "01")))] * 2,
        lambda: ("ask", "ShowRandomNode", 1, texts("part") + struct.pack("<2i", 1, rng.choice((1, 3, 4))).hex()),
        lambda: ("ask", "SetPosWorldOffset", 1, floats(*(rng.uniform(-9, 9) for _ in range(3)))), lambda: ("ask", "SetAngWorldOffset", 1, floats(*(rng.uniform(-3, 3) for _ in range(3)))),
        lambda: ("going", rng.randrange(2)), lambda: ("fusion", rng.randrange(2)), lambda: ("ask", "LoadModelByFusion", 1, texts(ONE, TWO)),
        lambda: ("ask", "LoadModel", 1, texts(rng.choice((ONE, TWO)))), lambda: ("ask", "SetEnabled", 1, "01")]
    for _ in range(30):
        yield rng.choice(every)()
    yield ("drop",)


if __name__ == "__main__":
    own = real() if sys.argv[1:] == ["real"] else None
    given = iter(own or [])

    def draw(rng):
        if own:
            model, moves = next(given)
            return run_of(rng, model, model, moves[0], ["none"])
        (first, parts), (second, _) = (renamed(drawn_model(rng, SHADERS[:1], ["stone"], jointed=True), rng.random() < 0.7) for _ in range(2))
        return run_of(rng, first, second, drawn_animation(rng, joints_of(first)), parts)
    files.main("model_component", draw, len(own) if own else 60, lambda command: [command])
