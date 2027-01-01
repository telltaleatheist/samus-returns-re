#!/usr/bin/env python3
"""A creature's actions, ours (src/game/world/animation_component.h) against the original's: an actor file's actions are started by name on a tree
(0x1E1FF8), stepped (0x35410C), go on to the next, and are asked for their tags (0x1ED38C) and for how they move the creature (0x5B4078, and to the end of one, 0x353E4C), and whether one goes on (0x19E888). After each
command the clock of every node, the part and the tree are compared bit by bit, and what the actions told on the way (0x5E3BD8): who hears of it
sometimes starts another action from inside, or makes the node wait. So is when the sounds end that are to end with the action (0x181B78).

The original's tree has room here for all the actions that end in a step (its +0x54). Its own list grows by one at a time, and 0x59C15C, which starts what
follows each, goes on in the old block when it grows on the way, past its end. That happens when a follower ends at once and more end than ever before,
which these short drawn actions do. With the room given, that step is compared too: docs/fixes.md, `AnimationTree::step`.

Without an argument: drawn models, trees, animations and actor files. With "real": the actions of the player's own actor files, each on the tree its
file names, with a model and animations that fit the tree: of an action's own animation only the length is the file's. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import re
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "graphics"), str(ROOT / "tests" / "world")]
import actor_files as actors  # noqa: E402
import tree_steps as steps  # noqa: E402
import animation_trees as trees  # noqa: E402
from animations import STACK_TOP, bits, drawn_animation, joints_of, with_float  # noqa: E402
from model_object import SHADERS, allocate, byte, call, drawn_model, files, hexed, out, put, the, uc, word  # noqa: E402

MODEL, TREE, ACTOR, PLAYED = "one.bcmdl", "t.bmsat", "creature.bmsad", ["a.bcskla", "b.bcskla", "c.bcskla"]
GAME, CLOCK, SCENE, NAME = 0x76F314, 0x76F368, 0x76F360, files.SCRATCH + 0x600
MOVER = zlib.crc32(b"DC_RootMotion") ^ 0xFFFFFFFF
ALL_NAMES = 0x603B8C   # the initializer of the names that code compares with, but for these
NAMES = {0x768654: "left", 0x768658: "right", 0x76865C: "water", 0x768660: ""}
ACTIONS = ["relax", "walk", "run", "turn", "leftrun", "waterwalk"]
TAGS = ["Hang", "Crouch", "walk", "run"]


# --- the original's side -----------------------------------------------------------------------------------------------------

def animation_then():
    """Of an action and for when: the files are read apart from the actor file."""
    known = actors.animations.get((files.arg(0), word(files.arg(1))))
    if not known:
        return 0
    file = known.split("=")[1].split(",")[0]
    return the["loaded"][file if file in PLAYED else instead_of(file)] - 0x10


def instead_of(file):
    return PLAYED[zlib.crc32(file.encode()) % len(PLAYED)]


files.CALLED[0x2184F0] = animation_then
LOOKED_UP = 0x34F194   # looks for an animation among the shared ones, and nobody takes the answer
files.CALLED[LOOKED_UP] = lambda: 0
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=LOOKED_UP, end=LOOKED_UP)
ROOM = 64   # for the actions that ended in a step: the head says why
LISTENER = files.RETURN + 0x400   # who hears of what happens in an action. Its code calls the original again: push {r3, lr}; blx ip; pop {r3, pc}
uc.mem_write(LISTENER, struct.pack("<3I", 0xE92D4008, 0xE12FFF3C, 0xE8BD8008))


def heard(*_):
    event, node = files.arg(1), files.arg(2)
    kind, values = struct.unpack("<h", uc.mem_read(event + 4, 2))[0], word(event + 8)
    named = "".join(f" {word(word(values) + 0xC * i):08x}" for i in range(word(values + 4))) if values else " -"
    out.append(f"heard {kind} {half_of(node)}{named}")
    the.setdefault("kinds", set()).add(kind)
    first, named_action, second, seconds = the.get("plan", (None, 0, None, 0.0))
    if kind == second:
        the["plan"] = (first, named_action, None, 0.0)
        put(node + 0x60, bits(seconds))
    elif kind == first:
        the["plan"] = (None, 0, second, seconds)
        uc.reg_write(files.arm.UC_ARM_REG_S0, bits(-1.0))
        for register, value in zip([*files.R[:4], files.arm.UC_ARM_REG_R12], (the["part"], named_action, 0, 0, 0x1E1FF8)):
            uc.reg_write(register, value)
        return
    uc.reg_write(files.PC, uc.reg_read(files.LR))


uc.hook_add(files.UC_HOOK_CODE, heard, begin=LISTENER, end=LISTENER)
SOUNDS = files.RETURN + 0x500   # stands for the entity's audio part


def quiet(*_):
    """Its sounds end that are to end with the action; once between two of the lines is enough."""
    assert [files.arg(i) for i in range(4)] + [word(uc.reg_read(files.arm.UC_ARM_REG_SP))] == [SOUNDS, 1, 0, 1, 1]
    out.append("quiet")
    uc.reg_write(files.PC, uc.reg_read(files.LR))


uc.hook_add(files.UC_HOOK_CODE, quiet, begin=0x181B78, end=0x181B78)
AT, SECONDS, stood = files.arm.UC_ARM_REG_S16, files.arm.UC_ARM_REG_S22, [None]


def stands(_, address, *__):
    """An action slower than its own time, that goes round in a step of several pieces, can come to where rounding takes nothing off any more: the original never comes back. Here it leaves that loop, as ours does
    (docs/fixes.md, `own_seconds`)."""
    now = uc.reg_read(AT), uc.reg_read(SECONDS)
    if address == 0x5E1978:
        stood[0] = now
    elif stood[0] == now:
        uc.reg_write(files.PC, 0x5E19B8)


for each in (0x5E1978, 0x5E1984):
    uc.hook_add(files.UC_HOOK_CODE, stands, begin=each, end=each)


def creature(model, tree, actor):
    steps.scene.begin()
    the["loaded"] = {}
    put(CLOCK, allocate(0x40))
    put(word(CLOCK) + 0x28, bits(1 / 30))
    steps.scene.give(model)
    for name in PLAYED:
        steps.scene.animations.fetch(name)
    steps.tree(tree, 0.0, 1.0, 0.0, 0.0, 0.0)
    call(ALL_NAMES)
    for at, text in NAMES.items():
        files.name_of(text, at)
    for at, size in ((SCENE, 0x400), (GAME, 0x1C00)):
        put(at, allocate(size))
        uc.mem_write(word(at), bytes(size))
    actors.animations.clear()
    actors.use("creature", actor)
    part, entity = allocate(0x140), steps.ENTITY[0]
    uc.mem_write(part, bytes(0x140))
    call(0x354580, part)
    settings = allocate(0x30)
    uc.mem_write(settings, bytes(0x30))
    put(the["tree"] + 0x54, allocate(0x10 * ROOM), 0, ROOM)
    put(part + 8, entity)
    put(part + 0x30, the["tree"])
    put(entity + 0x5C, actors.actors()["creature"])
    put(entity + 0x15C, part)
    put(entity + 0x1AC, SOUNDS)
    put(entity + 0x148, part)   # Samus's nodes ask her movement for its class (0x3BA7A8) and then her gun, which is none: "Default"
    call(0x35120C, part)
    put(part + 0x28, settings)
    hears = allocate(0xA0)
    put(hears, hears + 0x10)
    put(hears + 0x90, LISTENER)
    put(hears + 8, hears)
    put(part + 0xB0, hears)
    the["part"] = part
    out.clear()


def name(text):
    return files.name_of(text, NAME)


def nodes():
    return [word(at) for at in trees.items(the["tree"] + 0xB4)]


def start(text, seconds, flags, frame, of):
    out.append(f"may {call(0x3512D0, the['part'], name(text), flags) & 0xFF}")
    uc.reg_write(files.arm.UC_ARM_REG_S0, bits(seconds))
    out.append(f"started {call(0x1E1FF8, the['part'], name(text), flags, frame, 0 if of < 0 else nodes()[of])}")


def again(seconds, flags):
    out.append(f"again {with_float(seconds, 0x1BA2F8, the['tree'], flags) & 0xFF}")


def moves(seconds, own, tweaked, parts):
    at = allocate(0x50)
    put(at + 0x40, parts)
    with_float(seconds, 0x5B4078, the["part"], own, tweaked, at + 0x40, at)
    out.append(f"moves{hexed_all(at, 16)}")


def whole(*angles):
    """Of 0x353E4C only that, as a blow asks for it."""
    at = allocate(0x80)
    put(at + 0x60, *map(bits, angles), 2)
    put(STACK_TOP - 64, 0, 0)
    call(0x353E4C, at, the["part"], at + 0x60, at + 0x6C)
    out.append(f"whole{hexed_all(at + 4, 3)}")


def tags(*texts):
    for text in texts:
        at = allocate(0x20)
        put(at, 0, 0, 0)
        call(0x1ED304, the["tree"], name(text), at)
        span, node = word(at), word(at + 4)
        files.name_of("Factor", NAME + 0x10)
        found = call(0x1D849C, the["part"], name(text), NAME + 0x10, at + 8) & 0xFF
        has = call(0x1ED38C, the["tree"], name(text)) & 0xFF
        plays = [call(0x1BECA4, the["tree"], name(text), only) & 0xFF for only in (0, 1)]
        out.append(f"tag {text} {has} {half_of(node) if span else '-'} {actors.signed(word(span)) if span else -1}{hexed_all(at + 8, 1)} {found} plays {plays[0]} {plays[1]}")


def hexed_all(at, count):
    return "".join(f" {word(at + 4 * i):08x}" for i in range(count))


def half_of(node):
    return trees.name_at(word(node + 8) + 4)


def show():
    out[:] = [line for line in out if not line.startswith("opens ")]
    out[:] = [line for i, line in enumerate(out) if line != "quiet" or not i or out[i - 1] != "quiet"]
    if "part" not in the:
        return
    part, tree = the["part"], the["tree"]
    asked = "".join(str(call(question, part)) for question in (0x3532D8, 0x353C24))
    out.append(f"part {trees.name_at(part + 0x34)} {asked} {word(part + 0xA0):08x}{hexed_all(part + 0xA4, 3)}{hexed_all(part + 0x48, 16)}")
    mover = word(tree + 0x144)
    out.append(f"tree {half_of(mover) if mover else '-'} {byte(tree + 0x148)}{byte(tree + 0x149)}{byte(tree + 0x14A)}")
    for text in ACTIONS[:3]:
        out.append(f"goes on {call(0x19E888, tree, name(text), 0) & 0xFF}{call(0x19E888, tree, name(text), 1) & 0xFF}")
    for node in nodes():
        p = node + 0x5C
        played = [trees.name_at(action + 0x20) if (action := word(p + at)) else "-" for at in (0x28, 0x2C)]
        out.append(f"node {half_of(node)} {byte(node + 0x10)} {''.join(str(byte(node + 0x54 + i)) for i in range(5))} {trees.name_at(node + 0x94)}"
                   f"{hexed_all(word(node + 0x9C) + 0xC, 2)} {played[0]} {played[1]} {byte(p + 0xC)}{hexed_all(p + 4, 2)}{hexed_all(p + 0x10, 6)}"
                   f"{hexed_all(word(node + 0x9C) + 0x78, 3) if trees.PARTS[word(word(node + 0x9C))] == 'mixed' else ''}")   # how far it has passed over


def keeps(parts, since):
    put(the["part"] + 0xA4, parts)
    put(the["part"] + 0xAC, bits(since))


def set_default(text):
    call(0x35153C, the["part"], name(text))


def renew(first, first_default):
    """As its entity is taken out of the store again."""
    for text, offset in ((first, 0x3C), (first_default, 0x40)):
        files.name_of("" if text == "-" else text, the["part"] + offset)
    call(0x35173C, the["part"])
    out.append(f"renewed {word(the['part'] + 0x128)}{hexed_all(the['part'] + 0xB4, 1)}")


def plan(first, text, second, seconds):
    the["plan"] = (first, files.name_of(text, NAME + 0x20), second, seconds)   # now, as making a name runs the original's code


def goes_on():
    for node in nodes():
        put(node + 0x60, 0)


def new():
    the.clear()
    files.new()


files.COMMANDS.update({
    "new": new, "creature": creature, "start": start, "again": again, "moves": moves, "whole": whole, "tags": tags, "keeps": keeps, "default": set_default,
    "advance": lambda seconds: with_float(seconds, 0x35410C, the["part"]), "backward": lambda back: uc.mem_write(the["part"] + 0xB8, bytes([back])),
    "time": lambda seconds, tells: with_float(seconds, 0x351C10, the["part"], tells), "where": lambda place: put(the["part"] + 0x128, place),
    "plan": plan, "goes_on": goes_on, "renew": renew, "told": lambda moments: put(the["tree"] + 0x100, moments), "share": steps.share, "forget": lambda: call(0x163DE0, the["part"])})
files.show = show


def classes_wanted():
    """The tree's, and an actor file's own."""
    trees.classes_wanted()
    reader = actors.reflection.Reader(actors.reflection.Image(os.environ["MSR_CODE_BIN"]))
    reader.calls = {actors.reflection.CLASS_REGISTRAR: []}
    reader.read_classes()
    trees.initializers.update(c["init"] for c in reader.classes if c["name"] == "CCharClass")


# --- drawn files -------------------------------------------------------------------------------------------------------------------

def head(rng):
    """An actor file up to its actions, without parts."""
    return b"MSAD\1\0\x2c\0" + actors.Draw(rng).rows("ss" + "bfffffffffbiibbb") + b"\0" + b"\0" + bytes(12)


def values(*rows):
    kinds = {"f": "<f", "i": "<i", "b": "<?"}
    return struct.pack("<I", len(rows)) + b"".join(struct.pack("<I", zlib.crc32(key.encode()) ^ 0xFFFFFFFF) + kind.encode() + struct.pack(kinds[kind], value) for key, kind, value in rows)


def does(rng, frames):
    """What an action calls: its own speed, its tags and what they change."""
    number = lambda *choices: ("f", rng.choice(choices)) if rng.random() < 0.7 else ("i", rng.randrange(1, 3))  # noqa: E731
    every = {"Anim Speed": lambda: [("Speed Multiplier", *number(0.5, 1.5, 2.0))], "Tweak Displacement": lambda: [("Factor", *number(0.25, -1.0))],
             "Tweak Compute Delta": lambda: [(f"Multiplier {axis}", *number(0.5, 3.0)) for axis in "XYZ" if rng.random() < 0.7],
             "Tweak Animation Priority": lambda: [("Priority", "i", rng.randrange(4))], "Anim Control": lambda: [("DC_Root Controlled", "b", rng.random() < 0.5)],
             "Hang": lambda: [("Factor", *number(0.1, 7.0))], "Crouch": lambda: []}
    rows = []
    if not frames:
        del every["Anim Speed"]
    for key in rng.sample(sorted(every), rng.randrange(5)):
        cuts = sorted(rng.sample(range(frames + 2), min(frames + 2, rng.choice((2, 4)))))
        spans = [(0, frames)] if rng.random() < 0.3 else list(zip(cuts[::2], cuts[1::2]))
        rows.append(struct.pack("<I", len(spans)) + trees.text(key) + b"".join(struct.pack("<2i", *span) + values(*every[key]()) for span in spans))
    return rows


def told_with(rng):
    return values(*((key, "f", rng.random()) for key in ("Factor", "Priority") if rng.random() < 0.3))


def action(rng, text):
    frames = rng.randrange(1, 34)
    own = does(rng, frames if frames > 7 else 0)   # a short one goes round in one step: with a speed of its own the original never comes back
    flags = rng.choice((0, 1, 1, 2)) | sum(bit for bit in (4, 8, 0x10, 0x20, 0x80) if rng.random() < 0.5)
    happens = [struct.pack("<Ii?", rng.randrange(frames + 2), rng.randrange(-1, 6), rng.random() < 0.4) + told_with(rng) for _ in range(rng.choice((0, 0, 1, 3, 9)))]
    notes = [[struct.pack("<i", rng.randrange(6)) + told_with(rng) for _ in range(rng.choice((0, 0, 1, 2)))] for _ in range(3)]
    more = [trees.text("up") + trees.text(rng.choice(PLAYED))] if rng.random() < 0.2 else []
    return struct.pack("<H6B", frames, len(own), len(more), len(happens), *map(len, notes)) + trees.text(text) + trees.text(rng.choice(PLAYED)) + trees.text(rng.choice(("", "", *ACTIONS, "gone"))) + \
        struct.pack("<Ii2f", flags, rng.randrange(4), rng.choice((0.0, 0.12, 0.3)), rng.choice((-1.0, 0.0, 0.2))) + b"".join(own + happens + sum(notes, []) + more)


def actor(rng, halves):
    sets = [trees.text(half) + trees.listed([action(rng, text) for text in ACTIONS if text == "relax" or rng.random() < 0.85]) for half in halves]
    return head(rng) + trees.listed([trees.text("Default") + trees.listed(does(rng, 30)[:2]) + trees.listed(sets)])


def with_mover(rng, joints):
    """An animation that also moves the creature: a joint that the model doesn't have, renamed."""
    extra = struct.pack("<I", zlib.crc32(b"joint%d" % joints) ^ 0xFFFFFFFF)
    while extra not in (data := drawn_animation(rng, joints))[0x14:]:
        pass
    at = data.index(extra, 0x14)
    return data[:at] + struct.pack("<I", MOVER) + data[at + 4:] if rng.random() < 0.85 else data


