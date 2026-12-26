#!/usr/bin/env python3
"""Entities, as ours makes them of an actor file (src/game/world/entity.h) and as the original does (0x1A8290): which parts they get, in
which order, what each part is asked and told, the parts they keep at hand, and what turning them on and off, putting them somewhere and
turning them there does.

What the single components do is not in it. On both sides each component is a double: a class of the original's name, parent and functions
that says what it is asked and then does what CComponent does. In the original it is a CComponent with a class of its own.

Without an argument: drawn files. With "real": every actor file of the player's dump. Then the same files without the doubles, which only
ours is given: each part is then an empty one, named once in the log. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actor_files as actors  # noqa: E402
from actor_files import byte, bytes_at, files, go_on, hexed, name_at, reflection, signed  # noqa: E402
from device_requests import PC, R, arm, call, out, put, text_at, uc, word  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

BASE, GAME, SHARED = 0x6CBB28, 0x76F314, 0x77B080     # CComponent's vtable; the game object; Phase Drift's numbers
FACTORS = [0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875]
WAYS, PARTS = range(0x128, 0x1BC, 4), 0x44
TABLE, ROOM = 0xB4, 0x200                             # a double's vtable, as long as a movement's; room for what is written into one part
CORRECT, PLACED = files.RETURN + 0x300, files.RETURN + 0x304
classes, creates, doubles, state = {}, {}, {}, {}
real_ones = set()                                     # components that are no doubles: each side's own code


# --- the original's side -----------------------------------------------------------------------------------------------------

def learn():
    """Every component's parent, functions and create function."""
    actors.classes_wanted()
    reader = reflection.Reader(reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.read()
    by_name = {c["name"]: c for c in reader.classes}

    def depth(c):
        line = [a["name"] for a in reader.ancestors(c)]
        return line.index("CComponent") if "CComponent" in line else 0
    for c in sorted(reader.classes, key=depth):
        if depth(c):
            classes[c["name"]] = c | {"functions": []}
            creates[c["create"]] = c["name"]
    for f in reader.functions:
        if f["class"] in classes:
            classes[f["class"]]["functions"].append(f)
    actors.components.remove("CComponent")
    keep = {by_name["CComponent"]["record"]} | {c["record"] for c in classes.values() if c["functions"]}
    actors.without_fields[:] = [record for record in actors.without_fields if record not in keep]


def ready():
    """What the maker needs besides the files."""
    doubles.clear()
    put(GAME, files.allocate(0x1C00))
    uc.mem_write(word(GAME), bytes(0x1C00))
    put(0x76F360, files.allocate(0x400))   # the scene, as in actor_files.py
    uc.mem_write(word(0x76F360), bytes(0x400))
    for i, factor in enumerate(FACTORS):
        uc.mem_write(SHARED + 0x3C + 8 * i, struct.pack("<f", factor))


def on_create(*_):
    """A CComponent in place of the component."""
    at = uc.reg_read(R[1])
    state["creates"] = creates[at]
    if creates[at] not in real_ones:
        uc.reg_write(R[1], 0x24982C)


def on_created(*_):
    name = state["creates"]
    if name in real_ones:
        doubles[name] = classes[name]["vtable"]
        return
    if name not in doubles:
        table = files.allocate(TABLE)
        uc.mem_write(table, bytes(uc.mem_read(BASE, 0x78)))
        put(table + 8, word(classes[name]["vtable"] + 8))
        put(table + 0x9C, CORRECT)
        put(table + 0xB0, PLACED)
        doubles[name] = table
    small, part = uc.reg_read(R[0]), files.allocate(ROOM)
    uc.mem_write(part, bytes(uc.mem_read(small, 0x30)) + bytes(ROOM - 0x30))
    put(part + 0x30, part)     # a model updater's object, whose functions are left out
    put(part, doubles[name])
    uc.reg_write(R[0], part)


def class_of(part):
    table = word(part)
    return next(name for name, own in doubles.items() if own == table)


def is_real(part):
    return any(word(part) == classes[name]["vtable"] for name in real_ones)


def part_name(part):
    settings = word(part + 0x28)
    return name_at(settings + 8) if settings else "-"


def says(what):
    def note(*_):
        part = uc.reg_read(R[0])
        if word(part) != BASE and not is_real(part):     # the first is still being made
            out.append(f"{what} {class_of(part)} {part_name(part)}")
    return note


def on_call(*_):
    part, given = uc.reg_read(R[0]), uc.reg_read(R[1])
    state["silent"] = is_real(part)
    if not state["silent"]:
        out.append(f"call {class_of(part)} {part_name(part)} {name_at(given)} {name_at(given + 4)} {byte(given + 0x30)} {bytes_at(given + 8)}")


def on_step(*_):
    part, delta = uc.reg_read(R[0]), uc.reg_read(arm.UC_ARM_REG_S0)
    if is_real(part):
        return
    out.append(f"step {class_of(part)} {part_name(part)} {delta:08x} {byte(word(GAME) + 0x1858)}")
    if "in_step" in state:             # what this part does in its step, entity_steps.py
        state["in_step"](part, delta)


def answers(*_):
    if not state["silent"]:
        out.append(f"answer {uc.reg_read(R[0])}")


def on_function(*_):
    """A function of the component's own, by its record."""
    record, given = uc.reg_read(arm.UC_ARM_REG_IP), uc.reg_read(R[1])
    if is_real(uc.reg_read(R[0])):
        return
    out.append(f"function {class_of(uc.reg_read(R[0]))} {name_at(record + 8)} {bytes_at(given)}")
    uc.reg_write(PC, 0x1C60D0)


def on_field(*_):
    """The components' own fields are left out, as the doubles have no room for them."""
    if bytes(uc.mem_read(uc.reg_read(R[1]), 9)) != b"bEnabled\0":
        uc.reg_write(R[0], 0)
        return_now()


def return_now(*_):
    uc.reg_write(PC, uc.reg_read(arm.UC_ARM_REG_LR))


def place_colliders(*_):
    if not is_real(uc.reg_read(R[0])):
        return_now()


def correct(*_):
    """A movement's +0x9C: the place it chooses, and whether it did."""
    part, at, chosen = (uc.reg_read(R[i]) for i in range(3))
    out.append(f"correct {class_of(part)}{hexed(at, 3)}")
    place = [word(at + 4 * i) for i in range(3)]
    x = struct.unpack("<f", struct.pack("<I", place[0]))[0]
    uc.mem_write(chosen, bytes([x > 0]))
    for register, value in zip((arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1, arm.UC_ARM_REG_S2), (*place[1:], place[0])):
        uc.reg_write(register, value)
    return_now()


def at_part(what, way, entity, vector):
    """Where the original does something to a part at hand. Some of these places are passed without the part too."""
    def note(*_):
        part = word(uc.reg_read(entity) + way)
        if part and not is_real(part):
            out.append(f"{what} {class_of(part)}{hexed(uc.reg_read(vector), 3)}")
    return note


PUT = {0x1D7458: 0x148, 0x1D7470: 0x168, 0x1D749C: 0x160, 0x1D74AC: 0x1A0}
FACED = {0x1D7294: 0x148, 0x1D72E0: 0x19C, 0x1D7344: 0x168, 0x1D7368: 0x170, 0x1D7394: 0x160, 0x1D73A4: 0x15C}


HOOKS = {0x1A8608: on_create, 0x1A860C: on_created, 0x2499DC: says("take"), 0x24981C: says("start"), 0x2498C4: says("prepare"), 0x249EC0: says("params"),
         0x249974: says("scenario"), 0x2499AC: says("trigger"), 0x2498C0: says("pre"), 0x2499D8: says("begin"), 0x249A0C: says("on"), 0x249824: says("off"),
         0x249A14: on_call, 0x249A58: answers, 0x249AF8: answers, 0x1C60CC: on_function, 0x2499C8: on_step, 0x24999C: says("entered"), 0x2499A8: says("left"), 0x249F40: says("end"), 0x5A4AD8: on_field,
         CORRECT: correct, PLACED: return_now, 0x1733B0: return_now, 0x14B368: place_colliders, 0x173384: return_now, 0x163DE0: return_now, 0x1E2360: return_now,
         0x1B1A7C: return_now, 0x51C578: return_now, 0x181B78: return_now}   # its sounds loaded, let go, and stopped by its audio part
HOOKS |= {at: at_part("placed", way, arm.UC_ARM_REG_R4, files.SP) for at, way in PUT.items()}
HOOKS |= {at: at_part("turned", way, arm.UC_ARM_REG_R6, arm.UC_ARM_REG_R5) for at, way in FACED.items()}
for address, action in HOOKS.items():
    uc.hook_add(UC_HOOK_CODE, action, begin=address, end=address)


def file_ends(*_):
    """An actor file's own end (0x24932C), once those it needs are let go: some of its settings aren't there to be freed. Leaves the function."""
    uc.reg_write(R[0], uc.reg_read(arm.UC_ARM_REG_R4))
    sp = uc.reg_read(files.SP) + 8
    for i, register in enumerate((arm.UC_ARM_REG_R4, arm.UC_ARM_REG_R5, arm.UC_ARM_REG_R6, arm.UC_ARM_REG_R7, arm.UC_ARM_REG_R8, PC)):
        uc.reg_write(register, word(sp + 4 * i))
    uc.reg_write(files.SP, sp + 24)


def show():
    e = state["entity"]
    of = word(e + 0x5C)
    out.append(f"entity {name_at(e + 0x3C)} {name_at(of + 0x38)} {word(of + 0x50)} {byte(e + 0x118)} {byte(e + 0x120)} {byte(e + 0x1C4)}{hexed(e + 0xC0, 8)}"
               f"{hexed(e + 0x11C, 1)} {word(e + 0xBC)}{hexed(e + 0x64, 22)}")
    parts = [word(word(e + PARTS) + 4 * i) for i in range(word(e + PARTS + 4))]
    for part in parts:
        enabled = call(0x5E3C98, part)
        out.append(f"part {class_of(part)} {part_name(part)} {int(word(part + 8) == e)} {signed(word(part + 0xC))}{hexed(part + 0x10, 2)} {byte(part + 0x18)} "
                   f"{enabled}{hexed(part + 0x20, 1)} {byte(part + 0x24)} {byte(part + 0x25)}")
    out.append("ways" + "".join(f" {parts.index(word(e + at)) if word(e + at) else -1}" for at in WAYS))


def make(actor, name, flags):
    uc.mem_write(files.SCRATCH + 0x700, name.encode() + b"\0")
    call(0x1912A8, files.SCRATCH + 0x740, files.SCRATCH + 0x700)
    uc.mem_write(files.SCRATCH + 0x760, bytes([int(flags)]))
    state["entity"] = call(0x1A8290, 0, files.SCRATCH + 0x740, actors.actors()[actor], files.SCRATCH + 0x760)
    show()


def turn(on):
    call(0x1B9B64, state["entity"], int(on))
    show()


def enable(i, on):
    call(0x5E3CE4, word(word(state["entity"] + PARTS) + 4 * int(i)), int(on))
    show()


def put_at(corrected, *place):
    put(files.SCRATCH + 0x780, *(int(x, 16) for x in place))
    call(0x1D73E0, state["entity"], files.SCRATCH + 0x780, int(corrected))
    show()


def face(_, *angles):
    put(files.SCRATCH + 0x780, *(int(x, 16) for x in angles))
    call(0x1D7200, state["entity"], files.SCRATCH + 0x780)
    show()


def matrix(*numbers):
    put(state["entity"] + 0x64, *(int(x, 16) for x in numbers))
    put(state["entity"] + 0xBC, 4)


def ask(name, function):
    """A call that isn't a file's: the part writes its answer."""
    given = files.allocate(0x34)
    files.name_of(name, given)
    files.name_of(function, given + 4)
    call(0x1D13D4, given + 8)
    put(given + 0x2C, 0, 0)
    call(0x1E9714, state["entity"], given)
    out.append(f"asked {bytes_at(given + 8)}")


def drop():
    e = state["entity"]
    of = word(e + 0x5C)
    files.slot(e, 4)
    out.append(f"users {word(of + 0x50)}")


COMMANDS = {"make": make, "turn": turn, "enable": enable, "drop": drop, "ask": ask, "put": put_at, "face": face, "matrix": matrix,
            "group": lambda on: put(state["entity"] + 0x60, int(on))}


# --- drawn files -----------------------------------------------------------------------------------------------------------------

NAMES = ["CALLBACKS", "LIFE", "INPUT", "SCRIPT", "TRIGGER", "MOVEMENT", "ANIMATION", "MODELUPDATER", "BILLBOARD", "INTERPOLATION", "AI", "CAMERA",
         "POSITIONALSOUND", "ATTACK", "GRAB", "FACTION", "INVENTORY", "FX", "TARGETCOMP", "AINAVIGATION", "COLLISION", "GUN", "AIM", "AUDIO", "FROZEN",
         "SCENEANIM"]
MOVED = ["MOVEMENT", "INTERPOLATION", "MODELUPDATER", "COLLISION", "AINAVIGATION", "ANIMATION"]   # which are told where their entity stands
BOSSES = ["alpha", "alphaevolved", "gamma", "gammaevolved", "zeta", "zetaevolved", "omega", "omegaevolved", "queen", "ridley", "manicminerbot"]
CALLS = ["SetParams", "SetScenarioParams", "SetAABBTriggerScenarioParams", "PreBeginPlay", "BeginPlay", "SetEnabled", "DrawDebug", "CharClass", "SetValue",
         "Unknown"]


class Draw(actors.Draw):
    always = []                        # parts that each actor has, last

    def __init__(self, rng):
        super().__init__(rng)
        self.by_way = {name: [c for c in classes if c in actors.components and name in c.upper()] for name in NAMES}
        self.by_way["INTERPOLATION"] = ["CInterpolationComponent", "CPlayerInterpolation"]   # whose settings are an ancestor's
        self.with_functions = [c for c in actors.components if classes[c]["functions"]]

    def text(self, longest=12):
        return bytes(self.rng.choice(b"abcXYZ_09./") for _ in range(self.rng.choice((1, 3, longest)))) + b"\0"

    def named_call(self, component):
        """A function's name and its arguments, each with its letter."""
        rng = self.rng
        line = [f for c in self.line(component) for f in classes[c]["functions"]]
        if line and rng.random() < 0.5:
            f = rng.choice(line)
            name, values = f["name"], [(letter, self.number(letter)) for letter in f["signature"].replace("o", "")]
        else:
            name = rng.choice(CALLS)
            letters = {"SetEnabled": "b", "DrawDebug": rng.choice(("b", "b", ""))}.get(name)
            if name == "SetValue":
                values = [("s", rng.choice((b"bEnabled\0", b"bEnabled\0", b"fNone\0"))), ("b", self.number("b"))]
            else:
                values = [(letter, self.number(letter)) for letter in (rng.choice(("", "f", "sb", "ivs")) if letters is None else letters)]
        return name.encode() + b"\0", values

    def one_call(self, component):
        rng = self.rng
        name, values = self.named_call(component)
        return name + self.number("b") + bytes([rng.random() < 0.2]) + struct.pack("<i", len(values)) + b"".join(
            struct.pack("<I", rng.getrandbits(32)) + letter.encode() + value for letter, value in values)

    def line(self, component):
        while component in classes:
            yield component
            component = classes[component]["parent"]

    def part(self, wanted=None):
        rng = self.rng
        name = wanted or rng.choice(NAMES)
        component = rng.choice(self.by_way[name] or actors.components) if wanted or rng.random() < 0.7 else rng.choice(actors.components + self.with_functions)
        calls = self.counted(lambda: self.one_call(component), 4)
        if not wanted and rng.random() < 0.1:
            name = rng.choice(("", "OTHER"))
        return name.encode() + b"\0" + component.encode() + b"\0" + struct.pack("<i", rng.choice((0, 0, 1, 5, -3, rng.randrange(-9, 9)))) + self.number("f") + calls + \
            self.settings() + self.after_settings(component)

    def actor(self, needs=()):
        return super().actor(list(needs))

    def counted(self, make, most=3):
        if make == self.part:          # few, or more than the sort takes at once
            count = self.rng.choice((0, 1, 3, 8, 14, 15, 16, 17, 18, 25, 40))
            wanted = (self.rng.sample(MOVED, len(MOVED)) if self.rng.random() < 0.4 else []) + self.always
            return struct.pack("<i", count + len(wanted)) + b"".join(make() for _ in range(count)) + b"".join(map(make, wanted))
        return super().counted(make, most)


def drawn(rng):
    draw = Draw(rng)
    for run in range(4):
        yield [(name, draw.actor()) for name in (*(f"thing{run}_{i}" for i in range(14)), *BOSSES[run::4])]


def of_the_dump():
    import packs
    rom, seen = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            seen.update({name: pack[start:end] for name, start, end in packs.read_pack(pack) if pack[start:start + 4] == b"MSAD"})
    own = [data[8:data.index(b"\0", 8)].decode() for data in seen.values()]
    every = [(name if name and own.count(name) == 1 else f"actor{i}", data) for i, (name, data) in enumerate(zip(own, seen.values()))]
    for first in range(0, len(every), 50):
        yield every[first:first + 50]


def number(rng, most):
    return struct.pack("<f", rng.choice((0.0, -0.0, float("nan"), rng.uniform(-most, most), rng.uniform(-most, most), rng.uniform(-most, most))))[::-1].hex()


def requests(rng, things):
    for name, _ in things:
        yield "make", name, f"one_{name}", str(rng.choice((0, 0x04, 0x24, 0x34, 0x84, 0xA4, 0x20)))
        for _ in range(rng.randrange(5)):
            count = word(state["entity"] + PARTS + 4)
            yield rng.choice([("group", rng.choice("01")), ("turn", rng.choice("01"))] + [("enable", str(rng.randrange(count or 1)), rng.choice("01"))] * (2 if count else 0))
            if count:
                yield "ask", part_name(word(word(state["entity"] + PARTS))) or "-", rng.choice(("DrawDebug", "CharClass"))
            if rng.random() < 0.3:
                yield "matrix", *(number(rng, 3) for _ in range(16))
            for what, most in rng.choice(((), (("put", 9000),), (("face", 7),), (("put", 9000), ("face", 7)))):
                yield what, rng.choice("01"), *(number(rng, most) for _ in range(3))
        yield ("drop",)


def run_ours(lines):
    answer = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(lines) + "\n", capture_output=True, text=True,
                            errors="replace")   # a damaged file's names are in the log
    if answer.returncode:
        raise SystemExit(f"our program stopped with {answer.returncode}: {answer.stderr[-500:]}")
    return answer.stdout.splitlines(), answer.stderr.splitlines()


