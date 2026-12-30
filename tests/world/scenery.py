#!/usr/bin/env python3
"""A level's scenery, ours (src/game/world/scenery.h) against the original's: a made-up .bmssd is read (0x195EA4) with made-up models, of which now and
then one isn't there, and its groups are turned on and off a portion at a time (0x1D4D24, 0x1D4E18), or at once; what only one of two groups has is asked for (0x1D9968), and a light's strength set by its name (0x1B7EC0); then a camera looks at what stands in many places
(0x1B9958). A thing is turned on or off by its name (0x1E8F58) or left out of the picture (0x581F94), and a color of a material is asked for (0x582298). Its lights come from a made-up .bclgt (0x1B749C), with curves, and take steps (0x57E05C). After each command every model's switches, every place and which are on, in order, are compared. With "real": each of the player's own .bmssd
is read by ours to its last byte, and two are gone through as above, with one small made-up model for all of their names. Run by the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "graphics"), str(HERE.parent / "resource"), str(HERE.parent / "file")]
import animations  # noqa: E402
import scene_models  # noqa: E402,F401  what is to be moved by name, and where a thing's middle is
from animations import bits  # noqa: E402
from model_object import SHADERS, allocate, byte, call, drawn_model, files, hexed, models, out, put, resource, the, uc, word  # noqa: E402
from packs import name_hash, read_pack, RomFs  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

DRAWER, POOL, CLOCK, STEPS = 0x76F348, 0x76F358, 0x76F368, 0x7049FC
USED, SEEN, OWNERS, OWNER_COUNT, TAKEN, SEEN_COUNT, USED_COUNT = 0x14C084, 0x155CC4, 0x155CC8, 0x155D18, 0x155D1C, 0x155D20, 0x155D24
ALWAYS = "sg_ALWAYS_ENABLED"
LEVEL, SCENARIO = "lev", "room"
AT = f"maps/levels/{LEVEL}/{SCENARIO}/"


def at_end(_uc, _address, _size, _data):
    """The file's reader is done with: how far it came."""
    if not the["whole"]:
        return
    stream = files.arg(0)
    out.append(f"read {word(stream + 0xC)} of {word(stream + 0x18)}")


# Lists of thousands grow by ten at a time, and what they had before isn't used again: more room for that.
MORE = 0x6000000
uc.mem_map(files.MEMORY + files.MEMORY_SIZE, MORE)
files.MEMORY_SIZE += MORE
files.CALLED[0x103580] = lambda: 0   # a light's random number, which isn't used
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x103580, end=0x103580)
uc.hook_add(files.UC_HOOK_CODE, at_end, begin=0x1982FC, end=0x1982FC)


def long_call(function, *arguments):
    """For what takes more instructions than `call` allows."""
    for register, value in zip((*files.R, files.SP, files.LR, arm.UC_ARM_REG_FPSCR), (*arguments, files.STACK_TOP - 64, files.RETURN, files.FPSCR)):
        uc.reg_write(register, value)
    try:
        uc.emu_start(function, files.RETURN, count=2_000_000_000)
    except files.UcError as error:
        raise SystemExit(f"the original stopped at 0x{uc.reg_read(files.PC):08X}: {error}") from None
    if uc.reg_read(files.PC) != files.RETURN:
        raise SystemExit(f"the original didn't return from 0x{function:08X}")
    return uc.reg_read(files.R[0])


def text(at, what):
    uc.mem_write(at, what.encode() + b"\0")
    return at


def begin(room):
    """`room`: for how many of the models' formats, corners and indices."""
    animations.begin()
    for at in (models.FORMATS, models.ATTRIBUTES, models.BUFFERS):
        for i in range(models.POOLED, room):
            put(at + 4 * i, one := allocate(0x50))
            uc.mem_write(one, bytes(0x50))
    for at, size in ((DRAWER, 0xCEC0), (CLOCK, 0x80)):
        put(at, allocate(size))
        uc.mem_write(word(at), bytes(size))
    put(word(DRAWER) + 8, bits(1.0))
    put(word(CLOCK) + 0x28, bits(1 / 30))
    put(POOL, call(0x156990, allocate(0x155D2C)))
    call(0x156930, word(POOL))
    put(0x7663D0, name_hash(ALWAYS))
    put(0x779568, 0, 0, bits(-1.0))   # against z


