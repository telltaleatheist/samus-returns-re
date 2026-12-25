#!/usr/bin/env python3
"""An animation tree at work, ours (src/game/graphics/animation_tree.h) against the original's: a thing's model gets a tree (0x1D784C), its nodes
play animations that pass over into others, its controls come in, bend their joints and go out, and after each step (0x59C15C, then the model's own,
0x1D5504) every node, control and joint is compared bit by bit.

Without an argument: drawn models, trees and animations. With "real": each different tree of the player's dump on a model that has its joints,
Samus's too, whose legs and upper body play different animations. No action has a clock here (0x2D0764). Run by the test ledger, which sets
MSR_PROGRAM."""
import os
import struct
import sys

import scene_models as scene  # noqa: E402  the folder of a script is searched first
import animation_trees as trees  # noqa: E402
from animations import bits, drawn_animation, joints_of, moved_by, names_of, show_joints, with_float  # noqa: E402
from model_object import SHADERS, allocate, byte, call, drawn_model, files, hexed, models, out, put, resource, the, uc, word  # noqa: E402

MODEL, TREE, PLAYED = "one.bcmdl", "t.bmsat", ["a.bcskla", "b.bcskla", "c.bcskla", "d.bcskla"]
ACTION, ENTITY = {}, {}   # by the animation's file; the only one
files.CALLED[0x2184F0] = lambda: ACTION[files.arg(0)]   # an action's animation; actor_files compares the real ones
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x2184F0, end=0x2184F0)


def slot(at, offset):
    return word(word(at) + offset)


def act(name):
    """An action with that animation, which lies 0x10 into what an actor file keeps."""
    scene.animations.fetch(name)
    del out[-2:]   # what it says of the file
    action = allocate(0xF8)
    uc.mem_write(action, bytes(0xF8))
    ACTION[name], ACTION[action] = action, the["loaded"][name] - 0x10


def tree(name, angle, scale, *place):
    trees.begin()
    entity = ENTITY[0] = allocate(0x1C8)
    uc.mem_write(entity, bytes(0x1C8))
    uc.mem_write(entity + 0x64, struct.pack("<16f7fI", 1, 0, 0, place[0], 0, 1, 0, place[1], 0, 0, 1, place[2], 0, 0, 0, 1, 0.3, angle, 0, scale, scale, scale, 0, 0)[:0x58])
    put(entity + 0xBC, 3)   # its matrix is still to be worked out
    updater, thing = allocate(0x40), allocate(0xF4)
    put(entity + 0x160, updater)
    put(updater + 0x30, thing)
    put(thing + 0xF0, the["thing"])
    call(0x1D53C8, the["thing"], entity + 0x64)
    one = the["tree"] = call(0x1C69A4, word(trees.TREES), files.name_of(name, trees.NAME))
    for control in map(word, trees.items(one + 0x9C)):   # what the constructor leaves as it is
        put(control + 0x30, 0)
        if records(control) == trees.CONTROLS[1]:
            put(control + 0x58, 0)
    call(0x1D784C, one, entity)


def records(of):
    return trees.records[files.slot(of, 8)]


def control(i):
    return word(word(the["tree"] + 0x9C) + 4 * int(i))


def advance(seconds, back):
    with_float(seconds, 0x59C15C, the["tree"], back)
    put(0x7049FC, word(0x7049FC) + 1)
    uc.mem_write(the["thing"] + 0x2C2, b"\1")
    with_float(seconds, 0x1D5504, the["thing"], 0)


def puts(i, *numbers):
    at = allocate(0x80)
    uc.mem_write(at, struct.pack("<9f", *numbers, 1, 1, 1))
    call(0x1E49E4, at + 0x40, at, at + 0xC, at + 0x18)
    uc.mem_write(word(control(i) + 0x14) + 0xC, bytes(uc.mem_read(at + 0x40, 0x40)))


def until(i, seconds):
    uc.mem_write(control(i) + 0x18, b"\1")
    put(control(i) + 0x1C, bits(seconds))


def plays(i, name, seconds, flags):
    node = word(word(the["tree"] + 0xB4) + 4 * i)
    with_float(seconds, slot(node, 0x8C), node, ACTION[name], flags)


def share(of, to):
    root = word(word(the["tree"] + 0x18))
    with_float(to, slot(root, 0x68), root, of)