def kinds_of(lines):
    kinds = {}
    for line in lines:
        kinds[line.split(" ")[0]] = kinds.get(line.split(" ")[0], 0) + 1
    return kinds


def compare(rng, batches, requests, commands, ready):
    """The same requests on both sides. Gives what ours says, the actor files as ours reads them, and what was asked. A thing whose name is a path is another file."""
    learn()
    read, asked, wanted = [], [], []
    for things in batches:
        files.new()
        actors.animations.clear()
        others = [(path, data) for path, data in things if "/" in path]
        things = [thing for thing in things if thing not in others]
        for path, data in others:
            files.cartridge[f"rom:/{path}"] = "whole", data
            read.append(f"file {path} {data.hex()}")
        for name, data in things:
            files.cartridge[f"rom:/actors/{name}.bmsad"] = "whole", data
            read.append(f"actor {name} {data.hex()}")
        files.boot()
        actors.register()
        ready()
        for name, _ in things:
            actors.use(name, f"actors/{name}.bmsad")
        for of in actors.actors().values():
            put(of + 0x50, 1)          # some need others
        for command in requests(rng, things):
            out.clear()
            commands[command[0]](*command[1:])
            asked.append(" ".join(command))
            wanted += out
    known = [line for name, c in classes.items() for line in (*(f"function {f['name']}" for f in c["functions"]),
                                                             f"class {name} {c['parent']} {int(bool(c['create']))}")]
    ours, _ = run_ours([*read, *(f"real {name}" for name in real_ones), *known, "classes", factors(), *asked])
    for i, (theirs, line) in enumerate(zip(wanted, ours)):
        if theirs != line:
            raise SystemExit(f"line {i}, after {wanted[max(i - 3, 0):i]}:\n  the original: {theirs[:600]}\n  ours:         {line[:600]}")
    if len(ours) != len(wanted):
        raise SystemExit(f"ours says {len(ours)} lines, not {len(wanted)}")
    return ours, read, asked


def factors():
    return "factors " + " ".join(map(str, FACTORS))


def main():
    rng = random.Random("entities")
    ours, read, asked = compare(rng, of_the_dump() if sys.argv[1:] == ["real"] else drawn(rng), requests, COMMANDS, ready)
    # Without the doubles: as many parts, all empty, each component named once.
    empty, log = run_ours([*read, factors(), *(line for line in asked if line.startswith(("make", "drop")))])
    count = sum(line.startswith("part ") for line in empty)
    named = [line.rpartition(": ")[2] for line in log if line.startswith("A part that does nothing yet")]
    if len(named) != len(set(named)) or any(not line.startswith(("entity ", "part CComponent ", "ways" + " -1" * len(WAYS), "users ")) for line in empty):
        raise SystemExit("without the components something else than empty parts is made, or one is named twice")
    print(f"{len([line for line in asked if line.startswith('make')])} entities as the original makes them, lines compared: {kinds_of(ours)}; without the components "
          f"{count} empty parts of {len(named)} kinds")


if __name__ == "__main__":
    main()
