#!/usr/bin/env python3
"""Samus walks, runs and turns with the stick, ours (src/game/world/samus_movement.h) against the original's whole step (0x2C6478) with 0x2C50B8,
0x2C7A18, 0x2C4AD4, 0x2C571C, 0x2C89AC, 0x32A308, 0x344EFC, 0x345384, 0x345634, 0x345A24 and 0x2CA3FC, and the actions that these start, which
carry her. After each step all that her movement holds, where she is, which action plays in each half of her and how far into it are compared.

She jumps with the button too, in "jumps" and "jumps_real": 0x2CB7B0, 0x2CC388, 0x2C5A64 and 0x2C8418; in "walls" and
"walls_real" off walls: 0x2C5E70.

"drawn": drawn actions, their tags and animations, on drawn floors with a drawn stick. "real": her own model, tree, actor file and animations on the
floors of the player's own first level. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM.

The movement (movements.py) and the actions (actions.py) each have an original of their own here, with what each replaces of it, but both on one memory:
what the first calls of the actions' is run by the second."""
import mmap
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / each) for each in ("tests", "tools", "tests/graphics", "tests/world")]
import ctypes  # noqa: E402
import unicorn  # noqa: E402
import harness.original as harness  # noqa: E402

SHARED = {}


def one_memory(uc, at, size, perms=unicorn.UC_PROT_ALL, own=unicorn.Uc.mem_map):
    """Mapped as ever, but what isn't code is the same for both."""
    if at in (harness.TEXT, harness.RODATA, harness.RETURN):
        return own(uc, at, size, perms)
    if at not in SHARED:
        SHARED[at] = mmap.mmap(-1, size + 0x4000)
    return uc.mem_map_ptr(at, size, perms, ctypes.addressof(ctypes.c_char.from_buffer(SHARED[at])))


unicorn.Uc.mem_map = one_memory
import actions  # noqa: E402
import movements  # noqa: E402
from movements import Both, SAMUS, a_box, a_file, a_floor, floats, found, guest, made_up_samus, real, start, stick, word  # noqa: E402

files, trees = actions.files, actions.trees
files.HEAP = harness.MEMORY + 0x500000                          # below it the movement's
files.STACK_TOP = actions.steps.scene.animations.STACK_TOP = harness.STACK_TOP - 0x10000                   # and above it, while the movement waits
SPOT = files.SCRATCH + 0x7F0
HERE = (0x1ED38C, 0x1ED304, 0x5B33F8, 0x353AF8, 0x35153C, 0x344EFC, 0x2C4AD4, 0x2C89AC, 0x1BECA4, 0x1E1FF8)   # what movements.py answers for the original
THERE = (0x1E1FF8, 0x5B4078, 0x5B4248)                          # run by the actions' original
MODEL_TOLD = (0x1733B0, 0x173384)                               # where she is and how she stands; it isn't drawn
for each in HERE:
    guest.uc.hook_del(guest.HOOKS.pop(each))


def run_there(address):
    def its():
        sp = guest.uc.reg_read(files.SP)
        files.uc.reg_write(files.arm.UC_ARM_REG_S0, guest.uc.reg_read(files.arm.UC_ARM_REG_S0))
        return files.call(address, *map(guest.arg, range(4)), *guest.words(sp, 4))
    return its


for each in (*THERE, *MODEL_TOLD):
    guest.CALLED[each] = run_there(each) if each in THERE else lambda: 0
    guest.HOOKS[each] = guest.uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
files.CALLED[0x2A127C] = lambda: 0                              # her aim, brought up to date
files.uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x2A127C, end=0x2A127C)


def name(text):
    """The movement's names are the actions' own."""
    if text not in guest.ids:
        at = guest.ids[text] = word(files.name_of(text.decode("latin-1"), SPOT))
        guest.texts[at] = text
    return guest.ids[text]


guest.name = name