def drawn(rng):
    model = drawn_model(rng, SHADERS[:1], ["stone"], jointed=True)
    count, two = joints_of(model), rng.random() < 0.6
    halves = ["Top", "Bottom"] if two else ["FullBody"]

    def told(root):
        rows = [("RootMotion", root), ("Events", rng.random() < 0.85)]
        rows = [trees.text(key) + b"b" + bytes([value]) for key, value in rows] + [trees.text("EventsWeightThreshold") + b"f" + struct.pack("<f", 0.5)]
        return trees.listed(rows + ([trees.text("Bone") + b"s" + trees.text(f"joint{rng.randrange(count)}")] if two else []))
    movers = [rng.random() < 0.8 for _ in halves]
    found = [(half, rng.choice(trees.ANIMATED[:3]), told(root)) for half, root in zip(halves, movers)]
    if two:
        found.insert(0, ("n", "CNodeFilterNode", trees.listed([])))
    hangs = [(half, "n") for half in halves] if two else []
    tree = b"MSAT\1\0\2\0" + trees.listed([trees.text(key) + trees.text(kind) + rest for key, kind, rest in found]) + trees.listed([])
    tree += trees.listed([trees.text(a) + trees.text(b) for a, b in hangs]) + trees.text("n" if two else halves[0])
    return run_of(rng, model, tree, actor(rng, halves), [with_mover(rng, count) for _ in PLAYED], len(halves))