def level(whole):
    """Without one of the models that stand in many places the original leaves the groups unread."""
    the["whole"] = whole
    the["pass"] = allocate(0x8C)
    uc.mem_write(the["pass"], bytes(0x8C))
    put(the["pass"] + 0x4C, 1, 0x800)
    put(the["pass"] + 0x80, files.ALLOCATOR)   # of its lights' list
    put(STEPS, word(STEPS) + 1)
    the["layer"] = long_call(0x195EA4, the["pass"], text(files.SCRATCH + 0x400, ""), text(files.SCRATCH + 0x410, LEVEL), text(files.SCRATCH + 0x420, SCENARIO))
    if out[0] == out[1]:   # looked for, then read
        del out[1]


def turn(group, on, staying="-"):
    at = files.SCRATCH + 0x700
    put(at, name_hash(group), name_hash(staying))
    if staying == "-":
        answer = call(0x1D4D24, the["layer"], on, at, 0)
    else:
        answer = call(0x1D4E18, the["layer"], on, at + 4, at)
    out.append(f"turned {answer}")
    the["answer"] = answer


def once(group, on):
    """All at once, after what still waits."""
    put(files.SCRATCH + 0x700, name_hash(group))
    call(0x1D4D24, the["layer"], on, files.SCRATCH + 0x700, 1)


def is_on(group):
    """Whether all that is in it is on."""
    out.append(f"on {call(0x5E07C8, the['layer'], name_hash(group)) & 0xFF}")


def differing(first, second, of_second):
    """What only one of the two groups has. It is appended to a list, with room for all."""
    room = 0x4000
    to, at = allocate(0x18), files.SCRATCH + 0x700
    put(to, allocate(4 * room), 0, room, 0, 0, files.ALLOCATOR)
    uc.mem_write(files.STACK_TOP - 64, struct.pack("<I", to))
    call(0x1D9968, the["layer"], of_second, name_hash(first), name_hash(second))
    places = {word(word(POOL) + 4 + 4 * i) for i in range(word(word(POOL) + TAKEN))}   # ours leaves these out: the original looks for lights by their addresses
    found = [word(word(to) + 4 * i) for i in range(word(to + 4))]
    out.append(" ".join(["differing", *(f"{one:08x}" for one in found if one not in places)]))


def strength(light, value):
    put(files.SCRATCH + 0x700, name_hash(light))
    uc.reg_write(arm.UC_ARM_REG_S0, bits(value))
    call(0x1B7EC0, the["layer"], files.SCRATCH + 0x700)


def things_of_the_layer():
    objects = word(the["layer"] + 4)
    return [word(objects + 4 + 4 * i) for i in range(word(objects + 0x8004))]


def thing(its, on):
    put(files.SCRATCH + 0x700, name_hash(its))
    call(0x1E8F58, the["layer"], on, files.SCRATCH + 0x700)


def later(seconds):
    """The models' materials have moved by then."""
    for item in (word(each + 0xD8) for each in things_of_the_layer()):
        if word(item) & 0xFFFF != 0x10:
            table = word(word(item + 0x44) + 0x38)
            for k in range(word(word(item + 0x44) + 0x24)):
                if word(table + 4 * k):
                    put(word(table + 4 * k) + 0xC, bits(seconds))


def hide(its, out_of_it, again):
    put(files.SCRATCH + 0x700, name_hash(its))
    call(0x581F94, the["layer"], out_of_it, files.SCRATCH + 0x700, again)
    out.append("hidden" + "".join(f" {byte(each + 0xCC)}" for each in things_of_the_layer()))