class Original(movements.Original):
    def __init__(self, walls, in_use):
        super().__init__(walls, in_use)
        for at, text in ((0x74EDB0, b"WhileAimPressed"), (0x74EDB4, b"relaxanalogwideturn")):   # 0x6199F8, 0x619A10
            guest.new_name(at, text)

    def room(self, what, size):
        part = actions.the["part"]
        there = {"entity": word(part + 8), "kind": word(word(part + 8) + 0x5C), "action": part}
        return there.get(what) or super().room(what, size)

    def do(self, what, a, b, more):
        part = actions.the["part"]
        if what == "P":
            files.uc.reg_write(files.arm.UC_ARM_REG_S0, 0xBF800000)
            files.call(0x1E1FF8, part, actions.name(more[:-1].decode()), a, 0, 0)
        elif what == "D":
            actions.with_float(struct.unpack("<f", more)[0], 0x35410C, part)
        elif what == "K":
            guest.put(part + 0xA4, a)
        elif what == "M":                # her model's step
            thing = actions.the["thing"]
            files.uc.mem_write(thing + 0x40, bytes([a & 1]))
            if b:
                files.call(0x1D53C8, thing, self.entity + 0x64)
            files.uc.mem_write(thing + 0x2C2, b"\1")
            actions.with_float(struct.unpack("<f", more)[0], 0x1D5504, thing, a >> 1)
        return self.lines() if what in "APDKM" else super().do(what, a, b, more)

    def lines(self):
        part = actions.the["part"]
        mover = word(word(part + 0x30) + 0x144)
        said = [f"actions {trees.name_at(part + 0x34)}" + movements.bits(*guest.words(part + 0xA8, 2))]
        for node in actions.nodes():
            p = node + 0x5C
            its = trees.name_at(word(p + 0x28) + 0x20) if word(p + 0x28) else "-"
            found["steps of " + its] += self.stepped
            said.append(f"plays {its}{' and moves her' if node == mover else ''}" + movements.bits(word(p + 4), *guest.words(p + 0x10, 2)))
        self.stepped = 0
        return [*super().lines(), *said]

    stepped = 0


movements.Original = Original


def send(what, a=0, b=0, more=b""):
    movements.ours.stdin.write(struct.pack("<3I", ord(what), a, b) + more)


def one_of_her(walls, model, tree, actor, animations, colliders, scale=1.0, in_use=False):
    """Samus with those files, in a level of those walls."""
    actions.new()
    send("N")
    path = "system/shd/{}_ctr.bshdat".format
    for each in [actions.MODEL, *animations, *map(path, actions.SHADERS), *actions.SHADERS]:
        files.names.append(each)
    for each, data in {actions.MODEL: model, actions.TREE: tree, actions.ACTOR: actor, **animations}.items():
        files.cartridge["rom:/" + each] = "whole", data
        send("F", len(each), len(data), each.encode() + data)
    files.boot()
    actions.creature(actions.MODEL, actions.TREE, actions.ACTOR)
    both = Both(walls, in_use)
    more = struct.pack("<3I5f", SAMUS, 1, 0, 0, 0, 0, scale, 90) + colliders
    both.original.do("c", len(colliders), 0, more)
    send("c", len(colliders), 0, more)
    movements.ours.stdin.flush()
    movements.ours.stdout.read(struct.unpack("<I", movements.ours.stdout.read(4))[0])   # before she has actions
    gun = guest.allocate(0x400)       # one that does nothing
    guest.uc.mem_write(gun, bytes(0x400))
    guest.put(both.original.entity + 0x1A4, gun)
    both.do("A")
    both.do("M", 1, 1, floats(0))     # the model's place was still each side's own
    return both


def walked(both, place, steps, change, look=1, odd_order=False):
    start(both, None, place, look)
    both.do("P", 0, 6, b"relax\0")
    for step in range(steps):
        change(both, step)
        both.original.stepped = 1
        # The game's order has the model's step last. Unshown it stays as it was; `odd_order`: at another time too, or not at all.
        when = step % 7 if odd_order else 0
        shown = (step % 11 < 8) | (step % 11 == 9) << 1 if odd_order else 1
        if when == 3:
            both.do("M", shown, 1, floats(1 / 30))
        both.step()
        both.do("D", more=floats(1 / 30))
        if when not in (3, 5):
            both.do("M", shown, when != 1, floats(1 / 30))
    found["walks"] += 1