def run_of(rng, model, tree, actor_file, animations, count, brings=()):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for each in [MODEL, *PLAYED, *map(path, SHADERS), *SHADERS]:
        yield "name", each
    for each, data in zip([MODEL, TREE, ACTOR, *PLAYED], [model, tree, actor_file, *animations]):
        yield "file", "rom", each, "whole", data.hex()
    for each in brings:
        yield "file", "rom", each, "whole", animations[PLAYED.index(instead_of(each))].hex()
    yield ("boot",)
    yield "creature", MODEL, TREE, ACTOR
    names, tags_of = known() if brings else (ACTIONS, TAGS)
    yield "start", "relax", -1.0, 0, 0, -1
    third = 1 / 30
    for step in range(60):
        if rng.random() < 0.3:
            kinds = sorted(the.get("kinds", [0]))
            yield "plan", rng.choice(kinds), rng.choice((*names, "gone")), rng.choice(kinds), rng.choice((0.05, 0.05, 0.2, -1.0))
        if rng.random() < 0.15:
            yield ("goes_on",)
        if rng.random() < 0.05:
            yield "told", rng.choice((0x1F, 0x1F, rng.randrange(0x20)))
        if rng.random() < 0.35:
            flags = rng.choice((0, 0, 1, 1, 2, 3, 4, 8, 0x14, 0x18, 0x40, 0x80, 0x200, 0x801, 0x20))
            yield "start", rng.choice((*names, "gone")), rng.choice((-1.0, -1.0, 0.0, 0.2)), flags, rng.choice((0, 0, 3, 50)), rng.randrange(-1, count)
        if rng.random() < 0.1:
            yield "where", rng.choice((0, 1, 2, 4))
        if rng.random() < 0.08:
            yield "backward", rng.randrange(2)
        if rng.random() < 0.06:
            yield "default", rng.choice(names)
        if rng.random() < 0.08:
            yield "renew", rng.choice(("-", *names)), rng.choice(("-", *names))
        if rng.random() < 0.05:
            yield "again", rng.choice((-1.0, 0.1)), rng.choice((2, 4, 0))
        if rng.random() < 0.05:
            yield "time", rng.choice((0.0, 0.31, 9.0)), rng.randrange(2)
        if rng.random() < 0.1:
            yield "keeps", rng.choice((0, 2, 4, 6)), rng.choice((0.0, 0.1))
        if rng.random() < 0.04:
            yield ("forget",)
        if count == 2 and rng.random() < 0.08:
            yield "share", 1, rng.choice((0.0, 0.4, 1.0))
        yield "advance", rng.choice((third, third, third, 0.0123, 0.1))
        # Kept in seconds from the end of a longer action, the time is below 0: no curve has a number there, and the original's sine never comes back.
        if rng.random() < 0.5 and not any(word(node + 0x6C) >> 31 for node in nodes()):
            own = rng.randrange(2)
            yield "moves", rng.choice((third, 0.1) if own else (third, 0.1, 0.9)), own, rng.randrange(2), rng.choice((0, 2, 4, 6, 6))
        if rng.random() < 0.3:
            yield "whole", *(rng.choice((0.0, 1.5, -1.5, rng.uniform(-3, 3))) for _ in range(3))
        if step % 4 == 0:
            yield "tags", *(rng.sample(tags_of, min(4, len(tags_of))))