def materials_there():
    """The names of all the models' materials, as their files have them."""
    found = set()
    for item in (word(each + 0xD8) for each in things_of_the_layer()):
        if word(item) & 0xFFFF != 0x10:
            its = word(item + 0x44)
            names = [word(word(word(word(its + 0x34) + 4 * i))) for i in range(word(its + 0x20))]
            found |= {bytes(uc.mem_read(at, 16)).split(b"\0")[0].decode() for at in names if at}
    return sorted(found - {""})


def color(model, material, which):
    """What 0x582298 answers, with its last argument on the stack: where the four numbers go."""
    at, names = files.SCRATCH + 0x700, files.SCRATCH + 0x740
    for i, each in enumerate((model, material)):
        call(0x1B2D94, at + 4 * i, text(names, each))
    put(files.STACK_TOP - 64, at + 0x10)
    there = call(0x582298, the["layer"], at, at + 4, which)
    out.append("color" + (f" {hexed(at + 0x10, 4)}" if there else " none"))


def look(*eye):
    """From there against z."""
    view = call(0x1B94C4, allocate(0x1F0))
    call(0x155634, view)
    at = files.SCRATCH + 0x500
    put(at, *map(bits, eye[:3]))
    uc.reg_write(arm.UC_ARM_REG_S0, bits(eye[3]))
    uc.reg_write(arm.UC_ARM_REG_S2, bits(eye[4]))
    call(0x199884, view, at)
    call(0x586974, view)
    call(0x5865F0, view)
    put(STEPS, word(STEPS) + 1)
    call(0x1B9958, word(POOL), view)
    the["seen"] = True
    out.append(f"sides {hexed(view + 0x118, 48)}")


def show():
    if "layer" not in the:
        return
    layer, pool = the["layer"], word(POOL)
    objects = word(layer + 4)
    things = {}
    for i in range(word(objects + 0x8004)):
        thing = word(objects + 4 + 4 * i)
        item = word(thing + 0xD8)
        things[item] = i
        if word(item) & 0xFFFF == 0x10:
            light = word(item + 0x44)
            out.append(f"light on {byte(thing + 0xD1)} shown {byte(thing + 0xD0)} {word(thing + 0xB0)} steps {byte(thing + 0xCE)} {word(thing + 0xB4)}"
                       f" at {hexed(thing + 0x18, 1)} {hexed(thing + 0x28, 1)} {hexed(thing + 0x38, 1)} {hexed(thing + 0x74, 12)} item {word(item) >> 16} {hexed(item + 0xC, 12)} {hexed(item + 0x4C, 14)}"
                       f" is {byte(light + 0x14)} {hexed(light + 0x18, 32)} {hexed(light + 0xB8, 4)} {byte(light + 0xC8)}")
            continue
        table = word(word(item + 0x44) + 0x38)
        moved = [f"{word(a + 0xC):08x}" for k in range(word(word(item + 0x44) + 0x24)) if (a := word(table + 4 * k))]
        out.append(f"thing {word(word(item + 0xA4) + 8):08x} on {byte(thing + 0xD1)} shown {byte(thing + 0xD0)} {word(thing + 0xB0)} steps {byte(thing + 0xCE)} {word(thing + 0xB4)}"
                   f" item {byte(item + 0x40)} {byte(item + 0x2C1)} {byte(item + 0x2C4)} at {hexed(thing + 0x74, 12)} {hexed(item + 0x48, 16)} {' '.join(moved)}")
    places = [word(pool + 4 + 4 * i) for i in range(word(pool + TAKEN))]
    if len(places) < 600 or the.get("last") is None:
        out.extend(f"place {things[word(p)]} {word(p + 0x7C)} {hexed(p + 4, 16)} {hexed(p + 0x48, 12)}" for p in places)
    the["last"] = True
    index = {p: i for i, p in enumerate(places)}
    out.append(" ".join(["on", *(str(index[word(pool + USED + 4 * i)]) for i in range(word(pool + USED_COUNT)))]))
    if the.pop("seen", None):
        seen = word(pool + SEEN)
        out.append(" ".join(["seen", *(str(index[word(seen + 4 * i)]) for i in range(word(pool + SEEN_COUNT)))]))
        out.append(" ".join(["moving", *(str(things[word(pool + OWNERS + 4 * i)]) for i in range(word(pool + OWNER_COUNT)))]))
    out.extend(f"uses {name} {word(one + 4)}" for name in files.names if name.endswith(("tex", "mdl")) and (one := resource(name)))