def sticks(rng):
    """A stick as someone holds it: a while to one side, then something else."""
    left, now = 0, stick(0, 0)

    def change(both, _step):
        nonlocal left, now
        if not left:
            left = rng.choice((1, 3, 8, 14, 25))
            side = rng.choice((-1, 1))
            now = rng.choice((stick(0, 0), stick(side), stick(side), stick(side), stick(-side * 0.6, 0.9), stick(side * 0.7, 1, -0.714), stick(side * 0.38, 1, 0.92),
                              stick(0.0005 * side, 1, 1), stick(0.6 * side, 1, -0.8)))
            both.do("S", more=now)
        left -= 1
    return change


def buttons(rng, both):
    """The jump button as someone uses it: held short or long, pressed and let go within a step, held from before she lands, pressed soon after a ledge."""
    left, was_in_air = 0, 0

    def change(both, _step):
        nonlocal left, was_in_air
        moving = both.original.moving
        in_air = movements.byte(moving + 0x81)
        says = []
        if left:
            left -= 1
            says = [2] if left else [3]
        elif rng.random() < (0.5 if in_air and not was_in_air else 0.12):
            left = rng.choice((0, 1, 2, 6, 14, 30))
            says = [1] if left else rng.choice(([1, 3], [1, 3, 1], [3, 1], [1]))
            found["presses"] += 1
            found["presses in the air"] += in_air
        was_in_air = in_air
        if says:
            both.do("B", sum(each << 2 * i for i, each in enumerate(says)))
        found["steps on the way up"] += in_air and real(moving + 0x12C) > 0
        found["Space Jumps"] = max(found["Space Jumps"], word(moving + 0x324))
    both.do("I", rng.choice((0, 0, 1, 2, 3, 3)))
    return change


def at_walls(rng, both, has):
    """Spins that go on and on, toward one wall and then the other: the button early, as soon as the wall can be jumped off, late, or in the air again with the Space Jump."""
    both.do("I", has)
    moving = both.original.moving
    side, waits, pressed = rng.choice((-1, 1)), 0, None

    def change(both, step):
        nonlocal side, waits, pressed
        in_air, at_wall = movements.byte(moving + 0x81), movements.byte(moving + 0x30D)
        jumped, was = movements.byte(moving + 0x2E8), word(moving + 0x324)
        if pressed:
            found["jumps off a wall" if pressed == "wall" and jumped else "presses with no room" if pressed == "wall" else "presses at oil"] += 1
        pressed = None
        found["steps at a wall"] += at_wall
        found["steps off a wall"] += jumped
        found["most Space Jumps in a spin"] = max(found["most Space Jumps in a spin"], was)
        if step % 5 == 0:
            if jumped:
                side = rng.choice((-1, 1))
            elif rng.random() < 0.1:
                side = -side
            both.do("S", more=stick(side * (rng.random() < 0.93)))
        if waits:
            waits -= 1
        ready = not in_air or at_wall or (has & 2 and real(moving + 0x12C) < 0 and real(moving + 0x2C4) > 0.4)
        if not waits and rng.random() < (0.6 if ready else 0.05):
            both.do("B", 1)
            pressed = "wall" if at_wall else "oil" if movements.byte(moving + 0x3C4) else None
            waits = rng.choice((0, 1, 2, 5))
        elif rng.random() < 0.7:
            both.do("B", 2)
    return change


# --- drawn ---------------------------------------------------------------------------------------------------------------------------

ACTIONS = ["relax", "run", "runinit", "relaxturn", "runturn", "crouchturn", "fallend", "fallend2run", "spinfallend", "spinfallend2run", "crouch", "fall", "jump2fall", "jumpinit", "spinjumpinit"]


def values(*rows):
    kinds = {"f": lambda v: struct.pack("<f", v), "i": lambda v: struct.pack("<i", v), "b": lambda v: bytes([v]), "s": lambda v: v.encode() + b"\0"}
    return struct.pack("<I", len(rows)) + b"".join(struct.pack("<I", guest.hash_of(key.encode())) + kind.encode() + kinds[kind](value) for key, kind, value in rows)