def show():
    if "tree" not in the:
        return scene.show()
    one = the["tree"]
    player = word(one + 0x50)
    out.append(f"tree {byte(player + 0x8C)} {byte(player + 0x38)}")
    for node in map(word, trees.items(one + 0xB4)):
        part = word(node + 0x9C)
        out.append(f"node {byte(node + 0x10)} {hexed(node + 0x48, 1)} {''.join(str(byte(node + 0x54 + i)) for i in range(5))} {hexed(part + 0xC, 2)} only {word(part + 0x18)}")
    for at in map(word, trees.items(one + 0x9C)):
        bends = word(at + 0x14)
        says = f"control {byte(at + 0x10)} {byte(at + 0x18)} {hexed(at + 0x1C, 1)} {byte(at + 0x30)} {byte(at + 0x3C)} {hexed(at + 0x34, 2)} {hexed(bends + 4, 1)} "
        says += f"{hexed(bends + 0xC, 16)} {word(bends + 0x50) & 0xFFFF} {byte(bends + 0x52)}{byte(bends + 0x53)}"
        if records(at) == trees.CONTROLS[1]:
            says += f" {hexed(at + 0x40, 6)} {word(at + 0x58) & 0xFFFF} {word(at + 0x58) >> 16}"
        out.append(says)
    show_joints()


def things():
    the.pop("tree", None)
    scene.begin()
    the["loaded"] = {}


files.COMMANDS.update({
    "things": things, "act": act, "tree": tree, "plays": plays, "share": share, "advance": advance, "puts": puts, "until": until,
    "again": lambda: call(0x1E1658, the["tree"]),
    "on": lambda i: call(slot(control(i), 0x60), control(i)), "off": lambda i: call(slot(control(i), 0x64), control(i)),
    "fades": lambda i, *numbers: put(control(i) + 0x28, *map(bits, numbers)),
    "looks": lambda i, *numbers: put(control(i) + 0x40, *map(bits, numbers)),
    "holds": lambda i, speed, *numbers: put(control(i) + 0x68, *map(bits, numbers), word(control(i) + 0x74), bits(speed))})
files.show = show


def run_of(rng, model, tree_file, animated, controls, animations, reach):
    """`controls`: whether each looks at a place. `reach`: how far away it is."""
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    played = PLAYED[:len(animations)]
    for name in [MODEL, "two.bcmdl", "one.bcskla", *played, *map(path, SHADERS), *SHADERS]:
        yield "name", name
    for name, data in zip([MODEL, TREE, *played], [model, tree_file, *animations]):
        yield "file", "rom", name, "whole", data.hex()
    yield ("boot",)
    yield ("things",)
    yield "give", MODEL
    for name in played:
        yield "act", name
    yield "tree", TREE, rng.choice((-1.5, 1.5)), rng.choice((1.0, 0.7)), *(rng.uniform(-900, 900) for _ in range(3))
    third = 1 / 30

    def far():
        return [rng.uniform(-reach, reach) for _ in range(3)]
    # Each node another animation; then, one by one, into the next before that is done.
    for i in range(animated):
        yield "plays", i, played[i % len(played)], -1.0, 0
    for i, looks in enumerate(controls):
        yield "fades", i, *rng.choice(((0.0, 0.0), (0.1, 0.05), (0.0, 0.2)))
        if looks:
            yield "looks", i, *far()
            yield "holds", i, rng.choice((0.0, 10.0, 25.0)), rng.choice((0.0, 0.4)), *rng.choice(((0.0, 0.0), (-0.5, 0.6), (0.1, 0.2)))
        else:
            yield "puts", i, *(rng.uniform(-60, 60) for _ in range(3)), *(rng.uniform(-3, 3) for _ in range(3))
    for step in range(24):
        if animated and step % 6 == 3:
            yield "plays", step // 6 % animated, played[(step // 6 + 2) % len(played)], rng.choice((0.0, 0.12, 0.3)), rng.choice((0, 0, 0x20))
        for i, looks in enumerate(controls):
            if step == 2 or step == 17 + i % 3:
                yield "on", i
            if step == 5 and i % 2:
                yield "until", i, 0.1
            if step == 11 + i % 3:
                yield "off", i
            if looks and step % 5 == 4:
                yield "looks", i, *far()
        if step == 14 and animated == 2:
            yield "share", 1, 0.0
        if step == 16 and animated == 2:
            yield "share", 1, 1.0
        if step == 20:
            yield ("again",)
        yield "advance", rng.choice((third, third, 0.0123, 0.4)), step % 2