def step():
    """Every light of the layer, as its things step."""
    objects = word(the["layer"] + 4)
    for i in range(word(objects + 0x800C)):
        thing = word(objects + 0x4004 + 4 * i)
        if word(word(thing + 0xD8)) & 0xFFFF == 0x10:
            uc.reg_write(arm.UC_ARM_REG_S0, bits(1 / 30))
            call(0x57E05C, thing)


def go():
    put(files.SCRATCH + 0x700, the["layer"])
    call(0x173608, the["pass"], files.SCRATCH + 0x700)
    out.append(f"left {word(word(POOL) + TAKEN)} {word(word(POOL) + USED_COUNT)}")
    the.clear()


def new():
    the.clear()
    files.new()


def read():
    """Ours alone: the whole file, with as many of each as this script finds in it."""
    data = files.cartridge["rom:/" + AT + SCENARIO + ".bmssd"][1]
    lights = files.cartridge["rom:/" + AT + SCENARIO + ".bclgt"][1]
    out.append(f"read {len(data)} of {len(data)}: {' '.join(str(len(each)) for each in names_in(data))}, lights{''.join(f' {kind}' for kind in kinds_in(lights))}")


files.COMMANDS.update({"read": read, "new": new, "things": begin, "level": level, "turn": turn, "once": once, "ison": is_on, "look": look, "differing": differing, "strength": strength, "thing": thing, "later": later, "hide": hide, "color": color, "step": step, "go": go})
files.show = show


# --- the files ---
def name(what):
    return what.encode() + b"\0"


def written(models, repeated, lights, groups):
    data = bytearray(b"MSSD" + struct.pack("<I", 0x10002))
    data += struct.pack("<i", len(models)) + b"".join(name(n) + struct.pack("<3Bi7f", shown, 1, 0, 5, *(7 * [0.5])) for n, shown in models)
    data += struct.pack("<i", len(repeated)) + b"".join(name(n) + struct.pack("<i", len(at)) + b"".join(struct.pack("<9f", *one) for one in at) for n, at in repeated)
    data += struct.pack("<i", 1) + name("nothing")
    data += struct.pack("<i", len(lights)) + b"".join(name(n) + struct.pack("<2Bi2fi4f", *more) for n, *more in lights)
    data += struct.pack("<i", 0)
    data += struct.pack("<i", len(groups))
    for n, kinds in groups:
        data += name(n) + struct.pack("<2i", sum(len(ids) for _, ids in kinds), len(kinds))
        data += b"".join(struct.pack("<2i", kind, len(ids)) + struct.pack(f"<{len(ids)}I", *ids) for kind, ids in kinds)
    return bytes(data)


def light_file(lights):
    """Each: its name, kind, 27 numbers, what happens at the end, how long it is, and by place its curves, None or (keys, value)."""
    data = bytearray(b"MLTG" + struct.pack("<2I", 0x10002, 0))

    def put_in(what):
        data.extend(b"\0" * (-len(data) % 4))
        data.extend(what)
        return len(data) - len(what)

    def curve(one):
        if one is None:
            return 0
        keys, value = one
        at = put_in(b"".join(struct.pack("<4f", *key) for key in keys))
        return put_in(struct.pack("<4IfI", len(keys), 16, 4, 0, value, at if keys else 0))
    before = 8
    for n, kind, numbers, past_end, length, distances, places in lights:
        parts = [put_in(name(n)), *map(curve, distances)]
        parts += [0 if place is None else put_in(struct.pack(f"<{len(place)}I", *map(curve, place))) for place in places]
        light = put_in(struct.pack("<2I27fIf8I", parts[0], kind, *numbers, past_end, length, *parts[1:]))
        entry = put_in(struct.pack("<2I", light, 0))
        struct.pack_into("<I", data, before, entry)
        before = entry + 4
    return bytes(data)