def known():
    """The actions of the file that is read, and what they call: names without a space, as the commands go."""
    found, called = set(), set()
    for _, at in actors.table_at(actors.actors()["creature"] + 0x54):
        for _, one in actors.table_at(word(at)):
            node = word(word(one) + 0x2C)
            while node:
                found.add(actors.name_at(node))
                called.update(actors.name_at(each) for each in actors.items(node + 4 + 0x2C, 0x20))
                node = word(node + 0xFC)
    return [sorted(name for name in names if name and " " not in name) for names in (found, called | {"Hang"})]


GROUP = re.compile(rb"\x01\0{3}Default\0{5}[\x01-\x03]\0{3}(?:FullBody|Top|Bottom)\0")


def real():
    """Every different actor file with actions whose tree has a model that fits it (tree_steps.py)."""
    import packs
    rom, fits, by_name, seen = packs.RomFs(os.environ["MSR_DUMP"]), {one: rest for one, *rest in steps.real()}, {}, {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for key, start, end in packs.read_pack(pack):
                if pack[start:start + 4] == b"MSAT":
                    by_name[key] = bytes(pack[start:end])
                elif pack[start:start + 4] == b"MSAD":
                    seen[bytes(pack[start:end])] = None
    found = []
    for data in seen:
        group, tree = GROUP.search(data), re.search(rb"system/animtrees/\w+\.bmsat", data)
        file = by_name.get(zlib.crc32(tree[0]) ^ 0xFFFFFFFF) if tree else None
        if group and file in fits:
            found.append((data[group.start():], file, *fits[file]))
    return sorted(found, key=lambda one: zlib.crc32(one[0]))


if __name__ == "__main__":
    classes_wanted()
    own = real() if sys.argv[1:] == ["real"] else None
    given = iter(own or [])

    def draw(rng):
        if not own:
            return drawn(rng)
        groups, tree, model, animations = next(given)
        brings = {each.decode() for each in re.findall(rb"[\w/.\-]+\.bcskla", groups)}
        return run_of(rng, model, tree, head(rng) + groups, animations[:3], steps.parts_of(tree)[0], sorted(brings))
    files.main("actions", draw, len(own) if own else 30, lambda command: [command])