def drawn(rng):
    model = drawn_model(rng, SHADERS[:1], ["stone"], jointed=True)
    count, hung = joints_of(model), hung_in(model)

    def told(*rows):
        return trees.listed([trees.text(name) + (b"s" + trees.text(value) if isinstance(value, str) else b"b" + bytes([value]) if isinstance(value, bool) else
                                                 b"f" + struct.pack("<f", value)) for name, value in rows])

    def joint():
        return f"joint{rng.randrange(count + (rng.random() < 0.1))}"
    if rng.random() < 0.6:
        halves = [told(("RootMotion", rng.random() < 0.5), ("EventsWeightThreshold", rng.choice((0.0, 0.5, 2.0))), ("Events", rng.random() < 0.5),
                       *((rng.choice(("Bone", "BoneHierarchy", "Bones")), joint()) for _ in range(rng.randrange(1, 4)))) for _ in range(2)]
        nodes = [("n", "CNodeFilterNode", told()), *(("ab"[i], rng.choice(trees.ANIMATED), halves[i]) for i in range(2))]
        hangs = [("a", "n"), ("b", "n")]
    else:
        nodes, hangs = [("n", rng.choice(trees.ANIMATED), told())], []
    axes, controls = ("X", "Y", "Z", "NEG_X", "NEG_Y", "NEG_Z", "ALL", "x"), []
    for i in range(rng.randrange(4) if hung else 0):
        looks = rng.random() < 0.5
        rows = [("Bone", rng.choice(hung)), ("Space", rng.choice(("WORLD", "WORLD", "LOCAL", "MODEL", "ALL", "?")))]
        # On top of how it is, and moved: only for some.
        rows += [(name, rng.random() < 0.5) for name in ("Translation", "Add") if rng.random() < 0.6]
        rows += [("LookAxis", rng.choice(axes)), ("UpAxis", rng.choice(axes))] if looks else []
        controls.append((f"c{i}", trees.CONTROLS[looks], told(*rows)))
    data = b"MSAT\1\0\2\0" + b"".join(trees.listed([trees.text(name) + trees.text(kind) + rest for name, kind, rest in rows]) for rows in (nodes, controls))
    data += trees.listed([trees.text(a) + trees.text(b) for a, b in hangs]) + trees.text("n")
    animations = [drawn_animation(rng, count) for _ in PLAYED[:3]]
    return run_of(rng, model, data, len(hangs) or 1, [kind == trees.CONTROLS[1] for _, kind, _ in controls], animations, 1500)


def hung_in(data):
    """The joints that hang from an earlier one, as the model takes it. The original can't put one that doesn't in the world: it reads address 0."""
    def text(at):
        return data[at:data.index(b"\0", at)].decode() if at else ""
    entry, found = struct.unpack_from("<I", data, struct.unpack_from("<I", data, 0x24)[0])[0], []
    while entry:
        joint, entry = struct.unpack_from("<2I", data, entry)
        found.append([text(at) for at in struct.unpack_from("<2I", data, joint + 4)])
    names = [name for name, _ in found]
    return [name for i, (name, parent) in enumerate(found) if parent in names[:i]]


def parts_of(data):
    """How many of a tree's nodes play an animation, whether each control looks at a place, and the joints it names."""
    at, counts, joints = 8, [], set()

    def text():
        nonlocal at
        start, at = at, data.index(b"\0", at) + 1
        return data[start:at - 1]

    def number():
        nonlocal at
        at += 4
        return struct.unpack_from("<I", data, at - 4)[0]
    for _ in range(2):
        counts.append([])
        for _ in range(number()):
            text()
            counts[-1].append(text().decode())
            for _ in range(number()):
                name, kind = text(), data[at:at + 1]
                at += 1
                if kind == b"s":
                    value = text()
                    if name.startswith(b"Bone"):
                        joints.add(scene.animations.zlib.crc32(value) ^ 0xFFFFFFFF)
                else:
                    at += {b"b": 1, b"f": 4, b"i": 4}[kind]
    return sum(kind in trees.ANIMATED for kind in counts[0]), [kind == trees.CONTROLS[1] for kind in counts[1]], joints


def real():
    """Each tree with the model that has the most of its joints; of those with as many, the one with the fewest bytes and at least 12."""
    import packs
    rom, all_trees, best = packs.RomFs(os.environ["MSR_DUMP"]), set(), {}
    kept = []
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            entries = [bytes(pack[start:end]) for _, start, end in packs.read_pack(pack) if pack[start:start + 4] in (b"MMDL", b"MANM", b"MSAT")]
            all_trees.update(data for data in entries if data[:4] == b"MSAT")
            kept.append(entries)
    for entries in kept:
        animations = sorted((data for data in entries if data[:4] == b"MANM"), key=len)
        for model in entries:
            if model[:4] != b"MMDL" or joints_of(model) < 12:
                continue
            own = names_of(model)
            fit = [a for a in animations if len(moved := moved_by(a)) > 8 and moved <= own and struct.unpack_from("<f", a, 0xC)[0] > 8]
            for one in all_trees if len(fit) > 2 else ():
                worth = len(parts_of(one)[2] & own), -len(model)
                if one not in best or worth > best[one][0]:
                    best[one] = worth, model, [fit[i * (len(fit) - 1) // 3] for i in range(4)]
    return [(one, model, animations) for one, (_, model, animations) in sorted(best.items())]


if __name__ == "__main__":
    trees.classes_wanted()
    own = real() if sys.argv[1:] == ["real"] else None
    given = iter(own or [])

    def draw(rng):
        if not own:
            return drawn(rng)
        tree_file, model, animations = next(given)
        animated, controls, _ = parts_of(tree_file)
        return run_of(rng, model, tree_file, animated, controls, animations, 1500)
    files.main("tree_steps", draw, len(own) if own else 30, lambda command: [command])