def a_light(rng, n, kind=None):
    def curve():
        frames = sorted(rng.uniform(0, 12) for _ in range(rng.randrange(5)))
        return ([(frame, rng.uniform(-2, 2), rng.uniform(-2, 2), rng.uniform(0, 1)) for frame in frames], rng.uniform(0, 1)) if rng.random() < 0.8 else None
    moves = rng.random() < 0.6
    distances = [curve() if moves and rng.random() < 0.4 else None for _ in range(2)]
    places = [[curve() for _ in range(count)] if moves and rng.random() < 0.4 else None for count in (3, 4, 4, 4, 4, 3)]
    # The distances, a spot's angles, the strength, the place, four colors, the direction.
    numbers = [rng.uniform(0, 300), rng.choice((0.0, 1.5, rng.uniform(0, 900))), *(rng.uniform(0, 90) for _ in range(2)), rng.uniform(0, 2),
               *(rng.uniform(-900, 900) for _ in range(3)), *(rng.uniform(0, 1) for _ in range(16)), *(rng.choice((0.0, rng.uniform(-1, 1))) for _ in range(3))]
    drawn = rng.choice((0, 1, 1, 2, 2, 3, 3, 3, 4))
    return n, drawn if kind is None else kind, numbers, rng.randrange(3), rng.uniform(1, 9), distances, places


def names_in(data):
    """Of the player's file: the models', those of the models that stand in many places, and the groups'."""
    at = 8

    def one(form):
        nonlocal at
        values = []
        for letter in form:
            if letter == "s":
                end = data.index(b"\0", at)
                values.append(data[at:end].decode("latin1"))
                at = end + 1
            else:
                values.append(struct.unpack_from("<" + letter, data, at)[0])
                at += struct.calcsize(letter)
        return values

    def each(form):
        return [one(form) for _ in range(one("i")[0])]
    models = [n for n, *_ in each("sbbbifffffff")]
    repeated = []
    for _ in range(one("i")[0]):
        n, places = one("si")
        repeated.append(n)
        at += 36 * places
    each("s")
    lights = [n for n, *_ in each("sbbiffiffff")]
    each("s")
    groups = []
    for _ in range(one("i")[0]):
        n, _, kinds = one("sii")
        groups.append(n)
        for _ in range(kinds):
            _, count = one("ii")
            at += 4 * count
    return models, repeated, groups, lights


def kinds_in(lights):
    """Of the player's file: each light's."""
    entry = struct.unpack_from("<I", lights, 8)[0]
    while entry:
        light, entry = struct.unpack_from("<2I", lights, entry)
        yield lights[light + 4]


def paths(models, repeated):
    return [f"{AT}models/{n}.bcmdl" for n in models] + [f"maps/objects/{n}/{n}.bcmdl" for n in repeated]


def begun(data, given, more=(), whole=1, room=200):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for each in [AT + SCENARIO + ".bmssd", *given, *more, *map(path, SHADERS), *SHADERS]:
        yield "name", each
    yield "file", "rom", AT + SCENARIO + ".bmssd", "whole", data.hex()
    for each, content in given.items():
        yield "file", "rom", each, "whole", content.hex()
    yield ("boot",)
    yield "things", room
    yield "level", whole


def forget_the_rest(_uc, _address, _size, _data):
    """The original looks for each member of a group among all that no group had yet, thousands by thousands, and then does nothing with those left."""
    put(uc.reg_read(files.SP) + 0xB4, 0)