def does(rng, text, frames):
    """The tags of a drawn action, those that say how she stands, walks and turns the most often."""
    flag, one = lambda: rng.random() < 0.5, lambda *names: rng.choice(names)   # noqa: E731
    every = {"Force Default Action": lambda: [(key, "b", flag()) for key in ("relax", "run") if rng.random() < 0.7],
             "To Run": lambda: [("Action", "s", one("run", "runinit", "", "gone")), ("Maintain Frame", "b", flag()), ("Frame", "i", rng.randrange(6))][rng.random() < 0.1:],
             "To Relax": lambda: [("Action", "s", one("relax", "fallend", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.1:],
             "Tweak Turn Action": lambda: [("Action", "s", one("runturn", "relaxturn", "", "gone"))][rng.random() < 0.1:],
             "Tweak Fall End Action": lambda: [("Action", "s", one("relax", "fallend", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.2:],
             "Tweak Fall Action": lambda: [("Action", "s", text if text.startswith("spin") else one("fall", "jump2fall", "")), ("Maintain Frame", "b", flag())][rng.random() < 0.2:],
             "Tweak Gravity": lambda: [("Gravity", "f", rng.uniform(500, 6000)), ("Min Time On Air To Apply", "f", rng.uniform(0, 0.3))][:rng.randrange(1, 3)],
             "Tweak Air Friction": lambda: [("Friction", "f", rng.uniform(0, 40)), ("NonAffectedSpeed", "f", rng.uniform(0, 300))][rng.random() < 0.2:],
             "Project Displacement On Floor": lambda: [(key, "b", rng.random() < 0.8) for key in "XY"],
             "Turn": lambda: [], "Ignore Turn": lambda: [], "Ignore Rotation": lambda: [], "Ignore ViewDir Change": lambda: [], "Ignore Fall End": lambda: [],
             "Analog Aim": lambda: [], "Crouch": lambda: [], "Spin Jump": lambda: [], "Jump": lambda: [], "Hang": lambda: [], "Ignore Jump": lambda: [], "Ignore Air Movement": lambda: [], "Climbing": lambda: [], "Ignore SpinJump": lambda: []}
    often = {"Force Default Action": 0.6, "To Run": 0.3, "To Relax": 0.2, "Tweak Turn Action": 0.3, "Project Displacement On Floor": 0.6, "Turn": 0.8 if "turn" in text else 0.1,
             "Tweak Fall End Action": 0.2, "Tweak Fall Action": 0.7 if text == "spinjumpinit" else 0.06, "Crouch": 0.8 if text.startswith("crouch") else 0.02, "Hang": 0.01, "Ignore Fall End": 0.02, "Analog Aim": 0.03,
             "Spin Jump": 0.9 if text.startswith("spin") else 0.03, "Jump": 0.9 if text == "jumpinit" else 0.05, "Ignore Jump": 0.03, "Ignore Air Movement": 0.04, "Climbing": 0.04, "Ignore SpinJump": 0.05}
    rows = []
    for key, its in every.items():
        if rng.random() < often.get(key, 0.06):
            span = (0, frames) if rng.random() < 0.6 else sorted(rng.sample(range(frames + 1), 2))
            rows.append(struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", *span) + values(*its()))
    return rows


def spins(text, frames):
    """The tags of an action in which she spins, all of its time, and goes on spinning as she falls."""
    return [struct.pack("<I", 1) + trees.text(key) + struct.pack("<2i", 0, frames) + values(*its) for key, its in (("Spin Jump", []), ("Tweak Fall Action", [("Action", "s", text)]))]


def an_action(rng, text, only_spins=False):
    frames = rng.randrange(8, 34)
    own = spins(text, frames) if only_spins and text in ("spinjumpinit", "spinfall") else does(rng, text, frames)
    repeats = text in ("relax", "run", "crouch")
    flags = int(repeats) | (4 if rng.random() < 0.8 else 0) | (8 if "turn" in text or rng.random() < 0.15 else 0) | (0x10 if rng.random() < 0.2 else 0)
    follows = "" if repeats or text == "spinjumpinit" or rng.random() < 0.5 else rng.choice(("run", "relax", "fallend"))
    return struct.pack("<H6B", frames, len(own), 0, 0, 0, 0, 0) + trees.text(text) + trees.text(rng.choice(actions.PLAYED)) + trees.text(follows) + \
        struct.pack("<Ii2f", flags, 0 if repeats else rng.randrange(3), rng.choice((0.0, 0.12)), -1.0) + b"".join(own)


def an_actor(rng, halves, only_spins=False):
    texts = [*ACTIONS, "spinfall"] if only_spins else ACTIONS
    sets = [trees.text(half) + trees.listed([an_action(rng, text, only_spins) for text in texts]) for half in halves]
    return actions.head(rng) + trees.listed([trees.text("Default") + trees.listed([]) + trees.listed(sets)])


def floors(rng):
    level = a_box(b"floor", b"GENERIC", 9000, 200)
    rise = rng.choice((-250, -90, -20, 20, 90, 250))
    slope = a_floor((-900, 0), (-900, 300 + abs(rise)), (-100, 300 + abs(rise)), (300, 300 + abs(rise) + rise), (900, 300 + abs(rise) + rise), (900, 0))
    steps = [a_box(b"step_%d" % i, b"GENERIC", 90, 200, 45 + 90 * i, (0, 0, 20, 20, 60, 60)[i]) for i in range(6)]
    gap = [a_box(b"one", b"GENERIC", 900, 200, -500), a_box(b"other", b"GENERIC", 900, 200, 500)]
    return rng.choice(((a_file(level), 102), (a_file(slope), 330 + abs(rise)), (a_file(a_box(b"floor", b"GENERIC", 1800, 200, -900), *steps), 102), (a_file(*gap), 102),
                       (a_file(level, a_box(b"wall", b"GENERIC", 100, 600, 250), a_box(b"ledge", b"GENERIC", 100, 220, -300)), 102)))


def shaft(rng):
    """Two walls, each upright, leaning a little or much, of boxes or polygons, some with oil, some narrow enough that there is no room to jump off."""
    wide, rows = rng.choice((130, 190, 260, 380)), [a_box(b"floor", b"GENERIC", 9000, 200)]
    for side in (-1, 1):
        near, lean, name = side * wide / 2, rng.choice((0, 0, 0, 20, -20, 150, 700)), b"left" if side < 0 else b"right"
        if rng.random() < 0.4:
            rows.append(a_box(name, b"GENERIC", 200, 5000, near + side * 100, 2500))
            continue
        corners = [(near, 50), (near + side * lean, 5000), (near + side * (abs(lean) + 300), 5000), (near + side * (abs(lean) + 300), 50)]
        rows.append(a_floor(*(corners if side > 0 else corners[::-1]), name=name, surface=rng.choice((1, 1, 1, 2))))
    return a_file(*rows), 102


def drawn(rng, jumps=False, walls_too=False):
    for turn in range(40):
        model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
        count, two = actions.joints_of(model), rng.random() < 0.5
        halves = ["Top", "Bottom"] if two else ["FullBody"]

        def told(moves):
            rows = [trees.text("RootMotion") + b"b" + bytes([moves])] + ([trees.text("Bone") + b"s" + trees.text(f"joint{rng.randrange(count)}")] if two else [])
            return trees.listed(rows)
        nodes = [trees.text(half) + trees.text(trees.ANIMATED[0]) + told(half != "Top") for half in halves]
        if two:
            nodes.insert(0, trees.text("n") + trees.text("CNodeFilterNode") + trees.listed([]))
        tree = b"MSAT\1\0\2\0" + trees.listed(nodes) + trees.listed([]) + trees.listed([trees.text(half) + trees.text("n") for half in halves] if two else []) + \
            trees.text("n" if two else halves[0])
        walls, high = shaft(rng) if walls_too else floors(rng)
        both = one_of_her(walls, model, tree, an_actor(rng, halves, walls_too), {each: actions.with_mover(rng, count) for each in actions.PLAYED}, made_up_samus(
            *(a_box(b"on_" + bone, b"DAMAGE", 20, 20, 5, 9, bone=bone) for bone in (b"joint0", b"joint%d" % (count - 1), b"nowhere")), *([a_box(b"Spin Jump Collider", b"GENERIC", 60, 90, 0, 80)] if walls_too else [])), rng.choice((1, 1, 1.25)))
        change, presses = at_walls(rng, both, (0, 0, 1, 2, 3)[turn % 5]) if walls_too else sticks(rng), buttons(rng, both) if jumps else None

        def all_of_it(both, step):
            change(both, step)
            if jumps:
                presses(both, step)
            if step % 16 == 5:
                both.do("K", rng.choice((0, 2, 6, 6)))
            if not abs(real(both.original.entity + 0x80) - high) < (4000 if walls_too else 1500):             # a drawn animation may carry her anywhere
                both.do("p", more=floats(0, high, 0))
                both.do("f", more=floats(0, 1.5707964, 0))
            if rng.random() < 0.06 and not walls_too:
                both.do("P", rng.choice((0, 2)), len(its := rng.choice(ACTIONS).encode() + b"\0"), its)
        walked(both, (0 if walls_too else rng.uniform(-300, 200), high + rng.choice((0, 0, 40)), 0), 70, all_of_it, rng.choice((-1, 1)), odd_order=turn % 2 > 0)
    return movements.summary()


# --- the player's own -----------------------------------------------------------------------------------------------------------------

def in_first_level(rng, jumps=False, walls_too=False):
    import packs
    import re
    rom, its = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for key, first, end in packs.read_pack(pack):
                its.setdefault(key, bytes(pack[first:end]))

    def file(path):
        return its[guest.hash_of(path.encode())]
    hers = "actors/characters/samus/"
    actor, walls = file(hers + "charclasses/samus.bmsad"), file("maps/levels/c10_samus/s000_surface/s000_surface.bmscd")
    group = actions.GROUP.search(actor)
    animations = {each: file(each) for each in sorted({each.decode() for each in re.findall(rb"[\w/.\-]+\.bcskla", actor)})
                  if re.match(r"(relax|run|fallend|crouch|walk|jump|spin|fall)" if jumps or walls_too else r"(relax|run|fallend|crouch|walk)", each.split("/")[-1]) and not re.search("analog|recoil|shot", each)}
    actions.PLAYED[:] = animations
    found["of her animations"] = len(animations)
    for each in {each.decode() for each in re.findall(rb"[\w/.\-]+\.bcskla", actor)} - set(animations):   # stood in for by one of those
        animations[each] = animations[actions.instead_of(each)]
    model, tree = file(hers + "models/samuspower.bcmdl"), file("system/animtrees/samus.bmsat")
    for turn in range(6):
        both = one_of_her(walls, model, tree, actions.head(rng) + actor[group.start():], animations, file(hers + "collisions/samus.bmscd"), in_use=True)
        level = next(each for each in both.original.colliders if movements.space.said(each + 0x28) == "collision")
        points = [struct.unpack("<2f", guest.uc.mem_read(corner, 8)) for polygon in movements.space.rows(word(level + 0x74) + 0x44, 0x30) for corner in movements.space.rows(polygon, 0xC)]
        if walls_too:                    # where a wall goes up a good way
            polygons = [[struct.unpack("<2f", guest.uc.mem_read(corner, 8)) for corner in movements.space.rows(polygon, 0xC)] for polygon in movements.space.rows(word(level + 0x74) + 0x44, 0x30)]
            points = [min(one, other, key=lambda at: at[1]) for its_own in polygons for one, other in zip(its_own, its_own[1:]) if abs(one[1] - other[1]) > 400 and abs(one[0] - other[0]) < 60]
        x, y = rng.choice(points)
        walks, presses = at_walls(rng, both, (0, 1, 2)[turn % 3]) if walls_too else sticks(rng), buttons(rng, both) if jumps else None

        def change(both, step):
            walks(both, step)
            if jumps:
                presses(both, step)
        walked(both, (x + real(level + 0x40) + rng.uniform(-150, 150), y + real(level + 0x50) + rng.choice((1, 30)), 0), 120, change, rng.choice((-1, 1)))
    return movements.summary()


if __name__ == "__main__":
    actions.classes_wanted()
    movements.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": in_first_level, "jumps": lambda rng: drawn(rng, True), "jumps_real": lambda rng: in_first_level(rng, True),
           "walls": lambda rng: drawn(rng, False, True), "walls_real": lambda rng: in_first_level(rng, False, True)}[sys.argv[1]](random.Random(sys.argv[1])))