def on_the_way(command):
    """Turned until it is done, a call at a time."""
    if command[0] != "TURN":
        yield command
        return
    the["answer"] = 2
    while the["answer"] == 2:
        yield "turn", *command[1:]


def a_run(rng):
    models, repeated = [f"rock{i}" for i in range(rng.randrange(6))], [f"grass{i}" for i in range(rng.randrange(1, 6))]
    if rng.random() < 0.2 and models:
        repeated.append(models[0])   # one name for two: the first is meant
    many = rng.random() < 0.1
    places = [(n, [[rng.uniform(-900, 900) for _ in range(3)] + [rng.uniform(-3, 3) for _ in range(3)] + [rng.uniform(0.2, 3) for _ in range(3)] for _ in range(rng.randrange(400 if many else 12))]) for n in repeated]
    count = sum(len(at) for _, at in places)
    lamps = [f"lamp{i}" for i in range(rng.randrange(5))]
    if lamps and models and rng.random() < 0.2:
        lamps.append(models[0])      # one name for two: the model is meant
    if len(lamps) > 1 and rng.random() < 0.3:
        lamps.append(lamps[0])       # the first is meant
    wanted = [n for n in dict.fromkeys(lamps) if rng.random() < 0.8] if rng.random() < 0.8 else []
    if wanted and rng.random() < 0.3:
        wanted += [rng.choice(("dark", wanted[0]))]
    lights = [(n, rng.randrange(2), rng.randrange(2), 3, rng.uniform(0, 4), rng.uniform(0, 2), rng.randrange(3), rng.uniform(-3, 3), rng.uniform(0, 2), rng.uniform(0, 2), rng.uniform(0, 0.2)) for n in wanted]
    hashes = [name_hash(n) for n in (*models, *repeated, "nobody")]

    def group():
        some = sorted(rng.sample(hashes, rng.randrange(len(hashes) + 1)))
        ids = sorted(rng.sample(range(count), rng.randrange(count + 1))) if count else []
        if rng.random() < 0.3:
            rng.shuffle(ids), rng.shuffle(some)
        if rng.random() < 0.3:   # what isn't there
            ids.append(rng.choice((count, count + 7, 0xFFFFFFFF)))
            some.append(0xFFFFFFFF)
        kinds = [(0, some), (1, ids), (2, [name_hash(n) for n in sorted(set(lamps), key=name_hash) if rng.random() < 0.7])]
        return kinds if rng.random() < 0.7 else rng.sample(kinds, rng.randrange(4))
    names = ["sg_a", "sg_b", "sg_c", *(["sg_a"] if rng.random() < 0.3 else []), *([ALWAYS] if rng.random() < 0.4 else [])]
    data = written([(n, int(rng.random() < 0.8)) for n in models], places, lights, [(n, group()) for n in names])
    given = {path: drawn_model(rng, SHADERS[:1], ["stone"], jointed=True) for path in paths(models, repeated)}
    if rng.random() < 0.3:
        del given[rng.choice(list(given))]
    gone = [path for path in paths(models, repeated) if path not in given]
    whole = int(not any(path.startswith("maps/objects") for path in gone))
    textures = [f"{AT}models/textures/stone.bctex", *(f"maps/objects/{n}/textures/stone.bctex" for n in repeated)]
    given.update({path: files_texture(rng, i) for i, path in enumerate(textures) if rng.random() < 0.6})
    if rng.random() < 0.9:
        its_lights = [a_light(rng, n) for n in lamps]
        if lamps:                    # two of one name, the first of a kind that is passed over: drawn apart, so the rest stays as it was
            apart = random.Random(repr(its_lights))
            if apart.random() < 0.5:
                its_lights.insert(0, a_light(apart, apart.choice(lamps), apart.choice((0, 4))))
        given[AT + SCENARIO + ".bclgt"] = light_file(its_lights)
    else:
        gone.append(AT + SCENARIO + ".bclgt")
    yield from begun(data, given, [*gone, *(path for path in textures if path not in given)], whole)
    for _ in range(rng.randrange(6, 14)):
        what = rng.random()
        if what < 0.2:
            yield "look", *(rng.uniform(-900, 900) for _ in range(2)), rng.uniform(0, 2500), rng.uniform(20, 70), rng.uniform(900, 5000)
        elif what < 0.35:
            yield ("step",)
        elif what < 0.45:    # not until it is done, and then another
            yield "turn", rng.choice(names), rng.getrandbits(1)
        elif what < 0.6:
            yield "TURN", rng.choice((*names, "sg_none")), rng.getrandbits(1), rng.choice((*names, "sg_none"))
        else:
            yield "TURN", rng.choice((*names, "sg_none")), int(rng.random() < 0.7)
    its_own = random.Random(data)    # so the rest is drawn as without these
    for of_second in (0, 1):
        if its_own.random() < 0.6:   # now and then in the middle of another
            yield "turn", its_own.choice(names), its_own.getrandbits(1)
        yield "once", its_own.choice((*names, "sg_none")), its_own.getrandbits(1)
        yield "ison", its_own.choice((*names, "sg_none"))
        yield "turn", its_own.choice(names), its_own.getrandbits(1)
        yield "differing", *its_own.choices((*names, "sg_none"), k=2), of_second
        yield "strength", its_own.choice((*lamps, "dark", "rock0")), its_own.choice((0.0, 0.25, 1.0))
    for _ in range(3):
        yield "later", 1.5
        yield "thing", its_own.choice((*models, *repeated, *lamps, "nobody")), its_own.getrandbits(1)
        yield "hide", its_own.choice((*models, *models, *repeated, *lamps, "nobody")), int(its_own.random() < 0.7), its_own.getrandbits(1)
        yield "color", its_own.choice((*models, *models, *repeated, *lamps, "nobody")), its_own.choice((*3 * materials_there(), "nothing")), its_own.randrange(3)
    yield ("go",)


def files_texture(rng, i):
    return animations.models.graphics.texture_file(rng, i)


def own():
    """Every .bmssd of the player's game, once, with the .bclgt of its level."""
    rom, found = RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if path.endswith(".pkg"):
            pack = rom.read(path)
            for _, start, end in read_pack(pack):
                if pack[start:start + 4] in (b"MSSD", b"MLTG"):
                    found.setdefault(path.rsplit("/", 1)[0], {})[bytes(pack[start:start + 4])] = pack[start:end]
    return [(one[b"MSSD"], one[b"MLTG"]) for one in found.values()]


def a_real_run(rng, data, lights, through):
    models, repeated, groups, _ = names_in(data)
    yield ("new",)
    yield "file", "rom", AT + SCENARIO + ".bmssd", "whole", data.hex()
    yield "file", "rom", AT + SCENARIO + ".bclgt", "whole", lights.hex()
    yield ("read",)
    if not through:
        return
    small = min((drawn_model(rng, SHADERS[:1], ["stone"], jointed=True) for _ in range(20)), key=len)
    yield from begun(data, {**{path: small for path in paths(models, repeated)}, AT + SCENARIO + ".bclgt": lights}, room=2000)
    for group in sorted(set(groups), key=len)[-3:]:
        yield "TURN", group, 1
    yield ("step",)
    yield "look", 0.0, 0.0, 9000.0, 45.0, 30000.0
    yield ("go",)


if __name__ == "__main__":
    if sys.argv[1:] == ["real"]:
        uc.hook_add(files.UC_HOOK_CODE, forget_the_rest, begin=0x197D8C, end=0x197D8C)
        every = sorted(own(), key=lambda one: len(one[0]))
        given = iter(enumerate(every))

        def draw(rng):
            at, (data, lights) = next(given)
            return a_real_run(rng, data, lights, at in (len(every) // 6, len(every) // 2))
        files.main("scenery", draw, len(every), on_the_way)
    else:
        files.main("scenery", a_run, 40, on_the_way)
